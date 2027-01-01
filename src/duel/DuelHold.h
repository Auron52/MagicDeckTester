#pragma once
// W3-HOLD: HOLD VS DEPLOY -- OUR REACTIONS ON THE NOTIONAL OPPONENT TURN (docs/design/duel-hold-vs-deploy.md H2-H3, WP-C6).
//
// Before this, our own-turn lookahead crossed each opponent turn (duel::LookaheadOpponentCombat) with our open mana and
// instants doing NOTHING, so a main-phase cast of an instant weakly dominated holding it and the search tapped out
// (the stack-priority G9 gap seen from the holder's side). Now, at each notional opponent turn:
//   * at each spell the forecast side cast (ForecastTurn::events, recorded by H1), we may counter it with a counter our
//     duel provider's response menu offers at that after-cast window -- the SAME menu the real window searches
//     (DuelResponseMenu on a mirrored active state, our state as the owner): a struck spell's permanents never develop
//     and its burn is not taken;
//   * at its end step we may take any of the instant-speed actions the same menu offers there (an instant draw,
//     cycling, a flash creature, end-step burn, a Vial put), repeatedly while the menu is non-empty (re-priority).
// EVERY such point is a SEARCHED digit of the BoundaryFan at the crossing (TurnSolver.cpp `react_`; pin
// GameState::scripted_opp_reaction): rank 0 = pass, first, so ties keep the old line and "do nothing more" is always
// a candidate. A choice made while an option resolves (OwnerChoose: Brainstorm's put-back, a cycling scry; a pitch
// card; a ResChoice of ours) is a further digit of the same odometer. With no pin on the state (a rollout, the playout
// beyond the horizon) the policy is PASS at every point, or, with the H4 lever MTG_DUEL_HOLD_PLAYOUT (DEFAULT OFF: a
// heuristic, adopted only on a held-out A/B and the USER's word), the playout rule of 4.5: counter each live event with
// the cheapest offered counter (a pitch last), then at the end step take the offered action of the highest mana value
// while one is offered (ties: menu order). Permitted only BEYOND the horizon (the playout); inside the search window
// every point carries a fan pin, and the census (react_unpinned) counts any that does not.
//
// Model (stated approximations; the real window is exact):
//   * counter wars are one level: the forecast side never answers our reaction (as 4.10);
//   * a tax counter ("unless its controller pays {N}") works only when the forecast side could not pay: its lands at
//     its untap step minus the mana values of the spells it cast so far this turn (an over-estimate of what it spent
//     is impossible: it is exactly what its spells cost before reducers); otherwise it is folded into pass (it would do
//     nothing and cost us the card: a dominance under the model);
//   * a counter of a MODEL-INERT event (no produced permanent, no burn, no hit on our permanents) without an own-state
//     rider folds into pass (the
//     state would differ only by our lost card and mana); one with a rider (Remand's / Dismiss's draw) stays;
//   * S10FIX MERFOLK (MTG_DUEL_HOLD_GY_REPLAY, DEFAULT ON; DuelHold.cpp GyReplayOn): a spell countered to the GRAVEYARD
//     reads the counter counterfactual too (below), its tax in the strike (PackStrike; the replay lets it resolve when
//     the forecast side can pay: StrikeTaxPaid); with the lever off, or no replay available, it stays struck for the
//     rest of the line (its permanents never develop: they are in the next turn's `prev`). A spell countered to its
//     owner's HAND or LIBRARY TOP (Remand, Sink into Stupor, Memory
//     Lapse) switches the line to the COUNTER COUNTERFACTUAL (H5, DuelChannel.h ForecastCounterAlts): the forecast game
//     replayed with that spell countered to that zone, whose engine recasts it (or not) as its own search decides; the
//     rest of this turn and every later turn of the line read the replay (GameState::duel_fc_ctr). Without a replay
//     available (develop_alt off) it falls back to the struck model, which over-values a returned counter;
//   * a strike recorded against one forecast keeps the line on that forecast's replays (a removal later in the line does
//     not switch it to a removal alternative: the first counterfactual wins, as removals' "first in board order");
//   * the burn the struck spells saved is subtracted from the turn's burn lump, which is still taken before its combat
//     (so with every point a pass the hook is the old hook byte for byte);
//   * H3b: at each forecast cast we have priority until we pass (re-priority after each action: a Vial put, cycling in
//     response, then a counter); a counter ends the point (the spell is gone). The after-attackers point (a flash
//     blocker, a Vial put, burn or a bounce at an attacker) runs on the attacking board before our blocks, so a flash
//     blocker blocks. A taken option's resolution follow-ups (on_resolve_push) are a further digit when we decide them
//     (decline first when declining is allowed), and the forecast side's default (decline, else its first) when it
//     decides them (the opponent model's choice, never ours);
//   * the board the reaction menus see at a cast is the forecast side's board at the START of its turn (its development
//     is applied after the turn's reactions are decided): a reaction aimed at a permanent the same turn produced is not
//     offered at that cast (a stated gap; such a permanent is reachable at the after-attackers point if it attacks, and
//     at the end step).
#include "DuelChannel.h"
#include "../core/DuelHooks.h"

#include <string>
#include <vector>

namespace duelresp { class Responder; struct Option; }

namespace duel
{
namespace hold
{
// The responder whose menu the reaction points read: t_lookahead.responder (tests) or the state's duel provider.
const duelresp::Responder* ResponderOf(const GameState& s);
// duelhook::g_react_live (core/DuelHooks.h): the calling thread runs the duel lookahead hook with a development
// forecast, and our provider's response windows for the coming opponent turn include AfterCast, AfterAttackers (H3b) or EndStep.
bool ReactLive(const GameState& s);
// The response windows (AfterCast | AfterAttackers | EndStep bits) our provider names from `s` (0 without a responder).
unsigned HeldWindows(const GameState& s);

// H0/H3 CENSUS REPORT (MTG_DUEL_HOLD_CENSUS, diagnostic, DEFAULT OFF). LookaheadCfg's hold / react counters are per
// thread and are restored around every forecast, so on their own nobody could read them. Each notional turn's delta is
// added to process totals (relaxed atomics) and printed once at exit as "[duel-hold] lookahead census: ...".
bool CensusOn();
struct CensusSnap { long long v[13] = {}; };
CensusSnap CensusTake(const LookaheadCfg& c);
void CensusAdd(const CensusSnap& before, const LookaheadCfg& after);

// H4 WINDOW COHERENCE (docs/design/duel-hold-vs-deploy.md 4.8 "The real window's scorer"; LEVER MTG_DUEL_HOLD_WINDOW_EOT,
// DEFAULT OFF: a playout policy, adopted only on a held-out A/B and the USER's word). The responder's END-STEP PLAYOUT
// RULE (4.5, the same rule as the reaction walk's MTG_DUEL_HOLD_PLAYOUT end step): while the responder's own end-step
// menu offers an action that touches only its OWN state (an instant draw, cycling, a flash creature: its effect on the
// active side is nothing but its projected lands tapping), take the one of the highest mana value (ties: menu order);
// resolution choices take the provider's default. `active` is a scratch copy of the active side's state at its end step
// (the closures' active half runs there and is discarded), `own` the responder's state, which keeps the result. An
// action that changes the active side (end-step burn, a bounce) is not played here: its effect would have to cross back
// to the active side's state, which the scorer has already diffed (a stated gap). Returns the actions taken.
bool HoldWindowEotOn();
int EndStepPlayout(const duelresp::Responder& r, GameState& active, GameState& own);

// S11FIX-FCAST item 2: THE FORECAST SIDE'S END-STEP WINDOW AT THE TOP LEVEL OF A FORECAST GAME (DuelRunner.cpp
// ForecastEndStepWindow decides it; this is the menu half). `s` is the forecast side's state (player 0) with the other
// side projected in (player 1), at the other side's end step, exactly the state the lookahead's reaction walk reads at a
// notional end step. The menu is the one the walk's EndStep point offers (the provider's DuelResponseMenu at the EndStep
// window on a mirror of the active side; counters and multi-card pitches filtered out, as there).
//   ForecastEndStepWidth: 1 + the number of options (1 = nothing to decide: no responder, no EndStep window named, or an
//   empty menu). Read on a copy; `s` is unchanged.
//   ForecastEndStepTake: takes option `rank` (1-based) ONCE on `s`, exactly as the walk applies a pinned rank (costs, cast,
//   resolution in the mirror mapped back: both lives, removed projections, our permanents it destroyed); the option's
//   own resolution sub-choices (an OwnerChoose, a ResChoice of ours, a follow-up) take rank 0, the provider's default, as
//   the window scorer's leaf does (RespCtx::owner_search false). rank 0 does nothing.
int ForecastEndStepWidth(const GameState& s);
void ForecastEndStepTake(GameState& s, int rank);

// What the reactions of one notional opponent turn did to its forecast.
struct TurnReactions
{
    std::vector<int> struck;   // projection numbers the struck events produced: never developed this turn
    std::vector<int> struck_seq;   // HOLD-TIE FIX: the struck events' seq: their hits on our permanents are not applied
    int saved_burn = 0;        // the struck events' positive burn: not taken
};

// The reaction points of ONE notional opponent turn. Consumes (clears) s.scripted_opp_reaction on construction.
// H5: where this turn's forecast came from, so a returned counter can switch the line to the counter counterfactual.
struct CtrSource
{
    const ForecastCounterAlts* ctr = nullptr;   // the replays of the forecast this turn reads (null = none available)
    int base = -1;                              // which forecast that is (-1 main, i = removal alternative i)
    int k = 0;                                  // this turn's index in it (1-based)
    // duel-speed (MTG_FCAST_AFFORD): the estimate of one replay's game units (the forecast's own game,
    // ForecastRemovalAlt::base_units; 0 = none, never refused).
    long long est_units = 0;
};

// THE REPLAY'S PRICE (MTG_DUEL_CTR_REPLAY_CHARGE, DEFAULT ON; logs/duel/slow-cases.md P1). A lookahead line that reads
// the counter counterfactual `key` of `ctr` (a whole forecast game, replayed with the strikes) pays that game's own units,
// `units`, to the reading DECISION's finite budget (TurnSolver::DecisionBudget()), once per decision and chain: the first
// read of a chain in a decision pays, whether this read played the replay or found it memoised (hit-equals-miss, so what
// a decision pays never depends on which thread or which earlier decision played it). Inert at an unlimited budget
// (DecisionBudget() is null: nothing is charged and nothing is read). =0 restores the old price (the crossing's
// MTG_DUEL_HOLD_REACT_UNITS alone) for an A/B.
void ChargeCtrReplay(const ForecastCounterAlts* ctr, const std::vector<int>& key, long long units);

// prunes-cyc item 1 (MTG_DUEL_RETURN_COUNTER_TOP; duelresp::Responder::ReturnCounterThreat): the index of the ONE cast a
// returning counter may strike in a forecast turn, from the per-cast scores (-1 = a cast that cannot be countered, never
// picked). The highest score; ties keep the EARLIEST cast. Returns -1 when no cast is eligible. Pure (unit-tested).
inline int TopReturnCounterIndex(const std::vector<int>& scores)
{
    int best = -1;
    for (int j = 0; j < static_cast<int>(scores.size()); ++j)
    {
        if (scores[static_cast<std::size_t>(j)] < 0) { continue; }
        if (best < 0 || scores[static_cast<std::size_t>(j)] > scores[static_cast<std::size_t>(best)]) { best = j; }
    }
    return best;
}

class Walk
{
public:
    Walk(GameState& s, LookaheadCfg& cfg);
    // S11FIX-FCAST: a walk at the TOP LEVEL of a forecast game (ForecastEndStepWidth / ForecastEndStepTake): responder
    // `r`, the rank vector `pin` (tag first, as a fan pin) read in order with 0 past its end, `probe` (may be null)
    // receives each point's width. The state's own pin and the thread's fan probe are not touched; no forecast needed.
    Walk(GameState& s, LookaheadCfg& cfg, const duelresp::Responder* r, std::vector<int> pin, duelhook::ReactProbe* probe);
    // Something to decide or learn here: a pin or a fan probe, a responder and a forecast.
    bool Active() const { return active_; }
    // The forecast events of this turn, in cast order: a priority point each (re-priority until pass or a counter).
    // Returns the forecast turn the rest of the hook reads: `ft`, or the counter counterfactual's turn when a returned
    // counter switched the line to it (H5).
    const ForecastTurn* Events(const ForecastTurn& ft, const CtrSource& src, TurnReactions& r);
    // H3b: the after-attackers point, on the attacking board (before our blocks): re-priority until pass.
    void AfterAttackers();
    // The end step: our instant-speed actions, one digit per priority we take (re-priority until pass).
    void EndStep();

private:
    int Decide(int width, int policy, duelhook::ReactPoint kind);
    // prunes-cyc item 1: the event index (in `ft`, at or after `from`) a returning counter may strike this turn; -1 = the
    // provider has no rule (every cast stays eligible) or nothing is counterable.
    int ReturnCounterTarget(const ForecastTurn& ft, std::size_t from);
    GameState MirrorActive();
    void Apply(const duelresp::Option& o, GameState& t);
    void ApplyInner(const duelresp::Option& o, GameState& t, int depth);
    void Pitch(const std::string& color);
    void MapBack(const GameState& t);

    GameState& s_;
    LookaheadCfg& cfg_;
    const duelresp::Responder* r_ = nullptr;
    std::vector<int> pin_;
    std::size_t cursor_ = 0;
    bool pinned_ = false;
    bool active_ = false;
    bool policy_ = false;         // H4: unpinned and unprobed, with MTG_DUEL_HOLD_PLAYOUT: the playout rule decides
    bool threat_ = false;         // s10fix-counterhold: unpinned, MTG_DUEL_HOLD_PLAYOUT_THREAT, a counter held: threats only
    duelhook::ReactProbe* probe_ = nullptr;
    std::vector<int> mirrored_;   // our card numbers projected into the current mirror
    int y_lands_ = 0;             // the forecast side's lands at its untap step (the tax model)
    int y_spent_ = 0;             // ...minus the mana values of its spells so far this turn
};
}  // namespace hold
}  // namespace duel
