// Unit tests for Forgotten Ancient (Green Stompy onboarding, integrator B, 2026-12-20):
//   "Whenever a player casts a spell, you may put a +1/+1 counter on this creature.
//    At the beginning of your upkeep, you may move any number of +1/+1 counters from this creature onto other
//    creatures."
//
//  1. Card data.
//  2. The cast trigger: any spell type, any caster, never its own cast; executor == rollout from a real hand cast.
//  3. FaMoveMenu: the sound-folded widths (keep only / Hydra / identical Hydras / a reachable Stampede in hand, on
//     top, deeper / opponent creatures never offered / keep always present).
//  4. The move: a pinned rank's distribution, the mixed-radix pin decode, the unpinned default, annihilation.
//  5. Order: the move resolves before Primordial Hydra's doubling, and the rollout's crossing agrees.
//  6. The BoundaryFan (the Horn digit): one crossing per menu option, width 1 records nothing.
//  7. The human `divide` path (the unfolded legal set, opponent creatures included).
//  8. The duplicate-legend offer under a resident Ancient; the this-turn projection credit.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "mtg_test_seam.h"

#include <string>
#include <vector>

namespace
{
const CardDefinition& FaDef(const char* name)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, name);
    return *d;
}
Card FaCard(const char* name, int number)
{
    Card c = FaDef(name).card;
    c.m_number = number;
    return c;
}
int FaPut(GameState& s, const char* name, int number, int controller = 0, int plus = 0)
{
    Permanent p;
    p.card = FaCard(name, number);
    p.controller_index = p.owner_index = controller;
    if (plus > 0) { AddPlusCounters(p, plus); }
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
GameState FaBase(int opp_life = 20)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = opp_life;
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(FaCard("Forest", 900 + k)); }
    return s;
}
int FaPlus(const GameState& s, int num)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == num) { return PlusCountersOn(p); } }
    return -1;
}
int FaIndex(const GameState& s, int num)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == num) { return i; } }
    return -1;
}
Action FaCast(const char* name)
{
    Action a;
    a.kind           = Action::Kind::CastFromHand;
    a.card_name      = name;
    a.def            = &FaDef(name);
    a.hand_index     = -1;
    a.cost           = FaDef(name).card.m_mana_cost;
    a.is_noncreature = !FaDef(name).card.IsCreature();
    return a;
}
TurnSolver::Plan FaPlan(const std::vector<Action>& acts) { TurnSolver::Plan p; p.actions = acts; return p; }
}   // namespace

TEST_CASE("Forgotten Ancient: card data")
{
    const CardDefinition& d = FaDef("Forgotten Ancient");
    CHECK(d.card.m_mana_cost.ManaValue() == 4);
    CHECK(d.card.IsCreature());
    CHECK(d.card.m_power.value_or(-1) == 0);
    CHECK(d.card.m_toughness.value_or(-1) == 3);
    CHECK(d.params.any_spell_cast_self_plus_counters == 1);
    CHECK(d.params.upkeep_move_self_plus_counters);
    CHECK(d.library_reach_audited);
    CHECK(FaDef("Overwhelming Stampede").library_reach_audited);
    CHECK(FaDef("Forest").library_reach_audited);
}

TEST_CASE("Forgotten Ancient: a counter on every spell cast -- any type, any caster, never its own cast")
{
    GameState s = FaBase();
    FaPut(s, "Forgotten Ancient", 10);
    FireOnCastTriggers(s, FaDef("Gigantosaurus"), /*mana_spent=*/5);
    CHECK(FaPlus(s, 10) == 1);
    FireOnCastTriggers(s, FaDef("Rancor"), /*mana_spent=*/1);              // an Aura
    FireOnCastTriggers(s, FaDef("Overwhelming Stampede"), /*mana_spent=*/5); // a sorcery
    CHECK(FaPlus(s, 10) == 3);
    // "a player": the OPPONENT's cast still grows OUR Ancient.
    s.active_player_index = 1;
    FireOnCastTriggers(s, FaDef("Kalonian Tusker"), /*mana_spent=*/2);
    CHECK(FaPlus(s, 10) == 4);
    // Its own cast: it is on the stack, not the battlefield, so a board without one gets nothing.
    GameState t = FaBase();
    FireOnCastTriggers(t, FaDef("Forgotten Ancient"), 4);
    CHECK(t.battlefield.empty());
}

TEST_CASE("Forgotten Ancient: executor and rollout realise the same counter from a real hand cast")
{
    auto board = [] {
        GameState s = FaBase();
        FaPut(s, "Forgotten Ancient", 10);
        for (int k = 0; k < 3; ++k) { FaPut(s, "Forest", 50 + k); }
        s.players[0].hand.push_back(FaCard("Kalonian Tusker", 60));
        return s;
    };
    GameState roll = board();
    TurnSolver::ApplyPlan(roll, FaPlan({ FaCast("Kalonian Tusker") }), /*is_pre_combat=*/true);
    CHECK(FaPlus(roll, 10) == 1);

    GameState exec = board();
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    ManaPool avail = AvailableManaPool(exec);
    MtgTestSeam::CastSpellFromHand(eng, exec, exec.players[0].hand.back(), avail, 0);
    CHECK(FaPlus(exec, 10) == 1);
}

TEST_CASE("Forgotten Ancient: the folded upkeep menu")
{
    {   // No counter: keep only.
        GameState s = FaBase();
        const int fa = FaPut(s, "Forgotten Ancient", 10);
        FaPut(s, "Primordial Hydra", 11, 0, 2);
        CHECK(FaMoveMenu(s, fa).size() == 1u);
    }
    {   // Counters, no Hydra, no greatest-power reader reachable: keep only (S3 + S4).
        GameState s = FaBase();
        const int fa = FaPut(s, "Forgotten Ancient", 10, 0, 3);
        FaPut(s, "Gigantosaurus", 11);
        FaPut(s, "Kalonian Tusker", 12);
        CHECK(FaMoveMenu(s, fa).size() == 1u);
    }
    {   // A Hydra: keep + all onto it; the provider's default (the Hydra) is rank 0.
        GameState s = FaBase();
        const int fa = FaPut(s, "Forgotten Ancient", 10, 0, 3);
        const int hy = FaPut(s, "Primordial Hydra", 11, 0, 1);
        FaPut(s, "Gigantosaurus", 12);
        const auto menu = FaMoveMenu(s, fa);
        REQUIRE(menu.size() == 2u);
        REQUIRE(menu[0].size() == 1u);
        CHECK(menu[0][0].first == hy);
        CHECK(menu[0][0].second == 3);
        CHECK(menu[1].empty());                                   // keep is always present (S6)
    }
    {   // Two IDENTICAL Hydras are one class (S5); a different count is its own class.
        GameState s = FaBase();
        const int fa = FaPut(s, "Forgotten Ancient", 10, 0, 2);
        FaPut(s, "Primordial Hydra", 11, 0, 1);
        FaPut(s, "Primordial Hydra", 12, 0, 1);
        CHECK(FaMoveMenu(s, fa).size() == 2u);
        FaPut(s, "Primordial Hydra", 13, 0, 4);
        CHECK(FaMoveMenu(s, fa).size() == 3u);
    }
    {   // Stampede in HAND: keep + Hydra + every other class of ours (two Tuskers are one class); never the
        // opponent's creature (S2).
        GameState s = FaBase();
        const int fa = FaPut(s, "Forgotten Ancient", 10, 0, 2);
        FaPut(s, "Primordial Hydra", 11, 0, 1);
        FaPut(s, "Gigantosaurus", 12);
        FaPut(s, "Kalonian Tusker", 13);
        FaPut(s, "Kalonian Tusker", 14);
        const int opp = FaPut(s, "Leatherback Baloth", 15, /*controller=*/1);
        s.players[0].hand.push_back(FaCard("Overwhelming Stampede", 60));
        const auto menu = FaMoveMenu(s, fa);
        CHECK(menu.size() == 4u);
        for (const FaMoveOption& o : menu) { for (const auto& r : o) { CHECK(r.first != opp); } }
    }
    {   // Stampede on the library TOP (this turn's draw): reachable. One card deeper: not (an all-audited list).
        GameState s = FaBase();
        const int fa = FaPut(s, "Forgotten Ancient", 10, 0, 2);
        FaPut(s, "Gigantosaurus", 12);
        s.players[0].library.insert(s.players[0].library.begin(), FaCard("Overwhelming Stampede", 60));
        CHECK(FaMoveMenu(s, fa).size() == 2u);
        GameState t = FaBase();
        const int fa2 = FaPut(t, "Forgotten Ancient", 10, 0, 2);
        FaPut(t, "Gigantosaurus", 12);
        t.players[0].library.insert(t.players[0].library.begin() + 1, FaCard("Overwhelming Stampede", 60));
        CHECK(FaMoveMenu(t, fa2).size() == 1u);
        // ...unless an UNAUDITED card (a draw spell) is among our cards: then the whole library is reachable.
        t.players[0].hand.push_back(FaCard("Brainstorm", 61));
        CHECK(FaMoveMenu(t, fa2).size() == 2u);
    }
}

TEST_CASE("Forgotten Ancient: the move -- pinned ranks, the mixed-radix decode, the unpinned default")
{
    auto board = [] {
        GameState s = FaBase();
        FaPut(s, "Forgotten Ancient", 10, 0, 3);
        FaPut(s, "Primordial Hydra", 11, 0, 1);
        return s;
    };
    {   // rank 0 = all onto the Hydra; the pin's quotient is left for the Horn (here 3 / 2 = 1).
        GameState s = board();
        s.scripted_upkeep_horn = 2;
        PerformUpkeepMoveSelfCounters(s);
        CHECK(FaPlus(s, 10) == 0);
        CHECK(FaPlus(s, 11) == 4);
        CHECK(s.scripted_upkeep_horn == 1);
    }
    {   // rank 1 = keep.
        GameState s = board();
        s.scripted_upkeep_horn = 1;
        PerformUpkeepMoveSelfCounters(s);
        CHECK(FaPlus(s, 10) == 3);
        CHECK(FaPlus(s, 11) == 1);
        CHECK(s.scripted_upkeep_horn == 0);
    }
    {   // Unpinned (the playout default beyond the horizon): the provider's rank 0, counted.
        GameState s = board();
        const long long before = g_fa_move_unpinned.load();
        PerformUpkeepMoveSelfCounters(s);
        CHECK(FaPlus(s, 11) == 4);
        CHECK(g_fa_move_unpinned.load() == before + 1);
    }
    {   // A width-1 menu consumes nothing.
        GameState s = FaBase();
        FaPut(s, "Forgotten Ancient", 10, 0, 3);
        FaPut(s, "Gigantosaurus", 11);
        s.scripted_upkeep_horn = 5;
        PerformUpkeepMoveSelfCounters(s);
        CHECK(FaPlus(s, 10) == 3);
        CHECK(s.scripted_upkeep_horn == 5);
    }
    {   // A moved +1/+1 counter annihilates a persisted Finks' -1/-1 counter.
        GameState s = FaBase();
        const int fa = FaPut(s, "Forgotten Ancient", 10, 0, 2);
        const int fi = FaPut(s, "Kitchen Finks", 11);
        s.battlefield[static_cast<std::size_t>(fi)].counters.Add(Counter::Type::MinusOneMinusOne, 1);
        ApplyFaMove(s, fa, {{fi, 2}});
        CHECK(FaPlus(s, 10) == 0);
        CHECK(FaPlus(s, 11) == 1);
        int minus = 0;
        for (const Counter& c : s.battlefield[static_cast<std::size_t>(fi)].counters)
        { if (c.type == Counter::Type::MinusOneMinusOne) { minus += c.count; } }
        CHECK(minus == 0);
    }
}

TEST_CASE("Forgotten Ancient: the move resolves BEFORE Primordial Hydra's doubling, in both worlds")
{
    GameState base = FaBase();
    base.phase = Phase::PostCombatMain;
    FaPut(base, "Forgotten Ancient", 10, 0, 3);
    FaPut(base, "Primordial Hydra", 11, 0, 1);
    base.scripted_upkeep_horn = 0;   // all onto the Hydra
    // The executor's order (GameEngine::UpkeepTail): move, then double -> 2 * (1 + 3) = 8, not 2 * 1 + 3 = 5.
    GameState exec = base;
    PerformUpkeepMoveSelfCounters(exec);
    PerformUpkeepDoubleSelfCounters(exec);
    CHECK(FaPlus(exec, 11) == 8);
    // The rollout's whole crossing (SimulateEndAndStartNextTurn) agrees.
    GameState roll = base;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(roll));
    CHECK(FaPlus(roll, 11) == 8);
    CHECK(FaPlus(roll, 10) == 0);
}

TEST_CASE("Forgotten Ancient: the BoundaryFan crosses each menu option (the Horn digit), width 1 records nothing")
{
    GameState s = FaBase();
    s.phase = Phase::PostCombatMain;
    FaPut(s, "Forgotten Ancient", 10, 0, 3);
    FaPut(s, "Primordial Hydra", 11, 0, 1);
    const auto crossings = TurnSolver::HornBoundaryForTest(s);
    REQUIRE(crossings.size() == 2u);
    CHECK(crossings[0].first == 0);
    CHECK(crossings[1].first == 1);
    GameState f = FaBase();
    f.phase = Phase::PostCombatMain;
    FaPut(f, "Forgotten Ancient", 10, 0, 3);
    FaPut(f, "Gigantosaurus", 11);
    const auto folded = TurnSolver::HornBoundaryForTest(f);
    REQUIRE(folded.size() == 1u);
    CHECK(folded[0].first == -2);
}

TEST_CASE("Forgotten Ancient: the human divide -- the unfolded legal set, the reply applied verbatim")
{
    GameState s = FaBase();
    const int fa  = FaPut(s, "Forgotten Ancient", 10, 0, 3);
    const int gi  = FaPut(s, "Gigantosaurus", 11);
    const int opp = FaPut(s, "Leatherback Baloth", 12, /*controller=*/1);
    bool asked = false;
    TargetChooser choose = [&](const GameState&, const CardDefinition& def, int, int, int total,
                               const std::vector<ChosenTarget>& offer) {
        asked = true;
        CHECK(def.card.m_name.str() == "Forgotten Ancient");
        CHECK(total == 3);
        REQUIRE(offer.size() == 3u);
        CHECK(offer[0].index == fa);                 // the Ancient first (kept)
        CHECK(offer[0].amount == 3);                 // the engine's pick: keep (no Hydra, no reader)
        CHECK(offer[1].index == gi);
        CHECK(offer[2].index == opp);                // the opponent's creature is legal for the human
        return std::vector<ChosenTarget>{{1, gi, 2}, {1, opp, 1}};
    };
    TargetChooser* prior = g_play_target_chooser;
    g_play_target_chooser = &choose;
    PerformUpkeepMoveSelfCounters(s);
    g_play_target_chooser = prior;
    CHECK(asked);
    CHECK(FaPlus(s, 10) == 0);
    CHECK(FaPlus(s, 11) == 2);
    CHECK(FaPlus(s, 12) == 1);
}

TEST_CASE("Forgotten Ancient: a second legend's CAST grows a resident Ancient -- the duplicate is offered")
{
    const CardDefinition& thrun = FaDef("Thrun, the Last Troll");
    GreenStompyProvider provider;
    GameState s = FaBase();
    s.m_provider = &provider;
    FaPut(s, "Thrun, the Last Troll", 20);
    const bool saved = g_searched_play;
    TurnSolver::SetSearchedPlay(true);
    CHECK_FALSE(provider.OfferDuplicateLegendCast(s, 0, thrun));
    FaPut(s, "Forgotten Ancient", 21);
    CHECK(provider.OfferDuplicateLegendCast(s, 0, thrun));
    TurnSolver::SetSearchedPlay(saved);
}

namespace
{
int FaThreshold(bool armed)
{
    heurarm::Clear();
    if (!armed) { heurarm::t_arm[heurarm::ATTACK_HERALD_TRIGGER] = 0; }
    int best = -1;
    for (int life = 1; life <= 20; ++life)
    {
        GameState s = FaBase(life);
        FaPut(s, "Forgotten Ancient", 10, 0, 2);   // a 2/5, not sick: attacks this turn
        for (int k = 0; k < 3; ++k) { FaPut(s, "Forest", 50 + k); }
        s.players[0].hand.push_back(FaCard("Kalonian Tusker", 60));
        bool win = false;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
        {
            bool tusker = false;
            for (const Action& a : p.actions)
            { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Kalonian Tusker") { tusker = true; } }
            if (tusker && p.wins_this_turn) { win = true; }
        }
        if (win) { best = life; }
    }
    heurarm::Clear();
    return best;
}
}   // namespace

TEST_CASE("Forgotten Ancient: the this-turn projection credits the counter a pre-combat cast puts on it")
{
    // The Tusker is summoning-sick; the attacking Ancient swings for 2 + the Tusker cast's counter = 3.
    const int on  = FaThreshold(true);
    const int off = FaThreshold(false);
    CHECK(on == 3);
    CHECK(off == 2);
}
