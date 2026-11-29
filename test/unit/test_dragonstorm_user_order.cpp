// Unit cover for the USER's Dragonstorm cast order (MTG_DRAGONSTORM_USER_ORDER;
// docs/design/dragonstorm-user-cast-order.md).
//
// USER 2026-10-10: "We should do things in the order I said, once they become available, so after the
// breakpoint the cast order should follow my order. If it wasn't doing that it should be fixed." And:
// "Ruby medallion should be flexible. It should be cast as early as possible while still maintaining the
// line. It has to be cast later if cost does not allow it to be earlier."
//
// The order: Ruby Medallion (earliest payable slot) < Rite of Flame < Pyretic Ritual < Desperate Ritual (no
// splice) < Seething Song < Desperate Ritual (spliced) < Apex of Power < a hard-cast Dragon < Irencrag Feat
// (second-to-last) < Dragonstorm (last).
//
// What is pinned:
//   1. the rank lays the deck's cards out in that list (lever on) and is the generic tier (lever off);
//   2. the shared comparator sorts a shuffled go-off set into it, a SPLICED Desperate after Seething;
//   3. the Medallion goes to its EARLIEST PAYABLE slot -- not first when first cannot be paid, after one
//      ritual when that pays -- including through the ritual-plus-reducer payable-order walk;
//   4. executor level (the rollout apply, ApplyPlanDirect -- the executor's lockstep twin, same shared
//      order functions): that Medallion line casts every spell under either ordering arm;
//   5. an Apex set holding Irencrag: Apex BEFORE Irencrag (lever off: Irencrag -> Apex, the trap), and the
//      exact walk refuses the trap order;
//   6. Irencrag before a lone Dragon closer; splice legality; the searched orderings.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{

void EnsureCardsUo()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefUo(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

void PutUo(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card             = DefUo(name).card;
    p.card.m_number    = number;
    p.controller_index = 0;
    p.owner_index      = 0;
    s.battlefield.push_back(p);
}

Card CardUo(const std::string& name, int number)
{
    Card c     = DefUo(name).card;
    c.m_number = number;
    return c;
}

int InHandUo(const GameState& s, const std::string& name)
{
    int n = 0;
    for (const Card& c : s.players[0].hand) { if (c.m_name.str() == name) { ++n; } }
    return n;
}

int OnBattlefieldUo(const GameState& s, const std::string& name)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == name) { ++n; } }
    return n;
}

const char* kMed   = "Ruby Medallion";
const char* kRite  = "Rite of Flame";
const char* kPyr   = "Pyretic Ritual";
const char* kDesp  = "Desperate Ritual";
const char* kSeeth = "Seething Song";
const char* kApex  = "Apex of Power";
const char* kScour = "Scourge of Valkas";
const char* kIren  = "Irencrag Feat";
const char* kStorm = "Dragonstorm";

// The levers this file reads, forced for this thread and restored on scope exit. The payable-order
// rule and its ritual domain are the adopted defaults; the opaque rank order is the deck's default.
struct UoArms
{
    explicit UoArms(bool user_order)
    {
        heurarm::t_arm[heurarm::DRAGONSTORM_USER_ORDER]   = user_order ? 1 : 0;
        heurarm::t_arm[heurarm::DRAGONSTORM_ORDER_OPAQUE] = 1;
        heurarm::t_arm[heurarm::PAYABLE_ORDER]            = 1;
        heurarm::t_arm[heurarm::PAYABLE_ORDER_RITUALS]    = 1;
    }
    ~UoArms()
    {
        heurarm::t_arm[heurarm::DRAGONSTORM_USER_ORDER]   = -1;
        heurarm::t_arm[heurarm::DRAGONSTORM_ORDER_OPAQUE] = -1;
        heurarm::t_arm[heurarm::PAYABLE_ORDER]            = -1;
        heurarm::t_arm[heurarm::PAYABLE_ORDER_RITUALS]    = -1;
    }
};

const DragonstormProvider& DsProvUo()
{
    static const DragonstormProvider p;
    return p;
}

// A pre-combat main on `mountains` untapped Mountains, land drop made, the given hand, a library of
// Mountains (Apex exiles nothing castable).
GameState BoardUo(int mountains, const std::vector<std::string>& hand, int turn = 4)
{
    EnsureCardsUo();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = turn;
    s.players[0].life = s.players[1].life = gamesetup::StartingLife();
    s.players[0].lands_played_this_turn = 1;
    s.m_provider = &DsProvUo();
    for (int k = 0; k < mountains; ++k) { PutUo(s, "Mountain", 300 + k); }
    int num = 10;
    for (const std::string& n : hand) { s.players[0].hand.push_back(CardUo(n, num++)); }
    for (int k = 0; k < 20; ++k) { s.players[0].library.push_back(CardUo("Mountain", 900 + k)); }
    return s;
}

// A hand-cast action priced at the CURRENT board (EffectiveCost, as the enumerator stamps it), with its
// ritual float (splice-scaled) -- the fields every order function reads.
Action CastUo(const GameState& s, const std::string& name, int splice = 0)
{
    const CardDefinition& d = DefUo(name);
    Action a;
    a.kind        = Action::Kind::CastFromHand;
    a.card_name   = name;
    a.def         = &d;
    a.splice_count = splice;
    a.cost        = EffectiveSpellCost(d, s, splice + 1);
    a.card_mv     = d.card.m_mana_cost.ManaValue();
    if (IsManaRitual(d)) { a.ritual_float = RitualFloatAmount(s, d, 0, splice + 1); }
    a.max_casts_after = d.params.max_casts_after;
    return a;
}

std::vector<std::string> NamesUo(const std::vector<Action>& acts, const std::vector<int>& ord)
{
    std::vector<std::string> v;
    for (int i : ord)
    {
        std::string n = acts[i].card_name.str();
        if (acts[i].splice_count > 0) { n += "+s" + std::to_string(acts[i].splice_count); }
        v.push_back(n);
    }
    return v;
}

// The order an apply site realises: comparator sort, the deck's arrangement, the payable fallback.
std::vector<int> RealisedUo(const GameState& s, const std::vector<Action>& acts)
{
    std::vector<int> ord(acts.size());
    for (std::size_t i = 0; i < ord.size(); ++i) { ord[i] = static_cast<int>(i); }
    std::stable_sort(ord.begin(), ord.end(), [&](int x, int y) { return CastOrderLess(s, acts[x], acts[y]); });
    ApplyDeckCastArrangement(s, acts, ord);
    ApplyPayableCastOrder(s, acts, ord);
    return ord;
}

}   // namespace

TEST_CASE("Dragonstorm USER order: the rank lays the deck's cards out in the USER's list; lever off = generic tiers")
{
    EnsureCardsUo();
    const GameState s = BoardUo(0, {});
    const std::vector<std::string> list = { kMed, kRite, kPyr, kDesp, kSeeth, kApex, kScour, kIren, kStorm };
    {
        UoArms arms(true);
        for (std::size_t i = 0; i + 1 < list.size(); ++i)
        {
            CAPTURE(list[i]); CAPTURE(list[i + 1]);
            CHECK(DsProvUo().CastOrderRank(s, DefUo(list[i])) < DsProvUo().CastOrderRank(s, DefUo(list[i + 1])));
        }
        // Every Dragon in the list is a closer, ranked with Scourge.
        for (const char* d : { "Lathliss, Dragon Queen", "Utvara Hellkite", "Dragonlord Kolaghan",
                               "Karrthus, Tyrant of Jund" })
        { CHECK(DsProvUo().CastOrderRank(s, DefUo(d)) == DsProvUo().CastOrderRank(s, DefUo(kScour))); }
    }
    {
        UoArms arms(false);
        const GenericProvider generic;
        for (const std::string& n : list)
        { CAPTURE(n); CHECK(DsProvUo().CastOrderRank(s, DefUo(n)) == generic.CastOrderRank(s, DefUo(n))); }
        // The generic tiers the USER's order replaces: Medallion after the rituals, Irencrag before Apex,
        // a hard-cast Dragon before the rituals.
        CHECK(DsProvUo().CastOrderRank(s, DefUo(kMed))   > DsProvUo().CastOrderRank(s, DefUo(kRite)));
        CHECK(DsProvUo().CastOrderRank(s, DefUo(kIren))  < DsProvUo().CastOrderRank(s, DefUo(kApex)));
        CHECK(DsProvUo().CastOrderRank(s, DefUo(kScour)) < DsProvUo().CastOrderRank(s, DefUo(kRite)));
    }
}

TEST_CASE("Dragonstorm USER order: the comparator sorts a shuffled go-off set; a spliced Desperate goes after Seething")
{
    // Plenty of mana (twelve Mountains) so the payable fallback never has a say.
    const GameState s = BoardUo(12, { kStorm, kIren, kSeeth, kDesp, kDesp, kDesp, kPyr, kRite, kScour, kApex });
    std::vector<Action> acts;
    for (const char* n : { kStorm, kIren, kScour, kApex, kSeeth, kPyr, kRite }) { acts.push_back(CastUo(s, n)); }
    acts.push_back(CastUo(s, kDesp, 1));
    acts.push_back(CastUo(s, kDesp, 2));
    acts.push_back(CastUo(s, kDesp, 0));
    {
        UoArms arms(true);
        std::vector<int> ord(acts.size());
        for (std::size_t i = 0; i < ord.size(); ++i) { ord[i] = static_cast<int>(i); }
        std::stable_sort(ord.begin(), ord.end(), [&](int x, int y) { return CastOrderLess(s, acts[x], acts[y]); });
        // Comparator alone: the plain Desperate before Seething, the spliced ones after it (more splices first).
        CHECK(NamesUo(acts, ord) == std::vector<std::string>{ kRite, kPyr, kDesp, kSeeth, "Desperate Ritual+s2",
                                                              "Desperate Ritual+s1", kApex, kScour, kIren, kStorm });
        // ...and the arrangement keeps the splice LEGAL: three copies in hand, the +2 cast reveals both others,
        // so the plain copy cannot be cast before it -- it moves to just after the last spliced cast.
        ApplyDeckCastArrangement(s, acts, ord);
        CHECK(NamesUo(acts, ord) == std::vector<std::string>{ kRite, kPyr, kSeeth, "Desperate Ritual+s2",
                                                              "Desperate Ritual+s1", kDesp, kApex, kScour, kIren,
                                                              kStorm });
    }
    {
        UoArms arms(false);   // the generic tiers: the Dragon first, Irencrag before Apex
        std::vector<int> ord(acts.size());
        for (std::size_t i = 0; i < ord.size(); ++i) { ord[i] = static_cast<int>(i); }
        std::stable_sort(ord.begin(), ord.end(), [&](int x, int y) { return CastOrderLess(s, acts[x], acts[y]); });
        const std::vector<std::string> names = NamesUo(acts, ord);
        CHECK(names.front() == kScour);
        CHECK(std::find(names.begin(), names.end(), kIren) < std::find(names.begin(), names.end(), kApex));
    }
}

TEST_CASE("Dragonstorm USER order: a plain Desperate keeps its slot before Seething when a spare copy stays in hand")
{
    // Three copies in hand, the plan casts two (one splicing one): the third copy stays in hand to be revealed,
    // so the plain cast keeps the USER's slot before Seething Song.
    const GameState s = BoardUo(8, { kDesp, kDesp, kDesp, kSeeth, kRite });
    std::vector<Action> acts = { CastUo(s, kDesp, 1), CastUo(s, kSeeth), CastUo(s, kDesp, 0), CastUo(s, kRite) };
    UoArms arms(true);
    CHECK(NamesUo(acts, RealisedUo(s, acts))
          == std::vector<std::string>{ kRite, kDesp, kSeeth, "Desperate Ritual+s1" });
    // Two copies only: the spliced cast reveals the other, so the plain one follows it.
    const GameState s2 = BoardUo(8, { kDesp, kDesp, kSeeth, kRite });
    std::vector<Action> acts2 = { CastUo(s2, kDesp, 1), CastUo(s2, kSeeth), CastUo(s2, kDesp, 0), CastUo(s2, kRite) };
    CHECK(NamesUo(acts2, RealisedUo(s2, acts2))
          == std::vector<std::string>{ kRite, kSeeth, "Desperate Ritual+s1", kDesp });
}

TEST_CASE("Dragonstorm splice checks the live hand before each cast")
{
    UoArms arms(true);
    const GameState start = BoardUo(8, { kDesp, kDesp });
    CHECK(SpliceHandHasReveals(start, start.players[0].hand[0], 1));

    // A set with one spliced and one plain cast is legal only in this order:
    // the first cast reveals the other copy, which may then be cast plainly.
    GameState legal = start;
    TurnSolver::Plan first_spliced;
    first_spliced.actions = { CastUo(legal, kDesp, 1), CastUo(legal, kDesp, 0) };
    first_spliced.land_decided = first_spliced.searched_order = true;
    TurnSolver::ApplyPlan(legal, first_spliced, true);
    CHECK(InHandUo(legal, kDesp) == 0);
    CHECK(legal.spells_cast_this_turn == 2);

    // Reversing those actions leaves no other card in hand to reveal for the
    // second cast. It must stay in hand, even if enough mana is available.
    GameState illegal = start;
    TurnSolver::Plan plain_first;
    plain_first.actions = { CastUo(illegal, kDesp, 0), CastUo(illegal, kDesp, 1) };
    plain_first.land_decided = plain_first.searched_order = true;
    TurnSolver::ApplyPlan(illegal, plain_first, true);
    CHECK(InHandUo(illegal, kDesp) == 1);
    CHECK(illegal.spells_cast_this_turn == 1);
    CHECK_FALSE(SpliceHandHasReveals(illegal, illegal.players[0].hand[0], 1));

    // Apex stages exiled cards in the hand vector. They may be cast, but
    // cannot be revealed from hand to pay another spell's splice cost.
    GameState staged = start;
    staged.players[0].hand[1].m_is_staged = true;
    staged.players[0].hand[1].m_staged_expiry = staged.TurnSeq();
    CHECK_FALSE(SpliceHandHasReveals(staged, staged.players[0].hand[0], 1));
    CHECK(SpliceHandHasReveals(staged, staged.players[0].hand[1], 1));
}

TEST_CASE("Dragonstorm USER order: Ruby Medallion at its EARLIEST PAYABLE slot -- unpayable first, payable after one ritual")
{
    // Two Mountains. Medallion first spends both and Rite of Flame cannot be paid. Rite first floats RR:
    // 1 Mountain + RR = 3, Medallion (2) leaves 1, Pyretic {1}{R}-1 = {R} -> 3, Seething {2}{R}-1 -> 6,
    // Scourge {2}{R}{R}{R}-1 = 4 -> 2. Earliest payable slot: 1 (after one ritual).
    const GameState s = BoardUo(2, { kMed, kRite, kPyr, kSeeth, kScour });
    std::vector<Action> acts;
    for (const char* n : { kScour, kSeeth, kPyr, kMed, kRite }) { acts.push_back(CastUo(s, n)); }
    {
        UoArms arms(true);
        std::vector<int> ord(acts.size());
        for (std::size_t i = 0; i < ord.size(); ++i) { ord[i] = static_cast<int>(i); }
        std::stable_sort(ord.begin(), ord.end(), [&](int x, int y) { return CastOrderLess(s, acts[x], acts[y]); });
        REQUIRE(NamesUo(acts, ord) == std::vector<std::string>{ kMed, kRite, kPyr, kSeeth, kScour });
        CHECK(ExactOrderFirstUnpayable(s, acts, ord) == 1);   // Medallion first: Rite cannot be paid
        ApplyDeckCastArrangement(s, acts, ord);
        CHECK(NamesUo(acts, ord) == std::vector<std::string>{ kRite, kMed, kPyr, kSeeth, kScour });
        CHECK(ExactOrderFirstUnpayable(s, acts, ord) == -1);
        const std::vector<int> arranged = ord;
        ApplyPayableCastOrder(s, acts, ord);   // the arranged order pays: the fallback leaves it alone
        CHECK(ord == arranged);
    }
    {
        // The ritual-plus-reducer domain now invokes the exact walk even with the diagnostic
        // MTG_PAYABLE_ORDER_EXACT lever off. Both arms find the nearest paying order.
        UoArms arms(false);
        heurarm::t_arm[heurarm::PAYABLE_ORDER_EXACT] = 0;
        std::vector<int> ord;
        for (const char* n : { kMed, kRite, kPyr, kSeeth, kScour })
        {
            for (int i = 0; i < static_cast<int>(acts.size()); ++i)
            { if (acts[i].card_name.str() == n) { ord.push_back(i); break; } }
        }
        std::vector<int> ord_exact = ord;
        ApplyPayableCastOrder(s, acts, ord);
        CHECK(NamesUo(acts, ord) == std::vector<std::string>{ kRite, kMed, kPyr, kSeeth, kScour });
        // The explicit exact arm finds the same nearest order.
        heurarm::t_arm[heurarm::PAYABLE_ORDER_EXACT] = 1;
        ApplyPayableCastOrder(s, acts, ord_exact);
        CHECK(NamesUo(acts, ord_exact) == std::vector<std::string>{ kRite, kMed, kPyr, kSeeth, kScour });
        heurarm::t_arm[heurarm::PAYABLE_ORDER_EXACT] = -1;
    }
}

TEST_CASE("Dragonstorm USER order, apply level: the Medallion line casts every spell under either arm")
{
    // The rollout apply (ApplyPlanDirect) -- the executor's lockstep twin through the same shared order
    // functions. A clean set (no breakpoint card), in raw plan order Scourge, Seething, Pyretic, Medallion, Rite.
    for (const bool lever : { true, false })
    {
        CAPTURE(lever);
        UoArms arms(lever);
        // The ritual-plus-reducer domain invokes the exact walk under either arm.
        heurarm::t_arm[heurarm::PAYABLE_ORDER_EXACT] = lever ? -1 : 0;
        GameState s = BoardUo(2, { kMed, kRite, kPyr, kSeeth, kScour });
        TurnSolver::Plan plan;
        for (const char* n : { kScour, kSeeth, kPyr, kMed, kRite }) { plan.actions.push_back(CastUo(s, n)); }
        plan.land_decided = true;
        TurnSolver::ApplyPlan(s, plan, /*is_pre_combat=*/true);
        if (lever)
        {
            for (const char* n : { kMed, kRite, kPyr, kSeeth, kScour }) { CAPTURE(n); CHECK(InHandUo(s, n) == 0); }
            CHECK(OnBattlefieldUo(s, kScour) == 1);
            CHECK(OnBattlefieldUo(s, kMed) == 1);
        }
        else
        {
            CHECK(InHandUo(s, kScour) == 0);
            CHECK(OnBattlefieldUo(s, kScour) == 1);
        }
        heurarm::t_arm[heurarm::PAYABLE_ORDER_EXACT] = -1;
    }
}

TEST_CASE("Dragonstorm USER order: an Apex set holding Irencrag casts Apex BEFORE Irencrag; Irencrag -> Apex is refused")
{
    // Five Mountains: Rite (->6), Pyretic (->7), Desperate (->8), Seething (->10), Apex (10 -> 0, +10),
    // Irencrag (4 -> 6, +7 = 13), Dragonstorm (9). The golden line: rituals, Apex, Irencrag, Dragonstorm.
    const GameState s = BoardUo(5, { kStorm, kIren, kApex, kSeeth, kDesp, kPyr, kRite }, 5);
    std::vector<Action> acts;
    for (const char* n : { kStorm, kIren, kApex, kSeeth, kDesp, kPyr, kRite }) { acts.push_back(CastUo(s, n)); }
    CHECK(OrderingOpaque(kApex));
    {
        UoArms arms(true);
        const std::vector<int> ord = RealisedUo(s, acts);
        CHECK(NamesUo(acts, ord) == std::vector<std::string>{ kRite, kPyr, kDesp, kSeeth, kApex, kIren, kStorm });
        CHECK(ExactOrderFirstUnpayable(s, acts, ord) == -1);
        // The trap order: Irencrag's "one more spell" is Apex -- the exact walk refuses it at Apex's slot.
        std::vector<int> trap = ord;
        std::swap(trap[4], trap[5]);
        REQUIRE(NamesUo(acts, trap)[4] == kIren);
        CHECK(ExactOrderFirstUnpayable(s, acts, trap) == 5);
    }
    {
        UoArms arms(false);   // the generic tiers: Irencrag (18) before Apex (20) -- the trap
        std::vector<int> ord(acts.size());
        for (std::size_t i = 0; i < ord.size(); ++i) { ord[i] = static_cast<int>(i); }
        std::stable_sort(ord.begin(), ord.end(), [&](int x, int y) { return CastOrderLess(s, acts[x], acts[y]); });
        const std::vector<std::string> names = NamesUo(acts, ord);
        CHECK(std::find(names.begin(), names.end(), kIren) < std::find(names.begin(), names.end(), kApex));
    }
}

TEST_CASE("Dragonstorm USER order: Irencrag goes second-to-last before a lone Dragon closer, and the line pays")
{
    // Two Mountains: Rite (->3), Seething (->5), Irencrag (4 -> 1, +7 = 8), Scourge (5). Without Dragonstorm the
    // rank leaves Irencrag last behind the Dragon; the arrangement puts it in front of the closer.
    UoArms arms(true);
    GameState s = BoardUo(2, { kScour, kIren, kSeeth, kRite });
    std::vector<Action> acts;
    for (const char* n : { kScour, kIren, kSeeth, kRite }) { acts.push_back(CastUo(s, n)); }
    CHECK(NamesUo(acts, RealisedUo(s, acts)) == std::vector<std::string>{ kRite, kSeeth, kIren, kScour });
    TurnSolver::Plan plan;
    plan.actions = acts;
    plan.land_decided = true;
    TurnSolver::ApplyPlan(s, plan, true);
    CHECK(OnBattlefieldUo(s, kScour) == 1);
    CHECK(InHandUo(s, kIren) == 0);
}

TEST_CASE("Dragonstorm USER order: the searched orderings are the canonical order (+ the splice fallback); lever off -> the engine's")
{
    const GameState s = BoardUo(2, { kMed, kRite, kPyr, kSeeth, kScour });
    std::vector<Action> acts;
    for (const char* n : { kScour, kSeeth, kPyr, kMed, kRite }) { acts.push_back(CastUo(s, n)); }
    {
        UoArms arms(true);
        std::vector<std::vector<int>> out;
        REQUIRE(DsProvUo().CastOrderingCandidates(s, acts, acts, out));
        REQUIRE(out.size() == 1);   // no spliced Desperate: no fallback variant
        CHECK(NamesUo(acts, out[0]) == std::vector<std::string>{ kRite, kMed, kPyr, kSeeth, kScour });
    }
    {
        UoArms arms(false);
        std::vector<std::vector<int>> out;
        CHECK_FALSE(DsProvUo().CastOrderingCandidates(s, acts, acts, out));
    }
    {
        // The splice fallback (USER rule 5: individual-before is the fallback): the spliced Desperate in
        // front of Seething Song as a second candidate.
        UoArms arms(true);
        const GameState s3 = BoardUo(8, { kDesp, kDesp, kDesp, kSeeth, kRite });
        std::vector<Action> a3 = { CastUo(s3, kDesp, 1), CastUo(s3, kSeeth), CastUo(s3, kRite) };
        std::vector<std::vector<int>> out;
        REQUIRE(DsProvUo().CastOrderingCandidates(s3, a3, a3, out));
        REQUIRE(out.size() == 2);
        CHECK(NamesUo(a3, out[0]) == std::vector<std::string>{ kRite, kSeeth, "Desperate Ritual+s1" });
        CHECK(NamesUo(a3, out[1]) == std::vector<std::string>{ kRite, "Desperate Ritual+s1", kSeeth });
    }
}

TEST_CASE("Dragonstorm USER order: after Irencrag resolves only the closer is offered; a spent cap offers nothing")
{
    GameState s = BoardUo(4, { kApex, kRite, kMed, kStorm, kScour });
    s.casts_remaining_this_turn = 1;   // Irencrag resolved: one more spell
    {
        UoArms arms(true);
        CHECK(DsProvUo().CastUnderCastCap(s, DefUo(kStorm)));
        CHECK(DsProvUo().CastUnderCastCap(s, DefUo(kScour)));
        CHECK_FALSE(DsProvUo().CastUnderCastCap(s, DefUo(kApex)));   // never Irencrag -> Apex
        CHECK_FALSE(DsProvUo().CastUnderCastCap(s, DefUo(kRite)));   // a ritual would waste the slot
        CHECK_FALSE(DsProvUo().CastUnderCastCap(s, DefUo(kMed)));    // never after Irencrag
        // A SPENT cap is rules legality, refused by the ENGINE for every deck (CollectActions skips every cast
        // before it asks the provider, which is now consulted only with a cast left): nothing is offered.
        s.casts_remaining_this_turn = 0;
        for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
        {
            CAPTURE(a.card_name.str());
            CHECK(a.kind != Action::Kind::CastFromHand);
        }
        s.casts_remaining_this_turn = 1;
    }
    {
        UoArms arms(false);
        for (const char* n : { kStorm, kScour, kApex, kRite, kMed }) { CAPTURE(n); CHECK(DsProvUo().CastUnderCastCap(s, DefUo(n))); }
    }
}

TEST_CASE("Dragonstorm USER order: a subset whose Apex is payable only after Irencrag (the trap) is not a line")
{
    // Seven Mountains: Apex (10) cannot be paid before Irencrag (7 -> 3 + 7 = 10 only after it).
    const GameState s = BoardUo(7, { kApex, kIren });
    std::vector<Action> cands = { CastUo(s, kApex), CastUo(s, kIren) };
    const std::vector<int> sel = { 0, 1 };
    {
        UoArms arms(true);
        CHECK_FALSE(DsProvUo().OrderedSubsetRealisable(s, cands, sel));
    }
    {
        UoArms arms(false);
        CHECK(DsProvUo().OrderedSubsetRealisable(s, cands, sel));
    }
    // The golden line on five Mountains -- rituals, Apex, Irencrag, Dragonstorm -- is realisable.
    const GameState s5 = BoardUo(5, { kStorm, kIren, kApex, kSeeth, kDesp, kPyr, kRite }, 5);
    std::vector<Action> c5;
    for (const char* n : { kStorm, kIren, kApex, kSeeth, kDesp, kPyr, kRite }) { c5.push_back(CastUo(s5, n)); }
    const std::vector<int> all = { 0, 1, 2, 3, 4, 5, 6 };
    UoArms arms(true);
    CHECK(DsProvUo().OrderedSubsetRealisable(s5, c5, all));
}

TEST_CASE("Dragonstorm USER order: the payable fallback never buys payability with an illegal splice")
{
    // Two Desperate Rituals in hand, the plan casts one plain and one splicing the other. The spliced cast
    // must come FIRST (its revealed copy has to be in hand) -- it costs {2}{R}{R} and three mana cannot pay
    // it. The plain-first order pays, but only by splicing a copy that has already left the hand.
    const GameState s = BoardUo(3, { kDesp, kDesp, kStorm });
    std::vector<Action> acts = { CastUo(s, kDesp, 0), CastUo(s, kDesp, 1) };
    UoArms arms(true);
    const std::vector<int> plain_first = { 0, 1 };
    CHECK(ExactOrderFirstUnpayable(s, acts, plain_first) == 1);   // the splice is illegal there
    const std::vector<int> ord = RealisedUo(s, acts);
    CHECK(NamesUo(acts, ord) == std::vector<std::string>{ "Desperate Ritual+s1", kDesp });
    // ...and as a SUBSET it is no line: the only order that pays is the illegal one.
    CHECK_FALSE(DsProvUo().OrderedSubsetRealisable(s, acts, std::vector<int>{ 0, 1 }));
    // With four Mountains the legal order pays (spliced first: 4 -> 6, then the plain copy: 2 -> +3).
    const GameState s4 = BoardUo(4, { kDesp, kDesp, kStorm });
    std::vector<Action> a4 = { CastUo(s4, kDesp, 0), CastUo(s4, kDesp, 1) };
    CHECK(DsProvUo().OrderedSubsetRealisable(s4, a4, std::vector<int>{ 0, 1 }));
    {
        UoArms off(false);
        CHECK(DsProvUo().OrderedSubsetRealisable(s, acts, std::vector<int>{ 0, 1 }));
    }
}

TEST_CASE("Unlock-order tree on a ritual-plus-Medallion line: the nearest paying order, and an unpayable line stays refused (MTG_UO_DFS_REDUCER)")
{
    // A line holding Ruby Medallion and a ritual is in the ritual-plus-reducer domain (RitualReducerOrderDomain), so the
    // apply site's fallback (TurnSolver::UnlockPayableOrder) searches its other orders when the given one cannot pay.
    // MTG_UO_DFS_REDUCER walks them as one prefix-sharing tree instead of order by order; the answer must not move.
    // This file runs under both settings of the lever (the tree, and =0 the old search) with the same expectations.
    UoArms arms(true);
    {
        // Two Mountains, Medallion first: it spends both and Rite cannot be paid. The only order one inversion away
        // that pays is Rite -> Medallion (every Medallion-first order fails at the second cast).
        const GameState s = BoardUo(2, { kMed, kRite, kPyr, kSeeth, kScour });
        std::vector<Action> acts;
        for (const char* n : { kMed, kRite, kPyr, kSeeth, kScour }) { acts.push_back(CastUo(s, n)); }
        std::vector<int> ord = { 0, 1, 2, 3, 4 };
        CHECK(ExactOrderFirstUnpayable(s, acts, ord) == 1);
        REQUIRE(TurnSolver::UnlockPayableOrder(s, acts, ord));
        CHECK(NamesUo(acts, ord) == std::vector<std::string>{ kRite, kMed, kPyr, kSeeth, kScour });
        // The order it returns is kept as given the next time (the given order pays).
        std::vector<int> again = ord;
        CHECK_FALSE(TurnSolver::UnlockPayableOrder(s, acts, again));
        CHECK(again == ord);
    }
    {
        // One Mountain: Rite floats RR, which pays the Medallion and nothing after it; Medallion first cannot be paid;
        // Seething and Scourge are out of reach either way. No order pays, and the order is left as given.
        const GameState s = BoardUo(1, { kMed, kRite, kSeeth, kScour });
        std::vector<Action> acts;
        for (const char* n : { kMed, kRite, kSeeth, kScour }) { acts.push_back(CastUo(s, n)); }
        std::vector<int> ord = { 0, 1, 2, 3 };
        CHECK_FALSE(TurnSolver::UnlockPayableOrder(s, acts, ord));
        CHECK(ord == std::vector<int>{ 0, 1, 2, 3 });
    }
}

TEST_CASE("Unlock-order tree, any-mode: the transposition memo and the wide tree never move a verdict (MTG_UO_DFS_MEMO, MTG_UO_DFS_WIDE)")
{
    // The enumeration site asks whether SOME order of a ritual-plus-Medallion line pays. Two prefixes holding the same
    // casts in different orders often leave the same node (Rite then a Medallion-discounted Desperate, or the other
    // way round, taps the same Mountain and floats the same mana); the memo walks such a node's subtree once. Beyond 7
    // casts the tree walks the old search's single-move neighbourhood as a trie (MTG_UO_DFS_WIDE). On every board,
    // payable or not, with the given order a leaf or not, the tree -- memo on or off -- answers what the old
    // order-by-order search answers.
    UoArms arms(true);
    const std::vector<std::vector<const char*>> lines = {
        { kRite, kDesp, kPyr, kMed, kSeeth, kScour },
        { kMed, kRite, kDesp, kPyr, kSeeth, kStorm },
        { kRite, kRite, kDesp, kMed, kSeeth, kScour, kStorm },
        { kMed, kPyr, kDesp, kSeeth, kScour },
        { kMed, kRite, kDesp, kPyr, kSeeth, kRite, kScour, kStorm },           // 8 casts: the wide tree
        { kRite, kPyr, kMed, kDesp, kPyr, kSeeth, kDesp, kScour, kStorm },     // 9 casts
    };
    long long hits = 0, wide_hits = 0;
    int paid_lines = 0, unpaid_lines = 0, wide_paid = 0, wide_unpaid = 0;
    for (const auto& line : lines)
    {
        for (int m = 0; m <= 6; ++m)
        {
            std::vector<std::string> hand(line.begin(), line.end());
            const GameState s = BoardUo(m, hand);
            std::vector<Action> acts;
            for (const char* n : line) { acts.push_back(CastUo(s, n)); }
            std::vector<int> ord(acts.size());
            for (std::size_t i = 0; i < ord.size(); ++i) { ord[i] = static_cast<int>(i); }
            for (const bool include_given : { false, true })
            {
                CAPTURE(line.size());
                CAPTURE(m);
                CAPTURE(include_given);
                const TurnSolver::UoAnyTreeProbe ref = TurnSolver::UnlockOrderAnyTreeForTest(s, acts, ord, false, include_given, true);
                const TurnSolver::UoAnyTreeProbe off = TurnSolver::UnlockOrderAnyTreeForTest(s, acts, ord, false, include_given);
                const TurnSolver::UoAnyTreeProbe on  = TurnSolver::UnlockOrderAnyTreeForTest(s, acts, ord, true, include_given);
                CHECK(off.paid == ref.paid);
                CHECK(on.paid == ref.paid);
                CHECK(off.probes == 0);
                CHECK(on.hits <= on.probes);
                hits += on.hits;
                (on.paid ? paid_lines : unpaid_lines) += 1;
                if (line.size() > 7) { wide_hits += on.hits; (on.paid ? wide_paid : wide_unpaid) += 1; }
            }
        }
    }
    CHECK(hits > 0);         // the memo did skip repeated nodes
    CHECK(wide_hits > 0);    // ... in the restricted tree too
    CHECK(paid_lines > 0);   // ... on a sample holding both verdicts
    CHECK(unpaid_lines > 0);
    CHECK(wide_paid > 0);
    CHECK(wide_unpaid > 0);
}

TEST_CASE("Unlock-order tree, nearest mode: the memo before the first find never moves the nearest order (MTG_UO_DFS_MEMO_NEAREST)")
{
    // The apply site asks for the NEAREST paying order. Until a leaf pays, the nearest tree walks every live subtree in
    // full, so a node already walked from identical inputs without finding is skipped; an entry whose subtree found is
    // withdrawn, and nothing is probed after a find. Memo on or off, the tree returns the order-by-order search's
    // nearest order on every board.
    UoArms arms(true);
    const std::vector<std::vector<const char*>> lines = {
        { kRite, kDesp, kPyr, kMed, kSeeth, kScour },
        { kMed, kRite, kDesp, kPyr, kSeeth, kStorm },
        { kRite, kRite, kDesp, kMed, kSeeth, kScour, kStorm },
        { kMed, kPyr, kDesp, kSeeth, kScour },
        { kMed, kRite, kDesp, kPyr, kSeeth, kRite, kScour, kStorm },           // 8 casts: the wide tree
        { kRite, kPyr, kMed, kDesp, kPyr, kSeeth, kDesp, kScour, kStorm },     // 9 casts
    };
    long long hits = 0, hits_paid = 0;
    int paid_lines = 0, unpaid_lines = 0;
    for (const auto& line : lines)
    {
        for (int m = 0; m <= 6; ++m)
        {
            CAPTURE(line.size());
            CAPTURE(m);
            std::vector<std::string> hand(line.begin(), line.end());
            const GameState s = BoardUo(m, hand);
            std::vector<Action> acts;
            for (const char* n : line) { acts.push_back(CastUo(s, n)); }
            std::vector<int> ord(acts.size());
            for (std::size_t i = 0; i < ord.size(); ++i) { ord[i] = static_cast<int>(i); }
            const TurnSolver::UoAnyTreeProbe ref = TurnSolver::UnlockOrderAnyTreeForTest(s, acts, ord, false, false, true);
            const TurnSolver::UoAnyTreeProbe off = TurnSolver::UnlockOrderAnyTreeForTest(s, acts, ord, false, false, false, true);
            const TurnSolver::UoAnyTreeProbe on  = TurnSolver::UnlockOrderAnyTreeForTest(s, acts, ord, true, false, false, true);
            CHECK(off.paid == ref.paid);
            CHECK(on.paid == ref.paid);
            CHECK(off.order == ref.order);
            CHECK(on.order == ref.order);
            CHECK(off.probes == 0);
            hits += on.hits;
            if (on.paid) { hits_paid += on.hits; ++paid_lines; } else { ++unpaid_lines; }
        }
    }
    CHECK(hits > 0);         // the memo skipped repeated nodes
    CHECK(hits_paid > 0);    // ... in searches that went on to find a nearest order too
    CHECK(paid_lines > 0);
    CHECK(unpaid_lines > 0);
}

TEST_CASE("Unlock-order tree: the ritual total-supply bound proves only unpayable lines short (MTG_UO_RITUAL_BOUND)")
{
    // The tree's first test: if even the relaxed walk (colourless mana, each cast at its cheapest, each burst at its
    // largest, funding only the casts after it) has no schedule, no order pays and the tree is not built. It must
    // never fire on a line some order pays.
    UoArms arms(true);
    auto probe = [](int m, const std::vector<const char*>& line, bool& short_out)
    {
        std::vector<std::string> hand(line.begin(), line.end());
        const GameState s = BoardUo(m, hand);
        std::vector<Action> acts;
        for (const char* n : line) { acts.push_back(CastUo(s, n)); }
        std::vector<int> ord(acts.size());
        for (std::size_t i = 0; i < ord.size(); ++i) { ord[i] = static_cast<int>(i); }
        short_out = TurnSolver::UoRitualBoundShortForTest(s, acts, ord);
        // The reference: the given order walked, then every other order (include_given).
        return TurnSolver::UnlockOrderAnyTreeForTest(s, acts, ord, false, true, true).paid;
    };
    bool sh = false;
    // Pyretic Ritual {1}{R} -> {R}{R}{R}, then Scourge {2}{R}{R}{R}: 7 to pay against m + 3.
    CHECK_FALSE(probe(3, { kPyr, kScour }, sh));
    CHECK(sh);
    CHECK(probe(4, { kPyr, kScour }, sh));
    CHECK_FALSE(sh);
    // A Medallion in the line cuts one generic off each later red cast: 2 + 1 + 4 = 7 against m + 3.
    CHECK_FALSE(probe(3, { kMed, kPyr, kScour }, sh));
    CHECK(sh);
    CHECK(probe(4, { kMed, kPyr, kScour }, sh));
    CHECK_FALSE(sh);
    // Rite of Flame's escalation is counted at its ceiling (each Rite +1 for the other one), so on one Mountain the
    // relaxed schedule pays (1 -> 3 -> 5) where the walk does not (3 floating for a 5-mana Scourge).
    CHECK_FALSE(probe(0, { kRite, kRite, kScour }, sh));
    CHECK(sh);
    CHECK_FALSE(probe(1, { kRite, kRite, kScour }, sh));
    CHECK_FALSE(sh);
    // Sequencing: Medallion, Pyretic and Apex total 2 + 1 + 9 = 12 against 4 + 3 + 10, but Apex's ten arrives only
    // after its own nine are paid, which four Mountains and a Pyretic cannot reach.
    CHECK_FALSE(probe(4, { kMed, kPyr, kApex }, sh));
    CHECK(sh);
    // Every board and line: a short line never pays in any order.
    const std::vector<std::vector<const char*>> lines = {
        { kRite, kDesp, kPyr, kMed, kSeeth, kScour },
        { kMed, kRite, kDesp, kPyr, kSeeth, kStorm },
        { kRite, kRite, kDesp, kMed, kSeeth, kScour, kStorm },
        { kMed, kPyr, kDesp, kSeeth, kScour },
        { kMed, kPyr, kApex },
        { kPyr, kMed, kIren, kScour },
        { kSeeth, kStorm },
    };
    int shorts = 0, longs = 0;
    for (const auto& line : lines)
    {
        for (int m = 0; m <= 8; ++m)
        {
            CAPTURE(line.size());
            CAPTURE(m);
            const bool paid = probe(m, line, sh);
            if (sh) { CHECK_FALSE(paid); ++shorts; } else { ++longs; }
        }
    }
    CHECK(shorts > 0);
    CHECK(longs > 0);
}
