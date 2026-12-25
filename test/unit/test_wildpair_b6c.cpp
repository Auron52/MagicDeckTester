// Unit tests for the WILD PAIR onboarding, fix batch B6c (2026-12-25): the Stage 2d SECOND-PASS review's findings
// (docs/design/wildpair-research/review_round2.md).
//
//  (BUG 1 -- the Garruk emblem's fallback -- is in test/unit/test_greenstompy_garruk.cpp, beside the emblem's tests.)
//  2. RISK 2: a breakpoint continuation on a Wild Pair-deck state (and, fixed 2026-12-25, a Wanderwine Prophets deck)
//     opens its OWN champion scope even with no pins, so its
//     events never read (or advance) the outer plan's list; another deck keeps the "unset field leaves the outer pin"
//     rule. (The end-to-end line is test/scenarios/wildpair_griselbrand_draws_horror_under_wild_pair.json.)
//  3. RISK 3: (a) the probe-fidelity verify -- a pin list's suffix after kChampionExpectMark is the expectation, never a
//     pin; each real event is compared (match / option-or-kind mismatch / extra / short / a skipped plan's choice);
//     (b) the probe's identity skip (WildPairPlanMayChoose) -- a Horror cast under Wild Pair with no total-14 name in
//     the library has no choice, one with a name does, an entering Dreadnought always may -- and the axis output is the
//     plan alone with no probe run; (c) is a comment (ApplyPlanDirect's default arguments).
//  4. RISK 4: the joint prepay's damage-timing decline is NARROWED to plans whose entries can change the hurting tap
//     (DamageTimingDeclinesPrepay), and a declined line binds the line-keep rung in FULL mode (LineKeepBound(state, ..)),
//     so the reviewer's {Wild Pair, Hunted Horror} line off Tomb + 2 Swamps + 2 Forests + Lotus Bloom keeps {B}{B}.
//  5. RISK 5: a TRIGGERED pain source (City of Brass) is never refused as lethal (a winning cast trigger can resolve
//     first); with NIT 6 the lethal zone and the cache context read the EFFECTIVE damage of refusable sources only.
//
// Written under the CPU-free phase rule (no build, no run): syntax-checked only.
#include <doctest/doctest.h>

#include "ai/ContPinScope.h"
#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <atomic>
#include <string>
#include <thread>
#include <vector>

namespace
{

void LoadWp6c()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& Dw6c(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

int PutW6c(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card             = Dw6c(name).card;
    p.card.m_number    = number;
    p.controller_index = 0;
    p.owner_index      = 0;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
void LibW6c(GameState& s, const std::string& name, int number)
{
    Card c = Dw6c(name).card;
    c.m_number = number;
    s.players[0].library.push_back(c);
}
Action CastW6c(const std::string& name)
{
    Action a;
    a.kind       = Action::Kind::CastFromHand;
    a.card_name  = name;
    a.def        = &Dw6c(name);
    a.hand_index = -1;
    a.cost       = Dw6c(name).card.m_mana_cost;
    a.card_mv    = Dw6c(name).card.m_mana_cost.ManaValue();
    return a;
}
// The probe-fidelity verify's verdict counts (SpellEffects.h g_champion_expect_hook).
thread_local int t_verdicts[5] = {};
void CountVerdict(int v) { ++t_verdicts[v]; }
struct VerifyOn6c
{
    void (*old)(int) = g_champion_expect_hook;
    VerifyOn6c() { for (int& v : t_verdicts) { v = 0; } g_champion_expect_hook = &CountVerdict; }
    ~VerifyOn6c() { g_champion_expect_hook = old; }
};

GameState StampedWp6c(bool wild_pair_deck)
{
    GameState s;
    s.active_player_index         = 0;
    s.turn_number                 = 5;
    s.game_seed                   = 1225;
    s.players[0].life             = 20;
    s.players[1].life             = 20;
    s.deck_has_wild_pair          = wild_pair_deck;
    s.deck_has_sac_power_etb      = wild_pair_deck;
    s.deck_has_enter_dies_choice  = wild_pair_deck;
    s.deck_has_prophets           = false;
    return s;
}

}   // namespace

// ---- 2. RISK 2 ---------------------------------------------------------------------------------------------------
TEST_CASE("Wild Pair B6c RISK 2: a pin-less continuation opens its own champion scope on a Wild Pair-deck state")
{
    LoadWp6c();
    const std::vector<int> outer{ 1, -2, 0 };
    ScriptedProphetsChampion outer_scope(outer);
    const int outer_depth = g_champion_scope_depth;
    bool exhausted = false;
    REQUIRE(ConsumeChampionStreamPin(3, true, exhausted) == 1);   // the outer plan's first event, before the breakpoint
    REQUIRE(g_prophets_champion_cursor == 1);

    GameState s = StampedWp6c(true);
    const ContPins none;
    REQUIRE_FALSE(none.Any());
    CHECK(ContPinsFreshChampionScope(s));
    CHECK(ContPinScopeWanted(none, s));
    {
        ContPinScope cont(&none, s);
        CHECK(g_champion_scope_depth == outer_depth + 1);          // a scope of its own (the probe ignores it)
        CHECK(g_prophets_champion_pins == nullptr);                // no list: every event reads the front
        bool ex = true;
        CHECK(ConsumeChampionStreamPin(3, true, ex) == -1);        // NOT the outer -2
        CHECK_FALSE(ex);
        CHECK(ConsumeChampionStreamPin(2, false, ex) == -1);       // NOT the outer 0
    }
    CHECK(g_champion_scope_depth == outer_depth);
    CHECK(g_prophets_champion_pins == &outer);
    CHECK(g_prophets_champion_cursor == 1);                        // the outer cursor did not move
    CHECK(ConsumeChampionStreamPin(3, true, exhausted) == -2);     // the outer plan's next event reads its own pin

    // A continuation WITH pins reads its own list, as before.
    {
        ContPins mine;
        mine.champion = { 0, 1 };
        ContPinScope cont(&mine, s);
        bool ex = false;
        CHECK(ConsumeChampionStreamPin(3, true, ex) == 0);
        CHECK(ConsumeChampionStreamPin(3, true, ex) == 1);
        CHECK(ConsumeChampionStreamPin(3, true, ex) == -1);
        CHECK(ex);                                                  // past its own list, never the outer one
    }
    CHECK(g_prophets_champion_cursor == 2);
}

TEST_CASE("Wild Pair B6c RISK 2: another deck keeps the outer champion stream across a pin-less continuation")
{
    LoadWp6c();
    const std::vector<int> outer{ 1, -2 };
    ScriptedProphetsChampion outer_scope(outer);
    const int outer_depth = g_champion_scope_depth;
    GameState s = StampedWp6c(false);
    const ContPins none;
    CHECK_FALSE(ContPinsFreshChampionScope(s));
    CHECK_FALSE(ContPinScopeWanted(none, s));                       // the call sites install no scope at all
    {
        ContPinScope cont(&none, s);                                // even when installed: the champion field is unset
        CHECK(g_champion_scope_depth == outer_depth);
        CHECK(g_prophets_champion_pins == &outer);
    }
    bool ex = false;
    CHECK(ConsumeChampionStreamPin(2, true, ex) == 1);
}

TEST_CASE("Prophets (2026-12-25 fix): a pin-less continuation on a Wanderwine Prophets deck reads the front, not -2")
{
    LoadWp6c();
    const std::vector<int> outer{ 0 };                              // the outer plan's one Prophets entry
    ScriptedProphetsChampion outer_scope(outer);
    const int outer_depth = g_champion_scope_depth;
    REQUIRE(ConsumeProphetsChampionPin() == 0);                     // consumed before the breakpoint
    REQUIRE(g_prophets_champion_cursor == 1);
    GameState s = StampedWp6c(false);
    s.deck_has_prophets = true;
    const ContPins none;
    CHECK(ContPinsFreshChampionScope(s));
    CHECK(ContPinScopeWanted(none, s));
    {
        ContPinScope cont(&none, s);
        CHECK(g_champion_scope_depth == outer_depth + 1);
        CHECK(g_prophets_champion_pins == nullptr);
        CHECK(ConsumeProphetsChampionPin() == -1);                  // champion the first legal Merfolk -- NOT -2 (decline)
    }
    CHECK(g_prophets_champion_pins == &outer);
    CHECK(g_prophets_champion_cursor == 1);                         // the outer cursor did not move
    CHECK(ConsumeProphetsChampionPin() == -2);                      // (the outer list itself is past its end)
}

// ---- 3. RISK 3 ---------------------------------------------------------------------------------------------------
TEST_CASE("Wild Pair B6c RISK 3a: the verify suffix is an expectation, never a pin; each real event is compared")
{
    LoadWp6c();
    VerifyOn6c verify;
    {
        const std::vector<int> pins{ 1, 0, kChampionExpectMark,
                                     ChampionExpectCode(1, 3, true), ChampionExpectCode(4, 2, false) };
        ScriptedProphetsChampion scope(pins);
        REQUIRE(g_prophets_champion_pins != nullptr);
        CHECK(g_prophets_champion_pins->size() == 2u);               // the readers see the prefix only
        bool ex = false;
        CHECK(ConsumeChampionStreamPin(3, true, ex, 1) == 1);        // matches the probe
        CHECK(ConsumeChampionStreamPin(3, false, ex, 4) == 0);       // one more option than the probe saw: mismatch
        CHECK(ConsumeChampionStreamPin(2, true, ex, 2) == -1);       // an event the probe never reached: extra
        CHECK(ex);
    }
    CHECK(t_verdicts[0] == 1);
    CHECK(t_verdicts[1] == 1);
    CHECK(t_verdicts[2] == 1);
    CHECK(t_verdicts[3] == 0);
    CHECK(g_prophets_champion_pins == nullptr);
    CHECK(g_champion_expect == nullptr);

    {   // a different KIND at an ordinal with the same option count is a mismatch too
        const std::vector<int> pins{ 0, kChampionExpectMark, ChampionExpectCode(3, 2, false) };
        ScriptedProphetsChampion scope(pins);
        bool ex = false;
        CHECK(ConsumeChampionStreamPin(2, false, ex, 4) == 0);
    }
    CHECK(t_verdicts[1] == 2);

    {   // the scope closes before the expected sequence ended: short
        const std::vector<int> pins{ 0, 0, kChampionExpectMark,
                                     ChampionExpectCode(1, 1, true), ChampionExpectCode(1, 1, true) };
        ScriptedProphetsChampion scope(pins);
        bool ex = false;
        CHECK(ConsumeChampionStreamPin(1, true, ex, 1) == 0);
    }
    CHECK(t_verdicts[3] == 1);

    {   // a skipped plan's expectation: every event forced
        const std::vector<int> pins{ kChampionExpectMark, kChampionExpectAllForced };
        ScriptedProphetsChampion scope(pins);
        CHECK(g_prophets_champion_pins == nullptr);                  // no pins at all: every event reads -1
        bool ex = false;
        CHECK(ConsumeChampionStreamPin(0, false, ex, 1) == -1);      // forced (nothing to find)
        CHECK(ConsumeChampionStreamPin(1, true, ex, 1) == -1);       // a choice: the skip was unsound
    }
    CHECK(t_verdicts[4] == 1);

    {   // an ordinary list (no mark) is untouched and checks nothing
        const int before = t_verdicts[0] + t_verdicts[1] + t_verdicts[2] + t_verdicts[3] + t_verdicts[4];
        const std::vector<int> pins{ 1, -2 };
        ScriptedProphetsChampion scope(pins);
        CHECK(g_prophets_champion_pins == &pins);
        bool ex = false;
        CHECK(ConsumeChampionStreamPin(3, true, ex, 1) == 1);
        CHECK(t_verdicts[0] + t_verdicts[1] + t_verdicts[2] + t_verdicts[3] + t_verdicts[4] == before);
    }
}

TEST_CASE("Wild Pair B6c RISK 3b: the probe's identity skip -- no candidate, no choice; the axis output is unchanged")
{
    LoadWp6c();
    GameState s = StampedWp6c(true);
    PutW6c(s, "Wild Pair", 1);
    PutW6c(s, "Swamp", 50);
    PutW6c(s, "Swamp", 51);
    Card h = Dw6c("Hunted Horror").card;
    h.m_number = 20;
    s.players[0].hand.push_back(h);
    LibW6c(s, "Rhonas the Indomitable", 103);                       // 5/5: not a 14
    LibW6c(s, "Forest", 900);
    TurnSolver::Plan base;
    base.actions = { CastW6c("Hunted Horror") };
    base.land_decided = true;

    CHECK_FALSE(TurnSolver::WildPairPlanMayChooseForTest(s, base));   // the fetch has nothing to find
    TurnSolver::ArmWildPairCensusForTest();                            // the skip count is a census figure
    const long long probes0 = TurnSolver::WildPairProbesForTest();
    const long long skipped0 = TurnSolver::WildPairProbesSkippedForTest();
    const std::vector<TurnSolver::Plan> out = TurnSolver::SubdecisionAxesForTest(s, /*is_pre_combat=*/true, { base });
    for (const TurnSolver::Plan& p : out) { CHECK(p.champion_pins.empty()); }   // no Wild Pair-deck variant
    CHECK(TurnSolver::WildPairProbesForTest() == probes0);                    // no probe ran
    CHECK(TurnSolver::WildPairProbesSkippedForTest() == skipped0 + 1);

    GameState with = s;
    LibW6c(with, "Elderscale Wurm", 104);                            // a 14 to find: fetch or decline
    CHECK(TurnSolver::WildPairPlanMayChooseForTest(with, base));

    GameState dread = s;                                             // an entering Dreadnought may always choose
    Card dn = Dw6c("Phyrexian Dreadnought").card;
    dn.m_number = 21;
    dread.players[0].hand.push_back(dn);
    TurnSolver::Plan dplan;
    dplan.actions = { CastW6c("Phyrexian Dreadnought") };
    dplan.land_decided = true;
    CHECK(TurnSolver::WildPairPlanMayChooseForTest(dread, dplan));

    GameState no_wp = StampedWp6c(true);                             // no Wild Pair live: the Horror raises nothing
    no_wp.players[0].hand.push_back(h);
    LibW6c(no_wp, "Elderscale Wurm", 104);
    CHECK_FALSE(TurnSolver::WildPairPlanMayChooseForTest(no_wp, base));
}

// ---- RISK 3a/3b, THREADING (2026-12-25 fix): the hooks must report from the threads games run on ------------------
// Every game runs on a runner worker thread (GoldFishRunner, --batch), never the static-init thread that arms the hooks.
// The verify hook was thread_local (armed on main only), so a real run's verify counted NOTHING -- match=0 beside
// probes=103560, a vacuous pass the single-thread RISK 3a test above could not see. And the probe silenced the census by
// nulling the shared hook pointer and restoring it, which raced across batch workers and left it null for good.
namespace
{
std::atomic<int> g_xthread_verdicts[5] = {};
void CountVerdictXThread(int v) { g_xthread_verdicts[v].fetch_add(1); }
}
TEST_CASE("Wild Pair B6c RISK 3a: the verify hook armed on one thread reports events resolved on another")
{
    LoadWp6c();
    for (auto& v : g_xthread_verdicts) { v = 0; }
    void (*const old)(int) = g_champion_expect_hook;
    g_champion_expect_hook = &CountVerdictXThread;   // armed here, as the static-init Installer arms it on main
    std::thread worker([]
    {
        const std::vector<int> pins{ 0, kChampionExpectMark, ChampionExpectCode(1, 3, true) };
        ScriptedProphetsChampion scope(pins);
        bool ex = false;
        ConsumeChampionStreamPin(3, true, ex, 1);   // matches the probe's view
    });
    worker.join();
    g_champion_expect_hook = old;
    CHECK(g_xthread_verdicts[0].load() == 1);       // 0 under the old thread_local hook: the vacuous pass
    CHECK(g_xthread_verdicts[1].load() + g_xthread_verdicts[2].load() + g_xthread_verdicts[3].load()
          + g_xthread_verdicts[4].load() == 0);
}

TEST_CASE("Wild Pair B6c RISK 3b: concurrent probe-and-fans never disarm the census hook (a per-thread silence)")
{
    LoadWp6c();
    GameState s = StampedWp6c(true);
    PutW6c(s, "Wild Pair", 1);
    PutW6c(s, "Swamp", 50);
    PutW6c(s, "Swamp", 51);
    Card h = Dw6c("Hunted Horror").card;
    h.m_number = 20;
    s.players[0].hand.push_back(h);
    LibW6c(s, "Elderscale Wurm", 104);                               // a 14 to find: the fan probes
    LibW6c(s, "Forest", 900);
    TurnSolver::Plan base;
    base.actions = { CastW6c("Hunted Horror") };
    base.land_decided = true;
    REQUIRE(TurnSolver::WildPairPlanMayChooseForTest(s, base));

    TurnSolver::ArmWildPairCensusForTest();
    void (*const armed)(const GameState&, int, int) = g_wildpair_unpinned_hook;
    REQUIRE(armed != nullptr);
    const long long probes0 = TurnSolver::WildPairProbesForTest();
    std::atomic<int> disarmed_seen{0};
    auto run = [&]
    {
        for (int i = 0; i < 200; ++i)
        {
            (void)TurnSolver::SubdecisionAxesForTest(s, /*is_pre_combat=*/true, { base });
            if (g_wildpair_unpinned_hook != armed) { disarmed_seen.fetch_add(1); }   // another thread's probe nulled it
        }
    };
    std::thread a(run), b(run);
    a.join();
    b.join();
    CHECK(TurnSolver::WildPairProbesForTest() > probes0);            // the fans really probed
    CHECK(disarmed_seen.load() == 0);
    CHECK(g_wildpair_unpinned_hook == armed);                        // still armed: the census can still report
    CHECK(g_wildpair_probe_silence == 0);
    g_wildpair_unpinned_hook = nullptr;
}

// ---- 4. RISK 4 ---------------------------------------------------------------------------------------------------
namespace
{
struct Arm6c
{
    heurarm::Slot slot;
    Arm6c(heurarm::Slot sl, bool on) : slot(sl) { heurarm::t_arm[sl] = on ? 1 : 0; }
    ~Arm6c() { heurarm::t_arm[slot] = -1; }
};
// The reviewer's board: Ancient Tomb, two Swamps, two Forests, Lotus Bloom (on-demand: cracked for three of one colour
// by the payer when a cost needs it). Wild Pair and Hunted Horror in hand; the plan casts Wild Pair, then the Horror.
GameState Risk4Board6c()
{
    GameState s = StampedWp6c(true);
    s.deck_has_damage_replacement = true;
    s.deck_has_type_protection    = true;
    s.players[0].lands_played_this_turn = 1;
    PutW6c(s, "Ancient Tomb", 40);
    PutW6c(s, "Swamp", 41);
    PutW6c(s, "Swamp", 42);
    PutW6c(s, "Forest", 43);
    PutW6c(s, "Forest", 44);
    PutW6c(s, "Lotus Bloom", 45);
    Card wp = Dw6c("Wild Pair").card;
    wp.m_number = 30;
    s.players[0].hand.push_back(wp);
    Card h = Dw6c("Hunted Horror").card;
    h.m_number = 31;
    s.players[0].hand.push_back(h);
    LibW6c(s, "Griselbrand", 110);                                  // 7/7: a 14, but changes no damage
    LibW6c(s, "Gisela, Blade of Goldnight", 111);                   // a halver, but 5/5: not a 14
    for (int k = 0; k < 6; ++k) { LibW6c(s, "Forest", 920 + k); }
    return s;
}
}   // namespace

TEST_CASE("Wild Pair B6c RISK 4: the damage-timing decline holds only when a plan entry can change the hurting tap")
{
    LoadWp6c();
    const std::vector<Action> line{ CastW6c("Wild Pair"), CastW6c("Hunted Horror") };
    GameState s = Risk4Board6c();
    // No total-14 damage changer in the library: the Tomb hurts the same whenever it is tapped -- the joint prepay is kept.
    CHECK_FALSE(DamageTimingDeclinesPrepay(s, line));

    GameState elder = s;                                             // Elderscale (7/7) is a fetch candidate off the Horror
    LibW6c(elder, "Elderscale Wurm", 112);
    CHECK(DamageTimingDeclinesPrepay(elder, line));

    // The fetch exists only after Wild Pair is cast: the Horror BEFORE Wild Pair triggers nothing.
    const std::vector<Action> horror_first{ CastW6c("Hunted Horror"), CastW6c("Wild Pair") };
    CHECK_FALSE(DamageTimingDeclinesPrepay(elder, horror_first));

    // A changer cast directly declines on its own (Gisela halves the Tomb's later tap).
    const std::vector<Action> gisela{ CastW6c("Gisela, Blade of Goldnight"), CastW6c("Hunted Horror") };
    CHECK(DamageTimingDeclinesPrepay(s, gisela));

    // Nothing hurts now (the Tomb tapped): no decline whatever enters.
    GameState tapped = elder;
    tapped.battlefield[0].tapped = true;
    CHECK_FALSE(DamageTimingDeclinesPrepay(tapped, line));

    // A deck without either stamp: never (the B5 decline's gate).
    GameState plain = elder;
    plain.deck_has_damage_replacement = false;
    plain.deck_has_type_protection    = false;
    CHECK_FALSE(DamageTimingDeclinesPrepay(plain, line));
}

TEST_CASE("Wild Pair B6c RISK 4: a declined line binds the line-keep rung in FULL mode and keeps the Horror's {B}{B}")
{
    LoadWp6c();
    Arm6c all(heurarm::LINE_KEEP_ALL, false);                       // the shipped rungs: ALL off (USER-owned), ROCK + CRIT on
    Arm6c rock(heurarm::LINE_KEEP_ROCK, true);
    Arm6c crit(heurarm::LINE_KEEP_CRIT, true);
    const std::vector<Action> line{ CastW6c("Wild Pair"), CastW6c("Hunted Horror") };
    GameState s = Risk4Board6c();
    REQUIRE(LineKeepBound(line) == kLineKeepCrit);
    CHECK(LineKeepBound(s, line) == kLineKeepCrit);                  // the joint prepay is kept: no upgrade
    GameState elder = s;
    LibW6c(elder, "Elderscale Wurm", 112);
    CHECK(LineKeepBound(elder, line) == kLineKeepFull);              // declined: the per-cast payer keeps the rest
    const std::vector<int> sel{ 0, 1 };
    CHECK(LineKeepBound(elder, line, sel) == kLineKeepFull);
    const std::vector<int> one{ 0 };
    CHECK(LineKeepBound(elder, line, one) == 0);                     // one cast owes no rest

    // The per-cast payments under the apply worlds' seeds: Wild Pair's {4}{G}{G}, then the Horror's {B}{B} is still
    // payable (the Swamps were not spent on Wild Pair's generic). (Under the CRIT mode alone the outcome is the greedy's
    // -- Lotus Bloom's any colour can defeat the last-source gate -- and is not asserted here.)
    LineUnpaidCostScope luc(LineCastCostTotal(line));
    const int bound = LineKeepBound(elder, line);
    LineReducerCreditScope lrc(0, LineNoncreatureMv(line), bound);
    REQUIRE(TapForCostDirect(elder, line[0].cost, /*for_creature=*/false));
    CHECK(TapForCostDirect(elder, line[1].cost, /*for_creature=*/true));
}

// ---- 5. RISK 5 (+ NIT 6) ------------------------------------------------------------------------------------------
namespace
{
// An own-death, unarmed board (Griselbrand's deck shape) at `life`, with the given stamps.
GameState OwnDeath6c(int life, bool replacement_stamps)
{
    GameState s = StampedWp6c(false);
    s.players[0].life             = life;
    s.own_death_live              = true;
    s.dmg_events_armed            = false;
    s.deck_has_damage_replacement = replacement_stamps;
    s.deck_has_type_protection    = replacement_stamps;
    return s;
}
}   // namespace

TEST_CASE("Wild Pair B6c RISK 5: City of Brass's triggered ping is never refused as lethal; Ancient Tomb's still is")
{
    LoadWp6c();
    const CardDefinition& city = Dw6c("City of Brass");
    const CardDefinition& tomb = Dw6c("Ancient Tomb");
    REQUIRE(city.params.tap_self_damage_is_trigger);
    REQUIRE_FALSE(tomb.params.tap_self_damage_is_trigger);
    CHECK_FALSE(dmgev::ManaTapRefusable(city.params));
    CHECK(dmgev::ManaTapRefusable(tomb.params));
    CHECK_FALSE(dmgev::ManaTapRefusable(Dw6c("Adarkar Wastes").params));   // a painless {C} mode: as before

    for (const bool stamps : { false, true })
    {
        CAPTURE(stamps);
        GameState s = OwnDeath6c(1, stamps);
        PutW6c(s, "City of Brass", 60);
        CHECK_FALSE(dmgev::ManaTapKillsUs(s, 0, city));          // a cast trigger could win first (CR 603.3b)
        CHECK_FALSE(dmgev::PaymentLethalTapPossible(s, 0));      // nothing refusable: no lethal zone
        if (!stamps) { CHECK(dmgev::PaymentSelfDamageContext(s, 0) == 0u); }   // Blood Sun's keys: the historical ones

        GameState t = OwnDeath6c(2, stamps);
        PutW6c(t, "Ancient Tomb", 61);
        CHECK(dmgev::ManaTapKillsUs(t, 0, tomb));                 // part of the mana ability: dead before any trigger
        CHECK(dmgev::PaymentLethalTapPossible(t, 0));
        CHECK(dmgev::PaymentSelfDamageContext(t, 0) != 0u);

        // City beside the Tomb: the City's damage still counts toward the reach (it lowers the life the refusal reads).
        GameState both = OwnDeath6c(3, stamps);
        PutW6c(both, "Ancient Tomb", 62);
        PutW6c(both, "City of Brass", 63);
        CHECK(dmgev::UntappedTapDamagePotential(both, 0) == 3);
        CHECK(dmgev::PaymentLethalTapPossible(both, 0));
    }
}

TEST_CASE("Wild Pair B6c NIT 6: the lethal zone reads the EFFECTIVE damage -- a Tomb under an Emissary on Land opens none")
{
    LoadWp6c();
    GameState s = OwnDeath6c(2, true);
    PutW6c(s, "Ancient Tomb", 64);
    const int em = PutW6c(s, "Serra's Emissary", 65);
    s.battlefield[static_cast<std::size_t>(em)].SetChosenCardType(static_cast<int>(CardType::Land));
    CHECK(EffectiveTapSelfDamage(s, Dw6c("Ancient Tomb")) == 0);
    CHECK(dmgev::UntappedTapDamagePotential(s, 0) == 0);           // the printed sum was 2
    CHECK_FALSE(dmgev::PaymentLethalTapPossible(s, 0));
    CHECK_FALSE(dmgev::ManaTapKillsUs(s, 0, Dw6c("Ancient Tomb")));
    CHECK(dmgev::PaymentSelfDamageContext(s, 0) == 0u);             // no untapped source that deals damage
}
