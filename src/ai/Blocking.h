#pragma once
// BLOCKING for control-mode replays (docs/design/control-scoring-mode.md sections 5.6 and 5.6.1).
//
// The goldfish engine never blocks (USER Q11: normal goldfish games stay blocker-free). In a control-mode replay the
// passive opponent IS the control deck, and its creatures block the goldfishing (gauntlet) deck's attackers. Armed
// only by GameState::ctrl_block (set from a batch job's "ctrl_block" field by ctrlinject::Install); with it 0 the
// combat core never calls in here, so every other game is byte-identical.
//
// Rules (mtg-rules skill, CR 506-511):
//   * the DEFENDING player declares blockers as a group; the declaration is legal only as a whole (CR 509.1);
//   * any untapped creature of the defender may block (summoning sickness does not matter); each blocks exactly one
//     attacker (CR 509.1a); several may block one attacker;
//   * flying: blocked only by flying or reach; menace: only by two or more (a restriction on the whole declaration,
//     CR 702.111b); landwalk: unblockable while the defender controls a land of that type; protection from
//     everything: unblockable (CR 702.16);
//   * no damage assignment order (Foundations, CR 510.1c): an attacker blocked by several divides its damage freely;
//     only trample forces lethal on every blocker first, the rest may go to the player (CR 702.19b); deathtouch makes
//     1 damage lethal for that check (CR 702.2c); lethal accounts for damage already marked;
//   * a blocked creature stays blocked if its blockers leave; it then deals no combat damage unless it has trample,
//     in which case all of it goes to the player (CR 509.1h, 702.19e);
//   * first / double strike: a first or double striking BLOCKER also makes a first-strike damage step (CR 510.4).
#include "../core/GameState.h"
#include <cstdint>
#include <utility>
#include <vector>

namespace ctrlblock
{
// How the defender (the control deck in the replay) chooses its blocks. GameState::ctrl_block = 1 + Policy.
enum class Policy : std::uint8_t
{
    None = 0,   // never blocks (the upper bound of the gauntlet's damage; equals the unblocked replay)
    Rule = 1,   // the non-clairvoyant rule of design 5.6 (step 3); also what the goldfisher's lookahead predicts
};

// A block declaration: per attacker k (the order of the combat's atk_idx), the card numbers of its blockers.
struct Plan
{
    std::vector<std::vector<int>> by_atk;
    bool Any() const;
};

// Combat keyword readers: the printed keyword (the Card copy, which the engine mutates for the keyword changes it
// models: Voice of the Blessed, Figure of Destiny, token keywords) plus every grant the card data represents.
bool HasFlying(const Permanent& p, const GameState& s);
bool HasReach(const Permanent& p, const GameState& s);
bool HasMenace(const Permanent& p, const GameState& s);
bool HasTrample(const Permanent& p, const GameState& s);

// A creature of `defender` that could block this combat: untapped, a creature (or animated).
bool IsPotentialBlocker(const Permanent& p, int defender);
// May `blocker` block `attacker` (per-pair evasion; menace is a whole-declaration rule, see LegalDeclaration)?
bool CanBlock(const GameState& s, const Permanent& blocker, const Permanent& attacker);
// Is the whole declaration legal: every blocker a potential blocker of the defender that may block its attacker,
// no blocker used twice, every menace attacker blocked by none or by two or more.
bool LegalDeclaration(const GameState& s, const std::vector<int>& atk_idx, const Plan& plan);

// The defender's declaration for this combat (the policy in GameState::ctrl_block; a forced plan in unit tests).
// An illegal forced plan is a programming error and aborts.
Plan DeclareBlocks(const GameState& s, const std::vector<int>& atk_idx);

// Unit tests: force the declaration of every following combat on this thread (nullptr = back to the policy).
void ForcePlanForTest(const Plan* p);

// One attacker's damage in one damage step: how much goes to the player and how much to each live blocker.
// `blocked` = the attacker was blocked (it stays blocked when its blockers are gone); `blockers` = the card numbers
// of its blockers still on the battlefield. The division (the attacker's controller's choice, CR 510.1c) kills as
// many blockers as it can, the cheapest lethal first (deathtouch: 1); without trample the rest goes on the first
// blocker left alive by that (else the last); with trample the rest goes to the player.
struct Split
{
    int to_player = 0;
    std::vector<std::pair<int, int>> to_blockers;   // (blocker card number, amount)
    int Total() const;
};
Split AssignAttackerDamage(const GameState& s, const Permanent& attacker, int power, bool blocked,
                           const std::vector<int>& blockers);

// One combat damage step's creature damage, dealt simultaneously (CR 510.2), then the state-based actions.
struct CreatureHit
{
    Card source;
    int  source_controller = 0;
    int  to_number = 0;      // the damaged creature's card number
    int  amount = 0;
    bool deathtouch = false;
};
// Marks the damage (through dmgrx::DealDamageBatch on a reflector deck, so "whenever this is dealt damage" fires),
// makes deathtouch damage lethal, then runs the shared creature SBA (SbaKillDeadCreatures). Returns the deaths.
int ApplyCombatCreatureDamage(GameState& s, const std::vector<CreatureHit>& hits);
}  // namespace ctrlblock
