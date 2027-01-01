// s11fix-fcast item 2: the forecast side's end-step window at the top level of a forecast game (duel/DuelHold.h
// ForecastEndStepWidth / ForecastEndStepTake; DuelRunner.cpp ForecastEndStepWindow searches it).
#include <doctest/doctest.h>

#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/DuelHooks.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "duel/DuelChannel.h"
#include "duel/DuelHold.h"

#include <string>
#include <vector>

namespace
{
void LoadCardsFcEot()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
Card CardF(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}
void PermF(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card = CardF(name, number);
    p.controller_index = controller;
    p.owner_index = controller;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
}
struct FcEotResponder final : duelresp::Responder
{
    unsigned DuelResponseWindows(const GameState& own) const override { return opresp::Windows(own); }
    void DuelResponseMenu(const duelresp::MenuCtx& c, std::vector<duelresp::Option>& out) const override
    { opresp::Menu(c, out); }
};
// The forecast side (player 0): `lands` untapped, `hand`, a 6-card library; the other side (player 1) at 20, no board.
GameState FcSide(const std::string& land, const std::vector<std::string>& hand)
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    PermF(s, land, 1);
    PermF(s, land, 2);
    int n = 10;
    for (const std::string& h : hand) { s.players[0].hand.push_back(CardF(h, n++)); }
    for (int i = 0; i < 6; ++i) { s.players[0].library.push_back(CardF(land, 20 + i)); }
    return s;
}
struct ResponderScope
{
    const duelresp::Responder* saved = duel::t_lookahead.responder;
    explicit ResponderScope(const duelresp::Responder* r) { duel::t_lookahead.responder = r; }
    ~ResponderScope() { duel::t_lookahead.responder = saved; }
};
}  // namespace

TEST_CASE("s11fix-fcast item 2: the forecast end-step menu -- width, pass does nothing, an own-state action is taken once")
{
    LoadCardsFcEot();
    FcEotResponder resp;
    const ResponderScope scope(&resp);
    {
        GameState s = FcSide("Island", { "Brainstorm" });
        const GameState before = s;
        CHECK(duel::hold::ForecastEndStepWidth(s) == 2);                 // pass + Brainstorm
        CHECK(s.players[0].hand.size() == before.players[0].hand.size());  // the width is read on a copy
        duel::hold::ForecastEndStepTake(s, 0);                            // rank 0 = pass: nothing
        CHECK(s.players[0].hand.size() == 1);
        CHECK(s.players[0].library.size() == 6);
        duel::hold::ForecastEndStepTake(s, 1);                            // Brainstorm once: draw 3, put back 2
        CHECK(s.players[0].hand.size() == 1);
        CHECK(s.players[0].library.size() == 5);
        CHECK(duel::hold::ForecastEndStepWidth(s) == 1);                  // both Islands spent: nothing left to decide
    }
    {
        GameState s = FcSide("Island", {});
        CHECK(duel::hold::ForecastEndStepWidth(s) == 1);                  // an empty hand: no window
    }
}

TEST_CASE("s11fix-fcast item 2: end-step burn at the other side reaches its projection in the forecast state")
{
    LoadCardsFcEot();
    FcEotResponder resp;
    const ResponderScope scope(&resp);
    GameState s = FcSide("Mountain", { "Lightning Bolt" });
    const int w = duel::hold::ForecastEndStepWidth(s);
    REQUIRE(w >= 2);
    bool face = false;
    for (int rank = 1; rank < w; ++rank)
    {
        GameState g = s;
        duel::hold::ForecastEndStepTake(g, rank);
        CHECK(g.players[0].hand.empty());                                 // the Bolt was cast
        if (g.players[1].life == 17) { face = true; }
    }
    CHECK(face);                                                          // one option is the face: 20 -> 17
    CHECK(s.players[1].life == 20);                                       // the copies only
}
