#pragma once
// DUEL CHANNEL (docs/design/duel-s1-plan.md sections 3.2-3.6): the mirrored duel's two-way link between two
// authoritative GameStates. Each side is player 0 in its own state; the other side appears there as controller-1
// PROJECTIONS (its public permanents) and player 1's life. After a side's turn, what it did to that foreign part is
// read back as MESSAGES and applied in the owner's state. Every function here is a pure function of the states it is
// handed: the duel driver calls each one on the thread that owns the state it mutates.
//
// Reached only by the duel driver (a batch job with a "duel" block) and the unit tests: goldfish and control games
// never call in here.
#include "../ai/Blocking.h"
#include "../core/GameState.h"
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

struct CardDefinition;

namespace duel
{
// A projection's card number = kProjBase + the owner's card number. Deck cards are 1..~75, tokens 1000+, pool
// opponent cards 100000+, scheduled spawns 500000+, legacy opponent lands 600000+: no collision, exact inverse.
constexpr int kProjBase = 700000;
inline bool IsProjection(int number) { return number >= kProjBase; }
static_assert(kProjBase == GameState::kDuelProjectionBase, "the duel projection base lives in GameState.h too");
inline int OwnerNumber(int proj_number) { return proj_number - kProjBase; }

// One public permanent of a side, already baked into the Card it projects as (see Snapshot).
struct PubPerm
{
    Permanent perm;   // controller / owner 1, projection number, baked characteristics
};
// A side's public state as the OTHER side sees it.
struct PublicView
{
    int life = 20;
    int poison = 0;
    std::vector<PubPerm> perms;
};

// What a side was given in its last projection (the baseline Diff compares against).
struct Given
{
    int life = 20;
    int poison = 0;
    std::vector<std::pair<int, bool>> perms;   // (projection number, tapped)
};

// What a side's effects may do to the other across the channel (spec arm A = Damage: life only).
enum class Channel : std::uint8_t { Full, Damage };
// How a side declares blocks when it DEFENDS.
enum class Blocks : std::uint8_t { Searched, Rule, None };

enum class MsgKind : std::uint8_t { Life, Poison, Destroy, Exile, Bounce, Tap };
struct Msg
{
    MsgKind kind = MsgKind::Life;
    int number = 0;   // the OWNER's card number (Destroy / Exile / Bounce / Tap)
    int amount = 0;   // Life: signed delta; Poison: counters added
    std::string name; // for the log
};
const char* MsgKindName(MsgKind k);

// The owner's public state, from its own state `s` (player 0 = the owner). Nonland permanents are baked into
// vanilla objects (name "<name> (opp)", no definition, so no abilities: those run in the owner's state) with the
// owner's effective P/T, types, colours, mana value and combat keywords. Lands keep their real card (landwalk, land
// targets), as the passive opponent's lands always have.
PublicView Snapshot(const GameState& s);

// Write `v` into `s` as the foreign side (player 1): every controller-1 permanent and every projection card left in
// player 1's zones or in exile is removed first, then `v`'s permanents are added (no enter triggers: they were
// already there) and player 1's life and poison are set. Returns the baseline for Diff.
Given Project(GameState& s, const PublicView& v);

// What the active side (player 0 of `s`) did to the foreign part of its state since `g`, as messages for the owner.
// `notes` receives one line per change the channel cannot carry yet (control change, a gifted permanent).
std::vector<Msg> Diff(const GameState& s, const Given& g, Channel ch, std::vector<std::string>* notes = nullptr);

// Apply the other side's messages in the owner's state `s` (player 0 = the owner). Returns true if anything changed.
bool Apply(GameState& s, const std::vector<Msg>& msgs, std::vector<std::string>* log = nullptr);

// The defender's race leaf on a combat result (docs/design/duel-s1-plan.md 3.6). `s` is the ATTACKER's state after
// combat; the defender is player 1 there. Larger is better for the defender. Both clocks are CHUMP-AWARE: each
// turn the defending side of a race puts one creature in front of the biggest attacker it can block, so a creature
// kept back is priced as a future chump (a plain power race made every chump look free).
struct LeafScore
{
    int tier = 0;            // 0 dead, 1 losing the race, 2 winning it
    int clock = 0;           // winning: -(my turns to kill); losing: their turns to kill me
    int clock2 = 0;          // winning: their turns to kill me; losing: -(my turns to kill)
    long long board = 0;     // (power + toughness) of my creatures - theirs
    long long life = 0;      // my life - theirs (the clocks already price life; a tied race keeps the board first)
    bool operator<(const LeafScore& o) const
    {
        if (tier != o.tier) { return tier < o.tier; }
        if (clock != o.clock) { return clock < o.clock; }
        if (clock2 != o.clock2) { return clock2 < o.clock2; }
        if (board != o.board) { return board < o.board; }
        return life < o.life;
    }
};
LeafScore DefenderLeaf(const GameState& s);

// The defender's SEARCHED declaration (3.5): every distinct legal declaration (complete when `unlimited`, else the
// first kEnumerateCap; the rule's declaration is always included), each resolved on a copy of `s` by the real combat
// code with the plan forced, scored by DefenderLeaf; the best (ties: the earlier candidate) is returned. `s` is the
// attacker's real state at the combat damage step. `info` (optional) receives a log line.
// BLOCK PRUNE for obvious cases (USER 2026-12-04, ruling 1b: "There are some cases where blocking is obvious and we
// should prune the no block case as well. That doesn't always need to be available. Cases that make it trickier are
// when you have pumps and such. In those cases no block should always be available, but if the opponent has none of
// those and the block is safe we should do it."). LOSSY (a heuristic restriction of the defender's declarations), so
// DEFAULT OFF (manifest "block_prune": "on" on the DEFENDING side) and measured against the unpruned search.
// A side's possible COMBAT TRICKS are read from its DECKLIST (open lists: public information) at duel start: every
// nonland instant or flash card with a combat-relevant effect (damage, a pump, creature removal / bounce / tuck, Boros
// Charm, a flash creature). Whether one is possible NOW is judged from public facts only: its mana value against the
// side's untapped lands in the state the declaration is made in, an alternative cost (Fireblast, Invigorate) always
// payable. When neither side can have one, for every attacker that has a SAFE single block (a blocker that survives
// it: toughness > its combat damage, no deathtouch, not a reflector), every declaration that leaves that attacker
// unblocked is removed. It removes declarations only; the rest are still resolved and scored (the search decides).
struct TrickCard { int mv = 0; bool alt = false; };
using TrickList = std::vector<TrickCard>;
TrickList TricksOf(const std::vector<Card>& mainboard);
bool TrickPossible(const TrickList& tricks, int untapped_lands);
struct BlockPrune
{
    const TrickList* atk = nullptr;   // the ATTACKING side's tricks (player 0 of the declaration's state)
    const TrickList* def = nullptr;   // the DEFENDING side's (player 1)
};
struct BlockSearchStats
{
    int cands = 0;     // declarations resolved and scored
    int chosen = -1;   // the index chosen
    int rule_at = -1;  // the index of RulePlan's declaration (what the attacker's lookahead predicted)
    int pruned = 0;    // declarations the block prune removed (0 when it is off or did not apply)
};
ctrlblock::Plan SearchBlocks(const GameState& s, const std::vector<int>& atk_idx, int exalted_bonus, int declared_n,
                             bool unlimited, std::string* info = nullptr, BlockSearchStats* stats = nullptr,
                             const BlockPrune* prune = nullptr, LeafScore* score_out = nullptr);

// ---- INSTANT-SPEED RESPONSES (plan section 6 item 7; manifest "respond", DEFAULT ON: it only ADDS options, "pass" is
// always one of them) --------------------------------------------------------------------------------------------
// WAVE COUNTER PRICE in DefenderLeaf: while > 0 (set only by the response searches below), the defender's unspent
// Parallax Wave fade counters each remove one of the attacker's biggest creatures (by power) from the race and the
// board, as a future exile. Spending a counter on an attacker now therefore beats keeping it only by what it saves in
// THIS combat (life, a blocker), so the counters are not spent for nothing. 0 everywhere else: DefenderLeaf unchanged.
inline thread_local int t_leaf_wave_left = 0;
// HEALED SURVIVORS in DefenderLeaf: while set, a surviving creature counts at full toughness (its marked damage wears
// off at cleanup) instead of its remaining toughness. Set only inside the response searches (SearchWaveBlocks), so the
// plain block search keeps the exp4 model byte for byte; making it universal is a separate play change (to measure).
inline thread_local bool t_leaf_heal = false;
// Can the defender's Parallax Wave target this attacker (a creature without hexproof / shroud)?
bool WaveTargetable(const Permanent& p, const GameState& s);
// The defender's SEARCHED instant-speed Wave + block decision at a combat (`s` = the attacker's state, the defender is
// player 1): every subset W of the targetable attackers with |W| <= wave_left (fewest exiles first; complete when
// `unlimited`, else the first kWaveSubsetCap), each W exiled on a copy (`real_exile`: through the owner's exile, so
// leave triggers fire; else the attackers are simply removed -- the lookahead's projections), then the blocks of the
// rest searched (SearchBlocks) and scored with DefenderLeaf under the counter price (wave_left - |W|). The best pair
// wins; ties go to the earlier candidate (no exile first). A searched node, never a pick: W = {} is always a candidate.
constexpr int kWaveSubsetCap = 16;
struct WaveChoice
{
    std::vector<int> exile;   // the attackers' card numbers to exile (empty = pass)
    ctrlblock::Plan plan;     // the blocks of the remaining attackers (indices = positions in the rebuilt atk list)
    int subsets = 0;          // candidates W scored
    long long cands = 0;      // block declarations scored over all W
};
WaveChoice SearchWaveBlocks(const GameState& s, const std::vector<int>& atk_idx, int exalted_bonus, int declared_n,
                            int wave_left, bool unlimited, const BlockPrune* prune, bool real_exile);
// After exiling `exile` from `s` (already done), rebuild the attacker list of `nums` (the attackers' card numbers in
// atk order) and the count of declared attackers among the first `declared_n`.
void RebuildAttackers(const GameState& s, const std::vector<int>& nums, int declared_n, std::vector<int>& atk_idx,
                      int& declared_out);
// FORCE OF VIGOR in response to a cycling ability whose draw a replacer would replace (`s` = the cycling side's state,
// player 0; the responder is player 1). Candidates: pass, then every set of up to `max_targets` of the cycler's
// artifacts / enchantments (larger sets first). Each is scored on a copy: the targets destroyed, the cycler's hidden
// zones replaced by one seeded determinisation (public information only), the cycle resolved (a replaced draw: the walk,
// and a creature hit put onto the battlefield), then DefenderLeaf. Ties go to the earlier candidate (pass first).
// Returns the targets' card numbers (empty = pass).
// A target is a cycler's permanent that is an artifact or an enchantment NOW and that the responder may target (no
// hexproof, no shroud: CR 702.11b / 702.18a). `every_permanent_enchantment`: the responder's Enchanted Evening is on the
// battlefield. In the cycler's state that Evening is a definition-less PROJECTION, so its layer-4 static ("all
// permanents are enchantments in addition to their other types", CR 613.1d) is never applied there (cross-side statics
// are not projected, duel-s1-plan.md 3.2); the caller reads it on the responder's side and every cycler's permanent --
// creatures and lands included -- is then a legal target (CR 601.2c). (duel-fov-audit.md, defect A.)
std::vector<int> SearchFov(const GameState& s, const CardDefinition& cycled, std::uint64_t seed, int max_targets,
                           bool every_permanent_enchantment = false);

// ---- FORCE OF VIGOR WINDOWS ON THE ACTIVE SIDE'S TURN (duel-fov-audit.md section 7) -----------------------------
// The responder (player 1 of the active side's state `s`) may cast Force of Vigor in three windows of the active
// side's real turn: in response to a cycle Unpredictable Cyclone would replace (SearchFov), at the declare-attackers
// step jointly with its Parallax Wave and its blocks (SearchFovCombat), and at the end step (SearchFovTargets with no
// continuation). Every window is the same SEARCHED node: "pass" is candidate 0, then every set of up to two legal
// targets (pairs first, then singles; identical permanents folded), each scored by the SAME scorer. Ties go to the
// earlier candidate, so a cast must strictly beat passing.
//
// THE SCORE (FovScore): the WHOLE position after the candidate, valued by playing it forward -- both sides, the
// responder's hand and resources included (duel-fov-audit.md section 7.2). The candidate's targets are destroyed on a
// copy (the real owner op: dies triggers fire), the window's own continuation runs (the cycle's walk; the combat with
// the searched Wave and blocks), the active side's hidden zones are determinised (public information only; one seed
// for every candidate of a window: common random numbers), and the scorer plays the position forward. In the duel
// (DuelRunner FovForecast): the rest of the active side's turn by a copy of its engine; then the responder pays for the
// candidate exactly as it will after the turn (the Force to the graveyard; its mana, or the pitched card chosen by the
// same searched pitch, SearchPitch) on a copy of its own state; then the responder's next fov_turns turns (SideConfig; default kFovTurnsDefault) by a copy of
// its own engine, with the active side's turn between them, the two states exchanged through the real channel
// (Snapshot / Project / Diff / Apply). Read from the responder's state at the end with the evaluation the duel's
// searched pitch uses (SearchPitch): alive, won (earlier better), DefenderLeaf from the responder's side, then the
// resources key when pitch_res is on. So the Force and the pitched card cost exactly what holding them would have
// been worth to the responder's own next turns, and an engine piece (Unpredictable Cyclone, Aether Vial, Manabarbs)
// or a land is worth what its absence changes in the active side's turn between: no card is weighted by hand.
// FovScoreOf (the zero-turn leaf, unit tests) reads the active side's state only: outcome and DefenderLeaf.
struct FovScore
{
    int outcome = 1;      // 0 the responder lost in the forecast, 1 neither, 2 the active side lost
    int won = 0;          // the responder won: plies of the forecast left when it did (earlier = larger); else 0
    LeafScore leaf;       // DefenderLeaf from the responder's side at the forecast's end
    long long res = 0;    // SearchPitch's resources key (pitch_res; 0 when off)
    bool operator<(const FovScore& o) const
    {
        if (outcome != o.outcome) { return outcome < o.outcome; }
        if (won != o.won) { return won < o.won; }
        if (leaf < o.leaf || o.leaf < leaf) { return leaf < o.leaf; }
        return res < o.res;
    }
    // THE RACE KEYS (outcome, won, the leaf's tier / clock / clock2): what a held card can be traded for. The rest of
    // the order (the leaf's board and life, resources) prices the board at the forecast's end but not the cards each
    // side still holds, so between candidates that spend DIFFERENT cards it is not a comparison of positions.
    bool RaceLess(const FovScore& o) const
    {
        if (outcome != o.outcome) { return outcome < o.outcome; }
        if (won != o.won) { return won < o.won; }
        if (leaf.tier != o.leaf.tier) { return leaf.tier < o.leaf.tier; }
        if (leaf.clock != o.leaf.clock) { return leaf.clock < o.leaf.clock; }
        return leaf.clock2 < o.leaf.clock2;
    }
    // K DETERMINISATIONS (SearchFovTargets `k_dets`): a candidate's score is the per-key SUM of its K scores (K x the
    // per-key mean; every candidate has the same K). Each key's sum is monotone in that key, so a candidate at least as
    // good as another in every determinisation (the full order) is at least as good in the sum; the order and RaceLess
    // read the sums as they read one score.
    void Add(const FovScore& o)
    {
        outcome += o.outcome;
        won += o.won;
        leaf.tier += o.leaf.tier;
        leaf.clock += o.leaf.clock;
        leaf.clock2 += o.leaf.clock2;
        leaf.board += o.leaf.board;
        leaf.life += o.leaf.life;
        res += o.res;
    }
};
// The score of a finished forecast state (`s` = the active side's state, the responder = player 1).
FovScore FovScoreOf(const GameState& s);
// A scorer: `probe` = the active side's state after the candidate and the window's continuation (hidden zones
// already determinised); `resume` = where the active side's current turn resumes (GameEngine::ResumeAt as int);
// `cast` = the candidate casts the Force (false: pass), so the scorer charges the responder its cost; `det` = the
// determinisation (0..k_dets-1): the scorer's own hidden draws (the responder's library) use FovDetSeed(base, det), the
// same for every candidate (common random numbers).
using FovScorer = std::function<FovScore(GameState& probe, int resume, bool cast, int det)>;
// The zero-turn scorer: FovScoreOf(probe) at once (unit tests; a caller without an engine to forecast with).
FovScore FovLeafScore(GameState& probe, int resume, bool cast, int det);
// The seed of determinisation `det` of a window whose base seed is `base`: det 0 = `base` itself (k_dets 1 = the single
// determinisation the window always used), det > 0 a mix of both. A function of the window's seed and the index only,
// never of the candidate: every candidate, pass included, is scored on the same K shuffles.
std::uint64_t FovDetSeed(std::uint64_t base, int det);
// The window forecast's plies after the rest of the active side's turn ('X' = the active side's turn, 'Y' = the
// responder's): fov_turns responder turns with the active side's turns between them; `close_opp` (manifest
// "fov_window_close": "opp") adds the active side's turn after the responder's last, so the score is read after the
// turn in which a threat left on the board is used. Index 0 is the rest of the current turn ('X').
std::string FovForecastSchedule(int fov_turns, bool close_opp);
// The most determinisations a window may score per candidate (manifest "fov_window_k", 1..kFovKMax).
constexpr int kFovKMax = 16;
// The legal targets of the responder's Force of Vigor on the active side's battlefield, IDENTITY-FOLDED into classes
// (CastTriggerTargetFoldKey: same characteristics, tapped / sick state, counters, attachments; attackers never fold
// with non-attackers): each class lists the card numbers of interchangeable permanents. A target is an artifact or an
// enchantment NOW (every permanent under the responder's Enchanted Evening, SearchFov's note) without hexproof or
// shroud. Never the responder's own permanents (projections): destroying our own is never offered (the Enchanted
// Evening provider's rule for the own-turn cast).
std::vector<std::vector<int>> FovTargetClasses(const GameState& s, bool every_permanent_enchantment,
                                               const std::vector<int>& attackers);
// The DEFAULT forecast length: the responder's turns played after the active side's current one (the active side's
// turn between them is played too). The duel reads SideConfig::fov_turns (manifest "fov_window_turns"); the default is
// SearchPitch's horizon (kPitchTurns). The searched pitch keeps its own horizon whatever the window's length.
constexpr int kFovTurnsDefault = 2;
// FINITE-BUDGET PRICE of the pair candidates (a budget re-pricing, never a refusal at unlimited budget): with
// `unlimited` every pair is scored; otherwise pass and every single are scored first and a pair is admitted only when
// both its classes are among the kFovPairTop best singles (ties: canonical order). The precedent is SearchWaveBlocks'
// kWaveSubsetCap.
constexpr int kFovPairTop = 4;
// The number of candidates SearchFovTargets may score for `classes` (pass, the singles, the pairs it admits).
int FovCandidateBound(const std::vector<std::vector<int>>& classes, int max_targets, bool unlimited);
struct FovSearchResult
{
    std::vector<std::vector<int>> cands;   // [0] = pass, then pairs, then singles (card numbers)
    int best = 0;                          // index into cands
    int scored = 0;                        // candidates scored
    int folded = 0;                        // of those, scored by the identity fold (SearchFovTargets) without a forecast
    int demoted = 0;                       // race_ties: the cast that beat pass only below the race keys (0 = none)
    FovScore best_score;
    FovScore pass_score;
};
// The shared window search. `cont(probe, i)` runs the window's continuation on candidate i's probe (targets already
// destroyed) and returns the resume point; the probe's hidden zones are then determinised with `seed` and `score`d.
// IDENTITY FOLD (sound): `score` must be a deterministic function of (probe, resume, cast); a candidate whose probe
// equals an earlier candidate's (boardid::BoardsEqual, the complete state equality) with the same resume point and
// the same cast flag takes that candidate's score without being scored again (FovSearchResult::folded).
// RACE TIES (`race_ties`; duel-fov-audit.md section 8): every cast spends the Force and (pitched) a second card that
// pass keeps, and the score's keys below the race (FovScore::RaceLess) do not price held cards. So a cast beats pass
// only when it improves the race keys; a cast equal to pass on them is a TIE, and ties keep the earlier candidate,
// pass. Among the casts (the same cards spent) the full order still decides. Off: the full order against pass too.
// K DETERMINISATIONS (`k_dets`, manifest "fov_window_k"; duel-fov-audit.md section 10): every candidate, pass included,
// is scored k_dets times, determinisation d with FovDetSeed(seed, d) for the active side's hidden zones (and `cont` /
// the scorer's own draws with their FovDetSeed of d): the same K seeds for every candidate. Its score is the per-key
// sum (FovScore::Add); the identity fold is per determinisation. k_dets 1 = the single determinisation, byte for byte.
// Never reads the real hidden order: each determinisation reshuffles the hidden cards. Removes no candidate.
FovSearchResult SearchFovTargets(const GameState& s, const std::vector<std::vector<int>>& classes, int max_targets,
                                 bool unlimited, std::uint64_t seed,
                                 const std::function<int(GameState& probe, std::size_t cand, int det)>& cont,
                                 const FovScorer& score, bool race_ties = false, int k_dets = 1);
// The cycle window with a scorer (SearchFov = this with FovLeafScore).
FovSearchResult SearchFovCycle(const GameState& s, const CardDefinition& cycled, std::uint64_t seed, int max_targets,
                               bool every_permanent_enchantment, bool unlimited, const FovScorer& score,
                               bool race_ties = false, int k_dets = 1);
// The declare-attackers window: Force of Vigor searched JOINTLY with the Parallax Wave + blocks decision. For each
// candidate target set T the attackers are rebuilt, the responder's existing combat decision is searched on that
// board (SearchWaveBlocks with counters and searched blocks, else SearchBlocks; RulePlan / no blocks for those
// modes) and the combat resolved with it; the forecast then scores the result. Returns T (empty = pass); the caller
// re-runs the existing Wave / block decision on the real board after T, so a pass is the old window byte for byte.
FovSearchResult SearchFovCombat(const GameState& s, const std::vector<int>& atk_idx, int exalted_bonus, int declared_n,
                                int wave_left, Blocks mode, bool unlimited, const BlockPrune* prune,
                                bool every_permanent_enchantment, std::uint64_t seed, const FovScorer& score,
                                bool race_ties = false, int k_dets = 1);
// The resume point of the active side's turn after a window at the current step (the cycle window: re-enter the
// current main phase; a combat: main 2; the end step: cleanup). GameEngine::ResumeAt as int.
int FovResumeAfter(const GameState& s);

// ---- DEVELOPMENT FORECAST (spec 2.4; manifest "develop", DEFAULT OFF: an opponent model, like "race") ------------
// The opponent's own play for its next few turns, on ONE seeded determinisation of its hidden zones (public
// information only), against our board as it stands: what its public board looks like at each of its combats (pumps
// included) and at each turn's end, and the non-combat damage it dealt us. Inside our race lookahead, its notional
// turn k then adds what it developed (new permanents, changed characteristics) and that damage to the projection.
struct ForecastTurn
{
    bool had_combat = false;
    PublicView combat;              // its board as its combat damage was dealt (until-end-of-turn pumps included)
    std::vector<int> attackers;     // the projection numbers that attacked
    PublicView end;                 // its board at the end of its turn
    int burn = 0;                   // life we lost during its turn, combat damage excluded
};
// COUNTERFACTUAL FORECASTS (tenth duel agent, 2026-12-05; the forecast-harm root cause, results section 10). The
// forecast is made before our turn, so without these its burn and its development are FIXED whatever our turn
// removes: a line that exiles Tainted Remedy still takes the Remedy-flipped life loss, a line that exiles Defense of
// the Heart still meets the two creatures it fetches. Removing an engine piece was worth nothing to the lookahead,
// removing a creature at least its attack, so the forecast moved our removal from engines to creatures (antilife,
// creature giving). `alt` holds, for each NONCREATURE NONLAND permanent on the opponent's starting board, the same
// forecast (same determinisation, same engine) played without it; a lookahead line in which that permanent is gone
// reads its alternative from then on. Creatures get alternatives only when the forecast burns us (a creature can be
// the burn engine: Suture Priest); otherwise their own attacks already leave with them (DevelopTo) and there are many
// of them (cost). Tokens never. Several removed in one line: the first in board order (a known approximation).
// LAZY (duel perf agent, 2026-12-05; MTG_DUEL_ALT_LAZY, DEFAULT ON, =0 computes every alternative up front): an
// alternative is played the FIRST time a lookahead line reads it (its permanent gone from that line), never before.
// It is a pure function of the forecast's inputs (Y's state and engine as of the forecast, the shared seed, the
// removed permanent), played on a fresh scratch thread exactly as the eager loop played it, so when it is computed
// cannot change what it returns -- and one never read is never computed. Measured: a side whose deck cannot remove
// the other side's engines (most creature decks against Enchanted Evening) read none of them, yet paid for one
// three-turn game of the forecast side per noncreature permanent per round.
struct ForecastAlt
{
    int num = 0;                    // the projection number of the removed permanent
    // Turns(): the forecast without `num` (computed by `make` on the first call when not yet `ready`).
    const std::vector<ForecastTurn>& Turns() const
    {
        if (!ready) { turns = make(); ready = true; make = nullptr; }
        return turns;
    }
    bool Ready() const { return ready; }
    mutable std::vector<ForecastTurn> turns;
    mutable bool ready = true;
    mutable std::function<std::vector<ForecastTurn>()> make;
};
struct Forecast
{
    int base_turn = 0;              // our turn_number during the real turn this forecast was made for
    std::vector<int> start;         // the projection numbers on the board it was made from
    std::vector<ForecastTurn> turns;
    std::vector<ForecastAlt> alt;   // counterfactuals (above); empty unless "develop_alt" is on
};
// Replace player `player`'s hand + library by one seeded shuffle of the same cards (hand size kept).
void Determinise(GameState& s, int player, std::uint64_t seed);

// RACE-AWARE LOOKAHEAD (plan 6.1; the duel's "race" option, default off). A side's own search keeps its objective (the
// earliest win, own death = no win), but inside its LOOKAHEAD the projected opponent now attacks at each of its
// notional turns, so a line that lets the opponent's board kill us before our kill round scores as no win, and
// removal, blockers and life gain on the opponent's attackers get their value. The OPPONENT MODEL (inside our
// lookahead only, public information only): at its untap step every one of its permanents untaps; every untapped
// creature with power > 0 and no defender attacks (the S0 "attacks with everything" policy); its board does not grow
// (its hidden hand is not modelled). OUR blocks there are declared by the same procedure the side really uses as a
// defender (`blocks`: SearchBlocks -- every legal declaration resolved and scored by the race leaf, complete when
// `unlimited` -- or the rule, or none), so the lookahead predicts our own future declaration with our own policy.
// The combat is resolved by the real combat code on a MIRRORED scratch state (the opponent's projections as player
// 0's attackers, our public board baked as player 1's blockers); its result is mapped back: our life, our creatures
// that died (destroyed in our state, so their dies triggers fire), the opponent's attackers that died (removed), its
// lifelink, and its attackers tapped (they cannot block on our next turn).
struct LookaheadCfg
{
    bool unlimited = false;            // our budget is unlimited: the block enumeration is complete
    Blocks blocks = Blocks::Searched;  // how we declare blocks (the side's own `blocks` setting)
    BlockPrune prune;                  // our block prune (atk = the opponent's tricks, def = ours); atk null = off
    long long pruned = 0;              // instrumentation: declarations the prune removed in the lookahead
    bool respond = false;              // our Parallax Wave answers the opponent's attackers at instant speed
    const Forecast* forecast = nullptr;   // the opponent develops (null = its board does not grow)
    long long wave_used = 0;           // instrumentation: Wave exiles chosen in the lookahead
    long long dev_added = 0;           // instrumentation: forecast permanents added in the lookahead
    long long dev_alt_used = 0;        // instrumentation: lookahead turns that read a counterfactual forecast
    long long calls = 0;               // instrumentation: combats resolved / block declarations scored
    long long cands = 0;
};
inline thread_local LookaheadCfg t_lookahead;
// The hook (core/DuelHooks.h): false iff player 0 lost in the combat.
bool LookaheadOpponentCombat(GameState& s);

// Prepare a freshly set-up goldfish state for a duel (3.3): the pool opponent's library and hand removed, its land
// turn and spawns off, our own death live, blocking armed (the attacker's lookahead models the defender with RulePlan).
void PrepareDuelState(GameState& s);
}  // namespace duel
