#pragma once
#include <array>
#include <string>
#include <vector>

// PER-THREAD value-leaf ARM settings, so ONE pooled batch can run BOTH arms of the depth matrix.
//
// The matrix measures two arms of the same deck at the same depth: H (pure heuristic leaf) and V
// (learned value leaf). Both were selected purely by process ENVIRONMENT -- MTG_VALUE_MODEL,
// MTG_VALUE_MIN_DEPTH, MTG_LADDER_VALUE_LEAF, MTG_VALUE_STARTGATE_ALPHA, MTG_VALUE_PROFILE -- and
// each is read once into a process-wide `static const`. One process could therefore only ever BE
// one arm, which forced the matrix driver to spawn a separate `mtg --batch` per (deck, arm) and
// again per wave. The cost of that is not theoretical: the cheap V arm cannot backfill cores while
// the expensive H arm drains its tail, so a run measured 2026-08-10 sat at ~4.8 of 20 threads for
// hours, and every wave boundary is a full synchronisation point where the single slowest game in
// the whole arm gates all remaining work.
//
// These overrides move the arm from the environment onto the JOB: the batch worker sets them before
// building a job's engine, and every read site consults them before falling back to its env static.
// UNSET everywhere (the sentinels below) means "use the env default", so single runs, the
// regression harness, and every pre-existing manifest are byte-identical -- the override is opt-in
// per job and absent jobs never touch it.
//
// thread_local rather than a global: a batch worker owns its thread for the duration of a game and
// the search does not spawn threads (parallelism is at the game level), so per-thread is per-game.
// This is the same pattern the escalation beam already uses (`g_esc_beam_width`).
namespace valuearm
{
struct Arm
{
    int         value_model       = -1;     // -1 unset | 0 off | 1 on     (MTG_VALUE_MODEL)
    int         value_min_depth   = -2;     // -2 unset | >=-1 explicit    (MTG_VALUE_MIN_DEPTH)
    int         ladder_value_leaf = -1;     // -1 unset | 0 off | 1 on     (MTG_LADDER_VALUE_LEAF)
    double      startgate_alpha   = -1.0;   // <=0 unset                   (MTG_VALUE_STARTGATE_ALPHA)
    // PATH-TO-TRUST start gate (MTG_ESC_TO_TRUST) and its bounded leniency (kTrustPathSlack). Here
    // for exactly the reason the block above exists: both are process-wide statics, so without a
    // per-job override an A/B of them needs one `mtg --batch` per arm -- which strands cores on each
    // invocation's tail and re-introduces the wave pattern this file was written to remove.
    int         esc_to_trust      = -1;     // -1 unset | 0 off | 1 on     (MTG_ESC_TO_TRUST)
    // SINGLE HEURISTIC PASS AT THE PROBE'S COMMITTED DEPTH (MTG_ESC_SINGLE_AT_COMMITTED): the value-leaf
    // ladder finds the depth D it can afford, then ONE heuristic pass at exactly D runs to completion
    // and its line is always taken. No d1..D heuristic re-ladder, no crossover fall-back, no
    // starvation. User paradigm 2026-09-08 ("don't search further; heuristic at the final depth").
    int         esc_single        = -1;     // -1 unset | 0 off | 1 on     (MTG_ESC_SINGLE_AT_COMMITTED)
    // RESERVED single pass (MTG_ESC_SINGLE_RESERVE, with esc_single): the probe's start gate keeps room for ONE
    // heuristic pass at each depth it admits (tree(k) + R x leaves(k), leaves extrapolated from the previous
    // pass), and the single pass then runs on the REMAINING budget, overrun-guarded, instead of unlimited.
    // On an overrun a partial line that rated a win is kept (anytime), else the heuristic escalation runs.
    int         constant_alpha_relaxed = -1;   // -1 unset | 0 strict | 1 a constant-leaf ladder keeps the relaxed value alpha (MTG_CONSTANT_ALPHA_RELAXED)
    int         esc_single_reserve = -1;
    // CEILING on the FIT single pass's depth (MTG_ESC_FIT_DEPTH_CAP): "never run the rollout deeper than
    // where the ladder would have got to". Distinct from value_play.escalation_cap, which drives the
    // COLD-PREDICTOR path (eff_single_deck) and is inert under FIT. Per-job for this file's usual reason:
    // the question is a depth SWEEP (1/2/3/off), and an env static pins one depth per process, so four
    // arms would cost four batch invocations and four tails.
    int         esc_fit_depth_cap  = -1;    // -1 unset | 0 no cap | >0 the ceiling
    // Ceiling on the LADDER's escalation depth (MTG_ESC_DEPTH_CAP). Paired with esc_fit_depth_cap so a
    // MATCHED-DEPTH comparison is possible: `esc_depth_cap=D` vs `esc_fit_depth_cap=D` end at the same
    // depth, so whatever separates them is the ladder's machinery (iterative deepening, the incumbent,
    // the crossover take decision) and not its depth. That pairing is the whole point of having both
    // per-job: the two arms must run at the same seeds in the same pool to be comparable.
    int         esc_depth_cap      = -1;    // -1 unset | 0 no cap | >0 the ceiling
    // Let FIT's single pass REACH above the probe's committed depth (MTG_ESC_FIT_REACH), to the user
    // depth, extrapolating cost/leaves above the probe's record. FIT is otherwise capped at the depth
    // the PROBE reached while the ladder is not, which is the measured source of Melira's gap -- see
    // TurnSolver.cpp. Per-job so the on/off arms share one pool and one tail.
    // Multiplier on FIT's affordability gate (MTG_ESC_FIT_ALPHA / value_play.fit_alpha). FIT admits a
    // depth only if its estimate fits 1.10x the REMAINING budget, while the ladder admits ~5x over and
    // leans on its incumbent + the 25x overrun ceiling. Per-job so the whole sweep (1/2/4/8) is one pool.
    double      esc_fit_alpha      = -1.0;  // <=0 unset => deck, then env (default 1.0 = off)
    // Defer FIT's per-game R calibration to first use (MTG_ESC_FIT_LAZY_R / value_play.fit_lazy_r).
    // Per-job for the usual reason: it is a process-wide static, so an A/B of it otherwise costs one
    // `mtg --batch` per arm -- and Melira needs it OFF while the fleet wants it ON, which is exactly
    // the comparison that has to share a pool.
    int         esc_fit_lazy_r     = -1;    // -1 unset | 0 off | 1 on
    // CONSTANT-LEAF EXHAUSTION MULTIPLE (MTG_CONSTANT_EXHAUST_MULT, default 1): a leafless pass stops at
    // used >= mult x the decision budget. The MODEL pass has no such stop (it runs to the proportional overrun
    // ceiling, 25x, because its truncated line is still rated); a leafless pass past exhaustion can only pay off
    // by PROVING a win in what remains of its main loops (the optional wave phases stop at exhaustion anyway).
    // 1 = stop at the budget (byte-identical to the 2026-09-10c exhaustion stop); >1 lets it run on that far.
    double      constant_exhaust_mult = -1.0;   // <=0 unset    // -1 unset | 0 unlimited pass | 1 reserved | 2 FIT: unreserved probe, then the rollout pass at the deepest depth whose estimated cost fits (MTG_ESC_SINGLE_FIT)
    // EMULATED-GATE LADDER (MTG_LADDER_EMULATED): warm-up passes on the value leaf, the committing pass
    // on the heuristic rollout, at the depth the FULL HEURISTIC ladder would have committed -- its start
    // gate is replayed on reconstructed heuristic pass costs (value cost + R x leaves). User design
    // 2026-09-09. Shape for an A/B: value_model=false + value_profile=<model> + ladder_emulated=true.
    int         ladder_emulated   = -1;     // -1 unset | 0 off | 1 on     (MTG_LADDER_EMULATED)
    // Commit a VERIFIED warm-up win directly (filled in if truncated) instead of replaying it on the
    // heuristic. -1 unset => ON for a no-leaf (constant) model, OFF otherwise (MTG_LADDER_EMUL_DIRECT).
    int         ladder_emul_direct = -1;
    // COMMITTING leaf of the emulated ladder: -1 unset (deck shape / env) | 0 heuristic rollout | 1 the
    // deck's value model at the depth the VALUE ladder would commit, then the hybrid's trust escalation
    // (MTG_LADDER_EMUL_COMMIT_MODEL). WARM-UP leaf: -1 unset | 0 the model | 1 no leaf at all
    // (MTG_LADDER_EMUL_WARM_NONE) -- the model stays attached for the committing pass.
    int         ladder_emul_commit    = -1;
    int         ladder_emul_warm_none = -1;
    double      ladder_emul_margin = -1.0;  // <=0 unset                   (MTG_LADDER_EMUL_MARGIN; <1 biases borderline passes to the heuristic)
    // Depths 1..N always play the heuristic (exact pass costs into the replayed gate, at the price of
    // their warm-up rollouts -- cheap where the ladder's growth is steep). -1 unset => env (default 0).
    int         ladder_emul_hfirst = -1;    // -1 unset | >=0 explicit     (MTG_LADDER_EMUL_HFIRST)
    // ORDER-FREE WIN REUSE for every pass (MTG_MEMO_WIN_ORDERFREE): an FSLineCache WIN entry whose zone
    // order differs yields its win turn with an empty continuation instead of a full re-search. Makes
    // the tree leaf-independent (heuristic == value warm-up) and skips the committing pass's own
    // order-miss re-searches; the line ends at that node (the engine re-searches past a line's end).
    int         memo_win_orderfree = -1;    // -1 unset | 0 off | 1 on     (MTG_MEMO_WIN_ORDERFREE)
    // ORDER-FREE REUSE WAVE (MTG_FSL_OF_WAVE / MTG_OF_WAVE_SHARE; see FSLineStoreOfHint in
    // TurnSolver.cpp). `of_wave_share` is the share of the REMAINING budget a node's re-search must
    // be worth before it may take a permuted twin's answer instead -- the gate that makes the reuse
    // decay to zero as the budget grows. Here rather than env-only for the reason this file states
    // above: sizing it needs one arm per share value, and env knobs are process-wide, so an env-only
    // sweep costs one `mtg --batch` per arm and strands cores on every invocation's tail.
    int         of_wave        = -1;        // -1 unset | 0 off | 1 on     (MTG_FSL_OF_WAVE)
    double      of_wave_share  = -1.0;      // <0 unset                    (MTG_OF_WAVE_SHARE)
    // FIRST-VERIFIED-WIN HORIZON EXIT (MTG_FS_HORIZON_EXIT). Same reason as every other entry here:
    // measuring a PRUNE means running both arms, and the standing bar is to measure a prune
    // UNBUDGETED -- which is expensive enough that it must not also pay a per-arm batch tail.
    int         fs_horizon_exit = -1;       // -1 unset | 0 off | 1 on     (MTG_FS_HORIZON_EXIT)
    int         memo_orderfree_verified_only = -1;   // -1 unset | 0 all entries | 1 verified wins only (MTG_MEMO_ORDERFREE_VERIFIED_ONLY)
    // SPLIT KEYS (MTG_FSL_SPLIT_KEYS): WIN entries under an ORDER-EXACT key, NO-WINs canonical --
    // the change that makes order-free reuse sound BY CONSTRUCTION. Here so the whole soundness
    // ladder (legacy unsound -> guard -> split keys -> split keys + wave) can be measured as ONE
    // pooled batch instead of four env-pinned invocations, each stranding cores on its own tail.
    int         fsl_split_keys = -1;        // -1 unset | 0 off (single canonical key) | 1 on
    // FROZEN cost-per-probe-leaf R for the adopted per-deck escalation cap (sidecar
    // value_play.escalation_r). Here for the usual reason: R is a PER-DECK constant, so sweeping it
    // via MTG_ESC_DECK_R pins one value process-wide and forces one `mtg --batch` per arm -- and the
    // alternative (a scratch deck dir per arm) copies multi-hundred-MB sidecar trees per value.
    double      esc_deck_r        = -1.0;   // <=0 unset                   (MTG_ESC_DECK_R)
    // UP-FRONT ESCALATION SKIP prototype (MTG_ESC_SKIP_PREDICT / MTG_ESC_SKIP_R): skip an escalation whose
    // heuristic search is predicted, from the probe's own per-depth structure, not to reach the take depth.
    // Per-job so the on/off arms and an R sweep share one pooled batch (see TurnSolver.cpp).
    int         esc_skip          = -1;     // -1 unset | 0 off | 1 on     (MTG_ESC_SKIP_PREDICT)
    double      esc_skip_r        = -1.0;   // <0 unset => env => 0        (MTG_ESC_SKIP_R)
    // Per-depth form of esc_skip_r (manifest "esc_skip_rv": [R1, R2, ...]; past the end the last entry
    // applies). esc_skip_rv_n > 0 overrides esc_skip_r.
    std::array<double, 8> esc_skip_rv{};
    int         esc_skip_rv_n     = 0;
    int         esc_skip_single   = -1;     // -1 unset | 0 off | 1 on     (MTG_ESC_SKIP_SINGLE)
    // Escalation budget A/B arm (manifest "esc_fresh_frac"): f >= 0 => fresh f x budget_ms, -1 => the legacy
    // shared remaining budget. A research arm only -- play always runs 0.5 (MTG_ESCALATION_FRESH_FRAC).
    double      esc_fresh_frac    = -2.0;   // <= -1.5 unset => env => 0.5
    int         esc_fresh_floor   = -1;     // -1 unset => env (default ON) | 0 flat | 1 floor: the fresh allowance as a minimum
    double      trust_slack       = -1.0;   // <=0 unset                   (kTrustPathSlack override)
    // LADDER GATE HIT PRICE, QUALITY-NEUTRAL ARMS (perf 9; only read while MTG_LADDER_GATE_HIT_PRICE is on). Per-job so
    // the off / on / recovery arms share one pooled batch. gate_hit_mult: the priced start gate (and the priced FIT walk)
    // admits a pass whose priced estimate fits M x alpha x remaining (<=0 unset => env MTG_LADDER_GATE_HIT_PRICE_MULT
    // => 1). gate_hit_nowin: while the incumbent line has NO win, the ladder's start gate uses the unpriced estimate
    // (the off arm's admission), so a priced refusal never strands the decision on the no-line lookahead fallback
    // (-1 unset => env MTG_LADDER_GATE_HIT_PRICE_NOWIN => off | 0 off | 1 on).
    double      gate_hit_mult     = -1.0;
    int         gate_hit_nowin    = -1;
    // gate_hit_refuse_only: the price may only REFUSE a pass the unpriced (off) gate admits, never admit one it refuses:
    // admitted = off's test AND (priced estimate fits M x alpha x remaining, or the gate_hit_nowin case); the FIT walk
    // likewise admits a depth only if both its unpriced and its priced (M x) estimate fit. So M -> infinity is the off arm.
    // (-1 unset => env MTG_LADDER_GATE_HIT_PRICE_REFUSE_ONLY => off | 0 off | 1 on).
    int         gate_hit_refuse_only = -1;
    // GREEDY-WALK CHARGE WEIGHT (MTG_SOLVE_CHARGE_W): visits per charged unit, >=1. NOT a value-leaf
    // setting -- it lives here because this struct is the per-job NUMERIC arm (heurarm::Arm is
    // boolean-only), and the question it answers is a SWEEP: W is the exchange rate between the
    // walk's work and the node work the budget was calibrated on, so finding it means running
    // W in {1,4,16,...} x the fleet in ONE pooled batch. An env static pins one W per process.
    // 1 (and unset) = today's asserted 1:1 rate, byte-identical. See GreedyChargeGuard.
    int         solve_charge_w    = -1;     // <=0 unset => env => 1
    // ENUMERATION CHARGE WEIGHT (MTG_ENUM_CHARGE / MTG_ENUM_CHARGE_W; EnumChargeScope in TurnSolver.cpp):
    // odometer visits per charged unit. Per-job so the off arm and a W sweep share one pooled batch.
    // -1 unset => env (MTG_ENUM_CHARGE, default off) | 0 off | > 0 on at that W.
    int         enum_charge_w     = -1;
    // PRICED DECISION CEILING (MTG_DECISION_PRICED_X; decisionwork::PricedLimitNs): X in units of L x REF_NS.
    // Per-job so the off arm and an X sweep share one pooled batch. -1 unset => env (default 0 = off) | 0 off.
    int         decision_priced_x = -1;
    int         plan_priced_ledger_max_emits = -1;   // MTG_PLAN_PRICED_LEDGER_MAX_EMITS: -1 env | 0 unlimited | >0 virtual admission ceiling
    int         decision_priced_gate = -1;   // priced START GATE: -1 env (MTG_DECISION_PRICED_GATE, default OFF) | 0 off | 1 on
    int         bp_priced_stop    = -1;   // MTG_BP_DERIVE_PRICED_STOP (BpDerivePricedStopOn): -1 env | 0 off | 1 on
    int         read_guard_kind   = -1;   // MTG_CACHE_READ_GUARD_KIND (cachecharge::ReadCutNow): -1 env | 0 off | 1 on
    int         sac_dup_fold      = -1;   // MTG_SAC_DUP_WALK_FOLD (sacdupfold::On): -1 env | 0 off | 1 on
    int         dup_action_fold   = -1;   // MTG_DUP_ACTION_FOLD (dupactfold::On): -1 env | 0 off | 1 on
    int         two_stage_fold_prefix = -1; // MTG_TWO_STAGE_FOLD_PREFIX: -1 env | 0 off | 1 on
    // PRICED BUDGET (MTG_PRICED_BUDGET / MTG_PRICED_UNIT_NS; namespace pricedbudget in DecisionWorkMeter.h): ns of
    // priced work per budget unit. Per-job so the off arm and an R sweep share one pooled batch.
    // -1 unset => env | 0 off | > 0 on at that R.
    int         priced_unit_ns    = -1;
    // AA ROUTE WALK PRICE (MTG_AA_ROUTE_NODE_UNITS; aaroute::NodeUnits in DecisionProviders.cpp): units
    // per walk apply. Per-job so the off arm and a price sweep share one pooled batch.
    // -1 unset => env (default 0 = off) | 0 off | > 0 on at that price.
    int         aa_route_units    = -1;
    // CHAIN-SLOT COUNT (MTG_BP_CHAIN_SLOT): how many chain continuations get a reserved breakpoint
    // slot. Here rather than in heurarm for the same reason as solve_charge_w -- the knob is an int
    // (0 = arm off, 1 = shipped default, 2 = reachable) and heurarm::Arm is boolean-only -- and for
    // the same measurement reason: the arm's own census says collapsing its DUPLICATES is 5x smaller
    // than not emitting it (snow 150 games: -0.03% units for the collapse vs -1.88% units / -10.72%
    // candidates for `=0`), so what has to be measured is (slot count x deck) and an env static pins
    // one count per process. -1 unset => env => the deck's BpChainSlotOptIn => 1.
    int         bp_chain_slot     = -1;
    // CYCLONE HAND-CAST SELF-REMAND CEILING (MTG_CYCLONE_REMAND_MAX_MV; CycloneProvider::AdmitRemandRider):
    // the largest mana value a Remand may ride on a hand cast (-1 = never). An int, so it lives here, not in
    // the boolean heurarm::Arm; per-job so the Stage 5 A/B (1 vs -1) pools in one batch.
    // kCycloneRemandUnset => env => 1.
    static constexpr int kCycloneRemandUnset = -99;
    int         cyclone_remand_max_mv = kCycloneRemandUnset;
    // CYCLONE REMAND-ONLY INERT TARGET (MTG_CYCLONE_REMAND_INERT; CycloneProvider::AdmitRemandOnlyCast): 1 = a
    // goldfish_inert card under the ceiling may be cast as a Remand's target, 0 = never, -1 unset => env => 0.
    int         cyclone_remand_inert  = -1;
    // LEAF FIDELITY BY PASS DEPTH (manifest "leaf_greedy_from_depth"): a commit-the-line pass of nominal
    // depth >= this scores its horizon with a greedy playout instead of the 1-ply leaf. Set ONLY by the
    // value-leaf matrix on its unbudgeted H cells, from the per-deck leaf calibration stage
    // (scripts/valueleaf.sh) -- see LeafGreedyFromDepth (TurnSolver.cpp) for why it is measured per
    // deck and why it is not a play setting. Per-job so the calibration's paired arms share one pool.
    int         leaf_greedy_from  = -1;     // <=0 unset => rule off
    // Empty => unset (fall back to env, then to the deck-adjacent <stem>.value.json auto-detect).
    // "none"/"off"/"0" => explicitly NO sidecar, which is how an H-arm job asks for the pure
    // heuristic leaf on a deck that ships a model. Note this must be explicit: sidecar PRESENCE is
    // what activates the hybrid, so "just don't set MTG_VALUE_MODEL" is not the same thing.
    std::string value_profile;
};

inline thread_local Arm t_arm;
// PER-DECK search shape from the sidecar's value_play (set by AIEngine around each decision, RAII):
//   t_deck_ladder    0 = escalation (the hybrid) | 1 = emulated ladder committing on the heuristic
//                    | 2 = emulated ladder committing on the value model (then the hybrid's trust escalation).
//   t_deck_warm_none 1 = the ladder's warm-up passes run with no leaf (value_play.leaf "none" while the
//                    model stays attached for the committing pass).
//   t_deck_key       the profile identity (MulliganProfile::value_source) keying per-deck learned state.
// The per-job arm still wins over all of them (an A/B must be able to pin the shape on any deck).
inline thread_local int         t_deck_ladder = 0;
inline thread_local int         t_deck_warm_none = 0;
// 1 = value_play.commit "model" (both ladders: the emulated ladder's committing pass, or the escalation
// ladder's value pass at its last depth before the heuristic escalation).
inline thread_local int         t_deck_commit_model = 0;
// A deck may ship a value sidecar for one-head games while retaining its measured
// leafless search for 2HG. Scoped with the other per-deck shape fields.
inline thread_local bool        t_deck_value_suppressed = false;
// value_play.ladder "single": -1 unset | 2 = the FIT single pass (see ValuePlay). Same resolution order as the
// other shape keys: the per-job arm wins, then the deck, then the env default.
inline thread_local int         t_deck_single = -1;
// value_play.alpha for a leafless probe: -1 unset | 0 strict | 1 relaxed.
inline thread_local int         t_deck_alpha_relaxed = -1;
// value_play.exhaust_mult: <=0 unset.
inline thread_local double      t_deck_exhaust_mult = 0.0;
// value_play.fit_alpha: multiplier on FIT's affordability gate. <=0 unset => env (default 1.0 = the
// strict 1.10x-remaining gate). ADOPTED per-deck 2026-09-11 because it is genuinely per-deck: Melira
// wants 4 (-0.0125 +/- 0.0040 vs the full ladder at parity cost) while hinata/fivecolour want 1, where
// raising it converts a FREE clean win into a paid trade. Tier 1 (acts wherever FIT acts).
inline thread_local double      t_deck_fit_alpha = 0.0;
// value_play.fit_gate (P12/P14 prototypes): -1 unset => env (MTG_FIT_GATE_LADDER_REM, then MTG_FIT_GATE_LADDER;
// both default off); 0 = "fit", the classic affordability walk; 1 = "ladder", the probe-record max fix + FIT
// climbs by the rollout ladder's start-gate rule against (Limit - FIT's own rollout units); 2 = "ladder_rem",
// the same fix and climb, but the climb's gate reads the decision's TRUE Remaining (probe + R calibration +
// FIT passes all charged), exactly the quantity FullSearchLine's ladder gates on.
inline thread_local int         t_deck_fit_gate_ladder = -1;
// value_play.rollout_from (P16 skip-leaves ladder): 0 = off; s >= 2 = passes 1..s-1 leafless, rollouts from s.
inline thread_local int         t_deck_rollout_from = 0;
// value_play.sampled_gate (P18 sampled-gate ladder): 0 = off; 1 = raw research mode; 2 = measured fast mode;
// 3 = leafless lookahead (P18i, commits proven in-window wins without rollouts, else the ordinary ladder).
inline thread_local int         t_deck_sampled_gate = 0;
inline thread_local bool        t_deck_sparse_aspiration = true;
// The sidecar string -> the code above. Unknown strings read as unset (-1), like a missing key.
inline int FitGateCode(const std::string& s)
{
    if (s == "ladder_rem") { return 2; }
    if (s == "ladder")     { return 1; }
    if (s == "fit")        { return 0; }
    return -1;
}
// Resolve the deck code against the env defaults: the deck wins when set, else REM env, else LADDER env.
inline int FitGateResolve(int deck_code, bool env_ladder, bool env_ladder_rem)
{
    if (deck_code >= 0) { return deck_code; }
    return env_ladder_rem ? 2 : (env_ladder ? 1 : 0);
}
// The units the FIT climb may plan against before admitting its next pass. Code 1 ("ladder"): the whole
// decision limit less FIT's own rollout units (the leafless probe and the calibration are NOT charged).
// Code 2 ("ladder_rem"): the decision's true remaining budget. Never negative.
inline double FitClimbAllowance(int code, double limit, double fit_roll_units, double remaining)
{
    const double a = (code == 2) ? remaining : (limit - fit_roll_units);
    return a > 0.0 ? a : 0.0;
}
// Per-deck opt-in skip allowance, per depth (MulliganProfile::escalation_skip_r; the profile outlives the
// decision that DeckShapeScope points this at). nullptr / empty => the fleet default (R = 0).
inline thread_local const std::vector<double>* t_deck_esc_skip_r = nullptr;
// value_play.emul_r: the emulated ladder's frozen per-depth rollout cost per leaf (the profile outlives the decision
// that DeckShapeScope points this at). nullptr / empty => the per-game calibration (learned R).
inline thread_local const std::vector<double>* t_deck_emul_r = nullptr;
// value_play.fit_lazy_r: defer FIT's per-game R calibration to first use. -1 unset => env (default ON).
// Per-deck because Melira is the one deck it HURTS (+0.0126 +/- 0.0025) while it is a 4-7 sigma gain on
// hinata/fivecolour/cgiving/kitty and frees cost on ten more.
inline thread_local int         t_deck_fit_lazy_r = -1;
inline thread_local std::string t_deck_key;

// Reset to "use the env default for everything". Called by a worker before a job with no arm block,
// so a previous job's arm cannot leak into it through the reused thread.
inline void Clear() { t_arm = Arm{}; }
}
