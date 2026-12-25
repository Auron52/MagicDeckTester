// W3-R3: THE RESPONSE EXCHANGE (docs/design/duel-control-response-architecture.md section 3, rows R3 / R3b of
// section 11; src/duel/DuelExchange.h). One unit per rule the row lists, on a test Space with synthetic options (no
// card data, no forecast: a leaf is scored by the life difference, Y's side):
//   * cap 2 IS the one-level window: leaf for leaf, tie for tie, the same choice, answer, scored count and price count
//     as the one-level search (randomized; race ties and wins_ties included) -- the cap-2 identity (3.10). W3-R45 / R5
//     deleted duel::SearchResponse; its body is the test's reference (OneLevelRef) while cap 2 runs human windows;
//   * the tax as a choice node, flattened into X's decision at the old "pay {N}" answer's position (3.5);
//   * the Chain Lightning copy-backs as follow-ups, flattened at the old copy-back answers' positions (R3b);
//   * 117.3b re-priority and 117.3c stacking (uncapped only), a counter at a lower object, fizzle on a gone target
//     (no effect, no draw), flashback exile on counter / Remand (D2), the casting-empty invariant, the transposition
//     memo, a termination fuzz (uncapped, random menus whose acts spend a resource);
//   * a countered responder object runs neither resolve nor resolve_own (WP-C3's rule, now the exchange's).
#include <doctest/doctest.h>

#include "ai/duel/DuelResponse.h"
#include "core/GameState.h"
#include "duel/DuelChannel.h"
#include "duel/DuelExchange.h"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <memory>
#include <random>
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

bool Same(const FovScore& a, const FovScore& b) { return !(a < b) && !(b < a); }

Card MakeCard(int number, const std::string& name)
{
    Card c;
    c.m_name = name;
    c.RehashName();
    c.m_number = number;
    return c;
}

// A test Space. Cap-2 shape by default (Y's root menu, X's answers on top of the root act); `menu_fn` overrides.
struct TSpace final : ex::Space
{
    std::vector<Option> ys;                         // Y's root menu
    std::vector<std::vector<Option>> answers;       // X's answers per root act
    std::function<void(const GameState&, const ex::Node&, std::vector<ex::OptPtr>&)> menu_fn;
    std::function<std::vector<Option>(const GameState&, const ex::ExObj&, int&, bool&)> follow_fn;
    bool can_pay = true;
    mutable int paid = 0;
    int sbas = 0;
    // When set, `sbas` counts only the SBAs run on this state: Exchange::Cands' flattening look-ahead runs Pass (and so a
    // leaf's SBA) on a scratch COPY, which must not count as the real path's SBA.
    const GameState* real = nullptr;
    int leaf_calls = 0;
    int leaf_class = INT32_MIN;   // INT32_MIN: the default (the root act)

    void Menu(const GameState& x, const GameState* y, const ex::Node& n, std::vector<ex::OptPtr>& out) override
    {
        (void)y;
        if (menu_fn) { menu_fn(x, n, out); return; }
        if (n.holder == 1 && n.acts == 0) { for (const Option& o : ys) { out.push_back(ex::Ref(o)); } return; }
        if (n.holder == 0 && n.acts == 1 && n.root_act >= 0 && n.root_act < static_cast<int>(answers.size()))
        { for (const Option& o : answers[static_cast<std::size_t>(n.root_act)]) { out.push_back(ex::Ref(o)); } }
    }
    FovScore Leaf(const GameState& x, const GameState* y, const ex::Node& n) override
    {
        (void)y;
        (void)n;
        ++leaf_calls;
        return LifeScore(x);
    }
    void Sba(GameState& x, GameState* y, const ex::Node& n) override
    {
        (void)y;
        (void)n;
        if (real == nullptr || &x == real) { ++sbas; }
    }
    bool XCanPay(const GameState& x, int n) const override
    {
        (void)x;
        (void)n;
        return can_pay;
    }
    void XPay(GameState& x, int n) const override
    {
        (void)x;   // the payment is mana: counted, not scored
        (void)n;
        ++paid;
    }
    std::vector<Option> FollowUps(const GameState& x, const ex::ExObj& resolved, int& decider, bool& may) override
    {
        if (follow_fn) { return follow_fn(x, resolved, decider, may); }
        return ex::Space::FollowUps(x, resolved, decider, may);
    }
    int LeafClass(const ex::Node& n) const override { return leaf_class == INT32_MIN ? n.root_act : leaf_class; }
};

Option Burn(const std::string& label, int dmg)
{
    Option o;
    o.label = label;
    o.resolve = [dmg](GameState& g) { g.players[0].life -= dmg; };
    return o;
}
Option XCounter(const std::string& label, int gain = 0)
{
    Option o;
    o.label = label;
    o.counters_answered = true;
    if (gain != 0) { o.resolve = [gain](GameState& g) { g.players[0].life += gain; }; }
    return o;
}
ex::Cand Act(int k)
{
    ex::Cand c;
    c.act = k;
    return c;
}
ex::Cand PassC() { return ex::Cand{}; }

// W3-R45 / R5: the one-level window's search (the deleted duel::SearchResponse), kept HERE as the reference the cap-2
// exchange is checked against -- cap 2 still runs every window with a human side (until R9), so its identity matters.
duel::RespSearchResult OneLevelRef(const GameState& s, int n_y, const std::function<int(int y)>& n_x,
                                   const std::function<int(GameState& probe, int y, int x, int det)>& play,
                                   const std::function<FovScore(GameState& probe, int resume, int y, int x, int det)>& score,
                                   bool race_ties, const std::function<bool(int y)>& wins_ties)
{
    duel::RespSearchResult out;
    auto leaf = [&](int y, int x)
    {
        ++out.scored;
        GameState probe = s;
        const int resume = play(probe, y, x, 0);
        return score(probe, resume, y, x, 0);
    };
    out.pass_score = leaf(0, 0);
    out.best_score = out.pass_score;
    for (int y = 1; y <= n_y; ++y)
    {
        FovScore ans = leaf(y, 0);
        int ans_x = 0;
        const int nx = n_x ? std::max(0, n_x(y)) : 0;
        for (int x = 1; x <= nx; ++x)
        {
            const FovScore f = leaf(y, x);
            if (f < ans) { ans = f; ans_x = x; }
        }
        const bool tie_win = wins_ties && wins_ties(y) && !(out.y != 0 && wins_ties(out.y)) && !(ans < out.best_score);
        if (out.best_score < ans || tie_win) { out.best_score = ans; out.y = y; out.x = ans_x; }
    }
    if (race_ties && out.y != 0 && !(wins_ties && wins_ties(out.y)) && !out.pass_score.RaceLess(out.best_score))
    {
        out.demoted = out.y;
        out.y = 0;
        out.x = 0;
        out.best_score = out.pass_score;
    }
    return out;
}
}  // namespace

TEST_CASE("W3-R3 cap 2: the exchange is the one-level window's search, leaf for leaf (randomized; ties, race ties, "
          "wins_ties)")
{
    for (int seed = 1; seed <= 300; ++seed)
    {
        std::mt19937 rng(static_cast<unsigned>(seed));
        TSpace sp;
        const int ny = static_cast<int>(rng() % 4);
        for (int y = 0; y < ny; ++y)
        {
            Option o = Burn("y" + std::to_string(y), static_cast<int>(rng() % 5) - 1);
            if (rng() % 3 == 0)
            {
                const int cost = static_cast<int>(rng() % 3);
                o.pay_active = [cost](GameState& g) { g.players[1].life -= cost; };
            }
            o.wins_ties = rng() % 5 == 0;
            sp.ys.push_back(std::move(o));
            std::vector<Option> a;
            const int nx = static_cast<int>(rng() % 3);
            for (int x = 0; x < nx; ++x)
            {
                Option q = XCounter("x" + std::to_string(y) + "." + std::to_string(x), static_cast<int>(rng() % 3));
                q.counters_answered = rng() % 4 != 0;   // a non-counter answer resolves, then Y's option does
                if (rng() % 2 == 0)
                {
                    const int cost = static_cast<int>(rng() % 2);
                    q.pay_active = [cost](GameState& g) { g.players[0].life -= cost; };
                }
                a.push_back(std::move(q));
            }
            sp.answers.push_back(std::move(a));
        }
        const bool race = rng() % 2 == 0;
        GameState s = Fresh();
        ex::Exchange xc(sp, ex::Limits::Cap2());
        ex::RootRules rr;
        rr.race_ties = race;
        rr.wins_ties = [&sp](int act) { return sp.ys[static_cast<std::size_t>(act)].wins_ties; };
        const ex::Result er = xc.Search(s, nullptr, ex::RootNode(), rr);

        const duel::RespSearchResult old = OneLevelRef(
            s, ny, [&sp](int y) { return static_cast<int>(sp.answers[static_cast<std::size_t>(y - 1)].size()); },
            [&sp](GameState& g, int y, int x, int)
            {
                if (y == 0) { return 0; }
                const Option& yo = sp.ys[static_cast<std::size_t>(y - 1)];
                if (yo.pay_active) { yo.pay_active(g); }
                bool countered = false;
                if (x > 0)
                {
                    const Option& xo = sp.answers[static_cast<std::size_t>(y - 1)][static_cast<std::size_t>(x - 1)];
                    if (xo.pay_active) { xo.pay_active(g); }
                    if (xo.resolve) { xo.resolve(g); }
                    countered = xo.counters_answered;
                }
                if (!countered && yo.resolve) { yo.resolve(g); }
                return 0;
            },
            [](GameState& g, int, int, int, int) { return LifeScore(g); }, race,
            [&sp](int y) { return y > 0 && sp.ys[static_cast<std::size_t>(y - 1)].wins_ties; });

        INFO("seed " << seed);
        CHECK(er.best == old.y);
        const int x = (er.best > 0 && !er.pv[static_cast<std::size_t>(er.best)].empty())
                    ? er.pv[static_cast<std::size_t>(er.best)].front() : 0;
        CHECK(x == old.x);
        CHECK(er.scored == old.scored);
        CHECK(er.demoted == old.demoted);
        CHECK(Same(er.best_score, old.best_score));
        CHECK(Same(er.pass_score, old.pass_score));
        int count = 1;
        for (const auto& a : sp.answers) { count += 1 + static_cast<int>(a.size()); }
        CHECK(xc.CountLeaves(s, nullptr, ex::RootNode()) == count);   // the one-level price count (fc_n)
        // One sample: Combine is Search, byte for byte.
        const ex::Result one = ex::Combine({ er }, rr, true);
        CHECK(one.best == er.best);
        // The real path reproduces the searched leaf.
        GameState real = s;
        ex::Node rn = ex::RootNode();
        xc.Follow(real, nullptr, rn, { er.best, x });
        CHECK(rn.leaf);
    }
}

TEST_CASE("W3-R3 cap 2: no stacking, no re-priority, one SBA at the leaf only when something was pushed")
{
    TSpace sp;
    sp.ys.push_back(Burn("bolt", 3));
    sp.answers.push_back({ XCounter("counter") });
    ex::Exchange xc(sp, ex::Limits::Cap2());
    GameState s = Fresh();
    sp.real = &s;   // the flattening look-ahead's SBA on its scratch copy is not the leaf's
    ex::Node n = ex::RootNode();
    xc.Apply(s, nullptr, n, Act(0));
    CHECK(n.holder == 1);
    CHECK(n.just_acted);
    CHECK(xc.Cands(s, nullptr, n).size() == 1);   // Y may not stack at cap 2: pass only
    xc.Forward(s, nullptr, n);
    CHECK(n.holder == 0);
    CHECK(xc.Cands(s, nullptr, n).size() == 2);   // X: pass, counter
    xc.Apply(s, nullptr, n, PassC());   // X passes: Y passes in turn (forced), bolt resolves
    xc.Forward(s, nullptr, n);
    CHECK(n.leaf);   // no re-priority after the resolution at cap 2
    CHECK(s.players[0].life == 17);
    CHECK(sp.sbas == 1);
    // A pass leaf never ran the SBA.
    TSpace sp2;
    ex::Exchange xc2(sp2, ex::Limits::Cap2());
    GameState s2 = Fresh();
    ex::Node n2 = ex::RootNode();
    xc2.Apply(s2, nullptr, n2, PassC());
    CHECK(n2.leaf);
    CHECK(sp2.sbas == 0);
}

TEST_CASE("W3-R3 117.3b: after a resolution the ACTIVE player receives priority (uncapped)")
{
    TSpace sp;
    const Option bolt = Burn("bolt", 3);
    const Option gain = XCounter("gain", 1);
    sp.menu_fn = [&](const GameState& x, const ex::Node& n, std::vector<ex::OptPtr>& out)
    {
        (void)x;
        if (n.holder == 1 && n.acts == 0) { out.push_back(ex::Ref(bolt)); }
        if (n.holder == 0 && n.resolved_any && n.acts_x == 0) { out.push_back(ex::Ref(gain)); }
    };
    ex::Exchange xc(sp, ex::Limits::Uncapped());
    GameState s = Fresh();
    ex::Node n = ex::RootNode();
    xc.Apply(s, nullptr, n, Act(0));    // Y bolts
    xc.Apply(s, nullptr, n, PassC());   // Y passes
    CHECK(n.holder == 0);
    xc.Apply(s, nullptr, n, PassC());   // X passes: the bolt resolves
    CHECK(s.players[0].life == 17);
    CHECK_FALSE(n.leaf);
    CHECK(n.holder == 0);                // 117.3b
    CHECK(n.passes == 0);
    const std::vector<ex::Cand> cs = xc.Cands(s, nullptr, n);
    REQUIRE(cs.size() == 2);             // pass, and X's act after the resolution (re-priority)
    CHECK(cs[1].label == "gain");
}

TEST_CASE("W3-R3 117.3c: the player who acted keeps priority and may act again (uncapped)")
{
    TSpace sp;
    const Option a = Burn("a", 1), b = Burn("b", 2);
    sp.menu_fn = [&](const GameState& x, const ex::Node& n, std::vector<ex::OptPtr>& out)
    {
        (void)x;
        if (n.holder == 1 && n.acts == 0) { out.push_back(ex::Ref(a)); }
        else if (n.holder == 1 && n.acts == 1) { out.push_back(ex::Ref(b)); }
    };
    ex::Exchange xc(sp, ex::Limits::Uncapped());
    GameState s = Fresh();
    ex::Node n = ex::RootNode();
    xc.Apply(s, nullptr, n, Act(0));
    CHECK(n.holder == 1);
    const std::vector<ex::Cand> cs = xc.Cands(s, nullptr, n);
    REQUIRE(cs.size() == 2);   // Y may stack its second act on its first
    xc.Apply(s, nullptr, n, Act(0));
    CHECK(n.st.objs.size() == 3);
    // Pass, pass: b (on top) resolves first, then X gets priority (117.3b), then a.
    xc.Apply(s, nullptr, n, PassC());
    xc.Apply(s, nullptr, n, PassC());
    CHECK(s.players[0].life == 18);
    xc.Forward(s, nullptr, n);
    CHECK(n.leaf);
    CHECK(s.players[0].life == 17);
}

TEST_CASE("W3-R3 a counter at a LOWER object: the object above it still resolves, the target never does")
{
    TSpace sp;
    const Option bolt = Burn("bolt", 3);                  // Y, ordinal 1
    Option gain = XCounter("gain", 2);                    // X, ordinal 2: not a counter
    gain.counters_answered = false;
    Option ycounter;                                      // Y, ordinal 3: counters the window's spell (object 0)
    ycounter.label = "counter the spell";
    ycounter.counter = Option::Counter::Graveyard;
    ycounter.counter_target = 0;
    Option xcounter = XCounter("counter the bolt");       // X, ordinal 4: counters ordinal 1 (lower than the top)
    xcounter.counter_target = 1;
    sp.menu_fn = [&](const GameState& x, const ex::Node& n, std::vector<ex::OptPtr>& out)
    {
        (void)x;
        if (n.acts == 0 && n.holder == 1) { out.push_back(ex::Ref(bolt)); }
        else if (n.acts == 1 && n.holder == 0) { out.push_back(ex::Ref(gain)); }
        else if (n.acts == 2 && n.holder == 1) { out.push_back(ex::Ref(ycounter)); }
        else if (n.acts == 3 && n.holder == 0) { out.push_back(ex::Ref(xcounter)); }
    };
    ex::Exchange xc(sp, ex::Limits::Uncapped());
    GameState s = Fresh();
    ex::Node n = ex::RootNode();
    xc.Apply(s, nullptr, n, Act(0));
    xc.Apply(s, nullptr, n, PassC());
    xc.Apply(s, nullptr, n, Act(0));   // X: gain
    xc.Apply(s, nullptr, n, PassC());
    xc.Apply(s, nullptr, n, Act(0));   // Y: counter object 0
    xc.Apply(s, nullptr, n, PassC());
    xc.Apply(s, nullptr, n, Act(0));   // X: counter the bolt (ordinal 1, under gain and Y's counter)
    REQUIRE(n.st.objs.size() == 5);
    CHECK(n.st.objs.back().target == 1);
    // Everyone passes from here on.
    while (!n.leaf) { xc.Apply(s, nullptr, n, PassC()); }
    CHECK(n.fin.countered);                  // Y's counter (lower than X's) resolved
    CHECK(s.players[0].life == 22);          // gain resolved (+2); the bolt never did
}

TEST_CASE("W3-R3 608.2b: a counter whose target is gone FIZZLES -- no effect, no draw (Dismiss)")
{
    // Y bolts (1); X counters it with a Dismiss-like counter (2 -> 1: an effect and a draw, both markers), then stacks a
    // second counter of the bolt (3 -> 1). 3 resolves first: the bolt is gone; 2 then fizzles -- its effect never runs and
    // its draw is never queued.
    TSpace sp;
    const Option bolt = Burn("bolt", 3);
    Option xa = XCounter("Dismiss the bolt");
    xa.counter_target = 1;
    xa.resolve = [](GameState& g) { g.players[0].life += 100; };
    xa.resolve_own = [](GameState& g) { g.players[0].life += 1; };
    Option xb = XCounter("Counterspell the bolt");
    xb.counter_target = 1;
    sp.menu_fn = [&](const GameState& x, const ex::Node& n, std::vector<ex::OptPtr>& out)
    {
        (void)x;
        if (n.holder == 1 && n.acts == 0) { out.push_back(ex::Ref(bolt)); }
        else if (n.holder == 0 && n.acts == 1) { out.push_back(ex::Ref(xa)); }
        else if (n.holder == 0 && n.acts == 2) { out.push_back(ex::Ref(xb)); }
    };
    ex::Exchange xc(sp, ex::Limits::Uncapped());
    GameState s = Fresh();
    ex::Node n = ex::RootNode();
    xc.Apply(s, nullptr, n, Act(0));    // Y: bolt (1)
    xc.Apply(s, nullptr, n, PassC());
    xc.Apply(s, nullptr, n, Act(0));    // X: Dismiss the bolt (2 -> 1)
    xc.Apply(s, nullptr, n, Act(0));    // X stacks: Counterspell the bolt (3 -> 1)
    REQUIRE(n.st.objs.size() == 4);
    while (!n.leaf) { xc.Apply(s, nullptr, n, PassC()); }
    CHECK(s.players[0].life == 20);     // the bolt never resolved, and the fizzled counter's effect never ran
    for (const ex::YOp& op : n.yops) { CHECK(op.kind != ex::YOp::Kind::ResolveOwn); }   // no draw

    // targets_legal false on resolution: the object does nothing (cap 2 reads it too).
    TSpace sp2;
    Option bolt2 = Burn("bolt at a gone creature", 3);
    bolt2.targets_legal = [](const GameState&, const GameState*, const duelresp::ExStack&) { return false; };
    bolt2.resolve_own = [](GameState& g) { g.players[0].life += 1; };
    sp2.ys.push_back(bolt2);
    sp2.answers.resize(1);
    ex::Exchange xc2(sp2, ex::Limits::Cap2());
    GameState s2 = Fresh();
    ex::Node m = ex::RootNode();
    xc2.Follow(s2, nullptr, m, { 1 });
    CHECK(m.leaf);
    CHECK(s2.players[0].life == 20);
    CHECK(m.yops.empty());
}

TEST_CASE("W3-R3 D2: a flashback card countered by Remand is EXILED, never returned (CR 702.34a)")
{
    CHECK(ex::LeaveDest(Option::Leave::ExileAlways, ex::kHand) == ex::kExile);
    CHECK(ex::LeaveDest(Option::Leave::ExileAlways, ex::kGraveyard) == ex::kExile);
    CHECK(ex::LeaveDest(Option::Leave::ExileIfGraveyard, ex::kGraveyard) == ex::kExile);
    CHECK(ex::LeaveDest(Option::Leave::ExileIfGraveyard, ex::kHand) == ex::kHand);
    CHECK(ex::LeaveDest(Option::Leave::None, ex::kGraveyard) == ex::kNowhere);
    TSpace sp;
    Option fb;                                   // X casts a flashback card (number 501) from its hand
    fb.label = "flashback";
    fb.card_number = 501;
    fb.leave = Option::Leave::ExileAlways;
    fb.resolve = [](GameState& g) { g.players[1].life -= 5; };
    Option remand;
    remand.label = "Remand";
    remand.counter = Option::Counter::Hand;
    remand.counter_target = 1;
    sp.menu_fn = [&](const GameState& x, const ex::Node& n, std::vector<ex::OptPtr>& out)
    {
        (void)x;
        if (n.holder == 0 && n.acts == 0) { out.push_back(ex::Ref(fb)); }
        else if (n.holder == 1 && n.acts == 1) { out.push_back(ex::Ref(remand)); }
    };
    ex::Exchange xc(sp, ex::Limits::Uncapped());
    GameState s = Fresh();
    const std::size_t hand0 = s.players[0].hand.size(), exile0 = s.exile.size();
    s.players[0].hand.push_back(MakeCard(501, "Flashback Card"));
    ex::Node n = ex::RootNode(/*holder=*/0, /*passes=*/0);
    xc.Apply(s, nullptr, n, Act(0));
    CHECK(s.players[0].hand.size() == hand0);
    REQUIRE(s.players[0].casting.size() == 1);   // on the stack, in no other zone
    xc.Apply(s, nullptr, n, PassC());
    xc.Apply(s, nullptr, n, Act(0));             // Y: Remand it
    while (!n.leaf) { xc.Apply(s, nullptr, n, PassC()); }
    CHECK(s.players[1].life == 20);              // countered: no effect
    CHECK(s.players[0].hand.size() == hand0);    // Remand's "to its owner's hand" is replaced by the exile
    REQUIRE(s.exile.size() == exile0 + 1);
    CHECK(s.exile.back().m_number == 501);
    CHECK(ex::CastingEmpty(s, nullptr));         // the casting-empty invariant at the leaf
}

TEST_CASE("W3-R3 D2: the casting-empty invariant -- a resolved card reaches its zone, nothing is left in passing")
{
    TSpace sp;
    Option spell;
    spell.label = "X's instant";
    spell.card_number = 600;
    sp.menu_fn = [&](const GameState& x, const ex::Node& n, std::vector<ex::OptPtr>& out)
    {
        (void)x;
        if (n.holder == 0 && n.acts == 0) { out.push_back(ex::Ref(spell)); }
    };
    ex::Exchange xc(sp, ex::Limits::Uncapped());
    GameState s = Fresh();
    const std::size_t gy0 = s.players[0].graveyard.size();
    s.players[0].hand.push_back(MakeCard(600, "Instant"));
    ex::Node n = ex::RootNode(0, 0);
    xc.Follow(s, nullptr, n, { 1 });
    CHECK(n.leaf);
    CHECK(ex::CastingEmpty(s, nullptr));
    REQUIRE(s.players[0].graveyard.size() == gy0 + 1);
    CHECK(s.players[0].graveyard.back().m_number == 600);
    // The search reaches every leaf with the zone empty (LeafValue aborts otherwise).
    GameState s2 = Fresh();
    s2.players[0].hand.push_back(MakeCard(600, "Instant"));
    const ex::Result r = xc.Search(s2, nullptr, ex::RootNode(0, 0));
    CHECK(r.scored >= 2);
}

TEST_CASE("W3-R3 3.5: the tax is X's choice node, flattened at the old \"pay {N}\" position")
{
    TSpace sp;
    Option tax;
    tax.label = "Hexcatcher";
    tax.counter = Option::Counter::Graveyard;
    tax.tax = 2;
    sp.ys.push_back(tax);
    sp.answers.push_back({ XCounter("Counterspell") });
    ex::Exchange xc(sp, ex::Limits::Cap2());
    GameState s = Fresh();
    ex::Node n = ex::RootNode();
    xc.Apply(s, nullptr, n, Act(0));
    xc.Forward(s, nullptr, n);
    std::vector<ex::Cand> cs = xc.Cands(s, nullptr, n);
    REQUIRE(cs.size() == 3);
    CHECK(cs[0].IsPass());
    CHECK(cs[0].choice == 0);            // pass = "do not pay" (the default sits at pass's position)
    CHECK(cs[1].label == "Counterspell");
    CHECK(cs[2].label == "pay {2}");     // after the acts: the old answer list's order
    {
        GameState g = s;
        ex::Node m = n;
        xc.Apply(g, nullptr, m, cs[0]);
        xc.Forward(g, nullptr, m);
        CHECK(m.leaf);
        CHECK(m.fin.countered);
    }
    {
        GameState g = s;
        ex::Node m = n;
        const int paid0 = sp.paid;
        xc.Apply(g, nullptr, m, cs[2]);
        xc.Forward(g, nullptr, m);
        CHECK(m.leaf);
        CHECK_FALSE(m.fin.countered);
        CHECK(sp.paid == paid0 + 1);
    }
    // X cannot pay: no choice node, pass is a plain pass (today's list had no "pay" answer then).
    sp.can_pay = false;
    GameState s2 = Fresh();
    ex::Node n2 = ex::RootNode();
    xc.Apply(s2, nullptr, n2, Act(0));
    xc.Forward(s2, nullptr, n2);
    cs = xc.Cands(s2, nullptr, n2);
    REQUIRE(cs.size() == 2);
    CHECK(cs[0].choice == -1);
    // The price count: 1 + (1 + |answers|) with the pay answer counted, as the one-level window counted it.
    sp.can_pay = true;
    CHECK(xc.CountLeaves(Fresh(), nullptr, ex::RootNode()) == 1 + 1 + 2);
}

TEST_CASE("W3-R3 R3b: Chain Lightning copy-backs are FOLLOW-UPS, flattened at the old copy-back answers' positions")
{
    TSpace sp;
    Option copy = Burn("copy -> X", 3);
    copy.chain_hit = 0;   // the copy hit the active side
    sp.ys.push_back(copy);
    sp.answers.push_back({ XCounter("Counterspell") });
    sp.follow_fn = [](const GameState& x, const ex::ExObj& resolved, int& decider, bool& may)
    {
        (void)x;
        decider = -1;
        may = true;
        std::vector<Option> out;
        if (resolved.ctrl != 1 || resolved.opt == nullptr || resolved.opt->chain_hit != 0) { return out; }
        for (int t = 0; t < 2; ++t)
        {
            Option b = Burn("copy back #" + std::to_string(t), 0);
            b.resolve = [](GameState& g) { g.players[1].life -= 3; };
            b.chain_hit = 1;
            out.push_back(std::move(b));
        }
        decider = 0;
        return out;
    };
    ex::Exchange xc(sp, ex::Limits::Cap2());
    GameState s = Fresh();
    ex::Node n = ex::RootNode();
    xc.Apply(s, nullptr, n, Act(0));
    xc.Forward(s, nullptr, n);
    const std::vector<ex::Cand> cs = xc.Cands(s, nullptr, n);
    REQUIRE(cs.size() == 4);
    CHECK(cs[0].choice == 0);            // pass = decline
    CHECK(cs[1].label == "Counterspell");
    CHECK(cs[2].label == "copy back #0");
    CHECK(cs[3].label == "copy back #1");
    auto follow = [&](int k, int& chain_last, int& xlife, int& ylife)
    {
        GameState g = Fresh();
        ex::Node m = ex::RootNode();
        xc.Follow(g, nullptr, m, { 1, k });
        CHECK(m.leaf);
        chain_last = m.fin.chain_last;
        xlife = g.players[0].life;
        ylife = g.players[1].life;
    };
    int cl = 0, xl = 0, yl = 0;
    follow(0, cl, xl, yl);
    CHECK(cl == 0);                      // declined: the chain's last copy hit X (the driver then ends the chain)
    CHECK(xl == 17);
    follow(1, cl, xl, yl);
    CHECK(cl == -1);                     // countered
    CHECK(xl == 20);
    follow(2, cl, xl, yl);
    CHECK(cl == 1);                      // copied back at Y: Y may continue
    CHECK(xl == 17);
    CHECK(yl == 17);
}

TEST_CASE("W3-R3 cap 2: a countered responder object runs neither resolve nor resolve_own; its costs stand")
{
    TSpace sp;
    Option dismiss;
    dismiss.label = "Dismiss";
    dismiss.counter = Option::Counter::Graveyard;
    dismiss.resolve = [](GameState& g) { g.players[1].life += 9; };   // marker
    dismiss.resolve_own = [](GameState& g) { g.players[0].life += 1; };
    dismiss.pay = [](GameState& g) { g.players[0].life -= 1; };
    sp.ys.push_back(dismiss);
    sp.answers.push_back({ XCounter("Counterspell") });
    ex::Exchange xc(sp, ex::Limits::Cap2());
    GameState s = Fresh();
    ex::Node n = ex::RootNode();
    xc.Follow(s, nullptr, n, { 1, 1 });
    CHECK(n.leaf);
    CHECK(s.players[1].life == 20);
    CHECK_FALSE(n.fin.countered);
    bool pay = false;
    for (const ex::YOp& op : n.yops)
    {
        CHECK(op.kind != ex::YOp::Kind::ResolveOwn);
        if (op.kind == ex::YOp::Kind::Pay) { pay = true; }
    }
    CHECK(pay);
    // Not answered: it resolves, its own-state part queued after its cost.
    GameState s2 = Fresh();
    ex::Node n2 = ex::RootNode();
    xc.Follow(s2, nullptr, n2, { 1, 0 });
    CHECK(n2.fin.countered);
    CHECK(s2.players[1].life == 29);
    REQUIRE(n2.yops.size() == 2);
    CHECK(n2.yops[0].kind == ex::YOp::Kind::Pay);
    CHECK(n2.yops[1].kind == ex::YOp::Kind::ResolveOwn);
}

TEST_CASE("W3-R3 3.6: the transposition memo takes the stored score for an identical leaf, and counts it scored")
{
    TSpace sp;
    sp.ys.push_back(Burn("a", 1));
    sp.ys.push_back(Burn("b", 1));   // the same effect: the same leaf state
    sp.answers.resize(2);
    sp.leaf_class = -2;              // the leaf does not read the root act
    ex::Exchange xc(sp, ex::Limits::Cap2());
    const ex::Result r = xc.Search(Fresh(), nullptr, ex::RootNode());
    CHECK(r.scored == 3);
    CHECK(r.transposed == 1);
    CHECK(sp.leaf_calls == 2);
    CHECK(r.best == 1);              // ties keep the earlier candidate
    // With the root act in the key (the default), no hit.
    TSpace sp2;
    sp2.ys = sp.ys;
    sp2.answers.resize(2);
    ex::Exchange xc2(sp2, ex::Limits::Cap2());
    const ex::Result r2 = xc2.Search(Fresh(), nullptr, ex::RootNode());
    CHECK(r2.transposed == 0);
    CHECK(sp2.leaf_calls == 3);
}

TEST_CASE("W3-R3 3.3: termination fuzz -- random uncapped menus whose acts spend a resource always finish")
{
    for (int seed = 1; seed <= 40; ++seed)
    {
        TSpace sp;
        // A side's acts: one per card left in its hand in X's state (player 0 = X, player 1 = Y's projection); an act
        // spends its card (pay_active discards it). Counters aim at a pseudo-random live object.
        std::vector<std::unique_ptr<Option>> pool;
        sp.menu_fn = [&pool, seed](const GameState& x, const ex::Node& n, std::vector<ex::OptPtr>& out)
        {
            const int who = n.holder;
            const std::vector<Card>& hand = x.players[static_cast<std::size_t>(who)].hand;
            for (std::size_t i = 0; i < hand.size(); ++i)
            {
                const int num = hand[i].m_number;
                const std::uint32_t h = static_cast<std::uint32_t>(num * 2654435761u + static_cast<unsigned>(n.acts) * 40503u
                                                                   + static_cast<unsigned>(seed));
                auto o = std::make_unique<Option>();
                o->label = "card " + std::to_string(num);
                o->pay_active = [who, num](GameState& g)
                {
                    std::vector<Card>& hd = g.players[static_cast<std::size_t>(who)].hand;
                    for (std::size_t j = 0; j < hd.size(); ++j)
                    { if (hd[j].m_number == num) { hd.erase(hd.begin() + static_cast<std::ptrdiff_t>(j)); break; } }
                };
                const int dmg = static_cast<int>(h % 4);
                o->resolve = [who, dmg](GameState& g) { g.players[static_cast<std::size_t>(1 - who)].life -= dmg; };
                if (h % 3 == 0 && n.st.objs.size() > 0)
                {
                    const ex::ExObj& t = n.st.objs[(h / 3) % n.st.objs.size()];
                    if (!t.gone) { o->counter_target = t.ordinal; }
                }
                if (h % 5 == 0)
                {
                    // A follow-up of the other side's choice: free, so it spends nothing -- but follow-ups come only from
                    // resolving objects, so it cannot loop.
                    o->on_resolve_push = [](const GameState&, const GameState*) { return std::vector<Option>{ Burn("trigger", 1) }; };
                    o->push_decider = 1 - who;
                }
                out.push_back(ex::Ref(*o));
                pool.push_back(std::move(o));
            }
        };
        GameState s = Fresh();
        for (int k = 0; k < 2; ++k)
        {
            s.players[0].hand.push_back(MakeCard(700 + k, "x card"));
            s.players[1].hand.push_back(MakeCard(800 + k, "y card"));
        }
        ex::Exchange xc(sp, ex::Limits::Uncapped());
        const ex::Result r = xc.Search(s, nullptr, ex::RootNode());
        INFO("seed " << seed);
        CHECK(r.scored > 0);
        CHECK(r.max_level <= 4);   // four cards: at most four acts
        CHECK(xc.CountLeaves(s, nullptr, ex::RootNode()) <= r.scored);   // distinct leaves after transposition
        std::vector<int> line;
        if (r.cands.size() > 1) { line.push_back(r.best); }
        if (!r.pv.empty())
        {
            const std::vector<int>& below = r.pv[static_cast<std::size_t>(r.best)];
            line.insert(line.end(), below.begin(), below.end());
        }
        GameState real = s;
        ex::Node rn = ex::RootNode();
        xc.Follow(real, nullptr, rn, line);
        CHECK(rn.leaf);
        CHECK(ex::CastingEmpty(real, nullptr));
    }
}
