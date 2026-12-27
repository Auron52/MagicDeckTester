// Worldfire APPLY-DROP, mana-clean gate claude-queue-20261128a (gi 35000-60999: 787 APPLY-DROP, 363 APPLY-DROP-ORDER):
// reach gaps of the line-aware payer rungs. The rungs themselves (the line-keep rung's sequence walk, the owed-float keep)
// were deleted with the native payer's line rungs (2026-12-27): the line payer owns these lines. What remains here is the
// line bookkeeping those rungs read and the seeds still carry:
//   MTG_CONT_LINE_KEEP     -- a breakpoint continuation's cast section binds the line-keep seed beside its hold.
//   MTG_CONT_LINE_SEQ      -- ...and its casts in order (LineSeqScope).
#include <doctest/doctest.h>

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

}   // namespace

// A breakpoint continuation {Seething Song, Ponder} (re-solved after a cantrip's draw) on Steam Vents, Mercadian Bazaar
// (one counter) and Saprazzan Skerry: the s30000065 board of the 2026-11-25 cluster, now as a CONTINUATION. Its hold is
// bound, and the seeds are bound from the continuation's own casts (the line-keep bound and the sequence). (The native
// payment rungs that read them were deleted 2026-12-27; the seeds are the bookkeeping that remains.)
TEST_CASE("Worldfire cont line: a continuation binds its own line seeds (MTG_CONT_LINE_KEEP / MTG_CONT_LINE_SEQ)")
{
    GameState s0 = BaseWcl(4);
    PutWcl(s0, "Steam Vents", 54);
    PutWcl(s0, "Mercadian Bazaar", 20).storage_counters = 1;
    PutWcl(s0, "Saprazzan Skerry", 42).counters.Add(Counter::Type::Depletion, 2);
    const std::vector<Action> invoker = { CastWcl(s0, "Brainstorm") };
    const std::vector<Action> cont = { CastWcl(s0, "Seething Song"), CastWcl(s0, "Ponder") };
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
// invalid at the first Song; MTG_LINE_SEQ_ORDER re-binds it to the realised order. (The owed-float keep this case once
// paid through, with MTG_LINE_SEQ_KEEP_MAKER, was deleted with the native line rungs, 2026-12-27; the sequence
// bookkeeping remains.)
TEST_CASE("Worldfire cont line: the line sequence re-binds to the realised order (MTG_LINE_SEQ_ORDER)")
{
    GameState s0 = BaseWcl(4);
    PutWcl(s0, "Mountain", 24);
    PutWcl(s0, "Mountain", 25);
    PutWcl(s0, "Mountain", 26);
    PutWcl(s0, "Saprazzan Skerry", 42).counters.Add(Counter::Type::Depletion, 2);
    const std::vector<Action> line = { CastWcl(s0, "Keldon Halberdier"), CastWcl(s0, "Seething Song"),
                                       CastWcl(s0, "Seething Song"), CastWcl(s0, "Irencrag Feat") };
    const std::vector<int> order = { 1, 2, 0, 3 };   // the realised order
    for (const bool ord_on : { true, false })
    {
        CAPTURE(ord_on);
        ArmWcl o(heurarm::LINE_SEQ_ORDER, ord_on);
        LineUnpaidCostScope luc(LineCastCostTotal(line));
        const int bound = LineKeepBound(line);
        LineReducerCreditScope lrc(0, LineNoncreatureMv(line), bound);
        LineNoncreatureLeftScope lnl(LineNoncreatureLeftCount(line));
        LineSeqScope lsq(line);
        LineSeqRealisedOrder(line, order);
        REQUIRE(g_line_seq != nullptr);
        CHECK(g_line_seq->acts == &line);   // an index permutation, never a copy
        CHECK((g_line_seq->order == order) == ord_on);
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
// colour.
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
