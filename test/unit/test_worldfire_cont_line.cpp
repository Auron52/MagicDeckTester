// Worldfire APPLY-DROP, mana-clean gate claude-queue-20261128a (gi 35000-60999: 787 APPLY-DROP, 363 APPLY-DROP-ORDER):
// three reach gaps of the line-aware payer rungs, each its own lever (EngineFlags.h; all DEFAULT ON, =0 byte-identical).
//   MTG_LINE_KEEP_SEQ_WALK -- the line-keep rung judged the rest of a ritual chain as ONE summed bill, so its amount and
//                             joint pre-tests refused every repair whose rest is paid by the rest's own rituals.
//   MTG_CONT_LINE_KEEP     -- a breakpoint continuation's cast section bound its hold but not the rung's seed.
//   MTG_CONT_LINE_SEQ      -- ...nor its casts in order, so the owed-float keep never reached a continuation's casts.
#include <doctest/doctest.h>

#include "ai/LinePayProbe.h"
#include "ai/HeuristicArm.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace
{
void EnsureCardsWcl()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefWcl(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Permanent& PutWcl(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card             = DefWcl(name).card;
    p.card.m_number    = number;
    p.controller_index = 0;
    p.owner_index      = 0;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

Card CardWcl(const std::string& name, int number)
{
    Card c     = DefWcl(name).card;
    c.m_number = number;
    return c;
}

struct ArmWcl
{
    heurarm::Slot slot;
    ArmWcl(heurarm::Slot s, bool on) : slot(s) { heurarm::t_arm[s] = on ? 1 : 0; }
    ~ArmWcl() { heurarm::t_arm[slot] = -1; }
};

Action CastWcl(const GameState& s, const std::string& n)
{
    Action a;
    a.kind      = Action::Kind::CastFromHand;
    a.card_name = n;
    a.def       = &DefWcl(n);
    a.cost      = EffectiveSpellCost(DefWcl(n), s);
    return a;
}

GameState BaseWcl(int turn)
{
    EnsureCardsWcl();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = turn;
    s.players[0].life = s.players[1].life = gamesetup::StartingLife();
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < 20; ++k) { s.players[0].library.push_back(CardWcl(k % 2 ? "Island" : "Mountain", 900 + k)); }
    return s;
}

// Pay `line` in order as a cast section does: each cast steps the bound sequence (NoteLineSeqCast) and the noncreature
// count, pays under the cast's own scope, comes off the hold, and a ritual's float lands. True when every cast pays.
bool PayCastsWcl(GameState& s, const std::vector<Action>& line)
{
    int num = 40;
    for (const Action& a : line)
    {
        const CardDefinition& d = DefWcl(a.card_name.str());
        const Card c = CardWcl(a.card_name.str(), num++);
        const ManaCost cost = EffectiveSpellCost(d, s);
        NoteLineNoncreatureCast(d);
        NoteLineSeqCast(d);
        {
            SpellSubtypePayScope pay(&c);
            if (!TapForCostDirect(s, cost, /*for_creature=*/d.card.IsCreature())) { return false; }
        }
        SubManaCost(g_line_unpaid_cost, cost);
        if (d.params.ritual_floating_mana > 0) { s.floating_mana.red += d.params.ritual_floating_mana; }
    }
    return true;
}

// The main plan's seeds (ApplyPlanDirect / AIEngine::TakeTurn), then the line paid in order.
bool PayMainLineWcl(GameState& s, const std::vector<Action>& line)
{
    LineUnpaidCostScope luc(LineCastCostTotal(line));
    const int credit = LineReducerCredit(s, line);
    const int bound = LineKeepBound(line);
    LineReducerCreditScope lrc(credit, (credit > 0 || bound) ? LineNoncreatureMv(line) : 0, bound);
    LineNoncreatureLeftScope lnl(LineNoncreatureLeftCount(line));
    LineSeqScope lsq(line);
    return PayCastsWcl(s, line);
}

// A breakpoint continuation's cast section, as both apply worlds bind it: the invoking line's scopes (its opener
// already paid and off the hold), then the continuation's own hold (ContinuationLineOwed) and its seeds
// (BindContinuationLineSeeds), then the continuation's casts in order.
bool PayContinuationWcl(GameState& s, const std::vector<Action>& invoker, const std::vector<Action>& cont)
{
    LineUnpaidCostScope luc(LineCastCostTotal(invoker));
    LineReducerCreditScope lrc(0, LineNoncreatureMv(invoker), LineKeepBound(invoker));
    LineSeqScope lsq(invoker);
    for (const Action& a : invoker)
    {
        NoteLineSeqCast(DefWcl(a.card_name.str()));
        SubManaCost(g_line_unpaid_cost, a.cost);
    }
    LineUnpaidCostScope cont_luc(ContinuationLineOwed(s, g_line_unpaid_cost, &invoker, cont));
    std::optional<LineReducerCreditScope> cont_lrc;
    std::optional<LineSeqScope> cont_lsq;
    BindContinuationLineSeeds(s, cont, cont_lrc, cont_lsq);
    return PayCastsWcl(s, cont);
}
}   // namespace

// Worldfire s30035046 gi35046 T4 m1 {Seething Song, Seething Song, Irencrag Feat, Ponder}: Steam Vents, Mercadian Bazaar
// (two storage counters), Saprazzan Skerry (two depletion counters, {U}{U} a tap). The greedy pays the first Song with
// Vents' {R} and Skerry's {U}{U} (a storage land taps last), and Ponder has no {U}. The crit rung's gate passes (Vents
// and Skerry are together the board's blue), but its summed joint -- this {2}{R} plus the rest {2}{R} + {1}{R}{R}{R} +
// {U}, net of this Song's five -- reads 6 on a 5-mana board, so it never tried a repair. In order the rest pays: the
// Bazaar's {R}{R} and Skerry pay the first Song and float a {U}, the second Song and Irencrag pay off the red they make.
TEST_CASE("Worldfire cont line: s30035046 T4 -- the walk judges a ritual chain's rest in order (MTG_LINE_KEEP_SEQ_WALK)")
{
    linepay::LiveForce native(0);   // the line-keep rung: retired under the line payer outside NC (LinePayProbe.h DropBit)
    GameState s0 = BaseWcl(4);
    PutWcl(s0, "Steam Vents", 54);
    PutWcl(s0, "Mercadian Bazaar", 20).storage_counters = 2;
    PutWcl(s0, "Saprazzan Skerry", 43).counters.Add(Counter::Type::Depletion, 2);
    const std::vector<Action> line = { CastWcl(s0, "Seething Song"), CastWcl(s0, "Seething Song"),
                                       CastWcl(s0, "Irencrag Feat"), CastWcl(s0, "Ponder") };
    REQUIRE(LineKeepBound(line) == kLineKeepCrit);
    for (const bool on : { true, false })
    {
        CAPTURE(on);
        ArmWcl w(heurarm::LINE_KEEP_SEQ_WALK, on);
        GameState s = s0;
        CHECK(PayMainLineWcl(s, line) == on);
    }
    // MTG_LINE_SEQ_REST off: no sequence is bound, so the walk has nothing to judge and the rung is as before.
    {
        ArmWcl w(heurarm::LINE_KEEP_SEQ_WALK, true);
        ArmWcl q(heurarm::LINE_SEQ_REST, false);
        GameState s = s0;
        CHECK_FALSE(PayMainLineWcl(s, line));
    }
    // A second blue source: nothing strands; both arms leave the same board.
    {
        GameState a = s0;
        GameState b = s0;
        PutWcl(a, "Island", 9);
        PutWcl(b, "Island", 9);
        {
            ArmWcl w(heurarm::LINE_KEEP_SEQ_WALK, true);
            CHECK(PayMainLineWcl(a, line));
        }
        {
            ArmWcl w(heurarm::LINE_KEEP_SEQ_WALK, false);
            CHECK(PayMainLineWcl(b, line));
        }
        for (std::size_t i = 0; i < a.battlefield.size(); ++i)
        {
            CAPTURE(i);
            CHECK(a.battlefield[i].tapped == b.battlefield[i].tapped);
        }
        CHECK(a.floating_mana.Total() == b.floating_mana.Total());
    }
}

// A breakpoint continuation {Seething Song, Ponder} (re-solved after a cantrip's draw) on Steam Vents, Mercadian Bazaar
// (one counter) and Saprazzan Skerry: the s30000065 board of the 2026-11-25 cluster, now as a CONTINUATION. Its hold is
// bound, but the hold's scope cleared the line-keep seed, so the greedy paid Song with Vents + Skerry and Ponder had no
// {U}. With the seed bound from the continuation's own casts the crit rung repairs it as in a main line.
TEST_CASE("Worldfire cont line: a continuation's Song keeps Steam Vents for its Ponder (MTG_CONT_LINE_KEEP)")
{
    linepay::LiveForce native(0);   // the line-keep rung: retired under the line payer outside NC (LinePayProbe.h DropBit)
    GameState s0 = BaseWcl(4);
    PutWcl(s0, "Steam Vents", 54);
    PutWcl(s0, "Mercadian Bazaar", 20).storage_counters = 1;
    PutWcl(s0, "Saprazzan Skerry", 42).counters.Add(Counter::Type::Depletion, 2);
    const std::vector<Action> invoker = { CastWcl(s0, "Brainstorm") };
    const std::vector<Action> cont = { CastWcl(s0, "Seething Song"), CastWcl(s0, "Ponder") };
    for (const bool on : { true, false })
    {
        CAPTURE(on);
        ArmWcl k(heurarm::CONT_LINE_KEEP, on);
        ArmWcl q(heurarm::CONT_LINE_SEQ, false);
        GameState s = s0;
        CHECK(PayContinuationWcl(s, invoker, cont) == on);
    }
    // The seed itself: the continuation's own bound, cleared by its hold's scope without the lever.
    for (const bool on : { true, false })
    {
        CAPTURE(on);
        ArmWcl k(heurarm::CONT_LINE_KEEP, on);
        ArmWcl q(heurarm::CONT_LINE_SEQ, on);
        LineUnpaidCostScope outer(LineCastCostTotal(invoker));
        LineReducerCreditScope outer_lrc(0, 1, kLineKeepCrit);
        LineUnpaidCostScope cont_luc(LineCastCostTotal(cont));
        std::optional<LineReducerCreditScope> cont_lrc;
        std::optional<LineSeqScope> cont_lsq;
        BindContinuationLineSeeds(s0, cont, cont_lrc, cont_lsq);
        CHECK(g_line_keep_bound == (on ? kLineKeepCrit : 0));
        CHECK((g_line_seq != nullptr) == on);
        if (on) { CHECK(g_line_seq->acts == &cont); CHECK(g_line_seq->valid); }
    }
}

// A continuation {Seething Song, Ponder} with Saprazzan Skerry's second {U} floating (its first paid the cantrip) and
// three Mountains up: the plain drain spends the {U} on Song's generic. The rung cannot keep a floating unit (it holds
// sources out), so only the owed-float keep can, and it reads the continuation's casts in order: with them bound the
// three Mountains pay Song and the {U} floats on to Ponder (CR 601.2h).
TEST_CASE("Worldfire cont line: a continuation's Song leaves the floating {U} for its Ponder (MTG_CONT_LINE_SEQ)")
{
    // The rung's own behaviour, as it runs with the line payer off and under the NC guard: outside NC the line payer
    // owns the line and the rung is retired (linepay::RungsRetired, logs/line-payer/standdown-report.md).
    linepay::LiveForce rung_pin(0);
    // The in-game board (Worldfire s33001760 gi1760 T4, the leave-one-out oracle sample): Brainstorm paid off Saprazzan
    // Skerry floats a {U}; the red is a depletion land and a storage land, both tapped last, so the plain payment spends
    // the floating {U} on Song's generic and Ponder has none. (Three Mountains do not show it: the greedy taps them.)
    GameState s0 = BaseWcl(4);
    PutWcl(s0, "Sandstone Needle", 39).counters.Add(Counter::Type::Depletion, 2);
    PutWcl(s0, "Mercadian Bazaar", 22).storage_counters = 1;
    s0.floating_mana.blue = 1;
    const std::vector<Action> invoker = { CastWcl(s0, "Brainstorm") };
    const std::vector<Action> cont = { CastWcl(s0, "Seething Song"), CastWcl(s0, "Ponder") };
    for (const bool on : { true, false })
    {
        CAPTURE(on);
        ArmWcl q(heurarm::CONT_LINE_SEQ, on);
        GameState s = s0;
        CHECK(PayContinuationWcl(s, invoker, cont) == on);
    }
}

// The committed-line replay binds the sequence a recorded cast was paid under: the stamped list, its cursor and validity.
TEST_CASE("Worldfire cont line: a stamped sequence binds at its cursor (LineSeqScope's replay form)")
{
    GameState s0 = BaseWcl(4);
    auto acts = std::make_shared<const std::vector<Action>>(
        std::vector<Action>{ CastWcl(s0, "Seething Song"), CastWcl(s0, "Ponder") });
    ArmWcl r(heurarm::LINE_SEQ_REST, true);
    {
        LineSeqScope lsq(acts, 1, true);
        REQUIRE(g_line_seq != nullptr);
        CHECK(g_line_seq->acts == acts.get());
        CHECK(g_line_seq->next == 1);
        CHECK(g_line_seq->valid);
        NoteLineSeqCast(DefWcl("Ponder"));
        CHECK(g_line_seq->next == 2);
        CHECK(g_line_seq->valid);
    }
    CHECK(g_line_seq == nullptr);
    {
        LineSeqScope lsq(acts, 0, false);
        CHECK_FALSE(g_line_seq->valid);
    }
}

// Worldfire s30042332-shaped T4 {Keldon Halberdier, Seething Song, Seething Song, Irencrag Feat} on three Mountains and
// Saprazzan Skerry. The rank sort casts the Songs first (Song, Song, Keldon, Irencrag), so the list-order sequence went
// invalid at the first Song (MTG_LINE_SEQ_ORDER re-binds it to the realised order); then Keldon's {4}{R} drained the
// seven floating red with Skerry's {U}{U} up, and Irencrag's {R}{R}{R} had two. Irencrag "makes" red, so the owed-float
// keep set none aside (MTG_LINE_SEQ_KEEP_MAKER: its own pips are owed before its output exists). With both, three red
// stay floating and Skerry pays Keldon's generic.
TEST_CASE("Worldfire cont line: Keldon's generic leaves Irencrag Feat's red (MTG_LINE_SEQ_ORDER + MTG_LINE_SEQ_KEEP_MAKER)")
{
    // The rung's own behaviour, as it runs with the line payer off and under the NC guard: outside NC the line payer
    // owns the line and the rung is retired (linepay::RungsRetired, logs/line-payer/standdown-report.md).
    linepay::LiveForce rung_pin(0);
    GameState s0 = BaseWcl(4);
    PutWcl(s0, "Mountain", 24);
    PutWcl(s0, "Mountain", 25);
    PutWcl(s0, "Mountain", 26);
    PutWcl(s0, "Saprazzan Skerry", 42).counters.Add(Counter::Type::Depletion, 2);
    const std::vector<Action> line = { CastWcl(s0, "Keldon Halberdier"), CastWcl(s0, "Seething Song"),
                                       CastWcl(s0, "Seething Song"), CastWcl(s0, "Irencrag Feat") };
    const std::vector<int> order = { 1, 2, 0, 3 };   // the realised order
    std::vector<Action> realised;
    for (const int i : order) { realised.push_back(line[static_cast<std::size_t>(i)]); }
    for (const bool ord_on : { true, false })
    for (const bool maker_on : { true, false })
    {
        CAPTURE(ord_on);
        CAPTURE(maker_on);
        ArmWcl o(heurarm::LINE_SEQ_ORDER, ord_on);
        ArmWcl m(heurarm::LINE_SEQ_KEEP_MAKER, maker_on);
        ArmWcl w(heurarm::LINE_KEEP_SEQ_WALK, true);
        GameState s = s0;
        LineUnpaidCostScope luc(LineCastCostTotal(line));
        const int bound = LineKeepBound(line);
        LineReducerCreditScope lrc(0, LineNoncreatureMv(line), bound);
        LineNoncreatureLeftScope lnl(LineNoncreatureLeftCount(line));
        LineSeqScope lsq(line);
        LineSeqRealisedOrder(line, order);
        REQUIRE(g_line_seq != nullptr);
        CHECK(g_line_seq->acts == &line);   // an index permutation, never a copy
        CHECK((g_line_seq->order == order) == ord_on);
        CHECK(PayCastsWcl(s, realised) == (ord_on && maker_on));
    }
    // A record's stamp copies the sequence in its REALISED order (the stamp's cursor indexes it) and drops the permutation.
    {
        ArmWcl o(heurarm::LINE_SEQ_ORDER, true);
        LineSeqScope lsq(line);
        LineSeqRealisedOrder(line, order);
        const std::shared_ptr<const std::vector<Action>> sh = LineSeqSharedActs();
        REQUIRE(sh != nullptr);
        REQUIRE(sh->size() == line.size());
        for (std::size_t k = 0; k < order.size(); ++k)
        { CHECK((*sh)[k].card_name == line[static_cast<std::size_t>(order[k])].card_name); }
        CHECK(g_line_seq->acts == sh.get());
        CHECK(g_line_seq->order.empty());
        NoteLineSeqCast(DefWcl("Seething Song"));
        CHECK(g_line_seq->valid);
        CHECK(g_line_seq->next == 1);
    }
    // An identity order, or a sequence already stepped, is left as it is.
    {
        LineSeqScope lsq(line);
        LineSeqRealisedOrder(line, std::vector<int>{ 0, 1, 2, 3 });
        CHECK(g_line_seq->order.empty());
        NoteLineSeqCast(DefWcl("Keldon Halberdier"));
        LineSeqRealisedOrder(line, order);
        CHECK(g_line_seq->order.empty());
    }
}

// MTG_LINE_KEEP_SEQ_WALK_BOUND: the walk's bound (ManaPayment.cpp), the rung's exact CPU cut. It may refuse only where no
// walk can pay: in order, the board's mana bound with the rest's artifacts in place plus the floats resolved so far,
// against this bill and each later live cost; then the summed bill, on that board with every float added in its colour.
// Extra Turns: a Howling Mine in the rest makes no mana, so {Howling Mine, Time Warp} on three Islands is refused before
// any walk; a Mind Stone's own {C} counts; a ritual's float counts only after its own cost is paid, and only in its
// colour. (The s30035046 walk case above passes the bound: its repair still fires.)
bool LineSeqRestAmountBound(const GameState& state, const ManaCost& cost_in, int at, int* why = nullptr);
TEST_CASE("Worldfire cont line: the walk's in-order bound (MTG_LINE_KEEP_SEQ_WALK_BOUND)")
{
    GameState s0 = BaseWcl(4);
    auto bound = [](const GameState& s, const std::vector<Action>& line) -> bool
    {
        LineSeqScope lsq(line);
        return LineSeqRestAmountBound(s, line[0].cost, 0);
    };
    {
        GameState s = s0;
        for (int k = 0; k < 3; ++k) { PutWcl(s, "Island", 60 + k); }
        CHECK_FALSE(bound(s, { CastWcl(s, "Howling Mine"), CastWcl(s, "Time Warp") }));   // 2 + 5 on three
        CHECK(bound(s, { CastWcl(s, "Howling Mine"), CastWcl(s, "Ponder") }));              // 2 + 1 on three
    }
    {
        GameState s = s0;
        for (int k = 0; k < 2; ++k) { PutWcl(s, "Island", 60 + k); }
        CHECK(bound(s, { CastWcl(s, "Mind Stone"), CastWcl(s, "Ponder") }));        // 2 + 1: the Stone's {C} counts
        CHECK_FALSE(bound(s, { CastWcl(s, "Howling Mine"), CastWcl(s, "Ponder") }));
    }
    {
        GameState s = s0;
        for (int k = 0; k < 3; ++k) { PutWcl(s, "Mountain", 60 + k); }
        CHECK(bound(s, { CastWcl(s, "Seething Song"), CastWcl(s, "Seething Song"), CastWcl(s, "Lightning Bolt") }));
        CHECK_FALSE(bound(s, { CastWcl(s, "Seething Song"), CastWcl(s, "Ponder") }));   // the float is red: no {U}
        // Bolt first: the Song's five land only after its own {2}{R}, so Bolt + Song need four lands, not three.
        CHECK_FALSE(bound(s, { CastWcl(s, "Lightning Bolt"), CastWcl(s, "Seething Song"), CastWcl(s, "Lightning Bolt") }));
        GameState t = s;
        PutWcl(t, "Island", 70);
        CHECK(bound(t, { CastWcl(t, "Seething Song"), CastWcl(t, "Ponder") }));
        CHECK(bound(t, { CastWcl(t, "Lightning Bolt"), CastWcl(t, "Seething Song"), CastWcl(t, "Lightning Bolt") }));
    }
}

TEST_CASE("Worldfire cont line: the bound's converter gate (MTG_LINE_KEEP_SEQ_WALK_CONV_GATE)")
{
    // Cyclone {Seething Song, Brainstorm}: Steam Vents + Cascade Bluffs + Island make three, the Song takes all three
    // (so the Bluffs is tapped before the Song's {R}x5 floats), and red cannot make the Brainstorm's {U}: no walk pays.
    // The summed fallback (a float could be fed into an untapped filter) let the Song's own float pay the Song.
    GameState s = BaseWcl(3);
    PutWcl(s, "Steam Vents", 60);
    PutWcl(s, "Cascade Bluffs", 61);
    PutWcl(s, "Island", 62);
    auto bound = [](const GameState& b, const std::vector<Action>& line, int& why) -> bool
    {
        LineSeqScope lsq(line);
        return LineSeqRestAmountBound(b, line[0].cost, 0, &why);
    };
    int why = 0;
    CHECK_FALSE(bound(s, { CastWcl(s, "Seething Song"), CastWcl(s, "Brainstorm") }, why));
    CHECK(why == 3);   // the residual test judged it: every payment of the Song taps the Bluffs
    // A fourth land: the Song can be paid without the Bluffs, which then turns a floating {R} into {U}{U}.
    GameState t = s;
    PutWcl(t, "Island", 63);
    CHECK(bound(t, { CastWcl(t, "Seething Song"), CastWcl(t, "Brainstorm") }, why));
    CHECK(why == 4);
}
