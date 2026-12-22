// PLAN-SIGNATURE TARGET KEYS (2026-12-20; logs/duel/threat-tiers/e1-merfolk-flips.md, fixes 1 and 3).
//
// Fix 1: the autonomous plan dedup (PlanSignatureFast / plan_signature_legacy) had no key for a BOUNCE target, so every
// "Sink into Stupor -> X" plan of one cast set collapsed onto the first target emitted and the search never compared
// targets (a greedy pick inside the search window: duel deal 077). The same gap held for Unexpectedly Absent's tuck,
// Fatal Push / Drown in the Loch's destroy, Tide Shaper's kicked islandize land and Expropriate. Each now keys its
// pinned target (PlanTargetSigTag), and the emitters fold identical targets (TargetIdentityFoldKey, a sound fold).
// Fix 3: the in-process window menu reads the RESPONDER's per-job levers (duel::ScopedSideFlags in BuildWindowMenu).
#include <doctest/doctest.h>

#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelRunner.h"

#include <set>
#include <string>
#include <vector>

namespace
{
void EnsureCardsPst()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

Card CardPst(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}

int PutPst(GameState& s, const std::string& name, int controller, int number)
{
    Permanent p;
    p.card             = CardPst(name, number);
    p.controller_index = controller;
    p.owner_index      = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

// Player 0 to act in main 1 (land drop spent) with `islands` untapped Islands and `sinks` Sink into Stupor in hand.
GameState BoardPst(int sinks, int islands)
{
    EnsureCardsPst();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < islands; ++k) { PutPst(s, "Island", 0, 10 + k); }
    for (int k = 0; k < sinks; ++k) { s.players[0].hand.push_back(CardPst("Sink into Stupor", 30 + k)); }
    for (int k = 0; k < 20; ++k)
    {
        s.players[0].library.push_back(CardPst("Island", 900 + k));
        s.players[1].library.push_back(CardPst("Forest", 950 + k));
    }
    return s;
}

bool IsSink(const Action& a) { return a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Sink into Stupor"; }

std::set<int> SinkTargetsEmitted(const GameState& s)
{
    std::set<int> out;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, /*is_pre_combat=*/true))
    { if (IsSink(a)) { out.insert(a.enchant_target); } }
    return out;
}

// The Sink targets that SURVIVE the plan dedup (what the search can compare).
std::set<int> SinkTargetsInPlans(const GameState& s)
{
    std::set<int> out;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    { for (const Action& a : p.actions) { if (IsSink(a)) { out.insert(a.enchant_target); } } }
    return out;
}
}  // namespace

TEST_CASE("Plan-signature target keys: two DISTINCT Sink into Stupor targets both survive the plan dedup")
{
    GameState s = BoardPst(/*sinks=*/1, /*islands=*/3);
    PutPst(s, "Opalescence", 1, 101);
    PutPst(s, "Enchantress's Presence", 1, 102);
    PutPst(s, "Forest", 1, 103);   // a land: never a target
    CHECK(SinkTargetsEmitted(s) == std::set<int>{ 101, 102 });
    // Before the #BN key every Sink plan shared one signature and only 101 (first emitted) survived.
    CHECK(SinkTargetsInPlans(s) == std::set<int>{ 101, 102 });
}

TEST_CASE("Plan-signature target keys: two IDENTICAL Sink targets fold to one variant; a tapped twin does not")
{
    GameState s = BoardPst(1, 3);
    PutPst(s, "Opalescence", 1, 101);
    PutPst(s, "Opalescence", 1, 102);   // field-identical to #101: bouncing either leaves the same position
    CHECK(SinkTargetsEmitted(s) == std::set<int>{ 101 });
    CHECK(SinkTargetsInPlans(s) == std::set<int>{ 101 });

    GameState t = s;
    t.battlefield.back().tapped = true;   // now they differ: two classes
    CHECK(SinkTargetsEmitted(t) == std::set<int>{ 101, 102 });
    CHECK(SinkTargetsInPlans(t) == std::set<int>{ 101, 102 });
}

TEST_CASE("Plan-signature target keys: the k-th Sink names the k-th member of a class (bounce BOTH twins)")
{
    GameState s = BoardPst(/*sinks=*/2, /*islands=*/6);
    PutPst(s, "Opalescence", 1, 101);
    PutPst(s, "Opalescence", 1, 102);
    bool both = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        std::set<int> tg;
        int n = 0;
        for (const Action& a : p.actions) { if (IsSink(a)) { ++n; tg.insert(a.enchant_target); } }
        if (n == 2 && tg == std::set<int>{ 101, 102 }) { both = true; }
        CHECK_FALSE((n == 2 && tg.size() == 1));   // never two Sinks at one permanent (the second has no target)
    }
    CHECK(both);
}

TEST_CASE("TargetIdentityFoldKey: fade counters and a LINKED exile keep two Parallax Waves apart")
{
    EnsureCardsPst();
    GameState s;
    s.active_player_index = 0;
    const int a = PutPst(s, "Parallax Wave", 1, 201);
    const int b = PutPst(s, "Parallax Wave", 1, 202);
    s.battlefield[static_cast<std::size_t>(a)].fade_counters = 3;
    s.battlefield[static_cast<std::size_t>(b)].fade_counters = 3;
    auto key = [&](int i) { return TargetIdentityFoldKey(s, s.battlefield[static_cast<std::size_t>(i)]); };
    CHECK(key(a) == key(b));   // identical: one class

    s.battlefield[static_cast<std::size_t>(b)].fade_counters = 2;
    CHECK(key(a) != key(b));   // a spent counter: a different Wave
    s.battlefield[static_cast<std::size_t>(b)].fade_counters = 3;

    // #202 holds one of player 0's creatures in its linked exile: bouncing it returns that card, so it is unique.
    Card held = CardPst("Island", 300);
    held.m_staged_expiry = kExileUntilLeavesBase - (2 * 202 + 0);
    REQUIRE(CardIsExileUntilLeaves(held));
    REQUIRE(ExileUntilLeavesSource(held) == 202);
    s.exile.push_back(held);
    CHECK(key(a) != key(b));

    // The controller is part of the key: the same card on the other side is another class.
    const int c = PutPst(s, "Parallax Wave", 0, 203);
    s.battlefield[static_cast<std::size_t>(c)].fade_counters = 3;
    CHECK(key(a) != key(c));
}

TEST_CASE("duel::ScopedSideFlags installs one side's levers for a scope and restores the thread's own")
{
    const heurarm::Arm before = heurarm::t_arm;
    heurarm::Arm mine = heurarm::Unset();
    mine[0] = 1;
    heurarm::t_arm = mine;
    duel::SideConfig responder;
    responder.flags = heurarm::Unset();
    responder.flags[0] = 0;
    {
        const duel::ScopedSideFlags scope(&responder);
        CHECK(heurarm::t_arm == responder.flags);
        CHECK(heurarm::t_arm != mine);
    }
    CHECK(heurarm::t_arm == mine);
    {
        const duel::ScopedSideFlags none(nullptr);   // no config: unchanged
        CHECK(heurarm::t_arm == mine);
    }
    heurarm::t_arm = before;
}
