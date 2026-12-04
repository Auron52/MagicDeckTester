// WORLDFIRE onboarding (2026-11-21, docs/design/analysis-Worldfire.md): the exile-everything / life-becomes-1
// resolver (ResolveExileAllAndSetLife) in both worlds, the zones it must leave alone (exile: suspended cards,
// staged cards; floating mana), and Keldon Halberdier's suspend haste (CR 702.62a).
#include <doctest/doctest.h>
#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/EnvFlags.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "runner/GoldFishRunner.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace {
const CardDefinition& WFDef(const std::string& name)
{
    static const bool loaded = [] { CardDatabase::Instance().LoadFromJson(
        ResolveHeuristicDefaultsPath("src/cards/data/cards.json")); return true; }();
    REQUIRE(loaded);
    const auto* d = CardDatabase::Instance().Lookup(name);
    REQUIRE(d != nullptr);
    return *d;
}
Card WFCard(const std::string& name, int id)
{ Card c = WFDef(name).card; c.m_number = id; return c; }
void WFPut(GameState& s, const std::string& name, int id, int who = 0, bool tapped = false)
{
    Permanent p; p.card = WFCard(name, id); p.controller_index = who; p.owner_index = who;
    p.tapped = tapped; p.entered_this_turn = false; s.battlefield.push_back(p);
}
// A scheduled opponent spawn: a def-less "1/1 Creature" token in the spawn number band.
void WFSpawn(GameState& s)
{
    Card t; t.m_name = "1/1 Creature"; t.RehashName(); t.AddType(CardType::Creature);
    t.m_power = 1; t.m_toughness = 1; t.m_number = s.next_opp_spawn_number++;
    Permanent p; p.card = t; p.controller_index = 1; p.owner_index = 1; s.battlefield.push_back(p);
}
// The board both worlds start from: our nine Mountains (Worldfire's {6}{R}{R}{R}), a Lotus Bloom in play,
// a Sandstone Needle carrying its depletion counters, a creature, one of OUR tokens; the opponent's land
// and a scheduled spawn; cards in every hand and graveyard; a Rift Bolt suspended this turn.
GameState WFBase()
{
    GameState s; s.active_player_index = 0; s.turn_number = 5;
    for (int i = 0; i < 9; ++i) { WFPut(s, "Mountain", 10 + i); }
    WFPut(s, "Lotus Bloom", 20);
    WFPut(s, "Sandstone Needle", 21);
    s.battlefield.back().counters.Add(Counter::Type::Depletion, 2);
    WFPut(s, "Keldon Halberdier", 22);
    {
        Permanent tok; tok.card = WFCard("Keldon Halberdier", s.next_token_number++);
        tok.is_token = true; tok.controller_index = 0; tok.owner_index = 0; s.battlefield.push_back(tok);
    }
    WFPut(s, "Island", 100001, 1);
    WFSpawn(s);
    s.players[0].hand = {WFCard("Worldfire", 30), WFCard("Ponder", 31), WFCard("Rift Bolt", 32)};
    s.players[0].graveyard = {WFCard("Brainstorm", 33)};
    s.players[1].hand = {WFCard("Mountain", 100002), WFCard("Lightning Bolt", 100003)};
    s.players[1].graveyard = {WFCard("Island", 100004)};
    s.players[0].suspended_cards.push_back({WFCard("Rift Bolt", 34), s.TurnSeq() + 1});
    for (int i = 0; i < 5; ++i) { s.players[0].library.push_back(WFCard("Island", 40 + i)); }
    return s;
}
std::vector<std::pair<std::string, int>> WFZone(const std::vector<Card>& z)
{
    std::vector<std::pair<std::string, int>> out;
    for (const Card& c : z) { out.emplace_back(c.m_name.str(), c.m_number); }
    std::sort(out.begin(), out.end());
    return out;
}
bool WFInExile(const GameState& s, int number)
{
    return std::any_of(s.exile.begin(), s.exile.end(), [&](const Card& c) { return c.m_number == number; });
}
}

TEST_CASE("worldfire: executor and rollout reach the same post-Worldfire state")
{
    const GameState base = WFBase();

    GameState real = base;
    AIEngine ai;
    ManaPool available = AvailableManaPool(real, nullptr);
    MtgTestSeam::CastSpellFromHand(ai, real, real.players[0].hand.front(), available, 0);
    REQUIRE(real.stack.size() == 1);
    StackEntry entry = real.stack.back(); real.stack.pop_back();
    EffectHandler::Resolve(real, entry, WFDef("Worldfire"));

    GameState roll = base;
    TurnSolver::Plan plan; Action cast; cast.kind = Action::Kind::CastFromHand;
    cast.card_name = "Worldfire"; cast.hand_index = 0;
    plan.actions.push_back(cast);
    TurnSolver::ApplyPlan(roll, plan, true);

    for (const GameState* g : {&real, &roll})
    {
        const GameState& s = *g;
        CHECK(s.battlefield.empty());
        CHECK(s.players[0].hand.empty());
        CHECK(s.players[1].hand.empty());
        // Worldfire is on the stack while it resolves, so it lands in the graveyard AFTER the exile.
        REQUIRE(s.players[0].graveyard.size() == 1);
        CHECK(s.players[0].graveyard[0].m_name.str() == "Worldfire");
        CHECK(s.players[1].graveyard.empty());
        CHECK(s.players[0].life == 1);
        CHECK(s.players[1].life == 1);
        CHECK(s.opponent_lost_life_this_turn);
        // Every nontoken card that was on the battlefield, in a hand or in a graveyard is in exile ...
        for (int n : {10, 18, 20, 21, 22, 31, 32, 33, 100001, 100002, 100003, 100004}) { CHECK(WFInExile(s, n)); }
        // ... the tokens (ours and the spawn) ceased to exist, and the exiled Needle is its printed card.
        CHECK(s.exile.size() == 9 + 3 + 1 + 2 + 2 + 2);   // battlefield 13, hands 4, graveyards 2
        // The suspended Rift Bolt is untouched: still exiled with its counter, arriving next turn.
        REQUIRE(s.players[0].suspended_cards.size() == 1);
        CHECK(s.players[0].suspended_cards[0].arrive_turn == base.TurnSeq() + 1);
        CHECK(s.players[0].library.size() == 5);
    }
    CHECK(WFZone(real.exile) == WFZone(roll.exile));
    CHECK(WFZone(real.players[0].graveyard) == WFZone(roll.players[0].graveyard));
    CHECK(real.floating_mana.Total() == roll.floating_mana.Total());
}

TEST_CASE("worldfire: a Rift Bolt suspended this turn kills at the next upkeep")
{
    GameState s; s.active_player_index = 0; s.turn_number = 4;
    for (int i = 0; i < 10; ++i) { WFPut(s, "Mountain", 10 + i); }
    s.players[0].hand = {WFCard("Rift Bolt", 30), WFCard("Worldfire", 31)};
    for (int i = 0; i < 5; ++i) { s.players[0].library.push_back(WFCard("Island", 40 + i)); }
    TurnSolver::Plan plan;
    Action sus; sus.kind = Action::Kind::Suspend; sus.card_name = "Rift Bolt"; sus.hand_index = 0;
    sus.cost = WFDef("Rift Bolt").params.suspend_cost.value();
    Action cast; cast.kind = Action::Kind::CastFromHand; cast.card_name = "Worldfire"; cast.hand_index = 1;
    plan.actions = {sus, cast};
    TurnSolver::ApplyPlan(s, plan, true);
    CHECK(s.battlefield.empty());
    CHECK(s.players[1].life == 1);
    REQUIRE(s.players[0].suspended_cards.size() == 1);
    CHECK_FALSE(OpponentHasLost(s));
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(s));
    CHECK(s.players[1].life <= 0);
    CHECK(OpponentHasLost(s));
    CHECK(s.players[0].suspended_cards.empty());
}

TEST_CASE("worldfire: exile, staged cards and floating mana are untouched")
{
    GameState s = WFBase();
    s.floating_mana.red = 3; s.floating_mana.blue = 1;
    Card staged = WFCard("Ponder", 50); staged.m_is_staged = true; staged.m_staged_expiry = s.TurnSeq();
    s.players[0].hand.push_back(staged);
    s.players[0].staged_cards.push_back({WFCard("Brainstorm", 51), s.TurnSeq()});
    s.exile.push_back(WFCard("Lightning Bolt", 52));
    ResolveExileAllAndSetLife(s, WFDef("Worldfire").params);
    CHECK(s.floating_mana.red == 3);
    CHECK(s.floating_mana.blue == 1);
    REQUIRE(s.players[0].hand.size() == 1);            // the rollout's merged impulse card is IN exile already
    CHECK(s.players[0].hand[0].m_number == 50);
    CHECK(s.players[0].staged_cards.size() == 1);
    CHECK(WFInExile(s, 52));
    REQUIRE(s.players[0].suspended_cards.size() == 1);
    CHECK(s.players[0].suspended_cards[0].card.m_name.str() == "Rift Bolt");
    // 2HG: the second head's hand is exiled too.
    GameState h = WFBase();
    h.opponent2_hand = {WFCard("Mountain", 110001), WFCard("Ponder", 110002)};
    ResolveExileAllAndSetLife(h, WFDef("Worldfire").params);
    CHECK(h.opponent2_hand.empty());
    CHECK(WFInExile(h, 110001));
    CHECK(WFInExile(h, 110002));
}

TEST_CASE("worldfire: the deck arms own death, so a 1-life payment at 1 loses in the rollout")
{
    Decklist with;
    with.mainboard.push_back(WFDef("Worldfire").card);
    with.mainboard.push_back(WFDef("Mountain").card);
    GameState a;
    GoldFishRunner::StampDeckTraits(a, with);
    CHECK(a.own_death_live);
    Decklist without;
    without.mainboard.push_back(WFDef("Rift Bolt").card);
    without.mainboard.push_back(WFDef("Mountain").card);
    GameState b;
    GoldFishRunner::StampDeckTraits(b, without);
    CHECK_FALSE(b.own_death_live);
    // At 1 life with own death armed, a win the same instant we die is not a win (OpponentHasLost).
    a.players[0].life = 0; a.players[1].life = 0;
    CHECK_FALSE(OpponentHasLost(a));
}

TEST_CASE("worldfire: Keldon Halberdier arrives off suspend with haste and attacks that turn")
{
    GameState s; s.active_player_index = 0; s.turn_number = 6;
    s.players[0].suspended_cards.push_back({WFCard("Keldon Halberdier", 60), s.TurnSeq()});
    ProcessSuspendArrivals(s, 0);
    REQUIRE(s.battlefield.size() == 1);
    const Permanent& h = s.battlefield[0];
    CHECK(h.entered_this_turn);
    CHECK(h.card.HasKeyword(Keyword::Haste));
    CHECK(h.card.HasKeyword(Keyword::FirstStrike));
    CHECK(h.CanAttack());
    CHECK(s.spells_cast_this_turn == 1);
    // A HARD-CAST Halberdier has no haste (the grant is the suspend cast's).
    CHECK_FALSE(WFDef("Keldon Halberdier").card.HasKeyword(Keyword::Haste));

    // The rollout sees the hasty attack: with the opponent at 4, a Halberdier arriving at the next upkeep wins
    // THAT turn (without haste it would be the turn after).
    GameState r; r.active_player_index = 0; r.turn_number = 3; r.players[1].life = 4;
    r.players[0].suspended_cards.push_back({WFCard("Keldon Halberdier", 61), r.TurnSeq() + 1});
    for (int i = 0; i < 8; ++i) { r.players[0].library.push_back(WFCard("Island", 70 + i)); }
    const int win = TurnSolver::SimulateToEndForTest(r, /*depth=*/1, /*max_turns=*/8, /*cutoff=*/99,
                                                     /*second_main=*/false);
    CHECK(win == 4);
}

TEST_CASE("worldfire: suspending Halberdier is not a cast, so it stays legal after Irencrag Feat")
{
    GameState s; s.active_player_index = 0; s.turn_number = 2;
    WFPut(s, "Mountain", 10);
    s.players[0].hand = {WFCard("Keldon Halberdier", 20)};
    s.casts_remaining_this_turn = 0;   // Irencrag Feat's "only one more spell" already spent
    ApplySuspend(s, 0, "Keldon Halberdier");
    CHECK(s.players[0].hand.empty());
    REQUIRE(s.players[0].suspended_cards.size() == 1);
    CHECK(s.players[0].suspended_cards[0].arrive_turn == s.TurnSeq() + 4);
    CHECK(s.spells_cast_this_turn == 0);
}

// ---- WorldfireProvider prunes (USER 2026-11-21) ------------------------------------------------------
// The tutors fetch ONLY missing combo pieces; Rift Bolt is held for the combo. See the rulings quoted at
// WorldfireProvider::TutorCandidates / OffersSuspend (DecisionProviders.cpp).
namespace {
GameState WFTutorBase(int mountains)
{
    GameState s; s.active_player_index = 0; s.turn_number = 3;
    for (int i = 0; i < mountains; ++i) { WFPut(s, "Mountain", 10 + i); }
    int id = 200;
    for (const char* nm : {"Ponder", "Worldfire", "Brainstorm", "Rift Bolt", "Seething Song", "Irencrag Feat",
                           "Preordain", "Memory Lapse"})
    { s.players[0].library.push_back(WFCard(nm, id++)); }
    s.players[1].life = 20;
    return s;
}
std::vector<std::string> WFSorted(std::vector<std::string> v)
{ std::sort(v.begin(), v.end()); v.erase(std::unique(v.begin(), v.end()), v.end()); return v; }
using VS = std::vector<std::string>;
}

TEST_CASE("worldfire provider: the tutors fetch only missing combo pieces")
{
    WorldfireProvider prov;
    const CardParams& mystical = WFDef("Mystical Tutor").params;
    const CardParams& personal = WFDef("Personal Tutor").params;

    SUBCASE("nothing in hand: every piece; Personal Tutor never offers the instant Seething Song")
    {
        GameState s = WFTutorBase(3);
        CHECK(WFSorted(prov.TutorCandidates(s, 0, mystical))
              == VS{"Irencrag Feat", "Rift Bolt", "Seething Song", "Worldfire"});
        CHECK(WFSorted(prov.TutorCandidates(s, 0, personal)) == VS{"Irencrag Feat", "Rift Bolt", "Worldfire"});
    }
    SUBCASE("no duplicate Worldfire / Rift Bolt / Irencrag; acceleration while the mana is short")
    {
        GameState s = WFTutorBase(3);
        s.players[0].hand = {WFCard("Worldfire", 30), WFCard("Rift Bolt", 31)};
        CHECK(WFSorted(prov.TutorCandidates(s, 0, mystical)) == VS{"Irencrag Feat", "Seething Song"});
        s.players[0].hand.push_back(WFCard("Irencrag Feat", 32));   // 3 lands + Feat's net 3 = 6 < 9
        CHECK(WFSorted(prov.TutorCandidates(s, 0, mystical)) == VS{"Seething Song"});
    }
    SUBCASE("everything present: the tutor is not cast")
    {
        GameState s = WFTutorBase(9);
        s.players[0].hand = {WFCard("Worldfire", 30)};
        s.players[0].suspended_cards.push_back({WFCard("Rift Bolt", 31), s.TurnSeq() + 1});
        CHECK(prov.TutorCandidates(s, 0, mystical).empty());
        CHECK(prov.TutorNeedsCandidate(s, 0, mystical));
    }
    SUBCASE("a pending Halberdier makes Rift Bolt low priority, not absent")
    {
        GameState s = WFTutorBase(3);
        s.players[0].suspended_cards.push_back({WFCard("Keldon Halberdier", 31), s.TurnSeq() + 3});
        CHECK(WFSorted(prov.TutorCandidates(s, 0, mystical))
              == VS{"Irencrag Feat", "Seething Song", "Worldfire"});
        GameState t = WFTutorBase(9);
        t.players[0].hand = {WFCard("Worldfire", 30)};
        t.players[0].suspended_cards.push_back({WFCard("Keldon Halberdier", 31), t.TurnSeq() + 3});
        CHECK(WFSorted(prov.TutorCandidates(t, 0, mystical)) == VS{"Rift Bolt"});
    }
}

TEST_CASE("worldfire: searched play keeps both tutor-to-top and cantrip orders")
{
    WorldfireProvider prov;
    for (const auto& [draw_name, tutor_name] : { std::pair{"Brainstorm", "Mystical Tutor"},
                                                std::pair{"Ponder", "Personal Tutor"} })
    {
        GameState s = WFTutorBase(0);
        s.m_provider = &prov;
        s.players[0].lands_played_this_turn = 1;
        WFPut(s, "Island", 10);
        WFPut(s, "Island", 11);
        s.players[0].hand = { WFCard(draw_name, 30), WFCard(tutor_name, 31) };
        const bool saved = g_searched_play;
        TurnSolver::SetSearchedPlay(true);
        const auto plans = TurnSolver::EnumerateMainPlans(s, true);
        TurnSolver::SetSearchedPlay(saved);
        int tutor_first = 0, draw_first = 0;
        for (const auto& plan : plans)
        {
            int tutor = -1, draw = -1;
            for (int i = 0; i < static_cast<int>(plan.actions.size()); ++i)
            {
                const auto& a = plan.actions[static_cast<std::size_t>(i)];
                if (a.card_name == tutor_name) { tutor = i; }
                if (a.card_name == draw_name) { draw = i; }
            }
            if (tutor < 0 || draw < 0) { continue; }
            if (tutor < draw) { ++tutor_first; }
            else              { ++draw_first; }
        }
        INFO(draw_name << " + " << tutor_name);
        CHECK(tutor_first > 0);
        CHECK(draw_first > 0);
    }
}

TEST_CASE("worldfire: Ponder Brainstorm Tutor Ponder searched order remains available")
{
    if (!EnvOn("MTG_WF_PONDER_BRAINSTORM_TUTOR_ORDER", true)) { return; }
    WorldfireProvider prov;
    GameState s = WFTutorBase(0);
    s.m_provider = &prov;
    s.turn_number = 5;
    s.deck_has_ondemand_sac = true;
    s.players[0].lands_played_this_turn = 1;
    WFPut(s, "Sandstone Needle", 39);
    s.battlefield.back().counters.Add(Counter::Type::Depletion, 2);
    WFPut(s, "Lotus Bloom", 15);
    WFPut(s, "Mistrise Village", 23);
    s.players[0].hand = {WFCard("Seething Song", 30), WFCard("Irencrag Feat", 31),
                         WFCard("Worldfire", 32), WFCard("Personal Tutor", 33),
                         WFCard("Worldfire", 34), WFCard("Brainstorm", 35),
                         WFCard("Ponder", 36), WFCard("Ponder", 37)};
    const bool saved = g_searched_play;
    TurnSolver::SetSearchedPlay(true);
    const auto plans = TurnSolver::EnumerateMainPlans(s, true);
    TurnSolver::SetSearchedPlay(saved);
    bool ordinary = false, wanted = false;
    for (const auto& p : plans)
    {
        if (!p.land_to_play.empty() || p.actions.size() != 4) { continue; }
        int ponder = 0, brainstorm = 0, tutor = 0;
        for (const Action& a : p.actions)
        {
            ponder += a.kind == Action::Kind::CastFromHand && a.card_name == "Ponder";
            brainstorm += a.kind == Action::Kind::CastFromHand && a.card_name == "Brainstorm";
            tutor += a.kind == Action::Kind::CastFromHand && a.card_name == "Personal Tutor";
        }
        if (ponder != 2 || brainstorm != 1 || tutor != 1) { continue; }
        ordinary |= !p.searched_order;
        wanted |= p.searched_order && p.actions[0].card_name == "Ponder"
            && p.actions[1].card_name == "Brainstorm"
            && p.actions[2].card_name == "Personal Tutor"
            && p.actions[3].card_name == "Ponder";
    }
    CHECK(ordinary);
    CHECK(wanted);
}

TEST_CASE("worldfire: Ponder and Mystical defer prepayment with a visible Feat kill")
{
    if (!EnvOn("MTG_WF_TUTOR_FEAT_PREPAY_SKIP", true)) { return; }
    WorldfireProvider prov;
    GameState s = WFTutorBase(0);
    s.m_provider = &prov;
    WFPut(s, "Steam Vents", 54);
    WFPut(s, "Saprazzan Skerry", 42);
    s.battlefield.back().counters.Add(Counter::Type::Depletion, 2);
    WFPut(s, "Saprazzan Skerry", 43);
    s.battlefield.back().counters.Add(Counter::Type::Depletion, 2);
    WFPut(s, "Lotus Bloom", 14);
    WFPut(s, "Island", 9);
    s.players[0].hand = {WFCard("Ponder", 30), WFCard("Mystical Tutor", 31),
                         WFCard("Irencrag Feat", 32), WFCard("Worldfire", 33)};
    std::vector<Action> line;
    for (int i = 0; i < 2; ++i)
    {
        const CardDefinition& d = WFDef(s.players[0].hand[static_cast<std::size_t>(i)].m_name.str());
        Action a;
        a.kind = Action::Kind::CastFromHand;
        a.card_name = d.card.m_name;
        a.def = &d;
        a.cost = d.card.m_mana_cost;
        a.hand_index = i;
        a.is_noncreature = true;
        a.card_mv = a.cost.ManaValue();
        line.push_back(a);
    }
    CHECK_FALSE(TurnSolver::BatchPrepayMainCasts(s, line));
    for (const Permanent& p : s.battlefield) { CHECK_FALSE(p.tapped); }
    CHECK(s.floating_mana.Total() == 0);

    GameState without_kill = s;
    without_kill.players[0].hand.pop_back();
    CHECK(TurnSolver::BatchPrepayMainCasts(without_kill, line));
}

TEST_CASE("worldfire: Ponder and Halberdier defer prepayment on the Mistrise board")
{
    if (!EnvOn("MTG_WF_PONDER_HALBERDIER_PREPAY_SKIP", true)) { return; }
    WorldfireProvider prov;
    GameState s = WFTutorBase(0);
    s.m_provider = &prov;
    WFPut(s, "Mistrise Village", 23);
    WFPut(s, "Mercadian Bazaar", 22);
    s.battlefield.back().storage_counters = 2;
    WFPut(s, "Sandstone Needle", 39);
    s.battlefield.back().counters.Add(Counter::Type::Depletion, 2);
    WFPut(s, "Mountain", 24);
    s.players[0].hand = {WFCard("Ponder", 30), WFCard("Keldon Halberdier", 12)};
    std::vector<Action> line;
    for (int i = 0; i < 2; ++i)
    {
        const CardDefinition& d = WFDef(s.players[0].hand[static_cast<std::size_t>(i)].m_name.str());
        Action a;
        a.kind = Action::Kind::CastFromHand;
        a.card_name = d.card.m_name;
        a.def = &d;
        a.cost = d.card.m_mana_cost;
        a.hand_index = i;
        a.is_noncreature = i == 0;
        a.card_mv = a.cost.ManaValue();
        line.push_back(a);
    }
    CHECK_FALSE(TurnSolver::BatchPrepayMainCasts(s, line));
    for (const Permanent& p : s.battlefield) { CHECK_FALSE(p.tapped); }
    CHECK(s.floating_mana.Total() == 0);

    std::vector<Action> with_bloom = line;
    Action bloom;
    bloom.kind = Action::Kind::Suspend;
    bloom.card_name = "Lotus Bloom";
    with_bloom.push_back(bloom);
    CHECK_FALSE(TurnSolver::BatchPrepayMainCasts(s, with_bloom));

    GameState extra_source = s;
    WFPut(extra_source, "Steam Vents", 54);
    CHECK(TurnSolver::BatchPrepayMainCasts(extra_source, line));
}

TEST_CASE("worldfire: searched Ponder before Overmaster keeps the top-card draw line")
{
    if (!EnvOn("MTG_WF_PONDER_OVERMASTER_ORDER", true)) { return; }
    WorldfireProvider prov;
    GameState s = WFTutorBase(1);
    s.m_provider = &prov;
    s.players[0].lands_played_this_turn = 1;
    WFPut(s, "Island", 11);
    s.players[0].hand = {WFCard("Overmaster", 30), WFCard("Ponder", 31)};
    const bool saved = g_searched_play;
    TurnSolver::SetSearchedPlay(true);
    const auto plans = TurnSolver::EnumerateMainPlans(s, true);
    TurnSolver::SetSearchedPlay(saved);
    bool found_default = false, found_top_draw = false;
    for (const auto& p : plans)
    {
        if (p.actions.size() != 2) { continue; }
        if (p.actions[0].card_name == "Overmaster" && p.actions[1].card_name == "Ponder")
        { found_default = true; }
        if (p.actions[0].card_name == "Ponder" && p.actions[1].card_name == "Overmaster" && p.searched_order)
        { found_top_draw = true; }
    }
    CHECK(found_default);
    CHECK(found_top_draw);
}

TEST_CASE("worldfire: Bazaar and Bloom offer Song Halberdier Ponder order")
{
    if (!EnvOn("MTG_WF_SONG_HALBERDIER_PONDER_ORDER", true)) { return; }
    WorldfireProvider prov;
    GameState s = WFTutorBase(0);
    s.m_provider = &prov;
    s.turn_number = 5;
    s.players[0].lands_played_this_turn = 1;
    WFPut(s, "Mercadian Bazaar", 20);
    s.battlefield.back().storage_counters = 2;
    WFPut(s, "Lotus Bloom", 14);
    s.players[0].hand = {WFCard("Seething Song", 30), WFCard("Ponder", 31),
                         WFCard("Brainstorm", 32), WFCard("Keldon Halberdier", 33)};
    const bool saved = g_searched_play;
    TurnSolver::SetSearchedPlay(true);
    const auto plans = TurnSolver::EnumerateMainPlans(s, true);
    TurnSolver::SetSearchedPlay(saved);
    bool song_first = false;
    for (const auto& p : plans)
    {
        if (!p.searched_order || p.actions.empty()) { continue; }
        std::string order;
        for (const auto& a : p.actions)
        {
            if (a.kind == Action::Kind::CastFromHand && a.card_name == "Seething Song") { order += 'S'; }
            else if (a.kind == Action::Kind::CastFromHand && a.card_name == "Ponder") { order += 'P'; }
            else if (a.kind == Action::Kind::CastFromHand && a.card_name == "Brainstorm") { order += 'B'; }
            else if (a.kind == Action::Kind::CastFromHand && a.card_name == "Keldon Halberdier") { order += 'H'; }
        }
        if (order == "SHP") { song_first = true; }
    }
    CHECK(song_first);
}

TEST_CASE("worldfire: two blue lands keep Song Halberdier before either cantrip")
{
    if (!EnvOn("MTG_WF_SONG_HALBERDIER_TWO_BLUE_ORDER", true)) { return; }
    WorldfireProvider prov;
    GameState s = WFTutorBase(0);
    s.m_provider = &prov;
    s.turn_number = 4;
    s.players[0].lands_played_this_turn = 1;
    WFPut(s, "Steam Vents", 54);
    WFPut(s, "Mistrise Village", 23);
    WFPut(s, "Sandstone Needle", 39);
    s.battlefield.back().counters.Add(Counter::Type::Depletion, 2);
    WFPut(s, "Lotus Bloom", 14);
    s.players[0].hand = {WFCard("Seething Song", 30), WFCard("Keldon Halberdier", 31),
                         WFCard("Ponder", 32), WFCard("Preordain", 33)};
    const bool saved = g_searched_play;
    TurnSolver::SetSearchedPlay(true);
    const auto plans = TurnSolver::EnumerateMainPlans(s, true);
    TurnSolver::SetSearchedPlay(saved);
    bool ponder = false, preordain = false;
    for (const auto& p : plans)
    {
        if (!p.searched_order || !p.land_to_play.empty() || p.actions.size() != 3) { continue; }
        if (p.actions[0].card_name != "Seething Song"
            || p.actions[1].card_name != "Keldon Halberdier") { continue; }
        ponder |= p.actions[2].card_name == "Ponder";
        preordain |= p.actions[2].card_name == "Preordain";
    }
    CHECK(ponder);
    CHECK(preordain);
}

TEST_CASE("worldfire: two Vents search Song Halberdier before Brainstorm or Preordain")
{
    if (!EnvOn("MTG_WF_SONG_HALBERDIER_VENTS_ORDER", true)) { return; }
    WorldfireProvider prov;
    GameState s = WFTutorBase(0);
    s.m_provider = &prov;
    s.turn_number = 4;
    s.players[0].lands_played_this_turn = 1;
    WFPut(s, "Steam Vents", 54);
    WFPut(s, "Steam Vents", 55);
    WFPut(s, "Sandstone Needle", 41);
    s.battlefield.back().counters.Add(Counter::Type::Depletion, 2);
    WFPut(s, "Lotus Bloom", 14);
    s.players[0].hand = {WFCard("Seething Song", 30), WFCard("Keldon Halberdier", 31),
                         WFCard("Brainstorm", 32), WFCard("Preordain", 33)};
    const bool saved = g_searched_play;
    TurnSolver::SetSearchedPlay(true);
    const auto plans = TurnSolver::EnumerateMainPlans(s, true);
    TurnSolver::SetSearchedPlay(saved);
    bool brainstorm = false, preordain = false;
    for (const auto& p : plans)
    {
        if (!p.searched_order || !p.land_to_play.empty() || p.actions.size() != 3
            || p.actions[0].card_name != "Seething Song"
            || p.actions[1].card_name != "Keldon Halberdier") { continue; }
        brainstorm |= p.actions[2].card_name == "Brainstorm";
        preordain |= p.actions[2].card_name == "Preordain";
    }
    CHECK(brainstorm);
    CHECK(preordain);
}

TEST_CASE("worldfire: Needle with Bloom or Skerry searches Brainstorm before Ponder")
{
    if (!EnvOn("MTG_WF_BRAINSTORM_PONDER_ORDER", true)) { return; }
    WorldfireProvider prov;
    for (bool bloom : {false, true})
    {
        GameState s = WFTutorBase(0);
        s.m_provider = &prov;
        s.turn_number = 4;
        s.players[0].lands_played_this_turn = 1;
        WFPut(s, "Sandstone Needle", 38);
        s.battlefield.back().counters.Add(Counter::Type::Depletion, 2);
        WFPut(s, bloom ? "Lotus Bloom" : "Saprazzan Skerry", bloom ? 14 : 42);
        if (!bloom) { s.battlefield.back().counters.Add(Counter::Type::Depletion, 2); }
        s.players[0].hand = {WFCard("Ponder", 30), WFCard("Brainstorm", 31)};
        const bool saved = g_searched_play;
        TurnSolver::SetSearchedPlay(true);
        const auto plans = TurnSolver::EnumerateMainPlans(s, true);
        TurnSolver::SetSearchedPlay(saved);
        bool ponder_first = false, brainstorm_first = false;
        for (const auto& p : plans)
        {
            if (!p.land_to_play.empty() || p.actions.size() != 2) { continue; }
            ponder_first |= p.actions[0].card_name == "Ponder"
                && p.actions[1].card_name == "Brainstorm";
            brainstorm_first |= p.searched_order && p.actions[0].card_name == "Brainstorm"
                && p.actions[1].card_name == "Ponder";
        }
        CHECK(ponder_first);
        CHECK(brainstorm_first);
        s.players[0].hand.push_back(WFCard("Personal Tutor", 32));
        TurnSolver::SetSearchedPlay(true);
        const auto tutor_board = TurnSolver::EnumerateMainPlans(s, true);
        TurnSolver::SetSearchedPlay(saved);
        bool tutor_order = false;
        for (const auto& p : tutor_board)
        {
            tutor_order |= p.searched_order && p.land_to_play.empty() && p.actions.size() == 2
                && p.actions[0].card_name == "Brainstorm"
                && p.actions[1].card_name == "Ponder";
        }
        CHECK_FALSE(tutor_order);
        s.players[0].hand.pop_back();
        WFPut(s, "Steam Vents", 54);
        TurnSolver::SetSearchedPlay(true);
        const auto larger_board = TurnSolver::EnumerateMainPlans(s, true);
        TurnSolver::SetSearchedPlay(saved);
        bool extra_order = false;
        for (const auto& p : larger_board)
        {
            extra_order |= p.searched_order && p.land_to_play.empty() && p.actions.size() == 2
                && p.actions[0].card_name == "Brainstorm"
                && p.actions[1].card_name == "Ponder";
        }
        CHECK_FALSE(extra_order);
    }
}

TEST_CASE("worldfire: Bloom and Needle search Ponder Preordain before Song")
{
    if (!EnvOn("MTG_WF_PONDER_PREORDAIN_SONG_ORDER", true)) { return; }
    WorldfireProvider prov;
    GameState s = WFTutorBase(0);
    s.m_provider = &prov;
    s.turn_number = 5;
    s.players[0].lands_played_this_turn = 1;
    WFPut(s, "Sandstone Needle", 38);
    s.battlefield.back().counters.Add(Counter::Type::Depletion, 2);
    WFPut(s, "Lotus Bloom", 17);
    s.players[0].hand = {WFCard("Worldfire", 29), WFCard("Seething Song", 30),
                         WFCard("Keldon Halberdier", 31), WFCard("Ponder", 32),
                         WFCard("Preordain", 33)};
    const bool saved = g_searched_play;
    TurnSolver::SetSearchedPlay(true);
    const auto plans = TurnSolver::EnumerateMainPlans(s, true);
    TurnSolver::SetSearchedPlay(saved);
    bool three = false;
    for (const auto& p : plans)
    {
        if (!p.searched_order || !p.land_to_play.empty()
            || (p.actions.size() != 2 && p.actions.size() != 3)
            || p.actions[0].card_name != "Ponder" || p.actions[1].card_name != "Preordain")
        { continue; }
        three |= p.actions.size() == 3 && p.actions[2].card_name == "Seething Song";
    }
    CHECK(three);
}

TEST_CASE("worldfire: searched Brainstorm keeps an optional blue bank on Skerry and Steam Vents")
{
    if (!EnvOn("MTG_WF_BRAINSTORM_BLUE_BANK")) { return; }
    WorldfireProvider prov;
    GameState s = WFTutorBase(0);
    s.m_provider = &prov;
    s.players[0].lands_played_this_turn = 1;
    WFPut(s, "Steam Vents", 54);
    WFPut(s, "Saprazzan Skerry", 42);
    s.battlefield.back().counters.Add(Counter::Type::Depletion, 2);
    s.players[0].hand = {WFCard("Brainstorm", 30), WFCard("Seething Song", 31)};
    const bool saved = g_searched_play;
    TurnSolver::SetSearchedPlay(true);
    const auto plans = TurnSolver::EnumerateMainPlans(s, true);
    TurnSolver::SetSearchedPlay(saved);
    bool ordinary = false, banked = false;
    for (const auto& p : plans)
    {
        if (p.actions.size() != 1 || p.actions[0].card_name != "Brainstorm") { continue; }
        ordinary |= p.tapmode_choice == 0;
        banked |= p.tapmode_choice == 2;
    }
    CHECK(ordinary);
    CHECK(banked);
    CHECK(ApplyWorldfireBrainstormBlueBank(s));
    CHECK(s.battlefield[0].tapped);
    CHECK_FALSE(s.battlefield[1].tapped);
    CHECK(s.floating_mana.blue == 1);
}

TEST_CASE("worldfire: blue bank also covers Brainstorm followed by Halberdier suspend")
{
    if (!EnvOn("MTG_WF_BRAINSTORM_BLUE_BANK")) { return; }
    WorldfireProvider prov;
    GameState s = WFTutorBase(0);
    s.m_provider = &prov;
    s.players[0].lands_played_this_turn = 1;
    WFPut(s, "Sandstone Needle", 38);
    s.battlefield.back().counters.Add(Counter::Type::Depletion, 2);
    WFPut(s, "Steam Vents", 54);
    WFPut(s, "Saprazzan Skerry", 44);
    s.battlefield.back().counters.Add(Counter::Type::Depletion, 2);
    s.players[0].hand = {WFCard("Brainstorm", 30), WFCard("Keldon Halberdier", 31)};
    const bool saved = g_searched_play;
    TurnSolver::SetSearchedPlay(true);
    const auto plans = TurnSolver::EnumerateMainPlans(s, true);
    TurnSolver::SetSearchedPlay(saved);
    bool ordinary = false, banked = false;
    for (const auto& p : plans)
    {
        if (p.actions.size() != 2 || p.actions[0].card_name != "Brainstorm"
            || p.actions[1].kind != Action::Kind::Suspend
            || p.actions[1].card_name != "Keldon Halberdier") { continue; }
        ordinary |= p.tapmode_choice == 0;
        banked |= p.tapmode_choice == 2;
    }
    CHECK(ordinary);
    CHECK(banked);
}

TEST_CASE("worldfire: Ponder keeps an optional Bazaar red bank")
{
    if (!EnvOn("MTG_WF_PONDER_BAZAAR_BANK")) { return; }
    WorldfireProvider prov;
    GameState s = WFTutorBase(0);
    s.m_provider = &prov;
    s.players[0].lands_played_this_turn = 1;
    WFPut(s, "Mercadian Bazaar", 21);
    s.battlefield.back().storage_counters = 2;
    WFPut(s, "Island", 9);
    WFPut(s, "Steam Vents", 54);
    s.players[0].hand = {WFCard("Ponder", 30), WFCard("Rift Bolt", 31),
                         WFCard("Personal Tutor", 32)};
    const bool saved = g_searched_play;
    TurnSolver::SetSearchedPlay(true);
    const auto plans = TurnSolver::EnumerateMainPlans(s, true);
    TurnSolver::SetSearchedPlay(saved);
    bool ordinary = false, banked = false;
    for (const auto& p : plans)
    {
        if (p.actions.size() != 1 || p.actions[0].card_name != "Ponder") { continue; }
        ordinary |= p.tapmode_choice == 0;
        banked |= p.tapmode_choice == 3;
    }
    CHECK(ordinary);
    CHECK(banked);
    CHECK(ApplyWorldfirePonderBazaarBank(s));
    CHECK(s.battlefield[0].tapped);
    CHECK(s.battlefield[0].storage_counters == 0);
    CHECK_FALSE(s.battlefield[1].tapped);
    CHECK_FALSE(s.battlefield[2].tapped);
    CHECK(s.floating_mana.red == 2);
}

TEST_CASE("worldfire: second Ponder can search a Vents and Skerry blue bank")
{
    if (!EnvOn("MTG_WF_PONDER_DOUBLE_BLUE_BANK", true)) { return; }
    WorldfireProvider prov;
    GameState s = WFTutorBase(0);
    s.m_provider = &prov;
    s.players[0].lands_played_this_turn = 1;
    WFPut(s, "Steam Vents", 54);
    WFPut(s, "Saprazzan Skerry", 42);
    s.battlefield.back().counters.Add(Counter::Type::Depletion, 2);
    s.players[0].hand = {WFCard("Ponder", 29), WFCard("Ponder", 30)};
    const bool saved = g_searched_play;
    TurnSolver::SetSearchedPlay(true);
    const auto plans = TurnSolver::EnumerateMainPlans(s, true);
    TurnSolver::SetSearchedPlay(saved);
    bool ordinary = false, banked = false;
    for (const auto& p : plans)
    {
        if (p.actions.size() != 1 || p.actions[0].card_name != "Ponder") { continue; }
        ordinary |= p.tapmode_choice == 0;
        banked |= p.tapmode_choice == 6;
    }
    CHECK(ordinary);
    CHECK(banked);
    const Card ponder = s.players[0].hand[0];
    {
        WorldfirePonderDoubleBlueBankScope bank(true);
        const SpellSubtypePayScope paying(&ponder);
        ManaPool available = AvailableManaPool(s);
        REQUIRE(TapForCostShared(s, ponder.m_mana_cost, false, &available, false));
    }
    CHECK(s.battlefield[0].tapped);
    CHECK(s.battlefield[1].tapped);
    CHECK(s.floating_mana.blue == 2);
}

TEST_CASE("worldfire: fetched Vents pays the first of two visible Ponders")
{
    if (!EnvOn("MTG_WF_PONDER_FETCHED_VENTS_BLUE", true)) { return; }
    WorldfireProvider prov;
    GameState s = WFTutorBase(0);
    s.m_provider = &prov;
    s.turn_number = 3;
    WFPut(s, "Saprazzan Skerry", 42);
    s.battlefield.back().counters.Add(Counter::Type::Depletion, 2);
    WFPut(s, "Mistrise Village", 23);
    s.players[0].hand = {WFCard("Ponder", 29), WFCard("Ponder", 30),
                         WFCard("Scalding Tarn", 60), WFCard("Flooded Strand", 61)};
    const bool saved = g_searched_play;
    TurnSolver::SetSearchedPlay(true);
    const auto plans = TurnSolver::EnumerateMainPlans(s, true);
    TurnSolver::SetSearchedPlay(saved);
    bool tarn_ordinary = false, tarn_vents = false;
    bool strand_ordinary = false, strand_vents = false;
    for (const auto& p : plans)
    {
        if (p.actions.size() != 1 || p.actions[0].card_name != "Ponder") { continue; }
        if (p.land_to_play == "Scalding Tarn")
        {
            tarn_ordinary |= p.tapmode_choice == 0;
            tarn_vents |= p.tapmode_choice == 8;
        }
        if (p.land_to_play == "Flooded Strand")
        {
            strand_ordinary |= p.tapmode_choice == 0;
            strand_vents |= p.tapmode_choice == 8;
        }
    }
    CHECK(tarn_ordinary);
    CHECK(tarn_vents);
    CHECK(strand_ordinary);
    CHECK(strand_vents);
    WFPut(s, "Steam Vents", 54);
    const Card ponder = s.players[0].hand[0];
    {
        WorldfirePonderFetchedVentsBlueScope bank(true);
        const SpellSubtypePayScope paying(&ponder);
        ManaPool available = AvailableManaPool(s);
        REQUIRE(TapForCostShared(s, ponder.m_mana_cost, false, &available, false));
    }
    CHECK_FALSE(s.battlefield[0].tapped);
    CHECK_FALSE(s.battlefield[1].tapped);
    CHECK(s.battlefield[2].tapped);
}

TEST_CASE("worldfire: Bazaar pays a red suspend while Vents stays blue for Ponder")
{
    if (!EnvOn("MTG_WF_BAZAAR_SUSPEND_BLUE_BANK", true)) { return; }
    WorldfireProvider prov;
    for (bool play_vents : {false, true})
    {
        GameState s = WFTutorBase(0);
        s.m_provider = &prov;
        WFPut(s, "Mercadian Bazaar", 22);
        s.battlefield.back().storage_counters = 3;
        if (!play_vents) { WFPut(s, "Steam Vents", 54); }
        s.players[0].hand = {WFCard("Seething Song", 1), WFCard("Irencrag Feat", 2),
                             WFCard("Ponder", 3), WFCard("Keldon Halberdier", 4)};
        TurnSolver::Plan plan;
        plan.land_decided = true;
        if (play_vents) { plan.land_to_play = "Steam Vents"; }
        for (const auto& [kind, name] : {
                 std::pair{Action::Kind::CastFromHand, "Seething Song"},
                 std::pair{Action::Kind::CastFromHand, "Irencrag Feat"},
                 std::pair{Action::Kind::CastFromHand, "Ponder"},
                 std::pair{Action::Kind::Suspend, "Keldon Halberdier"}})
        {
            Action a; a.kind = kind; a.card_name = name; plan.actions.push_back(a);
        }
        REQUIRE(WorldfireBazaarSuspendBlueBankPlan(s, plan));
        TurnSolver::Plan undecided = plan;
        undecided.land_decided = false;
        CHECK_FALSE(WorldfireBazaarSuspendBlueBankPlan(s, undecided));
        if (play_vents) { WFPut(s, "Steam Vents", 54); }
        {
            WorldfireBazaarSuspendBankScope bank(true);
            ApplySuspend(s, 0, "Keldon Halberdier");
        }
        REQUIRE(s.players[0].suspended_cards.size() == 1);
        CHECK(s.battlefield[0].tapped);
        CHECK_FALSE(s.battlefield[1].tapped);
        CHECK(s.floating_mana.red == 2);
    }
}

TEST_CASE("worldfire: searched Ponder payment can use Bloom blue for a visible second blue spell")
{
    if (!EnvOn("MTG_WF_PONDER_BLOOM_BLUE_PAY", true)) { return; }
    WorldfireProvider prov;
    GameState s = WFTutorBase(0);
    s.m_provider = &prov;
    s.players[0].lands_played_this_turn = 1;
    WFPut(s, "Island", 9);
    WFPut(s, "Lotus Bloom", 14);
    s.players[0].hand = {WFCard("Ponder", 30), WFCard("Brainstorm", 31)};
    // Runtime hand cards can omit the printed mana cost; the axis must use
    // the database definition when counting visible blue spells.
    s.players[0].hand[1].m_mana_cost = ManaCost{};
    const bool saved = g_searched_play;
    TurnSolver::SetSearchedPlay(true);
    const auto plans = TurnSolver::EnumerateMainPlans(s, true);
    TurnSolver::SetSearchedPlay(saved);
    bool ordinary = false, bloom_blue = false;
    for (const auto& p : plans)
    {
        if (p.actions.size() != 1 || p.actions[0].card_name != "Ponder") { continue; }
        ordinary |= p.tapmode_choice == 0;
        bloom_blue |= p.tapmode_choice == 4;
    }
    CHECK(ordinary);
    CHECK(bloom_blue);

    if (EnvOn("MTG_WF_TARN_PONDER_BLOOM_BLUE_PAY", true))
    {
        GameState tarn_state = s;
        tarn_state.players[0].lands_played_this_turn = 0;
        tarn_state.players[0].hand.push_back(WFCard("Scalding Tarn", 32));
        TurnSolver::SetSearchedPlay(true);
        const auto tarn_plans = TurnSolver::EnumerateMainPlans(tarn_state, true);
        TurnSolver::SetSearchedPlay(saved);
        bool tarn_bloom_blue = false;
        for (const auto& p : tarn_plans)
        {
            tarn_bloom_blue |= p.land_to_play == "Scalding Tarn"
                && p.actions.size() == 1 && p.actions[0].card_name == "Ponder"
                && p.tapmode_choice == 4;
        }
        CHECK(tarn_bloom_blue);
    }

    const Card ponder = s.players[0].hand[0];
    const SpellSubtypePayScope paying(&ponder);
    const ScriptedTapMode mode(4);
    s.scripted_early_ondemand_crack = true;
    ManaPool available = AvailableManaPool(s);
    CHECK(TapForCostShared(s, ponder.m_mana_cost, false, &available, false));
    CHECK(s.battlefield.size() == 1);
    CHECK(s.battlefield[0].card.m_name == "Island");
    CHECK_FALSE(s.battlefield[0].tapped);
    CHECK(s.floating_mana.blue == 2);
    CHECK_FALSE(s.scripted_early_ondemand_crack);
}

TEST_CASE("worldfire: Ponder can bank Bloom white while Mistrise pays blue")
{
    if (!EnvOn("MTG_WF_PONDER_BLOOM_WHITE_PAY", true)) { return; }
    WorldfireProvider prov;
    GameState s = WFTutorBase(0);
    s.m_provider = &prov;
    s.players[0].lands_played_this_turn = 1;
    WFPut(s, "Sandstone Needle", 9);
    s.battlefield.back().counters.Add(Counter::Type::Depletion, 2);
    WFPut(s, "Lotus Bloom", 14);
    WFPut(s, "Mistrise Village", 23);
    s.players[0].hand = {WFCard("Seething Song", 30), WFCard("Irencrag Feat", 31),
                         WFCard("Worldfire", 32), WFCard("Personal Tutor", 33),
                         WFCard("Brainstorm", 34), WFCard("Ponder", 35),
                         WFCard("Ponder", 36)};
    const bool saved = g_searched_play;
    TurnSolver::SetSearchedPlay(true);
    const auto plans = TurnSolver::EnumerateMainPlans(s, true);
    TurnSolver::SetSearchedPlay(saved);
    bool white_bank = false;
    for (const auto& p : plans)
    {
        white_bank |= p.land_to_play.empty() && p.actions.size() == 1
            && p.actions[0].card_name == "Ponder" && p.tapmode_choice == 7;
    }
    CHECK(white_bank);

    const Card ponder = s.players[0].hand[5];
    const SpellSubtypePayScope paying(&ponder);
    const ScriptedTapMode mode(7);
    s.scripted_early_ondemand_crack = true;
    ManaPool available = AvailableManaPool(s);
    CHECK(TapForCostShared(s, ponder.m_mana_cost, false, &available, false));
    CHECK(s.battlefield.size() == 2);
    CHECK(s.battlefield[0].card.m_name == "Sandstone Needle");
    CHECK_FALSE(s.battlefield[0].tapped);
    CHECK(s.battlefield[1].card.m_name == "Mistrise Village");
    CHECK(s.battlefield[1].tapped);
    CHECK(s.floating_mana.white == 3);
    CHECK_FALSE(s.scripted_early_ondemand_crack);
}

TEST_CASE("worldfire: Brainstorm can bank Bloom white while Mistrise pays blue")
{
    if (!EnvOn("MTG_WF_BRAINSTORM_BLOOM_WHITE_PAY", true)) { return; }
    WorldfireProvider prov;
    GameState s = WFTutorBase(0);
    s.m_provider = &prov;
    s.players[0].lands_played_this_turn = 1;
    WFPut(s, "Sandstone Needle", 9);
    s.battlefield.back().counters.Add(Counter::Type::Depletion, 2);
    WFPut(s, "Lotus Bloom", 14);
    WFPut(s, "Mistrise Village", 23);
    s.players[0].hand = {WFCard("Seething Song", 30), WFCard("Irencrag Feat", 31),
                         WFCard("Worldfire", 32), WFCard("Personal Tutor", 33),
                         WFCard("Brainstorm", 34), WFCard("Ponder", 35),
                         WFCard("Ponder", 36)};
    const bool saved = g_searched_play;
    TurnSolver::SetSearchedPlay(true);
    const auto plans = TurnSolver::EnumerateMainPlans(s, true);
    TurnSolver::SetSearchedPlay(saved);
    bool white_bank = false;
    for (const auto& p : plans)
    {
        white_bank |= p.land_to_play.empty() && p.actions.size() == 1
            && p.actions[0].card_name == "Brainstorm" && p.tapmode_choice == 7;
    }
    CHECK(white_bank);

    const Card brainstorm = s.players[0].hand[4];
    const SpellSubtypePayScope paying(&brainstorm);
    const ScriptedTapMode mode(7);
    s.scripted_early_ondemand_crack = true;
    ManaPool available = AvailableManaPool(s);
    CHECK(TapForCostShared(s, brainstorm.m_mana_cost, false, &available, false));
    CHECK(s.battlefield.size() == 2);
    CHECK(s.battlefield[0].card.m_name == "Sandstone Needle");
    CHECK_FALSE(s.battlefield[0].tapped);
    CHECK(s.battlefield[1].card.m_name == "Mistrise Village");
    CHECK(s.battlefield[1].tapped);
    CHECK(s.floating_mana.white == 3);
    CHECK_FALSE(s.scripted_early_ondemand_crack);
}

TEST_CASE("worldfire: Bloom red bank pays suspend without tapping Vents")
{
    if (!EnvOn("MTG_WF_BLOOM_RED_BANK", true)) { return; }
    WorldfireProvider prov;
    GameState s = WFTutorBase(0);
    s.m_provider = &prov;
    s.turn_number = 4;
    s.deck_has_ondemand_sac = true;
    WFPut(s, "Mercadian Bazaar", 21);
    s.battlefield.back().storage_counters = 2;
    WFPut(s, "Steam Vents", 55);
    WFPut(s, "Lotus Bloom", 16);
    s.players[0].hand = {WFCard("Worldfire", 29), WFCard("Ponder", 30),
                         WFCard("Irencrag Feat", 31), WFCard("Rift Bolt", 32)};
    CHECK(ApplyWorldfireBloomRedBank(s));
    CHECK(s.battlefield.size() == 2);
    CHECK_FALSE(s.battlefield[0].tapped);
    CHECK_FALSE(s.battlefield[1].tapped);
    CHECK(s.floating_mana.red == 3);
    ApplySuspend(s, 0, "Rift Bolt");
    REQUIRE(s.players[0].suspended_cards.size() == 1);
    CHECK(s.floating_mana.red == 2);
    CHECK_FALSE(s.battlefield[0].tapped);
    CHECK_FALSE(s.battlefield[1].tapped);  // Vents's blue is still available for Ponder.
}

TEST_CASE("worldfire: two red suspends and a blue cantrip offer a Bloom-red plan sibling")
{
    if (!EnvOn("MTG_WF_BLOOM_RED_BANK", true)
        || !EnvOn("MTG_WF_BLOOM_RED_DOUBLE_SUSPEND", true)) { return; }
    WorldfireProvider prov;
    for (const char* cantrip_name : {"Preordain", "Ponder"})
    {
        GameState s = WFTutorBase(0);
        s.m_provider = &prov;
        s.deck_has_ondemand_sac = true;
        s.players[0].lands_played_this_turn = 1;
        WFPut(s, "Steam Vents", 54);
        WFPut(s, "Lotus Bloom", 14);
        s.players[0].hand = {WFCard(cantrip_name, 30), WFCard("Keldon Halberdier", 31),
                             WFCard("Keldon Halberdier", 32)};
        const bool saved = g_searched_play;
        TurnSolver::SetSearchedPlay(true);
        const auto plans = TurnSolver::EnumerateMainPlans(s, true);
        TurnSolver::SetSearchedPlay(saved);
        bool ordinary = false, banked = false;
        for (const auto& p : plans)
        {
            bool cantrip = false;
            int suspends = 0;
            for (const Action& a : p.actions)
            {
                cantrip |= a.kind == Action::Kind::CastFromHand && a.card_name == cantrip_name;
                suspends += a.kind == Action::Kind::Suspend
                    && (a.card_name == "Keldon Halberdier" || a.card_name == "Rift Bolt");
            }
            if (!cantrip || suspends < 2) { continue; }
            ordinary |= p.tapmode_choice == 0;
            banked |= p.tapmode_choice == 5;
        }
        CHECK(ordinary);
        CHECK(banked);
    }
}

TEST_CASE("worldfire: Ponder before Overmaster can bank Bloom red for a visible Brainstorm")
{
    if (!EnvOn("MTG_WF_BLOOM_RED_BANK", true)
        || !EnvOn("MTG_WF_PONDER_OVERMASTER_BLOOM_RED_BANK", true)) { return; }
    WorldfireProvider prov;
    GameState s = WFTutorBase(0);
    s.m_provider = &prov;
    s.deck_has_ondemand_sac = true;
    s.players[0].lands_played_this_turn = 1;
    WFPut(s, "Steam Vents", 54);
    WFPut(s, "Island", 9);
    WFPut(s, "Lotus Bloom", 16);
    s.players[0].hand = {WFCard("Ponder", 30), WFCard("Overmaster", 31),
                         WFCard("Brainstorm", 32)};
    auto has_banked = [&]()
    {
        const bool saved = g_searched_play;
        TurnSolver::SetSearchedPlay(true);
        const auto plans = TurnSolver::EnumerateMainPlans(s, true);
        TurnSolver::SetSearchedPlay(saved);
        bool ordinary = false, banked = false;
        for (const auto& p : plans)
        {
            if (p.actions.size() != 2
                || p.actions[0].kind != Action::Kind::CastFromHand
                || p.actions[0].card_name != "Ponder"
                || p.actions[1].kind != Action::Kind::CastFromHand
                || p.actions[1].card_name != "Overmaster") { continue; }
            ordinary |= p.tapmode_choice == 0;
            banked |= p.tapmode_choice == 5;
        }
        CHECK(ordinary);
        return banked;
    };
    CHECK(has_banked());
    s.players[0].hand.pop_back();
    CHECK_FALSE(has_banked());
}

TEST_CASE("worldfire: visible Feat offers Bloom red for one suspend and Ponder")
{
    if (!EnvOn("MTG_WF_BLOOM_RED_BANK", true)
        || !EnvOn("MTG_WF_BLOOM_RED_VISIBLE_FEAT", true)) { return; }
    WorldfireProvider prov;
    GameState s = WFTutorBase(0);
    s.m_provider = &prov;
    s.deck_has_ondemand_sac = true;
    s.players[0].lands_played_this_turn = 1;
    WFPut(s, "Steam Vents", 54);
    WFPut(s, "Lotus Bloom", 14);
    s.players[0].hand = {WFCard("Ponder", 30), WFCard("Keldon Halberdier", 31),
                         WFCard("Irencrag Feat", 32), WFCard("Brainstorm", 33)};
    const bool saved = g_searched_play;
    TurnSolver::SetSearchedPlay(true);
    const auto plans = TurnSolver::EnumerateMainPlans(s, true);
    TurnSolver::SetSearchedPlay(saved);
    bool ordinary = false, banked = false, blue_banked = false;
    for (const auto& p : plans)
    {
        if (p.actions.size() != 2) { continue; }
        bool ponder = false, suspend = false;
        for (const Action& a : p.actions)
        {
            ponder |= a.kind == Action::Kind::CastFromHand && a.card_name == "Ponder";
            suspend |= a.kind == Action::Kind::Suspend && a.card_name == "Keldon Halberdier";
        }
        if (!ponder || !suspend) { continue; }
        ordinary |= p.tapmode_choice == 0;
        banked |= p.tapmode_choice == 5;
        blue_banked |= p.tapmode_choice == 4;
    }
    CHECK(ordinary);
    CHECK(banked);
    CHECK_FALSE(blue_banked);
}

TEST_CASE("worldfire: two Skerries keep Bloom red for Ponder into Song and Feat")
{
    if (!EnvOn("MTG_WF_PONDER_BLOOM_BLUE_PAY", true)
        || !EnvOn("MTG_WF_SKERRY_PONDER_BLUE_SKIP", true)) { return; }
    WorldfireProvider prov;
    GameState s = WFTutorBase(0);
    s.m_provider = &prov;
    s.deck_has_ondemand_sac = true;
    s.players[0].lands_played_this_turn = 1;
    WFPut(s, "Steam Vents", 54);
    for (int id : {42, 43})
    {
        WFPut(s, "Saprazzan Skerry", id);
        s.battlefield.back().counters.Add(Counter::Type::Depletion, 2);
    }
    WFPut(s, "Lotus Bloom", 16);
    s.players[0].hand = {WFCard("Ponder", 30), WFCard("Brainstorm", 31),
                         WFCard("Seething Song", 32), WFCard("Irencrag Feat", 33),
                         WFCard("Worldfire", 34)};
    const bool saved = g_searched_play;
    TurnSolver::SetSearchedPlay(true);
    const auto plans = TurnSolver::EnumerateMainPlans(s, true);
    TurnSolver::SetSearchedPlay(saved);
    bool ordinary = false, bloom_blue = false;
    for (const auto& p : plans)
    {
        if (!p.land_to_play.empty() || p.actions.size() != 1
            || p.actions[0].kind != Action::Kind::CastFromHand
            || p.actions[0].card_name != "Ponder") { continue; }
        ordinary |= p.tapmode_choice == 0;
        bloom_blue |= p.tapmode_choice == 4;
    }
    CHECK(ordinary);
    CHECK_FALSE(bloom_blue);
}

TEST_CASE("worldfire: Bloom-red plan pays three suspends before Ponder")
{
    WorldfireProvider prov;
    GameState s = WFTutorBase(0);
    s.m_provider = &prov;
    s.turn_number = 4;
    s.deck_has_ondemand_sac = true;
    s.players[0].lands_played_this_turn = 1;
    WFPut(s, "Steam Vents", 55);
    WFPut(s, "Steam Vents", 54);
    WFPut(s, "Lotus Bloom", 16);
    s.battlefield.back().entered_this_turn = true;
    for (int i = 0; i < 5; ++i) { WFPut(s, "Mountain", 300 + i, 1); }
    s.players[0].hand = {WFCard("Seething Song", 0), WFCard("Irencrag Feat", 1),
                         WFCard("Worldfire", 2), WFCard("Rift Bolt", 3),
                         WFCard("Keldon Halberdier", 4), WFCard("Keldon Halberdier", 5),
                         WFCard("Ponder", 6), WFCard("Lotus Bloom", 7),
                         WFCard("Seething Song", 8)};
    s.players[0].library = Library{};
    for (const char* name : {"Island", "Mountain", "Island", "Mountain"})
    { s.players[0].library.push_back(WFCard(name, static_cast<int>(200 + s.players[0].library.size()))); }
    const bool saved = g_searched_play;
    TurnSolver::SetSearchedPlay(true);
    const auto plans = TurnSolver::EnumerateMainPlans(s, true);
    TurnSolver::SetSearchedPlay(saved);
    int banked = 0, paid = 0, dropped = 0;
    std::vector<std::pair<int, int>> ordinary_ponder, banked_ponder;
    for (const auto& candidate : plans)
    {
        if (candidate.actions.size() != 4) { continue; }
        int suspends = 0;
        bool cantrip = false;
        int ponder_keep = -1;
        for (const Action& a : candidate.actions)
        {
            suspends += a.kind == Action::Kind::Suspend
                && (a.card_name == "Keldon Halberdier" || a.card_name == "Rift Bolt");
            cantrip |= a.kind == Action::Kind::CastFromHand && a.card_name == "Ponder";
            if (a.kind == Action::Kind::CastFromHand && a.card_name == "Ponder")
            { ponder_keep = a.ponder_keep; }
        }
        if (suspends != 3 || !cantrip) { continue; }
        if (candidate.tapmode_choice == 0)
        {
            ordinary_ponder.emplace_back(candidate.ponder_choice, ponder_keep);
            if (EnvOn("MTG_WF_TRIPLE_SUSPEND_BLUE_BANK", true))
            {
                CHECK(candidate.land_decided);
                TurnSolver::Plan undecided = candidate;
                undecided.land_decided = false;
                CHECK_FALSE(WorldfireTripleSuspendBlueBankPlan(s, undecided));
                GameState trial = s;
                TurnSolver::ApplyPlan(trial, candidate, true);
                CHECK(std::none_of(trial.players[0].hand.begin(), trial.players[0].hand.end(),
                                   [](const Card& c) { return c.m_name == "Ponder"; }));
            }
        }
        if (candidate.tapmode_choice != 5) { continue; }
        banked_ponder.emplace_back(candidate.ponder_choice, ponder_keep);
        ++banked;
        GameState trial = s;
        TurnSolver::ApplyPlan(trial, candidate, true);
        const bool ponder_left = std::any_of(trial.players[0].hand.begin(), trial.players[0].hand.end(),
                                             [](const Card& c) { return c.m_name == "Ponder"; });
        if (ponder_left) { ++dropped; } else { ++paid; }
    }
    INFO("banked=", banked, " paid=", paid, " dropped=", dropped);
    CHECK(banked > 0);
    CHECK(dropped == 0);
    std::sort(ordinary_ponder.begin(), ordinary_ponder.end());
    ordinary_ponder.erase(std::unique(ordinary_ponder.begin(), ordinary_ponder.end()), ordinary_ponder.end());
    std::sort(banked_ponder.begin(), banked_ponder.end());
    banked_ponder.erase(std::unique(banked_ponder.begin(), banked_ponder.end()), banked_ponder.end());
    CHECK(ordinary_ponder == banked_ponder);
    TurnSolver::Plan p;
    p.tapmode_choice = 5;
    for (int i = 3; i < 6; ++i)
    {
        Action a; a.kind = Action::Kind::Suspend;
        a.card_name = s.players[0].hand[static_cast<std::size_t>(i)].m_name;
        a.hand_index = i;
        a.cost = WFDef(a.card_name.str()).params.suspend_cost.value();
        p.actions.push_back(a);
    }
    Action ponder; ponder.kind = Action::Kind::CastFromHand;
    ponder.card_name = "Ponder"; ponder.hand_index = 6;
    p.actions.push_back(ponder);
    TurnSolver::ApplyPlan(s, p, true);
    CHECK(s.players[0].suspended_cards.size() == 3);
    CHECK(std::none_of(s.players[0].hand.begin(), s.players[0].hand.end(),
                       [](const Card& c) { return c.m_name == "Ponder"; }));
}

TEST_CASE("worldfire: Bloom-blue Ponder line can keep blue through a Halberdier payment")
{
    if (!EnvOn("MTG_WF_PONDER_BLOOM_BLUE_PAY", true)
        || !EnvOn("MTG_WF_HALBERDIER_BLUE_RESERVE", true)) { return; }
    WorldfireProvider prov;
    GameState s = WFTutorBase(0);
    s.m_provider = &prov;
    WFPut(s, "Island", 9);
    WFPut(s, "Sandstone Needle", 38);
    WFPut(s, "Lotus Bloom", 14);
    WFPut(s, "Lotus Bloom", 15);
    const Card ponder = WFCard("Ponder", 30);
    const Card halberdier = WFCard("Keldon Halberdier", 10);
    const Card brainstorm = WFCard("Brainstorm", 31);
    s.players[0].hand = {ponder, halberdier, brainstorm};
    const ScriptedTapMode mode(4);
    s.scripted_early_ondemand_crack = true;
    {
        const SpellSubtypePayScope paying(&ponder);
        ManaPool available = AvailableManaPool(s);
        REQUIRE(TapForCostShared(s, ponder.m_mana_cost, false, &available, false));
    }
    CHECK_FALSE(s.scripted_early_ondemand_crack);
    CHECK(s.floating_mana.blue == 2);
    s.players[0].hand = {halberdier, brainstorm};
    {
        const SpellSubtypePayScope paying(&halberdier);
        ManaPool available = AvailableManaPool(s);
        REQUIRE(TapForCostShared(s, halberdier.m_mana_cost, true, &available, false));
    }
    CHECK_FALSE(s.battlefield[0].tapped);   // Island remains for Brainstorm
    CHECK(s.floating_mana.blue >= 1);
    CHECK(s.battlefield.size() == 2);       // both Blooms spent on demand
}

TEST_CASE("worldfire: three Needles pay Halberdier while two floated blue pay Tutors")
{
    if (!EnvOn("MTG_WF_HALBERDIER_FLOAT_BLUE", true)) { return; }
    WorldfireProvider prov;
    GameState s = WFTutorBase(0);
    s.m_provider = &prov;
    for (int id = 38; id <= 40; ++id)
    {
        WFPut(s, "Sandstone Needle", id);
        s.battlefield.back().counters.Add(Counter::Type::Depletion, 2);
    }
    s.floating_mana.blue = 2;
    const Card halberdier = WFCard("Keldon Halberdier", 10);
    const Card tutor1 = WFCard("Personal Tutor", 51);
    const Card tutor2 = WFCard("Personal Tutor", 52);
    s.players[0].hand = {halberdier, tutor1, tutor2};
    {
        const SpellSubtypePayScope paying(&halberdier);
        ManaPool available = AvailableManaPool(s);
        REQUIRE(TapForCostShared(s, halberdier.m_mana_cost, true, &available, false));
    }
    CHECK(s.floating_mana.blue == 2);
    CHECK(s.battlefield[0].tapped);
    CHECK(s.battlefield[1].tapped);
    CHECK(s.battlefield[2].tapped);
    for (const Card& tutor : {tutor1, tutor2})
    {
        const SpellSubtypePayScope paying(&tutor);
        ManaPool available = AvailableManaPool(s);
        REQUIRE(TapForCostShared(s, tutor.m_mana_cost, false, &available, false));
    }
    CHECK(s.floating_mana.blue == 0);
}

TEST_CASE("worldfire: Halberdier banks two blue with Needle Skerry and Vents")
{
    if (!EnvOn("MTG_WF_HALBERDIER_FLOAT_BLUE", true)
        || !EnvOn("MTG_WF_HALBERDIER_DOUBLE_BLUE_BANK", true)) { return; }
    WorldfireProvider prov;
    GameState s = WFTutorBase(0);
    s.m_provider = &prov;
    WFPut(s, "Sandstone Needle", 38);
    s.battlefield.back().counters.Add(Counter::Type::Depletion, 2);
    WFPut(s, "Saprazzan Skerry", 42);
    s.battlefield.back().counters.Add(Counter::Type::Depletion, 2);
    WFPut(s, "Steam Vents", 54);
    s.floating_mana.blue = 2;
    const Card halberdier = WFCard("Keldon Halberdier", 10);
    const Card brainstorm = WFCard("Brainstorm", 31);
    const Card song = WFCard("Seething Song", 32);
    s.players[0].hand = {halberdier, brainstorm, song};
    const ScriptedTapMode mode(4);
    {
        const SpellSubtypePayScope paying(&halberdier);
        ManaPool available = AvailableManaPool(s);
        REQUIRE(TapForCostShared(s, halberdier.m_mana_cost, true, &available, false));
    }
    CHECK(s.floating_mana.blue == 2);
    CHECK(s.battlefield[0].tapped);
    CHECK(s.battlefield[1].tapped);
    CHECK(s.battlefield[2].tapped);
    {
        const SpellSubtypePayScope paying(&brainstorm);
        ManaPool available = AvailableManaPool(s);
        CHECK(TapForCostShared(s, brainstorm.m_mana_cost, false, &available, false));
    }
}

TEST_CASE("worldfire: Skerry pays Halberdier generic to preserve red for Feat")
{
    if (!EnvOn("MTG_WF_HALBERDIER_FLOAT_RED", true)) { return; }
    WorldfireProvider prov;
    GameState s = WFTutorBase(0);
    s.m_provider = &prov;
    WFPut(s, "Saprazzan Skerry", 42);
    s.battlefield.back().counters.Add(Counter::Type::Depletion, 2);
    s.floating_mana.red = 7;
    const Card halberdier = WFCard("Keldon Halberdier", 10);
    const Card feat = WFCard("Irencrag Feat", 57);
    s.players[0].hand = {halberdier, feat};
    {
        const SpellSubtypePayScope paying(&halberdier);
        ManaPool available = AvailableManaPool(s);
        REQUIRE(TapForCostShared(s, halberdier.m_mana_cost, true, &available, false));
    }
    CHECK(s.battlefield[0].tapped);
    CHECK(s.floating_mana.red >= 3);
    CHECK(s.floating_mana.blue >= 1);
    {
        const SpellSubtypePayScope paying(&feat);
        ManaPool available = AvailableManaPool(s);
        CHECK(TapForCostShared(s, feat.m_mana_cost, false, &available, false));
    }
}

TEST_CASE("worldfire: Skerry preserves Feat red between two Halberdiers")
{
    if (!EnvOn("MTG_WF_HALBERDIER_FLOAT_RED", true)
        || !EnvOn("MTG_WF_TWO_HALBERDIERS_FEAT_BANK", true)) { return; }
    WorldfireProvider prov;
    GameState s = WFTutorBase(0);
    s.m_provider = &prov;
    WFPut(s, "Saprazzan Skerry", 42);
    s.battlefield.back().counters.Add(Counter::Type::Depletion, 2);
    WFPut(s, "Island", 9, 0, true);
    s.floating_mana.red = 7;
    const Card first = WFCard("Keldon Halberdier", 10);
    const Card second = WFCard("Keldon Halberdier", 11);
    const Card feat = WFCard("Irencrag Feat", 57);
    s.players[0].hand = {first, second, feat, WFCard("Worldfire", 60)};
    {
        const SpellSubtypePayScope paying(&first);
        ManaPool available = AvailableManaPool(s);
        REQUIRE(TapForCostShared(s, first.m_mana_cost, true, &available, false));
    }
    CHECK(s.battlefield[0].tapped);
    CHECK(s.floating_mana.red >= 3);
    CHECK(s.floating_mana.blue >= 1);
    s.players[0].hand = {second, feat, WFCard("Worldfire", 60)};
    {
        const SpellSubtypePayScope paying(&feat);
        ManaPool available = AvailableManaPool(s);
        REQUIRE(TapForCostShared(s, feat.m_mana_cost, false, &available, false));
    }
    s.floating_mana.red += 7; // Resolve Irencrag Feat's ritual mana.
    s.players[0].hand = {second, WFCard("Worldfire", 60)};
    {
        const SpellSubtypePayScope paying(&second);
        ManaPool available = AvailableManaPool(s);
        CHECK(TapForCostShared(s, second.m_mana_cost, true, &available, false));
    }
}

TEST_CASE("worldfire: red three-mana spell preserves Bloom blue for a visible cantrip")
{
    if (!EnvOn("MTG_WF_CANTRIP_BLUE_RESERVE", true)) { return; }
    WorldfireProvider prov;
    for (const char* red_name : {"Seething Song", "Rift Bolt"})
    {
        GameState s = WFTutorBase(0);
        s.m_provider = &prov;
        for (int id = 38; id <= 39; ++id)
        {
            WFPut(s, "Sandstone Needle", id);
            s.battlefield.back().counters.Add(Counter::Type::Depletion, 2);
        }
        s.floating_mana.blue = 2;
        const Card red = WFCard(red_name, 50);
        const Card brainstorm = WFCard("Brainstorm", 51);
        const Card feat = WFCard("Irencrag Feat", 52);
        s.players[0].hand = {red, brainstorm, feat};
        {
            const SpellSubtypePayScope paying(&red);
            ManaPool available = AvailableManaPool(s);
            REQUIRE(TapForCostShared(s, red.m_mana_cost, false, &available, false));
        }
        CHECK(s.floating_mana.blue >= 1);
        const bool needle_tapped = s.battlefield[0].tapped || s.battlefield[1].tapped;
        CHECK(needle_tapped);
        const SpellSubtypePayScope paying(&brainstorm);
        ManaPool available = AvailableManaPool(s);
        CHECK(TapForCostShared(s, brainstorm.m_mana_cost, false, &available, false));
    }
}

TEST_CASE("worldfire: Feat can pay red lands and leave floated blue for Personal Tutor")
{
    if (!EnvOn("MTG_WF_TUTOR_BLUE_RESERVE", true)) { return; }
    WorldfireProvider prov;
    GameState s = WFTutorBase(0);
    s.m_provider = &prov;
    WFPut(s, "Sandstone Needle", 38);
    s.battlefield.back().counters.Add(Counter::Type::Depletion, 2);
    WFPut(s, "Sandstone Needle", 39);
    s.battlefield.back().counters.Add(Counter::Type::Depletion, 2);
    s.floating_mana.blue = 1;
    s.spells_cast_this_turn = 3;
    const Card feat = WFCard("Irencrag Feat", 50);
    const Card tutor = WFCard("Personal Tutor", 51);
    s.players[0].hand = {feat, tutor};
    {
        const SpellSubtypePayScope paying(&feat);
        ManaPool available = AvailableManaPool(s);
        REQUIRE(TapForCostShared(s, feat.m_mana_cost, false, &available, false));
    }
    CHECK(s.floating_mana.blue == 1);
    CHECK(s.battlefield[0].tapped);
    CHECK(s.battlefield[1].tapped);
    s.players[0].hand = {tutor};
    {
        const SpellSubtypePayScope paying(&tutor);
        ManaPool available = AvailableManaPool(s);
        REQUIRE(TapForCostShared(s, tutor.m_mana_cost, false, &available, false));
    }
}

TEST_CASE("worldfire: Song can pay red lands and leave floated blue for Personal Tutor")
{
    if (!EnvOn("MTG_WF_TUTOR_BLUE_RESERVE", true)) { return; }
    WorldfireProvider prov;
    GameState s = WFTutorBase(0);
    s.m_provider = &prov;
    WFPut(s, "Sandstone Needle", 38);
    s.battlefield.back().counters.Add(Counter::Type::Depletion, 2);
    WFPut(s, "Sandstone Needle", 39);
    s.battlefield.back().counters.Add(Counter::Type::Depletion, 2);
    s.floating_mana.blue = 2;
    s.spells_cast_this_turn = 3;
    const Card song = WFCard("Seething Song", 50);
    const Card tutor = WFCard("Personal Tutor", 51);
    s.players[0].hand = {song, tutor};
    {
        const SpellSubtypePayScope paying(&song);
        ManaPool available = AvailableManaPool(s);
        REQUIRE(TapForCostShared(s, song.m_mana_cost, false, &available, false));
    }
    CHECK(s.floating_mana.blue >= 1);
    s.players[0].hand = {tutor};
    {
        const SpellSubtypePayScope paying(&tutor);
        ManaPool available = AvailableManaPool(s);
        REQUIRE(TapForCostShared(s, tutor.m_mana_cost, false, &available, false));
    }
}

TEST_CASE("worldfire: Song after suspended Bolt and Ponder leaves blue for Personal Tutor")
{
    if (!EnvOn("MTG_WF_EARLY_TUTOR_BLUE_RESERVE", true)) { return; }
    WorldfireProvider prov;
    GameState s = WFTutorBase(0);
    s.m_provider = &prov;
    WFPut(s, "Sandstone Needle", 38);
    s.battlefield.back().counters.Add(Counter::Type::Depletion, 2);
    WFPut(s, "Mercadian Bazaar", 20);
    WFPut(s, "Mercadian Bazaar", 21);
    s.floating_mana.blue = 2;
    s.spells_cast_this_turn = 2; // Rift Bolt resolved from suspend, then Ponder was cast.
    const Card song = WFCard("Seething Song", 50);
    const Card tutor = WFCard("Personal Tutor", 51);
    s.players[0].hand = {song, tutor};
    {
        const SpellSubtypePayScope paying(&song);
        ManaPool available = AvailableManaPool(s);
        REQUIRE(TapForCostShared(s, song.m_mana_cost, false, &available, false));
    }
    CHECK(s.floating_mana.blue >= 1);
    CHECK(s.battlefield[0].tapped);
    s.players[0].hand = {tutor};
    {
        const SpellSubtypePayScope paying(&tutor);
        ManaPool available = AvailableManaPool(s);
        CHECK(TapForCostShared(s, tutor.m_mana_cost, false, &available, false));
    }
}

TEST_CASE("worldfire: Song keeps Bloom blue for Mystical Tutor after a cantrip sequence")
{
    if (!EnvOn("MTG_WF_MYSTICAL_BLUE_RESERVE", true)) { return; }
    WorldfireProvider prov;
    GameState s = WFTutorBase(0);
    s.m_provider = &prov;
    WFPut(s, "Sandstone Needle", 39);
    s.battlefield.back().counters.Add(Counter::Type::Depletion, 2);
    WFPut(s, "Mercadian Bazaar", 21);
    s.battlefield.back().storage_counters = 2;
    s.floating_mana.blue = 1;
    s.spells_cast_this_turn = 3;
    const Card song = WFCard("Seething Song", 50);
    const Card tutor = WFCard("Mystical Tutor", 51);
    s.players[0].hand = {song, tutor};
    {
        const SpellSubtypePayScope paying(&song);
        ManaPool available = AvailableManaPool(s);
        REQUIRE(TapForCostShared(s, song.m_mana_cost, false, &available, false));
    }
    CHECK(s.floating_mana.blue == 1);
    s.players[0].hand = {tutor};
    {
        const SpellSubtypePayScope paying(&tutor);
        ManaPool available = AvailableManaPool(s);
        CHECK(TapForCostShared(s, tutor.m_mana_cost, false, &available, false));
    }
}

TEST_CASE("worldfire: second Song keeps floated blue for two cantrips")
{
    if (!EnvOn("MTG_WF_DOUBLE_SONG_FLOAT_BLUE", true)) { return; }
    WorldfireProvider prov;
    GameState s = WFTutorBase(0);
    s.m_provider = &prov;
    WFPut(s, "Sandstone Needle", 38);
    s.battlefield.back().counters.Add(Counter::Type::Depletion, 2);
    s.battlefield.back().tapped = true;
    WFPut(s, "Island", 9);
    s.floating_mana.red = 3;
    s.floating_mana.blue = 1;
    s.spells_cast_this_turn = 1;
    const Card song = WFCard("Seething Song", 50);
    const Card ponder = WFCard("Ponder", 51);
    const Card brainstorm = WFCard("Brainstorm", 52);
    s.players[0].hand = {song, ponder, brainstorm};
    {
        const SpellSubtypePayScope paying(&song);
        ManaPool available = AvailableManaPool(s);
        REQUIRE(TapForCostShared(s, song.m_mana_cost, false, &available, false));
    }
    CHECK(s.floating_mana.blue == 1);
    CHECK_FALSE(s.battlefield.back().tapped);
    {
        const SpellSubtypePayScope paying(&ponder);
        ManaPool available = AvailableManaPool(s);
        REQUIRE(TapForCostShared(s, ponder.m_mana_cost, false, &available, false));
    }
    {
        const SpellSubtypePayScope paying(&brainstorm);
        ManaPool available = AvailableManaPool(s);
        CHECK(TapForCostShared(s, brainstorm.m_mana_cost, false, &available, false));
    }
}

TEST_CASE("worldfire: charged Bazaar pays red while Steam Vents stays blue")
{
    if (!EnvOn("MTG_WF_BAZAAR_VENTS_BLUE_PAY", true)) { return; }
    WorldfireProvider prov;
    GameState s = WFTutorBase(0);
    s.m_provider = &prov;
    WFPut(s, "Mercadian Bazaar", 20);
    s.battlefield.back().storage_counters = 2;
    WFPut(s, "Steam Vents", 54);
    const Card ponder = WFCard("Ponder", 30);
    const Card bolt = WFCard("Rift Bolt", 31);
    s.players[0].hand = {bolt, ponder};
    {
        ManaPool available = AvailableManaPool(s);
        REQUIRE(TapForCostShared(s, WFDef("Rift Bolt").params.suspend_cost.value(), false,
                                 &available, false));
    }
    CHECK(s.battlefield[0].tapped);       // Bazaar pays the red suspend
    CHECK_FALSE(s.battlefield[1].tapped); // Vents remains for Ponder
    {
        const SpellSubtypePayScope paying(&ponder);
        ManaPool available = AvailableManaPool(s);
        REQUIRE(TapForCostShared(s, ponder.m_mana_cost, false, &available, false));
    }

    GameState song_board = WFTutorBase(0);
    song_board.m_provider = &prov;
    WFPut(song_board, "Mercadian Bazaar", 20);
    song_board.battlefield.back().storage_counters = 2;
    WFPut(song_board, "Steam Vents", 54);
    song_board.floating_mana.blue = 2;
    song_board.floating_mana.red = 1;
    const Card song = WFCard("Seething Song", 32);
    song_board.players[0].hand = {song, ponder, WFCard("Irencrag Feat", 33)};
    {
        const SpellSubtypePayScope paying(&song);
        ManaPool available = AvailableManaPool(song_board);
        REQUIRE(TapForCostShared(song_board, song.m_mana_cost, false, &available, false));
    }
    CHECK(song_board.battlefield[0].tapped);
    CHECK_FALSE(song_board.battlefield[1].tapped);
    CHECK(song_board.floating_mana.blue >= 1);
}

TEST_CASE("worldfire: two Song plan keeps fetched Island for Ponder")
{
    if (!EnvOn("MTG_WF_DOUBLE_SONG_ISLAND_BANK", true)) { return; }
    WorldfireProvider prov;
    GameState s = WFTutorBase(0);
    s.m_provider = &prov;
    WFPut(s, "Steam Vents", 54);
    WFPut(s, "Saprazzan Skerry", 42);
    s.battlefield.back().counters.Add(Counter::Type::Depletion, 2);
    WFPut(s, "Sandstone Needle", 38);
    s.battlefield.back().counters.Add(Counter::Type::Depletion, 2);
    TurnSolver::Plan plan;
    plan.land_decided = true;
    plan.land_to_play = "Scalding Tarn";
    for (const auto& [kind, name] : {
             std::pair{Action::Kind::CastFromHand, "Seething Song"},
             std::pair{Action::Kind::CastFromHand, "Irencrag Feat"},
             std::pair{Action::Kind::CastFromHand, "Seething Song"},
             std::pair{Action::Kind::CastFromHand, "Ponder"},
             std::pair{Action::Kind::Suspend, "Keldon Halberdier"}})
    {
        Action a; a.kind = kind; a.card_name = name; plan.actions.push_back(a);
    }
    REQUIRE(WorldfireDoubleSongIslandBankPlan(s, plan));
    TurnSolver::Plan undecided = plan;
    undecided.land_decided = false;
    CHECK_FALSE(WorldfireDoubleSongIslandBankPlan(s, undecided));
    TurnSolver::Plan one_song = plan;
    one_song.actions.erase(one_song.actions.begin() + 2);
    CHECK_FALSE(WorldfireDoubleSongIslandBankPlan(s, one_song));

    WFPut(s, "Island", 9);
    s.battlefield[2].tapped = true; // Needle paid the preceding suspend.
    s.floating_mana.red = 1;
    const Card song = WFCard("Seething Song", 46);
    s.players[0].hand = {song, WFCard("Seething Song", 50), WFCard("Ponder", 29)};
    {
        WorldfireDoubleSongIslandBankScope bank(true);
        const SpellSubtypePayScope paying(&song);
        ManaPool available = AvailableManaPool(s);
        REQUIRE(TapForCostShared(s, song.m_mana_cost, false, &available, false));
    }
    CHECK_FALSE(s.battlefield[3].tapped);
    CHECK(static_cast<bool>(s.battlefield[1].tapped || s.battlefield[0].tapped));
}

TEST_CASE("worldfire provider: Rift Bolt is held until the combo; Halberdier is never held")
{
    WorldfireProvider prov;
    const CardDefinition& bolt = WFDef("Rift Bolt");
    const CardDefinition& halb = WFDef("Keldon Halberdier");
    GameState s = WFTutorBase(3);
    s.players[0].hand = {WFCard("Worldfire", 30), WFCard("Rift Bolt", 31)};
    CHECK_FALSE(prov.OffersSuspend(s, 0, bolt));     // 3 mana: not a go-off turn
    CHECK_FALSE(prov.OffersCastNow(s, 0, bolt));     // 3 damage into 20 life
    CHECK(prov.OffersSuspend(s, 0, halb));
    CHECK(prov.OffersCastNow(s, 0, halb));

    GameState g = WFTutorBase(9);                     // 9 lands + a land drop = Worldfire + {R}
    g.players[0].hand = {WFCard("Worldfire", 30), WFCard("Rift Bolt", 31), WFCard("Mountain", 32)};
    CHECK(prov.OffersSuspend(g, 0, bolt));
    g.players[0].lands_played_this_turn = 1;          // drop spent: 9 < 10
    CHECK_FALSE(prov.OffersSuspend(g, 0, bolt));
    g.players[0].hand = {WFCard("Rift Bolt", 31)};    // no Worldfire in hand
    g.players[0].lands_played_this_turn = 0;
    CHECK_FALSE(prov.OffersSuspend(g, 0, bolt));

    GameState after = WFTutorBase(1);                 // post-Worldfire: the opponent is at 1
    after.players[1].life = 1;
    after.players[0].hand = {WFCard("Rift Bolt", 31)};
    CHECK(prov.OffersSuspend(after, 0, bolt));
    CHECK(prov.OffersCastNow(after, 0, bolt));
}

// ---- THE BUCKETED KEEP ORDER (docs/design/worldfire-discard-buckets.md; every consumer DEFAULT ON since 2026-11-22) ----
namespace {
struct WFArm
{
    explicit WFArm(std::initializer_list<std::pair<heurarm::Slot, int>> v)
    { for (const auto& [slot, on] : v) { heurarm::t_arm[slot] = static_cast<std::int8_t>(on); } }
    ~WFArm() { heurarm::Clear(); }
};
const WorldfireKeepRank::Entry& WFHandEntry(const WorldfireKeepRank& r, int hand_index)
{
    for (const WorldfireKeepRank::Entry& e : r.entries) { if (e.hand_index == hand_index) { return e; } }
    FAIL("no entry for hand index " << hand_index);
    return r.entries.front();
}
const WorldfireKeepRank::Entry& WFLookEntry(const WorldfireKeepRank& r, int look_index)
{
    for (const WorldfireKeepRank::Entry& e : r.entries) { if (e.look_index == look_index) { return e; } }
    FAIL("no entry for look index " << look_index);
    return r.entries.front();
}
}

TEST_CASE("worldfire keep order: quota-first buckets, dead cards last, Worldfire never shed")
{
    GameState s = WFTutorBase(3);
    s.players[0].hand = {WFCard("Worldfire", 30), WFCard("Rift Bolt", 31), WFCard("Memory Lapse", 32),
                         WFCard("Worldfire", 33), WFCard("Island", 34), WFCard("Brainstorm", 35)};
    const WorldfireKeepRank r = WorldfireKeepRank::Of(s, 0, nullptr, false);
    CHECK(r.t_star == -1);                                   // 3 + 1 land: nowhere near 10 by now+4 -> far
    CHECK(r.combo_filled);
    CHECK(r.finisher_filled);
    CHECK(r.dig_quota == 1);                                 // both pieces held, mana far
    const auto& wf = WFHandEntry(r, 0);
    const auto& bolt = WFHandEntry(r, 1);
    const auto& lapse = WFHandEntry(r, 2);
    const auto& wf2 = WFHandEntry(r, 3);
    const auto& island = WFHandEntry(r, 4);
    const auto& bs = WFHandEntry(r, 5);
    CHECK(wf.quota);   CHECK(std::string(wf.bucket) == "combo");
    CHECK(bolt.quota); CHECK(std::string(bolt.bucket) == "finisher");
    CHECK(island.quota);                                     // far: every mana card is quota
    CHECK(bs.quota);   CHECK(std::string(bs.bucket) == "dig");
    CHECK_FALSE(lapse.quota); CHECK_FALSE(wf2.quota);
    CHECK(lapse.key < wf2.key);                              // Memory Lapse sheds first, then the duplicate
    for (const auto& e : r.entries) { if (e.hand_index != 0) { CHECK(e.key < wf.key); } }
    CHECK(wf.key > bolt.key);
    CHECK(bolt.key > island.key);
    CHECK(island.key > bs.key);                              // nothing missing: dig ranks below the mana
}

TEST_CASE("worldfire keep order: the cleanup discard sheds the lowest card, re-ranked per shed (lever-gated)")
{
    WorldfireProvider prov;
    GameState s = WFTutorBase(5);
    s.players[0].hand = {WFCard("Worldfire", 30), WFCard("Rift Bolt", 31), WFCard("Rift Bolt", 32),
                         WFCard("Mountain", 33), WFCard("Mountain", 34), WFCard("Mountain", 35),
                         WFCard("Mountain", 36), WFCard("Memory Lapse", 37)};
    {
        // Lever OFF (=0): the generic rule (highest mana value) -- it would shed Worldfire.
        WFArm off_arm{{heurarm::WORLDFIRE_BUCKET_DISCARD, 0}};
        const std::vector<int> off = prov.CleanupDiscardCandidates(s, nullptr);
        REQUIRE_FALSE(off.empty());
        CHECK(off.front() == 0);
        CHECK(prov.CleanupDiscardShedStable());
    }
    WFArm arm{{heurarm::WORLDFIRE_BUCKET_DISCARD, 1}};
    const std::vector<int> c = prov.CleanupDiscardCandidates(s, nullptr);
    REQUIRE(c.size() == 1);
    CHECK(c.front() == 7);                                   // Memory Lapse
    CHECK_FALSE(prov.CleanupDiscardShedStable());
    s.players[0].hand.erase(s.players[0].hand.begin() + 7);
    const std::vector<int> c2 = prov.CleanupDiscardCandidates(s, nullptr);
    REQUIRE(c2.size() == 1);
    CHECK(c2.front() == 2);                                  // the same-type second Rift Bolt (the later copy)
    const std::vector<int> order = prov.CleanupDiscardShedOrder(s, nullptr);
    REQUIRE_FALSE(order.empty());
    CHECK(order.back() == 0);                                // Worldfire is the last card shed
}

TEST_CASE("worldfire keep order: Brainstorm puts back the two lowest, the higher of them on top (lever-gated)")
{
    WorldfireProvider prov;
    GameState s = WFTutorBase(8);
    // Post-draw hand. 8 Mountains + this turn's drop + next turn's: T* = now+1 with the Rift Bolt's {R}.
    s.players[0].hand = {WFCard("Worldfire", 30), WFCard("Rift Bolt", 31), WFCard("Memory Lapse", 32),
                         WFCard("Island", 33), WFCard("Mountain", 34), WFCard("Ponder", 35)};
    {
        WFArm off{{heurarm::WORLDFIRE_BRAINSTORM_RULE, 0}};
        CHECK_FALSE(prov.PutBackSingleCandidate(s));
        CHECK_FALSE(prov.PutBackRankingPerCard(s));
    }
    // The defaults (no arm): the rule and its one-option prune are ON.
    CHECK(prov.PutBackRankingPerCard(s));
    CHECK(prov.PutBackSingleCandidate(s));
    WFArm arm{{heurarm::WORLDFIRE_BRAINSTORM_RULE, 1}};
    const WorldfireKeepRank r = WorldfireKeepRank::Of(s, 0, nullptr, false);
    CHECK(r.t_star == 1);
    CHECK(r.dig_quota == 0);                                 // pieces held and the mana covered: no dig needed
    const std::vector<int> pb = prov.PutBackRanking(s, 0);
    REQUIRE(pb.size() >= 2);
    CHECK(pb[0] == 2);                                       // Memory Lapse goes deepest
    CHECK(pb[1] == 5);                                       // Ponder (dig beyond quota) on top
    CHECK(prov.PutBackRankingPerCard(s));
    CHECK(prov.PutBackSingleCandidate(s));
    WFArm order_only{{heurarm::WORLDFIRE_BRAINSTORM_RULE, 1}, {heurarm::WORLDFIRE_BRAINSTORM_SINGLE, 0}};
    CHECK_FALSE(prov.PutBackSingleCandidate(s));
}

TEST_CASE("worldfire keep order: Ponder keeps a set that fills a missing quota, else shuffles (lever-gated)")
{
    WorldfireProvider prov;
    GameState s = WFTutorBase(5);
    s.players[0].hand = {WFCard("Rift Bolt", 30), WFCard("Mountain", 31)};
    const std::vector<Card> look = {WFCard("Island", 40), WFCard("Memory Lapse", 41), WFCard("Worldfire", 42)};
    {
        WFArm off{{heurarm::WORLDFIRE_PONDER_RULE, 0}};
        CHECK_FALSE(prov.ReorderKeepShuffleOnly(s));
    }
    CHECK(prov.ReorderKeepShuffleOnly(s));                   // the default: the rule ON, keep/shuffle searched
    CHECK_FALSE(prov.ReorderSingleCandidate(s));             // ... and _PONDER_SINGLE OFF
    {
        // The default deadline order: the next land drop is needed now, Worldfire only by T*.
        const TopDisposition d0 = prov.TopDispositionPick(s, look, LookKind::Reorder, -1);
        CHECK_FALSE(d0.shuffle);
        REQUIRE(d0.top_order.size() == 3);
        CHECK(d0.top_order.front() == 0);                    // Island
        CHECK(d0.top_order.back() == 1);                     // Memory Lapse at the bottom of the three
    }
    WFArm arm{{heurarm::WORLDFIRE_PONDER_RULE, 1}, {heurarm::WORLDFIRE_ORDER_DEADLINE, 0}};   // the keep-value order
    CHECK_FALSE(prov.ReorderSingleCandidate(s));
    CHECK(prov.ReorderKeepShuffleOnly(s));                   // the order is the rule's; keep vs shuffle is searched
    CHECK(prov.KeepReorderTop(s, look));
    const TopDisposition keep = prov.TopDispositionPick(s, look, LookKind::Reorder, -1);
    CHECK_FALSE(keep.shuffle);
    REQUIRE(keep.top_order.size() == 3);
    CHECK(keep.top_order.front() == 2);                      // Worldfire, the missing piece, drawn now
    CHECK(keep.top_order.back() == 1);                       // Memory Lapse at the bottom of the three

    GameState t = WFTutorBase(5);
    t.players[0].hand = {WFCard("Worldfire", 30), WFCard("Rift Bolt", 31), WFCard("Mountain", 32)};
    const std::vector<Card> junk = {WFCard("Memory Lapse", 40), WFCard("Worldfire", 41), WFCard("Rift Bolt", 42)};
    CHECK_FALSE(prov.KeepReorderTop(t, junk));
    CHECK(prov.TopDispositionPick(t, junk, LookKind::Reorder, -1).shuffle);
    CHECK_FALSE(prov.TopDispositionPick(t, junk, LookKind::Reorder, 1).shuffle);   // a forced keep is honoured

    WFArm single{{heurarm::WORLDFIRE_PONDER_RULE, 1}, {heurarm::WORLDFIRE_PONDER_SINGLE, 1}};
    CHECK(prov.ReorderSingleCandidate(s));                   // the sub-lever: the rule's keep/shuffle, one option
    CHECK_FALSE(prov.ReorderKeepShuffleOnly(s));
}

TEST_CASE("worldfire keep order: Preordain keeps the quota-fillers best first, bottoms the rest (lever-gated)")
{
    WorldfireProvider prov;
    GameState s = WFTutorBase(4);
    s.players[0].hand = {WFCard("Worldfire", 30), WFCard("Rift Bolt", 31), WFCard("Mountain", 32)};
    const std::vector<Card> look = {WFCard("Memory Lapse", 40), WFCard("Seething Song", 41)};
    WFArm arm{{heurarm::WORLDFIRE_PREORDAIN_RULE, 1}};
    const TopDisposition d = prov.TopDispositionPick(s, look, LookKind::Scry, -1);
    REQUIRE(d.top_order.size() == 1);
    CHECK(d.top_order.front() == 1);                         // the Song (short of mana: quota); Memory Lapse bottomed

    const std::vector<Card> look2 = {WFCard("Worldfire", 40), WFCard("Rift Bolt", 41)};
    CHECK(prov.TopDispositionPick(s, look2, LookKind::Scry, -1).top_order.empty());   // both duplicates
}

TEST_CASE("worldfire keep order: Preordain bottoms aggressively while a piece is genuinely missing (sub-levers)")
{
    WorldfireProvider prov;
    GameState s = WFTutorBase(4);
    s.players[0].hand = {WFCard("Rift Bolt", 31), WFCard("Mountain", 32)};   // no Worldfire, no tutor
    const std::vector<Card> look = {WFCard("Seething Song", 40), WFCard("Ponder", 41)};
    const std::vector<Card> hit  = {WFCard("Seething Song", 40), WFCard("Worldfire", 41)};
    const std::vector<Card> tut  = {WFCard("Ponder", 40), WFCard("Personal Tutor", 41)};
    {
        WFArm arm{{heurarm::WORLDFIRE_PREORDAIN_RULE, 1}};
        CHECK(prov.TopDispositionPick(s, look, LookKind::Scry, -1).top_order.empty());   // mana and dig: bottomed
        const TopDisposition d = prov.TopDispositionPick(s, hit, LookKind::Scry, -1);
        REQUIRE(d.top_order.size() == 1);
        CHECK(d.top_order.front() == 1);                     // only Worldfire stays
        const TopDisposition t = prov.TopDispositionPick(s, tut, LookKind::Scry, -1);
        REQUIRE(t.top_order.size() == 1);
        CHECK(t.top_order.front() == 1);                     // ... or a tutor that finds it
    }
    {
        WFArm arm{{heurarm::WORLDFIRE_PREORDAIN_RULE, 1}, {heurarm::WORLDFIRE_PREORDAIN_AGGR_DIG, 0}};
        const TopDisposition d = prov.TopDispositionPick(s, look, LookKind::Scry, -1);
        REQUIRE(d.top_order.size() == 1);
        CHECK(d.top_order.front() == 1);                     // AGGR_DIG=0: a quota dig spell stays
    }
    {
        WFArm arm{{heurarm::WORLDFIRE_PREORDAIN_RULE, 1}, {heurarm::WORLDFIRE_PREORDAIN_AGGRESSIVE, 0}};
        CHECK(prov.TopDispositionPick(s, look, LookKind::Scry, -1).top_order.size() == 2);   // the quota rule
    }
    {
        // A missing FINISHER triggers it too, unless AGGR_FINISHER=0.
        GameState f = WFTutorBase(4);
        f.players[0].hand = {WFCard("Worldfire", 31), WFCard("Mountain", 32)};
        WFArm arm{{heurarm::WORLDFIRE_PREORDAIN_RULE, 1}};
        CHECK(prov.TopDispositionPick(f, look, LookKind::Scry, -1).top_order.empty());
        WFArm off{{heurarm::WORLDFIRE_PREORDAIN_RULE, 1}, {heurarm::WORLDFIRE_PREORDAIN_AGGR_FINISHER, 0}};
        CHECK(prov.TopDispositionPick(f, look, LookKind::Scry, -1).top_order.size() == 2);
    }
}

TEST_CASE("worldfire keep order: Lotus Bloom only where it can pull the go-off forward")
{
    GameState s = WFTutorBase(8);
    s.players[0].hand = {WFCard("Worldfire", 30), WFCard("Rift Bolt", 31), WFCard("Lotus Bloom", 32),
                         WFCard("Mountain", 33)};
    const WorldfireKeepRank distant_rank = WorldfireKeepRank::Of(s, 0, nullptr, false);
    CHECK(WFHandEntry(distant_rank, 2).quota);              // 9 of 10 without it: the Bloom is the go-off mana
    CHECK(distant_rank.t_star == 3);                        // ... arriving on now+3

    GameState n = WFTutorBase(9);
    n.players[0].hand = s.players[0].hand;
    const WorldfireKeepRank imminent_rank = WorldfireKeepRank::Of(n, 0, nullptr, false);
    CHECK(imminent_rank.t_star == 0);                       // 9 + the land drop = Worldfire + {R} this turn
    const auto& bloom = WFHandEntry(imminent_rank, 2);
    CHECK_FALSE(bloom.quota);
    CHECK(std::string(bloom.bucket) == "bloom-near");
    for (const auto& e : imminent_rank.entries)
    { if (e.hand_index != 2) { CHECK(e.key > bloom.key); } }     // the first card shed (nothing DEAD here)
}

TEST_CASE("worldfire keep order: a tutor fills a missing piece; dig is prioritised only for a genuine gap")
{
    GameState s = WFTutorBase(3);
    s.players[0].hand = {WFCard("Mystical Tutor", 30), WFCard("Rift Bolt", 31), WFCard("Ponder", 32),
                         WFCard("Island", 33)};
    const WorldfireKeepRank r = WorldfireKeepRank::Of(s, 0, nullptr, false);
    CHECK(r.combo_filled);
    CHECK(std::string(WFHandEntry(r, 0).bucket) == "combo");
    CHECK(r.dig_quota == 2);                                 // a tutored piece still counts for the dig quota
    CHECK(WFHandEntry(r, 2).quota);
    CHECK(WFHandEntry(r, 2).key < WFHandEntry(r, 3).key);    // ... but that dig ranks below the go-off mana

    GameState g = WFTutorBase(3);
    g.players[0].hand = {WFCard("Rift Bolt", 31), WFCard("Ponder", 32), WFCard("Island", 33)};
    const WorldfireKeepRank q = WorldfireKeepRank::Of(g, 0, nullptr, false);
    CHECK_FALSE(q.combo_filled);
    CHECK(WFHandEntry(q, 1).key > WFHandEntry(q, 2).key);    // genuinely missing: dig slot 1 above every mana card
    CHECK(WFHandEntry(q, 1).key < WFHandEntry(q, 0).key);    // ... and below the finisher
}

TEST_CASE("worldfire keep order: a pending Halberdier pins T* to its arrival - 1; the Rift Bolt is BACKUP")
{
    GameState s = WFTutorBase(7);
    s.players[0].hand = {WFCard("Worldfire", 30), WFCard("Rift Bolt", 31), WFCard("Mountain", 32),
                         WFCard("Mountain", 33)};
    s.players[0].suspended_cards.push_back({WFCard("Keldon Halberdier", 34), s.TurnSeq() + 2});
    const WorldfireKeepRank r = WorldfireKeepRank::Of(s, 0, nullptr, false);
    CHECK(r.t_star == 1);                                    // 7 + two drops = 9, no {R} for a suspend
    CHECK(r.finisher_filled);
    const auto& bolt = WFHandEntry(r, 1);
    CHECK_FALSE(bolt.quota);
    CHECK(std::string(bolt.bucket) == "backup");             // the other-type finisher: kept above dead / surplus
    for (const auto& e : r.entries)
    { if (!e.quota && e.hand_index != 1) { CHECK(e.key < bolt.key); } }
}

TEST_CASE("worldfire keep order: inside MANA the colours come first, then the next drop, then castable acceleration")
{
    // Six Mountains and no blue source: the Island (the only blue) outranks the Sandstone Needle the keep order prefers.
    GameState s = WFTutorBase(6);
    s.players[0].hand = {WFCard("Worldfire", 30), WFCard("Rift Bolt", 31), WFCard("Sandstone Needle", 32),
                         WFCard("Island", 33), WFCard("Ponder", 34)};
    const WorldfireKeepRank r = WorldfireKeepRank::Of(s, 0, nullptr, false);
    CHECK(WFHandEntry(r, 3).quota);
    CHECK(WFHandEntry(r, 2).quota);
    CHECK(WFHandEntry(r, 3).key > WFHandEntry(r, 2).key);

    // Six Islands and no red: a castable Seething Song needs one red source, so the Mountain is the colour land; the
    // Song (castable acceleration) ranks above the further land drop.
    GameState t;
    t.active_player_index = 0; t.turn_number = 3;
    for (int i = 0; i < 6; ++i) { WFPut(t, "Island", 10 + i); }
    t.players[0].hand = {WFCard("Worldfire", 30), WFCard("Rift Bolt", 31), WFCard("Seething Song", 32),
                         WFCard("Island", 33), WFCard("Mountain", 34)};
    const WorldfireKeepRank q = WorldfireKeepRank::Of(t, 0, nullptr, false);
    CHECK(q.t_star == 1);
    const auto& song = WFHandEntry(q, 2);
    const auto& island = WFHandEntry(q, 3);
    const auto& mountain = WFHandEntry(q, 4);
    CHECK(song.quota); CHECK(island.quota); CHECK(mountain.quota);
    CHECK(mountain.key > song.key);
    CHECK(song.key > island.key);
}

TEST_CASE("worldfire keep order: the proposed deadline order puts a go-off Lotus Bloom first (seed 9200001 gi 31)")
{
    // Turn 1 after Scalding Tarn + Ponder: one land in play (tapped), the drop spent; Steam Vents, Lotus Bloom and two
    // Personal Tutors in hand. Ponder sees Rift Bolt, Lotus Bloom, Seething Song.
    WorldfireProvider prov;
    GameState s; s.active_player_index = 0; s.turn_number = 1;
    WFPut(s, "Mountain", 10, 0, /*tapped=*/true);
    s.players[0].lands_played_this_turn = 1;
    s.players[0].hand = {WFCard("Steam Vents", 30), WFCard("Lotus Bloom", 31), WFCard("Personal Tutor", 32),
                         WFCard("Personal Tutor", 33)};
    for (const char* nm : {"Worldfire", "Irencrag Feat", "Ponder"}) { s.players[0].library.push_back(WFCard(nm, 200)); }
    const std::vector<Card> look = {WFCard("Rift Bolt", 40), WFCard("Lotus Bloom", 41), WFCard("Seething Song", 42)};
    {
        // The default (no arm) is the deadline order.
        const TopDisposition d0 = prov.TopDispositionPick(s, look, LookKind::Reorder, 1);
        REQUIRE(d0.top_order.size() == 3);
        CHECK(d0.top_order[0] == 1);
    }
    WFArm arm{{heurarm::WORLDFIRE_PONDER_RULE, 1}, {heurarm::WORLDFIRE_ORDER_DEADLINE, 0}};
    const TopDisposition rank = prov.TopDispositionPick(s, look, LookKind::Reorder, 1);
    REQUIRE(rank.top_order.size() == 3);
    CHECK(rank.top_order.front() == 0);                      // the keep value: the missing finisher first
    WFArm dl{{heurarm::WORLDFIRE_PONDER_RULE, 1}, {heurarm::WORLDFIRE_ORDER_DEADLINE, 1}};
    const TopDisposition d = prov.TopDispositionPick(s, look, LookKind::Reorder, 1);
    REQUIRE(d.top_order.size() == 3);
    CHECK(d.top_order[0] == 1);                              // the Bloom: suspended now, it arrives in time
    CHECK(d.top_order[1] == 0);                              // the Rift Bolt is only needed on the go-off turn
}

TEST_CASE("worldfire keep order: 9 mana before 10 makes the Halberdier the finisher (USER answer 1)")
{
    GameState s = WFTutorBase(9);   // 9 now, never 10: a Rift Bolt line never goes off, a Halberdier line goes off now
    s.players[0].hand = {WFCard("Worldfire", 30), WFCard("Rift Bolt", 31), WFCard("Keldon Halberdier", 32)};
    const WorldfireKeepRank r = WorldfireKeepRank::Of(s, 0, nullptr, false);
    CHECK(r.t_star == 0);
    CHECK(std::string(WFHandEntry(r, 2).bucket) == "finisher");
    CHECK(std::string(WFHandEntry(r, 1).bucket) == "backup");   // the other-type finisher
}

TEST_CASE("worldfire keep order: Brainstorm over Ponder only with junk in hand and a shuffle at hand (USER answer 2)")
{
    GameState s = WFTutorBase(3);
    s.players[0].hand = {WFCard("Worldfire", 30), WFCard("Rift Bolt", 31), WFCard("Memory Lapse", 32),
                         WFCard("Brainstorm", 33), WFCard("Ponder", 34), WFCard("Mountain", 35)};
    const WorldfireKeepRank r = WorldfireKeepRank::Of(s, 0, nullptr, false);
    REQUIRE(r.dig_quota == 1);
    CHECK(WFHandEntry(r, 3).quota);                          // junk (Memory Lapse) + a Ponder to shuffle: Brainstorm
    CHECK_FALSE(WFHandEntry(r, 4).quota);

    GameState t = WFTutorBase(3);
    t.players[0].hand = {WFCard("Worldfire", 30), WFCard("Rift Bolt", 31), WFCard("Brainstorm", 33),
                         WFCard("Ponder", 34), WFCard("Mountain", 35)};
    const WorldfireKeepRank q = WorldfireKeepRank::Of(t, 0, nullptr, false);
    REQUIRE(q.dig_quota == 1);
    CHECK(WFHandEntry(q, 3).quota);                          // nothing to put back: Ponder
    CHECK_FALSE(WFHandEntry(q, 2).quota);
}

TEST_CASE("worldfire keep order: an enters-tapped land whose drop would be T* itself is overflow (USER answer)")
{
    // 9 Mountains, this turn's drop spent: T* = next turn (9 + a land = Worldfire + the Rift Bolt's {R}). The Needle
    // played next turn taps for nothing on T*; the Mountain takes that drop.
    GameState s = WFTutorBase(9);
    s.players[0].lands_played_this_turn = 1;
    s.players[0].hand = {WFCard("Worldfire", 30), WFCard("Rift Bolt", 31), WFCard("Sandstone Needle", 32),
                         WFCard("Mountain", 33)};
    const WorldfireKeepRank r = WorldfireKeepRank::Of(s, 0, nullptr, false);
    CHECK(r.t_star == 1);
    CHECK_FALSE(WFHandEntry(r, 2).quota);
    CHECK(WFHandEntry(r, 3).quota);
    // 8 Mountains with this turn's drop open: the Needle played now is ready (RR) on T* = next turn; it keeps its place.
    GameState o = WFTutorBase(8);
    o.players[0].hand = s.players[0].hand;
    const WorldfireKeepRank q = WorldfireKeepRank::Of(o, 0, nullptr, false);
    CHECK(q.t_star == 1);
    CHECK(WFHandEntry(q, 2).quota);
    CHECK(WFHandEntry(q, 3).quota);
}
