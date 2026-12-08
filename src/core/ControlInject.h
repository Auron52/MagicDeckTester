#pragma once
// CONTROL-EFFECT INJECTION (docs/design/control-inject-harness.md is the interface spec; the design is
// docs/design/control-scoring-mode.md sections 4, 7 and 8). DEFAULT OFF: inert unless a --batch job carries
// "ctrl_inject" (a schedule of effects) or "ctrl_record": true (instrumentation only). With neither, no hook below
// is reached and play is byte-identical.
//
// It disrupts the GOLDFISHING deck as if an opponent's control spell had resolved: a schedule of effects, each
// "<kind>:<rounds>[:<field>...]", ';'-separated. Rounds are the engine's ROUNDS (GameState::turn_number). The
// goldfisher's search is never told in advance; after an effect changes anything, the real game drops its
// committed line and re-searches. Only the REAL game is disrupted, never a mulligan / bottoming trial or a
// rollout on the shared engine (AIEngine::InRolloutForCtrlInject).
//
// Timing (all from the control player's side, who is on the play: its turn of round t precedes the goldfisher's):
//   * board / hand / life / skip / tax effects of round t apply at the START of the goldfisher's turn of round t,
//     after the round counter advances and before its untap step (a sorcery on the control player's turn t);
//     exile_until returns happen at that point too, before that round's new effects;
//   * `tap` applies after the goldfisher's untap step, before its upkeep (Rishadan Port at upkeep);
//   * counters apply as the goldfisher's spell is about to resolve, any time during round t;
//   * a board effect with `at=combat` (or `at=start+combat`) applies (again) at the goldfisher's beginning of combat,
//     before attackers are declared, in every goldfisher turn of its rounds (OnBeginCombat);
//   * `zero_toughness` is a continuous lock (Enchanted Evening + Opalescence): while it is in force, every matching
//     goldfisher permanent dies to the toughness SBA the moment it enters (GameState::ctrl_zt, read by
//     TypeStaticsSbaCheckpoint in both worlds, like the tax);
//   * `wave` is a Parallax Wave with its own fade-counter budget, spent by a named policy at the start of each
//     goldfisher turn and at its beginning of combat; the exiled cards return when the Wave leaves;
//   * `exile:...:creature:loop` is the Wave + Opalescence loop: every legal Wave target, for good; with `via=wave` it
//     runs only while the spec's own earlier Wave is alive with a counter to start it (and that Wave stops fading).
// Grammar, every kind's exact semantics and the output formats: docs/design/control-inject-harness.md.
#include <cstdint>
#include <string>
#include <vector>

struct GameState;
struct StackEntry;

namespace ctrlinject
{
enum class Kind : std::uint8_t
{
    Skip,           // the goldfisher takes no turn (an opponent's extra turn / a lock)
    Destroy,        // destroy permanent(s)
    Exile,          // exile permanent(s) for good
    ExileUntil,     // exile permanent(s); they return at the start of round `ret` as new objects
    Bounce,         // return permanent(s) to their owner's hand
    Tap,            // tap permanent(s) after the untap step (a land tapped down)
    Discard,        // discard hand card(s)
    Tax,            // the goldfisher's spells cost `amount` more (generic)
    Life,           // the passive opponent (the control deck) gains `amount` life
    Counter,        // hard counter: the spell goes to its owner's graveyard
    CounterToHand,  // Remand: to its owner's hand
    CounterToTop,   // Memory Lapse: on top of its owner's library
    ZeroToughness,  // Enchanted Evening + Opalescence: matching permanents are 0/0 creatures and die as they enter
    Wave,           // Parallax Wave: fade counters, exile target creature per counter, all return when it leaves
    Body,           // a creature of OURS (the passive opponent's) from round `from` to `to`: a blocker (design 5.6.1)
    Block,          // block:R:i -- the defender declares candidate i (ctrlblock::EnumerateDeclarations) at round R's
                    // first combat: the driver's clairvoyant block sweep (design 5.6.1 step 3). Needs ctrl_block.
    Attack,         // attack:R:M -- the gauntlet attacks with its candidate list minus hold-mask M at round R's first
                    // real-game declaration: the driver's clairvoyant ATTACK sweep (design 5.6.1, Step 4 revised).
    Perm,           // perm:R-R2:MV[:hexproof][:grove]:id=N:name=X -- a NON-creature enchantment of OURS (the passive
                    // opponent's) from round R to R2: a target for the goldfisher's artifact / enchantment removal
                    // (control-mode v5 Q5; harness doc section 13). Removing it cuts every effect whose `src=` needs it.
};

// How a `wave` spends its fade counters at an application point (USER 11-28: "the decision to exile or not is not
// completely obvious"; a set of policies, scored clairvoyantly by the driver, not a hard-coded rule). Every policy
// exiles ONE creature at a time and re-ranks against the board that is left, by the combat damage the exile prevents
// THIS turn (its own damage, plus what it gives the others: a haste granter's or a lord's) -- harness doc section 12.
// The HOLDING policies (Reserve1, Reserve2, Biggest) follow the USER's 11-29 rule: they skip a vanilla 1/1 token, and
// they spend past their hold only while the board in front of them is lethal.
enum class WavePolicy : std::uint8_t
{
    Greedy,     // exile every creature whose exile prevents damage, best first, while counters remain
    Reserve1,   // the same, never spending the last counter (the Wave lives one upkeep longer) except to stop lethal
    Reserve2,   // never spending the last two, except to stop lethal
    Biggest,    // at most one exile per application point (the best), except to stop lethal
};

// Which objects are candidates. Permanents: the goldfisher's, in battlefield order. Hand: its non-staged hand
// cards, in hand order. Spells: the goldfisher's spells reaching resolution that round, in resolution order.
enum class Class : std::uint8_t { Perm, Land, Creature, Nonland, Artifact, Enchantment, Noncreature, Card };

// How a candidate is chosen. Index = the i-th candidate (0-based); an index at or past the candidate count is a
// no-op logged applied=0, so a sweep over i = 0..count-1 is exact (the clairvoyant target choice).
enum class Sel : std::uint8_t { Index, Big, MvAtLeast, Name, All };

enum class TaxClass : std::uint8_t { All, Noncreature, Creature };

struct Effect
{
    Kind        kind      = Kind::Skip;
    int         from      = 0;   // first round (inclusive)
    int         to        = 0;   // last round (inclusive); == from for a single round
    Class       cls       = Class::Perm;
    Sel         sel       = Sel::Index;
    int         index     = 0;
    int         mv        = 0;
    std::string name;
    int         amount    = 0;   // tax {n} / life L
    int         ret       = 0;   // exile_until: the return round
    TaxClass    tax_class = TaxClass::All;
    bool        at_start  = true;    // board kinds: apply at the start of the goldfisher's turn (the default)
    bool        at_combat = false;   // board kinds: apply at the goldfisher's beginning of combat (`at=combat`)
    int         mv_max    = -1;      // zero_toughness: only permanents of mana value <= mv_max (-1 = any)
    int         counters  = 5;       // wave: fade counters on entering (-1 = unbounded: the Opalescence loop)
    WavePolicy  policy    = WavePolicy::Greedy;   // wave
    bool        loop      = false;   // exile `loop` selector: the Wave + Opalescence loop -- every creature that is a
                                     // LEGAL Wave target (shroud, opponent hexproof, protection from everything)
    bool        via_wave  = false;   // exile `loop:via=wave`: the loop runs through the spec's own earlier `wave`
    int         body_power = 0;          // body: power / toughness
    int         body_tough = 0;
    std::vector<int> body_kws;           // body: Keyword values (core/Card.h) it has
    // OUR PERMANENTS AS OBJECTS (control-mode v5 Q5; harness doc section 13).
    int         id        = 0;   // perm / body: the control game's card number of the permanent it stands for (0 = none)
    int         perm_mv   = 0;   // perm: its mana value
    bool        hexproof  = false;   // perm / body: shroud from a Sterling Grove of ours -- in force only while a `grove`
                                     // permanent of ours is on the battlefield (re-synced at every hook point)
    bool        grove     = false;   // perm / body: this permanent IS the Sterling Grove (grants that shroud)
    // src=a,b|c: the permanents this effect needs. '|' separates REQUIRED groups, ',' alternatives within a group (two
    // Opalescences: either keeps the loop). A group none of whose ids the goldfisher has removed always holds (so a
    // schedule whose `perm`/`body` parts were dropped behaves as before); a group with a removed id holds only while
    // another of its ids is on the battlefield.
    std::vector<std::vector<int>> src;
    std::string text;            // the effect as written, echoed in every log line
};

using Spec = std::vector<Effect>;

// Parse a ctrl_inject string. Throws std::runtime_error naming the bad effect. Empty -> empty spec.
Spec Parse(const std::string& s);
const char* KindName(Kind k);

// ---- per game (the batch worker thread; thread_local state) ------------------------------------------------
// Installed by the batch worker just before RunGame, cleared after FinishGame. `record` = ctrl_record.
void Install(const Spec& spec, bool record, const char* job, int gi, const GameState& state);
void Clear();
bool Armed();   // this game carries effects or recording

struct RoundStart { bool changed = false; bool skip = false; };
// The start of a new round's goldfisher turn (not an extra / free turn), before the untap step.
RoundStart OnRoundStart(GameState& state);
// After the goldfisher's untap step, before its upkeep: `tap` effects. Returns true if anything changed.
bool OnAfterUntap(GameState& state);
// The goldfisher's beginning of combat, before attackers are declared (every goldfisher turn of the round): the
// `at=combat` board effects and every live `wave`. Returns true if anything changed.
bool OnBeginCombat(GameState& state);
// A goldfisher permanent died to the `zero_toughness` lock (SpellEffects.h CtrlZeroToughnessSweep). Recorded only
// for the installed REAL game (any copy -- a search or rollout state -- is ignored); logged at the end of the turn.
void NoteZeroToughnessDeath(const GameState& state, const std::string& name);
// A stack entry is about to resolve (GameEngine::ResolveStack). Returns true if it was countered: the entry has
// been moved to its destination and must not resolve.
bool OnSpellResolving(GameState& state, const StackEntry& entry);
// Move a COUNTERED spell (an entry already off the stack) where the counter puts it, as OnSpellResolving does: a copy
// ceases to exist; a flashback cast is exiled (CR 702.34a); otherwise its printed card goes to its owner's graveyard
// (with a shuffle-in replacement and the graveyard-entry triggers), hand, or library top. dest: 0 graveyard, 1 hand,
// 2 library top. Returns the destination's description. Shared with the duel's after-cast window (WP10a).
std::string MoveCounteredSpell(GameState& state, const StackEntry& entry, int dest);
// The end of a goldfisher turn (after the opponent's turn that follows it). `skipped` = the turn was skipped.
void OnTurnEnd(const GameState& state, bool skipped);
// One passive-opponent turn just ran (GameEngine's opponent_turn, the regular one and any opponent extra turn,
// skipped rounds included). `life_before` / `lost_before` are the opponent's life and OpponentHasLost() as it
// began. Record only (ctrl_record's `opp_turn_life` / `kill_on_opp_turn`): what the opponent's OWN turns did to the
// race -- its lands' life payments and gains, our triggers on its turn (Mogis, Tainted Remedy, Burgeoning), a kill
// there -- which the analytic skip check must not mistake for a search difference (harness doc section 6).
void OnOpponentTurn(const GameState& state, int life_before, bool lost_before);
// What OnOpponentTurn has recorded for the installed game (unit tests): the opponent's net life change during its
// own turn(s) of `round`, and whether it lost during one of them.
int  OppTurnLife(int round);
bool KillOnOppTurn();
// Is a benefit still to come that the goldfisher's search cannot see (an exiled card due back, a tax due to
// end)? While it is, the executor must not end the game on the search's proven_no_win.
bool BenefitPending(const GameState& state);
// BLOCKING (design 5.6.1 step 3). IsRealGame: `state` is the installed real game (never a search / rollout copy,
// never a tap speculation). BlockPin: the `block:R:i` candidate index for this round's FIRST combat of the real game,
// consumed on read (-1 = none). LogBlocks: the real game's `[ctrl-inject]` line for a declaration (phase "block":
// count = candidates the driver can pin, total = all legal declarations, chosen = the declared one's index or -1,
// pin = the pin read or -1, plan = "blocker>attacker" pairs, multi = attackers blocked by two or more, -1 = not given).
// BlockEnumerate: the job asked for the candidate list at every real-game declaration (`"ctrl_block_enum": true`,
// set by scripts/control_block_sweep.py; SetBlockEnumerate after Install, which resets it to false). Never read by
// play: enumeration is pure, so a job with and without it plays the same game. `capped`: the enumeration's limit
// bound (count and total are then lower bounds; -1 = not enumerated).
bool IsRealGame(const GameState& state);
int  BlockPin(const GameState& state);
void SetBlockEnumerate(bool on);
bool BlockEnumerate();
void LogBlocks(const GameState& state, int count, int total, int chosen, int pin, const std::vector<std::string>& plan,
               int capped = -1, int pumped = -1, int pump_differs = -1, int multi = -1);
// ATTACK (design 5.6.1, Step 4 revised). AttackPin: the `attack:R:M` hold mask for this round's FIRST real-game
// declaration, consumed on read (-1 = none). LogAttack: the real game's `[ctrl-inject]` phase "attack" line
// (cands = "number|name|threatened" per candidate in battlefield order; masks as bit i = candidate i held).
int  AttackPin(const GameState& state);
void LogAttack(const GameState& state, const std::vector<std::string>& cands, long long rule_mask, long long threat_mask,
               int pin, const std::vector<std::string>& declared);
// PUMP CENSUS (USER-accepted order, design 5.6.1 default (2)): the real game's board after the declare-attackers
// triggers and BEFORE the instant-speed combat pumps; DeclareBlocks compares the rule's declaration on it with the
// one on the pumped board. SnapshotPrePump: no-op outside the installed real game. TakePrePump: the snapshot for this
// turn, moved out (empty if none).
void SnapshotPrePump(const GameState& state);
bool TakePrePump(const GameState& state, GameState& out);
// The game is over: finalize unmatched counters and print the per-game record (ctrl_record).
void FinishGame(const GameState& state, int win_turn);

// DUEL CHANNEL (docs/design/duel-s1-plan.md 3.4): one of the board appliers above, applied to the ACTIVE player's own
// permanents (by card number) as the other player's effect -- the owner-side half of a two-way duel channel. Not tied
// to an installed spec: callable on any state, and reached only by the duel driver. Returns how many of `numbers`
// the operation moved or changed (a destroyed indestructible permanent, or one already gone, does not count).
// Sacrifice (R2-17): the owner sacrifices them (annihilator, an edict): to the graveyard whatever indestructible or umbra
// armor says, its own sacrifice and dies watchers fire. Dies (R2-17): a state-based death (CR 704.5f, toughness 0 or
// less -- a -X/-X, the Enchanted Evening + Opalescence lock): put into the graveyard, again not a destroy.
enum class OwnerOp : std::uint8_t { Destroy, Exile, Bounce, Tap, Sacrifice, Dies };
int ApplyOwnerOp(GameState& state, OwnerOp op, const std::vector<int>& numbers);
}  // namespace ctrlinject
