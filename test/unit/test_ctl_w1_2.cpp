// Control-deck build batch W1-2 (Pinger + walker effects), 2026-12-24. Every case is prefixed "W1-2 " so the integrator
// can filter them (-tc='W1-2*'). Sections, in commit order:
//   * E2  -- a tap ping's damage carries its source: deathtouch / lifelink (CR 702.2b / 702.15b, last-known information)
//            and the Curiosity "deals damage to an opponent" draw (ResolveTapPing -> DealPermanentAbilityDamage).
//   * E1  -- the tap ping is a SEARCHED action (ActivatePermAbility / TapPing, target on sac_victim_id), lockstep in the
//            rollout (TurnSolver::ApplyPlan) and the executor; PG3 -- the end-step sweep is a fold only vs the passive
//            opponent with no timing reader live.
//   * cards -- Basilisk Collar / Gorgon's Head (PG5), Goblin Sharpshooter, Chandra's Spitfire, Master of Cruelties,
//            Razorfin Hunter, Ajani Vengeant, Sorin the Mirthless, Ob Nixilis Reignited, Narset, Parter of Veils.
#include <doctest/doctest.h>
#include "ai/AIEngine.h"
#include "ai/Blocking.h"
#include "ai/Combat.h"
#include "core/DamageReflection.h"
#include "ai/DecisionProviders.h"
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
#include <set>
#include <string>
#include <vector>

namespace
{
const CardDefinition& W12Def(const char* name)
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
Card W12Card(const char* name, int number)
{
    Card c = W12Def(name).card;
    c.m_number = number;
    return c;
}
Permanent& W12Put(GameState& s, const char* name, int number, int controller = 0, bool sick = false)
{
    Permanent p;
    p.card = W12Card(name, number);
    p.controller_index = p.owner_index = controller;
    p.entered_this_turn = sick;
    const CardDefinition& d = W12Def(name);
    if (d.params.loyalty_start > 0)
    {
        p.loyalty = d.params.loyalty_start;
        p.counters.Add(Counter{Counter::Type::Loyalty, p.loyalty});
    }
    s.battlefield.push_back(p);
    return s.battlefield.back();
}
GameState W12Board(int opp_life = 20)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = opp_life;
    s.players[0].lands_played_this_turn = 1;
    s.deck_has_tap_ping   = true;   // StampDeckTraits' stamp for a list with a tap pinger
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(W12Card("Island", 40 + k)); }
    for (int k = 0; k < 10; ++k) { s.players[1].library.push_back(W12Card("Mountain", 60 + k)); }
    return s;
}
int W12Index(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}
const Permanent* W12Find(const GameState& s, int number)
{
    const int i = W12Index(s, number);
    return i < 0 ? nullptr : &s.battlefield[static_cast<std::size_t>(i)];
}
TurnSolver::Plan W12Plan(const std::vector<Action>& acts) { TurnSolver::Plan p; p.actions = acts; return p; }
Action W12Ping(const char* pinger, int number, int target)
{
    Action a;
    a.kind          = Action::Kind::ActivatePermAbility;
    a.card_name     = pinger;
    a.def           = &W12Def(pinger);
    a.hand_index    = -1;
    a.sac_source_id = number;
    a.sac_victim_id = target;
    a.ability_mode  = Action::AbilityMode::TapPing;
    a.chosen_x      = 1;
    a.cost          = ManaCost{};
    return a;
}
Action W12Loyalty(const char* walker, int number, int ability, int target = 0, int keep = -1)
{
    Action a;
    a.kind            = Action::Kind::ActivateLoyalty;
    a.card_name       = walker;
    a.hand_index      = -1;
    a.cost            = ManaCost{};
    a.sac_source_id   = number;
    a.loyalty_ability = ability;
    a.enchant_target  = target;
    a.ponder_keep     = keep;
    a.is_noncreature  = true;
    return a;
}
}   // namespace

// =====================================================================================================================
// E2 -- the tap ping's damage carries its source
// =====================================================================================================================

TEST_CASE("W1-2 E2: a Curiosity'd tap pinger's face ping draws (noncombat damage to an opponent)")
{
    GameState s = W12Board();
    s.deck_has_draw_ping = true;   // the deck holds Curiosity (StampDeckTraits)
    W12Put(s, "Vulshok Sorcerer", 11);
    Permanent& cur = W12Put(s, "Curiosity", 12);
    cur.aura_attached_to = 11;
    const std::size_t hand0 = s.players[0].hand.size();
    const std::size_t lib0  = s.players[0].library.size();
    ResolveTapPing(s, 0, static_cast<std::size_t>(W12Index(s, 11)), W12Def("Vulshok Sorcerer"), /*ask_human=*/false);
    CHECK(s.players[1].life == 19);
    CHECK(s.players[0].hand.size() == hand0 + 1);       // fails without E2: ResolveTapPing never fired Curiosity
    CHECK(s.players[0].library.size() == lib0 - 1);
}

TEST_CASE("W1-2 E2: a lifelink pinger gains what its ping deals (face and creature); a deathtouch ping kills any creature")
{
    {
        GameState s = W12Board();
        Permanent& v = W12Put(s, "Vulshok Sorcerer", 11);
        v.card.AddKeyword(Keyword::Lifelink);
        ResolveTapPing(s, 0, static_cast<std::size_t>(W12Index(s, 11)), W12Def("Vulshok Sorcerer"), false);
        CHECK(s.players[1].life == 19);
        CHECK(s.players[0].life == 21);                 // fails without E2
    }
    {
        GameState s = W12Board();
        Permanent& v = W12Put(s, "Vulshok Sorcerer", 11);
        v.card.AddKeyword(Keyword::Deathtouch);
        v.card.AddKeyword(Keyword::Lifelink);
        W12Put(s, "Gray Merchant of Asphodel", 90, /*controller=*/1);   // a 2/4: only deathtouch kills it with 1
        ResolveTapPing(s, 0, static_cast<std::size_t>(W12Index(s, 11)), W12Def("Vulshok Sorcerer"), false, 90);
        CHECK(W12Find(s, 90) == nullptr);               // fails without E2 (1 damage to a 2/4)
        CHECK(s.players[0].life == 21);
        CHECK(s.players[1].life == 20);
    }
    {
        // Last-known information: the keywords are read at activation, not from the post-resolution board.
        GameState s = W12Board();
        W12Put(s, "Vulshok Sorcerer", 11);
        W12Put(s, "Gray Merchant of Asphodel", 90, 1);
        ResolveTapPing(s, 0, static_cast<std::size_t>(W12Index(s, 11)), W12Def("Vulshok Sorcerer"), false, 90);
        REQUIRE(W12Find(s, 90) != nullptr);             // no deathtouch: 1 damage marked, survives
        CHECK(W12Find(s, 90)->damage == 1);
        CHECK(s.players[0].life == 20);
    }
}

// =====================================================================================================================
// E1 -- the searched tap ping; PG3 -- the end-step sweep's premise
// =====================================================================================================================

TEST_CASE("W1-2 E1: the passive goldfish with no timing reader offers no searched ping (the folds keep it, byte-identical)")
{
    GameState s = W12Board();
    W12Put(s, "Vulshok Sorcerer", 11);
    W12Put(s, "Gray Merchant of Asphodel", 90, 1);
    std::vector<int> t{ 7 };
    CollectTapPingTargets(s, 0, *W12Find(s, 11), true, t);
    CHECK(t.empty());
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        for (const Action& a : p.actions)
        { CHECK_FALSE((a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == PermAbilityMode::TapPing)); }
    }
}

TEST_CASE("W1-2 E1: vs a LIVE opponent the ping's target is searched -- the face and each opposing creature, copies folded")
{
    GameState s = W12Board();
    s.ctrl_block = 1;                                    // a blocking control replay: the opponent is live
    W12Put(s, "Vulshok Sorcerer", 11);                   // "any target"
    W12Put(s, "Cinder Pyromancer", 12);                  // "target player"
    W12Put(s, "Gray Merchant of Asphodel", 90, 1);
    W12Put(s, "Gray Merchant of Asphodel", 91, 1);       // field-identical to #90: folded
    W12Put(s, "Goblin Fireslinger", 92, 1);
    std::vector<int> t;
    CollectTapPingTargets(s, 0, *W12Find(s, 11), true, t);
    CHECK(t == std::vector<int>{ 0, 90, 92 });           // fails without E1 (no such enumeration)
    CollectTapPingTargets(s, 0, *W12Find(s, 12), true, t);
    CHECK(t == std::vector<int>{ 0 });                   // a player-only pinger: the face alone
    // A damaged copy is no longer interchangeable: both are offered.
    s.battlefield[static_cast<std::size_t>(W12Index(s, 91))].damage = 1;
    CollectTapPingTargets(s, 0, *W12Find(s, 11), true, t);
    CHECK(t == std::vector<int>{ 0, 90, 91, 92 });
    // The enumeration emits one TapPing action per target, the target on sac_victim_id.
    std::set<int> seen;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        for (const Action& a : p.actions)
        {
            if (a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == PermAbilityMode::TapPing
                && a.sac_source_id == 11)
            { seen.insert(a.sac_victim_id); }
        }
    }
    CHECK(seen == std::set<int>{ 0, 90, 91, 92 });
}

TEST_CASE("W1-2 E1: a searched creature ping resolves the same in the rollout and the executor; a gone target fizzles")
{
    GameState s = W12Board();
    s.ctrl_block = 1;
    W12Put(s, "Vulshok Sorcerer", 11);
    W12Put(s, "Goblin Fireslinger", 92, 1);              // a 1/1
    const TurnSolver::Plan pick = W12Plan({ W12Ping("Vulshok Sorcerer", 11, 92) });
    GameState ro = s;
    TurnSolver::ApplyPlan(ro, pick, true);
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, pick, true);
    GameState ex = s;
    eng.TakeTurn(ex, true, [](GameState&) {});
    for (const GameState* g : { &ro, &ex })
    {
        CHECK(W12Find(*g, 92) == nullptr);               // fails without the pin: the ping went to the face
        CHECK(g->players[1].life == 20);
        REQUIRE(W12Find(*g, 11) != nullptr);
        CHECK(W12Find(*g, 11)->tapped);
    }
    // The target left before the ping: not activated (the Sorcerer stays untapped), nothing dealt.
    GameState z = s;
    z.battlefield.erase(z.battlefield.begin() + W12Index(z, 92));
    TurnSolver::ApplyPlan(z, pick, true);
    CHECK_FALSE(W12Find(z, 11)->tapped);
    CHECK(z.players[1].life == 20);
}

TEST_CASE("W1-2 E1: a Curiosity on the pinger makes the face ping's TIMING live -- offered in the main vs the goldfish")
{
    GameState s = W12Board();
    s.deck_has_draw_ping = true;
    W12Put(s, "Vulshok Sorcerer", 11);
    W12Put(s, "Gray Merchant of Asphodel", 90, 1);
    std::vector<int> t;
    CollectTapPingTargets(s, 0, *W12Find(s, 11), true, t);
    CHECK(t.empty());                                    // no Curiosity yet
    Permanent& cur = W12Put(s, "Curiosity", 12);
    cur.aura_attached_to = 11;
    CollectTapPingTargets(s, 0, *W12Find(s, 11), true, t);
    CHECK(t == std::vector<int>{ 0 });                   // the face only: a goldfish creature is not a target
}

TEST_CASE("W1-2 PG3: the end-step sweep taps a pinger vs the goldfish, never vs a live opponent (it may block)")
{
    for (const int live : { 0, 1 })
    {
        GameState s = W12Board();
        s.ctrl_block = static_cast<std::uint8_t>(live);
        W12Put(s, "Goblin Fireslinger", 11);
        PingDorkEndSweep(s, 0);
        CHECK(W12Find(s, 11)->tapped == (live == 0));
        CHECK(s.players[1].life == (live == 0 ? 19 : 20));
    }
}

// =====================================================================================================================
// Basilisk Collar / Gorgon's Head -- PG5 equip_grants_deathtouch (+ the sourced ping, E2)
// =====================================================================================================================

TEST_CASE("W1-2 PG5: Basilisk Collar / Gorgon's Head carry their params; the equipped creature has deathtouch")
{
    const CardDefinition& c = W12Def("Basilisk Collar");
    CHECK(c.params.is_equipment);
    CHECK(c.params.equip_grants_deathtouch);
    CHECK(c.params.equip_grants_lifelink);
    const CardDefinition& g = W12Def("Gorgon's Head");
    CHECK(g.params.equip_grants_deathtouch);
    CHECK_FALSE(g.params.equip_grants_lifelink);
    GameState s = W12Board();
    W12Put(s, "Razorfin Hunter", 11);
    W12Put(s, "Gorgon's Head", 12);
    CHECK_FALSE(CreatureHasDeathtouch(*W12Find(s, 11), s));
    s.battlefield[static_cast<std::size_t>(W12Index(s, 12))].equipped_to = 11;
    CHECK(CreatureHasDeathtouch(*W12Find(s, 11), s));    // fails without PG5
    CHECK_FALSE(CreatureHasLifelink(*W12Find(s, 11), s));
}

TEST_CASE("W1-2 PG5: a Collar'd pinger's ping kills any creature and gains 1; Gorgon's kills without life; indestructible survives")
{
    {
        GameState s = W12Board();
        W12Put(s, "Razorfin Hunter", 11);
        W12Put(s, "Basilisk Collar", 12).equipped_to = 11;
        W12Put(s, "Gray Merchant of Asphodel", 90, 1);
        ResolveTapPing(s, 0, static_cast<std::size_t>(W12Index(s, 11)), W12Def("Razorfin Hunter"), false, 90);
        CHECK(W12Find(s, 90) == nullptr);                // fails without PG5 (1 damage to a 2/4)
        CHECK(s.players[0].life == 21);
    }
    {
        GameState s = W12Board();
        W12Put(s, "Razorfin Hunter", 11);
        W12Put(s, "Gorgon's Head", 12).equipped_to = 11;
        W12Put(s, "Gray Merchant of Asphodel", 90, 1);
        ResolveTapPing(s, 0, static_cast<std::size_t>(W12Index(s, 11)), W12Def("Razorfin Hunter"), false, 90);
        CHECK(W12Find(s, 90) == nullptr);
        CHECK(s.players[0].life == 20);
    }
    {
        GameState s = W12Board();
        W12Put(s, "Razorfin Hunter", 11);
        W12Put(s, "Gorgon's Head", 12).equipped_to = 11;
        W12Put(s, "Ulamog, the Ceaseless Hunger", 90, 1);
        ResolveTapPing(s, 0, static_cast<std::size_t>(W12Index(s, 11)), W12Def("Razorfin Hunter"), false, 90);
        REQUIRE(W12Find(s, 90) != nullptr);              // indestructible: deathtouch's destroy does nothing
        CHECK(W12Find(s, 90)->damage == 1);
    }
}

TEST_CASE("W1-2 PG5: a deathtouch equip is offered onto every host vs a live opponent, and not vs the goldfish")
{
    for (const int live : { 0, 1 })
    {
        GameState s = W12Board();
        s.ctrl_block = static_cast<std::uint8_t>(live);
        for (int k = 0; k < 3; ++k) { W12Put(s, "Mountain", 30 + k); }
        W12Put(s, "Razorfin Hunter", 11);
        W12Put(s, "Goblin Fireslinger", 13);
        W12Put(s, "Gorgon's Head", 12);
        std::set<int> hosts;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
        {
            for (const Action& a : p.actions)
            { if (a.kind == Action::Kind::Equip && a.sac_source_id == 12) { hosts.insert(a.sac_victim_id); } }
        }
        std::string hs;
        for (int h : hosts) { hs += " " + std::to_string(h); }
        // The candidate menu (before plan enumeration): tells an admission drop from a plan-level drop.
        std::string cs;
        for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
        { if (a.kind == Action::Kind::Equip && a.sac_source_id == 12) { cs += " " + std::to_string(a.sac_victim_id); } }
        INFO("live=", live, " hosts:", hs, " candidates:", cs);
        if (live) { CHECK(hosts == std::set<int>{ 11, 13 }); }   // fails without PG5 (rider delta 0: never offered)
        else      { CHECK(hosts.empty()); }                      // goldfish: no reader, byte-identical
    }
}

// =====================================================================================================================
// Goblin Sharpshooter -- doesn't untap in the untap step; any creature death untaps it
// =====================================================================================================================

TEST_CASE("W1-2 Sharpshooter: it stays tapped through the untap step, in the rollout and the executor alike")
{
    const CardDefinition& d = W12Def("Goblin Sharpshooter");
    CHECK(d.params.doesnt_untap_in_untap_step);
    CHECK(d.params.untap_self_on_any_creature_dies);
    CHECK(d.params.tap_ping_damage == 1);
    GameState base = W12Board();
    W12Put(base, "Goblin Sharpshooter", 11).tapped = true;
    W12Put(base, "Goblin Fireslinger", 13).tapped = true;
    GameState roll = base;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(roll));
    GameState exec = base;
    exec.phase = Phase::Beginning;
    AIEngine eng(MulliganProfile::DefaultProfile(), 0, 0);
    GameEngine ge(eng);
    MtgTestSeam::GeUntapStep(ge, exec);
    for (const GameState* g : { &roll, &exec })
    {
        CHECK(W12Find(*g, 11)->tapped);                  // fails without the skip
        CHECK_FALSE(W12Find(*g, 13)->tapped);
    }
}

TEST_CASE("W1-2 Sharpshooter: a creature death (either side) untaps every tapped Sharpshooter, the pinger included")
{
    GameState s = W12Board();
    W12Put(s, "Goblin Sharpshooter", 11).tapped = true;
    W12Put(s, "Goblin Sharpshooter", 12);
    W12Put(s, "Goblin Fireslinger", 92, 1);              // an opposing 1/1
    ResolveTapPing(s, 0, static_cast<std::size_t>(W12Index(s, 12)), W12Def("Goblin Sharpshooter"), false, 92);
    CHECK(W12Find(s, 92) == nullptr);
    CHECK_FALSE(W12Find(s, 11)->tapped);                 // fails without the watcher
    CHECK_FALSE(W12Find(s, 12)->tapped);                 // its own kill untaps it too (it was tapped as the cost)
    // An own creature's death untaps it the same way.
    GameState o = W12Board();
    W12Put(o, "Goblin Sharpshooter", 11).tapped = true;
    W12Put(o, "Vulshok Sorcerer", 13);
    ResolveTapPing(o, 0, static_cast<std::size_t>(W12Index(o, 13)), W12Def("Vulshok Sorcerer"), false, 13);
    CHECK(W12Find(o, 13) == nullptr);
    CHECK_FALSE(W12Find(o, 11)->tapped);
}

TEST_CASE("W1-2 Sharpshooter: vs the goldfish an own creature is a ping target only while its death untaps ANOTHER Sharpshooter")
{
    GameState s = W12Board();
    W12Put(s, "Goblin Sharpshooter", 11);
    Permanent& other = W12Put(s, "Goblin Sharpshooter", 12);
    other.tapped = true;
    W12Put(s, "Goblin Fireslinger", 13).tapped = true;   // an own 1/1 that already pinged
    std::vector<int> t;
    CollectTapPingTargets(s, 0, *W12Find(s, 11), true, t);
    std::vector<int> ts = t;
    std::sort(ts.begin(), ts.end());
    std::string tl;
    for (int x : ts) { tl += std::to_string(x) + " "; }
    INFO("targets: " << tl);
    // #13 (the k+1-pings line) and #11 itself (its death untaps #12) are both offered; #12's own death untaps no
    // OTHER tapped Sharpshooter. The self-kill is a legal line the engine does not prune (no proof it is dominated).
    CHECK(ts == std::vector<int>{ 11, 13 });            // fails without the admission
    s.battlefield[static_cast<std::size_t>(W12Index(s, 12))].tapped = false;
    CollectTapPingTargets(s, 0, *W12Find(s, 11), true, t);
    CHECK(t.empty());                                    // one ready Sharpshooter alone: killing a body only replaces its ping
}

// =====================================================================================================================
// Chandra's Spitfire -- +3/+0 per noncombat damage event to an opponent; a reader of the face ping's timing
// =====================================================================================================================

TEST_CASE("W1-2 Spitfire: each noncombat damage event to the opponent pumps it +3/+0; creature damage does not")
{
    CHECK(W12Def("Chandra's Spitfire").params.opp_noncombat_damage_self_pump_power == 3);
    GameState s = W12Board();
    s.deck_tracks_noncombat_damage = true;               // StampDeckTraits for a list holding the Spitfire
    W12Put(s, "Chandra's Spitfire", 20);
    W12Put(s, "Vulshok Sorcerer", 11);
    W12Put(s, "Razorfin Hunter", 12);
    W12Put(s, "Gray Merchant of Asphodel", 90, 1);
    ResolveTapPing(s, 0, static_cast<std::size_t>(W12Index(s, 11)), W12Def("Vulshok Sorcerer"), false);
    CHECK(W12Find(s, 20)->temp_power_bonus == 3);       // fails without the pump
    ResolveTapPing(s, 0, static_cast<std::size_t>(W12Index(s, 12)), W12Def("Razorfin Hunter"), false, 90);
    CHECK(W12Find(s, 20)->temp_power_bonus == 3);       // a ping at a creature: no pump
    RecordNoncombatDamageToPlayer(s, 0, 0, 2);           // damage to US: no pump
    CHECK(W12Find(s, 20)->temp_power_bonus == 3);
}

TEST_CASE("W1-2 Spitfire: before combat, an attack-ready Spitfire makes the face ping a searched main-phase action")
{
    GameState s = W12Board();
    s.deck_tracks_noncombat_damage = true;
    W12Put(s, "Goblin Fireslinger", 11);
    std::vector<int> t;
    CollectTapPingTargets(s, 0, *W12Find(s, 11), true, t);
    CHECK(t.empty());                                    // no reader: the end-step sweep covers it
    W12Put(s, "Chandra's Spitfire", 20, 0, /*sick=*/true);
    CollectTapPingTargets(s, 0, *W12Find(s, 11), true, t);
    CHECK(t.empty());                                    // a summoning-sick Spitfire cannot attack: no reader
    s.battlefield[static_cast<std::size_t>(W12Index(s, 20))].entered_this_turn = false;
    CollectTapPingTargets(s, 0, *W12Find(s, 11), true, t);
    CHECK(t == std::vector<int>{ 0 });                   // fails without the reader
    CollectTapPingTargets(s, 0, *W12Find(s, 11), false, t);
    CHECK(t.empty());                                    // after combat the pump buys nothing
    // The rollout prices it: ping, then the pumped Spitfire's attack.
    const TurnSolver::Plan ping = W12Plan({ W12Ping("Goblin Fireslinger", 11, 0) });
    GameState ro = s;
    TurnSolver::ApplyPlan(ro, ping, true);
    CHECK(ro.players[1].life == 19);
    CHECK(W12Find(ro, 20)->temp_power_bonus == 3);
}

// =====================================================================================================================
// Master of Cruelties -- can only attack alone (searched set); unblocked: life becomes 1, no combat damage
// =====================================================================================================================

TEST_CASE("W1-2 Master: it attacks only alone -- home beside another attacker, alone once the others are held")
{
    const CardDefinition& d = W12Def("Master of Cruelties");
    CHECK(d.params.attacks_alone_only);
    CHECK(d.params.unblocked_attack_sets_life == 1);
    GameState s = W12Board(15);
    s.deck_has_attack_alone = true;                       // StampDeckTraits
    W12Put(s, "Master of Cruelties", 30);
    W12Put(s, "Goblin Fireslinger", 11);
    const DecisionProvider& prov = ResolveProvider(s);
    CHECK_FALSE(prov.AttackWith(s, *W12Find(s, 30)));    // fails without CR 508.1c
    CHECK(prov.AttackWith(s, *W12Find(s, 11)));
    s.scripted_combat_reflect = { dmgrx::AttackHoldCode(11) };
    CHECK(prov.AttackWith(s, *W12Find(s, 30)));          // the others held: it attacks alone
    CHECK_FALSE(prov.AttackWith(s, *W12Find(s, 11)));
    CHECK(TurnSolver::ProjectedAttackDamageForTest(s) == 14);   // the life it takes, not its 1 power
}

TEST_CASE("W1-2 Master: the search offers both legal attack sets (the base plan and a Master-alone variant)")
{
    GameState s = W12Board(15);
    s.deck_has_attack_alone = true;
    W12Put(s, "Master of Cruelties", 30);
    W12Put(s, "Goblin Fireslinger", 11);
    bool alone = false, base = false;
    // The drop is spent, so EnumerateMainPlans holds only non-empty plans; the do-nothing plan and its axis variants
    // (AppendIdlePassAxes -> AppendSubdecisionAxes, where the fan lives) are the host's append. View the list as the
    // search scores it (CI fix: the test read the enumeration alone, which never holds the pass).
    std::size_t lazy_entries = 0;
    const std::vector<TurnSolver::Plan> scored = TurnSolver::IdlePassAppendViewForTest(
        s, /*is_pre_combat=*/true, TurnSolver::EnumerateMainPlans(s, true), /*lazy=*/false, lazy_entries);
    for (const TurnSolver::Plan& p : scored)
    {
        if (!p.actions.empty()) { continue; }            // the do-nothing plan and its attack variants
        const bool holds = std::find(p.reflect_targets.begin(), p.reflect_targets.end(), dmgrx::AttackHoldCode(11))
                        != p.reflect_targets.end();
        (holds ? alone : base) = true;
    }
    CHECK(base);
    CHECK(alone);                                         // fails without the fan
}

TEST_CASE("W1-2 Master: unblocked, the defender's life becomes 1 and it deals no combat damage (no lifelink)")
{
    GameState s = W12Board(15);
    s.deck_has_attack_alone = true;
    W12Put(s, "Master of Cruelties", 30);
    W12Put(s, "Basilisk Collar", 31).equipped_to = 30;   // lifelink would gain on any combat damage
    const std::vector<int> atk{ W12Index(s, 30) };
    ResolveCombatDamage(s, atk, 0, false);
    CHECK(s.players[1].life == 1);                        // fails without the trigger (15 - 1 = 14)
    CHECK(s.players[0].life == 20);                       // no combat damage: no lifelink gain
    CHECK(W12Find(s, 30)->tapped);
    // At 1 or below: no change, still no damage.
    GameState low = W12Board(1);
    low.deck_has_attack_alone = true;
    W12Put(low, "Master of Cruelties", 30);
    ResolveCombatDamage(low, std::vector<int>{ W12Index(low, 30) }, 0, false);
    CHECK(low.players[1].life == 1);
}

TEST_CASE("W1-2 Master: the block AI reads an unblocked Master as the life it takes")
{
    GameState s = W12Board(15);
    W12Put(s, "Master of Cruelties", 30);
    CHECK(ctrlblock::UnblockedDamage(s, *W12Find(s, 30)) == 14);
}

// =====================================================================================================================
// Ajani Vengeant -- +1 freeze, -2 damage + gain, -7 destroy all lands of target player
// =====================================================================================================================

TEST_CASE("W1-2 Ajani: +1 freezes the target through its controller's next untap step (rollout == executor)")
{
    GameState s = W12Board();
    s.ctrl_block = 1;                                     // a live opponent: opposing targets are searched
    W12Put(s, "Ajani Vengeant", 50);
    Permanent& m = W12Put(s, "Mountain", 91, 1);
    m.tapped = true;
    std::set<int> tg;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        for (const Action& a : p.actions)
        { if (a.kind == Action::Kind::ActivateLoyalty && a.loyalty_ability == 0) { tg.insert(a.enchant_target); } }
    }
    CHECK(tg.count(0) == 1);
    CHECK(tg.count(91) == 1);                             // fails without the per-target emission
    const TurnSolver::Plan pick = W12Plan({ W12Loyalty("Ajani Vengeant", 50, 0, 91) });
    GameState ro = s;
    TurnSolver::ApplyPlan(ro, pick, true);
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, pick, true);
    GameState ex = s;
    eng.TakeTurn(ex, true, [](GameState&) {});
    for (const GameState* g : { &ro, &ex })
    {
        CHECK(W12Find(*g, 91)->skip_next_untap);
        CHECK(W12Find(*g, 50)->loyalty == 4);
    }
    // Vs the passive goldfish: the representative alone.
    GameState gf = s;
    gf.ctrl_block = 0;
    tg.clear();
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(gf, true))
    {
        for (const Action& a : p.actions)
        { if (a.kind == Action::Kind::ActivateLoyalty && a.loyalty_ability == 0) { tg.insert(a.enchant_target); } }
    }
    CHECK(tg == std::set<int>{ 0 });
}

TEST_CASE("W1-2 Ajani: -2 deals 3 and gains 3; a target gone at resolution gains nothing; -7 destroys one player's lands")
{
    {
        GameState s = W12Board();
        W12Put(s, "Ajani Vengeant", 50);
        ApplyLoyaltyAbility(s, 0, 50, 1, 0);
        CHECK(s.players[1].life == 17);
        CHECK(s.players[0].life == 23);
        CHECK(W12Find(s, 50)->loyalty == 1);
    }
    {
        GameState s = W12Board();
        W12Put(s, "Ajani Vengeant", 50);
        ApplyLoyaltyAbility(s, 0, 50, 1, 92);             // #92 is not on the battlefield
        CHECK(s.players[0].life == 20);                   // fails without the fizzle gate on the gain
        CHECK(s.players[1].life == 20);
        CHECK(W12Find(s, 50)->loyalty == 1);              // the cost stays paid
    }
    {
        GameState s = W12Board();
        Permanent& aj = W12Put(s, "Ajani Vengeant", 50);
        aj.loyalty = 7;
        for (Counter& c : aj.counters) { if (c.type == Counter::Type::Loyalty) { c.count = 7; } }
        W12Put(s, "Mountain", 91, 1);
        W12Put(s, "Mountain", 92, 1);
        W12Put(s, "Island", 30, 0);
        ApplyLoyaltyAbility(s, 0, 50, 2, 0);
        CHECK(W12Find(s, 91) == nullptr);
        CHECK(W12Find(s, 92) == nullptr);
        CHECK(W12Find(s, 30) != nullptr);                 // ours survive
    }
}

// =====================================================================================================================
// Sorin the Mirthless -- +1 searched take/leave at a life cost, -2 Vampire, -7 13 + 13
// =====================================================================================================================

TEST_CASE("W1-2 Sorin: +1 offers BOTH take and leave; a take is a reveal (not a draw) costing life = MV; a leave keeps it on top")
{
    GameState s = W12Board();
    W12Put(s, "Sorin the Mirthless", 50);
    s.players[0].library.insert(s.players[0].library.begin(), W12Card("Ajani Vengeant", 70));   // MV 4
    std::set<int> keeps;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        for (const Action& a : p.actions)
        { if (a.kind == Action::Kind::ActivateLoyalty && a.loyalty_ability == 0) { keeps.insert(a.ponder_keep); } }
    }
    CHECK(keeps == std::set<int>{ 0, 1 });               // fails without the two-variant enumeration
    {
        GameState t = s;
        const std::size_t hand0 = t.players[0].hand.size();
        ApplyLoyaltyAbility(t, 0, 50, 0, 0, std::string(), /*cast_take=*/true);
        CHECK(t.players[0].hand.size() == hand0 + 1);
        CHECK(t.players[0].life == 16);
        CHECK(t.players[0].cards_drawn_this_turn == 0);  // a reveal into hand, not a draw
        CHECK(t.players[0].library.front().m_number == 40);
        CHECK(W12Find(t, 50)->loyalty == 5);
    }
    {
        GameState t = s;
        ApplyLoyaltyAbility(t, 0, 50, 0, 0, std::string(), /*cast_take=*/false);
        CHECK(t.players[0].life == 20);
        CHECK(t.players[0].library.front().m_number == 70);
        CHECK(W12Find(t, 50)->loyalty == 5);
    }
    {
        // A land costs nothing (MV 0).
        GameState t = W12Board();
        W12Put(t, "Sorin the Mirthless", 50);
        ApplyLoyaltyAbility(t, 0, 50, 0, 0, std::string(), true);
        CHECK(t.players[0].life == 20);
    }
}

TEST_CASE("W1-2 Sorin: the +1 take/leave resolves the same in the rollout and the executor")
{
    GameState s = W12Board();
    W12Put(s, "Sorin the Mirthless", 50);
    s.players[0].library.insert(s.players[0].library.begin(), W12Card("Ajani Vengeant", 70));
    for (int keep : { 1, 0 })
    {
        const TurnSolver::Plan pick = W12Plan({ W12Loyalty("Sorin the Mirthless", 50, 0, 0, keep) });
        GameState ro = s;
        TurnSolver::ApplyPlan(ro, pick, true);
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        MtgTestSeam::CommitPhasePlan(eng, pick, true);
        GameState ex = s;
        eng.TakeTurn(ex, true, [](GameState&) {});
        CHECK(ro.players[0].life == (keep == 1 ? 16 : 20));
        CHECK(W12Find(ro, 50)->loyalty == 5);
        CHECK(W12Find(ex, 50) != nullptr);
        CHECK(ex.players[0].life <= ro.players[0].life);   // the executor took the same +1 (it may also cast the card)
        bool in_hand_or_cast = false;
        for (const Card& c : ex.players[0].hand) { if (c.m_number == 70) { in_hand_or_cast = true; } }
        if (W12Find(ex, 70) != nullptr) { in_hand_or_cast = true; }
        CHECK(in_hand_or_cast == (keep == 1));
    }
}

TEST_CASE("W1-2 Sorin: -2 makes a 2/3 black flying lifelink Vampire; -7 deals 13 and gains 13")
{
    {
        GameState s = W12Board();
        W12Put(s, "Sorin the Mirthless", 50);
        const std::size_t n0 = s.battlefield.size();
        ApplyLoyaltyAbility(s, 0, 50, 1, 0);
        REQUIRE(s.battlefield.size() == n0 + 1);
        const Permanent& v = s.battlefield.back();
        CHECK(v.is_token);
        CHECK(v.card.m_power == 2);
        CHECK(v.card.m_toughness == 3);
        CHECK(v.card.HasKeyword(Keyword::Flying));
        CHECK(v.card.HasKeyword(Keyword::Lifelink));
        CHECK(v.card.HasColor(Color::Black));
        CHECK(W12Find(s, 50)->loyalty == 2);
    }
    {
        GameState s = W12Board();
        Permanent& so = W12Put(s, "Sorin the Mirthless", 50);
        so.loyalty = 7;
        for (Counter& c : so.counters) { if (c.type == Counter::Type::Loyalty) { c.count = 7; } }
        ApplyLoyaltyAbility(s, 0, 50, 2, 0);
        CHECK(s.players[1].life == 7);
        CHECK(s.players[0].life == 33);
    }
}

// =====================================================================================================================
// Ob Nixilis Reignited -- +1 draw + lose 1, -3 destroy target creature, -8 the draw emblem (live in goldfish)
// =====================================================================================================================

TEST_CASE("W1-2 Ob Nixilis: +1 is a real draw then 1 life; not offered when the loss would kill us")
{
    GameState s = W12Board();
    W12Put(s, "Ob Nixilis Reignited", 50);
    const std::size_t hand0 = s.players[0].hand.size();
    GameState t = s;
    ApplyLoyaltyAbility(t, 0, 50, 0, 0);
    CHECK(t.players[0].hand.size() == hand0 + 1);
    CHECK(t.players[0].cards_drawn_this_turn == 1);
    CHECK(t.players[0].life == 19);
    CHECK(W12Find(t, 50)->loyalty == 6);

    auto offers_plus = [](const GameState& g) {
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(g, true))
        { for (const Action& a : p.actions)
          { if (a.kind == Action::Kind::ActivateLoyalty && a.loyalty_ability == 0) { return true; } } }
        return false;
    };
    CHECK(offers_plus(s));
    GameState low = s;
    low.own_death_live = true;
    low.players[0].life = 1;
    CHECK_FALSE(offers_plus(low));                        // the sound do-nothing dominance
    low.players[1].emblem_draw_life_loss = 2;             // our draw would drain them first: searched again
    CHECK(offers_plus(low));
}

TEST_CASE("W1-2 Ob Nixilis: -3 destroys the searched creature; a gone target does nothing; both sides are offered")
{
    GameState s = W12Board();
    W12Put(s, "Ob Nixilis Reignited", 50);
    W12Put(s, "Goblin Sharpshooter", 91, 1);
    W12Put(s, "Goblin Sharpshooter", 13, 0);
    std::set<int> tg;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        for (const Action& a : p.actions)
        { if (a.kind == Action::Kind::ActivateLoyalty && a.loyalty_ability == 1) { tg.insert(a.enchant_target); } }
    }
    CHECK(tg == std::set<int>{ 13, 91 });                // fails without the per-target emission
    {
        GameState t = s;
        ApplyLoyaltyAbility(t, 0, 50, 1, 91);
        CHECK(W12Find(t, 91) == nullptr);
        CHECK(W12Find(t, 13) != nullptr);
        CHECK(W12Find(t, 50)->loyalty == 2);
        bool in_gy = false;
        for (const Card& c : t.players[1].graveyard) { if (c.m_number == 91) { in_gy = true; } }
        CHECK(in_gy);
    }
    {
        GameState t = s;
        ApplyLoyaltyAbility(t, 0, 50, 1, 77);             // no such creature: the pre-pay legality refuses
        CHECK(W12Find(t, 91) != nullptr);
        CHECK(W12Find(t, 13) != nullptr);
    }
}

TEST_CASE("W1-2 Ob Nixilis: -8 gives the opponent the emblem; OUR draws and THEIR draws each cost them 2")
{
    GameState s = W12Board();
    Permanent& ob = W12Put(s, "Ob Nixilis Reignited", 50);
    ob.loyalty = 8;
    for (Counter& c : ob.counters) { if (c.type == Counter::Type::Loyalty) { c.count = 8; } }
    ApplyLoyaltyAbility(s, 0, 50, 2, 0);
    CHECK(s.players[1].emblem_draw_life_loss == 2);
    CHECK(s.players[0].emblem_draw_life_loss == 0);
    DrawIntoHand(s, 0, 1, HandEntryReason::Draw);
    CHECK(s.players[1].life == 18);                       // fails without the draw-choke-point hook
    CHECK(s.players[0].life == 20);
    DrawIntoHand(s, 1, 1, HandEntryReason::DrawStep);
    CHECK(s.players[1].life == 16);
    // A non-draw hand entry (a reveal) does not trigger it.
    EnterHand(s, 0, W12Card("Island", 99), HandEntryReason::Reveal);
    CHECK(s.players[1].life == 16);
}

// =====================================================================================================================
// Narset, Parter of Veils -- opponent-only draw cap, -2 noncreature-nonland dig (searched pick)
// =====================================================================================================================

TEST_CASE("W1-2 Narset: the static caps the OPPONENT's draws at one a turn, never ours")
{
    GameState s = W12Board();
    s.deck_has_draw_cap = true;                           // StampDeckTraits' stamp for a list holding Narset
    W12Put(s, "Narset, Parter of Veils", 50);
    const std::size_t opp0 = s.players[1].hand.size();
    DrawIntoHand(s, 1, 2, HandEntryReason::Draw);
    CHECK(s.players[1].hand.size() == opp0 + 1);          // fails without the opponent-only cap
    const std::size_t me0 = s.players[0].hand.size();
    DrawIntoHand(s, 0, 2, HandEntryReason::Draw);
    CHECK(s.players[0].hand.size() == me0 + 2);           // fails if the cap were symmetric
    CHECK(drawcap::CapPerTurn(s, 1) == 1);
    CHECK(drawcap::CapPerTurn(s, 0) == 0);
}

TEST_CASE("W1-2 Narset: -2 takes a noncreature nonland card, bottoms the rest; the pick is a searched axis")
{
    GameState s = W12Board();
    W12Put(s, "Narset, Parter of Veils", 50);
    auto& lib = s.players[0].library;
    lib.insert(lib.begin(), W12Card("Island", 73));
    lib.insert(lib.begin(), W12Card("Gorgon's Head", 72));
    lib.insert(lib.begin(), W12Card("Basilisk Collar", 71));
    lib.insert(lib.begin(), W12Card("Goblin Sharpshooter", 70));
    const std::vector<std::string> filt{ "Card", "-Creature", "-Land" };
    CHECK(LookTakeDigLegalNow(s, 0, 4, filt, -1) == std::vector<int>{ 1, 2 });   // creature and land excluded
    {
        GameState t = s;
        const std::size_t lib0 = t.players[0].library.size();
        ApplyLoyaltyAbility(t, 0, 50, 0, 0);
        REQUIRE(t.players[0].hand.size() == 1);
        const int took = t.players[0].hand.back().m_number;
        CHECK((took == 71 || took == 72));
        CHECK(t.players[0].library.size() == lib0 - 1);
        CHECK(t.players[0].library.front().m_number == 40);   // the three others went to the bottom
        CHECK(W12Find(t, 50)->loyalty == 3);
    }
    std::set<int> pins;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        for (const Action& a : p.actions)
        { if (a.kind == Action::Kind::ActivateLoyalty && a.sac_source_id == 50) { pins.insert(p.etbdig_choice); } }
    }
    CHECK(pins.count(-1) == 1);
    CHECK(pins.count(1) == 1);                            // fails without the loyalty branch of the etbdig axis
    // Rollout == executor under the second pick.
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        bool narset = false;
        for (const Action& a : p.actions)
        { if (a.kind == Action::Kind::ActivateLoyalty && a.sac_source_id == 50) { narset = true; } }
        if (!narset || p.etbdig_choice != 1 || p.actions.size() != 1) { continue; }
        GameState ro = s;
        TurnSolver::ApplyPlan(ro, p, true);
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        MtgTestSeam::CommitPhasePlan(eng, p, true);
        GameState ex = s;
        eng.TakeTurn(ex, true, [](GameState&) {});
        std::set<int> rh, eh;
        for (const Card& c : ro.players[0].hand) { rh.insert(c.m_number); }
        for (const Card& c : ex.players[0].hand) { eh.insert(c.m_number); }
        if (W12Find(ex, 71) != nullptr) { eh.insert(71); }   // the executor may also cast what it dug
        if (W12Find(ex, 72) != nullptr) { eh.insert(72); }
        CHECK(rh.size() == 1);
        CHECK(eh.count(*rh.begin()) == 1);
        break;
    }
}
