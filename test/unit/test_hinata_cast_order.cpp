// Unit cover for the USER's settled Hinata cast order (MTG_HINATA_ORDER_FULL; docs/design/hinata-cast-order.md).
//
// USER 2026-10-14, the settled order (TOTAL, all main 1):
//   land > Sol Ring > Hinata > Reality Spasm > Gamble > Preordain > Ponder > Expressive Iteration > Ornithopter
//   > [Irencrag Feat] > Soulfire Eruption > Magma Opus > Crackle with Power > the never-cast four.
// "Let's fully order the cards in each list inasmuch as possible. I don't like the randomness of choosing the
// order." -- no two different names compare equal, and a tie falls back to the NAME, never to plan/hand order.
// Irencrag Feat (USER, verbatim): "Irencrag needs to be castable after Soulfire and after Magma Opus, since it
// needs to go second last. There has to be flexibility around that." / "So, in reality the Irencrag can go in
// any of three spots depending on what other spells are cast, but it is always second last." / "So we can
// restrict it using that." -> a SET-LEVEL placement (HinataProvider::ArrangeCastOrder): Irencrag immediately
// before whichever payoff (Soulfire / Opus / Crackle) is the plan's last cast; a plan holding Irencrag where it
// cannot be second-last before one of them is pruned (the waste gate, now judging the arranged follower).
//
// What is pinned:
//   1. the rank lays the deck's cards out in the settled list, strictly; lever off = the generic tiers;
//   2. the realised order (comparator + arrangement) does not depend on the hand / plan order -- every
//      permutation of an 8-card set realises the same sequence, and a tie arm (MTG_HINATA_DORK_TIE) breaks by
//      name;
//   3. Irencrag second-last before each payoff combination;
//   4. the walks count Irencrag's follower in the SAME arranged order: {Soulfire, Irencrag, Magma Opus} is a
//      line (it was two followers by rank), the line pays when applied, and a pre-set the board cannot pay
//      without the float is refused;
//   5. the prune: Irencrag with no payoff to precede is never offered, and the follower must need the float
//      (rule 3) unless the plan is lethal;
//   6. the opt-in (OrderOpaqueCastsByRank): a plan holding a cantrip plays the rank order, so the cantrip-first
//      partition's hoist of Irencrag (it has ritual_float) ahead of Ponder is undone.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/AIEngine.h"
#include "ai/HeuristicArm.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/GameEngine.h"
#include "mtg_test_seam.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{

void EnsureCardsHo()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefHo(const std::string& name)
{
    EnsureCardsHo();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

// The levers this file reads, forced for this thread and restored on scope exit.
struct HoArms
{
    std::vector<std::pair<int, std::int8_t>> saved;
    void Set(int slot, bool on) { saved.emplace_back(slot, heurarm::t_arm[slot]); heurarm::t_arm[slot] = on ? 1 : 0; }
    HoArms(bool order, bool second_last = true)
    {
        Set(heurarm::HINATA_ORDER_FULL, order);
        Set(heurarm::HINATA_IREN_SECOND_LAST, second_last);
        Set(heurarm::HINATA_GAMBLE_SEARCHED, false);   // default ON since integration; each fan test sets its own
    }
    ~HoArms() { for (auto it = saved.rbegin(); it != saved.rend(); ++it) { heurarm::t_arm[it->first] = it->second; } }
};

const HinataProvider& HoProv()
{
    static const HinataProvider p;
    return p;
}

// `board` on our side (untapped, not sick), `hand` in hand, land drop spent, pre-combat. `salt` keeps the
// per-thread Solve memo (keyed on the state) from serving one arm's answer to another.
GameState BoardHo(const std::vector<std::string>& board, const std::vector<std::string>& hand, int opp_life,
                  int salt)
{
    EnsureCardsHo();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.players[0].life     = 20 + salt;
    s.players[1].life     = opp_life;
    s.m_provider          = &HoProv();
    int num = 1;
    for (const std::string& n : board)
    {
        Permanent p;
        p.card              = DefHo(n).card;
        p.card.m_number     = num++;
        p.controller_index  = 0;
        p.owner_index       = 0;
        p.entered_this_turn = false;
        s.battlefield.push_back(p);
    }
    s.players[0].lands_played_this_turn = 1;
    for (const std::string& n : hand) { Card c = DefHo(n).card; c.m_number = num++; s.players[0].hand.push_back(c); }
    for (int k = 0; k < 10; ++k) { Card c = DefHo("Island").card; c.m_number = 900 + k; s.players[0].library.push_back(c); }
    return s;
}

std::vector<std::string> Mountains(int n) { return std::vector<std::string>(static_cast<std::size_t>(n), "Mountain"); }

// A hand-cast action priced at the current board, with the fields every order function reads.
Action CastHo(const GameState& s, const std::string& name)
{
    const CardDefinition& d = DefHo(name);
    Action a;
    a.kind            = Action::Kind::CastFromHand;
    a.card_name       = name;
    a.def             = &d;
    a.cost            = EffectiveSpellCost(d, s, 1);
    a.card_mv         = d.card.m_mana_cost.ManaValue();
    if (IsManaRitual(d)) { a.ritual_float = RitualFloatAmount(s, d, 0, 1); }
    a.max_casts_after = d.params.max_casts_after;
    return a;
}

std::vector<Action> CastsHo(const GameState& s, const std::vector<std::string>& names)
{
    std::vector<Action> v;
    for (const std::string& n : names) { v.push_back(CastHo(s, n)); }
    return v;
}

std::vector<std::string> NamesHo(const std::vector<Action>& acts, const std::vector<int>& ord)
{
    std::vector<std::string> v;
    for (int i : ord) { v.push_back(acts[i].card_name.str()); }
    return v;
}

// The order both apply worlds realise for a set: the shared comparator, then the deck's arrangement.
std::vector<int> RealisedHo(const GameState& s, const std::vector<Action>& acts)
{
    std::vector<int> ord(acts.size());
    for (std::size_t i = 0; i < ord.size(); ++i) { ord[i] = static_cast<int>(i); }
    std::stable_sort(ord.begin(), ord.end(), [&](int x, int y) { return CastOrderLess(s, acts[x], acts[y]); });
    ApplyDeckCastArrangement(s, acts, ord);
    return ord;
}

std::vector<std::string> RealisedNamesHo(const GameState& s, const std::vector<std::string>& hand_order)
{
    const std::vector<Action> acts = CastsHo(s, hand_order);
    return NamesHo(acts, RealisedHo(s, acts));
}

bool CastsAllHo(const TurnSolver::Plan& p, const std::vector<std::string>& names)
{
    for (const std::string& n : names)
    {
        bool found = false;
        for (const Action& a : p.actions)
        { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == n) { found = true; break; } }
        if (!found) { return false; }
    }
    return true;
}

int CountCastsHo(const TurnSolver::Plan& p)
{
    int n = 0;
    for (const Action& a : p.actions) { if (a.kind == Action::Kind::CastFromHand) { ++n; } }
    return n;
}

// Does EnumerateMainPlans offer a plan casting EXACTLY these cards (and nothing else)?
bool OffersExactlyHo(const GameState& s, const std::vector<std::string>& names)
{
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    { if (CastsAllHo(p, names) && CountCastsHo(p) == static_cast<int>(names.size())) { return true; } }
    return false;
}

bool OffersAnyWithHo(const GameState& s, const std::string& name)
{
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    { if (CastsAllHo(p, { name })) { return true; } }
    return false;
}

TurnSolver::Plan GreedyHo(const GameState& s)
{
    return TurnSolver::Solve(s, true, TurnSolver::GreedyPermit(TurnSolver::GreedySite::HorizonLeaf, 0));
}


void TakePhaseHo(AIEngine& ai, GameState& state, bool pre)
{
    GameEngine game(ai);
    ai.TakeTurn(state, pre, [&](GameState& current) { MtgTestSeam::GeResolveStack(game, current); });
}

TEST_CASE("Hinata main2-only arm passes the first main at search and horizon, including the land")
{
    HoArms arms(true);
    arms.Set(heurarm::HINATA_ALL_MAIN2, true);
    GameState s = BoardHo({"Mountain"}, {"Sol Ring", "Island"}, 20, 701);
    s.uses_second_main = true;
    s.players[0].lands_played_this_turn = 0;
    s.StampMain1Hand();
    REQUIRE(ProviderMain2Only(s));
    const auto menu = TurnSolver::EnumerateMainPlans(s, true);
    REQUIRE(menu.size() == 1);
    CHECK(menu.front().actions.empty());
    CHECK(menu.front().land_to_play.empty());
    CHECK(menu.front().land_decided);
    CHECK(GreedyHo(s).actions.empty());
    CHECK(GreedyHo(s).land_decided);
    int committed = 999;
    const auto searched = TurnSolver::SolveWithLookahead(s, true, 2, 8, nullptr, false,
                                                        true, nullptr, &committed);
    CHECK(searched.actions.empty());
    CHECK(searched.land_decided);
    CHECK(committed == 9);   // max_turns + 1: this idle pass proves no win
    GameState after = s;
    TurnSolver::ApplyPlan(after, menu.front(), true);
    CHECK(after.players[0].lands_played_this_turn == 0);
    CHECK(after.battlefield.size() == s.battlefield.size());
    CHECK(after.players[0].hand.size() == s.players[0].hand.size());
    const auto post = TurnSolver::EnumerateMainPlans(after, false);
    CHECK(std::any_of(post.begin(), post.end(), [](const TurnSolver::Plan& p)
          { return p.land_to_play == "Island"; }));
    CHECK(std::any_of(post.begin(), post.end(), [](const TurnSolver::Plan& p)
          { return std::any_of(p.actions.begin(),p.actions.end(),[](const Action& a)
                   { return a.card_name == "Sol Ring"; }); }));
}

TEST_CASE("Hinata main2-only arm cannot delete a first main when the second main is unavailable")
{
    HoArms arms(true);
    arms.Set(heurarm::HINATA_ALL_MAIN2, true);
    GameState s = BoardHo({"Mountain"}, {"Sol Ring"}, 20, 702);
    s.uses_second_main = false;
    CHECK_FALSE(ProviderMain2Only(s));
    const auto menu = TurnSolver::EnumerateMainPlans(s, true);
    CHECK(std::any_of(menu.begin(),menu.end(),[](const TurnSolver::Plan& p)
          { return !p.actions.empty(); }));
}

TEST_CASE("Hinata main2-only d0 executor plays its initial land after combat")
{
    HoArms arms(true);
    arms.Set(heurarm::HINATA_ALL_MAIN2, true);
    GameState s = BoardHo({}, {"Mountain", "Sol Ring"}, 20, 703);
    s.uses_second_main = true;
    s.players[0].lands_played_this_turn = 0;
    AIEngine ai(MulliganProfile::DefaultProfile(), 0, 0);
    ai.SetSearchPostCombat(true);
    TakePhaseHo(ai, s, true);
    CHECK(s.players[0].lands_played_this_turn == 0);
    CHECK(s.spells_cast_this_turn == 0);
    TakePhaseHo(ai, s, false);
    CHECK(s.players[0].lands_played_this_turn == 1);
    CHECK(s.spells_cast_this_turn == 1);
}


TEST_CASE("Hinata main2-only searched executor retains the committed hybrid continuation")
{
    HoArms arms(true);
    arms.Set(heurarm::HINATA_ALL_MAIN2, true);
    for (const int budget_ms : {0, 100})
    {
        CAPTURE(budget_ms);
        // X=1 costs {1}{1}{1}{R}{R}: five mana without a live Hinata.
        GameState s = BoardHo({"Mountain", "Mountain", "Mountain", "Sol Ring"},
                              {"Crackle with Power"}, 5, 704);
        s.uses_second_main = true;
        AIEngine ai(MulliganProfile::DefaultProfile(), 2, budget_ms);
        ai.SetMaxTurns(8);
        ai.SetSearchPostCombat(true);
        TakePhaseHo(ai, s, true);
        CHECK(s.spells_cast_this_turn == 0);
        CHECK(s.Opponent().life == 5);
        REQUIRE(ai.HasCommittedPhasePlan(false));
        TakePhaseHo(ai, s, false);
        CHECK(s.Opponent().life <= 0);
        CHECK(s.spells_cast_this_turn == 1);
    }
}

TEST_CASE("Hinata main2-only horizon funds its spells with the moved land before solving")
{
    HoArms arms(true);
    arms.Set(heurarm::HINATA_ALL_MAIN2, true);
    for (const int kind : {0, 1, 2, 3})
    {
        CAPTURE(kind);
        // Four mana on board; only the available untapped fifth land makes X=1 payable.
        GameState s = BoardHo({"Mountain", "Mountain", "Sol Ring"},
                              {"Crackle with Power"}, 5, 705 + kind);
        s.uses_second_main = true;
        s.players[0].lands_played_this_turn = kind == 1 ? 1 : 0;
        if (kind != 3)
        {
            Card land = DefHo(kind == 2 ? "Mystic Monastery" : "Mountain").card;
            land.m_number = 100;
            s.players[0].hand.push_back(land);
        }
        s.StampMain1Hand();   // an initially held land remains legal in main 2
        const int horizon = TurnSolver::SimulateToEndForTest(
            s, 0, s.turn_number, s.turn_number + 1, true);
        GameState real = s;
        AIEngine ai(MulliganProfile::DefaultProfile(), 0, 0);
        ai.SetSearchPostCombat(true);
        TakePhaseHo(ai, real, true);
        CHECK(real.players[0].lands_played_this_turn == s.players[0].lands_played_this_turn);
        TakePhaseHo(ai, real, false);
        const bool wins = kind == 0;
        CHECK((real.Opponent().life <= 0) == wins);
        CHECK(horizon == s.turn_number + (wins ? 0 : 1));
    }
}

TEST_CASE("Hinata main2-only held-land fold uses its effective phase gate")
{
    HoArms arms(true);
    arms.Set(heurarm::HINATA_ALL_MAIN2, true);
    GameState s = BoardHo({}, {"Mountain"}, 20, 710);
    s.uses_second_main = true;
    CHECK(HoProv().Main1LandDropFolded(s) == ProviderMain2Only(s));
    s.uses_second_main = false;
    CHECK_FALSE(HoProv().Main1LandDropFolded(s));
}

int InHandHo(const GameState& s, const std::string& name)
{
    int n = 0;
    for (const Card& c : s.players[0].hand) { if (c.m_name.str() == name) { ++n; } }
    return n;
}

const char* kSol   = "Sol Ring";
const char* kHin   = "Hinata, Dawn-Crowned";
const char* kSpasm = "Reality Spasm";
const char* kGam   = "Gamble";
const char* kPre   = "Preordain";
const char* kPon   = "Ponder";
const char* kEI    = "Expressive Iteration";
const char* kOrni  = "Ornithopter of Paradise";
const char* kIren  = "Irencrag Feat";
const char* kSoul  = "Soulfire Eruption";
const char* kOpus  = "Magma Opus";
const char* kCrk   = "Crackle with Power";

std::vector<std::string> WithIsland(int mountains)
{
    std::vector<std::string> v = Mountains(mountains);
    v.push_back("Island");
    return v;
}

}   // namespace

TEST_CASE("Hinata settled order: the rank lays the deck out in the USER's list, strictly; lever off = generic tiers")
{
    const GameState s = BoardHo({}, {}, 20, 0);
    const std::vector<std::string> list = { kSol, kHin, kSpasm, kGam, kPre, kPon, kEI, kOrni, kIren, kSoul, kOpus, kCrk };
    const std::vector<std::string> inert = { "Icy Blast", "Memory Lapse", "Remand", "Distorting Wake" };
    {
        HoArms arms(true);
        for (std::size_t i = 0; i + 1 < list.size(); ++i)
        {
            CAPTURE(list[i]); CAPTURE(list[i + 1]);
            CHECK(HoProv().CastOrderRank(s, DefHo(list[i])) < HoProv().CastOrderRank(s, DefHo(list[i + 1])));
        }
        for (const std::string& n : inert)
        { CAPTURE(n); CHECK(HoProv().CastOrderRank(s, DefHo(n)) > HoProv().CastOrderRank(s, DefHo(kCrk))); }
        // TOTAL: the comparator never calls two different names equal, even where the rank ties.
        for (const std::string& a : inert)
        {
            for (const std::string& b : inert)
            {
                if (a == b) { continue; }
                const Action x = CastHo(s, a), y = CastHo(s, b);
                CAPTURE(a); CAPTURE(b);
                CHECK(CastOrderLess(s, x, y) != CastOrderLess(s, y, x));
            }
        }
        CHECK(HoProv().OrderOpaqueCastsByRank());
        CHECK(OpaqueCastOrderActive(s));
        CHECK(HoProv().RestrictorFollowsArrangement(s));
    }
    {
        HoArms arms(false);
        const GenericProvider generic;
        for (const std::string& n : list)
        { CAPTURE(n); CHECK(HoProv().CastOrderRank(s, DefHo(n)) == generic.CastOrderRank(s, DefHo(n))); }
        CHECK_FALSE(HoProv().OrderOpaqueCastsByRank());
        CHECK_FALSE(HoProv().RestrictorFollowsArrangement(s));
        // Lever off: a tie keeps plan order (the generic tiers tie Gamble, Ponder and Preordain at 20).
        const Action g = CastHo(s, kGam), p = CastHo(s, kPon);
        CHECK_FALSE(CastOrderLess(s, g, p));
        CHECK_FALSE(CastOrderLess(s, p, g));
    }
    {
        // The scalar-only arm (placement slot off): Irencrag keeps its scalar spot, ahead of every payoff.
        HoArms arms(true, /*second_last=*/false);
        CHECK_FALSE(HoProv().RestrictorFollowsArrangement(s));
        CHECK(HoProv().CastOrderRank(s, DefHo(kIren)) < HoProv().CastOrderRank(s, DefHo(kSoul)));
    }
}

TEST_CASE("Hinata settled order: every hand order of a set realises the SAME sequence (total; name fallback on a tie)")
{
    const GameState s = BoardHo(Mountains(20), {}, 20, 1);
    std::vector<std::string> hand = { kCrk, kIren, kOrni, kEI, kPon, kPre, kGam, kHin };
    std::sort(hand.begin(), hand.end());
    {
        HoArms arms(true);
        const std::vector<std::string> want = { kHin, kGam, kPre, kPon, kEI, kOrni, kIren, kCrk };
        int perms = 0, bad = 0;
        do
        {
            ++perms;
            if (RealisedNamesHo(s, hand) != want) { ++bad; }
        } while (std::next_permutation(hand.begin(), hand.end()));
        CHECK(perms == 40320);
        CHECK(bad == 0);
    }
    {
        // A TIE arm (MTG_HINATA_DORK_TIE puts the dork on her rank): the tie breaks by NAME, never by hand order.
        HoArms arms(true);
        arms.Set(heurarm::HINATA_DORK_TIE, true);
        REQUIRE(HoProv().CastOrderRank(s, DefHo(kOrni)) == HoProv().CastOrderRank(s, DefHo(kHin)));
        std::vector<std::string> h = { kOrni, kHin, kGam };
        std::sort(h.begin(), h.end());
        do
        { CHECK(RealisedNamesHo(s, h) == std::vector<std::string>{ kHin, kOrni, kGam }); }
        while (std::next_permutation(h.begin(), h.end()));
    }
}

TEST_CASE("Hinata settled order: Irencrag is the SECOND-LAST cast, right before the plan's last payoff")
{
    const GameState s = BoardHo(Mountains(30), {}, 20, 2);
    HoArms arms(true);
    struct C { std::vector<std::string> hand, want; };
    const std::vector<C> cases = {
        { { kSoul, kIren },               { kIren, kSoul } },
        { { kOpus, kIren },               { kIren, kOpus } },
        { { kCrk, kIren },                { kIren, kCrk } },
        { { kCrk, kSoul, kIren },         { kSoul, kIren, kCrk } },
        { { kCrk, kOpus, kIren },         { kOpus, kIren, kCrk } },
        { { kCrk, kOpus, kSoul, kIren },  { kSoul, kOpus, kIren, kCrk } },
        { { kOpus, kSoul, kIren },        { kSoul, kIren, kOpus } },
        // the set-up casts all go ahead of it, whatever the hand order
        { { kCrk, kIren, kSoul, kOrni, kPon, kSpasm, kSol },
          { kSol, kSpasm, kPon, kOrni, kSoul, kIren, kCrk } },
        // no payoff to precede: it stays at its scalar spot (last); the subset walks prune such a plan
        { { kIren, kOrni, kPon },         { kPon, kOrni, kIren } },
    };
    for (const C& c : cases)
    {
        std::vector<std::string> h = c.hand;
        CAPTURE(c.want.back());
        CHECK(RealisedNamesHo(s, h) == c.want);
        std::reverse(h.begin(), h.end());
        CHECK(RealisedNamesHo(s, h) == c.want);
    }
    // The placement slot off: the scalar rank alone, Irencrag ahead of every payoff.
    HoArms off(true, /*second_last=*/false);
    CHECK(RealisedNamesHo(s, { kCrk, kSoul, kIren }) == std::vector<std::string>{ kIren, kSoul, kCrk });
}

TEST_CASE("Hinata settled order: the walks count Irencrag's follower in the ARRANGED order")
{
    // Thirteen Mountains + an Island: Soulfire ({6}{R}{R}{R}) and Irencrag ({1}{R}{R}{R}) both come off the
    // board, the Island and the float (seven red) pay Magma Opus ({6}{U}{R}). Opponent at 20, nothing lethal.
    // By RANK (Irencrag 18 < Soulfire 20 < Opus 21) the plan has TWO casts after Irencrag and is illegal;
    // arranged it is Soulfire -> Irencrag -> Opus, one follower -- and that follower NEEDED the float (the
    // board has one land left once Soulfire and Irencrag are paid), so the waste gate keeps it.
    {
        HoArms arms(true);
        const GameState s = BoardHo(WithIsland(13), { kSoul, kIren, kOpus }, 20, 3);
        CHECK(OffersExactlyHo(s, { kSoul, kIren, kOpus }));
    }
    {
        HoArms arms(true, /*second_last=*/false);   // the scalar 18: two followers by rank
        const GameState s = BoardHo(WithIsland(13), { kSoul, kIren, kOpus }, 20, 4);
        CHECK_FALSE(OffersExactlyHo(s, { kSoul, kIren, kOpus }));
    }
    {
        // ...and the apply realises it: every spell resolves (Irencrag's one allowed cast is the Opus).
        HoArms arms(true);
        GameState s = BoardHo(WithIsland(13), { kSoul, kIren, kOpus }, 20, 5);
        TurnSolver::Plan plan;
        plan.actions = CastsHo(s, { kOpus, kIren, kSoul });
        plan.land_decided = true;
        TurnSolver::ApplyPlan(s, plan, /*is_pre_combat=*/true);
        CHECK(InHandHo(s, kSoul) == 0);
        CHECK(InHandHo(s, kIren) == 0);
        CHECK(InHandHo(s, kOpus) == 0);
    }
    {
        // The PRE-SET in the arranged order: on eleven Mountains + an Island, Soulfire + Irencrag (13) cannot
        // both come off the board, so every payable order casts Irencrag BEFORE Soulfire -- Soulfire then takes
        // his one allowed cast and the Opus is stranded. Refused (MTG_RESTRICTOR_ORDER_EXACT); the two-card
        // line it can pay stays.
        HoArms arms(true);
        const GameState s = BoardHo(WithIsland(11), { kSoul, kIren, kOpus }, 20, 6);
        CHECK_FALSE(OffersExactlyHo(s, { kSoul, kIren, kOpus }));
        CHECK(OffersExactlyHo(s, { kSoul, kIren }));
    }
}

TEST_CASE("Hinata settled order: Irencrag with no payoff to precede is pruned; the follower must need the float")
{
    HoArms arms(true);
    {
        // Irencrag + Ponder + Ornithopter, no payoff in hand: arranged, Irencrag is the last cast -- nothing
        // spends the seven red. No plan casts it, and it is never the greedy pick.
        const GameState s = BoardHo(WithIsland(7), { kIren, kPon, kOrni }, 20, 7);
        CHECK_FALSE(OffersAnyWithHo(s, kIren));
        CHECK_FALSE(CastsAllHo(GreedyHo(s), { kIren }));
        CHECK(OffersExactlyHo(s, { kPon, kOrni }));
    }
    {
        // Irencrag -> Soulfire on THIRTEEN Mountains: the board pays the Soulfire even after Irencrag, so the
        // float bought nothing (rule 3, USER 2026-09-01: "casting Irencrag to play Soulfire is pretty bad
        // value") -- pruned when not lethal (a library of Islands: Soulfire deals 0).
        const GameState s = BoardHo(Mountains(13), { kIren, kSoul }, 20, 8);
        CHECK_FALSE(OffersExactlyHo(s, { kIren, kSoul }));
        CHECK(OffersExactlyHo(s, { kSoul }));
    }
    {
        // ...on SIX Mountains the Soulfire is castable only off the float: Irencrag -> Soulfire is a line
        // (hold gi 664's T3 shape: Irencrag is the only way to cast the deck's dig).
        const GameState s = BoardHo(Mountains(6), { kIren, kSoul }, 20, 9);
        CHECK(OffersExactlyHo(s, { kIren, kSoul }));
    }
}

TEST_CASE("Hinata settled order: the opt-in binds the order inside cantrip plans -- no Irencrag hoist over Ponder")
{
    // The cantrip-first partition (searched play) sorts a cantrip plan [may-precede] -> [cantrips] -> [rest],
    // and Irencrag MAY precede (it has ritual_float): the plan's own order reads Irencrag, Ponder, Crackle --
    // Ponder would take Irencrag's one allowed cast. With the opt-in both apply worlds rank-sort the set and
    // arrange it, so the realised order is Ponder, Irencrag, Crackle -- the order the walks counted.
    HoArms arms(true);
    TurnSolver::SetSearchedPlay(true);
    const GameState s = BoardHo(WithIsland(8), { kCrk, kPon, kIren }, 15, 10);
    bool seen = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        if (!CastsAllHo(p, { kPon, kIren, kCrk })) { continue; }
        seen = true;
        std::vector<int> ord;
        for (int i = 0; i < static_cast<int>(p.actions.size()); ++i)
        { if (p.actions[i].kind == Action::Kind::CastFromHand) { ord.push_back(i); } }
        // The plan's own (partition) order: the hazard the opt-in removes.
        CHECK(p.actions[ord.front()].card_name.str() == kIren);
        REQUIRE(OpaqueCastOrderActive(s));
        std::stable_sort(ord.begin(), ord.end(), [&](int x, int y) { return CastOrderLess(s, p.actions[x], p.actions[y]); });
        ApplyDeckCastArrangement(s, p.actions, ord);
        CHECK(NamesHo(p.actions, ord) == std::vector<std::string>{ kPon, kIren, kCrk });
    }
    TurnSolver::SetSearchedPlay(false);
    CHECK(seen);
    // Lever off: no opt-in, the opaque set keeps its plan order.
    HoArms off(false);
    CHECK_FALSE(OpaqueCastOrderActive(s));
}

TEST_CASE("Hinata PROPOSED MTG_HINATA_SPASM_LATE: Reality Spasm at its latest payable slot before the payoff")
{
    // Two Islands + three Mountains: Gamble ({R}), Reality Spasm ({U}{U} at X = 0 here) and the Crackle ({R}{R})
    // all come off the board, so a Spasm cast AFTER Gamble refunds the Gamble's land too. Off: the scalar slot
    // (Spasm 7 before Gamble 8). On: Spasm moves to just before the payoff.
    const GameState s = BoardHo({ "Island", "Island", "Mountain", "Mountain", "Mountain" }, {}, 20, 11);
    std::vector<Action> acts = CastsHo(s, { kCrk, kGam, kSpasm });
    {
        HoArms arms(true);
        CHECK(NamesHo(acts, RealisedHo(s, acts)) == std::vector<std::string>{ kSpasm, kGam, kCrk });
    }
    {
        HoArms arms(true);
        arms.Set(heurarm::HINATA_SPASM_LATE, true);
        CHECK(NamesHo(acts, RealisedHo(s, acts)) == std::vector<std::string>{ kGam, kSpasm, kCrk });
        // ...and never past Irencrag: it stays ahead of the terminal, so Irencrag's follower is unchanged.
        std::vector<Action> a2 = CastsHo(s, { kCrk, kGam, kSpasm, kIren });
        const std::vector<std::string> got = NamesHo(a2, RealisedHo(s, a2));
        REQUIRE(got.size() == 4);
        CHECK(got[2] == kIren);
        CHECK(got[3] == kCrk);
    }
    {
        // FUNDING: on two Islands alone the Gamble's {R} exists only as the Spasm's output (credited here as
        // three red), so no later slot pays the line and the Spasm keeps its place ahead of the Gamble.
        const GameState s2 = BoardHo({ "Island", "Island" }, {}, 20, 12);
        std::vector<Action> a3 = CastsHo(s2, { kCrk, kGam, kSpasm });
        for (Action& a : a3)
        { if (a.card_name.str() == kSpasm) { a.ritual_float = 3; a.chosen_float_color = std::string("R"); } }
        HoArms arms(true);
        arms.Set(heurarm::HINATA_SPASM_LATE, true);
        CHECK(NamesHo(a3, RealisedHo(s2, a3)) == std::vector<std::string>{ kSpasm, kGam, kCrk });
    }
}

TEST_CASE("Hinata MTG_HINATA_GAMBLE_SEARCHED: Gamble before AND after the cantrips, arranged order first")
{
    const GameState s = BoardHo(WithIsland(12), {}, 20, 13);
    auto names_of = [&](const std::vector<Action>& acts, const std::vector<int>& o) { return NamesHo(acts, o); };
    {
        HoArms arms(true);   // lever off: no searched slot
        CHECK_FALSE(HoProv().WantsCastOrderingSearch());
        std::vector<std::vector<int>> out;
        CHECK_FALSE(HoProv().CastOrderingCandidates(s, {}, CastsHo(s, { kCrk, kPon, kGam }), out));
    }
    HoArms arms(true);
    arms.Set(heurarm::HINATA_GAMBLE_SEARCHED, true);
    REQUIRE(HoProv().WantsCastOrderingSearch());
    {
        const std::vector<Action> acts = CastsHo(s, { kCrk, kPon, kGam, kSol, kPre });
        std::vector<std::vector<int>> out;
        REQUIRE(HoProv().CastOrderingCandidates(s, {}, acts, out));
        REQUIRE(out.size() == 2);
        CHECK(names_of(acts, out[0]) == std::vector<std::string>{ kSol, kGam, kPre, kPon, kCrk });   // the order
        CHECK(names_of(acts, out[1]) == std::vector<std::string>{ kSol, kPre, kPon, kGam, kCrk });   // after them
    }
    {
        // Irencrag keeps its second-last slot in both orders; Gamble never passes it.
        const std::vector<Action> acts = CastsHo(s, { kCrk, kIren, kEI, kGam });
        std::vector<std::vector<int>> out;
        REQUIRE(HoProv().CastOrderingCandidates(s, {}, acts, out));
        REQUIRE(out.size() == 2);
        CHECK(names_of(acts, out[0]) == std::vector<std::string>{ kGam, kEI, kIren, kCrk });
        CHECK(names_of(acts, out[1]) == std::vector<std::string>{ kEI, kGam, kIren, kCrk });
    }
    {
        // Nothing to search -- no find card, or no Gamble: an EMPTY list keeps the base plan un-searched.
        std::vector<std::vector<int>> out;
        CHECK(HoProv().CastOrderingCandidates(s, {}, CastsHo(s, { kCrk, kGam, kSol }), out));
        CHECK(out.empty());
        CHECK(HoProv().CastOrderingCandidates(s, {}, CastsHo(s, { kCrk, kPon, kSol }), out));
        CHECK(out.empty());
    }
    {
        // The restrictor tests stay in scope although the deck now searches an order (the Irencrag prune holds).
        const GameState g = BoardHo(WithIsland(7), { kIren, kPon, kOrni }, 20, 14);
        CHECK_FALSE(OffersAnyWithHo(g, kIren));
    }
}

TEST_CASE("Hinata PROPOSED MTG_HINATA_PP_SEARCHED: Ponder before Preordain offered too; combines with the Gamble fan")
{
    const GameState s = BoardHo(WithIsland(12), {}, 20, 15);
    const std::vector<Action> acts = CastsHo(s, { kCrk, kPon, kGam, kPre });
    {
        HoArms arms(true);
        arms.Set(heurarm::HINATA_PP_SEARCHED, true);
        REQUIRE(HoProv().WantsCastOrderingSearch());
        std::vector<std::vector<int>> out;
        REQUIRE(HoProv().CastOrderingCandidates(s, {}, acts, out));
        REQUIRE(out.size() == 2);
        CHECK(NamesHo(acts, out[0]) == std::vector<std::string>{ kGam, kPre, kPon, kCrk });
        CHECK(NamesHo(acts, out[1]) == std::vector<std::string>{ kGam, kPon, kPre, kCrk });
    }
    {
        HoArms arms(true);
        arms.Set(heurarm::HINATA_PP_SEARCHED, true);
        arms.Set(heurarm::HINATA_GAMBLE_SEARCHED, true);
        std::vector<std::vector<int>> out;
        REQUIRE(HoProv().CastOrderingCandidates(s, {}, acts, out));
        REQUIRE(out.size() == 4);
        CHECK(NamesHo(acts, out[0]) == std::vector<std::string>{ kGam, kPre, kPon, kCrk });
        CHECK(NamesHo(acts, out[1]) == std::vector<std::string>{ kPre, kPon, kGam, kCrk });
        CHECK(NamesHo(acts, out[2]) == std::vector<std::string>{ kGam, kPon, kPre, kCrk });
        CHECK(NamesHo(acts, out[3]) == std::vector<std::string>{ kPon, kPre, kGam, kCrk });
    }
}

// PROPOSED amendments (default OFF, the USER decides; docs/design/hinata-cast-order.md 0.7). Root case: hinata
// overnight s6006 gi 256 (seed 6262) T3 -- Island, Ornithopter, Gamble -> Crackle discards a dead Soulfire and T5
// is lethal; the settled order realises {Ornithopter, Gamble} Gamble-first, its random discard takes the Island,
// T6 even at d8 b0. Gamble's discard is drawn from the hand AS IT STANDS at resolution, so whether the
// Ornithopter is still in hand changes the victim.
TEST_CASE("Hinata PROPOSED MTG_HINATA_GAMBLE_PAST_DORK / MTG_HINATA_DORK_BEFORE_GAMBLE: Ornithopter before Gamble")
{
    const GameState s = BoardHo(WithIsland(12), {}, 20, 16);
    {
        // As settled (+ the Gamble fan): Gamble first, and a set with no cantrip is not searched at all.
        HoArms arms(true);
        arms.Set(heurarm::HINATA_GAMBLE_SEARCHED, true);
        CHECK(RealisedNamesHo(s, { kOrni, kGam }) == std::vector<std::string>{ kGam, kOrni });
        std::vector<std::vector<int>> out;
        CHECK(HoProv().CastOrderingCandidates(s, {}, CastsHo(s, { kOrni, kGam, kCrk }), out));
        CHECK(out.empty());
    }
    {
        HoArms arms(true);
        arms.Set(heurarm::HINATA_GAMBLE_SEARCHED, true);
        arms.Set(heurarm::HINATA_GAMBLE_PAST_DORK, true);
        REQUIRE(HoProv().WantsCastOrderingSearch());
        const std::vector<Action> a = CastsHo(s, { kCrk, kOrni, kGam });
        std::vector<std::vector<int>> out;
        REQUIRE(HoProv().CastOrderingCandidates(s, {}, a, out));
        REQUIRE(out.size() == 2);
        CHECK(NamesHo(a, out[0]) == std::vector<std::string>{ kGam, kOrni, kCrk });   // the order
        CHECK(NamesHo(a, out[1]) == std::vector<std::string>{ kOrni, kGam, kCrk });   // past the Ornithopter
        // With a cantrip: the cantrip fan's slot AND the slot past the Ornithopter, never past the payoff.
        const std::vector<Action> b = CastsHo(s, { kCrk, kOrni, kPon, kGam });
        REQUIRE(HoProv().CastOrderingCandidates(s, {}, b, out));
        REQUIRE(out.size() == 3);
        CHECK(NamesHo(b, out[0]) == std::vector<std::string>{ kGam, kPon, kOrni, kCrk });
        CHECK(NamesHo(b, out[1]) == std::vector<std::string>{ kPon, kGam, kOrni, kCrk });
        CHECK(NamesHo(b, out[2]) == std::vector<std::string>{ kPon, kOrni, kGam, kCrk });
    }
    {
        // The fixed alternative: Ornithopter between Reality Spasm and Gamble, after Hinata.
        HoArms arms(true);
        arms.Set(heurarm::HINATA_DORK_BEFORE_GAMBLE, true);
        CHECK(RealisedNamesHo(s, { kGam, kOrni, kHin, kSpasm }) == std::vector<std::string>{ kHin, kSpasm, kOrni, kGam });
    }
    {
        // The NARROW fixed alternative: only the Gamble / Ornithopter relation moves.
        HoArms arms(true);
        arms.Set(heurarm::HINATA_DORK_THEN_GAMBLE, true);
        CHECK(RealisedNamesHo(s, { kGam, kOrni, kPon, kCrk }) == std::vector<std::string>{ kOrni, kGam, kPon, kCrk });
        CHECK(RealisedNamesHo(s, { kOrni, kPon, kCrk }) == std::vector<std::string>{ kPon, kOrni, kCrk });   // no Gamble
    }
}
