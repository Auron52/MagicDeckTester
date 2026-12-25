// W3-MODAL (control decks, R6 duel side + R8, on P4): the duel completions of the modal shape (our own permanent as a
// bounce target, the active side's decking draw, the steal live, TricksOf), C8 (a control change crosses the channel as
// MsgKind::Steal, the owner lends the card and gets it back where it goes), the wire codec of Steal / Given::stolen, and
// C9's menu half (Sublime Epiphany's counter-ability plans at an S1 trigger point only). The FoF separator search lives
// in DuelModal.inc (DuelRunner.cpp's anonymous namespace) and is covered by the duel runs, not here.
#include <doctest/doctest.h>

#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentResponses.h"
#include "ai/EngineFlags.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/DuelResponseHooks.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/ModalSpell.h"
#include "duel/DuelChannel.h"
#include "duel/DuelWire.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
using duel::kProjBase;
using duelhook::Window;
using duelresp::Option;

void W3MLoad()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

Card W3MCard(const std::string& name, int number)
{
    W3MLoad();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}

void W3MPut(GameState& s, const std::string& name, int number, int ctrl = 0)
{
    Permanent p;
    p.card = W3MCard(name, number);
    p.controller_index = ctrl;
    p.owner_index = ctrl;
    s.battlefield.push_back(p);
}

GameState W3MDuel()
{
    W3MLoad();
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    return s;
}

// Our permanent (player 0 of `own`) and its projection in X's state (controller 1), as Snapshot makes it.
void W3MOurs(GameState& own, GameState& X, const std::string& name, int number)
{
    W3MPut(own, name, number, 0);
    const duel::PublicView v = duel::Snapshot(own);
    for (const duel::PubPerm& pp : v.perms)
    { if (pp.perm.card.m_number == kProjBase + number) { X.battlefield.push_back(pp.perm); } }
}

std::vector<Option> W3MMenu(const GameState& X, const GameState& own, Window w, bool human = false,
                            const duelhook::PrioritySite* site_in = nullptr)
{
    duelresp::MenuCtx c;
    c.window = w;
    c.active = &X;
    c.owner = &own;
    c.human = human;
    duelhook::PrioritySite site;
    site.window = w;
    c.site = site_in != nullptr ? site_in : &site;
    std::vector<Option> out;
    opresp::Menu(c, out);
    return out;
}

const Option* W3MLabelled(const std::vector<Option>& m, const std::string& prefix)
{
    for (const Option& o : m) { if (o.label.rfind(prefix, 0) == 0) { return &o; } }
    return nullptr;
}

int W3MCount(const std::vector<Option>& m, const std::string& prefix)
{
    return static_cast<int>(std::count_if(m.begin(), m.end(), [&](const Option& o) { return o.label.rfind(prefix, 0) == 0; }));
}

bool W3MIn(const std::vector<Card>& z, int number)
{ return std::any_of(z.begin(), z.end(), [&](const Card& c) { return c.m_number == number; }); }

int W3MBf(const GameState& s, int number)
{
    for (std::size_t i = 0; i < s.battlefield.size(); ++i) { if (s.battlefield[i].card.m_number == number) { return static_cast<int>(i); } }
    return -1;
}

// The decking-only lever forced for one scope (EngineFlags.h ModalOppDrawDeckingOnly's unit-test override).
struct W3MDeckingOnly
{
    explicit W3MDeckingOnly(int v) : saved(modaloppdraw::t_force) { modaloppdraw::t_force = v; }
    ~W3MDeckingOnly() { modaloppdraw::t_force = saved; }
    W3MDeckingOnly(const W3MDeckingOnly&) = delete;
    W3MDeckingOnly& operator=(const W3MDeckingOnly&) = delete;
    int saved;
};

std::vector<duel::Msg> W3MOfKind(const std::vector<duel::Msg>& ms, duel::MsgKind k)
{
    std::vector<duel::Msg> out;
    for (const duel::Msg& m : ms) { if (m.kind == k) { out.push_back(m); } }
    return out;
}
}  // namespace

TEST_CASE("W3-MODAL duel: Cryptic Command bounces our OWN permanent -- resolve_own returns the real card to our hand, "
          "resolve removes its projection in the active state")
{
    GameState own = W3MDuel(), X = W3MDuel();
    for (int i = 0; i < 4; ++i) { W3MOurs(own, X, "Island", 20 + i); }
    W3MOurs(own, X, "Llanowar Elves", 25);
    own.players[0].hand.push_back(W3MCard("Cryptic Command", 12));
    own.players[0].library.push_back(W3MCard("Island", 30));
    const std::vector<Option> e = W3MMenu(X, own, Window::EndStep);
    // The bounce target is our Elves' PROJECTION in X's state, named "Llanowar Elves (opp)" by duel::Snapshot (a
    // non-cross-side creature), so the label reads "return your Llanowar Elves (opp) to its owner's hand + draw 1".
    const Option* by = W3MLabelled(e, "Cryptic Command (return your Llanowar Elves (opp) to its owner's hand + draw 1)");
    REQUIRE(by != nullptr);
    CHECK(by->counter == Option::Counter::None);
    GameState g = own;
    by->pay(g);
    REQUIRE(by->resolve_own);
    by->resolve_own(g);
    CHECK(W3MBf(g, 25) < 0);
    CHECK(W3MIn(g.players[0].hand, 25));
    CHECK(W3MIn(g.players[0].hand, 30));   // printed order: the bounce, then the draw
    REQUIRE(by->resolve);
    GameState x2 = X;
    by->resolve(x2);
    CHECK(W3MBf(x2, kProjBase + 25) < 0);
}

TEST_CASE("W3-MODAL duel: Archmage's Charm's opponent draw is SEARCHED beside our own, decking or not; the decking-only "
          "narrowing is the default-OFF lever MTG_MODAL_OPP_DRAW_DECKING_ONLY; a human always sees both")
{
    GameState own = W3MDuel(), X = W3MDuel();
    for (int i = 0; i < 3; ++i) { W3MOurs(own, X, "Island", 20 + i); }
    own.players[0].hand.push_back(W3MCard("Archmage's Charm", 12));
    for (int k = 0; k < 2; ++k) { own.players[0].library.push_back(W3MCard("Island", 30 + k)); }
    for (int k = 0; k < 10; ++k) { X.players[0].library.push_back(W3MCard("Forest", 900 + k)); }
    const std::vector<Option> full = W3MMenu(X, own, Window::EndStep);
    CHECK(W3MLabelled(full, "Archmage's Charm (you draw 2)") != nullptr);
    const Option* od10 = W3MLabelled(full, "Archmage's Charm (opponent draws 2)");
    REQUIRE(od10 != nullptr);   // default: a non-decking opponent draw is a searched option too
    CHECK_FALSE(od10->resolve_own);
    REQUIRE(od10->resolve);
    {
        GameState x2 = X;
        od10->resolve(x2);
        CHECK(x2.players[0].library.size() == 8);   // the active side really draws, in its own state
        CHECK(x2.players[0].hand.size() == 2);
    }
    {
        W3MDeckingOnly lever(1);
        CHECK(W3MLabelled(W3MMenu(X, own, Window::EndStep), "Archmage's Charm (opponent draws 2)") == nullptr);
        CHECK(W3MLabelled(W3MMenu(X, own, Window::EndStep), "Archmage's Charm (you draw 2)") != nullptr);
        CHECK(W3MLabelled(W3MMenu(X, own, Window::EndStep, true), "Archmage's Charm (opponent draws 2)") != nullptr);
    }
    {
        W3MDeckingOnly lever(0);   // =0 is off (the EnvOn convention): the same menu as the default
        CHECK(W3MLabelled(W3MMenu(X, own, Window::EndStep), "Archmage's Charm (opponent draws 2)") != nullptr);
    }
    // One card left: the draw of two decks it -- offered under the lever too.
    while (X.players[0].library.size() > 1) { (void)X.players[0].library.DrawTop(); }
    W3MDeckingOnly lever(1);
    const std::vector<Option> low = W3MMenu(X, own, Window::EndStep);
    const Option* od = W3MLabelled(low, "Archmage's Charm (opponent draws 2)");
    REQUIRE(od != nullptr);
    CHECK_FALSE(od->resolve_own);   // nothing happens in our state
    REQUIRE(od->resolve);
    GameState x2 = X;
    od->resolve(x2);
    CHECK(x2.players[0].library.size() == 0);
}

TEST_CASE("W3-MODAL review: on our own turn Archmage's Charm's opponent draw is searched whenever an opponent library "
          "is dealt; the lever restores the decking-only count; a duel side keeps the decking count (OPP-DRAW-CARRY)")
{
    GameState s;
    W3MLoad();
    s.active_player_index = 0;
    s.turn_number = 5;
    s.players[0].life = 20;
    s.players[1].life = 20;
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(W3MCard("Island", 900 + k)); }
    for (int k = 0; k < 3; ++k) { W3MPut(s, "Island", 10 + k, 0); }
    s.players[0].lands_played_this_turn = 1;
    s.players[0].hand.push_back(W3MCard("Archmage's Charm", 40));
    s.opponent_library_dealt = true;
    for (int k = 0; k < 10; ++k) { s.players[1].library.push_back(W3MCard("Forest", 800 + k)); }
    // Archmage's Charm: mode 1 is "target player draws two"; target 1 = the opponent.
    auto opp_draws = [](const GameState& g)
    {
        int n = 0;
        for (const Action& a : TurnSolver::CollectActionsForTest(g, /*is_pre_combat=*/true))
        {
            if (a.kind != Action::Kind::CastFromHand || a.card_name.str() != "Archmage's Charm") { continue; }
            if (a.modal.Has(1) && a.modal.tgt[1] == 1) { ++n; }
        }
        return n;
    };
    auto self_draws = [](const GameState& g)
    {
        int n = 0;
        for (const Action& a : TurnSolver::CollectActionsForTest(g, /*is_pre_combat=*/true))
        {
            if (a.kind != Action::Kind::CastFromHand || a.card_name.str() != "Archmage's Charm") { continue; }
            if (a.modal.Has(1) && a.modal.tgt[1] == 0) { ++n; }
        }
        return n;
    };
    CHECK(self_draws(s) == 1);
    CHECK(opp_draws(s) == 1);   // default: searched though it decks nobody
    GameState lethal = s;
    while (lethal.players[1].library.size() > 2) { (void)lethal.players[1].library.DrawTop(); }
    {
        W3MDeckingOnly lever(1);
        CHECK(opp_draws(s) == 0);        // the narrowing: ten cards, a draw of two decks nobody
        CHECK(opp_draws(lethal) == 1);   // two cards: it decks them
        CHECK(self_draws(s) == 1);
    }
    // No opponent library: ForcedDraw is inert, so no opponent variant (as before).
    GameState none = s;
    none.opponent_library_dealt = false;
    none.players[1].library = Library{};
    CHECK(opp_draws(none) == 0);
    // A duel side: the non-decking forced draw is not carried to the owner (named partial OPP-DRAW-CARRY).
    GameState duel_side = s;
    duel_side.duel_hex_search = true;
    CHECK(opp_draws(duel_side) == 0);
    GameState duel_lethal = lethal;
    duel_lethal.duel_hex_search = true;
    CHECK(opp_draws(duel_lethal) == 1);
}

TEST_CASE("W3-MODAL C8: a steal in the responder's window crosses as Steal 1; the owner lends its card and gets it back "
          "in its graveyard when the taker's copy dies")
{
    GameState own = W3MDuel(), X = W3MDuel();
    for (int i = 0; i < 3; ++i) { W3MOurs(own, X, "Island", 20 + i); }
    own.players[0].hand.push_back(W3MCard("Archmage's Charm", 12));
    for (int k = 0; k < 4; ++k) { own.players[0].library.push_back(W3MCard("Island", 30 + k)); }
    W3MPut(X, "Llanowar Elves", 60, 0);
    const std::vector<Option> e = W3MMenu(X, own, Window::EndStep);
    const Option* st = W3MLabelled(e, "Archmage's Charm (gain control of opponent's Llanowar Elves)");
    REQUIRE(st != nullptr);
    REQUIRE(st->resolve);
    st->resolve(X);
    REQUIRE(W3MBf(X, 60) >= 0);
    CHECK(X.battlefield[static_cast<std::size_t>(W3MBf(X, 60))].controller_index == 1);
    // The active side's turn ends: its Diff tells the taker.
    const std::vector<duel::Msg> d1 = duel::Diff(X, duel::Given{}, duel::Channel::Full);
    const std::vector<duel::Msg> steals = W3MOfKind(d1, duel::MsgKind::Steal);
    REQUIRE(steals.size() == 1);
    CHECK(steals[0].number == 60);
    CHECK(steals[0].amount == 1);
    std::vector<std::string> log;
    std::vector<duel::Msg> reply;
    (void)duel::Apply(own, d1, &log, &reply);
    const int ti = W3MBf(own, kProjBase + 60);
    REQUIRE(ti >= 0);
    const Permanent& taken = own.battlefield[static_cast<std::size_t>(ti)];
    CHECK(taken.controller_index == 0);
    CHECK(taken.owner_index == 1);
    CHECK_FALSE(taken.def_absent);
    CHECK(taken.gained_control_this_turn);
    // The owner's next Apply lends it (off its battlefield, no event).
    (void)duel::Apply(X, std::vector<duel::Msg>{});
    CHECK(W3MBf(X, 60) < 0);
    REQUIRE(X.duel_lent.size() == 1);
    // The taker's turn: its copy dies; the owner gets the card in its graveyard.
    duel::Given gt;
    gt.stolen.push_back(kProjBase + 60);
    own.players[1].graveyard.push_back(own.battlefield[static_cast<std::size_t>(ti)].card);
    own.battlefield.erase(own.battlefield.begin() + ti);
    const std::vector<duel::Msg> d2 = duel::Diff(own, gt, duel::Channel::Full);
    const std::vector<duel::Msg> kills = W3MOfKind(d2, duel::MsgKind::Destroy);
    REQUIRE(kills.size() == 1);
    CHECK(kills[0].number == 60);
    (void)duel::Apply(X, d2);
    CHECK(X.duel_lent.empty());
    CHECK(W3MIn(X.players[0].graveyard, 60));
    CHECK(W3MBf(X, 60) < 0);
}

TEST_CASE("W3-MODAL C8: a steal on the taker's own turn crosses as Steal 0; the owner lends and replies with the real "
          "card, which replaces the taker's projection; the next projection records it as stolen")
{
    GameState own = W3MDuel(), X = W3MDuel();
    W3MPut(X, "Llanowar Elves", 60, 0);
    // `own` is the active side: its projection of X's Elves, taken (as the shared resolver does).
    const duel::Given g = duel::Project(own, duel::Snapshot(X));
    const int pi = W3MBf(own, kProjBase + 60);
    REQUIRE(pi >= 0);
    own.battlefield[static_cast<std::size_t>(pi)].controller_index = 0;
    own.battlefield[static_cast<std::size_t>(pi)].gained_control_this_turn = true;
    const std::vector<duel::Msg> d = duel::Diff(own, g, duel::Channel::Full);
    const std::vector<duel::Msg> steals = W3MOfKind(d, duel::MsgKind::Steal);
    REQUIRE(steals.size() == 1);
    CHECK(steals[0].number == 60);
    CHECK(steals[0].amount == 0);
    std::vector<std::string> log;
    std::vector<duel::Msg> reply;
    (void)duel::Apply(X, d, &log, &reply);
    CHECK(W3MBf(X, 60) < 0);
    REQUIRE(X.duel_lent.size() == 1);
    const std::vector<duel::Msg> back = W3MOfKind(reply, duel::MsgKind::Steal);
    REQUIRE(back.size() == 1);
    CHECK(back[0].amount == 1);
    (void)duel::Apply(own, reply);
    const int ri = W3MBf(own, kProjBase + 60);
    REQUIRE(ri >= 0);
    CHECK_FALSE(own.battlefield[static_cast<std::size_t>(ri)].def_absent);
    CHECK(own.battlefield[static_cast<std::size_t>(ri)].controller_index == 0);
    CHECK(own.battlefield[static_cast<std::size_t>(ri)].gained_control_this_turn);   // kept from the projection
    // X's turn: the view shows its lent Elves under its own number, controlled by the other side; nothing crosses back.
    const duel::Given gx = duel::Project(X, duel::Snapshot(own));
    const int vi = W3MBf(X, 60);
    REQUIRE(vi >= 0);
    CHECK(X.battlefield[static_cast<std::size_t>(vi)].controller_index == 1);
    CHECK(W3MOfKind(duel::Diff(X, gx, duel::Channel::Full), duel::MsgKind::Steal).empty());
    // own's next turn: the projection records the stolen permanent.
    const duel::Given go = duel::Project(own, duel::Snapshot(X));
    CHECK(std::find(go.stolen.begin(), go.stolen.end(), kProjBase + 60) != go.stolen.end());
    CHECK(W3MBf(own, kProjBase + 60) >= 0);
}

TEST_CASE("W3-MODAL wire: Steal and Given::stolen round-trip")
{
    W3MLoad();
    duel::Msg m{ duel::MsgKind::Steal, 60, 1, "Llanowar Elves" };
    m.gift.card = W3MCard("Llanowar Elves", 60);
    m.gift.controller_index = 1;
    m.gift.tapped = true;
    CHECK(duel::wire::MsgKindFromWire(duel::wire::MsgKindWire(duel::MsgKind::Steal)) == duel::MsgKind::Steal);
    CHECK(std::string(duel::MsgKindName(duel::MsgKind::Steal)) == "steal");
    const duel::Msg r = duel::wire::MsgFromJson(duel::wire::MsgToJson(m));
    CHECK(r.kind == duel::MsgKind::Steal);
    CHECK(r.number == 60);
    CHECK(r.amount == 1);
    CHECK(r.gift.card.m_number == 60);
    CHECK(r.gift.tapped);
    duel::Given g;
    g.stolen = { kProjBase + 7, kProjBase + 9 };
    const duel::Given rg = duel::wire::GivenFromJson(duel::wire::GivenToJson(g));
    CHECK(rg.stolen == g.stolen);
    CHECK(duel::wire::GivenFromJson(duel::wire::GivenToJson(duel::Given{})).stolen.empty());
}

TEST_CASE("W3-MODAL TricksOf: the modal instants are combat tricks (design 8.4)")
{
    W3MLoad();
    CHECK(duel::TricksOf({ W3MCard("Cryptic Command", 1) }).size() == 1);
    CHECK(duel::TricksOf({ W3MCard("Archmage's Charm", 1) }).size() == 1);
    CHECK(duel::TricksOf({ W3MCard("Dawn Charm", 1) }).size() == 1);
    CHECK(duel::TricksOf({ W3MCard("Island", 1) }).empty());
}

TEST_CASE("W3-MODAL C9: at an S1 trigger point Sublime Epiphany offers only its counter-ability plans; a plain window "
          "offers none of them")
{
    GameState own = W3MDuel(), X = W3MDuel();
    for (int i = 0; i < 6; ++i) { W3MOurs(own, X, "Island", 20 + i); }
    own.players[0].hand.push_back(W3MCard("Sublime Epiphany", 12));
    for (int k = 0; k < 4; ++k) { own.players[0].library.push_back(W3MCard("Island", 30 + k)); }
    for (int k = 0; k < 10; ++k) { X.players[0].library.push_back(W3MCard("Forest", 900 + k)); }
    StackEntry trig;
    trig.type = StackEntry::EntryType::Spell;
    trig.source = W3MCard("Llanowar Elves", 60);
    trig.controller_index = 0;
    duelhook::PrioritySite site;
    site.kind = duelhook::PrioritySite::Kind::CastTrigger;
    site.object = &trig;
    const std::vector<Option> at = W3MMenu(X, own, Window::EndStep, false, &site);
    const int n = W3MCount(at, "Sublime Epiphany (");
    CHECK(n > 0);
    for (const Option& o : at)
    {
        if (o.label.rfind("Sublime Epiphany (", 0) != 0) { continue; }
        CHECK(o.label.find("counter target ability") != std::string::npos);
    }
    const std::vector<Option> plain = W3MMenu(X, own, Window::EndStep);
    CHECK(W3MCount(plain, "Sublime Epiphany (") > 0);
    for (const Option& o : plain) { CHECK(o.label.find("counter target ability") == std::string::npos); }
}
