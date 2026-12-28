#pragma once
// THE DEFENDER'S VISIBLE ANSWERS IN THE ACTIVE SIDE'S OWN-TURN SEARCH (duel review set 1, WP-A;
// docs/design/duel-review-set1-plan.md, logs/duel/review-set1/wp-a-findings.md).
//
// In a 1v1 duel each side searches its own turn against the other side's permanents as PROJECTIONS: "<name> (opp)",
// no definition, so no abilities (duel::Snapshot, DuelChannel.cpp). The active side therefore planned "this-turn kills"
// into a face-up Parallax Wave with counters: the full-line search's verified-win exits (FSLineWinBody's this-turn kill
// on the first option, the horizon exit, LethalCutKillIsReal) all verify a kill with the rollout combat
// (TurnSolver SimulateCombat), and that combat had no Wave in it. USER ruling 2026-12-13, asked whether the opponent
// should model Enchanted Evening's defence: "Yes, it should."
//
// What is modelled here (search and rollout only, like GameState::duel_hex_search's Hexcatcher counter model; the
// executor's real combat meets the real Wave in the defender's after-attackers window, and the committed line is then
// re-planned): after attackers are declared, the DEFENDING side's public "remove a fade counter: exile target
// creature" sources (CardParams::fade_exile_target_creature, read off the projection's printed card -- card-driven,
// not a name) exile up to one creature per counter, chosen as the defender's best response: each exile takes the
// creature whose leaving removes the most damage from this combat (a lord at home counts through the attackers it
// pumps), until the counters run out or nothing left deals damage. With the Wave + Opalescence loop live on the
// defender's side (an Opalescence-param permanent, at most one Sterling-Grove-type shroud granter, and a Wave holding
// enough counters to exile its enablers and itself) the counters come back, so every attacker is exiled for good, the
// defender's always-sweep (USER 2026-12-11 Q2). Nothing is removed from the search: every line is still offered; only
// the predicted outcome of a combat into a public Wave is the real one, at every budget.
#include "../core/GameState.h"
#include <vector>

struct Action;
struct CardDefinition;

namespace dueldef
{
// A projection's printed definition: a cross-side card keeps its own; a projection "<name> (opp)" is looked up by the
// printed name (ProjectionPtMods' rule). nullptr for a non-projection (number below kDuelProjectionBase) or an unknown
// card (a token).
const CardDefinition* ProjectionBaseDef(const Permanent& p);

constexpr int kUnbounded = 1 << 20;

// The defending (non-active) side's public attacker-exile answer on this duel side's state: `capacity` exiles this turn
// (the fade counters of its Wave projections; kUnbounded while the Wave + Opalescence loop is live), 0 = none.
// Always {0, false} outside a duel side's state (GameState::duel_hex_search, stamped by duel::PrepareDuelState), and
// for the defender's real permanents (only the other side's projections are read).
struct ExileAnswer
{
    int capacity = 0;
    bool loop = false;
};
ExileAnswer DefenderAttackerExile(const GameState& s);

// THE KILL-TRUST PREDICATE: does the defender show an untapped answer it can use against this turn's combat? (Today:
// a fade-exile source with a counter.) Every this-turn-kill verification of the search goes through SimulateCombat,
// which applies ApplyDefenderAttackerExile, so a kill is only reported when it survives the answer.
inline bool DefenderShowsAnswer(const GameState& s) { return DefenderAttackerExile(s).capacity > 0; }

// Unconditional on a duel side (the USER ruled for the model 2026-12-13). Its old MTG_DUEL_WAVE_MODEL=0 control arm
// was deleted once the paired A/B was recorded (within noise): "delete, don't lever".
// The defender's after-attackers exile (see the header comment), applied to the rollout combat. `atk_idx` /
// `declared_n` are repaired (an exiled attacker leaves; order kept). Returns how many creatures were exiled.
int ApplyDefenderAttackerExile(GameState& s, std::vector<int>& atk_idx, int& declared_n);

// MTG_DUEL_HEX_TAX_ORDER (heurarm DUEL_HEX_TAX_ORDER; DEFAULT OFF -- a heuristic ORDER for its A/B, merfolk audit G6 /
// F2b): true for a plan that taps out into the other side's public Vodalian Hexcatcher -- it casts a counterable
// noncreature spell and its casts' total mana value reaches the mana available, so no {1} is left for the tax. The
// duel providers answer PlanMoveOrderBack with it: such a plan is TRIED AFTER its peers (ordering only; a strictly
// better line still wins its pass, and nothing is removed at any budget).
bool HexTaxOrderOn();

// MTG_DUEL_WAVE_LOOP_HOLD (heurarm DUEL_WAVE_LOOP_HOLD; DEFAULT OFF -- the standing attack policy, for its A/B): true
// when the defender's Wave + Opalescence loop is live and can target `attacker`, so attacking only feeds the loop.
// DecisionProvider::AttackWith reads it beside the control-mode hold-back (both worlds alike).
bool LoopHoldsAttacker(const GameState& s, const Permanent& attacker);
// MTG_DUEL_ATTACK_HOLD (heurarm DUEL_ATTACK_HOLD; DEFAULT OFF -- it replaces the USER's standing attack exemption inside
// the search window on a duel side, so its default is the USER's call; duel Claude-play sweep flag 17, and
// docs/design/duel-provider.md B.2 item 1). On a duel side (GameState::duel_hex_search) with the lever on, the plan
// enumerator SEARCHES keeping home each would-attack creature that could block one of the defender's creatures on the
// defender's next turn (AttackHoldFanOn / MayHoldToBlock). It only ADMITS branches: the natural attack stays a plan, the
// hold variants are appended after every base plan (budget-staged), and interchangeable attackers are folded by count.
bool AttackHoldFanOn(const GameState& s);
// `q` (the active side's creature) could block a creature the defending side controls now, next turn: the defender has
// an untapped-next-turn creature with positive combat power that is not a Defender and that `q` may legally block.
bool MayHoldToBlock(const GameState& s, const Permanent& q);
bool TapsOutIntoHexTax(const GameState& s, const std::vector<Action>& cands, const std::vector<int>& sel);

// THE DEFENDER'S AETHER VIAL AMBUSH (set7 fix, burn group item 4; MTG_DUEL_VIAL_AMBUSH, DEFAULT OFF -- it changes the
// standing attack policy's hold-back, so its default is the USER's call after an A/B). S7__MBurn__Merfolk__01 seq 62:
// Grim Lavamancer attacked for 1 into Merfolk's untapped Vial on 2 (one card in hand); Phantasmal Image was Vialed in at
// after-attackers, blocked, and killed Burn's reach engine. S7__Merfolk__MBurn__01 seq 38: three Swiftspears into a Vial
// on 2 lost two to a Vialed Master. The attacker's hold-back (ctrlblock::HoldBackAttacker -> RuleKills) read only the
// defender's battlefield creatures, and the projection did not even carry the Vial's charge counters.
// With the lever on: each untapped Aether Vial the DEFENDER controls with k charge counters adds ONE phantom untapped
// blocker to the threat test's copy of the board -- the defender's best-blocking creature of mana value k in its
// decklist (OpponentProfile::decklist: matchup knowledge, the duel's standing assumption; most power, then toughness),
// at its printed P/T plus the static pumps of the defender's projected lords. The defender's hand SIZE is not on the
// attacker's state, so the phantom assumes a hand that holds such a creature (an over-approximation, stated: it can
// only hold an attacker back, and the clock projection still sends a paying attack). Never applied outside a duel
// side's state (GameState::duel_hex_search). Returns true iff a phantom was added.
bool VialAmbushOn();
bool AddVialAmbushBlockers(GameState& g, int defender);
}   // namespace dueldef
