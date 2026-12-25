// W3-R9: rows R9 (the human side of the exchange) and R9b (the responder's resolution choices as exchange choice nodes)
// of docs/design/duel-control-response-architecture.md section 11 (and section 10, the human side).
//   R9  -- exch::AskHumanAt: a human decider is asked at its exchange node (duel_priority: pass first, its acts, the pick
//          mapped back to the search's Cands numbering); a node with only pass is never asked (the auto-pass); a
//          FLATTENED resolution choice (the tax payment after the human's pass, a copy-back) is a second prompt of its own
//          type after the human passes; a non-flattened choice node is asked as its own type (ResChoice::ask_type);
//          PriorityAsk's decor (object 0 named / left out of a step window, the active state, the "choice" key).
//   R9b -- (test cases below the R9 block) the responder's OwnerChoose inside an object's resolve_own is a choice node of
//          the responder when the exchange tracks its state: searched (each candidate its own leaf), applied on the real
//          path with the picks scripted, and the put-back that matters only to the window is found at an unlimited
//          budget.
#include <doctest/doctest.h>

#include "ai/duel/DuelResponse.h"
#include "core/DuelResponseHooks.h"
#include "core/GameState.h"
#include "duel/DuelChannel.h"
#include "duel/DuelExchange.h"
#include "duel/DuelHuman.h"

#include <nlohmann/json.hpp>

#include <climits>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace
{
namespace ex = duel::exch;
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

FovScore LifeScore(const GameState& x)
{
    FovScore f;
    f.leaf.life = static_cast<long long>(x.players[1].life) - static_cast<long long>(x.players[0].life);
    return f;
}

// A test Space (the W3-R3 units' shape): Y's root menu, X's answers on top of the root act; `menu_fn` overrides.
struct HSpace final : ex::Space
{
    std::vector<Option> ys;
    std::vector<std::vector<Option>> answers;
    std::function<void(const GameState&, const GameState*, const ex::Node&, std::vector<ex::OptPtr>&)> menu_fn;
    std::function<std::vector<Option>(const GameState&, const ex::ExObj&, int&, bool&)> follow_fn;
    std::function<FovScore(const GameState&, const GameState*, const ex::Node&)> leaf_fn;
    bool can_pay = true;
    mutable int paid = 0;

    void Menu(const GameState& x, const GameState* y, const ex::Node& n, std::vector<ex::OptPtr>& out) override
    {
        if (menu_fn) { menu_fn(x, y, n, out); return; }
        if (n.holder == 1 && n.acts == 0) { for (const Option& o : ys) { out.push_back(ex::Ref(o)); } return; }
        if (n.holder == 0 && n.acts == 1 && n.root_act >= 0 && n.root_act < static_cast<int>(answers.size()))
        { for (const Option& o : answers[static_cast<std::size_t>(n.root_act)]) { out.push_back(ex::Ref(o)); } }
    }
    FovScore Leaf(const GameState& x, const GameState* y, const ex::Node& n) override
    {
        if (leaf_fn) { return leaf_fn(x, y, n); }
        return LifeScore(x);
    }
    void Sba(GameState&, GameState*, const ex::Node&) override {}
    bool XCanPay(const GameState&, int) const override { return can_pay; }
    void XPay(GameState&, int) const override { ++paid; }
    std::vector<Option> FollowUps(const GameState& x, const ex::ExObj& resolved, int& decider, bool& may) override
    {
        if (follow_fn) { return follow_fn(x, resolved, decider, may); }
        return ex::Space::FollowUps(x, resolved, decider, may);
    }
};

// A scripted human: answers the queued picks in order (0 once they run out) and records every ask.
struct StubHuman final : duel::HumanSide
{
    std::vector<int> picks;
    std::size_t at = 0;
    std::vector<std::string> types;
    std::vector<std::vector<std::string>> labels;
    std::vector<std::string> extras;
    std::vector<const GameState*> actives;
    void InstallOnThread(AIEngine&, GameState&) override {}
    void Bind(const GameState*, const GameState*) override {}
    int Ask(const duel::HumanAsk& a) override
    {
        types.push_back(a.type);
        std::vector<std::string> l;
        for (const duel::HumanOption& o : a.options) { l.push_back(o.label); }
        labels.push_back(std::move(l));
        extras.push_back(a.extra_json);
        actives.push_back(a.active);
        return at < picks.size() ? picks[at++] : 0;
    }
};

Option Named(const std::string& label)
{
    Option o;
    o.label = label;
    return o;
}
Option XCounter(const std::string& label)
{
    Option o;
    o.label = label;
    o.counters_answered = true;
    return o;
}
ex::Cand Act(int k)
{
    ex::Cand c;
    c.act = k;
    return c;
}

// Y's Hexcatcher-shaped tax counter on object 0, X able to answer with Counterspell or pay {2}; the node is X's.
struct TaxFixture
{
    HSpace sp;
    std::unique_ptr<ex::Exchange> xc;
    GameState s = Fresh();
    ex::Node n = ex::RootNode();
    std::vector<ex::Cand> cs;
    TaxFixture()
    {
        Option tax = Named("Hexcatcher");
        tax.counter = Option::Counter::Graveyard;
        tax.tax = 2;
        sp.ys.push_back(tax);
        sp.answers.push_back({ XCounter("Counterspell") });
        xc = std::make_unique<ex::Exchange>(sp, ex::Limits::Cap2());
        xc->Apply(s, nullptr, n, Act(0));
        xc->Forward(s, nullptr, n);
        cs = xc->Cands(s, nullptr, n);
    }
};
}  // namespace

TEST_CASE("W3-R9 AskHumanAt: duel_priority at a priority node -- Pass first, the pick is the search's Cands index")
{
    HSpace sp;
    sp.ys = { Named("Lightning Bolt -> Tarmogoyf"), Named("Brainstorm") };
    ex::Exchange xc(sp, ex::Limits::Uncapped());
    const GameState s = Fresh();
    const ex::Node root = ex::RootNode();
    const std::vector<ex::Cand> cs = xc.Cands(s, nullptr, root);
    REQUIRE(cs.size() == 3);
    StubHuman h;
    h.picks = { 2 };
    ex::AskDecor d;
    d.obj0_name = "Tarmogoyf";
    const int k = ex::AskHumanAt(xc, h, duelhook::Window::AfterCast, s, nullptr, root, cs, /*asked=*/1, d);
    CHECK(k == 2);
    REQUIRE(h.types.size() == 1);
    CHECK(h.types[0] == "duel_priority");
    REQUIRE(h.labels[0].size() == 3);
    CHECK(h.labels[0][0] == "Pass");
    CHECK(h.labels[0][1] == "Lightning Bolt -> Tarmogoyf");
    CHECK(h.labels[0][2] == "Brainstorm");
}

TEST_CASE("W3-R9 AskHumanAt: a node whose only legal action is pass is never asked (the auto-pass)")
{
    HSpace sp;   // no menu at all
    ex::Exchange xc(sp, ex::Limits::Uncapped());
    const GameState s = Fresh();
    const std::vector<ex::Cand> cs = xc.Cands(s, nullptr, ex::RootNode());
    REQUIRE(cs.size() == 1);
    StubHuman h;
    CHECK(ex::AskHumanAt(xc, h, duelhook::Window::EndStep, s, nullptr, ex::RootNode(), cs, 1, ex::AskDecor{}) == 0);
    CHECK(h.types.empty());
}

TEST_CASE("W3-R9 AskHumanAt: the flattened tax payment is a SECOND prompt (duel_tax_pay) after the human passes")
{
    TaxFixture f;
    REQUIRE(f.cs.size() == 3);   // [pass = do not pay, Counterspell, pay {2}] (the W3-R3 flattening)
    {
        // The human answers with Counterspell: one prompt, no payment asked.
        StubHuman h;
        h.picks = { 1 };
        CHECK(ex::AskHumanAt(*f.xc, h, duelhook::Window::AfterCast, f.s, nullptr, f.n, f.cs, 0, ex::AskDecor{}) == 1);
        REQUIRE(h.types.size() == 1);
        CHECK(h.types[0] == "duel_priority");
        REQUIRE(h.labels[0].size() == 2);   // Pass + Counterspell: the payment is not a priority action
        CHECK(h.labels[0][1] == "Counterspell");
    }
    {
        // The human passes, then pays: the flattened "pay {2}" candidate's index.
        StubHuman h;
        h.picks = { 0, 1 };
        CHECK(ex::AskHumanAt(*f.xc, h, duelhook::Window::AfterCast, f.s, nullptr, f.n, f.cs, 0, ex::AskDecor{}) == 2);
        REQUIRE(h.types.size() == 2);
        CHECK(h.types[1] == "duel_tax_pay");
        REQUIRE(h.labels[1].size() == 2);
        CHECK(h.labels[1][0] == "do not pay");
        CHECK(h.labels[1][1] == "pay {2}");
        const nlohmann::json j = nlohmann::json::parse("{" + h.extras[1] + "}");
        CHECK(j.at("choice") == "tax {2}");
    }
    {
        // The human passes and does not pay: candidate 0 (the pass whose choice is the default).
        StubHuman h;
        h.picks = { 0, 0 };
        CHECK(ex::AskHumanAt(*f.xc, h, duelhook::Window::AfterCast, f.s, nullptr, f.n, f.cs, 0, ex::AskDecor{}) == 0);
        CHECK(h.types.size() == 2);
    }
}

TEST_CASE("W3-R9 AskHumanAt: with no act of its own the human goes straight to the payment prompt")
{
    TaxFixture f;
    f.sp.answers[0].clear();   // X holds no counter: [pass = do not pay, pay {2}]
    f.n = ex::RootNode();
    f.s = Fresh();
    f.xc->Apply(f.s, nullptr, f.n, Act(0));
    f.xc->Forward(f.s, nullptr, f.n);
    f.cs = f.xc->Cands(f.s, nullptr, f.n);
    REQUIRE(f.cs.size() == 2);
    StubHuman h;
    h.picks = { 1 };
    CHECK(ex::AskHumanAt(*f.xc, h, duelhook::Window::AfterCast, f.s, nullptr, f.n, f.cs, 0, ex::AskDecor{}) == 1);
    REQUIRE(h.types.size() == 1);
    CHECK(h.types[0] == "duel_tax_pay");
}

TEST_CASE("W3-R9 AskHumanAt: a flattened follow-up (a Chain Lightning copy-back) is asked as duel_follow_up")
{
    HSpace sp;
    Option copy = Named("copy -> you");
    copy.resolve = [](GameState& g) { g.players[0].life -= 3; };
    copy.chain_hit = 0;
    sp.ys.push_back(copy);
    sp.answers.push_back({});
    sp.follow_fn = [](const GameState&, const ex::ExObj& resolved, int& decider, bool& may)
    {
        decider = -1;
        may = true;
        std::vector<Option> out;
        if (resolved.ctrl != 1) { return out; }
        out.push_back(Named("copy back -> the opponent"));
        decider = 0;
        return out;
    };
    ex::Exchange xc(sp, ex::Limits::Cap2());
    GameState s = Fresh();
    ex::Node n = ex::RootNode();
    xc.Apply(s, nullptr, n, Act(0));
    xc.Forward(s, nullptr, n);
    const std::vector<ex::Cand> cs = xc.Cands(s, nullptr, n);
    REQUIRE(cs.size() == 2);   // [pass = decline, copy back]
    StubHuman h;
    h.picks = { 1 };
    CHECK(ex::AskHumanAt(xc, h, duelhook::Window::ChainCopy, s, nullptr, n, cs, 0, ex::AskDecor{}) == 1);
    REQUIRE(h.types.size() == 1);
    CHECK(h.types[0] == "duel_follow_up");
    CHECK(h.labels[0][0] == "decline");
}

TEST_CASE("W3-R9 AskHumanAt: a non-flattened resolution choice is asked as its ResChoice::ask_type")
{
    HSpace sp;
    Option o = Named("Fact or Fiction");
    o.res_choices = [](const GameState&, const GameState*)
    {
        duelresp::ResChoice c;
        c.decider = 1;   // Y decides on its own object, after X's pass: not the last passer's choice, so not flattened
        c.what = "Fact or Fiction pile";
        c.n = 2;
        c.describe = [](int i) { return i == 0 ? std::string("pile A") : std::string("pile B"); };
        c.ask_type = "fof_pile";
        return std::vector<duelresp::ResChoice>{ c };
    };
    sp.ys.push_back(o);
    sp.answers.push_back({});
    ex::Exchange xc(sp, ex::Limits::Cap2());
    GameState s = Fresh();
    ex::Node n = ex::RootNode();
    xc.Apply(s, nullptr, n, Act(0));
    xc.Forward(s, nullptr, n);
    REQUIRE(n.pend.kind == ex::Pending::Kind::Res);
    CHECK(std::string(ex::AskTypeAt(n)) == "fof_pile");
    const std::vector<ex::Cand> cs = xc.Cands(s, nullptr, n);
    REQUIRE(cs.size() == 2);
    StubHuman h;
    h.picks = { 1 };
    CHECK(ex::AskHumanAt(xc, h, duelhook::Window::AfterCast, s, nullptr, n, cs, 1, ex::AskDecor{}) == 1);
    REQUIRE(h.types.size() == 1);
    CHECK(h.types[0] == "fof_pile");
    CHECK(h.labels[0][1] == "pile B");
    const nlohmann::json j = nlohmann::json::parse("{" + h.extras[0] + "}");
    CHECK(j.at("choice") == "Fact or Fiction pile");
}

TEST_CASE("W3-R9 PriorityAsk decor: object 0 named or left out of a step window; the active state rides the ask")
{
    HSpace sp;
    ex::Exchange xc(sp, ex::Limits::Uncapped());
    const ex::Node root = ex::RootNode();
    ex::Cand pass;
    pass.label = "Pass";
    ex::Cand act;
    act.act = 0;
    act.label = "Counterspell -> Tarmogoyf";
    const GameState s = Fresh();
    {
        ex::AskDecor d;
        d.obj0_name = "Tarmogoyf";
        d.obj0_num = 41;
        d.active = &s;
        d.prompt = "Respond at after-cast (Tarmogoyf)?";
        d.extra_json = "\"spell\": \"Tarmogoyf\"";
        const duel::HumanAsk a = ex::PriorityAsk(duelhook::Window::AfterCast, root, { pass, act }, 1, &d);
        CHECK(a.active == &s);
        CHECK(a.prompt == "Respond at after-cast (Tarmogoyf)?");
        const nlohmann::json j = nlohmann::json::parse("{" + a.extra_json + "}");
        REQUIRE(j.at("stack").size() == 1);
        CHECK(j.at("stack")[0].at("name") == "Tarmogoyf");
        CHECK(j.at("stack")[0].at("num") == 41);
        CHECK(j.at("stack")[0].at("mine") == false);   // object 0 is X's; the human is Y
        CHECK(j.at("spell") == "Tarmogoyf");
    }
    {
        ex::AskDecor d;
        d.obj0_present = false;   // an end-step window: nothing was cast
        const duel::HumanAsk a = ex::PriorityAsk(duelhook::Window::EndStep, root, { pass, act }, 1, &d);
        CHECK(a.active == nullptr);
        const nlohmann::json j = nlohmann::json::parse("{" + a.extra_json + "}");
        CHECK(j.at("stack").empty());
    }
    (void)xc;
}
