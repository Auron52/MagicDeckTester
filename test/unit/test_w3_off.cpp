// W3-OFF: off-turn instant removal and activations (OffTurnResponses.inc; docs/design/duel-control-response-architecture.md
// 3.9, duel-stack-priority.md S4 / G6). These cases need only this branch (Maze of Ith is built here); the families
// behind MTG_W3OFF_HAVE_<branch> get their cases when their branch lands (the report's first-compile checklist).
// "Pass" is never listed by a menu: the driver always offers it.
#include <doctest/doctest.h>

#include "ai/Blocking.h"
#include "ai/Combat.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/OffTurnLanded.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/DuelResponseHooks.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"

#include <string>
#include <vector>

namespace
{
using duel::kProjBase;
using duelhook::Window;
using duelhook::WindowBit;
using duelresp::Option;

void Load()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

Card Real(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE(d != nullptr);
    Card c = d->card;
    c.m_number = number;
    return c;
}

GameState Fresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    return s;
}

int Find(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

void Put(GameState& s, const std::string& name, int number, int ctrl = 0, bool tapped = false)
{
    Permanent p;
    p.card = Real(name, number);
    p.controller_index = ctrl;
    p.owner_index = ctrl;
    p.tapped = tapped;
    s.battlefield.push_back(p);
}

// A permanent of the responder (player 0 of `own`) and its projection in X's state (controller 1).
void Ours(GameState& own, GameState& X, const std::string& name, int number, bool tapped = false)
{
    Put(own, name, number, 0, tapped);
    const duel::PublicView v = duel::Snapshot(own);
    for (const duel::PubPerm& pp : v.perms)
    {
        if (pp.perm.card.m_number != kProjBase + number) { continue; }
        X.battlefield.push_back(pp.perm);
        X.battlefield.back().tapped = tapped;
    }
}

std::vector<Option> MenuAt(const GameState& X, const GameState& own, Window w, const std::vector<int>& atk)
{
    duelresp::MenuCtx c;
    c.window = w;
    c.active = &X;
    c.owner = &own;
    duelhook::PrioritySite site;
    site.window = w;
    site.atk_idx = &atk;
    c.site = &site;
    std::vector<Option> out;
    opresp::Menu(c, out);
    return out;
}

const Option* Labelled(const std::vector<Option>& m, const std::string& prefix)
{
    for (const Option& o : m) { if (o.label.rfind(prefix, 0) == 0) { return &o; } }
    return nullptr;
}
}  // namespace

TEST_CASE("W3-OFF Maze of Ith: the shared resolver untaps and shields; unpreventable damage defeats the shield")
{
    Load();
    GameState s = Fresh();
    Put(s, "Llanowar Elves", 7, 0, /*tapped=*/true);
    CHECK(ResolveMazeOfIth(s, 7));
    const Permanent& p = s.battlefield[static_cast<std::size_t>(Find(s, 7))];
    CHECK_FALSE(p.tapped);
    CHECK(static_cast<bool>(p.maze_shield_eot));   // GCC: doctest cannot bind a bit-field
    CHECK(MazeShielded(s, p));
    s.damage_cant_be_prevented_this_turn = true;   // Skullcrack: the untap stands, the prevention does nothing
    CHECK_FALSE(MazeShielded(s, s.battlefield[static_cast<std::size_t>(Find(s, 7))]));
    CHECK_FALSE(ResolveMazeOfIth(s, 999));   // gone: nothing happens (CR 608.2b)
}

TEST_CASE("W3-OFF Maze of Ith: a shielded attacker deals no combat damage; the block projections agree")
{
    Load();
    GameState s;
    s.active_player_index = 0;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    s.phase = Phase::Combat;
    Put(s, "Llanowar Elves", 7, 0, /*tapped=*/true);
    Put(s, "Llanowar Elves", 8, 0, /*tapped=*/true);
    REQUIRE(ResolveMazeOfIth(s, 7));
    const Permanent& shielded = s.battlefield[static_cast<std::size_t>(Find(s, 7))];
    CHECK(ctrlblock::UnblockedDamage(s, shielded) == 0);
    CHECK(ctrlblock::CombatDamageToItPrevented(s, shielded));
    CHECK(ctrlblock::UnblockedDamage(s, s.battlefield[static_cast<std::size_t>(Find(s, 8))]) == 1);
    const std::vector<int> atk{ Find(s, 7), Find(s, 8) };
    ResolveCombatDamage(s, atk, /*exalted_bonus=*/0, /*collect_descs=*/false);
    CHECK(s.players[1].life == 19);   // only the unshielded Elves connects
    // The late declaration tap (Combat.cpp JornKeepsUntapped) leaves the Maze-untapped attacker untapped (it may block
    // on the other side's turn); the other attacker is tapped.
    CHECK_FALSE(s.battlefield[static_cast<std::size_t>(Find(s, 7))].tapped);
    CHECK(s.battlefield[static_cast<std::size_t>(Find(s, 8))].tapped);
}

TEST_CASE("W3-OFF Maze of Ith: the responder is offered it at X's attacker after attackers and after blockers, never elsewhere")
{
    Load();
    GameState X = Fresh();
    GameState own = Fresh();
    Put(X, "Llanowar Elves", 7, 0, /*tapped=*/true);   // X's attacker
    Ours(own, X, "Maze of Ith", 50);
    CHECK((opresp::Windows(own) & WindowBit(Window::AfterAttackers)) != 0);
    CHECK((opresp::Windows(own) & WindowBit(Window::AfterBlockers)) != 0);
    const std::vector<int> atk{ Find(X, 7) };
    for (Window w : { Window::AfterAttackers, Window::AfterBlockers })
    {
        const std::vector<Option> m = MenuAt(X, own, w, atk);
        const Option* o = Labelled(m, "Maze of Ith -> ");
        REQUIRE(o != nullptr);
        CHECK(o->answerable);              // an activated ability uses the stack
        CHECK(o->spell_def == nullptr);    // not a spell: a counterspell cannot target it
        GameState x2 = X;
        if (o->pay_active) { o->pay_active(x2); }
        if (o->resolve) { o->resolve(x2); }
        const Permanent& a = x2.battlefield[static_cast<std::size_t>(Find(x2, 7))];
        CHECK_FALSE(a.tapped);
        CHECK(static_cast<bool>(a.maze_shield_eot));   // GCC: doctest cannot bind a bit-field
        CHECK(x2.battlefield[static_cast<std::size_t>(Find(x2, kProjBase + 50))].tapped);   // the Maze's projection paid
        GameState o2 = own;
        if (o->pay) { o->pay(o2); }
        CHECK(o2.battlefield[static_cast<std::size_t>(Find(o2, 50))].tapped);              // and the Maze itself
    }
    CHECK(Labelled(MenuAt(X, own, Window::EndStep, atk), "Maze of Ith") == nullptr);
    // An already shielded attacker is not offered again; a tapped Maze offers nothing.
    GameState xs = X;
    xs.battlefield[static_cast<std::size_t>(Find(xs, 7))].maze_shield_eot = true;
    CHECK(Labelled(MenuAt(xs, own, Window::AfterBlockers, atk), "Maze of Ith") == nullptr);
    GameState own_t = Fresh();
    GameState xt = Fresh();
    Put(xt, "Llanowar Elves", 7, 0, true);
    Ours(own_t, xt, "Maze of Ith", 50, /*tapped=*/true);
    CHECK(Labelled(MenuAt(xt, own_t, Window::AfterAttackers, std::vector<int>{ Find(xt, 7) }), "Maze of Ith") == nullptr);
}

TEST_CASE("W3-OFF Maze of Ith: the active side's own after-blockers option on its attacker")
{
    Load();
    GameState X = Fresh();
    Put(X, "Maze of Ith", 40, 0);
    Put(X, "Llanowar Elves", 7, 0, /*tapped=*/true);
    CHECK(opresp::OffTurnActiveWindows(X) == WindowBit(Window::AfterBlockers));
    const std::vector<int> atk{ Find(X, 7) };
    const std::vector<std::vector<int>> blocks(1);
    duelhook::PrioritySite site;
    site.window = Window::AfterBlockers;
    site.atk_idx = &atk;
    site.blocks = &blocks;
    std::vector<Option> opts;
    opresp::OffTurnActiveOptions(X, site, opts);
    REQUIRE(opts.size() == 1);
    opts[0].pay_active(X);
    CHECK(X.battlefield[static_cast<std::size_t>(Find(X, 40))].tapped);
    CHECK(static_cast<bool>(X.battlefield[static_cast<std::size_t>(Find(X, 7))].maze_shield_eot));   // GCC: bit-field
    CHECK_FALSE(X.battlefield[static_cast<std::size_t>(Find(X, 7))].tapped);
    // Not at another window.
    site.window = Window::AfterAttackers;
    std::vector<Option> none;
    opresp::OffTurnActiveOptions(X, site, none);
    CHECK(none.empty());
}

TEST_CASE("W3-OFF Maze of Ith: the active side's window is read before its turn -- a tapped Maze or one in hand opens it")
{
    // DuelRunner reads OffTurnActiveWindows on X's state at the end of the other side's turn: a Maze tapped there (used
    // on the other side's attacker) untaps in X's untap step, and a Maze in hand can be played and tapped this turn.
    Load();
    GameState tapped = Fresh();
    Put(tapped, "Maze of Ith", 40, 0, /*tapped=*/true);
    CHECK(opresp::OffTurnActiveWindows(tapped) == WindowBit(Window::AfterBlockers));
    GameState in_hand = Fresh();
    in_hand.players[0].hand.push_back(Real("Maze of Ith", 41));
    CHECK(opresp::OffTurnActiveWindows(in_hand) == WindowBit(Window::AfterBlockers));
    // ...but the options themselves read the live board: a tapped Maze offers nothing at the step.
    Put(tapped, "Llanowar Elves", 7, 0, /*tapped=*/true);
    const std::vector<int> atk{ Find(tapped, 7) };
    const std::vector<std::vector<int>> blocks(1);
    duelhook::PrioritySite site;
    site.window = Window::AfterBlockers;
    site.atk_idx = &atk;
    site.blocks = &blocks;
    std::vector<Option> opts;
    opresp::OffTurnActiveOptions(tapped, site, opts);
    CHECK(opts.empty());
}

TEST_CASE("W3-OFF identity: a side holding none of the package's cards opens no new window and gets no new option")
{
    Load();
    GameState X = Fresh();
    GameState own = Fresh();
    Put(X, "Llanowar Elves", 7, 0, true);
    Ours(own, X, "Lord of Atlantis", 51);
    CHECK(opresp::OffTurnWindows(own) == 0u);
    CHECK(opresp::OffTurnActiveWindows(X) == 0u);
    duelresp::MenuCtx c;
    c.window = Window::AfterBlockers;
    c.active = &X;
    c.owner = &own;
    const std::vector<int> atk{ Find(X, 7) };
    duelhook::PrioritySite site;
    site.window = Window::AfterBlockers;
    site.atk_idx = &atk;
    c.site = &site;
    std::vector<Option> out;
    opresp::OffTurnMenu(c, std::vector<int>{}, out);
    CHECK(out.empty());
}

TEST_CASE("W3-OFF the landed-family macros (informational until every branch has landed)")
{
    // Each family compiles only once its branch lands (OffTurnResponses.inc). Not a failure while the integration is in
    // progress; delete the macros (and this case) once all are 1.
    MESSAGE("W1=" << MTG_W3OFF_HAVE_W1 << " W1_2=" << MTG_W3OFF_HAVE_W1_2 << " W1_3=" << MTG_W3OFF_HAVE_W1_3
            << " W1_4=" << MTG_W3OFF_HAVE_W1_4 << " P1A=" << MTG_W3OFF_HAVE_P1A << " P1B=" << MTG_W3OFF_HAVE_P1B
            << " P15=" << MTG_W3OFF_HAVE_P15 << " P18=" << MTG_W3OFF_HAVE_P18 << " P19=" << MTG_W3OFF_HAVE_P19);
    CHECK(true);
}
