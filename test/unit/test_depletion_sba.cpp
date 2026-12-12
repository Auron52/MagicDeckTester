// DEPLETION SBA LOCKSTEP (MTG_DEPLETION_SBA; TurnSolver.cpp DepletionSbaOn).
//
// "{T}, Remove a depletion counter: Add {U}{U}. If there are no depletion counters on Saprazzan Skerry,
// sacrifice it." The executor's CheckStateBasedActions sacrifices the emptied land after every
// resolution; the apply (search + rollout) used to sweep only once, at the END of the plan, so a later
// cast of the same plan resolved against a board that still held the dead land.
//
// NivMizzetCombo seed 6, T3 (claude_s6 hand-off "0,1,0,2,0,0,4,0,0"): Izzet Signet spends the Skerry's
// last counter, then Preordain scries Island + Cascade Bluffs. GenericProvider::ScryKeepOnTop keeps a
// land "only while fewer than two lands are in play": the executor (Skerry gone, Canal alone) kept both
// and drew the Island; the search counted the dead Skerry, bottomed both and drew Niv-Mizzet. Every
// continuation it scored was built on draws the real game never made, the recorded "play Saprazzan
// Skerry" could not replay, no land was played at all, and the committed T5 realised T7.
//
// Both worlds run here: the rollout (TurnSolver::ApplyPlan) and the executor (AIEngine::TakeTurn through
// the committed-plan seam, its stack resolved with the depletion sweep GameEngine::ResolveStack runs).
// The lever-OFF arm pins the divergence the lever closes.
#include <doctest/doctest.h>

#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "runner/GoldFishRunner.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "mtg_test_seam.h"

#include <string>
#include <vector>

namespace
{

void EnsureCardsDs()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefDs(const std::string& name)
{
    EnsureCardsDs();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Permanent& PutDs(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card              = DefDs(name).card;
    p.card.m_number     = number;
    p.controller_index  = 0;
    p.owner_index       = 0;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

void HandDs(GameState& s, const std::string& name, int number)
{
    Card c = DefDs(name).card;
    c.m_number = number;
    s.players[0].hand.push_back(c);
}

void LibDs(GameState& s, const std::string& name, int number)
{
    Card c = DefDs(name).card;
    c.m_number = number;
    s.players[0].library.push_back(c);
}

// The seed-6 T3 board, reduced to what the divergence needs: Saprazzan Skerry on its LAST counter and
// Spirebluff Canal; Izzet Signet + Preordain in hand; Island, Cascade Bluffs, Niv-Mizzet on top. The
// turn's land is already spent, so nothing drawn can be played and the continuation has no mana.
GameState Board6()
{
    EnsureCardsDs();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 3;
    s.game_seed           = 6;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.players[0].lands_played_this_turn = 1;
    Permanent& sk = PutDs(s, "Saprazzan Skerry", 50);
    sk.counters.Add(Counter::Type::Depletion, 1);
    PutDs(s, "Spirebluff Canal", 55);
    HandDs(s, "Izzet Signet", 26);
    HandDs(s, "Preordain", 38);
    LibDs(s, "Island", 301);
    LibDs(s, "Cascade Bluffs", 302);
    LibDs(s, "Niv-Mizzet, the Firemind", 303);
    for (int k = 0; k < 6; ++k) { LibDs(s, "Lightning Bolt", 310 + k); }   // inert filler
    return s;
}

bool InHandDs(const GameState& s, int number)
{
    for (const Card& c : s.players[0].hand) { if (c.m_number == number) { return true; } }
    return false;
}

bool OnBattlefieldDs(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return true; } }
    return false;
}

// GameEngine::ResolveStack's shape: resolve, then the state-based depletion sweep
// (GameEngine::CheckStateBasedActions -> SacrificeDepletedLands) after EVERY resolution.
void ResolveStackDs(GameState& st)
{
    while (!st.stack.empty())
    {
        const StackEntry e = st.stack.back();
        st.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
        SacrificeDepletedLands(st);
    }
}

GameState RunExecutorDs(const GameState& s, const TurnSolver::Plan& plan)
{
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, plan, true);
    GameState exec = s;
    eng.TakeTurn(exec, true, ResolveStackDs);
    return exec;
}

// The enumerated plan that plays no land and casts exactly Izzet Signet then Preordain.
const TurnSolver::Plan* SignetThenPreordain(const std::vector<TurnSolver::Plan>& plans)
{
    for (const TurnSolver::Plan& p : plans)
    {
        if (!p.land_to_play.empty()) { continue; }
        std::vector<std::string> casts;
        bool other = false;
        for (const Action& a : p.actions)
        {
            if (a.kind == Action::Kind::CastFromHand) { casts.push_back(a.card_name.str()); }
            else { other = true; }
        }
        if (!other && casts == std::vector<std::string>{ "Izzet Signet", "Preordain" }) { return &p; }
    }
    return nullptr;
}

struct ArmDs
{
    ArmDs(heurarm::Slot s, bool on) { heurarm::t_arm[static_cast<int>(s)] = on ? 1 : 0; }
    ~ArmDs() { heurarm::Clear(); }
};

}   // namespace

TEST_CASE("Depletion SBA: the apply sacrifices an emptied depletion land before the next cast resolves (seed 6 T3), both worlds")
{
    const GameState s = Board6();
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const TurnSolver::Plan* p = SignetThenPreordain(plans);
    REQUIRE(p != nullptr);

    GameState roll = s;
    TurnSolver::ApplyPlan(roll, *p, true);
    const GameState exec = RunExecutorDs(s, *p);

    // The executor: the Skerry paid Izzet Signet and was sacrificed before Preordain resolved, so the
    // scry saw ONE land and kept Island + Bluffs; the draw took the Island.
    REQUIRE(OnBattlefieldDs(exec, 26));            // Izzet Signet resolved
    REQUIRE_FALSE(OnBattlefieldDs(exec, 50));      // ...paid by the Skerry's last counter: sacrificed
    REQUIRE(InHandDs(exec, 301));                  // Preordain drew the Island

    // The rollout now resolves Preordain against the same board.
    CHECK_FALSE(OnBattlefieldDs(roll, 50));
    CHECK(InHandDs(roll, 301));
    CHECK_FALSE(InHandDs(roll, 303));
    REQUIRE_FALSE(roll.players[0].library.empty());
    CHECK(roll.players[0].library.front().m_number == exec.players[0].library.front().m_number);
    CHECK(roll.players[0].library.front().m_number == 302);   // Cascade Bluffs stayed on top

    // Lever OFF: the end-of-plan sweep -- the rollout's Preordain counts the dead Skerry as a second
    // land, bottoms both and draws Niv-Mizzet (the divergence).
    {
        ArmDs off(heurarm::DEPLETION_SBA, false);
        GameState r0 = s;
        TurnSolver::ApplyPlan(r0, *p, true);
        CHECK(InHandDs(r0, 303));
        CHECK_FALSE(InHandDs(r0, 301));
        CHECK_FALSE(OnBattlefieldDs(r0, 50));      // ...swept at the end of the plan all the same
    }
}

// ---- the PREPAY shape: a land emptied BEFORE the first cast is still there when that cast resolves ----
// Fungus held-out s87000 gi236 T3 (the first MTG_DEPLETION_SBA swept at the TOP of every cast and moved
// two games T4 -> T5): Hickory Woodlot on its last counter, Ancient Tomb, Sol Ring, Forest; Wild Growth
// (Enchant land) + Saproling Migration kicked ({5}{G}) take all seven mana, so the whole-turn prepay taps
// the Woodlot's last counter BEFORE the first cast. The real game resolves Wild Growth onto the Woodlot
// (still on the battlefield -- SBA runs only after a resolution), then the SBA sacrifices the Woodlot and
// Wild Growth goes with it. Sweeping before the first cast made the search's ResolveEnchantTarget move
// Wild Growth onto Ancient Tomb: a phantom {G} every later turn.
namespace
{
GameState BoardFungus236()
{
    EnsureCardsDs();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 3;
    s.game_seed           = 87236;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.players[0].lands_played_this_turn = 1;
    Permanent& wl = PutDs(s, "Hickory Woodlot", 36);
    wl.counters.Add(Counter::Type::Depletion, 1);
    PutDs(s, "Ancient Tomb", 4);
    PutDs(s, "Sol Ring", 46);
    PutDs(s, "Forest", 30);
    HandDs(s, "Wild Growth", 60);
    HandDs(s, "Saproling Migration", 43);
    for (int k = 0; k < 8; ++k) { LibDs(s, "Lightning Bolt", 320 + k); }   // inert filler
    return s;
}

// The plan that casts Wild Growth onto the Woodlot (#36) and Saproling Migration KICKED, no land.
const TurnSolver::Plan* WildGrowthOnWoodlotThenMigration(const std::vector<TurnSolver::Plan>& plans)
{
    for (const TurnSolver::Plan& p : plans)
    {
        if (!p.land_to_play.empty()) { continue; }
        bool wg = false, mig = false, other = false;
        for (const Action& a : p.actions)
        {
            if (a.kind != Action::Kind::CastFromHand) { other = true; continue; }
            if (a.card_name.str() == "Wild Growth" && a.enchant_target == 36) { wg = true; }
            else if (a.card_name.str() == "Saproling Migration" && a.kicked)  { mig = true; }
            else { other = true; }
        }
        if (wg && mig && !other) { return &p; }
    }
    return nullptr;
}

bool InGraveyardDs(const GameState& s, int number)
{
    for (const Card& c : s.players[0].graveyard) { if (c.m_number == number) { return true; } }
    return false;
}

bool AnythingAttachedTo(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.aura_attached_to == number) { return true; } }
    return false;
}
}   // namespace

TEST_CASE("Depletion SBA: a land the whole-turn prepay empties is still the first cast's Aura host (Fungus s87000 gi236 T3), both worlds")
{
    const GameState s = BoardFungus236();
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const TurnSolver::Plan* p = WildGrowthOnWoodlotThenMigration(plans);
    REQUIRE(p != nullptr);

    GameState roll = s;
    TurnSolver::ApplyPlan(roll, *p, true);
    const GameState exec = RunExecutorDs(s, *p);
    for (const GameState* g : { static_cast<const GameState*>(&roll), &exec })
    {
        INFO("world: " << std::string(g == &roll ? "rollout (ApplyPlan)" : "executor (AIEngine::TakeTurn)"));
        CHECK_FALSE(OnBattlefieldDs(*g, 36));     // the Woodlot was emptied and sacrificed...
        CHECK(InGraveyardDs(*g, 36));
        CHECK_FALSE(OnBattlefieldDs(*g, 60));     // ...and Wild Growth, on it, went with it
        CHECK(InGraveyardDs(*g, 60));
        CHECK_FALSE(AnythingAttachedTo(*g, 4));   // never re-homed onto Ancient Tomb
    }

    // The same plan from the board the PREPAY leaves: the Woodlot's last counter already spent into the
    // float ({G}{G}), the land still on the battlefield at 0 counters, no cast resolved yet. Nothing has
    // resolved, so nothing may remove it before Wild Growth picks its host -- in either world.
    GameState pre = s;
    for (Permanent& pm : pre.battlefield)
    {
        if (pm.card.m_number != 36) { continue; }
        pm.tapped = true;
        DecrementDepletionOnTap(pm);              // 1 -> 0: the marker SacrificeDepletedLands cleans up
    }
    pre.floating_mana.green += 2;
    GameState roll2 = pre;
    TurnSolver::ApplyPlan(roll2, *p, true);
    const GameState exec2 = RunExecutorDs(pre, *p);
    for (const GameState* g : { static_cast<const GameState*>(&roll2), &exec2 })
    {
        INFO("pre-emptied board, world: " << std::string(g == &roll2 ? "rollout (ApplyPlan)" : "executor (AIEngine::TakeTurn)"));
        CHECK_FALSE(OnBattlefieldDs(*g, 36));
        CHECK_FALSE(OnBattlefieldDs(*g, 60));     // Wild Growth died with its host...
        CHECK(InGraveyardDs(*g, 60));
        CHECK_FALSE(AnythingAttachedTo(*g, 4));   // ...and was never moved onto Ancient Tomb
    }
}

TEST_CASE("Depletion SBA: nested Brainstorms use the executor's depleted-land census (Niv1060001 T4)")
{
    EnsureCardsDs();
    HumanPlaySuppress autonomous;
    struct Restore { heurarm::Arm old = heurarm::t_arm; ~Restore() { heurarm::t_arm = old; } } restore;
    for (auto flag : { heurarm::MANA_SOLVER_AUGMENT, heurarm::MANA_PLAN_CERT,
                       heurarm::MANA_IDEAL_ORDER, heurarm::MANA_NATIVE_TAIL })
    { heurarm::t_arm[flag] = 1; }
    NivMizzetComboProvider provider;
    const Decklist deck = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(
        "decks/NivMizzetCombo/NivMizzetCombo.cod"));
    GameState s = GoldFishRunner::SetupGame(deck, 1060001, 1060001);
    s.m_provider = &provider;
    s.turn_number = 4;
    s.phase = Phase::PreCombatMain;
    s.players[0].hand.clear();
    s.players[0].library = Library{};
    s.players[0].lands_played_this_turn = 0;
    s.battlefield.clear();
    PutDs(s, "Cascade Bluffs", 3);
    PutDs(s, "Sol Ring", 51);
    PutDs(s, "Sandstone Needle", 46).counters.Add(Counter::Type::Depletion, 1);
    PutDs(s, "Sulfur Falls", 56);
    PutDs(s, "Tandem Lookout", 57);
    PutDs(s, "Generator Servant", 12);
    HandDs(s, "Remand", 42);
    HandDs(s, "Remand", 43);
    HandDs(s, "Preordain", 38);
    HandDs(s, "Tandem Lookout", 58);
    HandDs(s, "Island", 18);
    for (const auto& card : std::vector<std::pair<std::string, int>>{
        { "Brainstorm", 1 }, { "Gitaxian Probe", 16 }, { "Izzet Signet", 24 },
        { "Brainstorm", 2 }, { "Island", 19 }, { "Cascade Bluffs", 4 },
        { "Curiosity", 7 }, { "Niv-Mizzet, the Firemind", 30 },
        { "Gitaxian Probe", 17 }, { "Curiosity", 8 }, { "Spirebluff Canal", 53 } })
    { LibDs(s, card.first, card.second); }
    TurnSolver::Plan plan;
    plan.land_decided = true;
    plan.land_to_play = "Island";
    plan.bp_choice = 0;
    for (const char* name : { "Preordain", "Tandem Lookout" })
    {
        Action a;
        const auto& def = DefDs(name);
        a.kind = Action::Kind::CastFromHand;
        a.card_name = name;
        a.def = &def;
        a.cost = def.card.m_mana_cost;
        a.hand_index = name == std::string("Preordain") ? 2 : 3;
        plan.actions.push_back(a);
    }
    GameState roll = s;
    TurnSolver::ApplyPlanWithRecordsForTest(roll, plan, true);
    const GameState exec = RunExecutorDs(s, plan);
    REQUIRE(OnBattlefieldDs(exec, 24));
    REQUIRE(InGraveyardDs(exec, 38));
    REQUIRE(InGraveyardDs(exec, 2));
    REQUIRE_FALSE(OnBattlefieldDs(exec, 46));
    REQUIRE_FALSE(OnBattlefieldDs(exec, 58));
    CHECK_FALSE(OnBattlefieldDs(roll, 58));
    auto ids = [](const auto& cards)
    { std::vector<int> out; for (const Card& c : cards) { out.push_back(c.m_number); } return out; };
    CHECK(ids(roll.players[0].hand) == ids(exec.players[0].hand));
    CHECK(ids(roll.players[0].library) == ids(exec.players[0].library));
    // The old delayed sweep retains the Needle during the nested put-back and
    // reproduces the phantom second Lookout; this pins the cause, not only the win.
    heurarm::t_arm[heurarm::DEPLETION_SBA] = 0;
    GameState delayed = s;
    TurnSolver::Plan old_plan = plan;
    old_plan.breakpoint_actions.clear();
    TurnSolver::ApplyPlanWithRecordsForTest(delayed, old_plan, true);
    CHECK(OnBattlefieldDs(delayed, 58));
    CHECK(ids(delayed.players[0].library) != ids(exec.players[0].library));
}
