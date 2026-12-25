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
//   * a counter of a MODEL-INERT event (no produced permanent, no burn) without an own-state rider folds into pass (the
//     state would differ only by our lost card and mana); one with a rider (Remand's / Dismiss's draw) stays;
//   * a countered spell stays struck for the rest of the line: Remand / Memory Lapse returning it to the forecast
//     side's hand / library top, and the forecast side recasting it, is H5's counterfactual replay. Until then this
//     over-values Remand and Lapse (in our favour, by the struck permanent's remaining forecast turns);
//   * the burn the struck spells saved is subtracted from the turn's burn lump, which is still taken before its combat
//     (so with every point a pass the hook is the old hook byte for byte);
//   * after-cast options that are not counters (a Vial put, cycling, burn at a threatening spell), after-attackers flash
//     blockers, and an option's resolution follow-ups (on_resolve_push) are not offered / pushed here yet (H3b).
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
// forecast, and our provider's response windows for the coming opponent turn include AfterCast or EndStep.
bool ReactLive(const GameState& s);
// The response windows (AfterCast | EndStep bits) our provider names from `s` (0 without a responder).
unsigned HeldWindows(const GameState& s);

// What the reactions of one notional opponent turn did to its forecast.
struct TurnReactions
{
    std::vector<int> struck;   // projection numbers the struck events produced: never developed this turn
    int saved_burn = 0;        // the struck events' positive burn: not taken
};

// The reaction points of ONE notional opponent turn. Consumes (clears) s.scripted_opp_reaction on construction.
class Walk
{
public:
    Walk(GameState& s, LookaheadCfg& cfg);
    // Something to decide or learn here: a pin or a fan probe, a responder and a forecast.
    bool Active() const { return active_; }
    // The forecast events of this turn, in cast order: one counter digit each (when a counter is offered).
    void Events(const ForecastTurn& ft, TurnReactions& r);
    // The end step: our instant-speed actions, one digit per priority we take (re-priority until pass).
    void EndStep();

private:
    int Decide(int width, int policy = 0);
    GameState MirrorActive();
    void Apply(const duelresp::Option& o, GameState& t);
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
    duelhook::ReactProbe* probe_ = nullptr;
    std::vector<int> mirrored_;   // our card numbers projected into the current mirror
    int y_lands_ = 0;             // the forecast side's lands at its untap step (the tax model)
    int y_spent_ = 0;             // ...minus the mana values of its spells so far this turn
};
}  // namespace hold
}  // namespace duel
