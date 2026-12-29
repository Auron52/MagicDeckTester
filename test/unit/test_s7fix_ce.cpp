// s7fix-ce (logs/duel/s7fix-ce.md): the set7 Cyclone vs Enchanted Evening review fixes.
//   * item 1: the NC-K vote's land-only twin candidate (nck::LandOnlyTwin) -- "play the land, do nothing more" is scored
//     beside the idle pass whenever a proposal makes the drop;
//   * item 4: the exchange's redundant second counter (opresp::RedundantSameCounter) -- a second copy of an
//     unconditional counter at an object the holder's first copy already targets is not offered (a sound fold).
#include <doctest/doctest.h>

#include "ai/NcK.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "duel/DuelChannel.h"

#include <string>
#include <vector>

namespace
{
using duelresp::Option;

void S7ceLoadCards()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

Card S7ceCard(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE(d != nullptr);
    Card c = d->card;
    c.m_number = number;
    return c;
}

GameState S7ceFresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 6;
    duel::PrepareDuelState(s);
    return s;
}

duelresp::ExchangeCtx::Item S7ceItem(int ord, int ctrl, const char* name, int num, int target)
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
}

int CountRemandsAt(const std::vector<Option>& out, int target)
{
    int n = 0;
    for (const Option& o : out) { if (o.label.rfind("Remand", 0) == 0 && o.counter_target == target) { ++n; } }
    return n;
}
}  // namespace

TEST_CASE("s7fix-ce item 1: the land-only twin keeps the land decision and drops every action and plan-level axis")
{
    TurnSolver::Plan p;
    p.land_decided = true;
    p.land_to_play = "Scalding Tarn";
    p.tapmode_choice = 1;   // a plan-level axis of the cast plan (#tap1): never part of the twin
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.card_name = std::string("Curator of Mysteries");
    p.actions.push_back(a);
    TurnSolver::Plan t;
    REQUIRE(nck::LandOnlyTwin(p, t));
    CHECK(nck::RootKey(t) == "land=Scalding Tarn");   // the enumeration's per-land idle baseline, held fetch
    CHECK(t.actions.empty());
    CHECK(t.land_decided);

    // The land sub-decisions ride along: a fetch target, an MDFC face, the shock's entry pin.
    TurnSolver::Plan f = p;
    f.land_to_play = "Windswept Heath";
    f.fetch_target = "Forest";
    f.rad_mode = 1;
    REQUIRE(nck::LandOnlyTwin(f, t));
    CHECK(t.fetch_target == "Forest");
    CHECK(t.rad_mode == 1);
    CHECK(nck::RootKey(t).rfind("land=Windswept Heath>Forest", 0) == 0);

    // No twin: no land up front (the idle pass is the "do nothing more" there), or the plan is land-only already.
    TurnSolver::Plan noland = p;
    noland.land_to_play.clear();
    CHECK_FALSE(nck::LandOnlyTwin(noland, t));
    TurnSolver::Plan heur = p;
    heur.land_decided = false;
    CHECK_FALSE(nck::LandOnlyTwin(heur, t));
    TurnSolver::Plan only;
    only.land_decided = true;
    only.land_to_play = "Forest";
    CHECK_FALSE(nck::LandOnlyTwin(only, t));

    // The twin's line plays the land and nothing more, this phase only.
    REQUIRE(nck::LandOnlyTwin(p, t));
    const TurnSolver::SearchLine l = nck::LandTwinLine(t, true, 15);
    REQUIRE(l.phases.size() == 1u);
    CHECK(l.phases.front().is_pre_combat);
    CHECK(l.win_turn == 16);
    CHECK(nck::RootKey(l) == "land=Scalding Tarn");
}

TEST_CASE("s7fix-ce item 4: a second copy of an unconditional counter at an object the holder's copy already targets "
          "is not offered; another target, another card, a gone copy and a human holder keep it")
{
    S7ceLoadCards();
    // Y (the responder, player 0 of `own`) holds a second Remand and four untapped Islands; X's state has their
    // projections. Y's first Remand (#12) is on the stack at object 0 (X's Exploration).
    GameState own = S7ceFresh(), X = S7ceFresh();
    for (int n : { 20, 21, 22, 23 })
    {
        Permanent p;
        p.card = S7ceCard("Island", n);
        p.controller_index = 0;
        p.owner_index = 0;
        own.battlefield.push_back(p);
        const duel::PublicView v = duel::Snapshot(own);
        for (const duel::PubPerm& pp : v.perms)
        { if (pp.perm.card.m_number == duel::kProjBase + n) { X.battlefield.push_back(pp.perm); } }
    }
    own.players[0].hand.push_back(S7ceCard("Remand", 13));
    duelresp::ExchangeCtx c;
    c.window = duelhook::Window::AfterCast;
    c.holder_is_active = false;
    c.active = &X;
    c.owner = &own;
    c.level = 1;
    c.stack = { S7ceItem(0, 0, "Exploration", 50, -1), S7ceItem(1, 1, "Remand", 12, 0) };

    const CardDefinition* remand = CardDatabase::Instance().Lookup("Remand");
    REQUIRE(remand != nullptr);
    CHECK(opresp::RedundantSameCounter(c, 1, 0, remand));
    CHECK_FALSE(opresp::RedundantSameCounter(c, 0, 0, remand));   // the other player's copy is not ours

    std::vector<Option> out;
    opresp::ExchangeMenu(c, out);
    CHECK(CountRemandsAt(out, 0) == 0);   // folded: passing lets the first copy counter it

    // A human holder sees every legal option (the viewer's menu is unpruned).
    c.human = true;
    out.clear();
    opresp::ExchangeMenu(c, out);
    CHECK(CountRemandsAt(out, 0) == 1);
    c.human = false;

    // The first copy was countered (gone): the second is the only way left to counter the object.
    c.stack[1].gone = true;
    out.clear();
    opresp::ExchangeMenu(c, out);
    CHECK(CountRemandsAt(out, 0) == 1);
    c.stack[1].gone = false;

    // A DIFFERENT card targets the object: not the same effect, so no fold.
    c.stack[1] = S7ceItem(1, 1, "Counterspell", 12, 0);
    out.clear();
    opresp::ExchangeMenu(c, out);
    CHECK(CountRemandsAt(out, 0) == 1);

    // Our first Remand targets a DIFFERENT object: X's Counterspell (object 2) at our Brainstorm (object 1). A Remand at
    // object 0 is still offered; at object 2 our first copy is already there, so that one is folded.
    c.stack = { S7ceItem(0, 0, "Exploration", 50, -1), S7ceItem(1, 1, "Brainstorm", 14, -1),
                S7ceItem(2, 0, "Counterspell", 60, 1), S7ceItem(3, 1, "Remand", 12, 2) };
    out.clear();
    opresp::ExchangeMenu(c, out);
    CHECK(CountRemandsAt(out, 0) == 1);
    CHECK(CountRemandsAt(out, 2) == 0);
}
