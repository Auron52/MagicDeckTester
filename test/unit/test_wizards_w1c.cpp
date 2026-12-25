// Control decks W1-1 sub-batch C (2026-12-24): bounce + typecycling.
//   * The shared bounce-target helper (SpellEffects.h: BounceScope / BounceTargetLegal / BounceTargetCandidates /
//     BounceTargetIndex / BounceTargetByNumber) -- Sink into Stupor's scope unchanged, Boomerang's any-permanent
//     scope, Step Through's two-creature pair.
//   * Boomerang (bounce_target_permanent): rides Sink's single-target route; own targets are searched variants.
//   * Step Through (bounce_target_creatures 2): one cast variant per identity-folded unordered pair; castable only
//     with two legal targets; a target gone at resolution leaves the other returning.
//   * TYPECYCLING (cycling_search_subtype): Lorien Revealed's Islandcycling (the shared land search) and
//     Wizardcycling (Step Through / Vedalken AEthermage: the shared to-hand tutor). Cycled only as a searched cycle
//     seed, one seed per distinct find, for EVERY deck; the executor (PerformDigFull) and the rollout
//     (cycle_chain_step) resolve the same find; the legacy draw-dig loop never typecycles.
#include <doctest/doctest.h>

#include "mtg_test_seam.h"

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
const char* const kBoomerang = "Boomerang";
const char* const kStep      = "Step Through";
const char* const kVed       = "Vedalken AEthermage";
const char* const kLorien    = "L\xC3\xB3rien Revealed";
const char* const kKarakas   = "Karakas";

const CardDefinition& WDef(const std::string& name)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}
const GenericProvider& WGen()
{
    static const GenericProvider p;
    return p;
}
GameState WBoard()
{
    GameState s;
    s.m_provider          = &WGen();
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    return s;
}
int WPut(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card             = WDef(name).card;
    p.card.m_number    = number;
    p.controller_index = controller;
    p.owner_index      = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
void WHand(GameState& s, const std::string& name, int number)
{
    Card c = WDef(name).card;
    c.m_number = number;
    s.players[0].hand.push_back(c);
}
void WLib(GameState& s, const std::string& name, int number)
{
    Card c = WDef(name).card;
    c.m_number = number;
    s.players[0].library.push_back(c);
}
bool InHand(const GameState& s, int num, int who = 0)
{
    for (const Card& c : s.players[who].hand) { if (c.m_number == num) { return true; } }
    return false;
}
bool InGy(const GameState& s, int num, int who = 0)
{
    for (const Card& c : s.players[who].graveyard) { if (c.m_number == num) { return true; } }
    return false;
}
bool OnBf(const GameState& s, int num)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == num) { return true; } }
    return false;
}
int HandCount(const GameState& s, const std::string& name)
{
    int n = 0;
    for (const Card& c : s.players[0].hand) { if (c.m_name.str() == name) { ++n; } }
    return n;
}
std::vector<Action> CastsOf(const std::vector<Action>& acts, const std::string& name)
{
    std::vector<Action> out;
    for (const Action& a : acts)
    { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == name) { out.push_back(a); } }
    return out;
}
std::vector<Action> SeedsOf(const std::vector<Action>& acts, const std::string& name)
{
    std::vector<Action> out;
    for (const Action& a : acts)
    { if (IsCycleSeed(a) && a.card_name.str() == name) { out.push_back(a); } }
    return out;
}
// One action, and NOTHING after it: every breakpoint the action opens (Boomerang returning a castable creature to hand,
// a cycle's draw, a typecycled find) continues with "cast nothing" (kBpEmptyChoice at every site). An unpinned plan
// (bp_choice -1) takes the greedy continuation there, as a playout does -- it re-casts the bounced AEthermage or plays
// the found Island with the open land drop, which is not what these cases measure.
TurnSolver::Plan OnePlan(const Action& a)
{
    TurnSolver::Plan p;
    p.land_decided = true;
    p.bp_choice    = TurnSolver::kBpEmptyChoice;
    p.bp_all       = true;
    p.actions.push_back(a);
    return p;
}
std::vector<int> LibNums(const GameState& s)
{
    std::vector<int> v;
    for (const Card& c : s.players[0].library) { v.push_back(c.m_number); }
    std::sort(v.begin(), v.end());
    return v;
}
std::vector<int> HandNums(const GameState& s)
{
    std::vector<int> v;
    for (const Card& c : s.players[0].hand) { v.push_back(c.m_number); }
    std::sort(v.begin(), v.end());
    return v;
}
}   // namespace

TEST_CASE("W1-1 C: card data -- Boomerang, Step Through, Vedalken AEthermage, Lorien Revealed, Karakas")
{
    const CardDefinition& b = WDef(kBoomerang);
    CHECK(b.card.m_mana_cost.blue == 2);
    CHECK(b.card.IsInstant());
    CHECK(b.params.bounce_target_permanent);
    CHECK_FALSE(b.params.bounce_opponent_nonland_permanent);
    CHECK(IsSingleTargetBounceSpell(b.params));
    CHECK(BounceScopeOf(b.params) == BounceScope::AnyPermanent);

    const CardDefinition& st = WDef(kStep);
    CHECK(st.card.m_mana_cost.ManaValue() == 5);
    CHECK(st.params.bounce_target_creatures == 2);
    REQUIRE(st.params.cycling_cost.has_value());
    CHECK(st.params.cycling_cost->ManaValue() == 2);
    CHECK(st.params.cycling_search_subtype == "Wizard");
    CHECK_FALSE(st.params.cycling_search_is_land);
    CHECK(IsTypecycler(st));

    const CardDefinition& v = WDef(kVed);
    CHECK(v.card.IsCreature());
    CHECK(v.card.HasKeyword(Keyword::Flash));
    CHECK_FALSE(v.card.HasKeyword(Keyword::Flying));
    CHECK(v.card.m_power == 1);
    CHECK(v.card.m_toughness == 2);
    REQUIRE(v.params.cycling_cost.has_value());
    CHECK(v.params.cycling_cost->ManaValue() == 3);
    CHECK(v.params.cycling_search_subtype == "Wizard");
    CHECK(CardDatabase::Instance().CanonicalName("Vedalken Aethermage") == kVed);   // the Scryfall spelling

    const CardDefinition& l = WDef(kLorien);
    CHECK(l.tmpl == CardTemplate::DrawSpell);
    CHECK(l.params.draw == 3);
    REQUIRE(l.params.cycling_cost.has_value());
    CHECK(l.params.cycling_cost->ManaValue() == 1);
    CHECK(l.params.cycling_search_subtype == "Island");
    CHECK(l.params.cycling_search_is_land);

    const CardDefinition& k = WDef(kKarakas);
    CHECK(k.card.IsLand());
    CHECK(k.card.HasSupertype(Supertype::Legendary));
}

TEST_CASE("W1-1 C: the shared bounce-target rule -- Sink's scope unchanged, Boomerang's any permanent, legends")
{
    GameState s = WBoard();
    const int own_land = WPut(s, "Island", 10);
    const int own_cre  = WPut(s, kVed, 11);
    const int opp_land = WPut(s, "Island", 20, 1);
    const int opp_cre  = WPut(s, kVed, 21, 1);
    const Permanent& ol = s.battlefield[static_cast<std::size_t>(own_land)];
    const Permanent& oc = s.battlefield[static_cast<std::size_t>(own_cre)];
    const Permanent& pl = s.battlefield[static_cast<std::size_t>(opp_land)];
    const Permanent& pc = s.battlefield[static_cast<std::size_t>(opp_cre)];
    // Sink into Stupor: the opposing nonland permanent only (the historical OpponentNonlandTargetIndex rule).
    CHECK_FALSE(BounceTargetLegal(s, 0, ol, BounceScope::OpponentNonland));
    CHECK_FALSE(BounceTargetLegal(s, 0, oc, BounceScope::OpponentNonland));
    CHECK_FALSE(BounceTargetLegal(s, 0, pl, BounceScope::OpponentNonland));
    CHECK(BounceTargetLegal(s, 0, pc, BounceScope::OpponentNonland));
    CHECK(BounceTargetIndex(s, 0, 0, BounceScope::OpponentNonland) == OpponentNonlandTargetIndex(s, 0, 0));
    // Boomerang: every permanent, both sides, lands included.
    CHECK(BounceTargetCandidates(s, 0, BounceScope::AnyPermanent).size() == 4);
    // Step Through: creatures only.
    CHECK(BounceTargetCandidates(s, 0, BounceScope::AnyCreature).size() == 2);
    // Karakas' scope: legendary creatures only (none here).
    CHECK(BounceTargetCandidates(s, 0, BounceScope::LegendaryCreature).empty());
    // By number: a gone target is not legal any more (CR 608.2b).
    CHECK(BounceTargetIndex(s, 0, 999, BounceScope::AnyPermanent) == -1);
    CHECK(BounceTargetByNumber(s, 0, 20, BounceScope::AnyPermanent, std::string()));
    CHECK(InHand(s, 20, 1));
    CHECK_FALSE(OnBf(s, 20));
}

TEST_CASE("W1-1 C: Boomerang offers each OWN target as a searched cast variant (Sink still offers none)")
{
    GameState s = WBoard();
    for (int i = 0; i < 4; ++i) { WPut(s, "Island", 100 + i); }
    WPut(s, kVed, 11);
    WHand(s, kBoomerang, 50);
    const std::vector<Action> acts = TurnSolver::CollectActionsForTest(s, /*is_pre_combat=*/true);
    const std::vector<Action> bv = CastsOf(acts, kBoomerang);
    // Two identity classes: an untapped Island (the four fold) and the AEthermage.
    REQUIRE(bv.size() == 2);
    std::vector<int> tgts;
    for (const Action& a : bv) { tgts.push_back(a.enchant_target); }
    CHECK(std::find(tgts.begin(), tgts.end(), 11) != tgts.end());
    CHECK(std::find_if(tgts.begin(), tgts.end(), [](int t) { return t >= 100 && t < 104; }) != tgts.end());

    // Byte-identity guard: Sink into Stupor (opponent nonland only) has no target on this board.
    GameState k = WBoard();
    for (int i = 0; i < 4; ++i) { WPut(k, "Island", 100 + i); }
    WPut(k, kVed, 11);
    WHand(k, "Sink into Stupor", 50);
    CHECK(CastsOf(TurnSolver::CollectActionsForTest(k, true), "Sink into Stupor").empty());
}

TEST_CASE("W1-1 C: Boomerang resolves identically in the rollout and the executor")
{
    // Rollout: the plan's pinned target (our AEthermage) returns to hand; Boomerang to the graveyard.
    GameState ro = WBoard();
    for (int i = 0; i < 4; ++i) { WPut(ro, "Island", 100 + i); }
    WPut(ro, kVed, 11);
    WHand(ro, kBoomerang, 50);
    Action cast;
    for (const Action& a : CastsOf(TurnSolver::CollectActionsForTest(ro, true), kBoomerang))
    { if (a.enchant_target == 11) { cast = a; } }
    REQUIRE(cast.enchant_target == 11);
    TurnSolver::ApplyPlan(ro, OnePlan(cast), /*is_pre_combat=*/true);
    CHECK(InHand(ro, 11));
    CHECK_FALSE(OnBf(ro, 11));
    CHECK(InGy(ro, 50));

    // Executor resolution (EffectHandler::ResolveRemoval) of the same target.
    GameState ex = WBoard();
    const int bi = WPut(ex, kVed, 11);
    StackEntry e;
    e.type             = StackEntry::EntryType::Spell;
    e.source           = WDef(kBoomerang).card;
    e.source.m_number  = 50;
    e.controller_index = 0;
    e.enchant_target   = 11;
    Target t;
    t.type            = Target::Type::Permanent;
    t.permanent_index = bi;
    e.targets.push_back(t);
    EffectHandler::Resolve(ex, e, WDef(kBoomerang));
    CHECK(InHand(ex, 11));
    CHECK_FALSE(OnBf(ex, 11));
}

TEST_CASE("W1-1 C: Step Through -- two legal targets required; one variant per folded pair; per-target re-check")
{
    GameState one = WBoard();
    for (int i = 0; i < 5; ++i) { WPut(one, "Island", 100 + i); }
    WPut(one, kVed, 11);
    WHand(one, kStep, 50);
    CHECK(CastsOf(TurnSolver::CollectActionsForTest(one, true), kStep).empty());   // one creature: not castable

    GameState s = WBoard();
    for (int i = 0; i < 5; ++i) { WPut(s, "Island", 100 + i); }
    WPut(s, kVed, 11);
    WPut(s, kVed, 12);   // identical to 11: one class with two members
    WPut(s, "Dauntless Bodyguard", 13);
    WHand(s, kStep, 50);
    const std::vector<Action> sv = CastsOf(TurnSolver::CollectActionsForTest(s, true), kStep);
    // Classes {AEthermage x2, Bodyguard}: pairs {A,A} and {A,B} -- two variants.
    REQUIRE(sv.size() == 2);
    for (const Action& a : sv)
    {
        CHECK(a.enchant_target > 0);
        CHECK(BounceTargetPairSecond(a.tutor_target.str()) > 0);
        CHECK(a.enchant_target != BounceTargetPairSecond(a.tutor_target.str()));
    }
    // Rollout: the {A, Bodyguard} pair returns both.
    Action pair;
    for (const Action& a : sv) { if (BounceTargetPairSecond(a.tutor_target.str()) == 13) { pair = a; } }
    REQUIRE(pair.enchant_target == 11);
    GameState ro = s;
    TurnSolver::ApplyPlan(ro, OnePlan(pair), true);
    CHECK(InHand(ro, 11));
    CHECK(InHand(ro, 13));
    CHECK(OnBf(ro, 12));

    // A target gone at resolution: the other still returns.
    GameState g = WBoard();
    WPut(g, kVed, 11);
    WPut(g, "Dauntless Bodyguard", 13);
    g.battlefield.erase(g.battlefield.begin());   // 11 left before resolution
    ResolveBounceTargetCreatures(g, 0, WDef(kStep), 11, BounceTargetPairEncode(13));
    CHECK(InHand(g, 13));
    CHECK_FALSE(InHand(g, 11));
}

TEST_CASE("W1-1 C: Islandcycling -- one searched seed per Island class, no draw, executor == rollout")
{
    auto board = []() {
        GameState s = WBoard();
        WPut(s, "Island", 100);
        WPut(s, "Island", 101);
        WHand(s, kLorien, 50);
        WLib(s, "Island", 200);
        WLib(s, "Island", 201);
        WLib(s, "Steam Vents", 202);
        WLib(s, kVed, 203);
        return s;
    };
    GameState s = board();
    // The legacy draw-dig loop never typecycles.
    CHECK_FALSE(HasAnyDigSource(s));
    ManaPool pool = AvailableManaPool(s);
    bool is_sac = false;
    CHECK(SelectDigSource(s, pool, is_sac).empty());
    // The seeds: Generic provider (no searched cycles of its own) still gets the typecycler's seeds.
    const std::vector<Action> seeds = SeedsOf(TurnSolver::CollectActionsForTest(s, true), kLorien);
    REQUIRE(seeds.size() == 2);
    std::vector<std::string> finds;
    for (const Action& a : seeds) { finds.push_back(a.tutor_target.str()); }
    CHECK(std::find(finds.begin(), finds.end(), "Island") != finds.end());
    CHECK(std::find(finds.begin(), finds.end(), "Steam Vents") != finds.end());

    for (const Action& sd : seeds)
    {
        const std::string want = sd.tutor_target.str();
        GameState ro = board();
        TurnSolver::ApplyPlan(ro, OnePlan(sd), true);
        GameState ex = board();
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        const AIEngine::DigOutcome o = MtgTestSeam::PerformDigFull(eng, ex, kLorien, false, -1, kCycFcDefault,
                                                                    [](GameState&) {}, want);
        CHECK(o == AIEngine::DigOutcome::Replaced);
        for (GameState* g : { &ro, &ex })
        {
            CHECK(InGy(*g, 50));                          // discarded (the cost)
            CHECK(HandCount(*g, want) == 1);              // the find, to hand
            CHECK(g->players[0].cards_drawn_this_turn == 0);   // no draw
            CHECK(g->players[0].library.size() == 3);
        }
        CHECK(HandNums(ro) == HandNums(ex));
        CHECK(LibNums(ro) == LibNums(ex));
    }
}

TEST_CASE("W1-1 C: Wizardcycling -- the Wizard find is searched; fail to find still cycles")
{
    GameState s = WBoard();
    for (int i = 0; i < 3; ++i) { WPut(s, "Island", 100 + i); }
    WHand(s, kStep, 50);
    WLib(s, kVed, 200);
    WLib(s, kVed, 201);
    WLib(s, "Island", 202);
    const std::vector<Action> seeds = SeedsOf(TurnSolver::CollectActionsForTest(s, true), kStep);
    REQUIRE(seeds.size() == 1);   // one distinct Wizard name (the copies fold)
    CHECK(seeds[0].tutor_target.str() == kVed);
    GameState ro = s;
    TurnSolver::ApplyPlan(ro, OnePlan(seeds[0]), true);
    CHECK(InGy(ro, 50));
    CHECK(HandCount(ro, kVed) == 1);
    CHECK(ro.players[0].cards_drawn_this_turn == 0);

    // No Wizard in the library: one seed with no find; the cycle still happens (cost, discard), nothing drawn.
    GameState n = WBoard();
    for (int i = 0; i < 3; ++i) { WPut(n, "Island", 100 + i); }
    WHand(n, kStep, 50);
    WLib(n, "Island", 202);
    const std::vector<Action> ns = SeedsOf(TurnSolver::CollectActionsForTest(n, true), kStep);
    REQUIRE(ns.size() == 1);
    CHECK(ns[0].tutor_target.str().empty());
    TurnSolver::ApplyPlan(n, OnePlan(ns[0]), true);
    CHECK(InGy(n, 50));
    CHECK(n.players[0].hand.empty());
    CHECK(n.players[0].library.size() == 1);
}

// MTG_HAND_CYCLE_SEARCH's unit-test override (TurnSolver.cpp; >= 0 wins over the env). 0 = pre-E7, 1 = E7 ungated,
// 2 = E7 restricted by the provider's dig gate (the default).
extern int g_hand_cycle_mode_test;
namespace {
struct HandCycleModeScope
{
    int saved;
    explicit HandCycleModeScope(int m) : saved(g_hand_cycle_mode_test) { g_hand_cycle_mode_test = m; }
    ~HandCycleModeScope() { g_hand_cycle_mode_test = saved; }
};
}   // namespace

TEST_CASE("W1-1 E7: hand cycling is a searched seed for every deck; the in-window legacy loop no longer hand-cycles")
{
    const HandCycleModeScope mode(1);   // E7 as written (ungated); the gated default is the next case
    // A deck whose provider does not name its cyclers (GenericProvider): before E7 it had NO autonomous seed and
    // its in-window plans hand-cycled through the legacy gate + SelectDigSource pick.
    auto board = []() {
        GameState s = WBoard();
        for (int i = 0; i < 3; ++i) { WPut(s, "Island", 100 + i); }
        WHand(s, "Lonely Sandbar", 50);
        for (int i = 0; i < 4; ++i) { WLib(s, "Island", 200 + i); }
        return s;
    };
    GameState s = board();
    const std::vector<Action> seeds = SeedsOf(TurnSolver::CollectActionsForTest(s, true), "Lonely Sandbar");
    REQUIRE(seeds.size() == 1);
    CHECK(seeds[0].tutor_target.str().empty());
    // The seed cycles it (rollout): discarded, one card drawn.
    GameState c = board();
    TurnSolver::ApplyPlan(c, OnePlan(seeds[0]), true);
    CHECK(InGy(c, 50));
    CHECK(c.players[0].hand.size() == 1);

    // An in-window plan WITHOUT the seed never hand-cycles, even on the dig-while-affordable axis.
    TurnSolver::Plan p;
    p.land_decided = true;
    p.dig_choice   = 1;
    GameState a = board();
    TurnSolver::ApplyPlan(a, p, true);
    CHECK(InHand(a, 50));
    CHECK(a.players[0].library.size() == 4);

    // Beyond the horizon (the permitted playout policy) the legacy loop still cycles.
    p.horizon_leaf = true;
    GameState b = board();
    TurnSolver::ApplyPlan(b, p, true);
    CHECK(InGy(b, 50));
}

TEST_CASE("W1-1 E7(b): the provider's dig gate restricts the searched seed (default mode 2); mode 0 is the legacy loop")
{
    // GenericProvider's empty-of-gas gate (USER 2026-09-29): with the drop made, a lone land cycler is the LAST land in
    // hand and the gate refuses; a second land in hand lets it pass. Either way the seed is enumerated (the search picks
    // WHICH), and the gate -- read at the seed's apply position -- decides WHETHER.
    auto board = [](bool spare_land) {
        GameState s = WBoard();
        for (int i = 0; i < 3; ++i) { WPut(s, "Island", 100 + i); }
        s.players[0].lands_played_this_turn = 1;
        WHand(s, "Lonely Sandbar", 50);
        if (spare_land) { WHand(s, "Island", 51); }
        for (int i = 0; i < 4; ++i) { WLib(s, "Island", 200 + i); }
        return s;
    };
    {
        const HandCycleModeScope mode(2);
        GameState r = board(false);
        REQUIRE_FALSE(r.m_provider->ShouldConsiderDig(r));
        const std::vector<Action> seeds = SeedsOf(TurnSolver::CollectActionsForTest(r, true), "Lonely Sandbar");
        REQUIRE(seeds.size() == 1);
        TurnSolver::ApplyPlan(r, OnePlan(seeds[0]), true);
        CHECK(InHand(r, 50));                                  // the gate refused: nothing cycled
        CHECK(r.players[0].library.size() == 4);
        GameState g = board(true);
        REQUIRE(g.m_provider->ShouldConsiderDig(g));
        const std::vector<Action> seeds2 = SeedsOf(TurnSolver::CollectActionsForTest(g, true), "Lonely Sandbar");
        REQUIRE(seeds2.size() == 1);
        TurnSolver::ApplyPlan(g, OnePlan(seeds2[0]), true);
        CHECK(InGy(g, 50));                                    // the gate admits: the searched seed cycles
        CHECK(g.players[0].library.size() == 3);
    }
    {   // Mode 1 (E7 ungated): the same refused board cycles.
        const HandCycleModeScope mode(1);
        GameState r = board(false);
        const std::vector<Action> seeds = SeedsOf(TurnSolver::CollectActionsForTest(r, true), "Lonely Sandbar");
        REQUIRE(seeds.size() == 1);
        TurnSolver::ApplyPlan(r, OnePlan(seeds[0]), true);
        CHECK(InGy(r, 50));
    }
    {   // Mode 0 (pre-E7): no plain-cycling seed; an in-window dig-while-affordable plan hand-cycles via the legacy loop.
        const HandCycleModeScope mode(0);
        GameState g = board(true);
        CHECK(SeedsOf(TurnSolver::CollectActionsForTest(g, true), "Lonely Sandbar").empty());
        TurnSolver::Plan p;
        p.land_decided = true;
        p.dig_choice   = 1;
        TurnSolver::ApplyPlan(g, p, true);
        CHECK(InGy(g, 50));
    }
}

// THE INSTANCE-FAN PRICE (TurnSolver.cpp AppendRaggaInstanceVariants; 2026-12-25, the seat-B Wizards vs Stompy duel
// blowup). Raggadragga / Hullbreaker / Aether Channeler per-instance target digits: one list's clones past the free
// allowance (4,096) are priced one decision unit each and admitted while the budget lasts; no budget = every tuple.
std::size_t RaggaInstanceFanForTest(const GameState& state, long long w, int instances, std::size_t prefill,
                                    SearchBudget* budget);   // TurnSolver.cpp

TEST_CASE("W1-1 instance fan: past the free allowance clones are priced; unlimited emits every tuple")
{
    const GameState s = WBoard();
    // Two instances over width 9: every tuple but the base plan's (all zero) -- 80 clones.
    CHECK(RaggaInstanceFanForTest(s, 9, 2, 0, nullptr) == 80);
    // Under the allowance the budget is never read, even a spent one: byte-identical to before.
    SearchBudget spent(1);
    spent.Consume(5);
    CHECK(RaggaInstanceFanForTest(s, 9, 2, 0, &spent) == 80);
    // Past it: no budget / an Unlimited one -> all of them (the price is never read: completeness at unlimited).
    CHECK(RaggaInstanceFanForTest(s, 9, 2, 4096, nullptr) == 80);
    SearchBudget unlimited;
    CHECK(RaggaInstanceFanForTest(s, 9, 2, 4096, &unlimited) == 80);
    // ...a large budget admits all, one unit each (monotone in budget)...
    SearchBudget big(1LL << 40);
    CHECK(RaggaInstanceFanForTest(s, 9, 2, 4096, &big) == 80);
    CHECK(big.Used() == 80);
    // ...a small one admits what it can pay for, a spent one none.
    SearchBudget ten(10);
    CHECK(RaggaInstanceFanForTest(s, 9, 2, 4096, &ten) == 10);
    CHECK(RaggaInstanceFanForTest(s, 9, 2, 4096, &spent) == 0);
}
