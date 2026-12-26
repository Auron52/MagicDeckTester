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
#include "core/DuelResponseHooks.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "duel/DuelChannel.h"
#include "duel/DuelExchange.h"
#include "duel/DuelWire.h"
#include "duel/DuelXOp.h"

#include <nlohmann/json.hpp>

#include <climits>
#include <deque>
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
    {   // a mill (top card to the graveyard) is not a draw: since W3-X it is its own op (Op::Mill, Drown in Dreams'
        // opponent mill; test_w3_x.cpp covers its codec). A draw-and-put-back on one step is still not an op shape.
        GameState a = g;
        const std::vector<int> l0 = xo::LibNums(a), h0 = xo::HandNums(a);
        a.players[0].graveyard.push_back(a.players[0].library.DrawTop());
        REQUIRE(xo::Classify(l0, h0, a, ops, sampled));
        REQUIRE(ops.size() == 1);
        CHECK(ops[0].kind == xo::Op::Kind::Mill);
        CHECK(ops[0].kind != xo::Op::Kind::Draw);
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
    CHECK(real.players[0].cards_drawn_this_turn == 1);   // W3 review: the real draw is TrickDraw's (counted)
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

// ---- R5 ---------------------------------------------------------------------------------------------------------------

namespace
{
// THE COUNTER-WAR SPACE: every object is a spell; a side's counterspells are the cards in ITS hand in X's state
// (players[0] = X, players[1] = Y's projection); the holder may counter the opposing live object on top (one option:
// copies are identical). A leaf is worth 1 to Y when the window's spell (object 0) was countered.
struct WarSpace final : ex::Space
{
    std::deque<Option> arena;
    void Menu(const GameState& x, const GameState* y, const ex::Node& n, std::vector<ex::OptPtr>& out) override
    {
        (void)y;
        const int h = n.holder;
        if (x.players[static_cast<std::size_t>(h)].hand.empty()) { return; }
        const duelresp::ExObj* top = n.st.TopLive();
        if (top == nullptr || top->ctrl == h || (top->ordinal == 0 && n.fin.countered)) { return; }
        Option o;
        o.label = std::string(h == 1 ? "Y" : "X") + ": Counterspell -> object " + std::to_string(top->ordinal);
        o.counter = Option::Counter::Graveyard;
        o.counter_target = top->ordinal;
        o.pay_active = [h](GameState& g) { g.players[static_cast<std::size_t>(h)].hand.pop_back(); };
        arena.push_back(std::move(o));
        out.push_back(ex::Ref(arena.back()));
    }
    FovScore Leaf(const GameState& x, const GameState* y, const ex::Node& n) override
    {
        (void)x;
        (void)y;
        FovScore f;
        f.won = n.fin.countered ? 1 : 0;
        return f;
    }
    void Sba(GameState& x, GameState* y, const ex::Node& n) override
    {
        (void)x;
        (void)y;
        (void)n;
    }
};

GameState War(int x_counters, int y_counters)
{
    GameState s = Fresh();
    for (int i = 0; i < x_counters; ++i) { s.players[0].hand.push_back(MakeCard(100 + i, "Counterspell")); }
    for (int i = 0; i < y_counters; ++i) { s.players[1].hand.push_back(MakeCard(200 + i, "Counterspell")); }
    return s;
}

// The real path from the root along the search's line: Y's choice, then the principal variation below it.
ex::Node PlayLine(ex::Exchange& xc, GameState& real, const ex::Result& er)
{
    std::vector<int> d{ er.best };
    if (er.best > 0) { d.insert(d.end(), er.pv[static_cast<std::size_t>(er.best)].begin(), er.pv[static_cast<std::size_t>(er.best)].end()); }
    ex::Node rn = ex::RootNode();
    xc.Follow(real, nullptr, rn, d);
    return rn;
}

// A test Space for the root rules (the units SearchResponse carried): Y's root menu, X's answers on top of each root act.
struct RootSpace final : ex::Space
{
    std::vector<Option> ys;
    std::vector<std::vector<Option>> answers;
    std::function<FovScore(const GameState&, const ex::Node&)> score;
    void Menu(const GameState& x, const GameState* y, const ex::Node& n, std::vector<ex::OptPtr>& out) override
    {
        (void)x;
        (void)y;
        if (n.holder == 1 && n.acts == 0) { for (const Option& o : ys) { out.push_back(ex::Ref(o)); } return; }
        if (n.holder == 0 && n.acts == 1 && n.root_act >= 0 && n.root_act < static_cast<int>(answers.size()))
        { for (const Option& o : answers[static_cast<std::size_t>(n.root_act)]) { out.push_back(ex::Ref(o)); } }
    }
    FovScore Leaf(const GameState& x, const GameState* y, const ex::Node& n) override
    {
        (void)y;
        return score(x, n);
    }
    void Sba(GameState& x, GameState* y, const ex::Node& n) override
    {
        (void)x;
        (void)y;
        (void)n;
    }
};

Option Dmg(const std::string& label, int dmg)
{
    Option o;
    o.label = label;
    o.resolve = [dmg](GameState& g) { g.players[0].life -= dmg; };
    return o;
}
}  // namespace

TEST_CASE("W3-R45 R5: a mono-blue Counterspell war resolves to the LAST counter (uncapped; capped it stops at two)")
{
    {   // Y holds two Counterspells, X one: Y counters, X counters back, Y counters X's -- the spell is countered.
        WarSpace sp;
        ex::Exchange xc(sp, ex::Limits::Uncapped());
        const GameState s = War(1, 2);
        const ex::Result er = xc.Search(s, nullptr, ex::RootNode());
        CHECK(er.best == 1);
        CHECK(er.best_score.won == 1);
        CHECK(er.max_level == 3);
        // X's best answer is no answer (countering back loses to Y's last counter anyway; the tie keeps pass).
        GameState real = s;
        const ex::Node rn = PlayLine(xc, real, er);
        CHECK(rn.leaf);
        CHECK(rn.fin.countered);
        CHECK(real.players[0].hand.size() == 1u);
        // The war played to its end: Y counters, X counters back, Y counters X's counter -- Y's LAST counter resolves
        // (X's is countered), so Y's first resolves and the spell is countered.
        GameState war = s;
        ex::Node wn = ex::RootNode();
        xc.Follow(war, nullptr, wn, { 1, 1, 1 });
        CHECK(wn.leaf);
        CHECK(wn.fin.countered);
        CHECK(wn.max_level == 3);
        CHECK(war.players[0].hand.empty());
        CHECK(war.players[1].hand.empty());
        CHECK(ex::CastingEmpty(war, nullptr));
    }
    {   // Two each: X's counter is the last one, so Y's first is countered and the spell resolves: Y gains nothing by
        // starting the war, and the tie keeps pass.
        WarSpace sp;
        ex::Exchange xc(sp, ex::Limits::Uncapped());
        const ex::Result er = xc.Search(War(2, 2), nullptr, ex::RootNode());
        CHECK(er.best == 0);
        CHECK(er.vals[1].won == 0);
    }
    {   // At cap 2 the war is cut after X's answer: X's counter is "last", so Y passes -- the line the uncap finds.
        WarSpace sp;
        ex::Exchange xc(sp, ex::Limits::Cap2());
        const ex::Result er = xc.Search(War(1, 2), nullptr, ex::RootNode());
        CHECK(er.best == 0);
    }
}

TEST_CASE("W3-R45 R5: a re-priority line (117.3b) is found only uncapped")
{
    // Y's ritual (a card from Y's hand) resolves to give Y one energy; with energy Y may burn X for 3. The burn exists only
    // after the ritual RESOLVED, i.e. at Y's priority after the resolution (X, the active player, passes first).
    struct ReSpace final : ex::Space
    {
        std::deque<Option> arena;
        void Menu(const GameState& x, const GameState* y, const ex::Node& n, std::vector<ex::OptPtr>& out) override
        {
            (void)y;
            if (n.holder != 1) { return; }
            if (!x.players[1].hand.empty())
            {
                Option o;
                o.label = "ritual";
                o.pay_active = [](GameState& g) { g.players[1].hand.pop_back(); };
                o.resolve = [](GameState& g) { g.players[1].energy_counters += 1; };
                arena.push_back(std::move(o));
                out.push_back(ex::Ref(arena.back()));
            }
            if (x.players[1].energy_counters > 0)
            {
                Option o = Dmg("burn", 3);
                o.pay_active = [](GameState& g) { g.players[1].energy_counters -= 1; };
                arena.push_back(std::move(o));
                out.push_back(ex::Ref(arena.back()));
            }
        }
        FovScore Leaf(const GameState& x, const GameState* y, const ex::Node& n) override
        {
            (void)y;
            (void)n;
            FovScore f;
            f.leaf.life = 20 - x.players[0].life;
            return f;
        }
        void Sba(GameState& x, GameState* y, const ex::Node& n) override
        {
            (void)x;
            (void)y;
            (void)n;
        }
    };
    GameState s = Fresh();
    s.players[1].hand.push_back(MakeCard(300, "Ritual"));
    {
        ReSpace sp;
        ex::Exchange xc(sp, ex::Limits::Uncapped());
        const ex::Result er = xc.Search(s, nullptr, ex::RootNode());
        CHECK(er.best == 1);                       // the ritual
        CHECK(er.best_score.leaf.life == 3);
        GameState real = s;
        const ex::Node rn = PlayLine(xc, real, er);
        CHECK(rn.leaf);
        CHECK(real.players[0].life == 17);
    }
    {
        ReSpace sp;
        ex::Exchange xc(sp, ex::Limits::Cap2());
        const ex::Result er = xc.Search(s, nullptr, ex::RootNode());
        CHECK(er.best == 0);                       // the ritual alone does nothing at cap 2: the tie keeps pass
        CHECK(er.best_score.leaf.life == 0);
    }
}

TEST_CASE("W3-R45 R5: depth waves -- admitted by the price, monotone in the share, every wave at an unlimited budget")
{
    const GameState s = War(1, 2);
    const ex::Node root = ex::RootNode();
    {   // the waves themselves: two acts lose the war (X's counter is last), three win it
        WarSpace sp;
        ex::Exchange xc(sp, ex::Limits::Uncapped());
        xc.SetMaxActs(2);
        CHECK(xc.Search(s, nullptr, root).best == 0);
        CHECK(xc.CountLeavesAll(s, nullptr, root) == 3);
        // Three acts: + Y's counter of X's counter, and + the re-priority line (X's counter resolves, then Y counters
        // the spell itself with its second card) -- 5 leaves, 4 distinct (those two end in the same position).
        xc.SetMaxActs(3);
        CHECK(xc.Search(s, nullptr, root).best == 1);
        CHECK(xc.CountLeavesAll(s, nullptr, root) == 5);
        CHECK(xc.CountLeaves(s, nullptr, root) == 4);
        xc.SetMaxActs(INT_MAX);
        CHECK(xc.Search(s, nullptr, root).best == 1);
        CHECK(xc.CountLeavesAll(s, nullptr, root) == 5);   // nothing deeper exists
    }
    WarSpace sp;
    ex::Exchange xc(sp, ex::Limits::Uncapped());
    // Unlimited (share 0): every wave, nothing counted.
    CHECK(ex::AdmitWaves(xc, s, nullptr, root, 0.0, 1.0) == INT_MAX);
    CHECK(xc.limits().max_acts == INT_MAX);
    // A tiny share: only waves 1-2 (always admitted).
    CHECK(ex::AdmitWaves(xc, s, nullptr, root, 1.0, 1.0) == 2);
    CHECK(xc.Search(s, nullptr, root).best == 0);
    // A share the 4 leaves fit: wave 3 too, and the admission stops where the tree ends (no wave 4 exists).
    CHECK(ex::AdmitWaves(xc, s, nullptr, root, 4.0, 1.0) == 3);
    CHECK(xc.Search(s, nullptr, root).best == 1);
    CHECK(ex::AdmitWaves(xc, s, nullptr, root, 1e9, 1.0) == 3);
    // A deeper decision's own waves 1-2 count from its node (acts so far + 2).
    ex::Node deep = root;
    GameState sd = s;
    xc.SetMaxActs(INT_MAX);
    const std::vector<ex::Cand> dc = xc.Cands(sd, nullptr, deep);
    REQUIRE(dc.size() == 2u);
    xc.Apply(sd, nullptr, deep, dc[1]);   // Y counters
    xc.Forward(sd, nullptr, deep);        // to X's decision
    REQUIRE(deep.holder == 0);
    REQUIRE(deep.acts == 1);
    CHECK(ex::AdmitWaves(xc, sd, nullptr, deep, 1.0, 1.0) == 3);
}

TEST_CASE("W3-R45 R5 (ported from WP10a): pass is always offered and wins ties; X answers with Y's worst; race ties keep "
          "pass; K samples combine")
{
    const GameState s = Fresh();
    // Y's options: y1 deals 3 to X, y2 deals 1, y3 nothing (a tie with pass). X's answers: to y1 a counter, to y2 a life
    // gain of 5 that does not counter (worse for Y than no answer).
    auto build = [](RootSpace& sp, bool with_answers)
    {
        sp.ys = { Dmg("y1", 3), Dmg("y2", 1), Dmg("y3", 0) };
        sp.answers.assign(3, {});
        if (with_answers)
        {
            Option c;
            c.label = "counter";
            c.counters_answered = true;
            sp.answers[0].push_back(c);
            Option g;
            g.label = "gain 5";
            g.resolve = [](GameState& st) { st.players[0].life += 5; };
            sp.answers[1].push_back(g);
        }
    };
    auto clock = [](const GameState& x, const ex::Node&) { FovScore f; f.leaf.clock = -x.players[0].life; return f; };
    auto life = [](const GameState& x, const ex::Node&) { FovScore f; f.leaf.life = -x.players[0].life; return f; };
    for (const bool uncapped : { false, true })
    {
        CAPTURE(uncapped);
        const ex::Limits lim = uncapped ? ex::Limits::Uncapped() : ex::Limits::Cap2();
        {   // no answers: the strongest option
            RootSpace sp;
            build(sp, false);
            sp.score = clock;
            ex::Exchange xc(sp, lim);
            const ex::Result er = xc.Search(s, nullptr, ex::RootNode());
            CHECK(er.best == 1);
            CHECK(er.scored == 4);
        }
        {   // with answers: y1 is countered (= pass), y2 answered by the gain (+5 - 1, worse than pass): pass wins
            RootSpace sp;
            build(sp, true);
            sp.score = clock;
            ex::Exchange xc(sp, lim);
            const ex::Result er = xc.Search(s, nullptr, ex::RootNode());
            CHECK(er.best == 0);
            CHECK(er.vals[1].leaf.clock == -20);
            CHECK(er.vals[2].leaf.clock == -24);
        }
        {   // only the tie: pass
            RootSpace sp;
            sp.ys = { Dmg("nothing", 0), Dmg("nothing either", 0) };
            sp.answers.assign(2, {});
            sp.score = clock;
            ex::Exchange xc(sp, lim);
            CHECK(xc.Search(s, nullptr, ex::RootNode()).best == 0);
        }
        {   // no option at all: pass, scored once
            RootSpace sp;
            sp.score = clock;
            ex::Exchange xc(sp, lim);
            const ex::Result er = xc.Search(s, nullptr, ex::RootNode());
            CHECK(er.best == 0);
            CHECK(er.scored == 1);
        }
        {   // race ties: an option that moves only keys below the race (life) keeps pass; without the rule it is taken
            RootSpace sp;
            build(sp, false);
            sp.score = life;
            ex::Exchange xc(sp, lim);
            ex::RootRules on;
            on.race_ties = true;
            const ex::Result a = xc.Search(s, nullptr, ex::RootNode(), on);
            CHECK(a.best == 0);
            CHECK(a.demoted == 1);
            CHECK(xc.Search(s, nullptr, ex::RootNode()).best == 1);
        }
        {   // K samples: the per-key sum, the same decision (common random numbers); one sample = Search
            RootSpace sp;
            build(sp, false);
            sp.score = clock;
            ex::Exchange xc(sp, lim);
            const ex::Result one = xc.Search(s, nullptr, ex::RootNode());
            const ex::Result three = ex::Combine({ one, one, one }, ex::RootRules{}, true);
            CHECK(three.best == 1);
            CHECK(three.best_score.leaf.clock == 3 * -17);
            CHECK(ex::Combine({ one }, ex::RootRules{}, true).best == one.best);
        }
    }
    CHECK(s.players[0].life == 20);   // the root state is untouched
}

TEST_CASE("W3-R45 R5 (ported from WP10e): a wins_ties option takes a tie from pass and an unflagged option, and loses to "
          "a strictly better one")
{
    const GameState s = Fresh();
    auto run = [&](const std::vector<int>& score, const std::vector<bool>& ties)
    {
        RootSpace sp;
        for (std::size_t y = 1; y < score.size(); ++y)
        {
            Option o;
            o.label = "y" + std::to_string(y);
            o.wins_ties = ties[y];
            sp.ys.push_back(o);
        }
        sp.answers.assign(sp.ys.size(), {});
        sp.score = [score](const GameState&, const ex::Node& n)
        {
            FovScore f;
            f.won = score[static_cast<std::size_t>(n.root_act + 1)];
            return f;
        };
        ex::Exchange xc(sp, ex::Limits::Uncapped());
        ex::RootRules rr;
        rr.wins_ties = [&sp](int act) { return act >= 0 && sp.ys[static_cast<std::size_t>(act)].wins_ties; };
        return xc.Search(s, nullptr, ex::RootNode(), rr);
    };
    {   // all tied: the flagged option (2) wins over pass and over the unflagged option (1)
        const ex::Result r = run({ 0, 0, 0 }, { false, false, true });
        CHECK(r.best == 2);
        CHECK(r.scored == 3);
    }
    CHECK(run({ 0, 0, 0 }, { false, false, false }).best == 0);   // unflagged: the tie keeps pass
    CHECK(run({ 1, 0, 0 }, { false, false, true }).best == 0);    // pass strictly better
    CHECK(run({ 0, 2, 1 }, { false, false, true }).best == 1);    // an unflagged option strictly better wins
    CHECK(run({ 0, 1, 1 }, { false, true, false }).best == 1);    // the flagged first keeps a later tie
}

namespace
{
void LoadCards()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
Card RealCard(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE(d != nullptr);
    Card c = d->card;
    c.m_number = number;
    return c;
}
}  // namespace

TEST_CASE("W3-R45 R5: opresp::ExchangeMenu -- a hand Counterspell at every live opposing spell (top first), with "
          "counter_target and card_number; the casting zone moves the card")
{
    LoadCards();
    // Y (the responder, player 0 of `own`) holds Counterspell and two untapped Islands; X's state has their projections.
    GameState own = Fresh(), X = Fresh();
    for (int n : { 20, 21 })
    {
        Permanent p;
        p.card = RealCard("Island", n);
        p.controller_index = 0;
        p.owner_index = 0;
        own.battlefield.push_back(p);
        const duel::PublicView v = duel::Snapshot(own);
        for (const duel::PubPerm& pp : v.perms) { if (pp.perm.card.m_number == duel::kProjBase + n) { X.battlefield.push_back(pp.perm); } }
    }
    own.players[0].hand.push_back(RealCard("Counterspell", 12));
    // The stack: object 0 = X's Opalescence, object 1 = Y's Brainstorm (its own: not a target), object 2 = X's Counterspell.
    duelresp::ExchangeCtx c;
    c.window = duelhook::Window::AfterCast;
    c.holder_is_active = false;
    c.active = &X;
    c.owner = &own;
    c.level = 2;
    auto item = [](int ord, int ctrl, const char* name, int num, int target)
    {
        duelresp::ExchangeCtx::Item it;
        it.ordinal = ord;
        it.ctrl = ctrl;
        it.obj = Option::Obj::Spell;
        it.def = CardDatabase::Instance().Lookup(name);
        it.number = num;
        it.target = target;
        it.label = name;
        return it;
    };
    c.stack = { item(0, 0, "Opalescence", 50, -1), item(1, 1, "Brainstorm", 13, -1), item(2, 0, "Counterspell", 60, 1) };
    std::vector<Option> out;
    opresp::ExchangeMenu(c, out);
    REQUIRE(out.size() == 2u);
    CHECK(out[0].counter_target == 2);   // top first: X's Counterspell
    CHECK(out[1].counter_target == 0);   // then X's spell
    for (const Option& o : out)
    {
        CHECK(o.card_number == 12);
        CHECK(o.spell_number == 12);
        CHECK(o.counter == Option::Counter::Graveyard);
        REQUIRE(o.pay);
        GameState g = own;
        REQUIRE(ex::CastToStack(g, 0, o.card_number));   // the driver's move (D2): hand -> casting
        o.pay(g);
        CHECK(g.players[0].hand.empty());
        REQUIRE(g.players[0].casting.size() == 1u);
        REQUIRE(ex::LeaveCasting(g, 0, o.card_number, ex::kGraveyard));
        CHECK(g.players[0].casting.empty());
        REQUIRE(g.players[0].graveyard.size() == 1u);
        CHECK(g.players[0].graveyard.front().m_number == 12);
    }
    // A gone object (countered while waiting) is no target.
    c.stack[2].gone = true;
    out.clear();
    opresp::ExchangeMenu(c, out);
    REQUIRE(out.size() == 1u);
    CHECK(out[0].counter_target == 0);
}
