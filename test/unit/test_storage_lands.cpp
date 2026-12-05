// STORAGE LANDS onboarding (2026-11-28, docs/design/analysis-Storage Lands.md): the GREEN storage lands (Rushwood
// Grove / Hollow Trees on the colour-generic storage path), Tinder Farm's two-colour sac pin, Drop of Honey's upkeep
// destroy + no-creature state trigger (both worlds, including our own creature), and Fall of the Titans' SURGE
// alternative cost and fixed "up to two targets" count.
#include <doctest/doctest.h>
#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/LandPlay.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameEngine.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <array>
#include <string>
#include <vector>

namespace {
const CardDefinition& SLDef(const std::string& name)
{
    static const bool loaded = [] { CardDatabase::Instance().LoadFromJson(
        ResolveHeuristicDefaultsPath("src/cards/data/cards.json")); return true; }();
    REQUIRE(loaded);
    const auto* d = CardDatabase::Instance().Lookup(name);
    REQUIRE(d != nullptr);
    return *d;
}
Card SLCard(const std::string& name, int id)
{ Card c = SLDef(name).card; c.m_number = id; return c; }
Permanent& SLPut(GameState& s, const std::string& name, int id, int who = 0, bool tapped = false)
{
    Permanent p; p.card = SLCard(name, id); p.controller_index = who; p.owner_index = who;
    p.tapped = tapped; p.entered_this_turn = false; s.battlefield.push_back(p);
    return s.battlefield.back();
}
// A scheduled opponent spawn exactly as GameEngine materialises one ("N/N Creature", opponent's, def-less).
void SLSpawn(GameState& s, int pt)
{
    Card t; t.m_name = std::to_string(pt) + "/" + std::to_string(pt) + " Creature"; t.RehashName();
    t.AddType(CardType::Creature); t.m_power = pt; t.m_toughness = pt; t.m_number = s.next_opp_spawn_number++;
    Permanent p; p.card = t; p.controller_index = 1; p.owner_index = 1; s.battlefield.push_back(p);
}
int SLCount(const GameState& s, const std::string& name)
{
    return static_cast<int>(std::count_if(s.battlefield.begin(), s.battlefield.end(),
        [&](const Permanent& p) { return p.card.m_name.str() == name; }));
}
template <class Zone> bool SLInZone(const Zone& z, const std::string& name)
{ return std::any_of(z.begin(), z.end(), [&](const Card& c) { return c.m_name.str() == name; }); }
struct ScopedHeadsSL
{
    int saved;
    explicit ScopedHeadsSL(int n) : saved(gamesetup::t_setup.opponent_heads) { gamesetup::t_setup.opponent_heads = n; }
    ~ScopedHeadsSL() { gamesetup::t_setup.opponent_heads = saved; }
};
}   // namespace

TEST_CASE("storage lands: the green twins load as storage batteries that make {G}")
{
    for (const char* n : { "Rushwood Grove", "Hollow Trees" })
    {
        const CardDefinition& d = SLDef(n);
        CHECK(d.params.storage_land);
        CHECK(d.params.enters_tapped);
        REQUIRE(d.params.produces.size() == 1);
        CHECK(d.params.produces[0] == Color::Green);
    }
    CHECK(SLDef("Rushwood Grove").params.storage_charge_mode == "tap");
    CHECK(SLDef("Hollow Trees").params.storage_charge_mode == "upkeep_if_tapped");
}

TEST_CASE("storage lands: a charged Rushwood Grove bursts its counters as GREEN mana and pays {G}{G}{G}")
{
    GameState s; s.active_player_index = 0; s.turn_number = 4;
    Permanent& g = SLPut(s, "Rushwood Grove", 10);
    g.storage_counters = 3;
    const ManaPool pool = AvailableManaPool(s, nullptr);
    CHECK(pool.green == 3);
    CHECK(pool.red == 0);
    ManaCost ggg; ggg.green = 3;
    ManaPool avail = pool;
    AIEngine ai;
    REQUIRE(MtgTestSeam::TapForCost(ai, s, ggg, avail, false));
    CHECK(s.battlefield[0].tapped);
    CHECK(s.battlefield[0].storage_counters == 0);
}

TEST_CASE("storage lands: an idle Hollow Trees / Rushwood Grove banks a counter at the turn boundary (rollout)")
{
    GameState s; s.active_player_index = 0; s.turn_number = 4;
    SLPut(s, "Rushwood Grove", 10);
    SLPut(s, "Hollow Trees", 11);
    for (int i = 0; i < 4; ++i) { s.players[0].library.push_back(SLCard("Forest", 40 + i)); }
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(s));
    for (const Permanent& p : s.battlefield) { CHECK(p.storage_counters == 1); }
}

TEST_CASE("Tinder Farm: the two-colour pin floats exactly one {R} and one {W}")
{
    const CardDefinition& d = SLDef("Tinder Farm");
    CHECK(d.params.sac_for_mana_amount == 2);
    CHECK(d.params.sac_for_mana_color == "RW");
    REQUIRE(d.params.produces.size() == 1);
    CHECK(d.params.produces[0] == Color::Green);

    ManaPool p;
    AddColorToPool(p, "RW", 2);
    CHECK(p.red == 1);
    CHECK(p.white == 1);
    CHECK(p.wild == 0);
    ManaPool q;                          // one letter and none: unchanged behaviour
    AddColorToPool(q, "R", 2);
    AddColorToPool(q, "", 1);
    CHECK(q.red == 2);
    CHECK(q.wild == 1);

    GameState s; s.active_player_index = 0; s.turn_number = 3;
    SLPut(s, "Tinder Farm", 10);
    ApplySacForMana(s, 0, 10, d.params.sac_for_mana_color, d.params.sac_for_mana_amount);
    CHECK(s.battlefield.empty());
    CHECK(SLInZone(s.players[0].graveyard, "Tinder Farm"));
    CHECK(s.floating_mana.red == 1);
    CHECK(s.floating_mana.white == 1);
    CHECK(s.floating_mana.green == 0);
}

TEST_CASE("Tinder Farm: a lone Farm cracks for Lightning Helix's {R}{W} (the search finds the line)")
{
    GameState s; s.active_player_index = 0; s.turn_number = 3;
    s.players[1].life = 20;
    SLPut(s, "Tinder Farm", 10);
    s.players[0].hand = { SLCard("Lightning Helix", 20) };
    for (int i = 0; i < 4; ++i) { s.players[0].library.push_back(SLCard("Forest", 40 + i)); }
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    bool found = false;
    for (const TurnSolver::Plan& pl : plans)
    {
        bool sac = false, helix = false;
        for (const Action& a : pl.actions)
        {
            if (a.kind == Action::Kind::SacForMana && a.card_name.str() == "Tinder Farm")
            { sac = true; CHECK(a.chosen_float_color.str() == "RW"); }
            if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Lightning Helix") { helix = true; }
        }
        if (!(sac && helix)) { continue; }
        found = true;
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, pl, true);
        CHECK(roll.players[1].life == 17);
        CHECK(SLInZone(roll.players[0].graveyard, "Tinder Farm"));
    }
    CHECK(found);
}

TEST_CASE("Drop of Honey: the upkeep destroys the least-power creature, either side, ours last")
{
    GameState s; s.active_player_index = 0; s.turn_number = 5;
    // The runner's StampDeckTraits arms the graveyard-shuffle scan from Emrakul's
    // put_into_graveyard_shuffles_graveyard (main + sideboard); a hand-built state must arm it itself
    // (GameState.h: "a unit test that wants the trigger sets it by hand").
    s.deck_has_gy_shuffle = true;
    SLPut(s, "Drop of Honey", 10);
    SLPut(s, "Emrakul, the Aeons Torn", 11);
    SLSpawn(s, 2);
    SLSpawn(s, 1);
    SLSpawn(s, 1);     // an identical tied spawn: one class, either copy
    for (int i = 0; i < 4; ++i) { s.players[0].library.push_back(SLCard("Forest", 40 + i)); }

    PerformUpkeepDestroyLeastPower(s);
    CHECK(SLCount(s, "1/1 Creature") == 1);
    CHECK(SLCount(s, "2/2 Creature") == 1);
    PerformUpkeepDestroyLeastPower(s);
    CHECK(SLCount(s, "1/1 Creature") == 0);
    PerformUpkeepDestroyLeastPower(s);
    CHECK(SLCount(s, "2/2 Creature") == 0);
    CHECK(SLCount(s, "Emrakul, the Aeons Torn") == 1);
    CHECK(SLCount(s, "Drop of Honey") == 1);

    // Our own Emrakul is the only creature left: it is destroyed, its graveyard trigger shuffles the graveyard
    // (Emrakul included) into the library, and then -- no creature on the battlefield -- Drop of Honey is
    // sacrificed into the now-empty graveyard.
    const std::size_t lib_before = s.players[0].library.size();
    PerformUpkeepDestroyLeastPower(s);
    CHECK(SLCount(s, "Emrakul, the Aeons Torn") == 0);
    CHECK(SLCount(s, "Drop of Honey") == 0);
    CHECK(s.players[0].library.size() == lib_before + 1);
    CHECK(SLInZone(s.players[0].library, "Emrakul, the Aeons Torn"));
    REQUIRE(s.players[0].graveyard.size() == 1);
    CHECK(s.players[0].graveyard[0].m_name.str() == "Drop of Honey");
}

TEST_CASE("Drop of Honey: executor and rollout upkeeps destroy the same creature (lockstep)")
{
    GameState base; base.active_player_index = 0; base.turn_number = 5;
    SLPut(base, "Drop of Honey", 10);
    SLPut(base, "Emrakul, the Aeons Torn", 11);
    SLSpawn(base, 3);
    for (int i = 0; i < 6; ++i) { base.players[0].library.push_back(SLCard("Forest", 40 + i)); }

    GameState ex = base;
    AIEngine eng(MulliganProfile::DefaultProfile(), 0, 0);
    GameEngine ge(eng);
    MtgTestSeam::GeUpkeepStep(ge, ex);

    GameState ro = base;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(ro));
    for (const GameState* g : { &ex, &ro })
    {
        CHECK(SLCount(*g, "3/3 Creature") == 0);
        CHECK(SLCount(*g, "Emrakul, the Aeons Torn") == 1);
        CHECK(SLCount(*g, "Drop of Honey") == 1);
    }

    // Our Emrakul alone: both upkeeps destroy it, both fire its graveyard shuffle (the whole graveyard, Emrakul
    // included, into the library), and both then sacrifice Drop of Honey to the empty board.
    GameState solo; solo.active_player_index = 0; solo.turn_number = 5;
    solo.deck_has_gy_shuffle = true;   // StampDeckTraits' Emrakul stamp (see the case above)
    SLPut(solo, "Drop of Honey", 10);
    SLPut(solo, "Emrakul, the Aeons Torn", 11);
    for (int i = 0; i < 6; ++i) { solo.players[0].library.push_back(SLCard("Forest", 40 + i)); }
    solo.players[0].graveyard.push_back(SLCard("Seething Song", 30));
    GameState ex2 = solo;
    MtgTestSeam::GeUpkeepStep(ge, ex2);
    GameState ro2 = solo;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(ro2));
    for (const GameState* g : { &ex2, &ro2 })
    {
        CHECK(SLCount(*g, "Emrakul, the Aeons Torn") == 0);
        CHECK(SLCount(*g, "Drop of Honey") == 0);
        // (The rollout's next-turn step may already have drawn one of them: library or hand.)
        for (const char* n : { "Emrakul, the Aeons Torn", "Seething Song" })
        { CHECK((SLInZone(g->players[0].library, n) || SLInZone(g->players[0].hand, n))); }
        REQUIRE(g->players[0].graveyard.size() == 1);
        CHECK(g->players[0].graveyard[0].m_name.str() == "Drop of Honey");
    }
}

TEST_CASE("Drop of Honey: cast onto an empty board it is sacrificed at once (both worlds)")
{
    GameState base; base.active_player_index = 0; base.turn_number = 3;
    SLPut(base, "Forest", 10);
    base.players[0].hand = { SLCard("Drop of Honey", 20) };
    for (int i = 0; i < 4; ++i) { base.players[0].library.push_back(SLCard("Forest", 40 + i)); }

    GameState real = base;
    AIEngine ai;
    ManaPool available = AvailableManaPool(real, nullptr);
    MtgTestSeam::CastSpellFromHand(ai, real, real.players[0].hand.front(), available, 0);
    REQUIRE(real.stack.size() == 1);
    StackEntry entry = real.stack.back(); real.stack.pop_back();
    EffectHandler::Resolve(real, entry, SLDef("Drop of Honey"));

    GameState roll = base;
    TurnSolver::Plan plan; Action cast; cast.kind = Action::Kind::CastFromHand;
    cast.card_name = "Drop of Honey"; cast.hand_index = 0;
    plan.actions.push_back(cast);
    TurnSolver::ApplyPlan(roll, plan, true);

    for (const GameState* g : { &real, &roll })
    {
        CHECK(SLCount(*g, "Drop of Honey") == 0);
        CHECK(SLInZone(g->players[0].graveyard, "Drop of Honey"));
    }

    // With a creature out it stays.
    GameState held = base;
    SLSpawn(held, 1);
    TurnSolver::ApplyPlan(held, plan, true);
    CHECK(SLCount(held, "Drop of Honey") == 1);
}

TEST_CASE("Drop of Honey: a burn spell that kills the last creature sacrifices it (rollout apply)")
{
    GameState s; s.active_player_index = 0; s.turn_number = 3;
    SLPut(s, "Drop of Honey", 9);
    SLPut(s, "Mountain", 10);
    SLSpawn(s, 1);
    REQUIRE(s.battlefield.size() == 3);
    // Kill the spawn through the shared damage-to-creature SBA path, then the state check.
    s.battlefield.back().damage = 1;
    const Permanent dead = s.battlefield.back();
    s.battlefield.pop_back();
    OnCreatureDies(s, 1, dead.card, false, 0, nullptr, 0, 1);
    DropOfHoneyStateCheck(s);
    CHECK(SLCount(s, "Drop of Honey") == 0);
    CHECK(SLInZone(s.players[0].graveyard, "Drop of Honey"));
}

TEST_CASE("Fall of the Titans: surge is the live cost once another spell was cast this turn")
{
    const CardDefinition& d = SLDef("Fall of the Titans");
    REQUIRE(d.params.surge_cost.has_value());
    CHECK(d.params.surge_cost->x_pips == 1);
    CHECK(d.card.m_mana_cost.x_pips == 2);
    CHECK(d.params.x_damage_max_targets == 2);
    CHECK(IsXCountTargetSpell(d));
    CHECK_FALSE(IsCrackleCountSpell(d));
    CHECK(XCountTargetCap(d, 7) == 1);

    GameState s; s.active_player_index = 0; s.turn_number = 3;
    CHECK_FALSE(SurgeCostLive(d, s));
    CHECK(CastXPips(d, s) == 2);
    CHECK(CastXPips(d, s, /*surge_pending=*/true) == 1);
    CHECK(EffectiveSpellCost(d, s).red == 1);
    s.spells_cast_this_turn = 1;
    CHECK(SurgeCostLive(d, s));
    CHECK(CastXPips(d, s) == 1);
    const ManaCost live = EffectiveSpellCost(d, s);
    CHECK(live.red == 1);
    CHECK(live.x_pips == 1);
    // A card without surge: the printed count, whatever was cast.
    CHECK(CastXPips(SLDef("Crackle with Power"), s) == 3);
}

TEST_CASE("Fall of the Titans: alone it is offered at the printed {X}{X}{R}, never surge-priced")
{
    GameState s; s.active_player_index = 0; s.turn_number = 3; s.players[1].life = 20;
    for (int i = 0; i < 5; ++i) { SLPut(s, "Mountain", 10 + i); }
    s.players[0].hand = { SLCard("Fall of the Titans", 20) };
    for (int i = 0; i < 4; ++i) { s.players[0].library.push_back(SLCard("Forest", 40 + i)); }
    int best_x = 0;
    for (const TurnSolver::Plan& pl : TurnSolver::EnumerateMainPlans(s, true))
    {
        for (const Action& a : pl.actions)
        {
            if (a.kind != Action::Kind::CastFromHand || a.card_name.str() != "Fall of the Titans") { continue; }
            CHECK_FALSE(a.surge_pending);
            best_x = std::max(best_x, a.chosen_x);
        }
    }
    CHECK(best_x == 2);   // (5 - 1) / 2
}

TEST_CASE("Fall of the Titans: after Seething Song the surge-priced cast is findable and pays {X}{R}")
{
    GameState s; s.active_player_index = 0; s.turn_number = 3; s.players[1].life = 20;
    for (int i = 0; i < 3; ++i) { SLPut(s, "Mountain", 10 + i); }
    s.players[0].hand = { SLCard("Seething Song", 20), SLCard("Fall of the Titans", 21) };
    for (int i = 0; i < 4; ++i) { s.players[0].library.push_back(SLCard("Forest", 40 + i)); }
    bool found = false;
    int best_x = 0;
    for (const TurnSolver::Plan& pl : TurnSolver::EnumerateMainPlans(s, true))
    {
        bool song = false; const Action* fall = nullptr;
        for (const Action& a : pl.actions)
        {
            if (a.kind != Action::Kind::CastFromHand) { continue; }
            if (a.card_name.str() == "Seething Song") { song = true; }
            if (a.card_name.str() == "Fall of the Titans") { fall = &a; }
        }
        if (fall == nullptr) { continue; }
        // A surge-priced variant never stands alone (SubsetHasUnenabledSurge).
        if (fall->surge_pending) { CHECK(song); }
        if (!(song && fall->surge_pending)) { continue; }
        found = true;
        best_x = std::max(best_x, fall->chosen_x);
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, pl, true);
        // Every offered X is really paid and dealt to the opponent's face as often as the target set names it (every
        // set the provider keeps is now its own plan, so a set without the face is offered too).
        FixedBurnPin pin;
        const int hits = DecodeFixedBurnPin(fall->tutor_target.str(), pin) ? XBurnPinFaceHits(pin) : 1;
        CHECK(roll.players[1].life == 20 - hits * fall->chosen_x);
        CHECK(SLInZone(roll.players[0].graveyard, "Fall of the Titans"));
    }
    CHECK(found);
    // The largest X: three Mountains pay Seething Song's {2}{R}, which floats {R}{R}{R}{R}{R}; surge {X}{R} then
    // spends one {R} on the pip and four on X. The enumerator reaches it because HinataRitualNetBonus credits a
    // FIXED-burst ritual's net (5 - 3 = 2) whether or not Hinata is out: max X = (3 + 2 - 1) / 1 = 4.
    CHECK(best_x == 4);

    // The executor prices the same cast at {X}{R} once the Song has been cast.
    GameState real = s;
    AIEngine ai;
    ManaPool available = AvailableManaPool(real, nullptr);
    MtgTestSeam::CastSpellFromHand(ai, real, real.players[0].hand.front(), available, 0);
    REQUIRE(real.stack.size() == 1);
    { StackEntry e = real.stack.back(); real.stack.pop_back(); EffectHandler::Resolve(real, e, SLDef("Seething Song")); }
    CHECK(real.spells_cast_this_turn == 1);
    CHECK(real.floating_mana.Total() == 5);
    available = AvailableManaPool(real, nullptr);
    MtgTestSeam::CastSpellFromHand(ai, real, real.players[0].hand.front(), available, 4);   // X = 4: {4}{R}
    REQUIRE(real.stack.size() == 1);
    { StackEntry e = real.stack.back(); real.stack.pop_back(); EffectHandler::Resolve(real, e, SLDef("Fall of the Titans")); }
    CHECK(real.players[1].life == 16);
}

TEST_CASE("Fall of the Titans: in 2HG the second target is the second head (2X into the team pool), both worlds")
{
    ScopedHeadsSL heads(2);
    GameState s; s.active_player_index = 0; s.turn_number = 3; s.players[1].life = 30;
    for (int i = 0; i < 7; ++i) { SLPut(s, "Mountain", 10 + i); }
    s.players[0].hand = { SLCard("Fall of the Titans", 21) };
    for (int i = 0; i < 4; ++i) { s.players[0].library.push_back(SLCard("Forest", 40 + i)); }
    bool found = false;
    for (const TurnSolver::Plan& pl : TurnSolver::EnumerateMainPlans(s, true))
    {
        for (const Action& a : pl.actions)
        {
            if (a.kind != Action::Kind::CastFromHand || a.card_name.str() != "Fall of the Titans") { continue; }
            if (a.chosen_x != 3) { continue; }
            // D4 (USER 2026-11-29): the target SET rides tutor_target as a fixed-burn pin (XBurnTargetSets); the
            // declared count is unused (-1). The face + second-head set deals 2X into the team pool.
            FixedBurnPin pin;
            if (!DecodeFixedBurnPin(a.tutor_target.str(), pin) || pin.first != 0 || pin.second != kXBurnHead2) { continue; }
            found = true;
            CHECK(a.crackle_targets == -1);
            CHECK(a.direct_damage == 6);
            GameState roll = s;
            TurnSolver::ApplyPlan(roll, pl, true);
            CHECK(roll.players[1].life == 24);
        }
    }
    CHECK(found);
}

// ---- {X} burn sized with a RITUAL still in hand (the "everything findable" check, 2026-11-28) -------------------
// The {X} DirectDamage enumerator sizes max X from the board pool PLUS HinataRitualNetBonus, which credits a
// FIXED-burst ritual's net (Seething Song 5 - 3 = 2, Irencrag Feat 7 - 4 = 3) with or without Hinata (only an UNTAP
// ritual, Reality Spasm, is Hinata-gated). So "ritual, then the bigger X" is offered inside ONE plan, and a re-solve
// after the ritual resolved sizes X off the floating mana (AvailableManaPool adds floating_mana).
namespace {
int SLBestX(const GameState& s, const char* spell, bool with_song, int life0, int per_x)
{
    int best = -1;
    for (const TurnSolver::Plan& pl : TurnSolver::EnumerateMainPlans(s, true))
    {
        bool song = false; const Action* x = nullptr;
        for (const Action& a : pl.actions)
        {
            if (a.kind != Action::Kind::CastFromHand) { continue; }
            if (a.card_name.str() == "Seething Song") { song = true; }
            if (a.card_name.str() == spell) { x = &a; }
        }
        if (x == nullptr || song != with_song) { continue; }
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, pl, true);
        // The offered X is paid and dealt (Fall of the Titans: once per time its target set names the face -- every
        // kept set is its own plan, the face-less ones too).
        FixedBurnPin pin;
        const int hits = (x->def != nullptr && XBurnPinnable(*x->def) && DecodeFixedBurnPin(x->tutor_target.str(), pin))
                       ? XBurnPinFaceHits(pin) : 1;
        CHECK(roll.players[1].life == life0 - hits * per_x * x->chosen_x);
        best = std::max(best, x->chosen_x);
    }
    return best;
}
}  // namespace

// Before LesserRitualCredits the enumerator offered ONLY the ritual-funded X (the Generic max-X rule over a pool
// credited with every ritual), so the first CHECK below found nothing: "Crackle for the board's X and keep the Song"
// was unfindable at any budget (and so was Fall of the Titans at its printed cost without the Song).
TEST_CASE("Crackle with Power: Seething Song in hand funds the larger X in the same plan, and the board X stays findable")
{
    GameState s; s.active_player_index = 0; s.turn_number = 4; s.players[1].life = 20;
    for (int i = 0; i < 6; ++i) { SLPut(s, "Mountain", 10 + i); }
    s.players[0].hand = { SLCard("Seething Song", 20), SLCard("Crackle with Power", 21) };
    for (int i = 0; i < 4; ++i) { s.players[0].library.push_back(SLCard("Forest", 40 + i)); }
    // Alone: six lands pay {X}{X}{X}{R}{R} at X = (6 - 2) / 3 = 1.
    CHECK(SLBestX(s, "Crackle with Power", false, 20, 5) == 1);
    // Song first ({2}{R} -> {R}x5): 3 untapped + 5 floating = 8 -> X = (8 - 2) / 3 = 2, 10 damage.
    CHECK(SLBestX(s, "Crackle with Power", true, 20, 5) == 2);

    // Fall of the Titans with the Song in hand, three Mountains: without the Song it is cast at the printed
    // {X}{X}{R}, X = (3 - 1) / 2 = 1; with it (surge) X = 4 (the surge case above).
    GameState f; f.active_player_index = 0; f.turn_number = 4; f.players[1].life = 20;
    for (int i = 0; i < 3; ++i) { SLPut(f, "Mountain", 10 + i); }
    f.players[0].hand = { SLCard("Seething Song", 20), SLCard("Fall of the Titans", 21) };
    for (int i = 0; i < 4; ++i) { f.players[0].library.push_back(SLCard("Forest", 40 + i)); }
    CHECK(SLBestX(f, "Fall of the Titans", false, 20, 1) == 1);
    CHECK(SLBestX(f, "Fall of the Titans", true, 20, 1) == 4);

    // Two rituals (Seething Song net 2, Irencrag Feat net 3) with seven Mountains: every ritual subset's X is
    // offered -- none (7 -> X 1), Song only (9 -> X 2), Feat only or both (10 / 12 -> X 2 / 3).
    GameState t; t.active_player_index = 0; t.turn_number = 4; t.players[1].life = 30;
    for (int i = 0; i < 7; ++i) { SLPut(t, "Mountain", 10 + i); }
    t.players[0].hand = { SLCard("Seething Song", 20), SLCard("Irencrag Feat", 22), SLCard("Crackle with Power", 21) };
    for (int i = 0; i < 4; ++i) { t.players[0].library.push_back(SLCard("Forest", 40 + i)); }
    std::vector<int> xs;
    for (const TurnSolver::Plan& pl : TurnSolver::EnumerateMainPlans(t, true))
    {
        for (const Action& a : pl.actions)
        {
            if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Crackle with Power"
                && std::find(xs.begin(), xs.end(), a.chosen_x) == xs.end()) { xs.push_back(a.chosen_x); }
        }
    }
    std::sort(xs.begin(), xs.end());
    CHECK(xs == std::vector<int>{ 1, 2, 3 });
}

TEST_CASE("{X} burn: a re-solve after Seething Song resolved sizes X off the floating mana (Crackle, Fall surge)")
{
    for (const char* spell : { "Crackle with Power", "Fall of the Titans" })
    {
        CAPTURE(spell);
        const bool crackle = std::string(spell) == "Crackle with Power";
        GameState s; s.active_player_index = 0; s.turn_number = 4; s.players[1].life = 20;
        for (int i = 0; i < (crackle ? 6 : 3); ++i) { SLPut(s, "Mountain", 10 + i); }
        s.players[0].hand = { SLCard("Seething Song", 20), SLCard(spell, 21) };
        for (int i = 0; i < 4; ++i) { s.players[0].library.push_back(SLCard("Forest", 40 + i)); }
        // The executor casts and resolves the Song: the mid-turn root the search re-solves from.
        AIEngine ai;
        ManaPool available = AvailableManaPool(s, nullptr);
        MtgTestSeam::CastSpellFromHand(ai, s, s.players[0].hand.front(), available, 0);
        REQUIRE(s.stack.size() == 1);
        { StackEntry e = s.stack.back(); s.stack.pop_back(); EffectHandler::Resolve(s, e, SLDef("Seething Song")); }
        REQUIRE(s.floating_mana.Total() == 5);
        REQUIRE(s.players[0].hand.size() == 1);
        // Crackle: 3 untapped + 5 floating = 8 -> X = 2. Fall: surge is live (a spell was cast), 0 untapped +
        // 5 floating -> {X}{R} at X = 4.
        CHECK(SLBestX(s, spell, false, 20, crackle ? 5 : 1) == (crackle ? 2 : 4));
    }
}

// ---- 2026-11-29 claude-play sweep fixes ---------------------------------------------------------------------------
namespace {
void SLResolveStack(GameState& st)
{
    while (!st.stack.empty())
    {
        const StackEntry e = st.stack.back();
        st.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
    }
}
int SLCasts(const TurnSolver::Plan& pl)
{
    int n = 0;
    for (const Action& a : pl.actions)
    { if (a.kind == Action::Kind::CastFromHand || a.kind == Action::Kind::CastFromGraveyard) { ++n; } }
    return n;
}
const Action* SLFind(const std::vector<Action>& acts, const std::string& name, Action::Kind k)
{
    for (const Action& a : acts) { if (a.kind == k && a.card_name.str() == name) { return &a; } }
    return nullptr;
}
}  // namespace

// Defect 1 (sweep game 17, seed 50518 gi 17 T5): after Irencrag Feat's one more spell was cast, the re-entry frame
// still offered Crackle X=1..4 (the gate only asked a provider, whose default said yes); the apply refused it and
// claude-play showed the same frame again. A SPENT cap is rules legality: no spell is offered, for every deck; a
// suspend (not a cast) and the plain pass stay.
TEST_CASE("cast cap: a SPENT Irencrag cap offers no cast at all, suspend and the pass stay (every world refuses)")
{
    GameState s; s.active_player_index = 0; s.turn_number = 5; s.players[1].life = 20;
    for (int i = 0; i < 6; ++i) { SLPut(s, "Mountain", 10 + i); }
    s.players[0].hand = { SLCard("Crackle with Power", 20), SLCard("Lotus Bloom", 21), SLCard("Seething Song", 22) };
    for (int i = 0; i < 4; ++i) { s.players[0].library.push_back(SLCard("Forest", 40 + i)); }
    // Unrestricted: the casts are offered.
    REQUIRE(SLFind(TurnSolver::CollectActionsForTest(s, true), "Crackle with Power", Action::Kind::CastFromHand));
    s.casts_remaining_this_turn = 0;
    const std::vector<Action> acts = TurnSolver::CollectActionsForTest(s, true);
    for (const Action& a : acts)
    {
        CAPTURE(a.card_name.str());
        CHECK(a.kind != Action::Kind::CastFromHand);
        CHECK(a.kind != Action::Kind::CastFromGraveyard);
    }
    CHECK(SLFind(acts, "Lotus Bloom", Action::Kind::Suspend) != nullptr);   // a suspend is not a cast (CR 702.62a)
    bool pass = false;
    for (const TurnSolver::Plan& pl : TurnSolver::EnumerateMainPlans(s, true))
    {
        CHECK(SLCasts(pl) == 0);
        if (pl.actions.empty()) { pass = true; }
    }
    CHECK(pass);   // "do nothing" is still offered
    // Lockstep: the executor and the rollout both refuse a cast at a spent cap (nothing paid, the card stays).
    AIEngine ai;
    GameState ex = s;
    ManaPool av = AvailableManaPool(ex, nullptr);
    MtgTestSeam::CastSpellFromHand(ai, ex, ex.players[0].hand.back(), av, 0);
    CHECK(ex.stack.empty());
    CHECK(ex.players[0].hand.size() == 3);
}

// Defect 2 (same game, frame #14): the human menu's full cast-ORDER fan offered "Irencrag Feat, Seething Song, Crackle
// X=2" -- Irencrag before TWO casts. Picking it cast Irencrag and the Song and silently lost the Crackle. The subset is
// realisable as "Song, Irencrag, Crackle", which stays. The order rule replays the cap exactly as the applies do.
TEST_CASE("cast cap: an order that casts past Irencrag's cap is recognised; the legal order of the same subset is not")
{
    GameState s; s.active_player_index = 0; s.turn_number = 5; s.players[1].life = 20;
    for (int i = 0; i < 4; ++i) { SLPut(s, "Mountain", 10 + i); }
    s.players[0].hand = { SLCard("Irencrag Feat", 20), SLCard("Seething Song", 21), SLCard("Crackle with Power", 22),
                          SLCard("Lotus Bloom", 23) };
    for (int i = 0; i < 4; ++i) { s.players[0].library.push_back(SLCard("Forest", 40 + i)); }
    const std::vector<Action> acts = TurnSolver::CollectActionsForTest(s, true);
    const Action* feat  = SLFind(acts, "Irencrag Feat", Action::Kind::CastFromHand);
    const Action* song  = SLFind(acts, "Seething Song", Action::Kind::CastFromHand);
    const Action* crack = SLFind(acts, "Crackle with Power", Action::Kind::CastFromHand);
    const Action* susp  = SLFind(acts, "Lotus Bloom", Action::Kind::Suspend);
    REQUIRE(feat); REQUIRE(song); REQUIRE(crack); REQUIRE(susp);
    CHECK(feat->max_casts_after == 1);
    CHECK(TurnSolver::OrderBreachesCastCapForTest(s, { *feat, *song, *crack }));
    CHECK_FALSE(TurnSolver::OrderBreachesCastCapForTest(s, { *song, *feat, *crack }));
    CHECK_FALSE(TurnSolver::OrderBreachesCastCapForTest(s, { *feat, *crack }));
    CHECK_FALSE(TurnSolver::OrderBreachesCastCapForTest(s, { *feat, *susp, *crack }));   // a suspend is no cast
    CHECK_FALSE(TurnSolver::OrderBreachesCastCapForTest(s, { *song, *crack }));         // no cap anywhere
    // A cap already LIVE at the root (one cast left): any two casts breach, in either order, and the subset rule
    // refuses the subset whatever its order; one cast is fine.
    GameState live = s; live.casts_remaining_this_turn = 1;
    CHECK(TurnSolver::OrderBreachesCastCapForTest(live, { *song, *crack }));
    CHECK_FALSE(TurnSolver::OrderBreachesCastCapForTest(live, { *crack }));
    CHECK(TurnSolver::SubsetExceedsLiveCastCapForTest(live, { *song, *crack, *susp }, { 0, 1 }));
    CHECK_FALSE(TurnSolver::SubsetExceedsLiveCastCapForTest(live, { *song, *crack, *susp }, { 1, 2 }));
    CHECK_FALSE(TurnSolver::SubsetExceedsLiveCastCapForTest(s, { *song, *crack }, { 0, 1 }));   // no live cap
    // ...and the enumerators agree: at the live cap no offered plan holds two casts, and a one-cast plan survives.
    bool one = false;
    for (const TurnSolver::Plan& pl : TurnSolver::EnumerateMainPlans(live, true))
    {
        CHECK(SLCasts(pl) <= 1);
        if (SLCasts(pl) == 1) { one = true; }
    }
    CHECK(one);
    // Why the breach must not be offered: BOTH worlds realise it as the smaller subset (Crackle refused, in hand).
    // searched_order: the vector order IS the order both worlds play (the full cast-order fan's variants); a canonical
    // plan would be re-sorted into the legal Song-first order.
    TurnSolver::Plan bad; bad.actions = { *feat, *song, *crack }; bad.land_decided = true; bad.searched_order = true;
    GameState ro = s;
    TurnSolver::ApplyPlan(ro, bad, true);
    CHECK(SLInZone(ro.players[0].hand, "Crackle with Power"));
    CHECK(ro.casts_remaining_this_turn == 0);
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, bad, true);
    GameState ex = s;
    eng.TakeTurn(ex, true, SLResolveStack);
    CHECK(SLInZone(ex.players[0].hand, "Crackle with Power"));
}

// Defect 4 (sweep game 6, seed 50507 gi 6 T6; game 14, seed 50515 gi 14 T7): the {X} sizing read the board's pool,
// where Tinder Farm counts only as its {G} tap, so "crack the Farm and Crackle for one more X" was unfindable at any
// budget. Each crack count now gets its own max X (the LesserRitualCredits shape); the plan pays and deals it in both
// worlds.
TEST_CASE("{X} burn: a Tinder Farm crack funds the bigger X, and the X without the crack stays findable (both worlds)")
{
    GameState s; s.active_player_index = 0; s.turn_number = 6; s.players[1].life = 20;
    for (int i = 0; i < 6; ++i) { SLPut(s, "Mountain", 10 + i); }
    SLPut(s, "Tinder Farm", 16);
    s.players[0].hand = { SLCard("Crackle with Power", 20) };
    for (int i = 0; i < 4; ++i) { s.players[0].library.push_back(SLCard("Forest", 40 + i)); }
    // Without the crack: 7 mana -> X = (7 - 2) / 3 = 1. With it: 6 R + {R}{W} = 8 -> X = 2.
    bool x1_plain = false, x2_crack = false;
    for (const TurnSolver::Plan& pl : TurnSolver::EnumerateMainPlans(s, true))
    {
        bool crack_farm = false; const Action* x = nullptr;
        for (const Action& a : pl.actions)
        {
            if (a.kind == Action::Kind::SacForMana && a.card_name.str() == "Tinder Farm") { crack_farm = true; }
            if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Crackle with Power") { x = &a; }
        }
        if (x == nullptr) { continue; }
        if (x->chosen_x == 1 && !crack_farm) { x1_plain = true; }
        if (x->chosen_x != 2 || !crack_farm) { continue; }
        x2_crack = true;
        GameState ro = s;
        TurnSolver::ApplyPlan(ro, pl, true);
        CHECK(ro.players[1].life == 10);
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        MtgTestSeam::CommitPhasePlan(eng, pl, true);
        GameState ex = s;
        eng.TakeTurn(ex, true, SLResolveStack);
        CHECK(ex.players[1].life == 10);
        CHECK(SLCount(ex, "Tinder Farm") == 0);
    }
    CHECK(x1_plain);
    CHECK(x2_crack);

    // Fall of the Titans {X}{X}{R} with two Farms and three Mountains: 5 -> X 2; one crack 6 -> X 2; both 7 -> X 3.
    GameState f; f.active_player_index = 0; f.turn_number = 6; f.players[1].life = 20;
    for (int i = 0; i < 3; ++i) { SLPut(f, "Mountain", 10 + i); }
    SLPut(f, "Tinder Farm", 16); SLPut(f, "Tinder Farm", 17);
    f.players[0].hand = { SLCard("Fall of the Titans", 20) };
    for (int i = 0; i < 4; ++i) { f.players[0].library.push_back(SLCard("Forest", 40 + i)); }
    int best = 0;
    for (const TurnSolver::Plan& pl : TurnSolver::EnumerateMainPlans(f, true))
    {
        for (const Action& a : pl.actions)
        { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Fall of the Titans") { best = std::max(best, a.chosen_x); } }
    }
    CHECK(best == 3);
}

// Defect 3 (sweep game 15, seed 50516 gi 15 T6): Fall of the Titans' target menu offered our own Emrakul, the Aeons
// Torn -- "protection from spells that are one or more colors" was not modelled. A colored spell can't target it
// (CR 702.16b); a colorless one can; the shared count-target order (search, rollout, executor, viewer) and the fixed
// any-target burn pins both skip it.
TEST_CASE("Emrakul, the Aeons Torn: protection from colored spells -- colored burn can't target it, colorless can")
{
    GameState s; s.active_player_index = 0; s.turn_number = 6; s.players[1].life = 20;
    for (int i = 0; i < 3; ++i) { SLPut(s, "Mountain", 10 + i); }
    SLPut(s, "Emrakul, the Aeons Torn", 30);
    SLSpawn(s, 2);                                   // an opponent's (def-less) creature: a legal target
    const int emra = 3, bears = 4;
    const int bears_num = s.battlefield[bears].card.m_number;
    const CardDefinition& crackle = SLDef("Crackle with Power");
    const CardDefinition& fall    = SLDef("Fall of the Titans");
    CHECK(SLDef("Emrakul, the Aeons Torn").params.protection_from_colored_spells);
    CHECK(crackle.card.ColorCount() == 1);
    CHECK(SpellTargetBlockedByProtection(s.battlefield[emra], crackle));
    CHECK_FALSE(SpellTargetBlockedByProtection(s.battlefield[bears], crackle));   // no protection
    CHECK_FALSE(SpellTargetBlockedByProtection(s.battlefield[emra], SLDef("Emrakul, the Aeons Torn")));   // colorless
    for (const CardDefinition* d : { &crackle, &fall })
    {
        const std::vector<int> order = CrackleTargetOrder(s, 0, 1, *d);
        CHECK(std::find(order.begin(), order.end(), emra) == order.end());
        CHECK(std::find(order.begin(), order.end(), bears) != order.end());
    }
    // The autonomous extras never reach it either: every legal extra hit, Emrakul untouched.
    GameState h = s;
    CrackleHitExtraTargets(h, 0, 1, 5, fall);
    CHECK(h.battlefield[emra].damage == 0);
    // Fixed any-target burn (Lightning Bolt): no pin names Emrakul, the opponent's creature is a pin.
    bool emra_pin = false, bears_pin = false;
    for (const FixedBurnPin& p : FixedBurnCandidates(s, 0, SLDef("Lightning Bolt")))
    {
        if (p.first == 30) { emra_pin = true; }
        if (p.first == bears_num) { bears_pin = true; }
    }
    CHECK_FALSE(emra_pin);
    CHECK(bears_pin);
}

// Defect 5 (sweep game 5, seed 50506 gi 5 T6): "Burgeoning, Drop of Honey" ({G} + {G}) off Hickory Woodlot (two
// depletion counters, {T}: {G}{G}) and Hollow Trees (three storage counters) BURST the Trees -- three {G} for two
// pips, a {G} wasted and the battery's upkeep charge lost -- instead of tapping the Woodlot for exactly {G}{G}.
// The storage land taps LAST and is held whenever the bill is payable without it.
namespace {
GameState SLWoodlotTreesBoard()
{
    GameState s; s.active_player_index = 0; s.turn_number = 6; s.players[1].life = 20;
    SLPut(s, "Hickory Woodlot", 10);
    { Counter dep; dep.type = Counter::Type::Depletion; dep.count = 2; s.battlefield.back().counters.Add(dep); }
    SLPut(s, "Hollow Trees", 11).storage_counters = 3;
    SLPut(s, "Mercadian Bazaar", 12).storage_counters = 4;
    SLPut(s, "Rushwood Grove", 13);
    s.players[0].hand = { SLCard("Burgeoning", 20), SLCard("Drop of Honey", 21) };
    for (int i = 0; i < 4; ++i) { s.players[0].library.push_back(SLCard("Forest", 40 + i)); }
    return s;
}
}  // namespace

TEST_CASE("storage lands: a {G}+{G} line taps the depletion Woodlot for exactly {G}{G}, never bursts Hollow Trees")
{
    const GameState s = SLWoodlotTreesBoard();
    TurnSolver::Plan two;
    for (const TurnSolver::Plan& pl : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (SLCasts(pl) == 2 && pl.actions.size() == 2) { two = pl; break; }
    }
    REQUIRE(SLCasts(two) == 2);
    GameState ro = s;
    TurnSolver::ApplyPlan(ro, two, true);
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, two, true);
    GameState ex = s;
    eng.TakeTurn(ex, true, SLResolveStack);
    for (const GameState* g : { &ro, &ex })
    {
        CHECK(g->players[0].hand.empty());
        CHECK(g->battlefield[0].tapped);                  // Hickory Woodlot paid {G}{G}
        CHECK_FALSE(g->battlefield[1].tapped);            // Hollow Trees held, its three counters banked
        CHECK(g->battlefield[1].storage_counters == 3);
    }
    // One bill of {G}{G} through the shared payer: the same choice.
    GameState p = s;
    ManaCost gg; gg.green = 2;
    ManaPool avail = AvailableManaPool(p, nullptr);
    AIEngine ai;
    REQUIRE(MtgTestSeam::TapForCost(ai, p, gg, avail, false));
    CHECK(p.battlefield[0].tapped);
    CHECK_FALSE(p.battlefield[1].tapped);
}

// Census follow-up (2026-11-29, Worldfire): two copies of Irencrag Feat share a cast rank, so the rank-order gate never
// counted the second copy as "after" the first, and {Irencrag, Irencrag, Worldfire} was offered while every apply
// refused the Worldfire. The second copy is the one more spell: nothing may follow it, whatever the plan's order.
TEST_CASE("cast cap: two Irencrag Feats -- the second copy is the one more spell, so no third cast is offered")
{
    GameState s; s.active_player_index = 0; s.turn_number = 5; s.players[1].life = 20;
    for (int i = 0; i < 8; ++i) { SLPut(s, "Mountain", 10 + i); }
    s.players[0].hand = { SLCard("Irencrag Feat", 20), SLCard("Irencrag Feat", 21), SLCard("Crackle with Power", 22) };
    for (int i = 0; i < 4; ++i) { s.players[0].library.push_back(SLCard("Forest", 40 + i)); }
    bool both = false, one_plus_crackle = false;
    for (const TurnSolver::Plan& pl : TurnSolver::EnumerateMainPlans(s, true))
    {
        int feats = 0;
        for (const Action& a : pl.actions) { if (a.card_name.str() == "Irencrag Feat") { ++feats; } }
        CAPTURE(SLCasts(pl));
        if (feats == 2) { both = true; CHECK(SLCasts(pl) == 2); }   // Feat, Feat -- and nothing after
        if (feats == 1 && SLCasts(pl) == 2) { one_plus_crackle = true; }
    }
    CHECK(both);               // the two Feats alone stay a line (legal)
    CHECK(one_plus_crackle);   // Feat then Crackle stays
}

// Round-2 sweep flag A (seed 50604 gi 3 T3): Hickory Woodlot ({G}{G}) + an untapped Tinder Farm (crack {R}{W}); hand
// Seething Song x2, Irencrag Feat, Crackle with Power. Song, Song, Irencrag, Crackle X=3 (+ the crack) is legal and
// payable (4 -> 6 -> 8 -> 11 = 3*3 + 2), yet no plan held both Irencrag and Crackle: both subset walks counted the
// Farm's crack (SacForMana, rank 20 > the Feat's 18) as a SPELL after Irencrag. A crack is not a cast.
TEST_CASE("cast cap: a Tinder Farm crack is not a spell after Irencrag Feat -- Song, Song, Irencrag, Crackle X=3 is offered")
{
    GameState s; s.active_player_index = 0; s.turn_number = 3; s.players[1].life = 20;
    SLPut(s, "Hickory Woodlot", 10);
    { Counter dep; dep.type = Counter::Type::Depletion; dep.count = 2; s.battlefield.back().counters.Add(dep); }
    SLPut(s, "Tinder Farm", 11);
    s.players[0].hand = { SLCard("Seething Song", 20), SLCard("Seething Song", 21), SLCard("Irencrag Feat", 22),
                          SLCard("Crackle with Power", 23) };
    for (int i = 0; i < 4; ++i) { s.players[0].library.push_back(SLCard("Forest", 40 + i)); }
    bool x3 = false, x2_one_song = false;
    for (const TurnSolver::Plan& pl : TurnSolver::EnumerateMainPlans(s, true))
    {
        int songs = 0, feats = 0; const Action* x = nullptr;
        for (const Action& a : pl.actions)
        {
            if (a.card_name.str() == "Seething Song") { ++songs; }
            if (a.card_name.str() == "Irencrag Feat") { ++feats; }
            if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Crackle with Power") { x = &a; }
        }
        if (x == nullptr || feats != 1) { continue; }
        if (songs == 1 && x->chosen_x == 2) { x2_one_song = true; }
        if (songs != 2 || x->chosen_x != 3) { continue; }
        x3 = true;
        GameState ro = s;
        TurnSolver::ApplyPlan(ro, pl, true);
        CHECK(ro.players[1].life == 5);
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        MtgTestSeam::CommitPhasePlan(eng, pl, true);
        GameState ex = s;
        eng.TakeTurn(ex, true, SLResolveStack);
        CHECK(ex.players[1].life == 5);
    }
    CHECK(x3);
    CHECK(x2_one_song);   // Song, Irencrag, Crackle X=2 (6 -> 9 = 3*2 + 2 + 1 spare) stays a line too
}

// Round-2 sweep flag B (seed 50602 gi 1 T5, seed 50608 gi 7 T8): once a bill needs storage, the payer burst storage
// lands (all counters per tap) in board order, so mana floated away and counters were lost where an exact payment
// existed. Per-cast payer (MTG_PAY_STORAGE_FIT): Emrakul's {15} over eleven floating {R} takes Dwarven Hold 3 +
// Rushwood Grove 1 and keeps Hollow Trees' two counters -- not Dwarven Hold + Hollow Trees with a {R} floating.
TEST_CASE("storage lands: the per-cast payer bursts the storage subset that pays exactly, not the first in board order")
{
    GameState s; s.active_player_index = 0; s.turn_number = 5; s.players[1].life = 20;
    SLPut(s, "Dwarven Hold", 10).storage_counters = 3;
    SLPut(s, "Hollow Trees", 11).storage_counters = 2;
    SLPut(s, "Rushwood Grove", 12).storage_counters = 1;
    s.floating_mana.red = 11;
    ManaCost c15; c15.generic = 15;
    ManaPool avail = AvailableManaPool(s, nullptr);
    AIEngine ai;
    REQUIRE(MtgTestSeam::TapForCost(ai, s, c15, avail, false));
    CHECK(s.battlefield[0].tapped);                  // Dwarven Hold 3
    CHECK_FALSE(s.battlefield[1].tapped);            // Hollow Trees kept, two counters banked
    CHECK(s.battlefield[1].storage_counters == 2);
    CHECK(s.battlefield[2].tapped);                  // Rushwood Grove 1
    CHECK(s.floating_mana.Total() == 0);             // nothing floated away
}

// ...and the same game's whole line (Seething Song, Irencrag Feat, Emrakul off Sandstone Needle, Gemstone Mine, the
// three storage lands and Lotus Bloom), in both apply worlds: exactly 22 paid, Hollow Trees' two counters kept.
TEST_CASE("storage lands: Song, Irencrag, Emrakul pays exactly and keeps Hollow Trees (both worlds)")
{
    GameState s; s.active_player_index = 0; s.turn_number = 5; s.players[1].life = 20;
    SLPut(s, "Dwarven Hold", 10).storage_counters = 3;
    SLPut(s, "Hollow Trees", 11).storage_counters = 2;
    SLPut(s, "Rushwood Grove", 12).storage_counters = 1;
    SLPut(s, "Sandstone Needle", 13);
    { Counter dep; dep.type = Counter::Type::Depletion; dep.count = 2; s.battlefield.back().counters.Add(dep); }
    SLPut(s, "Gemstone Mine", 14).charge_counters = 3;
    SLPut(s, "Lotus Bloom", 15);
    s.players[0].hand = { SLCard("Seething Song", 20), SLCard("Irencrag Feat", 21), SLCard("Emrakul, the Aeons Torn", 22) };
    for (int i = 0; i < 4; ++i) { s.players[0].library.push_back(SLCard("Forest", 40 + i)); }
    bool found = false;
    for (const TurnSolver::Plan& pl : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (SLCasts(pl) != 3) { continue; }
        found = true;
        GameState ro = s;
        TurnSolver::ApplyPlan(ro, pl, true);
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        MtgTestSeam::CommitPhasePlan(eng, pl, true);
        GameState ex = s;
        eng.TakeTurn(ex, true, SLResolveStack);
        for (const GameState* g : { &ro, &ex })
        {
            CHECK(SLCount(*g, "Emrakul, the Aeons Torn") == 1);
            CHECK(g->battlefield[1].card.m_name.str() == "Hollow Trees");
            CHECK_FALSE(g->battlefield[1].tapped);
            CHECK(g->battlefield[1].storage_counters == 2);
            CHECK(g->floating_mana.Total() == 0);
        }
        break;
    }
    CHECK(found);
}

// Whole-turn prepay (MTG_PREPAY_STORAGE_FIT): {G} + {15} on Bazaar 6, Bazaar 5, Grove 4, Hollow Trees 3, Dwarven Hold 2
// and three renewable lands. The renewable three pay first and the storage subset is the fewest counters that cover the
// rest (13: never the old 18 with {R}{G} floating and the basics untapped).
TEST_CASE("storage lands: the whole-turn prepay spends the renewable lands and the fewest storage counters")
{
    GameState s; s.active_player_index = 0; s.turn_number = 8; s.players[1].life = 20;
    SLPut(s, "Mercadian Bazaar", 10).storage_counters = 6;
    SLPut(s, "Mercadian Bazaar", 11).storage_counters = 5;
    SLPut(s, "Rushwood Grove", 12).storage_counters = 4;
    SLPut(s, "Hollow Trees", 13).storage_counters = 3;
    SLPut(s, "Dwarven Hold", 14).storage_counters = 2;
    SLPut(s, "Forest", 15);
    SLPut(s, "Stomping Ground", 16);
    SLPut(s, "Tinder Farm", 17);
    s.players[0].hand = { SLCard("Drop of Honey", 20), SLCard("Emrakul, the Aeons Torn", 21) };
    for (int i = 0; i < 4; ++i) { s.players[0].library.push_back(SLCard("Forest", 40 + i)); }
    bool found = false;
    for (const TurnSolver::Plan& pl : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (SLCasts(pl) != 2 || pl.actions.size() != 2) { continue; }
        found = true;
        GameState ro = s;
        TurnSolver::ApplyPlan(ro, pl, true);
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        MtgTestSeam::CommitPhasePlan(eng, pl, true);
        GameState ex = s;
        eng.TakeTurn(ex, true, SLResolveStack);
        for (const GameState* g : { &ro, &ex })
        {
            CHECK(SLCount(*g, "Emrakul, the Aeons Torn") == 1);
            int left = 0;
            for (const Permanent& p : g->battlefield) { left += p.storage_counters; }
            CHECK(left == 20 - 13);
            for (const Permanent& p : g->battlefield)
            {
                const std::string nm = p.card.m_name.str();
                if (nm == "Forest" || nm == "Stomping Ground" || nm == "Tinder Farm") { CHECK(p.tapped); }
            }
        }
        break;
    }
    CHECK(found);
}

// THE SPEND-NOTHING FOLD (StorageLandsProvider::PrunesRitualWithoutSpend, MTG_SL_RITUAL_SPEND_PRUNE; budget-miss work
// 2026-11-29). Turn 2 of seed 50601 gi0: Tinder Farm on the battlefield, every land in hand enters tapped, Seething Song
// and Drop of Honey in hand. Of the 40 plans the search scored, 20 were "Song + crack Tinder Farm" (the Song cannot be
// paid off two mana: the apply realises "crack Tinder Farm for nothing"), "crack Tinder Farm" alone, or those plus the
// {0} Lotus Bloom suspend. The fold drops exactly the subsets whose ritual / crack mana nothing in the subset spends;
// a subset that SPENDS it (Drop of Honey, Crackle) and the idle pass are kept. Generic (the provider off) keeps them.
namespace {
struct SearchedSL
{
    bool saved;
    SearchedSL() : saved(g_searched_play) { TurnSolver::SetSearchedPlay(true); }
    ~SearchedSL() { TurnSolver::SetSearchedPlay(saved); }
};
bool SLCasts(const TurnSolver::Plan& p, const char* name)
{
    return std::any_of(p.actions.begin(), p.actions.end(), [&](const Action& a)
        { return a.kind == Action::Kind::CastFromHand && a.card_name.str() == name; });
}
bool SLCracks(const TurnSolver::Plan& p, const char* name)
{
    return std::any_of(p.actions.begin(), p.actions.end(), [&](const Action& a)
        { return a.kind == Action::Kind::SacForMana && a.card_name.str() == name; });
}
}   // namespace

TEST_CASE("storage lands: a ritual or Tinder Farm crack that nothing spends is folded; a spending plan and the pass stay")
{
    SearchedSL sp;
    static const StorageLandsProvider prov;
    // Drop of Honey is only a filler cast here (no opposing creature), so the USER's Drop situation prune
    // (MTG_STORAGELANDS_DROP_PRUNE) would refuse it; this test isolates the fold, not that prune.
    struct DropPruneOff
    {
        std::int8_t v = heurarm::t_arm[heurarm::STORAGELANDS_DROP_PRUNE];
        DropPruneOff() { heurarm::t_arm[heurarm::STORAGELANDS_DROP_PRUNE] = 0; }
        ~DropPruneOff() { heurarm::t_arm[heurarm::STORAGELANDS_DROP_PRUNE] = v; }
    } droppruneoff;
    // Isolate the SPEND fold: Hollow Trees is in hand with the drop open, so the no-land family fold would also act.
    struct NoLandOff
    {
        std::int8_t v = heurarm::t_arm[heurarm::SL_NO_LAND_FOLD];
        NoLandOff() { heurarm::t_arm[heurarm::SL_NO_LAND_FOLD] = 0; }
        ~NoLandOff() { heurarm::t_arm[heurarm::SL_NO_LAND_FOLD] = v; }
    } nolandoff;
    auto census = [](bool provider)
    {
        GameState s; s.active_player_index = 0; s.turn_number = 2; s.players[1].life = 20;
        s.m_provider = provider ? &prov : nullptr;
        SLPut(s, "Tinder Farm", 10);
        s.players[0].hand = { SLCard("Seething Song", 20), SLCard("Drop of Honey", 21), SLCard("Hollow Trees", 22) };
        for (int i = 0; i < 4; ++i) { s.players[0].library.push_back(SLCard("Forest", 40 + i)); }
        int song = 0, idle_crack = 0, drop = 0, idle = 0;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
        {
            const bool casts_song = SLCasts(p, "Seething Song"), casts_drop = SLCasts(p, "Drop of Honey");
            if (casts_song && !casts_drop) { ++song; }
            if (SLCracks(p, "Tinder Farm") && !casts_drop) { ++idle_crack; }
            if (casts_drop) { ++drop; }
            if (p.actions.empty()) { ++idle; }
        }
        return std::array<int, 4>{ song, idle_crack, drop, idle };
    };
    const auto generic = census(false);
    CHECK(generic[0] + generic[1] > 0);   // the shapes exist without the fold (what it removes)
    const auto sl = census(true);
    CHECK(sl[0] == 0);                    // no Song that nothing spends
    CHECK(sl[1] == 0);                    // no Tinder Farm crack that nothing spends
    CHECK(sl[2] == generic[2]);           // every Drop of Honey plan kept
    CHECK(sl[3] > 0);                     // the idle pass ("do nothing") is still offered
    CHECK(sl[3] == generic[3]);
}

TEST_CASE("storage lands: the spend-nothing fold keeps Seething Song and the Tinder Farm crack when Crackle spends them")
{
    SearchedSL sp;
    static const StorageLandsProvider prov;
    GameState s; s.active_player_index = 0; s.turn_number = 5; s.players[1].life = 20;
    s.m_provider = &prov;
    for (int i = 0; i < 3; ++i) { SLPut(s, "Mountain", 10 + i); }
    SLPut(s, "Tinder Farm", 16);
    s.players[0].hand = { SLCard("Seething Song", 20), SLCard("Crackle with Power", 21) };
    for (int i = 0; i < 4; ++i) { s.players[0].library.push_back(SLCard("Forest", 40 + i)); }
    bool song_alone = false, crack_alone = false, song_crackle = false, crack_crackle = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        const bool song = SLCasts(p, "Seething Song"), crackle = SLCasts(p, "Crackle with Power");
        const bool crack = SLCracks(p, "Tinder Farm");
        if (song && !crackle) { song_alone = true; }
        if (crack && !crackle) { crack_alone = true; }
        if (song && crackle) { song_crackle = true; }
        if (crack && crackle) { crack_crackle = true; }
    }
    CHECK_FALSE(song_alone);
    CHECK_FALSE(crack_alone);
    CHECK(song_crackle);    // Song (3) -> RRRRR + the rest funds a bigger Crackle
    CHECK(crack_crackle);   // the crack's {R}{W} funds Crackle's X
}

// THE PHANTOM RITUAL (StorageLandsProvider::PrunesUnfundableRitual, MTG_SL_RITUAL_PHANTOM_PRUNE; TurnSolver
// SubsetRitualUnfundable). Seed 50603 gi2's leaf turn 2: one Stomping Ground + a land drop, Seething Song and Fall of
// the Titans in hand. The flat sum credits the Song's own float, so "Song + surge Fall" at several X read payable on
// two mana although the Song ({2}{R}) can never be cast -- 20 of the leaf's 30 candidates, each realising the pass.
TEST_CASE("storage lands: a Seething Song no order can pay is a phantom, folded; on three lands Song + surge Fall stays")
{
    SearchedSL sp;
    static const StorageLandsProvider prov;
    auto census = [](bool provider, int mountains)
    {
        GameState s; s.active_player_index = 0; s.turn_number = 3; s.players[1].life = 20;
        s.players[0].lands_played_this_turn = 1;   // the drop is spent: the menu is the casts on this board
        s.m_provider = provider ? &prov : nullptr;
        for (int i = 0; i < mountains; ++i) { SLPut(s, "Mountain", 10 + i); }
        s.players[0].hand = { SLCard("Seething Song", 20), SLCard("Fall of the Titans", 21) };
        for (int i = 0; i < 4; ++i) { s.players[0].library.push_back(SLCard("Forest", 40 + i)); }
        int song = 0, best_fall_x = 0;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
        {
            if (!SLCasts(p, "Seething Song") || !SLCasts(p, "Fall of the Titans")) { continue; }   // Song alone: the spend fold
            ++song;
            for (const Action& a : p.actions)
            { if (a.card_name.str() == "Fall of the Titans") { best_fall_x = std::max(best_fall_x, a.chosen_x); } }
        }
        return std::make_pair(song, best_fall_x);
    };
    CHECK(census(false, 2).first > 0);    // Generic: the phantom Song plans exist on two lands
    CHECK(census(true, 2).first == 0);    // folded: no order casts a 3-mana Song off two
    const auto three = census(true, 3);   // three lands pay the Song: RRRRR -> surge Fall {X}{R}, X = 4
    CHECK(three.first > 0);
    CHECK(three.second == 4);
    // Nothing payable is folded: the same board with the phantom fold OFF (the provider kept, so its Fall target-set
    // prune applies to both arms; Generic enumerates every target set, a different count for an unrelated reason).
    {
        const std::int8_t v = heurarm::t_arm[heurarm::SL_RITUAL_PHANTOM_PRUNE];
        heurarm::t_arm[heurarm::SL_RITUAL_PHANTOM_PRUNE] = 0;
        const auto off = census(true, 3);
        heurarm::t_arm[heurarm::SL_RITUAL_PHANTOM_PRUNE] = v;
        CHECK(off == three);
    }
}

// THE NO-LAND FAMILY (StorageLandsProvider::NoLandPlanDominated, MTG_SL_NO_LAND_FOLD). With the drop unspent and a land in
// hand, "play no land" + casts is dominated by the same casts with the land played; the land plans keep every cast set.
TEST_CASE("storage lands: with a land in hand the no-land cast plans are folded; every cast set stays with a land")
{
    SearchedSL sp;
    static const StorageLandsProvider prov;
    // Drop of Honey is only a filler cast here (no opposing creature), so the USER's Drop situation prune
    // (MTG_STORAGELANDS_DROP_PRUNE) would refuse it; this test isolates the fold, not that prune.
    struct DropPruneOff
    {
        std::int8_t v = heurarm::t_arm[heurarm::STORAGELANDS_DROP_PRUNE];
        DropPruneOff() { heurarm::t_arm[heurarm::STORAGELANDS_DROP_PRUNE] = 0; }
        ~DropPruneOff() { heurarm::t_arm[heurarm::STORAGELANDS_DROP_PRUNE] = v; }
    } droppruneoff;
    auto census = [](bool provider)
    {
        GameState s; s.active_player_index = 0; s.turn_number = 3; s.players[1].life = 20;
        s.m_provider = provider ? &prov : nullptr;
        SLPut(s, "Forest", 10); SLPut(s, "Forest", 11);
        s.players[0].hand = { SLCard("Hollow Trees", 20), SLCard("Drop of Honey", 21), SLCard("Exploration", 22) };
        for (int i = 0; i < 4; ++i) { s.players[0].library.push_back(SLCard("Forest", 40 + i)); }
        int noland_casts = 0, land_drop = 0, land_expl = 0;
        const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
        // "Do nothing" (no land, no cast) survives the fold: either it is still enumerated or the hosts append it.
        bool pass = TurnSolver::HoldPassAppendedForTest(s, plans);
        for (const TurnSolver::Plan& p : plans) { if (p.land_to_play.empty() && p.actions.empty()) { pass = true; } }
        CHECK(pass);
        for (const TurnSolver::Plan& p : plans)
        {
            if (p.land_to_play.empty() && !p.actions.empty()) { ++noland_casts; }
            if (!p.land_to_play.empty() && SLCasts(p, "Drop of Honey")) { ++land_drop; }
            if (!p.land_to_play.empty() && SLCasts(p, "Exploration")) { ++land_expl; }
        }
        return std::array<int, 3>{ noland_casts, land_drop, land_expl };
    };
    const auto generic = census(false), sl = census(true);
    CHECK(generic[0] > 0);
    CHECK(sl[0] == 0);
    CHECK(sl[1] == generic[1]);
    CHECK(sl[2] == generic[2]);
    CHECK(sl[1] > 0);
    CHECK(sl[2] > 0);
}

// THE TURN-1 LAND ORDER (MTG_SL_T1_TAPPED_FIRST / MTG_SL_T1_STORAGE_FIRST; reference s6 gi5, 2026-12-04). Nothing castable
// on turn 1: the ranker's untapped-first order plays Gemstone Mine; the tapped-first opt-in plays the first tapped land
// in hand (Tinder Farm here); with storage-first on top, the storage battery (Hollow Trees). Both default OFF.
TEST_CASE("storage lands: the turn-1 land order -- untapped by default, tapped-first, then the storage battery first")
{
    static const StorageLandsProvider prov;
    struct ArmGuard
    {
        std::int8_t a, b;
        ArmGuard() : a(heurarm::t_arm[heurarm::SL_T1_TAPPED_FIRST]), b(heurarm::t_arm[heurarm::SL_T1_STORAGE_FIRST]) {}
        ~ArmGuard() { heurarm::t_arm[heurarm::SL_T1_TAPPED_FIRST] = a; heurarm::t_arm[heurarm::SL_T1_STORAGE_FIRST] = b; }
    } guard;
    auto pick = [](int turn, int tapped_first, int storage_first)
    {
        heurarm::t_arm[heurarm::SL_T1_TAPPED_FIRST]  = static_cast<std::int8_t>(tapped_first);
        heurarm::t_arm[heurarm::SL_T1_STORAGE_FIRST] = static_cast<std::int8_t>(storage_first);
        GameState s; s.active_player_index = 0; s.turn_number = turn; s.players[1].life = 20;
        s.m_provider = &prov;
        s.players[0].hand = { SLCard("Gemstone Mine", 20), SLCard("Tinder Farm", 21), SLCard("Hollow Trees", 22),
                              SLCard("Seething Song", 23) };
        const int i = GreedyLandChoiceIndex(s);
        REQUIRE(i >= 0);
        return std::string(s.players[0].hand[static_cast<std::size_t>(i)].m_name.c_str());
    };
    CHECK(pick(1, 0, 0) == "Gemstone Mine");
    CHECK(pick(1, 0, 1) == "Gemstone Mine");   // storage-first only orders WITHIN the tapped-first order
    CHECK(pick(1, 1, 0) == "Tinder Farm");
    CHECK(pick(1, 1, 1) == "Hollow Trees");
    CHECK(pick(2, 1, 1) == "Gemstone Mine");   // turn 1 only
}

// ---- 2026-12-04 USER ruling D1 (re-ruled): the storage activation removes the AMOUNT the plan needs ---------------------
// "Unspent storage mana: that is kind of weird and not how it works in real games. You need to choose the amount and that
// should just be based on what you need to cast. In this deck that is easy to do as part of one plan." -- and for
// Dragonstorm, "just using all of the storage mana is fine". DecisionProvider::StorageActivationAmount: Storage Lands
// answers PlanExact (StorageTrimToBill settles the amount at the activating payment, from the line's bill), Dragonstorm
// All. The selection order (required colours, fewest storage lands, most counters kept) applies under both.
namespace {
const StorageLandsProvider& SLProv() { static const StorageLandsProvider p; return p; }
// Drop of Honey as a plain {G} filler cast (no opposing creature): the USER's Drop situation prune
// (MTG_STORAGELANDS_DROP_PRUNE) would refuse it, so a test that only checks the storage amount pins that prune off.
struct SLDropPruneOff
{
    std::int8_t v = heurarm::t_arm[heurarm::STORAGELANDS_DROP_PRUNE];
    SLDropPruneOff() { heurarm::t_arm[heurarm::STORAGELANDS_DROP_PRUNE] = 0; }
    ~SLDropPruneOff() { heurarm::t_arm[heurarm::STORAGELANDS_DROP_PRUNE] = v; }
};
const DragonstormProvider&  DSProv() { static const DragonstormProvider p; return p; }
int SLStored(const GameState& g)
{
    int n = 0;
    for (const Permanent& p : g.battlefield) { n += p.storage_counters; }
    return n;
}
// Every main plan of `s` casting exactly `casts` spells (and nothing else), applied in BOTH worlds; `check` runs on each.
template <class F> bool SLBothWorlds(const GameState& s, int casts, F check)
{
    for (const TurnSolver::Plan& pl : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (SLCasts(pl) != casts || static_cast<int>(pl.actions.size()) != casts) { continue; }
        GameState ro = s;
        TurnSolver::ApplyPlan(ro, pl, true);
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        MtgTestSeam::CommitPhasePlan(eng, pl, true);
        GameState ex = s;
        eng.TakeTurn(ex, true, SLResolveStack);
        check(ro);
        check(ex);
        return true;
    }
    return false;
}
}   // namespace

TEST_CASE("storage amount: the provider answers -- Storage Lands exact, Dragonstorm and the default all")
{
    GameState s;
    CHECK(SLProv().StorageActivationAmount(s) == StorageAmount::PlanExact);
    CHECK(DSProv().StorageActivationAmount(s) == StorageAmount::All);
    static const GenericProvider generic;
    CHECK(generic.StorageActivationAmount(s) == StorageAmount::All);
    s.m_provider = &SLProv();
    CHECK(StorageAmountExact(s));
    s.m_provider = &DSProv();
    CHECK_FALSE(StorageAmountExact(s));
}

// Worldfire (USER 2026-12-05): "keeping extra counters is better than using all of them on a turn where we cannot go off."
// All on a turn whose mana ceiling reaches Worldfire's nine, the plan's exact amount on a turn that cannot.
TEST_CASE("storage amount: Worldfire bursts all only on a turn that can go off")
{
    static const WorldfireProvider wf;
    GameState s; s.active_player_index = 0; s.turn_number = 3;
    SLPut(s, "Mercadian Bazaar", 10).storage_counters = 2;
    SLPut(s, "Island", 11);
    CHECK(wf.StorageActivationAmount(s) == StorageAmount::PlanExact);   // Bazaar 2 + Island 1 = 3 < 9: a setup turn
    SLPut(s, "Mercadian Bazaar", 12).storage_counters = 5;
    CHECK(wf.StorageActivationAmount(s) == StorageAmount::PlanExact);   // 2 + 5 + 1 = 8: still short
    s.players[0].hand.push_back(SLCard("Seething Song", 20));         // + Song's net 2 = 10
    CHECK(wf.StorageActivationAmount(s) == StorageAmount::All);
}

// A plan needing fewer counters than the land holds leaves the rest on it, nothing floating.
TEST_CASE("storage amount: exact -- a 3-mana bill from Dwarven Hold 4 removes 3 and leaves 1 on the land")
{
    GameState s; s.active_player_index = 0; s.turn_number = 5; s.players[1].life = 20;
    s.m_provider = &SLProv();
    SLPut(s, "Dwarven Hold", 10).storage_counters = 4;
    ManaCost c3; c3.generic = 2; c3.red = 1;
    ManaPool avail = AvailableManaPool(s, nullptr);
    AIEngine ai;
    REQUIRE(MtgTestSeam::TapForCost(ai, s, c3, avail, false));
    CHECK(s.battlefield[0].tapped);
    CHECK(s.battlefield[0].storage_counters == 1);
    CHECK(s.floating_mana.Total() == 0);
}

TEST_CASE("storage amount: Dragonstorm removes every counter (the surplus floats)")
{
    GameState s; s.active_player_index = 0; s.turn_number = 5; s.players[1].life = 20;
    s.m_provider = &DSProv();
    SLPut(s, "Dwarven Hold", 10).storage_counters = 4;
    ManaCost c3; c3.generic = 2; c3.red = 1;
    ManaPool avail = AvailableManaPool(s, nullptr);
    AIEngine ai;
    REQUIRE(MtgTestSeam::TapForCost(ai, s, c3, avail, false));
    CHECK(s.battlefield[0].tapped);
    CHECK(s.battlefield[0].storage_counters == 0);
    CHECK(s.floating_mana.red == 1);
}

// The float the rest of the applying line owes is kept: the line hold says two more {G} are coming.
TEST_CASE("storage amount: exact -- the payment keeps what the rest of the line owes, the rest stays on the land")
{
    GameState s; s.active_player_index = 0; s.turn_number = 5; s.players[1].life = 20;
    s.m_provider = &SLProv();
    SLPut(s, "Rushwood Grove", 10).storage_counters = 5;
    ManaCost line; line.green = 3;
    LineUnpaidCostScope _luc(line);
    ManaCost g1; g1.green = 1;
    ManaPool avail = AvailableManaPool(s, nullptr);
    AIEngine ai;
    REQUIRE(MtgTestSeam::TapForCost(ai, s, g1, avail, false));
    CHECK(s.battlefield[0].tapped);
    CHECK(s.floating_mana.green == 2);                 // the line's next two {G}
    CHECK(s.battlefield[0].storage_counters == 2);     // 5 - 3: the plan's whole need, one activation
}

// Two (here three) spells of one plan draw on ONE activation, which removes exactly their total: Drop of Honey,
// Burgeoning and Exploration ({G} each) off Rushwood Grove 5 -> 3 removed, 2 kept, nothing floating, both worlds.
TEST_CASE("storage amount: exact -- several casts of one plan share one activation and remove exactly their total")
{
    SLDropPruneOff dropoff;
    GameState s; s.active_player_index = 0; s.turn_number = 5; s.players[1].life = 20;
    s.m_provider = &SLProv();
    SLPut(s, "Rushwood Grove", 10).storage_counters = 5;
    s.players[0].hand = { SLCard("Drop of Honey", 20), SLCard("Burgeoning", 21), SLCard("Exploration", 22) };
    for (int i = 0; i < 4; ++i) { s.players[0].library.push_back(SLCard("Forest", 40 + i)); }
    const bool found = SLBothWorlds(s, 3, [](const GameState& g)
    {
        CHECK(g.battlefield[0].card.m_name.str() == "Rushwood Grove");
        CHECK(g.battlefield[0].tapped);
        CHECK(g.battlefield[0].storage_counters == 2);
        CHECK(g.floating_mana.Total() == 0);
    });
    CHECK(found);
}

// ...and under All the same plan burns the whole battery (two {G} float away).
TEST_CASE("storage amount: all -- the same plan removes every counter")
{
    GameState s; s.active_player_index = 0; s.turn_number = 5; s.players[1].life = 20;
    s.m_provider = &DSProv();
    SLPut(s, "Rushwood Grove", 10).storage_counters = 5;
    s.players[0].hand = { SLCard("Drop of Honey", 20), SLCard("Burgeoning", 21), SLCard("Exploration", 22) };
    for (int i = 0; i < 4; ++i) { s.players[0].library.push_back(SLCard("Forest", 40 + i)); }
    const bool found = SLBothWorlds(s, 3, [](const GameState& g)
    {
        CHECK(g.battlefield[0].tapped);
        CHECK(g.battlefield[0].storage_counters == 0);
    });
    CHECK(found);
}

// Multi-land: no single land covers Emrakul's {15} beyond the float, so two are activated, and the one surplus counter
// stays on the larger activation (concentrated). Bazaar 3 + Hold 4 over eight floating {R}: 7 needed, 7 removed.
TEST_CASE("storage amount: exact -- two lands activated for one bill remove exactly the bill, the surplus on the larger")
{
    GameState s; s.active_player_index = 0; s.turn_number = 5; s.players[1].life = 20;
    s.m_provider = &SLProv();
    SLPut(s, "Mercadian Bazaar", 10).storage_counters = 3;
    SLPut(s, "Dwarven Hold", 11).storage_counters = 5;
    s.floating_mana.red = 8;
    ManaCost c15; c15.generic = 15;
    ManaPool avail = AvailableManaPool(s, nullptr);
    AIEngine ai;
    REQUIRE(MtgTestSeam::TapForCost(ai, s, c15, avail, false));
    CHECK(s.battlefield[0].tapped);
    CHECK(s.battlefield[1].tapped);
    CHECK(s.floating_mana.Total() == 0);
    CHECK(s.battlefield[0].storage_counters == 0);
    CHECK(s.battlefield[1].storage_counters == 1);
}

// The ruling's first example: "If we have one with 1 counter and don't need just that counter, we should charge that
// one." A 3-mana bill over Hold 4 + Bazaar 1: the Hold alone pays (exact: 3 of its 4), the Bazaar charges.
TEST_CASE("storage amount: a 1-counter land whose counter is not needed is held to charge")
{
    GameState s; s.active_player_index = 0; s.turn_number = 5; s.players[1].life = 20;
    s.m_provider = &SLProv();
    SLPut(s, "Mercadian Bazaar", 10).storage_counters = 1;
    SLPut(s, "Dwarven Hold", 11).storage_counters = 4;
    ManaCost c3; c3.generic = 2; c3.red = 1;
    ManaPool avail = AvailableManaPool(s, nullptr);
    AIEngine ai;
    REQUIRE(MtgTestSeam::TapForCost(ai, s, c3, avail, false));
    CHECK_FALSE(s.battlefield[0].tapped);
    CHECK(s.battlefield[0].storage_counters == 1);
    CHECK(s.battlefield[1].tapped);
    CHECK(s.battlefield[1].storage_counters == 1);
    CHECK(s.floating_mana.Total() == 0);
}

// The ruling's flip side: "if we don't need 4 mana then we should try to hold the one with 4 counters." A 2-mana bill
// over Hold 4 + Bazaar 2: the Bazaar pays exactly and the Hold is held.
TEST_CASE("storage amount: the 4-counter land is held when 4 mana is not needed")
{
    GameState s; s.active_player_index = 0; s.turn_number = 5; s.players[1].life = 20;
    s.m_provider = &SLProv();
    SLPut(s, "Dwarven Hold", 10).storage_counters = 4;
    SLPut(s, "Mercadian Bazaar", 11).storage_counters = 2;
    ManaCost c2; c2.generic = 1; c2.red = 1;
    ManaPool avail = AvailableManaPool(s, nullptr);
    AIEngine ai;
    REQUIRE(MtgTestSeam::TapForCost(ai, s, c2, avail, false));
    CHECK_FALSE(s.battlefield[0].tapped);
    CHECK(s.battlefield[0].storage_counters == 4);
    CHECK(s.battlefield[1].tapped);
    CHECK(s.floating_mana.Total() == 0);
}

// THE USER's SELECTION ORDER (2026-11-29 ~08:00 UTC; StorageSelectKey in SpellEffects.h, the one scorer both payers
// use): required colours, then the FEWEST storage lands tapped, then the most counters retained, then the more
// concentrated next-turn counts. Both of the USER's examples:
//   {4,2,1} need 3 -> tap the 4 alone (1 kept; next turn 1,3,2) -- NOT the exact 2 + 1 (next turn 5,0,0).
//   {4,3,2,1} need 3 -> tap the 3 (next turn 5,0,3,2) -- NOT the 4 partially (next turn 1,4,3,2).
TEST_CASE("storage amount: StorageSelectKey orders the USER's two examples")
{
    {   // {4,2,1} need 3. The 4 alone: 1 land, 3 removed -> 1, 2+1, 1+1. The 2+1: 2 lands -> 4+1, 0, 0.
        int n4[3] = { 1, 3, 2 }, n21[3] = { 5, 0, 0 };
        CHECK(MakeStorageSelectKey(1, 3, n4, 3, 3) < MakeStorageSelectKey(2, 3, n21, 3, 3));
    }
    {   // {4,3,2,1} need 3. The 3: 1 land -> 5,0,3,2. The 4 partially: 1 land -> 1,4,3,2. Same loss (3).
        int n3[4] = { 5, 0, 3, 2 }, n4[4] = { 1, 4, 3, 2 };
        CHECK(MakeStorageSelectKey(1, 3, n3, 4, 3) < MakeStorageSelectKey(1, 3, n4, 4, 3));
    }
    {   // Fewer lands outranks counters kept: one land losing 4 beats two lands losing 3.
        int a1[2] = { 0, 3 }, a2[2] = { 0, 0 };
        CHECK(MakeStorageSelectKey(1, 4, a1, 2, 4) < MakeStorageSelectKey(2, 3, a2, 2, 3));
    }
}

// The USER's second example through the per-cast payer: a 3-mana bill over Hold 4, Bazaar 3, Bazaar 2, Bazaar 1 taps
// the 3-counter Bazaar exactly; every other storage land stays untapped (and charges at end of turn).
TEST_CASE("storage amount: {4,3,2,1} for 3 taps the 3 (per-cast payer)")
{
    GameState s; s.active_player_index = 0; s.turn_number = 5; s.players[1].life = 20;
    s.m_provider = &SLProv();
    SLPut(s, "Dwarven Hold", 10).storage_counters = 4;
    SLPut(s, "Mercadian Bazaar", 11).storage_counters = 3;
    SLPut(s, "Mercadian Bazaar", 12).storage_counters = 2;
    SLPut(s, "Mercadian Bazaar", 13).storage_counters = 1;
    ManaCost c3; c3.generic = 2; c3.red = 1;
    ManaPool avail = AvailableManaPool(s, nullptr);
    AIEngine ai;
    REQUIRE(MtgTestSeam::TapForCost(ai, s, c3, avail, false));
    CHECK_FALSE(s.battlefield[0].tapped);
    CHECK(s.battlefield[1].tapped);
    CHECK_FALSE(s.battlefield[2].tapped);
    CHECK_FALSE(s.battlefield[3].tapped);
    CHECK(s.floating_mana.Total() == 0);
    CHECK(s.battlefield[0].storage_counters == 4);
    CHECK(s.battlefield[1].storage_counters == 0);
}

// The USER's first example: a 3-mana bill over Hold 4, Bazaar 2, Bazaar 1 taps the Hold alone (one land, 3 of its 4:
// next turn 1,3,2), not the exact 2 + 1 (next turn 5,0,0).
TEST_CASE("storage amount: {4,2,1} for 3 taps the 4 alone (per-cast payer)")
{
    GameState s; s.active_player_index = 0; s.turn_number = 5; s.players[1].life = 20;
    s.m_provider = &SLProv();
    SLPut(s, "Mercadian Bazaar", 10).storage_counters = 2;
    SLPut(s, "Mercadian Bazaar", 11).storage_counters = 1;
    SLPut(s, "Dwarven Hold", 12).storage_counters = 4;
    ManaCost c3; c3.generic = 2; c3.red = 1;
    ManaPool avail = AvailableManaPool(s, nullptr);
    AIEngine ai;
    REQUIRE(MtgTestSeam::TapForCost(ai, s, c3, avail, false));
    CHECK_FALSE(s.battlefield[0].tapped);
    CHECK_FALSE(s.battlefield[1].tapped);
    CHECK(s.battlefield[2].tapped);
    CHECK(s.battlefield[2].storage_counters == 1);
    CHECK(s.floating_mana.Total() == 0);
    CHECK(SLStored(s) == 7 - 3);
}

// Both apply worlds, through the whole-turn prepay: Reclamation Sage ({2}{G}) over Rushwood Grove 2, Rushwood Grove 1,
// Hollow Trees 4. The USER's {4,2,1} example: Hollow Trees alone, 3 of its 4 (exact), not the two Groves.
TEST_CASE("storage amount: {4,2,1} for 3 taps the 4 alone, rollout and executor alike")
{
    GameState s; s.active_player_index = 0; s.turn_number = 5; s.players[1].life = 20;
    s.m_provider = &SLProv();
    SLPut(s, "Rushwood Grove", 10).storage_counters = 2;
    SLPut(s, "Rushwood Grove", 11).storage_counters = 1;
    SLPut(s, "Hollow Trees", 12).storage_counters = 4;
    s.players[0].hand = { SLCard("Reclamation Sage", 20) };
    for (int i = 0; i < 4; ++i) { s.players[0].library.push_back(SLCard("Forest", 40 + i)); }
    const bool found = SLBothWorlds(s, 1, [](const GameState& g)
    {
        CHECK(SLCount(g, "Reclamation Sage") == 1);
        CHECK(g.battlefield[2].card.m_name.str() == "Hollow Trees");
        CHECK(g.battlefield[2].tapped);
        CHECK_FALSE(g.battlefield[0].tapped);
        CHECK_FALSE(g.battlefield[1].tapped);
        CHECK(g.battlefield[2].storage_counters == 1);
        CHECK(g.floating_mana.Total() == 0);
    });
    CHECK(found);
}

// The USER's {4,3,2,1} example, both worlds: Reclamation Sage ({2}{G}) over Hollow Trees 4, Rushwood Grove 3, 2, 1 --
// the 3-counter Grove pays.
TEST_CASE("storage amount: {4,3,2,1} for 3 taps the 3, rollout and executor alike")
{
    GameState s; s.active_player_index = 0; s.turn_number = 5; s.players[1].life = 20;
    s.m_provider = &SLProv();
    SLPut(s, "Hollow Trees", 10).storage_counters = 4;
    SLPut(s, "Rushwood Grove", 11).storage_counters = 3;
    SLPut(s, "Rushwood Grove", 12).storage_counters = 2;
    SLPut(s, "Rushwood Grove", 13).storage_counters = 1;
    s.players[0].hand = { SLCard("Reclamation Sage", 20) };
    for (int i = 0; i < 4; ++i) { s.players[0].library.push_back(SLCard("Forest", 40 + i)); }
    const bool found = SLBothWorlds(s, 1, [](const GameState& g)
    {
        CHECK(SLCount(g, "Reclamation Sage") == 1);
        CHECK_FALSE(g.battlefield[0].tapped);
        CHECK(g.battlefield[1].tapped);
        CHECK_FALSE(g.battlefield[2].tapped);
        CHECK_FALSE(g.battlefield[3].tapped);
        CHECK(g.battlefield[0].storage_counters == 4);
        CHECK(g.battlefield[1].storage_counters == 0);
    });
    CHECK(found);
}

// Multi-land through the whole-turn prepay, both worlds: Drop of Honey + Emrakul ({G} + {15} = 16) over Bazaar 6,
// Bazaar 5, Grove 4, Hollow Trees 3, Hold 2 and three renewable lands. 13 must come from storage; no two lands reach it,
// so three are activated and exactly 13 counters leave the board (20 -> 7), whichever three.
TEST_CASE("storage amount: exact -- the whole-turn prepay removes exactly the storage share of the bill (both worlds)")
{
    SLDropPruneOff dropoff;
    GameState s; s.active_player_index = 0; s.turn_number = 8; s.players[1].life = 20;
    s.m_provider = &SLProv();
    SLPut(s, "Mercadian Bazaar", 10).storage_counters = 6;
    SLPut(s, "Mercadian Bazaar", 11).storage_counters = 5;
    SLPut(s, "Rushwood Grove", 12).storage_counters = 4;
    SLPut(s, "Hollow Trees", 13).storage_counters = 3;
    SLPut(s, "Dwarven Hold", 14).storage_counters = 2;
    SLPut(s, "Forest", 15);
    SLPut(s, "Stomping Ground", 16);
    SLPut(s, "Tinder Farm", 17);
    s.players[0].hand = { SLCard("Drop of Honey", 20), SLCard("Emrakul, the Aeons Torn", 21) };
    for (int i = 0; i < 4; ++i) { s.players[0].library.push_back(SLCard("Forest", 40 + i)); }
    const bool found = SLBothWorlds(s, 2, [](const GameState& g)
    {
        CHECK(SLCount(g, "Emrakul, the Aeons Torn") == 1);
        CHECK(SLStored(g) == 20 - 13);
        CHECK(g.floating_mana.Total() == 0);
    });
    CHECK(found);
}

// 2HG: Fall of the Titans X=2 at both heads off Dwarven Hold 6 alone ({X}{X}{R} = 5): the Hold removes the five the
// bill needs and keeps 1, both worlds, the team pool down 2X = 4.
TEST_CASE("storage amount: exact in 2HG -- Fall at both heads removes only its cost (5 of 6) from the Hold (both worlds)")
{
    ScopedHeadsSL heads(2);
    GameState s; s.active_player_index = 0; s.turn_number = 5; s.players[1].life = 30;
    s.m_provider = &SLProv();
    SLPut(s, "Dwarven Hold", 10).storage_counters = 6;
    // Hold 6 alone: the enumerator offers the largest X the board pays (X=2, {2}{2}{R} = 5), so exact keeps 1.
    s.players[0].hand = { SLCard("Fall of the Titans", 21) };
    for (int i = 0; i < 4; ++i) { s.players[0].library.push_back(SLCard("Forest", 40 + i)); }
    bool found = false;
    for (const TurnSolver::Plan& pl : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (SLCasts(pl) != 1 || pl.actions.size() != 1 || pl.actions[0].chosen_x != 2) { continue; }
        FixedBurnPin pin;
        if (!DecodeFixedBurnPin(pl.actions[0].tutor_target.str(), pin) || pin.first != 0 || pin.second != kXBurnHead2)
        { continue; }
        found = true;
        GameState ro = s;
        TurnSolver::ApplyPlan(ro, pl, true);
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        MtgTestSeam::CommitPhasePlan(eng, pl, true);
        GameState ex = s;
        eng.TakeTurn(ex, true, SLResolveStack);
        for (const GameState* g : { &ro, &ex })
        {
            CHECK(g->players[1].life == 26);
            CHECK(g->battlefield[0].card.m_name.str() == "Dwarven Hold");
            CHECK(g->battlefield[0].tapped);
            CHECK(g->battlefield[0].storage_counters == 1);
            CHECK(g->floating_mana.Total() == 0);
        }
        break;
    }
    CHECK(found);
}

// ---- 2026-11-29 USER ruling D4: Fall of the Titans' targets are restricted only by the provider's heuristic prune ------
// "The targets for Fall of the Titans don't need to be restricted except by heuristic prunes. Realistically we always go
// face with it and can hit either the other player (in 2HG) or an opponent creature otherwise."
namespace {
bool SLHasSet(const std::vector<FixedBurnPin>& v, int a, int b)
{ return std::any_of(v.begin(), v.end(), [&](const FixedBurnPin& p) { return p.first == a && p.second == b; }); }
}
TEST_CASE("fall of the titans: the engine enumerates every legal set of up to two targets")
{
    ScopedHeadsSL heads(1);
    GameState s; s.active_player_index = 0; s.turn_number = 5; s.players[1].life = 20;
    SLPut(s, "Emrakul, the Aeons Torn", 10);   // protection from colored spells: never a target of Fall
    SLSpawn(s, 3);
    const int spawn = s.battlefield.back().card.m_number;
    const CardDefinition& fall = SLDef("Fall of the Titans");
    REQUIRE(XBurnPinnable(fall));
    const auto all = XBurnTargetSetsAll(s, 0, fall, false);
    // targets: opponent, you, the spawn -> 1 empty + 3 singles + 3 pairs
    CHECK(all.size() == 7);
    CHECK(SLHasSet(all, -2, -2));
    CHECK(SLHasSet(all, 0, -2));
    CHECK(SLHasSet(all, 0, -1));
    CHECK(SLHasSet(all, 0, spawn));
    CHECK(SLHasSet(all, -1, spawn));
    for (const FixedBurnPin& p : all) { CHECK(p.first != 10); CHECK(p.second != 10); }
    { ScopedHeadsSL h2(2); CHECK(SLHasSet(XBurnTargetSetsAll(s, 0, fall, false), 0, kXBurnHead2)); }
}

TEST_CASE("fall of the titans: the Storage Lands provider keeps face first, plus an opponent creature or the second head")
{
    static const StorageLandsProvider sl;
    GameState s; s.active_player_index = 0; s.turn_number = 5; s.players[1].life = 20;
    s.m_provider = &sl;
    SLPut(s, "Forest", 10);
    SLSpawn(s, 3);
    const int spawn = s.battlefield.back().card.m_number;
    const CardDefinition& fall = SLDef("Fall of the Titans");
    {
        ScopedHeadsSL heads(1);
        const auto kept = XBurnTargetSets(s, 0, fall, false);
        CHECK(kept.size() == 2);
        CHECK(SLHasSet(kept, 0, -2));
        CHECK(SLHasSet(kept, 0, spawn));
    }
    {
        ScopedHeadsSL heads(2);
        const auto kept = XBurnTargetSets(s, 0, fall, false);
        REQUIRE(kept.size() == 1);
        CHECK(SLHasSet(kept, 0, kXBurnHead2));
    }
}

// Both worlds resolve a pinned set identically: Fall X=3 at the opponent and its 3/3 creature.
// With the Storage Lands provider's prune ON (its kept sets) and OFF (a provider that prunes nothing: the engine's
// complete set), the face + creature set is offered and both worlds resolve it.
TEST_CASE("fall of the titans: face + an opponent creature, rollout and executor agree")
{
    ScopedHeadsSL heads(1);
    static const StorageLandsProvider sl;
    static const GenericProvider unpruned;
    const DecisionProvider* provs[2] = { &sl, &unpruned };
    for (const DecisionProvider* prov : provs)
    {
    CAPTURE(prov->Name());
    GameState s; s.active_player_index = 0; s.turn_number = 5; s.players[1].life = 20;
    s.m_provider = prov;
    for (int i = 0; i < 7; ++i) { SLPut(s, "Stomping Ground", 10 + i); }
    SLSpawn(s, 3);
    const int spawn = s.battlefield.back().card.m_number;
    s.players[0].hand = { SLCard("Fall of the Titans", 30) };
    for (int i = 0; i < 4; ++i) { s.players[0].library.push_back(SLCard("Forest", 40 + i)); }
    bool found = false;
    for (const TurnSolver::Plan& pl : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (SLCasts(pl) != 1 || pl.actions.size() != 1 || pl.actions[0].chosen_x != 3) { continue; }
        FixedBurnPin pin;
        if (!DecodeFixedBurnPin(pl.actions[0].tutor_target.str(), pin) || pin.first != 0 || pin.second != spawn) { continue; }
        found = true;
        GameState ro = s;
        TurnSolver::ApplyPlan(ro, pl, true);
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        MtgTestSeam::CommitPhasePlan(eng, pl, true);
        GameState ex = s;
        eng.TakeTurn(ex, true, SLResolveStack);
        for (const GameState* g : { &ro, &ex })
        {
            CHECK(g->players[1].life == 17);
            CHECK(std::none_of(g->battlefield.begin(), g->battlefield.end(),
                               [&](const Permanent& p) { return p.card.m_number == spawn; }));
        }
        break;
    }
    CHECK(found);
    }
}
