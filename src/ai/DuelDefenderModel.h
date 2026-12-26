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

// SET7 tera-4 (S7__Stompy__EE__01 seq 62-64): THE DEFENDER'S FREE FORCE OF VIGOR, from its SAMPLED hand. The model above
// reads only PUBLIC answers, and the active side's state never holds the defender's hand, so a Force of Vigor the
// defender can cast on our turn -- by pitching a green card, at no mana -- was absent from every own-turn search: under
// Enchanted Evening every creature of ours is an enchantment, and Stompy scored a Craterhoof swing "win T5, this-turn
// kill" in all 8 samples while two pitched Forces killed the Hoof and three elves. Here, after attackers are declared
// (the defender's real declare-attackers Force window), on the TURN the current development forecast was made for, the
// defender's hand AS THAT SAMPLE DEALT IT (duelhook::g_defender_hand: Forecast::det_hand, one per NC-K joint sample, so
// never clairvoyant) casts each Force of Vigor it can pay -- mana first (four untapped lands of its board), else the pitch
// (another green nonland card of that hand) -- each destroying up to two of our permanents it may target
// (DestroyUpToArtEnchTargetLegal: artifacts and enchantments; under Enchanted Evening, everything), chosen as the
// defender's best response the way the Wave model above chooses: each pick removes the most damage from this combat.
// Resolved by the real resolver (ResolveDestroyUpToArtEnch: legality, Phantasmal Image's sacrifice, ward, dies triggers).
// Nothing is removed from the search: every line is still offered; only the predicted outcome of a combat into a live
// free answer is the real one. Search and rollout only (the executor's combat meets the real window and re-plans).
// Stated approximations: the hand is the sample's as of before our turn (a Force already spent in an earlier window this
// turn is not subtracted), the Forces used here are not removed from the forecast of the defender's next turn, a
// projection land is assumed to make any colour, and the response to a cast (shrinking a Craterhoof's X) is not
// modelled -- only the declare-attackers window. MTG_DUEL_DEF_HAND_FOV (DEFAULT ON, the USER's 2026-12-13 ruling that
// the active side models Enchanted Evening's defence; =0 is the A/B control arm). Returns the permanents destroyed.
int ApplyDefenderHandForce(GameState& s, std::vector<int>& atk_idx, int& declared_n);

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
// MTG_DUEL_ATTACK_HOLD (heurarm DUEL_ATTACK_HOLD; DEFAULT ON since the USER ruled the search ON 2026-12-26 (D-6: "I think
// we want a search for this pretty much regardless. Then the question is just how much we prune this."); =0 restores the
// standing attack exemption inside the search window on a duel side. Duel Claude-play sweep flag 17,
// docs/design/duel-provider.md B.2 item 1, prunes in docs/design/duel-attack-hold-prunes.md). On a duel side
// (GameState::duel_hex_search) with the lever on, the plan
// enumerator SEARCHES keeping home each would-attack creature that could block one of the defender's creatures on the
// defender's next turn (AttackHoldFanOn / MayHoldToBlock). It only ADMITS branches: the natural attack stays a plan, the
// hold variants are appended after every base plan (budget-staged), and interchangeable attackers are folded by count.
bool AttackHoldFanOn(const GameState& s);
// `q` (the active side's creature) could block a creature the defending side controls now, next turn: the defender has
// an untapped-next-turn creature with positive combat power that is not a Defender and that `q` may legally block.
bool MayHoldToBlock(const GameState& s, const Permanent& q);

// THE HOLD'S SHAPE (docs/design/duel-attack-hold-prunes.md): static board facts about keeping `q` (the active side's
// would-attack creature) home as a blocker for the defender's next turn, on the board the hold is decided on. Read by
// the print-only census (MTG_DUEL_AH_TRACE) and by the heuristic prunes of the hold fan.
//   kill     -- q, blocking alone, kills some defender creature it may block (ctrlblock::OneOnOne a_dies)
//   survive  -- q survives blocking some defender creature it may block
//   stop     -- the most combat damage q's block keeps off its controller (max OneOnOne stopped)
//   dmg      -- q's unblocked combat damage this turn (what the attack offers)
//   threat   -- the defender's whole crack-back if nothing blocks: the summed unblocked damage of every defender
//               creature that could attack next turn (power > 0, not a Defender)
//   life     -- the active side's life
struct HoldShape
{
    bool kill = false;
    bool survive = false;
    int stop = 0;
    int dmg = 0;
    int threat = 0;
    int life = 0;
};
HoldShape HoldShapeOf(const GameState& s, const Permanent& q);
// What the heuristic prunes allow for the crack-back we cannot see (a burn spell, a haste creature, a pump): one
// Lightning Bolt. A fixed constant so the A/B arms are booleans.
inline constexpr int kAhSafeMargin = 3;
// The hold fan's heuristic prunes (each DEFAULT OFF, a heurarm slot of its own; adoption needs a held-out duel A/B,
// a large-budget check and the USER's agreement -- docs/design/duel-attack-hold-prunes.md):
//   MTG_DUEL_AH_PRUNE_CHUMP -- no hold of a creature whose block neither kills nor survives, when the defender's
//                              visible crack-back + kAhSafeMargin is below our life ("just attack": a chump nobody needs)
//   MTG_DUEL_AH_PRUNE_SAFE  -- no hold of a creature whose block kills nothing, under the same life test
//   MTG_DUEL_AH_THREAT_FIRST -- an ORDER: a hold that keeps a lethal visible crack-back below our life is scored just
//                              before its base plan ("just hold" wins equal-turn ties, and a finite budget reaches it)
//   MTG_DUEL_AH_ROOT_ONLY   -- the fan runs only on the root turn of the outermost solve, never on a later turn inside
//                              the search window or in a rollout (the cost lever; lossy at any budget)
bool AhPruneChumpOn();
bool AhPruneSafeOn();
bool AhThreatFirstOn();
bool AhRootOnlyOn();

// MTG_DUEL_AH_TRACE (PRINT ONLY, DEFAULT OFF): the hold fan's census. Every fan run is counted by context (0 = the
// root turn of the outermost solve, 1 = a later turn inside the search window, 2 = inside a rollout) and by the shape
// of each holdable class at the root turn; the outermost lookahead root bills each scored candidate's budget units to
// "hold" or "base"; and every real declaration on a duel side prints one `[ah]` line (what was held, the board, the
// counters since the last line of that game) and resets the counters. Reads nothing back into play.
bool AhTraceOn();
enum AhCtx : int { kAhRoot = 0, kAhWindow = 1, kAhRollout = 2 };
void AhTraceFan(const GameState& s, int ctx, int plans, int holdable_plans, int variants, long long ns);
void AhTraceShape(const GameState& s, const HoldShape& h);
void AhTracePruned(const GameState& s, int which);
void AhTraceRootCand(const GameState& s, bool hold, long long units);
void AhTraceDeclare(const GameState& s, const std::vector<int>& declared_numbers);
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
