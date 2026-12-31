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
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace ctrlblock
{
// How the defender (the control deck in the replay) chooses its blocks. GameState::ctrl_block's low nibble is
// 1 + Policy (0 = blocking off); bit kAttackAll picks the ATTACKER's policy (design 5.6.1 step 4, Q10).
enum class Policy : std::uint8_t
{
    None = 0,   // never blocks (the upper bound of the gauntlet's damage; equals the unblocked replay)
    Rule = 1,   // the non-clairvoyant rule of design 5.6 (step 3); also what the goldfisher's lookahead predicts
};
// The attacker (the goldfishing gauntlet deck) holds back by default an attacker that would die to a block for
// nothing (Q10 (b), HoldBackAttacker). With this bit set it attacks with everything (Q10 (a), the upper bound).
constexpr std::uint8_t kAttackAll = 0x10;
// `ctrl_attack: hold_old`: the superseded 2:1 hold-back rule (design 5.6.1, "Step 4 revised"), kept ONLY as a
// measurement arm for the clock rule's validation. Delete once the USER has seen the comparison.
constexpr std::uint8_t kAttackOld = 0x20;
inline bool BlockingOn(const GameState& s) { return (s.ctrl_block & 0x0F) != 0; }
inline Policy DefenderPolicy(const GameState& s) { return static_cast<Policy>((s.ctrl_block & 0x0F) - 1); }
inline bool AttackAll(const GameState& s) { return (s.ctrl_block & kAttackAll) != 0; }
inline bool AttackOldRule(const GameState& s) { return (s.ctrl_block & kAttackOld) != 0; }

// A block declaration: per attacker k (the order of the combat's atk_idx), the card numbers of its blockers.
struct Plan
{
    std::vector<std::vector<int>> by_atk;
    bool Any() const;
};

// The creature's combat EVASION as CardParams::kEv* bits: the printed keyword (the Card copy, which the engine mutates
// for the keyword changes it models: Voice of the Blessed, Figure of Destiny, token keywords), the until-end-of-turn
// grants (Permanent::temp_evasion: Merfolk Sovereign, Decimator, Berserk, Harbin, ...), its own static evasion
// (self_evasion: Hunted Phantasm, Questing Beast; life_threshold_pump_evasion: Serra Ascendant), and every static grant
// the card data represents -- an attached Aura / Equipment (aura_grants_evasion / equip_grants_evasion, Steel of the
// Godhead's blue clause), a lord (lord_grants_evasion: Nylea, Galerider Sliver, Lord of Atlantis, Serpent of Yawning
// Depths), Jetmir's six-creature tier. Every reader below goes through it.
std::uint16_t EvasionOf(const GameState& s, const Permanent& p);
// Combat keyword readers (EvasionOf; reach is printed only -- no card in the pool grants it).
bool HasFlying(const Permanent& p, const GameState& s);
bool HasReach(const Permanent& p, const GameState& s);
bool HasMenace(const Permanent& p, const GameState& s);
bool HasTrample(const Permanent& p, const GameState& s);

// The goldfish passive opponent's SCHEDULED spawns (GoldFishRunner::PopulateOpponentSpawns, "<P>/<T> Creature" from the
// opponent spawn numbers): removal targets of the goldfish model, not the control deck's creatures, so they never
// block (design 5.6.1; a gifted creature of a real card -- a Forbidden Orchard spirit -- does).
bool IsGoldfishSpawn(const Permanent& p);
// A creature of `defender` that could block this combat: untapped, a creature (or animated), not a goldfish spawn.
bool IsPotentialBlocker(const Permanent& p, int defender);
// Can the defender (the player NOT active) have a creature able to block at a declare-blockers step later in THIS
// turn? The premise check of every "the opponent never blocks" dominance fold under a blocking policy (SpellEffects.h
// CtrlBlockerPossible: Merfolk Turns' Rogue's Passage / Merfolk Sovereign folds, the Kessig Wolf Run fold,
// GrantTempEvasion). FALSE only when ALL of these hold, each a proof that no blocker can exist before end of turn:
//   * the defender controls no permanent other than goldfish spawns (which never block) and non-creature lands --
//     a creature (tapped or not: Merrow Reejerey can untap one) blocks, and any other permanent is treated as one
//     that could become a creature;
//   * no card in exile is linked to come back to the defender (an exile-until-leaves card the defender owns returns
//     the moment its source leaves; a linked exile, which returns at the turn boundary, is counted too);
//   * the goldfisher's deck holds no card that can put a creature onto the defender's side
//     (GameState::deck_may_gift_creature: Forbidden Orchard, Hunted Phantasm, Varchild's War-Riders, Skyclave
//     Apparition, Pharika; DEFAULT TRUE for an unstamped state).
// The control harness adds defender creatures (`body`) only at the start of a round, before the goldfisher's turn
// (ctrlinject::OnRoundStart); its mid-turn (`at=combat`) effects only remove the goldfisher's permanents. So the
// answer at any node holds for the rest of that turn, and a fold that drops "can't be blocked" (or the trample /
// +X placement of a pump) there drops nothing any line can use.
bool BlockerPossibleThisTurn(const GameState& s);

// May `blocker` block `attacker` (per-pair evasion; menace is a whole-declaration rule, see LegalDeclaration)?
bool CanBlock(const GameState& s, const Permanent& blocker, const Permanent& attacker);
// "Can't block" (WP22 X4): the creature's own restriction or an attached Aura's grant (CR 509.1b). CanBlock reads it.
bool CantBlock(const GameState& s, const Permanent& p);
// "Can't be blocked by more than one creature" (Alpha Authority): a whole-declaration restriction like menace.
bool MaxOneBlocker(const GameState& s, const Permanent& attacker);
// Is the whole declaration legal: every blocker a potential blocker of the defender that may block its attacker,
// no blocker used twice, every menace attacker blocked by none or by two or more.
bool LegalDeclaration(const GameState& s, const std::vector<int>& atk_idx, const Plan& plan);

// The defender's declaration for this combat: a forced plan (unit tests); else, in the installed REAL game only, a
// `block:R:i` pin of the control harness (candidate i of EnumerateDeclarations at round R's first combat: the
// driver's clairvoyant sweep); else the policy in GameState::ctrl_block. The real game logs every declaration
// (`[ctrl-inject]` phase "block"). It ENUMERATES the candidates (the count the driver sweeps) only when the round
// carries a pin or the job asked for the list (`ctrl_block_enum`, the sweep's jobs); otherwise the line carries
// count = total = -1 and the declaration is the policy's alone, O(attackers x blockers). An illegal forced plan aborts.
Plan DeclareBlocks(const GameState& s, const std::vector<int>& atk_idx);

// One blocker against one attacker, on static board facts (power, lethal toughness less marked damage, first /
// double strike ordering, deathtouch, trample, indestructible). `stopped` = the attacker's damage kept off the player
// by this block; `to_player` = its trample excess; `b_dealt` = the damage the blocker deals the attacker (what a
// reflector passes on to the defender).
struct Duel
{
    bool a_dies = false;
    bool b_dies = false;
    int  to_player = 0;
    int  stopped = 0;
    int  b_dealt = 0;
};
Duel OneOnOne(const GameState& s, const Permanent& blocker, const Permanent& attacker);
// The attacker's full unblocked damage this combat (power, doubled for double strike; 0 if negative).
int UnblockedDamage(const GameState& s, const Permanent& attacker);
// A reflector: "whenever this is dealt damage, it deals that much damage to ..." (Stuffy Doll, Boros Reckoner,
// Screaming Nemesis, Mogg Maniac). Blocking it costs the blocker's damage.
bool IsReflector(const GameState& s, const Permanent& attacker);

// RAMPAGE N (CR 702.23; Varchild's War-Riders, rampage 1): "whenever this creature becomes blocked, it gets +N/+N until
// end of turn for each creature blocking it beyond the first". Returns N (0 = no rampage). The keyword carries no N in
// the card data; every rampage card in the pool is rampage 1. The combat core applies the pump as blockers are
// declared (Combat.cpp), and ResolveBlock / BestGang resolve a gang with it -- so a gang of 1/1 tokens never kills a
// 3/4 rampager (4 blockers make it 6/7). Inert in every game without blocks (ctrl_block 0: nothing ever blocks).
int RampageOf(const Permanent& attacker);

// ---- COMBAT TEXT the goldfish never needed (the keyword audit, 2026-12-04; logs/control-mode/ctrl-keyword-audit.md) --
// Each reader below is reached only through blocking (ctrl_block != 0), so every goldfish game is byte-identical.
// The projection (OneOnOne / ResolveBlock / BestGang / RulePlan / Threatened) and the real combat (Combat.cpp,
// ApplyCombatCreatureDamage) read the same predicates, so the rule never plans a kill the combat core refuses.
//
// Does damage from `p` destroy the creature it hits? Deathtouch (CreatureHasDeathtouch), Stinkweed Imp's "whenever this
// creature deals combat damage to a creature, destroy that creature" (combat_damage_destroys_creature), Ice-Fang
// Coatl's deathtouch with three other snow permanents (deathtouch_min_other_snow). All three are a destroy, so
// indestructible, regeneration and umbra armor still save the creature.
bool KillsByDamage(const GameState& s, const Permanent& p);
// Indestructible: the keyword (printed or until end of turn) or a lord's grant (Knight Exemplar,
// lord_grants_indestructible). THE live test every destroy and lethal-damage death reads (SpellEffects.h
// PermanentIndestructible), exposed here for callers that do not include SpellEffects.h.
bool IsIndestructible(const GameState& s, const Permanent& p);
// Iroas, God of Victory (iroas_combat_guard): "Prevent all damage that would be dealt to attacking creatures you
// control". Applied to the ACTIVE player's creatures (the attackers of every combat ctrlblock resolves).
bool CombatDamageToItPrevented(const GameState& s, const Permanent& p);
// Will `p` survive a destruction this combat: indestructible, its damage prevented (Iroas), an umbra armor Aura on it
// (CR 702.89a: the Aura is destroyed instead), or a regeneration shield its controller can pay for now (CR 701.19;
// RegenerationFor). The projection treats such a creature as one no block can kill.
bool SurvivesCombatDeath(const GameState& s, const Permanent& p);
// The regeneration shield the active player can buy for `p` (CR 701.19): its own "{cost}: Regenerate this creature"
// (Deathbellow Raider; Golgari Grave-Troll, which also removes a +1/+1 counter) first, else another permanent's
// "{cost}: Regenerate [another] target <subtype>" (Ezuri: another Elf; Krosan Warchief: a Beast). ASSUMPTION (the
// attacker's decision, taken for it): the shield is bought whenever the creature would otherwise die and the mana is
// there; Dimir House Guard's "Sacrifice a creature: Regenerate" is never used (it costs a creature).
struct Regeneration
{
    bool found = false;
    int source = 0;          // card number of the permanent with the ability
    ManaCost cost;
    bool remove_counter = false;
};
Regeneration RegenerationFor(const GameState& s, const Permanent& p);
// E16 (P9): EVERY regeneration `p`'s controller has for it, for EITHER player (no active-player test): its own ability
// and each other permanent's "Regenerate [another] target <subtype>", one entry per distinct (cost, counter) -- two
// sources with the same cost are interchangeable (an identity fold). Read by the duel response menus, which offer each
// as a searched action whose resolution is GrantRegenShield (SpellEffects.h). Never Dimir House Guard's sacrifice cost.
std::vector<Regeneration> RegenerationAbilities(const GameState& s, const Permanent& p);
// The Aura with umbra armor attached to `p` (its card number), or 0.
int UmbraArmorOn(const GameState& s, const Permanent& p);
// LURE (CR 509.1c): "All creatures able to block this creature do so" -- printed (Taunting Elf, `lure`) or granted by
// an attached Aura (Indrik Umbra, `aura_grants_lure`).
bool HasLure(const GameState& s, const Permanent& p);
// Does the declaration obey every lure requirement: each potential blocker able to block a lure attacker blocks one
// of them, except where no legal declaration can obey it (a menace lure attacker fewer than two creatures can block;
// a "can't be blocked by more than one creature" lure attacker that is already blocked).
bool LureObeyed(const GameState& s, const std::vector<int>& atk_idx, const Plan& plan);
// Gorgons (Sisters of Stone Death): the generalised CR 509.1c check -- lure AND the targeted "blocks <attacker> this turn
// if able" requirement (Permanent::must_block_source). LureObeyed is this function (kept for its callers). Every
// declaration route (LegalDeclaration, RulePlan, EnumerateDeclarations, the duel's searched / human defender) obeys it.
bool RequirementsObeyed(const GameState& s, const std::vector<int>& atk_idx, const Plan& plan);
// The attacker index (atk_idx order) blocker `b` is required to block by a targeted requirement, -1 = none / void.
int ForcedAttackerOf(const GameState& s, const std::vector<int>& atk_idx, const Permanent& b);
// Does any potential blocker carry a live targeted requirement against one of these attackers?
bool AnyForcedBlocker(const GameState& s, const std::vector<int>& atk_idx);
// Before the state-based actions of a block step: the replacements that keep a creature dealt lethal (or destroying)
// damage alive -- a regeneration shield (paid; the creature is tapped, its damage removed and it leaves combat, P9/E16;
// a shield already up -- either player's -- is used by the SBA instead, never bought twice), umbra armor (the Aura is
// destroyed, the damage removed). An indestructible creature (printed or a lord's grant) needs none: the SBA reads
// PermanentIndestructible itself, and its damage stays marked.
void SaveFromCombatDeath(GameState& s);

// ---- GANG blocks: k >= 2 blockers on one attacker (design 5.6.1, "Gang blocks"; USER 2026-12-03) ----------------
// The outcome of `attacker` blocked by `blockers` (card numbers, in declaration order), resolved as the combat core
// resolves it (Combat.cpp): a first-strike step when the attacker or any blocker has first / double strike (CR 510.4);
// in each step the attacker divides its damage as AssignAttackerDamage does (kills as many as it can, cheapest lethal
// first counting the damage already dealt, deathtouch 1; the rest on the first blocker it could not finish, else the
// last; with trample the rest to the player) and every live blocker in that step deals its power to the attacker;
// simultaneous; deaths between steps (indestructible never dies; deathtouch damage destroys). An attacker that dies in
// the first step deals and takes nothing more; a blocked attacker whose blockers are all gone deals nothing unless it
// tramples (all to the player). A rampage attacker (RampageOf) resolves with its +N/+N per blocker beyond the first.
struct GangOutcome
{
    bool a_dies = false;
    std::vector<char> b_dies;   // per blocker, declaration order
    int to_player = 0;          // trample damage through
    int dealt_to_a = 0;         // the blockers' damage to the attacker (what a reflector passes on)
    int lifelink = 0;           // the defender's life gained from lifelink blockers
};
GangOutcome ResolveBlock(const GameState& s, const Permanent& attacker, const std::vector<int>& blockers);
// The defender's best gang on one attacker: among `cands` (card numbers of untapped legal blockers of it, in the rule's
// value order), the SMALLEST k in 2..kGangMaxBlockers for which a set kills the attacker with the value of the
// defender's creatures that die <= the attacker's value (the trade yardstick; vs a reflector, the blockers' damage must
// not exceed what the block stops); among those sets, the least value lost, then the smallest total value. Blockers with
// identical combat facts are folded (only their count matters, a sound identity), and at most kGangNodeLimit sets are
// resolved per call (then the best found so far, if any). `gated` = false drops the value gate and the reflector test
// and returns the first killing set: "can the defender kill it at all with a gang" (a monotone upper bound, see
// HoldBackAttacker). found = false when no set qualifies, the attacker is indestructible, or it can't be blocked by more
// than one creature.
struct Gang
{
    bool found = false;
    std::vector<int> nums;   // the blockers, declaration order
    int lost = 0;            // value of the defender's creatures that die
    int total = 0;           // total value of the gang
    int to_player = 0;
};
constexpr int kGangMaxBlockers = 4;
constexpr int kGangNodeLimit = 1024;
Gang BestGang(const GameState& s, const Permanent& attacker, const std::vector<int>& cands, bool gated = true);

// The non-clairvoyant rule (design 5.6; Policy::Rule), on combat facts only, in this order:
//   1. a blocker that kills an attacker and survives blocks the most valuable such attacker (value = power +
//      toughness), the smallest such blocker first;
//   2. a trade (both die) when it is even or better (attacker's value >= blocker's), the smallest blocker first;
//   2b. a GANG block (BestGang): each attacker still unblocked, most valuable first, takes the smallest set of 2 to
//      kGangMaxBlockers remaining blockers that kills it while losing no more value than it is worth (USER
//      2026-12-03: "sometimes multi-blocking to kill something is the best move. Particularly if you have smaller
//      creatures than the opponent."); a menace attacker is gang-blocked here too;
//   3. a blocker that survives the block (a wall) soaks the attacker it stops the most damage of -- a non-trampler
//      loses all of it, a trampler only the blocker's toughness; vs a reflector only when it stops more than the
//      blocker reflects (USER 2026-11-27: "you would rather take 1 than 3");
//   4. only when the damage still coming is lethal: chump blocks, each where it stops the most, until it is not
//      (a menace attacker takes two of the remaining blockers);
//   5. SURVIVE FIRST (SurviveReassign): if the damage coming is STILL lethal, a blocker already given a free kill, a
//      trade or a wall job (or one no open attacker could use before) moves to an unblocked attacker where it stops
//      more, one move at a time, until the damage coming is not lethal. Kept only when it saves the defender.
// Not priced yet (each is disclosed in design 5.6.1): the per-gauntlet-deck body value (a liability vs Hinata /
// Stuffy / Creature Giving), the Q8 trouble value of an attacker, Screaming Nemesis's life-gain lockout, gangs of more
// than kGangMaxBlockers, and instant-speed tricks. The clairvoyant scored choice sees all of them.
Plan RulePlan(const GameState& s, const std::vector<int>& atk_idx);
// s11fix-sb item B (Blocking.cpp; MTG_DUEL_RULE_BLOCK_REACH, DEFAULT ON): the attacker's castable face burn after combat,
// which the in-search notional defender adds to the on-board damage in RulePlan's lethal tests (0 outside a duel side's
// searched state, or for a non-active attacker).
int AttackerBurnReach(const GameState& s, const std::vector<int>& atk_idx);
// RulePlan's step 5 (duel X-3b triage game 17, 2026-12-26): a defender facing lethal never keeps a free kill that leaves
// it dead when the same blocker could stop the killing attacker instead. Without it the rule took a 2/2 lord's free kill
// of a 1/1 and let a 5/6 prowess attacker through for exactly lethal, so Midrange Burn's search scored an all-in burn
// line as a this-turn kill the real defender (chump the 5/6, survive at 4) never allows. Greedy: each pass takes the
// single move (a defender blocker onto an UNBLOCKED attacker it may legally block; from a lure attacker or out of a
// menace pair never) that lowers the damage coming the most, until it is below the defender's life; if no sequence of
// moves gets there, `plan` is left exactly as it was. Public for the memoisation reference (test_ctrl_block.cpp).
void SurviveReassign(const GameState& s, const std::vector<int>& atk_idx, Plan& plan);
// The combat damage that reaches the defending player under `plan` (SurviveReassign's / RulePlan step 4's `incoming`
// term): an unblocked attacker its UnblockedDamage, a single block OneOnOne's to_player, several blockers the trample
// excess over their lethal damage (rampage counted). An ESTIMATE on combat facts only (no tricks, no damage prevention
// beyond what those readers see): a caller may ORDER declarations by it (SearchBlocks' survival stage), never decide.
int IncomingDamage(const GameState& s, const std::vector<int>& atk_idx, const Plan& plan);

// Every DISTINCT legal declaration for this combat, for the driver's clairvoyant sweep (a `block:R:i` pin); the rule
// (RulePlan) never enumerates. Two symmetries are folded, each a sound identity: INTERCHANGEABLE BLOCKERS (same name,
// P/T, damage, counters, keywords, evasion, combat power and toughness, first / double strike, deathtouch, lifelink,
// token-ness, nothing attached, and the same attackers they can block) are a class and only their COUNT per attacker
// matters; INTERCHANGEABLE ATTACKERS (the same facts, plus the same blockers able to block them, and not a reflector
// unless both are) are a class too, and a declaration that only swaps their blockers is the same declaration.
// Order: no block first, then by the number of blocking creatures (ascending), each blocker class's members given
// out in battlefield order (none first, then attackers in atk_idx order). At most `cap` are returned. `total` (if set)
// receives the number of distinct declarations, counted up to kEnumerateCountLimit and within kEnumerateNodeLimit
// recursion nodes; `capped` (if set) is true when either limit bound (then `total` is a lower bound and the returned
// list is still the fewest-blocker declarations found).
std::vector<Plan> EnumerateDeclarations(const GameState& s, const std::vector<int>& atk_idx, int cap, int* total,
                                        bool* capped = nullptr);
constexpr int kEnumerateCap = 64;
// S8 (set8 Merfolk__Stompy__01 seq 54): the finite-budget block search's ADMISSION POOL. SearchBlocks enumerates up to
// this many declarations (fewest blockers first), stages them (the ones the defender survives by IncomingDamage first)
// and scores the first kEnumerateCap of that order. A PRICE on enumeration, never read at an unlimited budget (there
// every declaration is enumerated and scored).
constexpr int kEnumerateStagePool = 4096;
constexpr int kEnumerateCountLimit = 1000000;
constexpr long long kEnumerateNodeLimit = 4000000;
// The index in `cands` (an EnumerateDeclarations list for the same combat) of the declaration equivalent to `plan`
// under the folds above, or -1.
int MatchDeclaration(const GameState& s, const std::vector<int>& atk_idx, const std::vector<Plan>& cands,
                     const Plan& plan);
// "blocker>attacker" pairs by name, for the log.
std::vector<std::string> DescribePlan(const GameState& s, const std::vector<int>& atk_idx, const Plan& plan);

// The attacker's side of a team hold-back decision: which creatures the provider would attack with if the hold-back
// did not exist (AttackWith with HoldSuppress active), and which always attack (attack-trigger value). Both are
// provider facts, so the provider supplies them (DecisionProvider::AttackWith).
struct AttackOracle
{
    std::function<bool(const Permanent&)> would_attack;
    std::function<bool(const Permanent&)> always_attacks;
};
// While alive on this thread, DecisionProvider::AttackWith skips the hold-back (the oracle's "would attack" and the
// real game's natural declaration read through it).
struct HoldSuppress
{
    HoldSuppress();
    ~HoldSuppress();
    HoldSuppress(const HoldSuppress&) = delete;
    HoldSuppress& operator=(const HoldSuppress&) = delete;
};
bool HoldSuppressed();

// THREATENED (Q3 of the USER defaults 2026-12-04: "Hold back only what the rule's actual first combat would kill"):
// RuleKills = the attackers (card numbers) that the defender's ONE RulePlan declaration against the attack `atk_idx`
// (battlefield indices, every attacker of the projected attack, forced ones included: they draw blockers too) kills.
// A blocker is spent once, so k blockers threaten at most the attackers the rule actually assigns them to (the old
// per-attacker test asked each attacker against ALL legal blockers: Stuffy 35 of 73 threatened-but-attacking
// attackers were then never blocked). Counted: a single blocker that kills the attacker and survives (step 1); a gang
// the rule declares (step 2b, its value gate deciding lossy gangs -- Q2 is settled by this, "a gang counts iff the
// rule's own block plan would declare it"); a lure attacker's forced blockers that kill it; a multi-blocker chump that
// kills (step 4, menace). NOT counted: a single block where both die (an even-or-better trade is not dying "for
// nothing", the hold-back's rule since 5.6.1 step 4, unchanged by Q3). Reads the board as it is (the team decision
// applies the attack triggers first).
std::vector<int> RuleKills(const GameState& s, const std::vector<int>& atk_idx);
// Threatened: RuleKills for `attacker` attacking alone (a reference into s.battlefield).
bool Threatened(const GameState& s, const Permanent& attacker);

// The clock projection of "every candidate attacks now, every survivor keeps attacking" (design 5.6.1, Step 4
// revised), against the defender's own rule. Per projected combat t: what got through, the defender's life after it,
// attackers sent and lost. kill = the first combat (0 = this one) that leaves the defender at <= 0, else -1.
struct ClockProjection
{
    int kill = -1;
    std::vector<int> through, life, sent, lost;
    bool light = true;      // every combat before the kill (or every projected one) lost <= 1 in 3 of those sent
};
constexpr int kClockHorizon = 4;
// `attackers` = card numbers of the candidates attacking now (`me`'s creatures); `s` is the pre-declaration board.
ClockProjection ProjectAttack(const GameState& s, int me, const std::vector<int>& attackers);

// Q10 (b), step 4 revised (USER 2026-12-02): should the gauntlet deck HOLD BACK this eligible attacker? A TEAM
// decision, cached per board: nothing is held unless the rule's declaration against the whole attack kills some
// candidate (RuleKills, with the candidates' attack-trigger self-pumps applied); then everything attacks if the clock
// projection kills within MTG_CTRL_CLOCK_SWINGS attacking turns (default 3, Q6), or within kClockHorizon combats with
// light attrition; otherwise the killed candidates stay home (to a fixpoint: the rule re-declared against the smaller
// attack may kill more) and the rest attack. False when blocking is off, attack-all is set, the defender never blocks, or the attacker always
// attacks. `ctrl_attack: hold_old` (kAttackOld) runs the superseded 2:1 rule instead (HoldBackAttackerOld).
bool HoldBackAttacker(const GameState& s, const Permanent& attacker, const AttackOracle& oracle);
// The superseded rule (measurement arm only): held when a legal killer exists, unless the threatened attackers
// outnumber those killers two to one or what gets through is lethal.
bool HoldBackAttackerOld(const GameState& s, const Permanent& attacker);
// The team's held set (card numbers) for `me` on this board (the cached decision HoldBackAttacker reads).
std::vector<int> TeamHeld(const GameState& s, int me, const AttackOracle& oracle);
// The same team decision for an EXPLICIT candidate list (battlefield indices of `me`'s creatures that would attack;
// `forced` = card numbers among them that always attack, never held), uncached. Empty when the list is empty or blocking
// is off on `s`. The duel lookahead's model of the OTHER side's attack reads it (DuelChannel.cpp
// LookaheadOpponentCombatImpl, MTG_DUEL_LA_OPP_HOLDBACK): the mirrored scratch state there has no provider and its
// projections no definitions, so the candidates are given, not asked of an oracle.
std::vector<int> TeamHeldAmong(const GameState& s, int me, const std::vector<int>& cand_idx,
                               const std::vector<int>& forced);

// ---- THE ATTACKER'S OWN ANSWER TO BLOCKS (duel; USER 2026-12-24) ------------------------------------------------------
// USER: "With the combo active we should be attacking with at least Parallax Wave every turn." / "there is no
// disadvantage to attacking with Parallax Wave unless there is an untargetable creature that can attack or block or some
// other way we get punished." After blockers are declared the ACTIVE player gets priority first (CR 509.6 / 117.3b), so
// the attacker's own "remove a fade counter: exile target creature" sources (CardParams::fade_exile_target_creature --
// Parallax Wave; card-driven, no {T}, no mana, so usable while the source is tapped and attacking) may exile blockers.
// The attacker stays blocked (CR 509.1h / 506.4: no damage unless it tramples, then all of it to the player) but
// survives. A blocker the source cannot TARGET (hexproof against the attacker, shroud: FadeExileTargetLegal, CR
// 702.11b / 702.18a) is no use to it, which is the USER's counterexample (an aura deck's hexproof creature).
// Generalising to other "activated: exile / destroy target creature" permanents needs their mana and {T} costs priced at
// this point (a tap ability of an attacking creature is unusable, a mana cost competes with main 2): not done, stated.
//
// Applied ONLY on a duel side's state (GameState::duel_hex_search, duel::PrepareDuelState): goldfish and control-mode
// games are untouched. Three consumers share the policy below:
//   * the REAL game: the duel driver's searched after-blockers option for the active side (DuelRunner.cpp
//     ActiveAfterBlockersPut, menu opresp::ActiveBlockExiles) -- every exile subset it does not prune, beside "pass";
//   * RuleKills (hence HoldBackAttacker / TeamHeld): an attacker the rule's declaration would kill is NOT threatened
//     when the attacker's sources can exile enough of its (targetable) blockers to save it;
//   * the attacker's LOOKAHEAD combat (TurnSolver SimulateCombat, inside AttackerAnswerModelScope): after the blocks,
//     the exiles AttackerBlockAnswer picks are applied -- the combat's standing model of our own answer, as
//     DuelDefenderModel models the defender's Wave (search and rollout only; the real game asks the searched window).
struct OwnExile
{
    int source = 0;   // the paying fade-exile source (card number)
    int target = 0;   // the exiled blocker (card number)
};
struct BlockAnswer
{
    std::vector<OwnExile> exiles;
    std::vector<int> saved;   // the attackers (card numbers) the exiles keep alive
};
// The fade counters `me` can spend now on its fade-exile sources (0 = none, or not a duel side's state).
int OwnFadeExileCapacity(const GameState& s, int me);
// The policy: attackers most valuable first; for each one the declaration `plan` (aligned with atk_idx) kills, the
// fewest of its targetable blockers whose exile lets it survive (ties: the most valuable blockers), while counters
// last. `only` (card numbers) restricts the attackers it tries to save (RuleKills passes its killed set); nullptr =
// every attacker that dies in the declared combat. Each exile is paid by the source with the most counters left.
BlockAnswer AttackerBlockAnswer(const GameState& s, const std::vector<int>& atk_idx, const Plan& plan,
                                const std::vector<int>* only = nullptr);
// While alive on this thread, ResolveCombatDamage applies AttackerBlockAnswer after the blocks on a duel side's state
// (TurnSolver's SimulateCombat opens it; the executor's real combat never does).
struct AttackerAnswerModelScope
{
    AttackerAnswerModelScope();
    ~AttackerAnswerModelScope();
    AttackerAnswerModelScope(const AttackerAnswerModelScope&) = delete;
    AttackerAnswerModelScope& operator=(const AttackerAnswerModelScope&) = delete;
};
bool AttackerAnswerModelled();
// Gorgons (Sisters of Stone Death; implementer i4): THE SAME STANDING MODEL for Sisters' "{B}{G}: Exile target creature
// blocking or blocked by Sisters" on the ATTACKER's side -- a FIXED lookahead policy (the parent ruling 2026-12-24's
// combat exemption; the real game's answer is the searched after-blockers window, opresp::ActiveCombatPartnerExiles):
// for each attacking Sisters of `me` (most valuable first), every live blocker of it that it can target, most valuable
// first, while the accumulated {B}{G}s stay payable from the active player's untapped mana (AvailableManaPool). A duel
// side's state on its own turn only (duel_hex_search, me == active); empty elsewhere. `source` = the paying Sisters.
// DISCLOSED: it ignores main-2 mana competition. RuleKills reads it too: a killed Sisters whose every blocker the policy
// exiles is not threatened.
std::vector<OwnExile> SistersBlockAnswer(const GameState& s, const std::vector<int>& atk_idx, const Plan& plan);
// ---- THE LOOP AS THE ATTACKER'S ANSWER (EE fix F4, ee-census-losses D3; MTG_EE_ANSWER_LOOP, heurarm EE_ANSWER_LOOP,
// DEFAULT ON) --------------------------------------------------------------------------------------------------------
// Root cause of D3 (Stompy__EE__09 r6, MTG_DUEL_LA_TRACE): in every Opalescence line the lookahead attacked with the
// animated Wave (the standing attack exemption), the defender blocked, and AttackerBlockAnswer -- which knows nothing
// of the Wave + Opalescence loop -- spent the Wave's LAST counters (2 -> 0) exiling the blockers. The Wave then faded at
// our next upkeep, everything linked to it came back, and the line died on the opponent's next turn, so Opalescence
// scored no-win on the samples where the Grove (a non-creature Wave, no attack) survived. Two parts, in lockstep:
//   * the REAL game (opresp::ActiveBlockExiles): while the loop is legal, the loop itself (PerformWaveOpalSweep: every
//     targetable opposing creature exiled for good, the Wave and its enablers back as new objects with fresh counters)
//     is one more searched option of the after-blockers window, first in the menu. A MENU ADDITION (completeness):
//     nothing is removed, pass stays the driver's.
//   * the LOOKAHEAD model (Combat.cpp AttackerAnswerModel): when the fixed answer would leave a legal loop illegal, the
//     loop is the answer instead (it saves every blocked attacker the single exiles would, keeps the lock and refreshes
//     the counters). Otherwise the single exiles stand (they keep the Wave in combat).
// Both skip the loop when it would blink an UNBLOCKED attacker (the looping Wave or a Grove enabler): the returned
// object keeps its card number, and the driver's damage step re-finds attackers by number, so it would deal damage it
// cannot (CR 506.4). A blocked one deals none either way (its row keeps the departed blockers).
bool AnswerLoopOn();
// Is `me`'s Parallax Wave + Opalescence loop legal now (PerformWaveOpalSweep's own test: an Opalescence, a Wave that is
// a creature and can target itself once its shroud-grant enablers are exiled, counters >= enablers + 1)?
bool OwnWaveLoopLegal(const GameState& s, int me);
// Would the loop blink an attacker that is unblocked (rows aligned with atk_idx)? A fade-exile source or a shroud-grant
// enabler among the unblocked attackers (an over-approximation when two Waves are out: only one loops).
bool LoopWouldBlinkUnblockedAttacker(const GameState& s, const std::vector<int>& atk_idx,
                                     const std::vector<std::vector<int>>& rows);

// The REAL game's attack declaration under ctrl_block (AIEngine::DeclareAttackers): the candidate list is the natural
// declaration (`natural_idx`, the hold-back suppressed) plus anything the provider declared beyond it, in battlefield
// order; `declared_idx` is what the provider declared. An `attack:R:M` pin of round R's first real-game declaration
// replaces it by "the candidates minus mask M". Logs the `[ctrl-inject]` phase "attack" line. Returns the declaration
// (battlefield indices). Inert (returns declared_idx) outside the installed real game.
std::vector<int> RealGameAttackDeclaration(const GameState& s, const std::vector<int>& natural_idx,
                                           const std::vector<int>& declared_idx);

// Unit tests: force the declaration of every following combat on this thread (nullptr = back to the policy).
void ForcePlanForTest(const Plan* p);
// DUEL (WP10a, the after-blockers window's scorer): force a declaration that was ALREADY MADE on this combat, so it is
// not re-checked for legality (a blocker that left since stays declared: its attacker remains blocked, CR 509.1h /
// 506.4) and its declare-blockers triggers (rampage) are not fired again. nullptr = back to the policy.
void ForceDeclaredPlan(const Plan* p);
bool ForcedPlanDeclared();

// DUEL (docs/design/duel-s1-plan.md 3.5): the defender's SEARCHED declaration in a duel's REAL state. The duel driver
// registers `real` (the attacking side's authoritative state, on that side's thread) and a hook; GameEngine's real
// combat opens a DuelForceScope just before ResolveCombatDamage, which asks the hook for the declaration and forces it
// for that one call. Inert (one thread-local pointer compare) unless a duel registered this exact state object: a
// search or rollout copy, a mulligan trial and every goldfish / control game never match.
using DuelBlockHook = Plan (*)(const GameState& s, const std::vector<int>& atk_idx, int exalted_bonus, int declared_n,
                               void* ctx);
void SetDuelBlockHook(const GameState* real, DuelBlockHook hook, void* ctx);
struct DuelForceScope
{
    DuelForceScope(const GameState& s, const std::vector<int>& atk_idx, int exalted_bonus, int declared_n);
    ~DuelForceScope();
    DuelForceScope(const DuelForceScope&) = delete;
    DuelForceScope& operator=(const DuelForceScope&) = delete;
    Plan plan;
    bool on = false;
    const Plan* prev = nullptr;
};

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
