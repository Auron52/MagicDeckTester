// W3-HOLD: hold vs deploy (docs/design/duel-hold-vs-deploy.md H0-H3): the forecast's events, our reactions on the
// notional opponent turn (duel/DuelHold.h), and the BoundaryFan's reaction axis (TurnSolver.cpp `react_`).
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/ControlInject.h"
#include "core/DuelHooks.h"
#include "core/DuelResponseHooks.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "duel/DuelChannel.h"
#include "duel/DuelHold.h"

#include <algorithm>
#include <memory>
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
    duelhook::t_fc_cast_record = [](GameState&, const StackEntry& e) { ++calls; names.push_back(e.source.m_name.str()); return false; };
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
    CHECK(probe.kinds == std::vector<duelhook::ReactPoint>{ duelhook::ReactPoint::Event, duelhook::ReactPoint::Event });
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
        CHECK(a.players[0].hand.size() == 1);       // Brainstorm cast (hand 0), draw 3, put back 2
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

namespace
{
// Guide, Bolt, and a second hasty creature (number 9): three counterable events with something the model sees.
duel::Forecast ThreeEventForecast()
{
    duel::Forecast fc = GuideBoltForecast();
    duel::ForecastEvent second;
    second.seq = 2;
    second.card = CardH("Goblin Guide", duel::kProjBase + 9);
    second.mv = 1;
    second.produced = { duel::kProjBase + 9 };
    fc.turns[0].events.push_back(second);
    return fc;
}
GameState FourIslandsTwoCounters()
{
    GameState s = OursH({ "Counterspell", "Counterspell" });
    PermH(s, "Island", 3);
    PermH(s, "Island", 4);
    return s;
}
}  // namespace

TEST_CASE("W3-HOLD H3 budget: the reaction WAVES cross every plan exactly once, all-pass first, then by level")
{
    LoadCardsHold();
    HoldScope scope;
    duel::t_lookahead.unlimited = true;
    duel::t_lookahead.blocks = duel::Blocks::Searched;
    HoldTestResponder resp;
    duel::t_lookahead.responder = &resp;
    const duel::Forecast fc = ThreeEventForecast();
    duel::t_lookahead.forecast = &fc;
    const GameState s = FourIslandsTwoCounters();
    const std::vector<std::vector<int>> pins = TurnSolver::OppReactionBoundaryPinsForTest(s);
    // Two Counterspells (copies fold: one option per point), four Islands: any two of the three events can be countered.
    // Wave 0: all pass. Wave 1 (one counter): e2, e1, e0. Wave 2 (two counters): {e1,e2}, {e0,e2}, {e0,e1}. The plain
    // odometer would cross [0,1,1] before [1]; the waves defer it. Seven plans, each once: the odometer's size exactly.
    const std::vector<std::vector<int>> want = { {}, { 0, 0, 1 }, { 0, 1 }, { 1 }, { 0, 1, 1 }, { 1, 0, 1 }, { 1, 1 } };
    CHECK(pins == want);
}

TEST_CASE("W3-HOLD H3 budget: the reaction PRICE charges a finite decision budget per non-pass plan; inert unlimited; "
          "a binding budget stops only a crossing after the decision's own turn, and only past wave 0")
{
    LoadCardsHold();
    HoldScope scope;
    duel::t_lookahead.unlimited = true;
    duel::t_lookahead.blocks = duel::Blocks::Searched;
    HoldTestResponder resp;
    duel::t_lookahead.responder = &resp;
    const duel::Forecast fc = ThreeEventForecast();
    duel::t_lookahead.forecast = &fc;
    const GameState s = FourIslandsTwoCounters();
    long long st0[3], st1[3];
    {
        // Unlimited: every plan, nothing priced.
        TurnSolver::OppReactionWaveStatsForTest(st0);
        CHECK(TurnSolver::OppReactionBoundaryPinsForTest(s).size() == 7);
        TurnSolver::OppReactionWaveStatsForTest(st1);
        CHECK(st1[2] == st0[2]);
    }
    {
        // A large finite budget at the hold-now crossing: every plan, the six non-pass ones priced.
        SearchBudget b(100000000);
        TurnSolver::OppReactionWaveStatsForTest(st0);
        CHECK(TurnSolver::OppReactionBoundaryPinsForTest(s, &b, s.turn_number).size() == 7);
        TurnSolver::OppReactionWaveStatsForTest(st1);
        CHECK(st1[2] - st0[2] == 6);
        CHECK(b.Used() >= 6);
    }
    {
        // An exhausted budget at the hold-now crossing (the decision's own turn): still every plan (turn-complete).
        SearchBudget b(1);
        b.Consume(5);
        CHECK(TurnSolver::OppReactionBoundaryPinsForTest(s, &b, s.turn_number).size() == 7);
    }
    {
        // A HARD ceiling at the hold-now crossing (the pass's overrun guard has tripped): wave 0 only. Turn-complete
        // admission outranks the soft budget, never the ceilings every frame of the turn obeys (integrator #7: an
        // unbounded hold-now fan kept a 20 ms Cyclone decision busy for 1.7 h).
        SearchBudget b(100000000);
        b.SetOverrunLimit(1);
        b.Consume(5);
        const std::vector<std::vector<int>> pins = TurnSolver::OppReactionBoundaryPinsForTest(s, &b, s.turn_number);
        REQUIRE(pins.size() == 1);
        CHECK(pins[0].empty());   // the all-pass plan: "do nothing more" is always crossed
    }
    {
        // An exhausted budget at a DEEPER crossing: wave 0 (the line as before) only; the fan is stopped and counted.
        SearchBudget b(1);
        b.Consume(5);
        TurnSolver::OppReactionWaveStatsForTest(st0);
        const std::vector<std::vector<int>> pins = TurnSolver::OppReactionBoundaryPinsForTest(s, &b, s.turn_number - 1);
        TurnSolver::OppReactionWaveStatsForTest(st1);
        REQUIRE(pins.size() == 1);
        CHECK(pins[0].empty());
        CHECK(st1[1] - st0[1] == 1);
    }
}

TEST_CASE("W3-HOLD: RevealLogPause nulls the blind draw-spell chooser -- a trial resolution (the reaction walk's "
          "Brainstorm) never consults the real resolution's chooser")
{
    struct CountingChooser final : BlindDrawSpellChooser
    {
        int calls = 0;
        int Choose(const GameState&, const StackEntry&, const CardDefinition&) override { ++calls; return 0; }
    } chooser;
    BlindDrawSpellChooser* const prior = g_blind_draw_chooser;
    const bool prior_real = g_real_resolution;
    g_real_resolution = true;   // top-level play: the pause takes its full save / null / restore path
    g_blind_draw_chooser = &chooser;
    {
        RevealLogPause pause;
        CHECK(g_blind_draw_chooser == nullptr);
        {
            RevealLogPause nested;   // the nested fast path keeps it null
            CHECK(g_blind_draw_chooser == nullptr);
        }
        CHECK(g_blind_draw_chooser == nullptr);
    }
    CHECK(g_blind_draw_chooser == &chooser);   // the real resolution's chooser is back
    CHECK(chooser.calls == 0);
    g_blind_draw_chooser = prior;
    g_real_resolution = prior_real;
}

TEST_CASE("W3-HOLD H3b: the after-attackers point offers a flash blocker on the attacking board")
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
        GameState a = OursH({ "Dimensional Infiltrator" });
        a.scripted_opp_reaction = { GameState::kOppReactionPinTag };
        CHECK(duel::LookaheadOpponentCombat(a));
        duelhook::t_react_probe = nullptr;
        // No counter in hand: the casts are no digits. After attackers: pass or flash it in. (The end step offers it
        // again only when it was not cast.)
        REQUIRE(!probe.sizes.empty());
        CHECK(probe.sizes[0] == 2);
        CHECK(probe.kinds[0] == duelhook::ReactPoint::Attack);
    }
    {
        GameState a = OursH({ "Dimensional Infiltrator" });
        a.scripted_opp_reaction = { GameState::kOppReactionPinTag, 1 };
        (void)duel::LookaheadOpponentCombat(a);
        CHECK((FindH(a, 10) >= 0 || std::any_of(a.players[0].graveyard.begin(), a.players[0].graveyard.end(),
                                                [](const Card& c) { return c.m_number == 10; })));   // entered (it may have blocked and died)
        CHECK(a.players[0].hand.empty());
        CHECK(duel::t_lookahead.react_taken == 1);
    }
}

TEST_CASE("W3-HOLD H5: the forecast recorder can counter a spell (the replay's strike): it never resolves")
{
    LoadCardsHold();
    const duelhook::CastRecordFn saved = duelhook::t_fc_cast_record;
    duelhook::t_fc_cast_record = [](GameState& g, const StackEntry& e)
    {
        (void)ctrlinject::MoveCounteredSpell(g, e, 1);   // Remand: back to its owner's hand
        return true;
    };
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    for (int i = 0; i < 5; ++i) { s.players[0].library.push_back(CardH("Island", 40 + i)); }
    StackEntry bs;
    bs.type = StackEntry::EntryType::Spell;
    bs.source = CardH("Brainstorm", 30);
    bs.controller_index = 0;
    s.stack.push_back(bs);
    AIEngine ai;
    GameEngine eng(ai);
    eng.ResolveStackForDuelWindow(s);
    duelhook::t_fc_cast_record = saved;
    CHECK(s.stack.empty());
    REQUIRE(s.players[0].hand.size() == 1);   // the Brainstorm, back; nothing drawn
    CHECK(s.players[0].hand[0].m_name.str() == "Brainstorm");
    CHECK(s.players[0].library.size() == 5);
}

TEST_CASE("W3-HOLD H5: a Remand on a forecast spell switches the line to the counter counterfactual, which recasts it")
{
    LoadCardsHold();
    HoldScope scope;
    duel::t_lookahead.unlimited = true;
    duel::t_lookahead.blocks = duel::Blocks::Searched;
    HoldTestResponder resp;
    duel::t_lookahead.responder = &resp;
    duel::Forecast fc = GuideBoltForecast();
    {
        // The main forecast's turn 2: the Guide (on the board since turn 1) attacks again.
        duel::ForecastTurn t2 = fc.turns[0];
        t2.events.clear();
        t2.burn = 0;
        fc.turns.push_back(t2);
    }
    // The scripted replay: turn 1 with the Guide countered (back to hand: nothing produced, no attack), the Bolt as
    // before; turn 2 the Guide recast (haste: it attacks).
    static int made = 0;
    made = 0;
    auto ctr = std::make_shared<duel::ForecastCounterAlts>();
    const duel::Forecast main_fc = fc;
    ctr->make = [main_fc](const std::vector<int>& chain) -> duel::ForecastCounterAlts::Made
    {
        ++made;
        std::vector<duel::ForecastTurn> out;
        // duel-slowfix P1: `make` returns the replay's turns and its game units (0 here: no game is played).
        if (chain != std::vector<int>{ duel::PackStrike(1, 0, 1) }) { return { main_fc.turns, 0 }; }
        duel::ForecastTurn t1 = main_fc.turns[0];
        t1.events[0].countered = 2;
        t1.events[0].produced.clear();
        t1.had_combat = false;
        t1.attackers.clear();
        GameState empty;
        empty.players[0].life = 20;
        t1.combat = duel::Snapshot(empty);
        t1.end = duel::Snapshot(empty);
        duel::ForecastTurn t2 = main_fc.turns[0];
        t2.events = { main_fc.turns[0].events[0] };   // the Guide, recast
        t2.burn = 0;
        out.push_back(t1);
        out.push_back(t2);
        return { out, 0 };
    };
    fc.ctr = ctr;
    duel::t_lookahead.forecast = &fc;
    GameState a = OursH({ "Remand" });
    a.scripted_opp_reaction = { GameState::kOppReactionPinTag, 1, 0 };   // Remand the Guide, pass the Bolt
    CHECK(duel::LookaheadOpponentCombat(a));
    CHECK(made == 1);
    CHECK(a.duel_fc_ctr == std::vector<int>{ -1, duel::PackStrike(1, 0, 1) });
    CHECK(duel::t_lookahead.react_replayed == 1);
    CHECK(a.players[0].life == 17);                    // the Bolt only: the Guide never resolved
    CHECK(FindH(a, duel::kProjBase + 7) < 0);
    CHECK(a.players[0].hand.size() == 1);              // Remand's draw
    // The line's next notional opponent turn reads the replay (no pin needed: a rollout reads it too): the recast Guide.
    a.turn_number = 4;
    CHECK(duel::LookaheadOpponentCombat(a));
    CHECK(made == 1);                                  // memoised
    CHECK(duel::t_lookahead.react_ctr_turns >= 1);
    CHECK(FindH(a, duel::kProjBase + 7) >= 0);
}

TEST_CASE("W3-HOLD H4: the window scorer's end-step playout takes an own-state action and never one that hits the active side")
{
    LoadCardsHold();
    HoldTestResponder resp;
    {
        GameState own = OursH({ "Brainstorm" });
        GameState act;
        act.players[0].life = 20;
        act.players[1].life = 20;
        (void)duel::Project(act, duel::Snapshot(own));
        CHECK(duel::hold::EndStepPlayout(resp, act, own) == 1);
        CHECK(own.players[0].hand.size() == 1);       // Brainstorm cast (hand 0), draw 3, put back 2
        CHECK(own.players[0].library.size() == 5);
    }
    {
        GameState own = OursH({ "Lightning Bolt" });
        PermH(own, "Mountain", 5);
        GameState act;
        act.players[0].life = 20;
        act.players[1].life = 20;
        (void)duel::Project(act, duel::Snapshot(own));
        CHECK(duel::hold::EndStepPlayout(resp, act, own) == 0);   // face burn would change the active side: not played
        CHECK(own.players[0].hand.size() == 1);
        CHECK(act.players[0].life == 20);
    }
}

// ---- HOLD-TIE FIX (2026-12-26, X-3b game 1 Cyclone__EE__00; DuelChannel.h ForecastHit) ---------------------------------
namespace
{
// The forecast side's turn 1 after our turn 3: Oblivion Ring (its number 7), which exiled OUR permanent 5 until it leaves.
duel::Forecast RingForecast()
{
    duel::Forecast fc;
    fc.base_turn = 3;
    duel::ForecastTurn ft;
    GameState y;
    y.players[0].life = 20;
    PermH(y, "Oblivion Ring", 7);
    ft.end = duel::Snapshot(y);
    duel::ForecastEvent ring;
    ring.seq = 0;
    ring.card = CardH("Oblivion Ring", duel::kProjBase + 7);
    ring.mv = 3;
    ring.produced = { duel::kProjBase + 7 };
    duel::ForecastHit h;
    h.kind = duel::MsgKind::Exile;
    h.number = 5;
    h.link = 7;
    ring.hits = { h };
    ft.events = { ring };
    fc.turns.push_back(ft);
    return fc;
}
bool InExile(const GameState& s, int number)
{
    return std::any_of(s.exile.begin(), s.exile.end(), [&](const Card& c) { return c.m_number == number; });
}
}  // namespace

TEST_CASE("HOLD-TIE FIX: the recorder reads which of our permanents the forecast side removed, and how (the channel's Diff)")
{
    LoadCardsHold();
    // The forecast side's own state (player 0); our permanents are projections controlled by player 1.
    GameState y;
    y.players[0].life = 20;
    y.players[1].life = 20;
    PermH(y, "Oblivion Ring", 7);
    PermH(y, "Unpredictable Cyclone", duel::kProjBase + 5, 1);
    PermH(y, "Island", duel::kProjBase + 1, 1);
    PermH(y, "Goblin Guide", duel::kProjBase + 3, 1);
    PermH(y, "Island", duel::kProjBase + 2, 1);
    const duel::ForecastBase base = duel::ForecastBaseOf(y);
    CHECK(base.perms.size() == 4);
    CHECK(duel::ForecastHitsSince(y, base, false).empty());   // nothing left: no hit
    // Its Ring exiled our Cyclone until the Ring leaves; it destroyed an Island; it bounced the Guide. Island 2 stays.
    Card cyc = y.battlefield[static_cast<std::size_t>(FindH(y, duel::kProjBase + 5))].card;
    y.battlefield.erase(y.battlefield.begin() + FindH(y, duel::kProjBase + 5));
    duel::ParkLinked(y, 7, cyc);
    y.players[1].graveyard.push_back(y.battlefield[static_cast<std::size_t>(FindH(y, duel::kProjBase + 1))].card);
    y.battlefield.erase(y.battlefield.begin() + FindH(y, duel::kProjBase + 1));
    y.players[1].hand.push_back(y.battlefield[static_cast<std::size_t>(FindH(y, duel::kProjBase + 3))].card);
    y.battlefield.erase(y.battlefield.begin() + FindH(y, duel::kProjBase + 3));
    y.battlefield.erase(y.battlefield.begin() + FindH(y, 7));   // its own permanent leaving is no hit of ours
    const std::vector<duel::ForecastHit> hits = duel::ForecastHitsSince(y, base, true);
    REQUIRE(hits.size() == 3);
    auto find = [&](int n) -> const duel::ForecastHit*
    {
        for (const duel::ForecastHit& h : hits) { if (h.number == n) { return &h; } }
        return nullptr;
    };
    REQUIRE(find(5) != nullptr);
    CHECK(find(5)->kind == duel::MsgKind::Exile);
    CHECK(find(5)->link == 7);
    REQUIRE(find(1) != nullptr);
    CHECK(find(1)->kind == duel::MsgKind::Destroy);
    REQUIRE(find(3) != nullptr);
    CHECK(find(3)->kind == duel::MsgKind::Bounce);
    CHECK(find(2) == nullptr);
    for (const duel::ForecastHit& h : hits) { CHECK(h.after_combat); }
    // The next interval: the Ring's exile is in the baseline; the card coming back (its source left) is a Return hit.
    const duel::ForecastBase base2 = duel::ForecastBaseOf(y);
    REQUIRE(base2.linked.size() == 1);
    CHECK(base2.linked[0].first == duel::kProjBase + 5);
    CHECK(duel::ForecastHitsSince(y, base2, false).empty());
    for (std::size_t i = 0; i < y.exile.size(); ++i)
    {
        if (y.exile[i].m_number != duel::kProjBase + 5) { continue; }
        y.exile.erase(y.exile.begin() + static_cast<std::ptrdiff_t>(i));
        break;
    }
    PermH(y, "Unpredictable Cyclone", duel::kProjBase + 5, 1);
    const std::vector<duel::ForecastHit> back = duel::ForecastHitsSince(y, base2, false);
    REQUIRE(back.size() == 1);
    CHECK(back[0].kind == duel::MsgKind::Return);
    CHECK(back[0].number == 5);
}

TEST_CASE("HOLD-TIE FIX: a forecast hit removes our permanent on the notional turn; a spell we counter does not hit")
{
    LoadCardsHold();
    HoldScope scope;
    duel::t_lookahead.unlimited = true;
    duel::t_lookahead.blocks = duel::Blocks::Searched;
    HoldTestResponder resp;
    duel::t_lookahead.responder = &resp;
    const duel::Forecast fc = RingForecast();
    duel::t_lookahead.forecast = &fc;
    {
        // Unpinned (every point a pass): the Ring resolves, our Cyclone is exiled, linked to the Ring's projection.
        GameState a = OursH({ "Counterspell" });
        PermH(a, "Unpredictable Cyclone", 5);
        CHECK(duel::LookaheadOpponentCombat(a));
        CHECK(FindH(a, 5) < 0);
        CHECK(InExile(a, 5));
        CHECK(FindH(a, duel::kProjBase + 7) >= 0);
        CHECK(duel::t_lookahead.dev_hits == 1);
        // A Return hit (the forecast's Ring left later) gives it back: a temporary exile stays temporary.
        duel::ForecastHit back;
        back.kind = duel::MsgKind::Return;
        back.number = 5;
        CHECK(duel::ApplyForecastHit(a, back) == 1);
        CHECK(FindH(a, 5) >= 0);
        CHECK(!InExile(a, 5));
    }
    {
        // Counter the Ring: it never resolved, so the Cyclone stays and no Ring develops.
        GameState a = OursH({ "Counterspell" });
        PermH(a, "Unpredictable Cyclone", 5);
        a.scripted_opp_reaction = { GameState::kOppReactionPinTag, 1 };
        CHECK(duel::LookaheadOpponentCombat(a));
        CHECK(FindH(a, 5) >= 0);
        CHECK(!InExile(a, 5));
        CHECK(FindH(a, duel::kProjBase + 7) < 0);
    }
    {
        // A spell whose only effect is a hit is NOT model-inert: the counter is a digit (pass or Counterspell).
        duel::Forecast f2 = RingForecast();
        f2.turns[0].events[0].produced.clear();
        duel::t_lookahead.forecast = &f2;
        duelhook::ReactProbe probe;
        duelhook::t_react_probe = &probe;
        GameState a = OursH({ "Counterspell" });
        PermH(a, "Unpredictable Cyclone", 5);
        a.scripted_opp_reaction = { GameState::kOppReactionPinTag };
        CHECK(duel::LookaheadOpponentCombat(a));
        duelhook::t_react_probe = nullptr;
        CHECK(probe.sizes == std::vector<int>{ 2 });
        duel::t_lookahead.forecast = &fc;
    }
    {
        // A hit on a permanent the line no longer has does nothing.
        GameState a = OursH({ "Counterspell" });
        CHECK(duel::LookaheadOpponentCombat(a));
        CHECK(!InExile(a, 5));
    }
}

TEST_CASE("HOLD-TIE FIX: our end-step action finds the board the forecast turn left us (hits before the end step)")
{
    LoadCardsHold();
    HoldScope scope;
    duel::t_lookahead.unlimited = true;
    duel::t_lookahead.blocks = duel::Blocks::Searched;
    HoldTestResponder resp;
    duel::t_lookahead.responder = &resp;
    duel::Forecast fc;
    fc.base_turn = 3;
    duel::ForecastTurn ft;
    GameState y;
    y.players[0].life = 20;
    ft.end = duel::Snapshot(y);
    fc.turns.push_back(ft);
    duel::Forecast hit = fc;
    for (int n : { 1, 2 })   // after its combat it destroyed both our Islands (no spell: an ability, say)
    {
        duel::ForecastHit h;
        h.kind = duel::MsgKind::Destroy;
        h.number = n;
        h.after_combat = true;
        hit.turns[0].hits_other.push_back(h);
    }
    {
        duel::t_lookahead.forecast = &fc;
        duelhook::ReactProbe probe;
        duelhook::t_react_probe = &probe;
        GameState a = OursH({ "Brainstorm" });
        a.scripted_opp_reaction = { GameState::kOppReactionPinTag };
        CHECK(duel::LookaheadOpponentCombat(a));
        duelhook::t_react_probe = nullptr;
        REQUIRE(!probe.sizes.empty());
        CHECK(probe.sizes[0] == 2);   // pass, or Brainstorm at its end step
    }
    {
        duel::t_lookahead.forecast = &hit;
        duelhook::ReactProbe probe;
        duelhook::t_react_probe = &probe;
        GameState a = OursH({ "Brainstorm" });
        a.scripted_opp_reaction = { GameState::kOppReactionPinTag };
        CHECK(duel::LookaheadOpponentCombat(a));
        duelhook::t_react_probe = nullptr;
        CHECK(probe.sizes.empty());   // no Island left: Brainstorm is not payable at its end step
        CHECK(FindH(a, 1) < 0);
        CHECK(FindH(a, 2) < 0);
        CHECK(a.players[0].hand.size() == 1);
    }
}
