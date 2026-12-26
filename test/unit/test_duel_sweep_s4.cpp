// Duel Claude-play sweep, work package S4 (opponent play quality; docs/design/duel-claude-play-sweep-triage.md flags
// 15-18). Each case pins the mechanism found at the sweep's exact decision.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/Blocking.h"
#include "ai/Combat.h"
#include "ai/DecisionProviders.h"
#include "ai/DuelDefenderModel.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/DamageReflection.h"
#include "core/DuelHooks.h"
#include "core/EnvFlags.h"
#include "core/EffectHandler.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <string>

namespace
{
void LoadCardsS4()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
Card CardS4(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}
void AddPermS4(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card = CardS4(name, number);
    p.controller_index = 0;
    p.owner_index = 0;
    s.battlefield.push_back(p);
}
struct OppCombatScope
{
    duelhook::OppCombatFn saved;
    explicit OppCombatScope(duelhook::OppCombatFn f) : saved(duelhook::t_opp_combat) { duelhook::t_opp_combat = f; }
    ~OppCombatScope() { duelhook::t_opp_combat = saved; }
};
// The flag-15 position (a 6-loyalty Chandra and a burn hand against 1 life): the forecast burns us out whatever we do.
// The sweep's shape exactly: the opponent's FIRST notional turn kills every line, so every root candidate leaves the
// ranking at the root's SimulateEndAndStartNextTurn and no pass commits anything.
bool OpponentKillsUs(GameState& s)
{
    s.players[0].life = 0;
    return false;
}
// The pass-loop shape: the opponent's FIRST notional turn (after our T5) does not finish us, its second (after our
// T6) does, so every live line survives this turn and dies inside the rollout (an ungraded kInvalid leaf), while the
// crack at 1 life dies on our own turn (kOwnDeath at SimulateToEnd's loop head).
bool OpponentKillsUsNextTurn(GameState& s)
{
    if (s.turn_number < 6) { return true; }
    s.players[0].life = 0;
    return false;
}
// Does the plan crack Windswept Heath (pay 1 life)? The sweep's shape is the LAND DROP with its fetch ("land=Windswept
// Heath fetch=Forest", EE life 1 -> 0); a battlefield Heath's separate activation counts too.
bool CracksHeath(const TurnSolver::Plan& p)
{
    if (p.land_to_play == "Windswept Heath" && !p.fetch_target.empty()) { return true; }
    for (const Action& a : p.actions) { if (a.card_name.str() == "Windswept Heath") { return true; } }
    return false;
}
// An own-death side at `life`, with a Plains and a HELD Windswept Heath in play and Wild Growth in hand: the Heath's
// fetched Forest is the only green source. At 2 life the busier line is the held fetch's crack-first root, then Wild
// Growth; at 1 life that root has no casts (the crack leaves us at 0, nothing is enumerated after it) and the suicide
// line is the plain crack (the trailing activation), still above the pass by plan.value. The LAND TIMING MODEL
// (duelhook::t_land_life) is OFF here on purpose: under it DuelLandTimingFold drops a crack whose pass twin makes the
// same actions, so a unit position offers no 1-life crack at all, and the ranking sites under test (which read only
// leaf grades and plan.value, never the land model) could not be reached. (The route by which the duel's land model
// offered the sweep game's 1-life crack is not reproduced here; the defect fixed is the ranking, whichever route
// offers the line. The sweep repro itself is checked end to end: build/scratch/s4/r15n2, 2026-12-24.)
GameState HeldHeathAt(int life)
{
    LoadCardsS4();
    static const GenericProvider gp;
    GameState s;
    s.m_provider          = &gp;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = life;
    s.players[1].life     = 20;
    s.own_death_live      = true;
    s.deck_has_land_search = true;
    AddPermS4(s, "Plains", 61);
    AddPermS4(s, "Windswept Heath", 60);
    s.players[0].hand.push_back(CardS4("Wild Growth", 70));
    s.players[0].library.push_back(CardS4("Forest", 900));
    s.players[0].library.push_back(CardS4("Plains", 901));
    for (int k = 0; k < 8; ++k) { s.players[0].library.push_back(CardS4("Calming Verse", 910 + k)); }
    return s;
}
// Flag 17's board (PLAY__Stompy__MBurn, Burn's T4): our Monastery Swiftspear and a Mountain; the defender's Craterhoof
// Behemoth (projected, "(opp)", tapped: it attacked last turn, so it cannot block now and the Swiftspear would attack).
GameState HoofCrackBack()
{
    LoadCardsS4();
    Decklist deck;
    for (int i = 0; i < 40; ++i) { deck.mainboard.push_back(CardS4("Mountain", 0)); }
    GameState s = GoldFishRunner::SetupGame(deck, 8, 0);
    s.players[0].hand.clear();
    s.players[1].hand.clear();
    s.battlefield.clear();
    s.opponent_spawns = nullptr;
    s.turn_number = 4;
    s.active_player_index = 0;
    s.phase = Phase::PreCombatMain;
    s.players[0].life = 3;
    s.players[1].life = 19;
    s.own_death_live = true;
    s.ctrl_block = static_cast<std::uint8_t>(1 + static_cast<int>(ctrlblock::Policy::Rule));
    s.duel_hex_search = true;   // duel::PrepareDuelState's stamp
    AddPermS4(s, "Mountain", 10);
    AddPermS4(s, "Monastery Swiftspear", 11);
    Permanent h;
    h.card = CardS4("Craterhoof Behemoth", GameState::kDuelProjectionBase + 20);
    h.card.m_name = "Craterhoof Behemoth (opp)";
    h.card.RehashName();
    h.def_absent = true;
    h.controller_index = h.owner_index = 1;
    h.tapped = true;
    s.battlefield.push_back(h);
    return s;
}
bool HoldsSwiftspear(const TurnSolver::Plan& p)
{
    return std::find(p.reflect_targets.begin(), p.reflect_targets.end(), dmgrx::AttackHoldCode(11))
        != p.reflect_targets.end();
}
// The defender's notional turn kills us unless an untapped creature of ours stays home to block (flag 17's shape: the
// Swiftspear that attacked is still tapped on the defender's turn).
bool KillsUnlessBlocker(GameState& s)
{
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index == 0 && p.card.IsCreature() && !p.tapped) { return true; }
    }
    s.players[0].life = 0;
    return false;
}
struct ArmScopeS4
{
    explicit ArmScopeS4(int slot, int v) { heurarm::t_arm[static_cast<std::size_t>(slot)] = static_cast<std::int8_t>(v); }
    ~ArmScopeS4() { heurarm::Clear(); }
};
}   // namespace

TEST_CASE("Duel sweep 17: MTG_DUEL_ATTACK_HOLD searches keeping home a creature that can block the crack-back")
{
    GameState s = HoofCrackBack();
    const Permanent& spear = s.battlefield[1];
    REQUIRE(spear.card.m_name.str() == "Monastery Swiftspear");
    CHECK(dueldef::MayHoldToBlock(s, spear));
    // The natural declaration sends it (the Hoof is tapped: no block can kill it).
    {
        const std::vector<int> atk = DeclareAttackerIndices(s);
        CHECK(std::find(atk.begin(), atk.end(), 1) != atk.end());
    }
    // DEFAULT ON (USER ruling 2026-12-26, D-6) unless the environment pins it off.
    CHECK(dueldef::AttackHoldFanOn(s) == EnvOn("MTG_DUEL_ATTACK_HOLD", true));
    // Lever off (=0): no hold variant is enumerated (the standing attack exemption).
    {
        ArmScopeS4 off(heurarm::DUEL_ATTACK_HOLD, 0);
        CHECK_FALSE(dueldef::AttackHoldFanOn(s));
        bool any = false;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true)) { any = any || HoldsSwiftspear(p); }
        CHECK_FALSE(any);
    }
    ArmScopeS4 on(heurarm::DUEL_ATTACK_HOLD, 1);
    CHECK(dueldef::AttackHoldFanOn(s));
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true);
    int holds = 0, bases = 0;
    for (const TurnSolver::Plan& p : plans)
    {
        if (HoldsSwiftspear(p)) { ++holds; } else { ++bases; }
    }
    CHECK(holds >= 1);
    CHECK(bases >= 1);   // the natural attack stays a plan ("do nothing more" included)
    // The variants follow every base plan (budget-staged).
    bool seen_hold = false, base_after_hold = false;
    for (const TurnSolver::Plan& p : plans)
    {
        if (HoldsSwiftspear(p)) { seen_hold = true; }
        else if (seen_hold) { base_after_hold = true; }
    }
    CHECK_FALSE(base_after_hold);
    // A held creature stays home in the declaration (AttackWith reads the hold on a duel side)...
    GameState g = s;
    g.scripted_combat_reflect = { dmgrx::AttackHoldCode(11) };
    {
        const std::vector<int> atk = DeclareAttackerIndices(g);
        CHECK(std::find(atk.begin(), atk.end(), 1) == atk.end());
    }
    // ...and a goldfish (not a duel side, not armed) ignores a stray hold code as before.
    g.duel_hex_search = false;
    g.ctrl_block = 0;
    CHECK_FALSE(dmgrx::AttackHeld(g, 11));
    // No defender creature the Swiftspear could block: nothing to hold for.
    GameState n = s;
    n.battlefield.pop_back();
    CHECK_FALSE(dueldef::MayHoldToBlock(n, n.battlefield[1]));
}

TEST_CASE("Duel sweep 15: a life payment that kills us this turn ranks below a line the opponent kills next turn")
{
    OppCombatScope opp(&OpponentKillsUsNextTurn);
    // The crack IS offered at 1 life (paying one's last life is legal, CR 119.4) and it is the busier plan, so the
    // pre-fix tie-break took it.
    {
        GameState s = HeldHeathAt(1);
        const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true);
        bool offered = false, other = false;
        for (const TurnSolver::Plan& q : plans) { if (CracksHeath(q)) { offered = true; } else { other = true; } }
        auto desc = [](const std::vector<TurnSolver::Plan>& ps)
        {
            std::string d;
            for (const TurnSolver::Plan& q : ps)
            {
                d += "[land=" + q.land_to_play + (q.land_decided ? "" : "(defer)") + " fetch=" + q.fetch_target + " :";
                for (const Action& a : q.actions)
                { d += " k" + std::to_string(static_cast<int>(a.kind)) + ":" + a.card_name.str(); }
                d += "] ";
            }
            return d;
        };
        INFO("life 1 plans: " << desc(plans));
        INFO("life 2 plans: " << desc(TurnSolver::EnumerateMainPlans(HeldHeathAt(2), /*is_pre_combat=*/true)));
        REQUIRE(offered);
        REQUIRE(other);   // "do nothing more" (and anything else) stays a plan
    }
    // The pre-fix shape: every live line dies on the opponent's notional turn (kInvalid), the suicide crack publishes
    // kOwnDeath, the graded tie-break is not live, and plan.value picked the crack. With MTG_OWN_DEATH_RANKS_LAST (default
    // ON) losing now ranks below every line still alive at the end of this turn.
    {
        GameState s = HeldHeathAt(1);
        const TurnSolver::Plan p = TurnSolver::SolveWithLookahead(s, /*is_pre_combat=*/true, /*depth=*/2, /*max_turns=*/15);
        CHECK_FALSE(CracksHeath(p));
    }
    // Site 2 (the sweep game itself): every line dies on the opponent's FIRST notional turn, no pass commits, and the
    // fallback was candidates.front() -- the busiest plan, the suicide crack. The fallback skips a line that kills us now.
    {
        OppCombatScope first(&OpponentKillsUs);
        GameState s = HeldHeathAt(1);
        const TurnSolver::Plan p = TurnSolver::SolveWithLookahead(s, /*is_pre_combat=*/true, /*depth=*/2, /*max_turns=*/15);
        CHECK_FALSE(CracksHeath(p));
    }
    // Control: with 2 life the crack is not a suicide, and the search still takes the busier line.
    {
        GameState s = HeldHeathAt(2);
        const TurnSolver::Plan p = TurnSolver::SolveWithLookahead(s, /*is_pre_combat=*/true, /*depth=*/2, /*max_turns=*/15);
        CHECK(CracksHeath(p));
    }
}

TEST_CASE("Duel sweep 17: with the hold fan (and MTG_DUEL_DEATH_RANK) the searched line keeps the blocker home")
{
    OppCombatScope opp(&KillsUnlessBlocker);
    ArmScopeS4 hold(heurarm::DUEL_ATTACK_HOLD, 1);
    // The hold alone already keeps the blocker home here (measured 2026-12-23: the attack's line loses on the defender's
    // turn inside the horizon, the hold's survives it). DUEL_DEATH_RANK is DEFAULT ON since 2026-12-26, so pin it off here.
    heurarm::t_arm[static_cast<std::size_t>(heurarm::DUEL_DEATH_RANK)] = 0;
    {
        GameState s = HoofCrackBack();
        const TurnSolver::Plan p = TurnSolver::SolveWithLookahead(s, /*is_pre_combat=*/true, /*depth=*/2, /*max_turns=*/15);
        CHECK(HoldsSwiftspear(p));
    }
    // With the death-turn valuation the line that is still alive after the defender's turn ranks first.
    heurarm::t_arm[static_cast<std::size_t>(heurarm::DUEL_DEATH_RANK)] = 1;
    {
        GameState s = HoofCrackBack();
        const TurnSolver::Plan p = TurnSolver::SolveWithLookahead(s, /*is_pre_combat=*/true, /*depth=*/2, /*max_turns=*/15);
        CHECK(HoldsSwiftspear(p));
    }
}

namespace
{
struct BlindOnS4
{
    long long saved;
    BlindOnS4() : saved(gamesetup::t_setup.blind_salt) { gamesetup::t_setup.blind_salt = 1; }
    ~BlindOnS4() { gamesetup::t_setup.blind_salt = saved; }
};
void ResolveAllS4(GameState& st);
// One main phase as GameEngine::MainPhase plays it for a blind side: TakeTurn, then a re-entry after every unknown draw.
void PlayMainNcS4(AIEngine& eng, GameState& s)
{
    int unknown = 0;
    Library::UnknownDrawScope watch(s.players[0].library, unknown);
    eng.TakeTurn(s, /*is_pre_combat=*/true, ResolveAllS4);
    for (int pass = 0; unknown > 0 && pass < 4 && s.players[1].life > 0; ++pass)
    {
        unknown = 0;
        eng.TakeTurn(s, /*is_pre_combat=*/true, ResolveAllS4);
    }
}
void ResolveAllS4(GameState& st)
{
    while (!st.stack.empty())
    {
        const StackEntry e = st.stack.back();
        st.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
    }
}
// Burn's T3 (PLAY__EE__MBurn): two Mountains in play, Fiery Islet + Fireblast in hand, the opponent at 7. The REAL top
// card is Lightning Bolt; below it Mountains and Bolts alternate, so a blind sample's Islet draw is a land about half the
// time -- and on such a sample the search's continuation after the draw is Fireblast alone (sacrificing both Mountains).
GameState IsletDrawState(std::uint64_t seed)
{
    LoadCardsS4();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 3;
    s.game_seed           = seed;
    s.players[0].life     = 20;
    s.players[1].life     = 7;
    AddPermS4(s, "Mountain", 10);
    AddPermS4(s, "Mountain", 11);
    s.players[0].hand.push_back(CardS4("Fiery Islet", 20));
    s.players[0].hand.push_back(CardS4("Fireblast", 21));
    std::vector<Card> lib;
    lib.push_back(CardS4("Lightning Bolt", 1000));
    for (int i = 1; i < 24; ++i) { lib.push_back(CardS4(i % 2 == 1 ? "Mountain" : "Lightning Bolt", 1000 + i)); }
    s.players[0].library.assign(lib.begin(), lib.end());
    return s;
}
}   // namespace

// The gate itself (AIEngine::CommittedPlanReplaysRecords, read where TakeTurn pops a committed plan). The sweep's bad
// record came from the duel's K-sample pick (one sample's Islet draw was a land, its continuation "Fireblast" alone);
// a plain blind unit search cracks only on samples whose continuation also fits the real draw, so the scenario below
// cannot tell the arms apart by its outcome -- this case does: with MTG_NC_BP_RESOLVE=0 it FAILS.
TEST_CASE("Duel sweep 16: a committed plan's recorded breakpoint continuation is not replayed under blind play")
{
    LoadCardsS4();
    TurnSolver::Plan rec;
    rec.land_to_play = "Fiery Islet";
    Action crack;
    crack.kind = Action::Kind::CastFromHand;
    crack.card_name = "Fiery Islet";
    Action fb;
    fb.kind = Action::Kind::CastFromHand;
    fb.card_name = "Fireblast";
    crack.breakpoint_casts.push_back(fb);
    rec.actions.push_back(crack);
    TurnSolver::Plan tail_rec;
    tail_rec.breakpoint_actions.push_back(fb);
    const TurnSolver::Plan plain;
    // Clairvoyant play: the recorded continuation replays (the lockstep contract), as before.
    CHECK(AIEngine::CommittedPlanReplaysRecords(rec));
    CHECK(AIEngine::CommittedPlanReplaysRecords(tail_rec));
    CHECK(AIEngine::CommittedPlanReplaysRecords(plain));
    BlindOnS4 blind;
    REQUIRE(gamesetup::BlindSearchSalt() >= 0);
    // Blind play: a plan carrying a record (per action or at the plan's end) runs uncommitted; one without is unchanged.
    CHECK_FALSE(AIEngine::CommittedPlanReplaysRecords(rec));
    CHECK_FALSE(AIEngine::CommittedPlanReplaysRecords(tail_rec));
    CHECK(AIEngine::CommittedPlanReplaysRecords(plain));
}

// Under the blind (non-clairvoyant) search the executor replayed a committed plan's RECORDED breakpoint continuation --
// the casts the search chose AFTER the Islet's draw on a SAMPLED library -- whatever the real draw was: a sample that
// drew a Mountain recorded "Fireblast", and the replay cast it (both Mountains gone) with the real Bolt in hand. With
// the fix (MTG_NC_BP_RESOLVE, default on) the continuation is re-solved on the real draw, where Bolt + Fireblast is 7.
// END-TO-END PROPERTY CHECK (passes on both arms in this position, see the gate case above; measured 2026-12-24 with
// MTG_FD_TRACE: 9 of 12 seeds crack, each re-solves on the real Bolt and kills).
TEST_CASE("Duel sweep 16: blind play re-solves a draw breakpoint on the real card instead of replaying the sample's")
{
    // Control: clairvoyant play sees the Bolt on top and kills this turn.
    {
        GameState s = IsletDrawState(9800104);
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 10);
        eng.TakeTurn(s, /*is_pre_combat=*/true, ResolveAllS4);
        CHECK(s.players[1].life <= 0);
    }
    BlindOnS4 blind;
    REQUIRE(gamesetup::BlindSearchSalt() >= 0);
    int cracked = 0;
    for (std::uint64_t seed = 1; seed <= 12; ++seed)
    {
        GameState s = IsletDrawState(seed);
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 10);
        PlayMainNcS4(eng, s);
        bool islet_used = true;
        for (const Permanent& p : s.battlefield) { islet_used = islet_used && p.card.m_name.str() != "Fiery Islet"; }
        bool bolt_drawn = false;   // the real top card left the library
        for (std::size_t i = 0; i < s.players[0].library.size(); ++i)
        { bolt_drawn = bolt_drawn || s.players[0].library.RawAt(i).m_number == 1000; }
        bolt_drawn = !bolt_drawn;
        INFO("seed " << seed << ": opponent life " << s.players[1].life << ", islet cracked " << islet_used);
        // Whether the blind line cracks the Islet is the search's call; once it has drawn the Bolt with both Mountains
        // still in play, the kill is on board and a re-solve on the real hand takes it.
        if (islet_used && bolt_drawn) { ++cracked; CHECK(s.players[1].life <= 0); }
    }
    CHECK(cracked > 0);   // the property was exercised
}

// ---- THE ATTACK-HOLD PRUNES (docs/design/duel-attack-hold-prunes.md; USER D-6 2026-12-26) --------------------------
namespace
{
// HoofCrackBack's board with the defender's creature swapped and our life set: `name` (projected, tapped, so the
// Swiftspear attacks naturally).
GameState HoldBoard(const std::string& name, int life)
{
    GameState s = HoofCrackBack();
    s.battlefield.pop_back();
    Permanent h;
    h.card = CardS4(name, GameState::kDuelProjectionBase + 20);
    h.card.m_name = name + " (opp)";
    h.card.RehashName();
    h.def_absent = true;
    h.controller_index = h.owner_index = 1;
    h.tapped = true;
    s.battlefield.push_back(h);
    s.players[0].life = life;
    return s;
}
struct PlanCount
{
    int holds = 0, bases = 0;
    int first_hold = -1, first_base = -1;   // list positions
};
PlanCount CountHolds(const GameState& s)
{
    PlanCount c;
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true);
    for (int i = 0; i < static_cast<int>(plans.size()); ++i)
    {
        if (HoldsSwiftspear(plans[static_cast<std::size_t>(i)]))
        { ++c.holds; if (c.first_hold < 0) { c.first_hold = i; } }
        else { ++c.bases; if (c.first_base < 0) { c.first_base = i; } }
    }
    return c;
}
}   // namespace

TEST_CASE("Attack-hold prunes: the hold's shape")
{
    // A chump that saves us: the 5/5 Hoof kills the 1/2 Swiftspear, which stops all 5.
    {
        const GameState s = HoofCrackBack();
        const dueldef::HoldShape h = dueldef::HoldShapeOf(s, s.battlefield[1]);
        CHECK_FALSE(h.kill);
        CHECK_FALSE(h.survive);
        CHECK(h.stop == 5);
        CHECK(h.dmg == 1);
        CHECK(h.threat == 5);
        CHECK(h.life == 3);
    }
    // A wall: the 1/3 Oracle neither kills the Swiftspear nor dies to it.
    {
        const GameState s = HoldBoard("Sea Gate Oracle", 20);
        const dueldef::HoldShape h = dueldef::HoldShapeOf(s, s.battlefield[1]);
        CHECK_FALSE(h.kill);
        CHECK(h.survive);
        CHECK(h.stop == 1);
        CHECK(h.threat == 1);
    }
    // A trade: the Swiftspear kills a 1/1.
    {
        const GameState s = HoldBoard("Llanowar Elves", 20);
        CHECK(dueldef::HoldShapeOf(s, s.battlefield[1]).kill);
    }
}

TEST_CASE("Attack-hold prunes: CHUMP and SAFE restrict the hold fan only, and only out of danger")
{
    ArmScopeS4 on(heurarm::DUEL_ATTACK_HOLD, 1);
    // Every fixture has a hold to prune with both prunes off.
    for (const GameState& s : { HoofCrackBack(), HoldBoard("Craterhoof Behemoth", 20), HoldBoard("Sea Gate Oracle", 20),
                                HoldBoard("Llanowar Elves", 20) })
    { CHECK(CountHolds(s).holds >= 1); }
    const int bases_hoof20 = CountHolds(HoldBoard("Craterhoof Behemoth", 20)).bases;
    const int bases_oracle = CountHolds(HoldBoard("Sea Gate Oracle", 20)).bases;
    {
        heurarm::t_arm[static_cast<std::size_t>(heurarm::DUEL_AH_PRUNE_CHUMP)] = 1;
        // In danger (3 life against a 5-power crack-back): the chump stays.
        CHECK(CountHolds(HoofCrackBack()).holds >= 1);
        // Out of danger (5 + 3 < 20) a chump nobody needs is not held; the base plans are untouched.
        const PlanCount c = CountHolds(HoldBoard("Craterhoof Behemoth", 20));
        CHECK(c.holds == 0);
        CHECK(c.bases == bases_hoof20);
        // A wall survives its block: CHUMP keeps it.
        CHECK(CountHolds(HoldBoard("Sea Gate Oracle", 20)).holds >= 1);
        // A block that kills is never pruned.
        CHECK(CountHolds(HoldBoard("Llanowar Elves", 20)).holds >= 1);
        // The margin: 5 + 3 >= 8 is danger.
        CHECK(CountHolds(HoldBoard("Craterhoof Behemoth", 8)).holds >= 1);
        CHECK(CountHolds(HoldBoard("Craterhoof Behemoth", 9)).holds == 0);
        heurarm::t_arm[static_cast<std::size_t>(heurarm::DUEL_AH_PRUNE_CHUMP)] = -1;
    }
    {
        heurarm::t_arm[static_cast<std::size_t>(heurarm::DUEL_AH_PRUNE_SAFE)] = 1;
        const PlanCount w = CountHolds(HoldBoard("Sea Gate Oracle", 20));
        CHECK(w.holds == 0);   // the wall that kills nothing is not held either
        CHECK(w.bases == bases_oracle);
        CHECK(CountHolds(HoofCrackBack()).holds >= 1);
        CHECK(CountHolds(HoldBoard("Llanowar Elves", 20)).holds >= 1);
        heurarm::t_arm[static_cast<std::size_t>(heurarm::DUEL_AH_PRUNE_SAFE)] = -1;
    }
}

TEST_CASE("Attack-hold prunes: THREAT_FIRST scores a crack-back-averting hold before its base plan, removing nothing")
{
    ArmScopeS4 on(heurarm::DUEL_ATTACK_HOLD, 1);
    const PlanCount off = CountHolds(HoofCrackBack());
    REQUIRE(off.holds >= 1);
    CHECK(off.first_hold > off.first_base);   // budget-staged after every base plan
    heurarm::t_arm[static_cast<std::size_t>(heurarm::DUEL_AH_THREAT_FIRST)] = 1;
    const PlanCount first = CountHolds(HoofCrackBack());
    CHECK(first.holds == off.holds);
    CHECK(first.bases == off.bases);
    CHECK(first.first_hold < first.first_base);   // scored before the base plan it varies
    // Out of danger the order is unchanged.
    const PlanCount calm = CountHolds(HoldBoard("Craterhoof Behemoth", 20));
    CHECK(calm.first_hold > calm.first_base);
}

TEST_CASE("Attack-hold prunes: ROOT_ONLY keeps the fan at a root (no search frame open)")
{
    ArmScopeS4 on(heurarm::DUEL_ATTACK_HOLD, 1);
    heurarm::t_arm[static_cast<std::size_t>(heurarm::DUEL_AH_ROOT_ONLY)] = 1;
    CHECK(CountHolds(HoofCrackBack()).holds >= 1);
    // The searched line still keeps the blocker home (the root turn is where the hold is decided).
    OppCombatScope opp(&KillsUnlessBlocker);
    GameState s = HoofCrackBack();
    const TurnSolver::Plan p = TurnSolver::SolveWithLookahead(s, /*is_pre_combat=*/true, /*depth=*/2, /*max_turns=*/15);
    CHECK(HoldsSwiftspear(p));
}
