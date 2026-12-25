// W3-R45: rows R4 (the split wire for the exchange) and R5 (uncap) of docs/design/duel-control-response-architecture.md
// section 11.
//   R4 -- `window_x_op` (src/duel/DuelXOp.h): the op codec, the classifier of a step's library change, a recorder of the
//         ops a split real path sends (X's Dismiss-answer draw and a Memory Lapse to X's library top give the same real
//         state as in-process), and the duel_priority Ask frame (DuelExchange.h PriorityAsk).
//   R5 -- the uncapped exchange: a mono-blue Counterspell war resolves to the LAST counter; a re-priority line (117.3b)
//         found only uncapped; depth waves admit by the price and are inert at unlimited budget; the root rules that
//         SearchResponse carried (pass wins ties, race ties, wins_ties; ported from the WP10a / WP10e units when
//         SearchResponse was deleted); opresp::ExchangeMenu offers a hand counter at a deeper object, with counter_target
//         and card_number (the casting zone).
#include <doctest/doctest.h>

#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "duel/DuelChannel.h"
#include "duel/DuelExchange.h"
#include "duel/DuelWire.h"
#include "duel/DuelXOp.h"

#include <nlohmann/json.hpp>

#include <climits>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace
{
namespace ex = duel::exch;
namespace xo = duel::xop;
using duel::FovScore;
using duelresp::Option;

GameState Fresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    return s;
}

Card MakeCard(int number, const std::string& name)
{
    Card c;
    c.m_name = name;
    c.RehashName();
    c.m_number = number;
    return c;
}

void SetLibrary(GameState& g, const std::vector<Card>& top_first)
{
    g.players[0].library.assign(top_first.begin(), top_first.end());
}

// A raw draw of one card (what a Dismiss answer's TrickDraw does to the library and hand).
void RawDraw(GameState& g)
{
    Card c = g.players[0].library.DrawTop();
    g.players[0].hand.push_back(std::move(c));
}
}  // namespace

// ---- R4 ---------------------------------------------------------------------------------------------------------------

TEST_CASE("W3-R45 R4 codec: window_x_op round-trips draw / lib_top / lib_bottom and refuses an unknown op")
{
    xo::Op d;
    d.kind = xo::Op::Kind::Draw;
    d.n = 2;
    const xo::Op d2 = xo::OpFromJson(xo::OpToJson(d));
    CHECK(d2.kind == xo::Op::Kind::Draw);
    CHECK(d2.n == 2);
    xo::Op t;
    t.kind = xo::Op::Kind::LibTop;
    t.card = MakeCard(77, "Brainstorm");
    const xo::Op t2 = xo::OpFromJson(xo::OpToJson(t));
    CHECK(t2.kind == xo::Op::Kind::LibTop);
    CHECK(t2.card.m_number == 77);
    CHECK(t2.card.m_name == "Brainstorm");
    xo::Op b = t;
    b.kind = xo::Op::Kind::LibBottom;
    CHECK(xo::OpFromJson(xo::OpToJson(b)).kind == xo::Op::Kind::LibBottom);
    CHECK_THROWS(xo::OpFromJson(nlohmann::json{ { "op", "shuffle" } }));
    // The reply codec carries the real cards drawn and the hand after.
    const nlohmann::json rep = xo::ReplyToJson({ MakeCard(5, "Island") }, { MakeCard(5, "Island"), MakeCard(6, "Opt") });
    CHECK(rep.at("drawn").size() == 1);
    CHECK(rep.at("hand").size() == 2);
}

TEST_CASE("W3-R45 R4 classifier: a step's library change as ops; anything else is window_xop_unsupported")
{
    GameState g = Fresh();
    SetLibrary(g, { MakeCard(11, "A"), MakeCard(12, "B"), MakeCard(13, "C") });
    g.players[0].hand = { MakeCard(1, "H") };
    std::vector<xo::Op> ops;
    std::vector<int> sampled;
    {   // unchanged: no op
        CHECK(xo::Classify(xo::LibNums(g), xo::HandNums(g), g, ops, sampled));
        CHECK(ops.empty());
    }
    {   // a draw of two
        GameState a = g;
        const std::vector<int> l0 = xo::LibNums(a), h0 = xo::HandNums(a);
        RawDraw(a);
        RawDraw(a);
        REQUIRE(xo::Classify(l0, h0, a, ops, sampled));
        REQUIRE(ops.size() == 1);
        CHECK(ops[0].kind == xo::Op::Kind::Draw);
        CHECK(ops[0].n == 2);
        CHECK(sampled == std::vector<int>{ 11, 12 });
    }
    {   // a spell put on top (Memory Lapse), then a card on the bottom
        GameState a = g;
        const std::vector<int> l0 = xo::LibNums(a), h0 = xo::HandNums(a);
        a.players[0].library.insert(a.players[0].library.begin(), MakeCard(90, "Lapsed Spell"));
        REQUIRE(xo::Classify(l0, h0, a, ops, sampled));
        REQUIRE(ops.size() == 1);
        CHECK(ops[0].kind == xo::Op::Kind::LibTop);
        CHECK(ops[0].card.m_number == 90);
        GameState b = g;
        b.players[0].library.push_back(MakeCard(91, "Bottomed"));
        REQUIRE(xo::Classify(l0, h0, b, ops, sampled));
        REQUIRE(ops.size() == 1);
        CHECK(ops[0].kind == xo::Op::Kind::LibBottom);
    }
    {   // a mill (top card to the graveyard) is not a draw; a draw-and-put-back on one step is not an op shape
        GameState a = g;
        const std::vector<int> l0 = xo::LibNums(a), h0 = xo::HandNums(a);
        a.players[0].graveyard.push_back(a.players[0].library.DrawTop());
        CHECK_FALSE(xo::Classify(l0, h0, a, ops, sampled));
        GameState b = g;
        RawDraw(b);
        b.players[0].library.insert(b.players[0].library.begin(), MakeCard(1, "H"));
        b.players[0].hand.erase(b.players[0].hand.begin());
        CHECK_FALSE(xo::Classify(l0, h0, b, ops, sampled));
    }
}

TEST_CASE("W3-R45 R4 recorder: X's Dismiss-answer draw and a Memory Lapse to X's library top -- split == in-process")
{
    // X's REAL state (its process) and the responder's SCRATCH of X (a sampled library: the same cards, another order).
    GameState real = Fresh();
    SetLibrary(real, { MakeCard(21, "Counterspell"), MakeCard(22, "Island"), MakeCard(23, "Opt") });
    real.players[0].hand = { MakeCard(1, "Dismiss") };
    GameState scratch = real;
    SetLibrary(scratch, { MakeCard(23, "Opt"), MakeCard(21, "Counterspell"), MakeCard(22, "Island") });
    // In-process: the draw happens on the real state.
    GameState inproc = real;
    RawDraw(inproc);
    // Split: the draw happens on the scratch; the step's change goes to X's process as recorded ops.
    std::vector<nlohmann::json> recorded;
    auto x_xop = [&](const nlohmann::json& op)
    {
        recorded.push_back(op);
        const xo::Op o = xo::OpFromJson(op);
        const std::vector<Card> drawn = xo::ApplyReal(real, o);
        return xo::ReplyToJson(drawn, real.players[0].hand);
    };
    {
        const std::vector<int> l0 = xo::LibNums(scratch), h0 = xo::HandNums(scratch);
        RawDraw(scratch);   // the scratch drew its SAMPLED top (Opt)
        std::vector<xo::Op> ops;
        std::vector<int> sampled;
        REQUIRE(xo::Classify(l0, h0, scratch, ops, sampled));
        REQUIRE(ops.size() == 1);
        const nlohmann::json rep = x_xop(xo::OpToJson(ops[0]));
        std::vector<Card> drawn;
        for (const auto& c : rep.at("drawn")) { drawn.push_back(duel::wire::CardFromJson(c)); }
        CHECK(xo::ApplyDrawToScratch(scratch, sampled, drawn) == 0);
    }
    REQUIRE(recorded.size() == 1);
    CHECK(recorded[0].at("op") == "draw");
    CHECK(recorded[0].at("n") == 1);
    // The real state drew its real top (Counterspell), exactly as in-process; the scratch now holds that real card.
    CHECK(xo::HandNums(real) == xo::HandNums(inproc));
    CHECK(xo::LibNums(real) == xo::LibNums(inproc));
    CHECK(xo::HandNums(scratch) == xo::HandNums(real));
    CHECK(scratch.players[0].library.size() == real.players[0].library.size());   // the pool stays a permutation
    // A Memory Lapse puts X's countered spell (number 40) on top of X's library: one lib_top op, the real top is it.
    {
        const Card spell = MakeCard(40, "Lightning Bolt");
        GameState in2 = inproc;
        in2.players[0].library.insert(in2.players[0].library.begin(), spell);
        const std::vector<int> l0 = xo::LibNums(scratch), h0 = xo::HandNums(scratch);
        scratch.players[0].library.insert(scratch.players[0].library.begin(), spell);
        std::vector<xo::Op> ops;
        std::vector<int> sampled;
        REQUIRE(xo::Classify(l0, h0, scratch, ops, sampled));
        REQUIRE(ops.size() == 1);
        (void)x_xop(xo::OpToJson(ops[0]));
        CHECK(recorded.back().at("op") == "lib_top");
        CHECK(real.players[0].library.RawAt(0).m_number == 40);
        CHECK(xo::LibNums(real) == xo::LibNums(in2));
    }
}

TEST_CASE("W3-R45 R4 duel_priority frame: pass first, the candidates by label, the public stack top first")
{
    ex::Node n = ex::RootNode();
    auto counter = std::make_shared<Option>();
    counter->label = "Counterspell -> Opt";
    counter->card_number = 33;
    counter->counter_target = 0;
    duelresp::ExObj o;
    o.opt = counter;
    o.ctrl = 1;
    o.ordinal = 1;
    o.target = 0;
    n.st.objs.push_back(o);
    n.acts = 1;
    ex::Cand pass;
    pass.label = "pass";
    ex::Cand act;
    act.act = 0;
    act.label = "Counterspell -> Counterspell";
    const duel::HumanAsk a = ex::PriorityAsk(duelhook::Window::AfterCast, n, { pass, act }, /*asked=*/0);
    CHECK(std::string(a.type) == "duel_priority");
    REQUIRE(a.options.size() == 2);
    CHECK(a.options[0].label == "pass");
    CHECK(a.default_index == 0);
    CHECK(a.active == nullptr);   // crosses the split as an Ask without the active state
    const nlohmann::json f = nlohmann::json::parse("{" + a.extra_json + "}");
    CHECK(f.at("level") == 1);
    REQUIRE(f.at("stack").size() == 2);
    CHECK(f.at("stack")[0].at("ord") == 1);   // top first
    CHECK(f.at("stack")[0].at("mine") == false);
    CHECK(f.at("stack")[0].at("num") == 33);
    CHECK(f.at("stack")[0].at("target") == 0);
    CHECK(f.at("stack")[1].at("ord") == 0);
}
