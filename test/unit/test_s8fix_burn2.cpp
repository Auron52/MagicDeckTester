// set8 duel review, burn group fixes, round 2 (logs/duel/s8fix-burn2.md):
//   item 1  -- the Chandra's Incinerator ORDER axis: a plan that casts the Incinerator with a face-damage spell is offered
//              in both orders (before it: the trigger converts its damage; after it: the discount), whatever the deck's
//              cast-order rank (S8__MBurn__Merfolk__00 seq 57-59: Fireblast before the Incinerator, the trigger lost);
//   item 2a -- a suspended burn spell's target is searched at its REAL cast from exile (the resolution node) on a duel's
//              real state even when a crossing pinned it a turn early, and only there (never a copy);
//   item 3c -- the idle pass's attack-hold codes are part of its vote key (pass-and-hold is not pass-and-attack);
//   item 4  -- the vote's exact-tie cost key orders a plan holding a net-negative cast after one that does not.
#include <doctest/doctest.h>

#include "ai/NcK.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/DamageReflection.h"
#include "core/DuelResponseHooks.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
const CardDefinition& B2Def(const char* name)
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "not in cards.json: ", name);
    return *d;
}

Card B2Card(const char* name, int number)
{
    Card c = B2Def(name).card;
    c.m_number = number;
    return c;
}

void B2Put(GameState& s, const char* name, int number, int controller)
{
    Permanent p;
    p.card = B2Card(name, number);
    p.controller_index = controller;
    p.owner_index = controller;
    s.battlefield.push_back(p);
}

GameState B2Board(int mountains)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 5;
    s.phase = Phase::PreCombatMain;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < mountains; ++k) { B2Put(s, "Mountain", 70 + k, 0); }
    for (int k = 0; k < 8; ++k) { s.players[0].library.push_back(B2Card("Mountain", 40 + k)); }
    return s;
}

// The order of the two casts in a plan that casts both: +1 = Incinerator first, -1 = Bolt first, 0 = not both.
int IncBoltOrder(const TurnSolver::Plan& p)
{
    int inc = -1, bolt = -1;
    for (int i = 0; i < static_cast<int>(p.actions.size()); ++i)
    {
        const Action& a = p.actions[static_cast<std::size_t>(i)];
        if (a.kind != Action::Kind::CastFromHand) { continue; }
        if (a.card_name.str() == "Chandra's Incinerator" && inc < 0) { inc = i; }
        if (a.card_name.str() == "Lightning Bolt" && bolt < 0) { bolt = i; }
    }
    if (inc < 0 || bolt < 0) { return 0; }
    return inc < bolt ? 1 : -1;
}

int g_sb_calls = 0;
int g_sb_return = -1;
int SbNode(void*, GameState&, int, const Card&, std::size_t, const SuspendArrivalCtx&)
{
    ++g_sb_calls;
    return g_sb_return;
}

int FaceRank(const GameState& s, const CardDefinition& d)
{
    const std::vector<FixedBurnPin> legal = FixedBurnCandidates(s, 0, d, false, true);
    for (int r = 0; r < static_cast<int>(legal.size()); ++r)
    { if (legal[static_cast<std::size_t>(r)].first == 0) { return r; } }
    return -1;
}
}  // namespace

TEST_CASE("s8fix burn2 item 1: Incinerator + a face burn spell are enumerated in BOTH orders vs an opposing creature")
{
    // 7 Mountains: Incinerator first ({5}{R}, no discount) then Bolt = 7; Bolt first then the discounted Incinerator = 4.
    // The two end states differ (mana left, the trigger's 3 at the creature), so the twin survives the identity fold.
    GameState s = B2Board(7);
    s.deck_tracks_noncombat_damage = true;
    s.players[0].hand.push_back(B2Card("Chandra's Incinerator", 1));
    s.players[0].hand.push_back(B2Card("Lightning Bolt", 2));
    B2Put(s, "Silvergill Adept", 90, 1);
    bool inc_first = false, bolt_first = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        const int o = IncBoltOrder(p);
        inc_first  |= o > 0;
        bolt_first |= o < 0;
    }
    CHECK(inc_first);    // the trigger order (the set8 line: the Incinerator's trigger kills Hexcatcher)
    CHECK(bolt_first);   // the discount order
}

TEST_CASE("s8fix burn2 item 2a: the suspended-burn resolution node runs on a duel's real state even when pinned")
{
    const CardDefinition& rb = B2Def("Rift Bolt");
    auto due = []()
    {
        GameState s = B2Board(3);
        s.turn_number = 6;
        B2Put(s, "Silvergill Adept", 90, 1);
        return s;
    };
    const Card card = B2Card("Rift Bolt", 5);
    SuspendedCard sc;
    sc.card = card;
    sc.arrive_turn = 6;
    const std::vector<SuspendedCard> snap{ sc };
    const std::vector<SuspendedCard> rem;
    const SuspendArrivalCtx ctx{ &snap, 0, &rem };
    // mode 0 = duel real + pinned (the node runs, overriding the stale pin); 1 = not duel real, pinned (the pin stands);
    // 2 = unpinned, a copy (not t_real_sburn_state: never asked).
    for (int mode = 0; mode < 3; ++mode)
    {
        CAPTURE(mode);
        GameState s = due();
        const int face = FaceRank(s, rb);
        const int width = static_cast<int>(FixedBurnCandidates(s, 0, rb, false, true).size());
        REQUIRE(width >= 2);
        REQUIRE(face >= 0);
        const int other = face == 0 ? 1 : 0;   // a creature rank
        if (mode != 2) { s.scripted_suspend_burn_targets = { face }; s.scripted_suspend_burn_cursor = 0; }
        GameState elsewhere;
        g_sb_calls = 0;
        g_sb_return = other;
        t_real_sburn_node = &SbNode;
        t_real_sburn_owner = nullptr;
        t_real_sburn_state = mode == 2 ? &elsewhere : &s;
        t_suspend_arrival_ctx = &ctx;
        const GameState* const saved_real = duelhook::t_real;
        duelhook::t_real = mode == 0 ? &s : nullptr;
        CastOffSuspend(s, 0, card);
        duelhook::t_real = saved_real;
        t_real_sburn_node = nullptr;
        t_real_sburn_state = nullptr;
        t_suspend_arrival_ctx = nullptr;
        CHECK(g_sb_calls == (mode == 0 ? 1 : 0));
        const bool hit_face = s.players[1].life < 20;
        // mode 0 took the node's creature rank, mode 1 the face pin, mode 2 the unsearched rank 0.
        CHECK(hit_face == (mode == 0 ? false : mode == 1 ? true : face == 0));
    }
    // The node itself: lethal to the face at the upkeep -> the face rank; nothing at depth 0.
    GameState s = due();
    s.players[1].life = 3;
    const int face = FaceRank(s, rb);
    REQUIRE(face >= 0);
    s.scripted_suspend_burn_cursor = 1;   // the arrival's cursor has already moved past ordinal 0
    CHECK(TurnSolver::ChooseRealResolutionSuspendBurn(s, 0, card, 0, ctx, 2, 10, nullptr, false) == face);
    CHECK(TurnSolver::ChooseRealResolutionSuspendBurn(s, 0, card, 0, ctx, 0, 10, nullptr, false) == -1);
}

TEST_CASE("s8fix burn2 item 4: the vote's cost key puts a net-negative cast after a zero / positive one")
{
    CHECK_FALSE(nck::NegativeCastInPlan({}));
    CHECK_FALSE(nck::NegativeCastInPlan({ 0, 300 }));   // a 2-for-2 Price of Progress (net 0) is not negative
    CHECK(nck::NegativeCastInPlan({ 300, -200 }));
    // The neg bit is the LAST key: under the land key, the dropped cast and the wasted life.
    const int clean = nck::CostTieKey(0, false, false, true, true, false, true);
    const int neg   = nck::CostTieKey(0, false, false, true, true, true, true);
    const int waste = nck::CostTieKey(0, false, true, true, true, false, true);
    const int drop  = nck::CostTieKey(0, true, false, true, true, false, true);
    const int land1 = nck::CostTieKey(1, false, false, true, true, false, true);
    CHECK(clean < neg);
    CHECK(neg < waste);
    CHECK(waste < drop);
    CHECK(drop < land1);
    CHECK(nck::CostTieKey(0, false, false, true, true, true, false) == clean);   // the lever off: no order change
    // The old three-argument shape still orders land first, then the cost bits.
    CHECK(nck::CostTieKey(1, false, false, false, false) > nck::CostTieKey(0, true, true, true, true));
}

TEST_CASE("s8fix burn2 item 3c: the idle pass's attack holds are part of its vote key")
{
    TurnSolver::Plan pass;
    CHECK(nck::RootKey(pass) == "<pass>");   // the pure pass keeps its key (every "<pass>" reader is unchanged)
    TurnSolver::Plan hold = pass;
    hold.reflect_targets.push_back(dmgrx::kCombatPinMark);
    hold.reflect_targets.push_back(dmgrx::AttackHoldCode(5));   // keep creature #5 home (the attack-hold fan's variant)
    const std::string hk = nck::RootKey(hold);
    CHECK(hk != nck::RootKey(pass));
    CHECK(hk.rfind("<pass>", 0) == 0);
    TurnSolver::Plan hold2 = pass;
    hold2.reflect_targets.push_back(dmgrx::kCombatPinMark);
    hold2.reflect_targets.push_back(dmgrx::AttackHoldCode(6));
    CHECK(nck::RootKey(hold2) != hk);         // holding a different creature is a different decision
}
