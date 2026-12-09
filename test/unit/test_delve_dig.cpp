// Unit tests for DELVE (CR 702.66) and Dig Through Time's look-7-take-2 (Donate, 2026-12-09):
//   Treasure Cruise {7}{U} Sorcery -- "Delve. Draw three cards."
//   Dig Through Time {6}{U}{U} Instant -- "Delve. Look at the top seven cards of your library. Put two of them into
//   your hand and the rest on the bottom of your library in any order."
// Covered:
//   * the card data (delve, MV 8 unchanged, the look/take params);
//   * the cost: EffectiveSpellCost prices the MAX delve (nontoken graveyard cards only, generic only, never a pip);
//     DelveMaxExile / DelveExileCount / DelveAddBack;
//   * PayDelve: oldest nontoken cards to exile, tokens never, the descend snapshot shifted;
//   * the searched count: the delve post-pass offers the max plus every smaller payable count, and the rollout
//     (ApplyPlan) and the executor (AIEngine) realise each variant identically (cards exiled, mana left, hand);
//   * the same-turn credit: "Ponder, then Cruise" is one plan when only Ponder's graveyard card makes it payable;
//   * the state keys: the nontoken graveyard COUNT is folded into dominance::Build and BuildSimKey under
//     GyR_GraveyardSize, which DeckGraveyardReaders stamps exactly for a delve deck;
//   * Dig Through Time: the shared resolver (pin -> pair; human default), every distinct class pair reached
//     exactly once by the plan fan, rollout == executor.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/Dominance.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>


namespace
{
const CardDefinition& DvDef(const std::string& name)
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
// Card numbers stay BELOW GameState::kFirstTokenNumber (1000): at or above it a card is a token, and tokens never delve.
int g_ndv = 100;
Card DvCard(const std::string& name)
{
    if (g_ndv >= 990) { g_ndv = 100; }   // every board here holds well under 100 cards
    Card c = DvDef(name).card;
    c.m_number = g_ndv++;
    return c;
}
void DvPut(GameState& s, const std::string& name)
{
    Permanent p;
    p.card = DvCard(name);
    p.controller_index = 0;
    p.owner_index = 0;
    s.battlefield.push_back(p);
}
// `islands` untapped Islands, the land drop used, `gy` nontoken graveyard cards (Gitaxian Probe), a library of
// `lib` (Island filler under the given top).
GameState DvBoard(int islands, int gy, const std::vector<std::string>& hand,
                  const std::vector<std::string>& top = {}, int filler = 12)
{
    DvDef("Island");
    g_ndv = 100;   // fresh numbers per board
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 5;
    s.phase = Phase::PreCombatMain;
    s.game_seed = 9191;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < islands; ++k) { DvPut(s, "Island"); }
    for (int k = 0; k < gy; ++k) { s.players[0].graveyard.push_back(DvCard("Gitaxian Probe")); }
    for (const std::string& n : hand) { s.players[0].hand.push_back(DvCard(n)); }
    for (const std::string& n : top) { s.players[0].library.push_back(DvCard(n)); }
    for (int k = 0; k < filler; ++k) { s.players[0].library.push_back(DvCard("Island")); }
    return s;
}
void DvResolveStack(GameState& st)
{
    while (!st.stack.empty())
    {
        const StackEntry e = st.stack.back();
        st.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
    }
}
GameState DvExec(const GameState& s, const TurnSolver::Plan& plan)
{
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, plan, true);
    GameState exec = s;
    eng.TakeTurn(exec, true, DvResolveStack);
    return exec;
}
std::vector<int> Nums(const std::vector<Card>& v)
{
    std::vector<int> o;
    for (const Card& c : v) { o.push_back(c.m_number); }
    std::sort(o.begin(), o.end());
    return o;
}
std::vector<int> HandNums(const GameState& s) { return Nums(s.players[0].hand); }
int Untapped(const GameState& s)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.card.IsLand() && !p.tapped) { ++n; } }
    return n;
}
const Action* SoleCast(const TurnSolver::Plan& p, const std::string& name)
{
    if (p.actions.size() != 1 || !p.land_to_play.empty()) { return nullptr; }
    const Action& a = p.actions[0];
    return (a.kind == Action::Kind::CastFromHand && a.card_name.str() == name) ? &a : nullptr;
}
}   // namespace

TEST_CASE("Delve: card data -- Treasure Cruise and Dig Through Time carry delve, MV stays 8")
{
    const CardDefinition& tc = DvDef("Treasure Cruise");
    CHECK(tc.params.delve);
    CHECK(tc.params.draw == 3);
    CHECK(tc.card.m_mana_cost.ManaValue() == 8);
    const CardDefinition& dt = DvDef("Dig Through Time");
    CHECK(dt.params.delve);
    CHECK(dt.params.dig_look == 7);
    CHECK(dt.params.dig_take == 2);
    CHECK(dt.card.m_mana_cost.ManaValue() == 8);
    CHECK(dt.card.IsInstant());
    CHECK(CostFallsAsCreaturesEnter(tc.params));   // the shared "cost falls within the turn" predicate
    CHECK_FALSE(DvDef("Ponder").params.delve);
}

TEST_CASE("Delve: EffectiveSpellCost prices the max delve -- nontoken cards, generic only, never a pip")
{
    const CardDefinition& tc = DvDef("Treasure Cruise");
    const CardDefinition& dt = DvDef("Dig Through Time");
    GameState s = DvBoard(0, 5, {});
    // A token-numbered card in the graveyard vector never pays.
    Card tok = DvCard("Gitaxian Probe");
    tok.m_number = GameState::kFirstTokenNumber + 7;
    s.players[0].graveyard.push_back(tok);
    CHECK(DelveEligible(s, 0) == 5);
    ManaCost c = EffectiveSpellCost(tc, s);
    CHECK(c.generic == 2);
    CHECK(c.blue == 1);
    CHECK(DelveMaxExile(tc, s) == 5);
    CHECK(DelveExileCount(tc, s, -1) == 5);
    CHECK(DelveExileCount(tc, s, 3) == 3);
    CHECK(DelveExileCount(tc, s, 9) == 5);   // a stale pin clamps to the live max
    CHECK(DelveAddBack(tc, s, 3) == 2);
    CHECK(DelveAddBack(tc, s, -1) == 0);
    // Ten cards: Cruise's {7} is the cap; Dig's {U}{U} is never paid by delve.
    GameState t = DvBoard(0, 10, {});
    CHECK(EffectiveSpellCost(tc, t).generic == 0);
    CHECK(EffectiveSpellCost(tc, t).blue == 1);
    CHECK(DelveMaxExile(tc, t) == 7);
    const ManaCost d = EffectiveSpellCost(dt, t);
    CHECK(d.generic == 0);
    CHECK(d.blue == 2);
    CHECK(DelveMaxExile(dt, t) == 6);
    // A non-delve card is untouched.
    CHECK(EffectiveSpellCost(DvDef("Ponder"), t).ManaValue() == 1);
    CHECK(DelveMaxExile(DvDef("Ponder"), t) == 0);
}

TEST_CASE("Delve: PayDelve exiles the oldest nontoken cards and shifts the descend snapshot")
{
    const CardDefinition& tc = DvDef("Treasure Cruise");
    GameState s = DvBoard(0, 0, {});
    Player& pl = s.players[0];
    pl.graveyard.push_back(DvCard("Island"));           // oldest
    Card tok = DvCard("Gitaxian Probe");
    tok.m_number = GameState::kFirstTokenNumber + 3;    // a token: skipped
    pl.graveyard.push_back(tok);
    pl.graveyard.push_back(DvCard("Ponder"));
    pl.graveyard.push_back(DvCard("Brainstorm"));       // arrived this turn
    pl.gy_size_at_turn_start = 3;
    CHECK(PayDelve(s, 0, tc, 2) == 2);
    REQUIRE(pl.graveyard.size() == 2u);
    CHECK(pl.graveyard[0].m_number == tok.m_number);
    CHECK(pl.graveyard[1].m_name.str() == "Brainstorm");
    REQUIRE(s.exile.size() == 2u);
    CHECK(s.exile[0].m_name.str() == "Island");
    CHECK(s.exile[1].m_name.str() == "Ponder");
    CHECK(pl.gy_size_at_turn_start == 1);                // [tok] still before the snapshot; Brainstorm after
    // k beyond the eligible count exiles what there is; a non-delve card exiles nothing.
    CHECK(PayDelve(s, 0, tc, 9) == 1);
    CHECK(PayDelve(s, 0, DvDef("Ponder"), 3) == 0);
}

TEST_CASE("Delve: the count is searched, and rollout == executor for every variant")
{
    // Four Islands, five graveyard cards, Cruise in hand: max delve {2}{U} (3 mana), delve 4 {3}{U} (4 mana),
    // delve 3 {4}{U} -- unpayable. A second delve card in the library keeps the max fold off (and the scenario
    // harness's unstamped readers keep it off anyway).
    GameState s = DvBoard(4, 5, { "Treasure Cruise" }, { "Dig Through Time" });
    std::map<int, const TurnSolver::Plan*> by_k;
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    for (const TurnSolver::Plan& p : plans)
    {
        const Action* a = SoleCast(p, "Treasure Cruise");
        if (a != nullptr) { by_k[a->delve_exile] = &p; }
    }
    REQUIRE(by_k.count(-1) == 1);
    REQUIRE(by_k.count(4) == 1);
    CHECK(by_k.count(3) == 0);   // unaffordable: dies at the subset payability check
    for (const auto& [k, p] : by_k)
    {
        INFO("delve_exile=" << k);
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, *p, true);
        GameState exec = DvExec(s, *p);
        const int want_exiled = k < 0 ? 5 : k;
        CHECK(roll.exile.size() == static_cast<std::size_t>(want_exiled));
        CHECK(exec.exile.size() == static_cast<std::size_t>(want_exiled));
        CHECK(Nums(roll.exile) == Nums(exec.exile));
        CHECK(Nums(roll.players[0].graveyard) == Nums(exec.players[0].graveyard));
        CHECK(HandNums(roll) == HandNums(exec));
        CHECK(roll.players[0].hand.size() == 3u);   // drew three
        CHECK(Untapped(roll) == 4 - (8 - want_exiled));
        CHECK(Untapped(exec) == Untapped(roll));
    }
}

TEST_CASE("Delve: the same-turn credit makes 'Ponder, then Cruise' one plan")
{
    // Three Islands, five graveyard cards: Cruise alone is {2}{U}; Ponder + Cruise is {U} + {2}{U} = 4 > 3 on the
    // standing graveyard, but Ponder's card lands in the graveyard first, so Cruise costs {1}{U}: 3 in all.
    GameState s = DvBoard(3, 5, { "Ponder", "Treasure Cruise" });
    bool found = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        bool ponder = false, cruise = false;
        for (const Action& a : p.actions)
        {
            if (a.kind != Action::Kind::CastFromHand) { continue; }
            if (a.card_name.str() == "Ponder") { ponder = true; }
            if (a.card_name.str() == "Treasure Cruise" && a.delve_exile < 0) { cruise = true; }
        }
        if (!ponder || !cruise) { continue; }
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, p, true);
        bool cast = false;
        for (const Card& c : roll.players[0].graveyard) { if (c.m_name.str() == "Treasure Cruise") { cast = true; } }
        CHECK(cast);
        CHECK(roll.exile.size() == 6u);   // the five Probes and Ponder
        found = true;
        break;
    }
    CHECK(found);
}

TEST_CASE("Delve: the nontoken graveyard count is folded into both state keys under GyR_GraveyardSize")
{
    Decklist with_card;
    with_card.mainboard.push_back(DvDef("Treasure Cruise").card);
    with_card.mainboard.push_back(DvDef("Island").card);
    CHECK((GoldFishRunner::DeckGraveyardReaders(with_card) & GyR_GraveyardSize) != 0);
    Decklist without;
    without.mainboard.push_back(DvDef("Ponder").card);
    without.mainboard.push_back(DvDef("Island").card);
    CHECK((GoldFishRunner::DeckGraveyardReaders(without) & GyR_GraveyardSize) == 0);

    auto build = [](int gy, std::uint32_t readers)
    {
        GameState s = DvBoard(2, gy, { "Treasure Cruise" });
        s.step = Step::Untap;
        s.deck_gy_readers = readers;
        return s;
    };
    const dominance::DomSnap a = dominance::Build(build(3, GyR_GraveyardSize), DefaultProvider());
    const dominance::DomSnap b = dominance::Build(build(4, GyR_GraveyardSize), DefaultProvider());
    REQUIRE(a.comparable);
    REQUIRE(b.comparable);
    CHECK(a.exact != b.exact);
    CHECK(dominance::Build(build(3, GyR_None), DefaultProvider()).exact
          == dominance::Build(build(4, GyR_None), DefaultProvider()).exact);
    CHECK(TurnSolver::SimKeyDigestForTest(build(3, GyR_GraveyardSize))
          != TurnSolver::SimKeyDigestForTest(build(4, GyR_GraveyardSize)));
    CHECK(TurnSolver::SimKeyDigestForTest(build(3, GyR_None))
          == TurnSolver::SimKeyDigestForTest(build(4, GyR_None)));
}

TEST_CASE("Dig Through Time: the resolver takes the pinned class pair, the rest to the bottom in look order")
{
    const CardDefinition& dt = DvDef("Dig Through Time");
    // Top seven: Ponder, Brainstorm, Island, Island, Preordain, Swamp, Thoughtseize -> 6 classes, Island doubled:
    // C(6,2) + 1 = 16 distinct takes.
    const std::vector<std::string> top = { "Ponder", "Brainstorm", "Island", "Island", "Preordain", "Swamp",
                                           "Thoughtseize" };
    GameState s = DvBoard(0, 0, {}, top, 5);
    CHECK(LookTakeCandidateCount(s, 0, dt.params) == 16);
    std::vector<Card> looked(s.players[0].library.begin(), s.players[0].library.begin() + 7);
    CHECK(LookTakeCandidates(s, looked, 2).size() == 16u);

    std::set<std::vector<std::string>> takes;
    for (int k = 0; k < 18; ++k)   // 16, 17: stale ranks clamp onto the last candidate
    {
        GameState t = s;
        {
            ScriptedLookTake pin(k);
            ScriptedPutBack other(3);   // Brainstorm's pin is NOT this resolution's: left untouched
            ResolveLookTakeN(t, 0, dt);
            CHECK(g_scripted_looktake_choice == -1);
            CHECK(g_scripted_putback_choice == 3);
        }
        REQUIRE(t.players[0].hand.size() == 2u);
        REQUIRE(t.players[0].library.size() == 10u);
        std::vector<std::string> h = { t.players[0].hand[0].m_name.str(), t.players[0].hand[1].m_name.str() };
        std::sort(h.begin(), h.end());
        takes.insert(h);
        // The five filler Islands are still on top, the five not taken below them in look order.
        CHECK(t.players[0].library[0].m_number == s.players[0].library[7].m_number);
        std::vector<int> bottom, want;
        for (std::size_t i = 5; i < 10; ++i) { bottom.push_back(t.players[0].library[i].m_number); }
        for (std::size_t i = 0; i < 7; ++i)
        {
            const int n = s.players[0].library[i].m_number;
            if (n != t.players[0].hand[0].m_number && n != t.players[0].hand[1].m_number) { want.push_back(n); }
        }
        CHECK(bottom == want);
    }
    CHECK(takes.size() == 16u);
    // Fewer cards than the look: take what there is (two of three).
    GameState small = DvBoard(0, 0, {}, { "Ponder", "Swamp", "Island" }, 0);
    ResolveLookTakeN(small, 0, dt);
    CHECK(small.players[0].hand.size() == 2u);
    CHECK(small.players[0].library.size() == 1u);
}

TEST_CASE("Dig Through Time: the plan fan reaches every distinct take exactly once, rollout == executor")
{
    // Eight Islands and nine graveyard cards: Dig costs {U}{U} at max delve (the {6} fully delved).
    const std::vector<std::string> top = { "Ponder", "Brainstorm", "Island", "Island", "Preordain", "Swamp",
                                           "Thoughtseize" };
    GameState s = DvBoard(2, 9, { "Dig Through Time" }, top, 6);
    std::vector<const TurnSolver::Plan*> digs;
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    for (const TurnSolver::Plan& p : plans)
    {
        const Action* a = SoleCast(p, "Dig Through Time");
        if (a != nullptr && a->delve_exile < 0) { digs.push_back(&p); }
    }
    REQUIRE(digs.size() >= 16u);
    std::set<std::vector<std::string>> outcomes;
    for (const TurnSolver::Plan* p : digs)
    {
        INFO("looktake_choice=" << p->looktake_choice);
        CHECK(p->putback_choice == -1);
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, *p, true);
        GameState exec = DvExec(s, *p);
        CHECK(HandNums(roll) == HandNums(exec));
        CHECK(Nums(roll.exile) == Nums(exec.exile));
        std::vector<int> lr, le;
        for (std::size_t i = 0; i < roll.players[0].library.size(); ++i) { lr.push_back(roll.players[0].library[i].m_number); }
        for (std::size_t i = 0; i < exec.players[0].library.size(); ++i) { le.push_back(exec.players[0].library[i].m_number); }
        CHECK(lr == le);
        std::vector<std::string> h;
        for (const Card& c : roll.players[0].hand) { h.push_back(c.m_name.str()); }
        std::sort(h.begin(), h.end());
        outcomes.insert(h);
    }
    CHECK(outcomes.size() == 16u);
}

TEST_CASE("Dig Through Time: its take is its OWN axis -- a plan casting Brainstorm and Dig searches both picks")
{
    // Three Islands and nine graveyard cards: Brainstorm {U} + Dig {U}{U} (max delve). The take used to ride the
    // put-back pin, so in a plan casting both only the first-listed card's pick was fanned and the other took the
    // provider default (a greedy pick inside the search window). Now the same base plan gets BOTH fans, each on its
    // own pin (the resolver case above: Dig consumes only its pin, Brainstorm's stays for Brainstorm). Here Dig is
    // ordered after Brainstorm (delve after its feeders), so in both worlds Brainstorm's draw breakpoint re-decides
    // the rest of the turn and that continuation fans its own take; the outer take pin binds when no breakpoint
    // intervenes (Dig resolving first, or a frame with no breakpoint left).
    const std::vector<std::string> top = { "Ponder", "Brainstorm", "Island", "Island", "Preordain", "Swamp",
                                           "Thoughtseize" };
    GameState s = DvBoard(3, 9, { "Brainstorm", "Dig Through Time", "Swamp", "Donate" }, top, 6);
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    auto casts_both = [](const TurnSolver::Plan& p)
    {
        bool bs = false, dig = false;
        for (const Action& a : p.actions)
        {
            if (a.kind != Action::Kind::CastFromHand) { continue; }
            if (a.card_name.str() == "Brainstorm") { bs = true; }
            if (a.card_name.str() == "Dig Through Time" && a.delve_exile < 0) { dig = true; }
        }
        return bs && dig && p.land_to_play.empty();
    };
    int pb_vars = 0, lt_vars = 0, bases = 0;
    std::set<std::vector<int>> exec_putbacks;
    for (const TurnSolver::Plan& p : plans)
    {
        if (!casts_both(p)) { continue; }
        CHECK(!(p.putback_choice >= 1 && p.looktake_choice >= 1));   // one deviation per variant
        if (p.putback_choice >= 1) { ++pb_vars; } else if (p.looktake_choice >= 1) { ++lt_vars; continue; }
        else { ++bases; }
        // The put-back pin reaches Brainstorm (the first resolution) in a plan that also carries Dig's axis.
        GameState exec = DvExec(s, p);
        std::vector<int> lib;
        for (const Card& c : exec.players[0].library) { lib.push_back(c.m_number); }
        exec_putbacks.insert(lib);
    }
    CHECK(bases >= 1);
    CHECK(pb_vars >= 1);   // Brainstorm's put-back is searched in the plan...
    CHECK(lt_vars >= 1);   // ...and so is Dig's take, in the SAME plan (0 before: Brainstorm took the only pin)
    CHECK(exec_putbacks.size() >= 2u);   // the put-back variants really put back different cards
}
