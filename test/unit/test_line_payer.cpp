// LINE-PAYER STEP 1b (the line payer, src/ai/LinePayProbe.h): the live line backtracker inside the one applier.
// docs/design/line-payer-plan-2026-12-24.md, logs/line-payer/step1b-report.md.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/EngineFlags.h"
#include "ai/HeuristicArm.h"
#include "ai/LinePayProbe.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/PlayReplyTape.h"
#include "core/SpellEffects.h"
#include "core/WorkCounters.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
void EnsureCardsLP()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
const CardDefinition& DefLP(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}
void PutLP(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card = DefLP(name).card;
    p.card.m_number = number;
    p.controller_index = 0;
    p.owner_index = 0;
    s.battlefield.push_back(p);
}
// The probe's worked Remote Farm strand (test_angels_cast_order.cpp's zero-surplus case): Remote Farm ({T},
// remove a depletion counter: {W}{W}) + Seraph Sanctuary ({C}), the line Sol Ring > Righteous Valkyrie {2}{W} >
// Lightstall Inquisitor {W}. The per-cast payer pays Righteous's {2} off the Farm's second {W} and would drop
// Lightstall for mana; the line payer re-chooses the payment.
GameState FarmBoard(const AngelsProvider& prov)
{
    EnsureCardsLP();
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 5;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.m_provider = &prov;
    PutLP(s, "Seraph Sanctuary", 1);
    PutLP(s, "Remote Farm", 9);
    Counter dep; dep.type = Counter::Type::Depletion; dep.count = 2;
    s.battlefield.back().counters.Add(dep);
    int h = 20;
    for (const char* n : { "Lightstall Inquisitor", "Righteous Valkyrie", "Sol Ring" })
    {
        Card c = DefLP(n).card;
        c.m_number = h++;
        s.players[0].hand.push_back(c);
    }
    for (int k = 0; k < 20; ++k)
    {
        Card c = DefLP("Plains").card;
        c.m_number = 100 + k;
        s.players[0].library.push_back(c);
    }
    return s;
}
TurnSolver::Plan FarmPlan(const GameState& s)
{
    TurnSolver::Plan plan;
    plan.land_decided = true;
    for (int i = 0; i < static_cast<int>(s.players[0].hand.size()); ++i)
    {
        const std::string n = s.players[0].hand[i].m_name.str();
        Action a;
        a.kind = Action::Kind::CastFromHand;
        a.card_name = n;
        a.def = &DefLP(n);
        a.cost = EffectiveSpellCost(DefLP(n), s);
        a.hand_index = i;
        plan.actions.push_back(a);
    }
    return plan;
}
// Pins the Angels order and the (bookkeeping-only) line-keep slots off for one test; restores them on exit.
struct ArmLP
{
    ArmLP()
    {
        heurarm::t_arm[heurarm::ANGELS_ORDER] = 1;
        heurarm::t_arm[heurarm::ANGELS_GIADA_M2] = 0;
        heurarm::t_arm[heurarm::LINE_KEEP_ROCK] = 0;
        heurarm::t_arm[heurarm::LINE_KEEP_CRIT] = 0;
    }
    ~ArmLP()
    {
        for (int k : { heurarm::ANGELS_ORDER, heurarm::ANGELS_GIADA_M2, heurarm::LINE_KEEP_ROCK, heurarm::LINE_KEEP_CRIT })
        { heurarm::t_arm[k] = -1; }
    }
};
std::vector<int> BoardNums(const GameState& s)
{
    std::vector<int> v;
    for (const Permanent& p : s.battlefield) { v.push_back(p.card.m_number); v.push_back(p.tapped ? 1 : 0); }
    return v;
}
}   // namespace

TEST_CASE("Line payer: a stranded Remote Farm line is realised in the search's apply and in the real apply")
{
    static const AngelsProvider prov;
    // The search's apply (a copy, no decision context): the whole line is cast, in the plan's order.
    GameState searched;
    {
        ArmLP arm;
        searched = FarmBoard(prov);
        TurnSolver::ApplyPlan(searched, FarmPlan(searched), /*is_pre_combat=*/true);
        CHECK(searched.players[0].hand.empty());
        CHECK(searched.spells_cast_this_turn == 3);
    }
    // The REAL apply (AIEngine::TakeTurn's board, context 2): the same applier realises the same line, so the
    // real game ends on the board the search scored.
    {
        ArmLP arm;
        GameState real = FarmBoard(prov);
        linepay::CtxScope ctx(real, 2);
        TurnSolver::ApplyPlanLive(real, FarmPlan(real), /*is_pre_combat=*/true, nullptr, false, 0, false, nullptr,
                                  nullptr);
        CHECK(real.players[0].hand.empty());
        CHECK(BoardNums(real) == BoardNums(searched));
        CHECK(real.floating_mana.Total() == searched.floating_mana.Total());
    }
}

TEST_CASE("Line payer: a line no payment pays in the given order is still dropped (no permuted order)")
{
    static const AngelsProvider prov;
    ArmLP arm;
    GameState s = FarmBoard(prov);
    // Remove the Sanctuary: Sol Ring cannot be paid by anything but the Farm, and the rest of the line cannot follow.
    s.battlefield.erase(s.battlefield.begin());
    TurnSolver::ApplyPlan(s, FarmPlan(s), /*is_pre_combat=*/true);
    CHECK(!s.players[0].hand.empty());
}

// STEP 1c A: the payability walks run the same backtracker (LinePayProbe.h, WalkLinePay). OrderPaysSequentially is the
// enumeration's sequential walk (SeqWalkFixedOrder) over the line in the applier's order (Sol Ring > Righteous Valkyrie
// > Lightstall Inquisitor): it agrees with the live apply above.
TEST_CASE("Line payer: the sequential payability walk agrees with the live apply on the stranded Remote Farm line")
{
    static const AngelsProvider prov;
    const std::vector<int> order = { 2, 1, 0 };   // the hand is Lightstall, Righteous, Sol Ring
    {
        ArmLP arm;
        GameState s = FarmBoard(prov);
        const TurnSolver::Plan plan = FarmPlan(s);
        CHECK(TurnSolver::OrderPaysSequentially(s, plan.actions, order));
        // Without the Sanctuary nothing pays the line in this order: the walk still refuses it.
        GameState t = FarmBoard(prov);
        t.battlefield.erase(t.battlefield.begin());
        CHECK_FALSE(TurnSolver::OrderPaysSequentially(t, FarmPlan(t).actions, order));
    }
}

// STEP 1c, NC SOUNDNESS OF A RESTART (USER 2026-12-24: "we cannot really look forward and then decide after if we can
// roll back. We need to make the tricky payment decision before we reveal the new cards." and "Importantly we cannot
// look at our actual future first."). The Remote Farm line paid cast by cast through the line payer's frame, with a
// hidden-information event (a library draw) between Righteous Valkyrie and the stranded Lightstall Inquisitor. Under
// the non-clairvoyant guard the payments made before the draw are not re-chosen after it, so no restart is triggered;
// the decision and the pre-event payments are the same whatever the hidden library order is. Clairvoyant: the restart
// fires as in the apply above. Without the event the NC guard restarts too (deciding after = deciding before).
namespace
{
struct PaidLine
{
    bool restarted = false;
    std::vector<int> board_after_pre_event;
};
PaidLine PayFarmLine(bool nc, bool draw_between, bool reverse_library)
{
    static const AngelsProvider prov;
    ArmLP arm;
    linepay::t_nc_force = nc ? 1 : 0;
    GameState s = FarmBoard(prov);
    // Two hidden orders of the same library: an Island on top of twenty Plains, or at the bottom.
    {
        Library l;
        Card island = DefLP("Island").card;
        island.m_number = 500;
        if (reverse_library) { l.push_back(island); }
        for (int k = 0; k < 20; ++k) { Card c = DefLP("Plains").card; c.m_number = 100 + k; l.push_back(c); }
        if (!reverse_library) { l.push_back(island); }
        s.players[0].library = std::move(l);
    }
    auto& lib = s.players[0].library;
    const GameState entry = s;
    PaidLine out;
    linepay::LiveScope live(true);
    live.SetEntry(&entry);
    linepay::FrameScope frame(s, true, nullptr);
    auto pay = [&](const char* name) -> bool
    {
        const CardDefinition& d = DefLP(name);
        const ManaCost bill = EffectiveSpellCost(d, s);
        linepay::CastPre(s, bill, d.card.IsCreature(), d.card, 0, 0, name, nullptr, -1);
        const bool ok = TapForCostDirect(s, bill, d.card.IsCreature());
        linepay::CastPost(s, ok);
        if (ok)
        {
            for (std::size_t i = 0; i < s.players[0].hand.size(); ++i)
            {
                if (s.players[0].hand[i].m_name != name) { continue; }
                Permanent p;
                p.card = s.players[0].hand[i];
                p.controller_index = 0;
                p.owner_index = 0;
                p.entered_this_turn = true;
                s.battlefield.push_back(p);
                s.players[0].hand.erase(s.players[0].hand.begin() + static_cast<std::ptrdiff_t>(i));
                break;
            }
        }
        return ok;
    };
    try
    {
        REQUIRE(pay("Sol Ring"));
        REQUIRE(pay("Righteous Valkyrie"));
        out.board_after_pre_event = BoardNums(s);
        if (draw_between)
        {
            s.players[0].hand.push_back(lib.DrawTop());
        }
        const bool paid_last = pay("Lightstall Inquisitor");   // outside CHECK: doctest would swallow the Restart
        CHECK_FALSE(paid_last);                                // the native payer strands it
    }
    catch (const linepay::Restart&) { out.restarted = true; }
    linepay::t_nc_force = -1;
    return out;
}
}   // namespace

TEST_CASE("Line payer NC guard: no restart past a hidden-information event, independent of the hidden order")
{
    const PaidLine a = PayFarmLine(/*nc=*/true, /*draw_between=*/true, /*reverse_library=*/false);
    const PaidLine b = PayFarmLine(/*nc=*/true, /*draw_between=*/true, /*reverse_library=*/true);
    CHECK_FALSE(a.restarted);
    CHECK(a.restarted == b.restarted);
    CHECK(a.board_after_pre_event == b.board_after_pre_event);
    // No event since the entry: deciding after equals deciding before, so the NC guard restarts as clairvoyant does.
    CHECK(PayFarmLine(/*nc=*/true, /*draw_between=*/false, false).restarted);
    // Clairvoyant: the information set includes the library, so the restart fires past the draw (unchanged play).
    CHECK(PayFarmLine(/*nc=*/false, /*draw_between=*/true, false).restarted);
}

// HASTE AS PART OF THE LINE (MTG_LINE_PAYER_HASTE, LinePayProbe.h). NivMizzetCombo s8500105 gi104 T3, the board where
// standing PREPAY_FLOAT_POOL down (MTG_LINE_PAYER_DROP bit 32) cost a turn even at --depth 8 --budget-ms 0: Sulfur Falls,
// Ferrous Lake, a fresh Cascade Bluffs and an unsick Generator Servant #12; the line cracks #12 ({C}{C}, tagged), then
// Tandem Lookout {2}{U} and Generator Servant #13 {1}{R}. Every land is needed (5 mana from {C}{C} + Falls + Lake fed +
// Bluffs). Per cast, Lookout takes one tagged {C} and its {1} drains the second off the float, so Servant #13 pays but
// arrives without haste: one attacker and one Tandem draw fewer. The whole-turn float prepay that once kept both was
// deleted (2026-12-27); the line backtracker must: the strand runs it, and its SET ASIDE move keeps the tag on the {C}
// it holds back.
namespace
{
GameState NivHasteBoard()
{
    EnsureCardsLP();
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 3;
    s.game_seed = 8500105;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.players[0].lands_played_this_turn = 1;
    PutLP(s, "Sulfur Falls", 56);
    PutLP(s, "Ferrous Lake", 11);
    PutLP(s, "Cascade Bluffs", 4);
    s.battlefield.back().entered_this_turn = true;
    PutLP(s, "Generator Servant", 12);
    for (const auto& [n, num] : { std::make_pair("Tandem Lookout", 57), std::make_pair("Generator Servant", 13) })
    {
        Card c = DefLP(n).card;
        c.m_number = num;
        s.players[0].hand.push_back(c);
    }
    for (int k = 0; k < 10; ++k)
    {
        Card c = DefLP("Island").card;
        c.m_number = 300 + k;
        s.players[0].library.push_back(c);
    }
    return s;
}
// The plan that cracks Servant #12 and casts Tandem Lookout, then Servant #13 (the casts put in that order).
TurnSolver::Plan NivHastePlan(const GameState& s)
{
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    for (const TurnSolver::Plan& p : plans)
    {
        if (!p.land_to_play.empty()) { continue; }
        bool crack = false;
        std::vector<std::size_t> casts;
        for (std::size_t i = 0; i < p.actions.size(); ++i)
        {
            const Action& a = p.actions[i];
            if (a.kind == Action::Kind::SacForMana && a.sac_source_id == 12) { crack = true; }
            if (a.kind == Action::Kind::CastFromHand) { casts.push_back(i); }
        }
        if (!crack || casts.size() != 2) { continue; }
        TurnSolver::Plan q = p;
        if (q.actions[casts[0]].card_name.str() != "Tandem Lookout") { std::swap(q.actions[casts[0]], q.actions[casts[1]]); }
        if (q.actions[casts[0]].card_name.str() != "Tandem Lookout") { continue; }
        return q;
    }
    FAIL("no plan cracks Servant #12 and casts Tandem Lookout and Servant #13");
    return TurnSolver::Plan{};
}
const Permanent* FindLP(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}
}   // namespace

TEST_CASE("Line payer haste: both creatures of the Servant line keep their haste")
{
    REQUIRE(linepay::HasteOn());
    // The line payer, the search's apply: the haste strand is realised, both creatures hasty.
    GameState searched;
    {
        searched = NivHasteBoard();
        TurnSolver::ApplyPlan(searched, NivHastePlan(searched), /*is_pre_combat=*/true);
        REQUIRE(FindLP(searched, 57) != nullptr);
        REQUIRE(FindLP(searched, 13) != nullptr);
        CHECK(FindLP(searched, 57)->temp_haste);
        CHECK(FindLP(searched, 13)->temp_haste);
        CHECK(searched.players[0].hand.empty());
    }
    // ... and the REAL apply (the same applier on the game's board) ends on the same board.
    {
        GameState real = NivHasteBoard();
        const TurnSolver::Plan plan = NivHastePlan(real);
        linepay::CtxScope ctx(real, 2);
        TurnSolver::ApplyPlanLive(real, plan, /*is_pre_combat=*/true, nullptr, false, 0, false, nullptr, nullptr);
        REQUIRE(FindLP(real, 13) != nullptr);
        CHECK(FindLP(real, 13)->temp_haste);
        CHECK(BoardNums(real) == BoardNums(searched));
    }
}


// THE HOOK-A VERDICT MEMO (MTG_LINE_PAYER_MEMO, LinePayProbe.h): a negative verdict of the backtrack is served from a
// per-game memo on a repeat of an equal input. The node cap pinned to 1 makes the Remote Farm line (whose root bound
// passes) a CAPPED verdict -- a negative the memo keeps -- so the case is deterministic. The served verdict must be the
// one a fresh backtrack returns (same board as with the memo off; the verify mode recomputes every hit with no
// mismatch), a different input (the default cap: the line is realised) must not be served it, and the memo is emptied
// at every game start.
TEST_CASE("Line payer memo: a repeated negative verdict equals the fresh one, a different input is not served, cleared per game")
{
    static const AngelsProvider prov;
    ArmLP arm;
    struct Unpin { ~Unpin() { linepay::MemoForceForTest(-1, -1); linepay::NodeCapForceForTest(0); } } unpin;
    auto apply = [](GameState s)
    {
        TurnSolver::ApplyPlan(s, FarmPlan(s), /*is_pre_combat=*/true);
        return s;
    };
    linepay::NodeCapForceForTest(1);
    // Memo off: the fresh (capped) verdict's board -- Lightstall Inquisitor dropped, as with the line payer off.
    linepay::MemoForceForTest(0, 0);
    TurnSolver::ClearPerGameCaches();
    const GameState fresh = apply(FarmBoard(prov));
    REQUIRE(fresh.players[0].hand.size() == 1);
    // Memo on: the first apply stores the verdict, the second is served it, on the same board as the fresh one.
    linepay::MemoForceForTest(1, 0);
    TurnSolver::ClearPerGameCaches();
    const linepay::MemoCounts c0 = linepay::MemoCountsForTest();
    CHECK(c0.entries == 0);
    const GameState first = apply(FarmBoard(prov));
    const linepay::MemoCounts c1 = linepay::MemoCountsForTest();
    CHECK(c1.stores > c0.stores);
    CHECK(c1.entries > 0);
    const GameState second = apply(FarmBoard(prov));
    const linepay::MemoCounts c2 = linepay::MemoCountsForTest();
    CHECK(c2.hits > c1.hits);
    CHECK(c2.stores == c1.stores);
    for (const GameState* g : { &first, &second })
    {
        CHECK(BoardNums(*g) == BoardNums(fresh));
        CHECK(g->players[0].hand.size() == fresh.players[0].hand.size());
        CHECK(g->floating_mana.Total() == fresh.floating_mana.Total());
    }
    // Verify mode: every hit is recomputed; the recomputed verdict is the memoised one.
    linepay::MemoForceForTest(1, 1);
    const GameState checked = apply(FarmBoard(prov));
    const linepay::MemoCounts c3 = linepay::MemoCountsForTest();
    CHECK(c3.verified > c2.verified);
    CHECK(c3.mismatches == c2.mismatches);
    CHECK(BoardNums(checked) == BoardNums(fresh));
    // A different input -- the default cap, part of the key -- is not served the stored verdict: the line is realised.
    linepay::MemoForceForTest(1, 0);
    linepay::NodeCapForceForTest(0);
    const GameState realised = apply(FarmBoard(prov));
    CHECK(realised.players[0].hand.empty());
    // A new game starts on an empty memo: the same apply misses and stores again.
    linepay::NodeCapForceForTest(1);
    TurnSolver::ClearPerGameCaches();
    CHECK(linepay::MemoCountsForTest().entries == 0);
    const linepay::MemoCounts c4 = linepay::MemoCountsForTest();
    (void)apply(FarmBoard(prov));
    const linepay::MemoCounts c5 = linepay::MemoCountsForTest();
    CHECK(c5.hits == c4.hits);
    CHECK(c5.stores > c4.stores);
}

// THE KNOWN REST OF A LINE AT A CAST THAT CANNOT RESTART (MTG_LINE_PAYER_ONECAST, LinePayProbe.h). The Remote Farm line
// after Sol Ring has resolved (off the Seraph Sanctuary): Righteous Valkyrie {2}{W}, then Lightstall Inquisitor {W}, paid
// in an apply that cannot restart (a one-cast plan's continuation, NivMizzetCombo s8600291 gi290's shape). The per-cast
// payer takes the Farm's {W}{W} for Righteous and strands Lightstall's {W}; the forward demand pays Righteous so that the
// known rest stays payable. It reads only the line's known casts and the board, so the payment is the same whatever the
// library order, under the NC guard or not.
namespace
{
struct OneCastPaid
{
    bool applied = false, paid = false, rest_payable = false;
    std::vector<int> board;
};
OneCastPaid PayRighteousOneCast(int onecast, int nc, bool reverse_library)
{
    static const AngelsProvider prov;
    ArmLP arm;
    struct Force
    {
        Force(int oc, int n) { linepay::t_onecast_force = oc; linepay::t_nc_force = n; }
        ~Force() { linepay::t_onecast_force = -1; linepay::t_nc_force = -1; }
    } force(onecast, nc);
    GameState s = FarmBoard(prov);
    if (reverse_library)
    {
        // Put an Island on top: a different hidden order (the demand must not read it).
        Card c = DefLP("Island").card;
        c.m_number = 200;
        s.players[0].library.insert(s.players[0].library.begin(), c);
    }
    // Sol Ring resolved, paid by the Sanctuary.
    auto& hand = s.players[0].hand;
    hand.erase(std::remove_if(hand.begin(), hand.end(), [](const Card& c) { return c.m_name == "Sol Ring"; }), hand.end());
    PutLP(s, "Sol Ring", 22);
    s.battlefield[0].tapped = true;   // Seraph Sanctuary
    std::vector<Action> line;
    for (const char* n : { "Righteous Valkyrie", "Lightstall Inquisitor" })
    {
        Action a;
        a.kind = Action::Kind::CastFromHand;
        a.card_name = n;
        a.def = &DefLP(n);
        a.cost = EffectiveSpellCost(DefLP(n), s);
        line.push_back(a);
    }
    const Card rv = *std::find_if(hand.begin(), hand.end(), [](const Card& c) { return c.m_name == "Righteous Valkyrie"; });
    OneCastPaid out;
    {
        linepay::LiveScope live(false);                        // an apply that cannot restart
        linepay::FrameScope frame(s, /*is_pre_combat=*/true, nullptr);
        LineSeqScope lsq(line);
        NoteLineSeqCast(DefLP("Righteous Valkyrie"));          // the cast site's step
        SpellSubtypePayScope sub(&rv);
        const ManaCost bill = EffectiveSpellCost(DefLP("Righteous Valkyrie"), s);
        out.applied = linepay::OneCastPay(s, bill, /*for_creature=*/true, rv, 0, out.paid);
        if (!out.applied) { out.paid = TapForCostDirect(s, bill, /*for_creature=*/true); }
    }
    hand.erase(std::remove_if(hand.begin(), hand.end(), [](const Card& c) { return c.m_name == "Righteous Valkyrie"; }),
               hand.end());
    out.board = BoardNums(s);
    out.board.push_back(static_cast<int>(s.floating_mana.Total()));
    GameState t = s;
    out.rest_payable = TapForCostDirect(t, EffectiveSpellCost(DefLP("Lightstall Inquisitor"), t), /*for_creature=*/true);
    return out;
}
}   // namespace

TEST_CASE("Line payer one-cast demand: a cast that cannot restart keeps the known rest of its line payable")
{
    // Off: the defect, pinned (the per-cast payer strands Lightstall Inquisitor's {W}).
    const OneCastPaid off = PayRighteousOneCast(0, 0, false);
    REQUIRE(off.paid);
    CHECK_FALSE(off.applied);
    CHECK_FALSE(off.rest_payable);
    // On: Righteous is paid so that the rest pays.
    const OneCastPaid on = PayRighteousOneCast(1, 0, false);
    REQUIRE(on.paid);
    CHECK(on.applied);
    CHECK(on.rest_payable);
    // Under the NC guard it pays the same, and the hidden library order changes nothing.
    const OneCastPaid nc_a = PayRighteousOneCast(1, 1, false);
    const OneCastPaid nc_b = PayRighteousOneCast(1, 1, true);
    CHECK(nc_a.applied);
    CHECK(nc_a.rest_payable);
    CHECK(nc_a.board == on.board);
    CHECK(nc_a.board == nc_b.board);
}

// HUMAN REPLIES ACROSS A RESTART (core/PlayReplyTape.h). The retried attempt gets the replies already given, prompt by
// prompt; the first different prompt is asked again and drops the rest. Outside a restartable apply every prompt is asked.
TEST_CASE("Line payer restart: human replies are re-used in order until the question changes")
{
    EnsureCardsLP();
    GameState s;
    PutLP(s, "Plains", 1);
    int asked = 0;
    DigChooser dig = [&](const GameState&, int, const std::string&, const std::vector<Card>&, const std::vector<int>&, int)
    { return 10 + asked++; };
    BounceChooser bounce = [&](const GameState&, int, const std::string&, const std::vector<int>&, int)
    { return 100 + asked++; };
    TapeReplies(dig, "dig", false);
    TapeReplies(bounce, "bounce", true);
    const std::vector<Card> cards{ DefLP("Island").card };
    {
        PlayReplyScope apply;
        CHECK(dig(s, 0, "A", cards, { 0 }, 0) == 10);
        CHECK(dig(s, 0, "A", cards, { 0 }, 0) == 11);   // the same question twice in one attempt is two replies
        CHECK(bounce(s, 0, "K", { 0 }, 0) == 102);
        apply.Rewind();
        CHECK(dig(s, 0, "A", cards, { 0 }, 0) == 10);
        {
            PlayReplyScope nested;                       // a nested apply rewinds to its own start only
            CHECK(dig(s, 0, "A", cards, { 0 }, 0) == 11);
            nested.Rewind();
            CHECK(dig(s, 0, "A", cards, { 0 }, 0) == 11);
        }
        s.battlefield[0].tapped = true;                  // other lands paid: still the same question
        CHECK(bounce(s, 0, "K", { 0 }, 0) == 102);
        CHECK(asked == 3);
        apply.Rewind();
        CHECK(dig(s, 0, "A", cards, { 0 }, 0) == 10);
        CHECK(dig(s, 0, "B", cards, { 0 }, 0) == 13);    // a new question is asked, and the old third reply is gone
        CHECK(bounce(s, 0, "K", { 0 }, 0) == 104);
        apply.Rewind();
        CHECK(dig(s, 0, "A", cards, { 0 }, 0) == 10);
        CHECK(dig(s, 0, "B", cards, { 0 }, 0) == 13);
        PutLP(s, "Plains", 2);                           // index 0 of another board is another question
        CHECK(bounce(s, 0, "K", { 0 }, 0) == 105);
    }
    CHECK(dig(s, 0, "A", cards, { 0 }, 0) == 16);        // no apply open: nothing recorded, nothing re-used
    CHECK(dig(s, 0, "A", cards, { 0 }, 0) == 17);
    CHECK(t_play_reply_tape.entries.empty());
}

// THE HUMAN MENU'S DROP PROBE (linepay::MenuProofScope): the node cap binds inside the scope even without a play budget,
// and a verdict it cut short is flagged, so the menu reports no drop it did not prove. Outside the scope (the commit's
// own apply) an unbudgeted backtrack is uncapped as before.
TEST_CASE("Line payer: a menu probe is bounded without a budget and says when its drop is unproven")
{
    static const AngelsProvider prov;
    ArmLP arm;
    UnbudgetedPlayScope unbudgeted(true);
    linepay::MemoClearPerGame();
    struct Unpin { ~Unpin() { linepay::NodeCapForceForTest(0); linepay::MemoClearPerGame(); } } unpin;
    linepay::NodeCapForceForTest(1);
    for (int pass = 0; pass < 2; ++pass)   // the second pass is served by the memo: still unproven
    {
        const linepay::MenuProofScope proof(true);
        GameState s = FarmBoard(prov);
        TurnSolver::ApplyPlan(s, FarmPlan(s), /*is_pre_combat=*/true);
        CHECK(s.players[0].hand.size() == 1);
        CHECK(proof.Unproven());
    }
    {
        const linepay::MenuProofScope off(false);
        GameState s = FarmBoard(prov);
        TurnSolver::ApplyPlan(s, FarmPlan(s), /*is_pre_combat=*/true);
        CHECK(s.players[0].hand.empty());     // the same cap pinned, not in a menu probe: uncapped, realised
        CHECK_FALSE(off.Unproven());
    }
    linepay::NodeCapForceForTest(0);
    {
        const linepay::MenuProofScope proof(true);
        GameState s = FarmBoard(prov);
        TurnSolver::ApplyPlan(s, FarmPlan(s), /*is_pre_combat=*/true);
        CHECK(s.players[0].hand.empty());     // the shipped cap is far above what this line needs
        CHECK_FALSE(proof.Unproven());
    }
}

// THE REALISED HALF OF THE MEMO: a realised walk is served from the memo on a repeat of an equal input, with the same
// board, the same hand and the same work counted as the fresh walk.
TEST_CASE("Line payer memo: a repeated realised line is served with the same payments and the same counted work")
{
    static const AngelsProvider prov;
    ArmLP arm;
    struct Unpin { ~Unpin() { linepay::MemoForceForTest(-1, -1); } } unpin;
    auto apply = [](long long& pays)
    {
        GameState s = FarmBoard(prov);
        const long long n0 = workctr::t_n[workctr::kPay];
        TurnSolver::ApplyPlan(s, FarmPlan(s), /*is_pre_combat=*/true);
        pays = workctr::t_n[workctr::kPay] - n0;
        return s;
    };
    long long pf = 0, p = 0;
    linepay::MemoForceForTest(0, 0);
    TurnSolver::ClearPerGameCaches();
    (void)apply(pf);
    const GameState fresh = apply(pf);
    REQUIRE(fresh.players[0].hand.empty());
    linepay::MemoForceForTest(1, 0);
    TurnSolver::ClearPerGameCaches();
    const linepay::MemoCounts c0 = linepay::MemoCountsForTest();
    for (int i = 0; i < 4; ++i) { (void)apply(p); }   // stored, then walked until its counted work settles
    const GameState served = apply(p);
    const linepay::MemoCounts c1 = linepay::MemoCountsForTest();
    CHECK(c1.win_stores > c0.win_stores);
    CHECK(c1.win_hits > c0.win_hits);
    CHECK(served == fresh);
    CHECK(p == pf);
    linepay::MemoForceForTest(1, 1);   // every hit recomputed: the same path
    (void)apply(p);
    const linepay::MemoCounts c2 = linepay::MemoCountsForTest();
    CHECK(c2.verified > c1.verified);
    CHECK(c2.mismatches == c1.mismatches);
}

// DOOMED BOARDS (LinePayProbe.cpp GenEnum::Doomed): leaving them out changes no payment the enumeration yields, in order,
// with bounce lands (two units a tap), a filter (its feed eats the float), a Treasure and mana already floating.
TEST_CASE("Line payer enumeration: the dominated pre-taps left out change no payment yielded")
{
    EnsureCardsLP();
    static const AngelsProvider prov;
    const std::vector<std::vector<std::string>> boards = {
        { "Azorius Chancery", "Simic Growth Chamber", "Island", "Forest" },
        { "Azorius Chancery", "Sol Ring", "Cascade Bluffs", "Island", "Plains" },
        { "Simic Growth Chamber", "Sol Ring", "Cascade Bluffs", "Plains", "Forest", "Forest" },
    };
    long long tried_all = 0, tried_cut = 0;
    for (const auto& b : boards)
    {
        for (int f = 0; f < 4; ++f)
        {
            for (int k = 0; k < 4; ++k)
            {
                GameState s;
                s.active_player_index = 0;
                s.turn_number = 5;
                s.players[0].life = s.players[1].life = 20;
                s.m_provider = &prov;
                int n = 1;
                for (const std::string& c : b) { PutLP(s, c, n++); }
                s.floating_mana.blue = f; s.floating_mana.green = f / 2; s.floating_mana.white = f == 3 ? 1 : 0;
                ManaCost bill;
                bill.generic = k; bill.blue = k % 2; bill.white = k == 2 ? 1 : 0; bill.green = k == 3 ? 1 : 0;
                if (bill.ManaValue() == 0) { continue; }
                int all = 0, cut = 0;
                const auto a = linepay::PaymentsForTest(s, bill, false, all);
                const auto c = linepay::PaymentsForTest(s, bill, true, cut);
                CHECK(a == c);
                CHECK(cut <= all);
                tried_all += all; tried_cut += cut;
            }
        }
    }
    CHECK(tried_cut < tried_all);
}
