// W3-HOLD: hold vs deploy (docs/design/duel-hold-vs-deploy.md H0-H3): the forecast's events, our reactions on the
// notional opponent turn (duel/DuelHold.h), and the BoundaryFan's reaction axis (TurnSolver.cpp `react_`).
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/DuelHooks.h"
#include "core/DuelResponseHooks.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "duel/DuelChannel.h"
#include "duel/DuelHold.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
void LoadCardsHold()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
Card CardH(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}
void PermH(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card = CardH(name, number);
    p.controller_index = controller;
    p.owner_index = controller;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
}
int FindH(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}
// The card-driven responder every duel deck gets through DuelBase (OpponentResponses.h).
struct HoldTestResponder final : duelresp::Responder
{
    unsigned DuelResponseWindows(const GameState& own) const override { return opresp::Windows(own); }
    void DuelResponseMenu(const duelresp::MenuCtx& c, std::vector<duelresp::Option>& out) const override
    { opresp::Menu(c, out); }
};
struct HoldScope
{
    duelhook::OppCombatFn saved = duelhook::t_opp_combat;
    HoldScope() { duel::t_lookahead = duel::LookaheadCfg{}; duelhook::t_opp_combat = &duel::LookaheadOpponentCombat; }
    ~HoldScope() { duel::t_lookahead = duel::LookaheadCfg{}; duelhook::t_opp_combat = saved; duelhook::t_react_probe = nullptr; }
};
// Our state: two untapped Islands and `hand` (card numbers 10..), the opponent's board empty, our turn 3.
GameState OursH(const std::vector<std::string>& hand)
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    PermH(s, "Island", 1);
    PermH(s, "Island", 2);
    int n = 10;
    for (const std::string& h : hand) { s.players[0].hand.push_back(CardH(h, n++)); }
    for (int i = 0; i < 6; ++i) { s.players[0].library.push_back(CardH("Island", 20 + i)); }
    return s;
}
// The forecast side's turn 1 after our turn 3: it casts Goblin Guide (haste; it attacks) and then Lightning Bolt at us.
duel::Forecast GuideBoltForecast(bool inert_third = false)
{
    duel::Forecast fc;
    fc.base_turn = 3;
    duel::ForecastTurn ft;
    GameState y;
    y.players[0].life = 20;
    PermH(y, "Goblin Guide", 7);
    ft.had_combat = true;
    ft.combat = duel::Snapshot(y);
    ft.attackers = { duel::kProjBase + 7 };
    ft.end = duel::Snapshot(y);
    ft.burn = 3;
    duel::ForecastEvent guide;
    guide.seq = 0;
    guide.card = CardH("Goblin Guide", duel::kProjBase + 7);
    guide.mv = 1;
    guide.produced = { duel::kProjBase + 7 };
    duel::ForecastEvent bolt;
    bolt.seq = 1;
    bolt.card = CardH("Lightning Bolt", duel::kProjBase + 8);
    bolt.mv = 1;
    bolt.burn = 3;
    ft.events = { guide, bolt };
    if (inert_third)
    {
        duel::ForecastEvent inert;   // e.g. its own card draw: nothing the lookahead represents
        inert.seq = 2;
        inert.card = CardH("Brainstorm", duel::kProjBase + 9);
        inert.mv = 1;
        ft.events.push_back(inert);
    }
    fc.turns.push_back(ft);
    return fc;
}
}  // namespace

TEST_CASE("W3-HOLD H1: the engine hands the forecast recorder each active spell once, never a copy or the other side's")
{
    LoadCardsHold();
    static int calls = 0;
    static std::vector<std::string> names;
    calls = 0;
    names.clear();
    const duelhook::CastRecordFn saved = duelhook::t_fc_cast_record;
    duelhook::t_fc_cast_record = [](const GameState&, const StackEntry& e) { ++calls; names.push_back(e.source.m_name.str()); };
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    StackEntry own;
    own.type = StackEntry::EntryType::Spell;
    own.source = CardH("Brainstorm", 30);
    own.controller_index = 0;
    StackEntry copy = own;
    copy.is_copy = true;
    s.stack.push_back(copy);
    s.stack.push_back(own);
    AIEngine ai;
    GameEngine eng(ai);
    eng.ResolveStackForDuelWindow(s);
    duelhook::t_fc_cast_record = saved;
    CHECK(calls == 1);
    REQUIRE(names.size() == 1);
    CHECK(names[0] == "Brainstorm");
}

TEST_CASE("W3-HOLD H2: with no pin and no fan probe the hook ignores the events (the old hook byte for byte)")
{
    LoadCardsHold();
    HoldScope scope;
    duel::t_lookahead.unlimited = true;
    duel::t_lookahead.blocks = duel::Blocks::Searched;
    HoldTestResponder resp;
    duel::t_lookahead.responder = &resp;
    const duel::Forecast with = GuideBoltForecast();
    duel::Forecast without = with;
    without.turns[0].events.clear();
    GameState a = OursH({ "Counterspell" }), b = a;
    duel::t_lookahead.forecast = &with;
    CHECK(duel::LookaheadOpponentCombat(a));
    duel::t_lookahead.forecast = &without;
    CHECK(duel::LookaheadOpponentCombat(b));
    CHECK(a.players[0].life == 15);   // Bolt 3 + the hasty Guide's 2
    CHECK(a.players[0].life == b.players[0].life);
    CHECK(a.battlefield.size() == b.battlefield.size());
    CHECK(FindH(a, duel::kProjBase + 7) >= 0);
    CHECK(a.players[0].hand.size() == 1);   // the Counterspell did nothing: nothing pinned it
}

TEST_CASE("W3-HOLD H2/H3: a pinned counter strikes the event -- its permanent never develops, its burn is not taken")
{
    LoadCardsHold();
    HoldScope scope;
    duel::t_lookahead.unlimited = true;
    duel::t_lookahead.blocks = duel::Blocks::Searched;
    HoldTestResponder resp;
    duel::t_lookahead.responder = &resp;
    const duel::Forecast fc = GuideBoltForecast();
    duel::t_lookahead.forecast = &fc;
    {
        // Counter the Goblin Guide: only the Bolt's 3.
        GameState a = OursH({ "Counterspell" });
        a.scripted_opp_reaction = { GameState::kOppReactionPinTag, 1, 0 };
        CHECK(duel::LookaheadOpponentCombat(a));
        CHECK(a.scripted_opp_reaction.empty());   // consumed
        CHECK(a.players[0].life == 17);
        CHECK(FindH(a, duel::kProjBase + 7) < 0);
        CHECK(a.players[0].hand.empty());
        CHECK(std::any_of(a.players[0].graveyard.begin(), a.players[0].graveyard.end(),
                          [](const Card& c) { return c.m_name.str() == "Counterspell"; }));
        CHECK(duel::t_lookahead.react_struck == 1);
    }
    {
        // Counter the Bolt: exactly 3 saved, the Guide still attacks.
        GameState a = OursH({ "Counterspell" });
        a.scripted_opp_reaction = { GameState::kOppReactionPinTag, 0, 1 };
        CHECK(duel::LookaheadOpponentCombat(a));
        CHECK(a.players[0].life == 18);
        CHECK(FindH(a, duel::kProjBase + 7) >= 0);
    }
    {
        // The all-pass pin is the unpinned hook.
        GameState a = OursH({ "Counterspell" });
        a.scripted_opp_reaction = { GameState::kOppReactionPinTag };
        CHECK(duel::LookaheadOpponentCombat(a));
        CHECK(a.players[0].life == 15);
        CHECK(a.players[0].hand.size() == 1);
    }
}

TEST_CASE("W3-HOLD H3: the probe learns one digit per offered point; a model-inert counter without a rider folds")
{
    LoadCardsHold();
    HoldScope scope;
    duel::t_lookahead.unlimited = true;
    duel::t_lookahead.blocks = duel::Blocks::Searched;
    HoldTestResponder resp;
    duel::t_lookahead.responder = &resp;
    const duel::Forecast fc = GuideBoltForecast(/*inert_third=*/true);
    duel::t_lookahead.forecast = &fc;
    duelhook::ReactProbe probe;
    duelhook::t_react_probe = &probe;
    GameState a = OursH({ "Counterspell" });
    a.scripted_opp_reaction = { GameState::kOppReactionPinTag };
    CHECK(duel::LookaheadOpponentCombat(a));
    duelhook::t_react_probe = nullptr;
    // Guide and Bolt: pass or Counterspell. The inert third (no produced permanent, no burn): Counterspell has no rider,
    // so it folds and the point is no digit. No end-step action in hand: no end-step digit.
    CHECK(probe.sizes == std::vector<int>{ 2, 2 });
    CHECK(duel::t_lookahead.react_folded >= 1);
}

TEST_CASE("W3-HOLD H3: draw-go -- an end-step Brainstorm beyond the forecast, its put-back a further digit")
{
    LoadCardsHold();
    HoldScope scope;
    duel::t_lookahead.unlimited = true;
    duel::t_lookahead.blocks = duel::Blocks::Searched;
    HoldTestResponder resp;
    duel::t_lookahead.responder = &resp;
    const duel::Forecast fc = GuideBoltForecast();
    duel::t_lookahead.forecast = &fc;
    {
        duelhook::ReactProbe probe;
        duelhook::t_react_probe = &probe;
        GameState a = OursH({ "Brainstorm" });
        a.turn_number = 5;   // beyond the forecast's turns: no events, the end step only
        a.scripted_opp_reaction = { GameState::kOppReactionPinTag };
        CHECK(duel::LookaheadOpponentCombat(a));
        duelhook::t_react_probe = nullptr;
        REQUIRE(!probe.sizes.empty());
        CHECK(probe.sizes[0] == 2);   // pass, Brainstorm
        CHECK(a.players[0].hand.size() == 1);
    }
    {
        GameState a = OursH({ "Brainstorm" });
        a.turn_number = 5;
        a.scripted_opp_reaction = { GameState::kOppReactionPinTag, 1 };   // cast it; the put-back takes its default
        CHECK(duel::LookaheadOpponentCombat(a));
        CHECK(a.players[0].hand.size() == 2);       // draw 3, put back 2
        CHECK(a.players[0].library.size() == 5);    // 6 - 3 + 2
        CHECK(std::any_of(a.players[0].graveyard.begin(), a.players[0].graveyard.end(),
                          [](const Card& c) { return c.m_name.str() == "Brainstorm"; }));
        CHECK(duel::t_lookahead.react_taken == 1);
    }
}

TEST_CASE("W3-HOLD H3: the BoundaryFan enumerates the reaction odometer, all-pass first, widths learned per crossing")
{
    LoadCardsHold();
    HoldScope scope;
    duel::t_lookahead.unlimited = true;
    duel::t_lookahead.blocks = duel::Blocks::Searched;
    HoldTestResponder resp;
    duel::t_lookahead.responder = &resp;
    const duel::Forecast fc = GuideBoltForecast();
    duel::t_lookahead.forecast = &fc;
    const GameState s = OursH({ "Counterspell" });
    const std::vector<std::vector<int>> pins = TurnSolver::OppReactionBoundaryPinsForTest(s);
    // [] (all pass; learns {2, 2}), [0, 1] (counter the Bolt), [1] (counter the Guide; the Bolt then has no payable
    // counter, so it is no digit). One crossing per distinct plan: the odometer's size exactly.
    REQUIRE(pins.size() == 3);
    CHECK(pins[0].empty());
    CHECK(pins[1] == std::vector<int>{ 0, 1 });
    CHECK(pins[2] == std::vector<int>{ 1 });
    // Off a duel thread (no lookahead hook) there is no axis: one crossing.
    duelhook::t_opp_combat = nullptr;
    CHECK(TurnSolver::OppReactionBoundaryPinsForTest(s).size() == 1);
}
