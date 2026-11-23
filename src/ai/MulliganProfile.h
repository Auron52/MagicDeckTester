#pragma once
#include "../core/Card.h"
#include "../core/DiscardPolicy.h"
#include "KeepModel.h"
#include "ExhaustiveKeepPolicy.h"
#include <map>
#include <memory>
#include <string>
#include <vector>
#include <stdexcept>

// Priority order for the two castability metrics when choosing which excess land to bottom.
enum class BottomOrder
{
    CountFirst, // minimise uncastable spell count first, then total deficit (default)
    TotalFirst, // minimise total deficit first, then uncastable count
};

// How aggressively to check for early plays when evaluating an opening hand.
// Applies until the hand has been mulliganed twice (after that, kept unconditionally).
enum class CurveCheck
{
    None,       // no check — decks with no required early play (control, all-land, etc.)
    TwoDrop,    // need at least one spell with MV ≤ 2 and ≥ 2 lands (default, generic fair decks)
    OneDrop,    // need at least one spell with MV ≤ 1 (aggressive decks that must act turn 1)
    OneAndTwo,  // need a turn-1 play (MV ≤ 1) AND at least one additional play by turn 2
                // (≥ 2 total MV ≤ 2 spells with ≥ 2 lands) — ultra-aggressive curve requirements
};

// Per-deck PLAY policy (`value_play` block in <deck>.value.json). Keeps all value-leaf play settings in one
// self-contained place so play can be driven by the deck's file instead of a global --depth/--budget-ms.
// GOVERNANCE: a block DRIVES play ONLY when `enabled==true`, which is set by a deliberate recommend->accept
// exercise (the agent recommends target_depth/budget from the measured table; the user accepts). An UNENABLED
// block (enabled==false, the default the writer emits) is a pure RECOMMENDATION: it records the numbers but
// does NOT drive or lock play at all -- ResolvePlaySettings ignores it, so writing recommendations for every
// deck is byte-identical. Once enabled it LOCKS: an explicit --depth/--budget-ms (or a batch case's explicit
// depth) is a conflict ERROR unless --ignore-play-profile. present()==false (target_depth==0) => no block.
// See docs/design/value-leaf-fallback-table.md "SETTLED DESIGN".
struct ValuePlay
{
    int    target_depth = 0;              // 0 => absent (present()==false)
    int    budget_ms    = 0;
    // PER-DECK SEARCH SHAPE (user design, 2026-09-09: "We choose either escalation or this new approach"
    // -- never a disabled leaf). Read whether or not the block is `enabled`.
    //   ladder: "" | "escalation" => the value hybrid (value pass, escalate unverified lines);
    //           "emulated"        => the emulated-gate ladder (warm-ups on the leaf, committing pass heuristic).
    //   leaf:   "" | "model"      => the deck's learned value model;
    //           "none"            => MidGameEvaluator::Constant(): never claims a win, so the search commits
    //                                only proven in-horizon wins and otherwise escalates / warms up for free.
    //   commit: "" | "heuristic"   => the emulated ladder's committing pass is the rollout leaf;
    //           "model"            => the committing pass is the value model at the depth the VALUE ladder
    //                                would commit, then the hybrid's trust escalation (user design,
    //                                2026-09-09: no-leaf warm-ups, "the value-leaf first when escalation is
    //                                needed"). With leaf "none" the model stays attached for that pass.
    //   ladder: "single"         => the SINGLE-PASS shape (2026-09-10): the probe runs unreserved as deep as its
    //                                gate allows (a proven win ends the decision), then ONE rollout pass at the
    //                                deepest probed depth whose predicted cost fits the remaining budget (FIT,
    //                                stepping shallower on overrun; per-game R calibration) -- the user's "delay
    //                                the heuristic rollouts until we finish with the depth".
    //   alpha:  "" | "relaxed" | "strict" -- the START-GATE alpha of a LEAFLESS probe (leaf "none"). The model
    //                                ladder is always relaxed (x8.8); a leafless ladder defaults to strict, which
    //                                stops it one depth short of the win on deep-win decks (finding 11, Melira /
    //                                Hinata) -- "relaxed" gives it the model ladder's gate (with the exhaustion stop).
    //   exhaust_mult: 0 (=1) | >0  -- how far past the budget a leafless pass may run before its exhaustion stop.
    //   emul_r: [] | [R1, R2, ...] -- the emulated ladder's FROZEN rollout cost per leaf by pass depth (index 0 =
    //                                depth 1; deeper passes use the last entry). Present => the replayed gate
    //                                reconstructs every heuristic warm-up from it and the per-game calibration
    //                                passes are skipped (see the emulated ladder in TurnSolver.cpp).
    std::string ladder;
    std::string leaf;
    std::string commit;
    std::string alpha;
    double exhaust_mult = 0.0;
    std::vector<double> emul_r;
    bool   enabled      = false;          // true => the ADOPTED policy: drives + locks play. false => recorded
                                          //         recommendation only (does NOT affect play; byte-identical).
    // (No escalation budget key: the escalation always runs on a fresh 0.5 x budget_ms -- USER 2026-09-11 /
    // 2026-10-21. The deleted escalation_fresh_frac key's ABSENCE meant the probe's leftovers; see the
    // escalation in TurnSolver.cpp.)
    // Multiplier on FIT's affordability gate (see ValueArm.h t_deck_fit_alpha). 0 = unset => 1.0 = the
    // strict 1.10x-remaining gate. Melira ships 4.0.
    double fit_alpha = 0.0;
    // FIT's admission rule for its single rollout pass (P12 prototype, 2026-11-12). "" / "fit" = the
    // affordability walk against what the probe LEFT (1.10 x Remaining); "ladder" = replay the rollout
    // ladder's own start gate (FullSearchLine) against the WHOLE decision budget, pricing each earlier
    // pass at its rollout-twin estimate, so the pass lands at the depth the ladder would commit;
    // "ladder_rem" (P14) = the same climb gated on the decision's true Remaining (valuearm::FitGateCode).
    std::string fit_gate;
    // SKIP-LEAVES LADDER (P16, 2026-11-13; default 0 = off): the rollout ladder's passes below depth s run LEAFLESS
    // (a proven win there commits, as the ladder's verified-win stop would), and the rollout ladder starts at s with
    // the heuristic ladder's own start gate, overrun ceiling and anytime rule. Only for decks with no value model.
    int rollout_from = 0;
    // SAMPLED-GATE LADDER (P18, 2026-11-13; default 0 = off): the heuristic rollout ladder, its start gate fed by
    // per-decision samples instead of superseded rollout passes. Each pass below `depth` first runs LEAFLESS (a
    // proven in-window win commits there; its leaf count prices the pass), then its rollout pass runs in the
    // ladder's own order and STOPS as soon as the rollouts done so far bound the pass's full cost below the
    // threshold at which the ladder's gate admits the next pass. The final pass starts at the best bound found.
    // Only for decks with no value model. See docs/design/sampled-gate-ladder.md.
    int sampled_gate = 0;   // 0 off, 1 raw research sampler, 2 measured fast shape, 3 leafless lookahead (see TurnSolver.cpp)
    // Defer FIT's per-game R calibration to first use. -1 unset => the engine default (ON). Melira ships
    // false: it is the one deck where deferring measures worse.
    int    fit_lazy_r = -1;
    // Escalation value-guided beam (per-deck; see docs/design/escalation-beam-verify.md). The heuristic
    // escalation reorders each node's plans by the probe's recorded value ranking and expands only the top
    // `beam_width` at nodes within `beam_leafdepth` plies of the leaf -- cutting the deep rollout frontier
    // while the top plies (the committed play) keep full exploration. 0 => off (byte-identical, full frontier).
    int    beam_width     = 0;             // 0 => off; >0 => keep top-N value-ranked plans near the leaf
    int    beam_leafdepth = 2;             // beam only nodes at remaining depth <= this (protect the top plies)
    // Single-depth escalation cap (per-deck; see docs/design/escalation-beam-verify.md "SINGLE-DEPTH"). When
    // >0 the heuristic escalation runs ONE pass at the budget-affordable depth (predicted from the value-leaf
    // probe's free per-depth structure) CAPPED at this convergence depth, instead of the full 1..depth ladder --
    // skipping both the wasteful deep passes (past convergence) and the shallow-pass rework, while tracking the
    // ladder's depth so light decks that only afford d1/d2 are not forced deeper. 0 => off (legacy ladder,
    // byte-identical). Set to the deck's heuristic convergence depth from the value_leaf_table (heuristic_lp).
    int    escalation_cap = 0;             // 0 => off; >0 => single-pass predicted-affordable escalation, capped
    // FROZEN heuristic cost-per-probe-leaf for the predicted-affordable walk (calibrated offline; the
    // MTG_ESC_PREDICT_STATS telemetry that reported it was retired 2026-07-30 -- git has it if a
    // recalibration is ever needed). A fixed value keeps the single pass DETERMINISTIC (an adaptive thread_local R has a
    // thread-schedule-dependent trajectory => non-reproducible play). 0/unset => 120 prior. Only read when
    // escalation_cap>0.
    double escalation_r = 0.0;
    // Informative only (not read at runtime): how fast the leaf / heuristic search is at each depth, and a
    // human-readable regime tag. Kept so target_depth can be re-derived if the budget changes.
    std::string         regime;           // "light" | "heavy"
    std::vector<double> leaf_cost_ms;     // indexed by depth (index 0 unused)
    std::vector<double> heur_cost_ms;
    // Mulligan-GENERATION rollout settings (distinct from the PLAY settings above). Mulligan gen labels each
    // bucket-hand with R reshuffled rollouts, and a slow/large-K deck may want those rollouts run at a CHEAPER
    // depth than the shipped play depth purely for gen cost -- so the --gen-mulligan recipe reads depth/budget
    // from here. 0 => unset => fall back to the play target_depth/budget_ms (see MullGenDepth/MullGenBudgetMs).
    // Set when the play profile is created (or left 0 to inherit play).
    int    mull_gen_depth     = 0;
    int    mull_gen_budget_ms = 0;
    // EXPECTED equivalence-bucket count K for this deck (`value_play.expected_buckets`), recorded once
    // and thereafter CHECKED. K decides what a generation IS -- the hand space is C(K+6,7) -- so a
    // silent change is a differently-shaped, differently-priced table that cannot pool with the old
    // sidecars. The keep generator refuses on a mismatch (user, 2026-08-15: "we never want to be caught
    // off-guard by a different K"). 0/unset => nothing recorded yet => the generator reports the value
    // for a human to record instead of guarding.
    int    expected_buckets   = 0;
    bool present() const { return target_depth > 0; }
    bool drives()  const { return target_depth > 0 && enabled; }   // actually steers play (adopted)
    // Effective mulligan-gen depth/budget: explicit mull_gen_* if set, else the play depth/budget, else the
    // caller's built-in default (passed in so this header needs no dependency on the gen defaults).
    int MullGenDepth(int dflt) const
    { return mull_gen_depth > 0 ? mull_gen_depth : (target_depth > 0 ? target_depth : dflt); }
    int MullGenBudgetMs(int dflt) const
    { return mull_gen_budget_ms > 0 ? mull_gen_budget_ms : (budget_ms > 0 ? budget_ms : dflt); }
};

struct MulliganProfile
{
    int min_lands = 1;
    int max_lands = 5;

    // Mulligan unless at least one of these card names is in the opening hand (OR logic).
    // For AND requirements, encode as a custom KeepHand override or flag the deck for review.
    std::vector<std::string> required_pieces;

    // How widely required_pieces are protected from the CLEANUP DISCARD (a play-time use of the
    // same list). Default All keeps the established behaviour; a deck whose pieces come in
    // multiples -- where pitching the excess copy is correct and protecting it sheds the deck's
    // real engine instead -- sets "hand". See ../core/DiscardPolicy.h for the measured per-deck
    // numbers that motivate this being per-deck rather than one global rule.
    DiscardProtectScope discard_protect = DiscardProtectScope::All;

    // Minimum number of permanent mana sources (lands, mana dorks) for each color that
    // must appear in the opening hand. Only colors present in the deck are populated.
    // Spell-based mana sources (Dark Ritual, Lotus Bloom, etc.) are not counted here —
    // those require separate handling per card.
    std::map<Color, int> min_color_sources;

    // Minimum number of non-land cards in the opening hand that are castable given the lands
    // also in hand (each card evaluated independently against the full land base in hand).
    // Catches color-mismatch hands (e.g. Swamps + green cards in a Golgari deck) and
    // mana-quantity mismatches (e.g. 1 land + all 2-drops). 0 = disabled.
    int min_playable = 0;

    // Priority order when scoring excess lands for bottoming. See BottomOrder enum above.
    BottomOrder bottom_order = BottomOrder::CountFirst;

    // Per-deck BOTTOMING-EVAL policy (the two-stage clairvoyant bottoming rollouts in
    // HandleMulligan). Unset (-1/-1/0) => rollouts inherit the deck's real play settings --
    // byte-identical legacy behaviour. When bottom_eval_depth/budget are set, stage-1 rollouts
    // run CHEAP at those settings and bottom_eval_topk re-rolls the K cheap-best removal
    // subsets/candidates at the real play settings (see MTG_BOTTOM_EVAL_TOPK in AIEngine).
    // WHY per-deck: on a combo deck whose searched game is expensive (Melira: full-settings
    // bottoming was ~55% of d3 suite cost; gi32 alone 21 subset playouts = 130 s), depth-0
    // stage 1 + topk 5 measured WIN-TURN-IDENTICAL over the 50-game d3 set at 1.5x -- while
    // the same settings forced fleet-wide moved 6 smoke cases (fluctuator), so this must not
    // be a global default. Env twins MTG_BOTTOM_EVAL_DEPTH/_BUDGET/_TOPK override these when
    // EXPLICITLY set (A/B hatch).
    int bottom_eval_depth     = -1;   // -1 = unset (rollouts at real play depth)
    int bottom_eval_budget_ms = -1;   // -1 = unset (rollouts at real play budget)
    // A hand with one of these cards uses the larger guard budget/depth and
    // skips the profile unit cap for its entire bottoming choice, provided one
    // optional companion is also present.
    // This protects high-impact keep/bottom comparisons without raising the
    // trial budget for every hand. Empty any-card list => no guard.
    std::vector<std::string> bottom_eval_guard_cards;
    // Optional companions: at least one must also be in the hand before the
    // any-card guard fires. Burgeoning needs the costly trial when it competes
    // with a high-output land for a keep slot.
    std::vector<std::string> bottom_eval_guard_companion_cards;
    // An already-held stronger land-drop enabler can make this comparison
    // straightforward; skip the expensive guard when any excluded card is held.
    std::vector<std::string> bottom_eval_guard_exclude_cards;
    int bottom_eval_guard_budget_ms = -1;
    int bottom_eval_guard_depth = -1;
    // A second, narrower guard fires only when every listed card is present.
    // It can preserve a resource-sensitive bottom choice without paying the
    // larger any-card guard budget on unrelated hands.
    std::vector<std::string> bottom_eval_guard_all_cards;
    int bottom_eval_guard_all_budget_ms = -1;
    int bottom_eval_topk      = 0;    //  0 = no refine stage
    // Finer than bottom_eval_budget_ms: the bottoming rollouts' per-decision budget in raw WORK UNITS
    // (a virtual ms is 900), for decks whose bottoming choice is flat all the way down to 1 ms
    // (Prevent Damage: b10 / b5 / b2 / b1 played identical games). -1 = unset. Env twin
    // MTG_BOTTOM_EVAL_UNITS overrides when explicitly set.
    int bottom_eval_units     = -1;

    // KEEP-TABLE NAME ALIASES (mulligan.keep_table_alias = [{name, as, why}], per deck, explicit,
    // TEMPORARY). A hand card named `name` is looked up in the exhaustive keep/bottom table as `as` --
    // only when the table has no bucket for `name` and has one for `as` (WithKeepTableAlias). It exists
    // for a table generated before the decklist changed how it names a card: Snow's 2026-09-25 table
    // buckets the MDFC as Kaldring, the Rimestaff, but the list has played it as its front face Jorn,
    // God of Winter since 2026-10-03, so every hand holding Jorn missed the table and fell through to
    // the clairvoyant trial-game bottomer (79-91% of the units of Snow's slowest suite games). LOSSY:
    // the table's numbers for that bucket were learned for the other card's play. USER 2026-10-10:
    // "Let's point Jorn at Kaldring for the time being" (regenerating the table is too expensive now).
    // Remove the entry when the table is regenerated on the current list. A missing `why` is an error.
    struct KeepTableAlias { std::string name, as, why; };
    std::vector<KeepTableAlias> keep_table_alias;

    // Per-deck SEARCH-LEAF fidelity (top-level `search_leaf_depth` key): the lookahead depth of
    // the horizon rollout that scores every leaf of the commit-the-line search (FSLineWin ->
    // SimulateToEnd). Unset (-1) => the engine default (1 = a 1-ply lookahead at every rollout
    // turn) => byte-identical. 0 = a pure greedy playout. WHY per-deck: the 1-ply leaf runs
    // SolveWithLookahead at EVERY simulated turn of EVERY leaf, i.e. one greedy subset walk per
    // enumerated candidate per turn; on Melira the greedy walk cannot prune (its actions are free
    // sac/exile activations, 99.5% of visited subsets survive every feasibility test) so the leaf
    // owned 93% of a d3 game. depth 0 measured 6.5x faster on the 50-game d3 set at equal-or-better
    // win turns (see docs/design/analysis-Melira Pod.md, 2026-09-08). Env twin MTG_FD_LEAF_DEPTH
    // overrides this when EXPLICITLY set (A/B hatch) -- same precedence rule as bottom_eval_*.
    int search_leaf_depth = -1;
    // ...and the depth of the horizon rollout's FIRST simulated turn (outermost rollout only;
    // top-level `search_leaf_first_turn_depth`, -1 = same as search_leaf_depth). One searched
    // ply at the horizon applies + simulates resolution-driven kills the greedy projection
    // cannot see (Pod -> Redcap loop), which is where a pure greedy leaf mis-ranked Melira's
    // setup turns; the remaining rollout turns stay greedy. See TurnSolver's thread_local.
    int search_leaf_first_turn_depth = -1;

    // Curve requirement for the opening hand. See CurveCheck enum above.
    // None and TwoDrop are the most common; OneDrop and OneAndTwo exist for decks
    // whose analysis requires distinguishing T1 presence from T1+T2 coverage.
    CurveCheck curve_check = CurveCheck::TwoDrop;

    // Keep unconditionally once hand reaches this size (London mulligan stop point).
    int stop_at = 4;

    // THERE IS DELIBERATELY NO vial_target_mv HERE. Aether Vial's charge ceiling is a pure
    // function of the DECKLIST, so it is derived by GoldFishRunner::DeckVialTargetMv and stamped
    // onto the GameState by StampDeckTraits -- never carried on a profile. Removed 2026-09-29
    // after the same defect landed three times: a profile that belongs to a different decklist,
    // or simply omits the key, reads as 0, and 0 means the Vial never gains a counter and can
    // deploy only mana-value-0 creatures. Read the DeckVialTargetMv comment before adding any
    // other field here that the decklist already determines.

    // Per-card marginal win-turn improvement for the opening hand scorer.
    // card_scores[name][0] = improvement from having the first copy in hand,
    // card_scores[name][1] = additional improvement from a second copy, etc.
    // Positive values mean the card improves the expected win turn.
    // Computed by the deck analyzer from empirical game data; empty = scoring disabled.
    std::map<std::string, std::vector<double>> card_scores;

    // Minimum hand score to keep without mulliganing (after hard filters pass).
    // hand_score = sum of marginal values for all cards in hand.
    // 0.0 with empty card_scores = scoring disabled.
    double hand_score_threshold = 0.0;

    // Analyzer-generated interpretable mulligan-KEEP model (decision tree over named features incl.
    // on-the-play and mulligan depth). When non-empty it REPLACES the static-filter + linear-score
    // keep path above (AIEngine::KeepHand); empty => legacy path (so existing decks are unchanged
    // until regenerated). Serialized in the profile JSON. See KeepModel.h / mulligan-model-direction.
    KeepModel keep_model;

    // Exhaustive bucketed keep policy (optional). When present and a hand resolves to a tabled
    // bucket composition, it OVERRIDES keep_model/static for the keep decision (see AIEngine::KeepHand).
    // SHARED (shared_ptr<const>): the table is large (antilife ~1GB / 366k entries) and read-only after
    // build, so every profile/AIEngine copy shares ONE instance instead of deep-copying it. This is what
    // keeps a THREADS=N goldfish batch from holding N copies (the per-thread AIEngine copies the profile);
    // sharing turns N*1GB into 1*1GB. Null (or ->empty()) => no policy; use HasExhaustiveKeep() to test.
    std::shared_ptr<const ExhaustiveKeepPolicy> exhaustive_keep;
    bool HasExhaustiveKeep() const { return exhaustive_keep && !exhaustive_keep->empty(); }

    // Durable human-authored keep constraints, loaded from a SEPARATE sibling file
    // (<deck>.constraints.json) -- NOT part of the profile JSON, so regenerating the profile never
    // clobbers them. Applied as a hard guard wrapping keep_model at runtime. Empty => no constraints.
    KeepConstraints keep_constraints;

    // Analyzer-trained mid-game PLAY evaluator (learned d0 replacement): ranks non-lethal turn-plans
    // by predicted expected win-turn inside TurnSolver::Solve. Loaded from the per-deck eval sidecar
    // (decks/<name>.eval.json) via AttachEvalSidecar; gated by MTG_EVAL_MODEL. Empty => heuristic
    // ranking (byte-identical). See KeepModel.h / docs/design/learned-d0-policy.md. Play only.
    MidGameEvaluator eval_model;

    // Analyzer-trained leaf VALUE model: predicts the deep-search win turn from a position, replacing
    // the search's horizon rollout (FSLineWin's SimulateToEnd) with an O(1) estimate. Loaded from the
    // per-deck value sidecar (decks/<name>.value.json) via AttachValueSidecar; gated by MTG_VALUE_MODEL.
    // Empty => the exact rollout (byte-identical). Its Score() is a WIN TURN (lower = better).
    MidGameEvaluator value_model;
    // Identity of the profile this model was attached for (the .profile.json path): keys per-deck learned
    // state (the emulated ladder's R/G) so a pooled batch never mixes decks. Set by AttachValueSidecar.
    std::string value_source;

    // Per-model "trust depth" for the value leaf (from the `value_trust_depth` key in <deck>.value.json).
    // The raw value leaf is a WEAK-but-cheap evaluator: measured, it reaches converged-heuristic quality only
    // at ~d5, and on an UNVERIFIED committed line below this depth it plays materially worse than the heuristic
    // (see docs/design/learned-d0-policy.md, 2026-07-11). The hybrid keeps the value-leaf line without the
    // (clairvoyant) heuristic escalation when its committed depth >= this; below it (and not a verified win) it
    // escalates to one heuristic search on the remaining budget. 0 (unset) => always eligible to escalate.
    // Decks whose value-leaf matches the heuristic at d5 (verified-win-dominated: knights/slivers) set 5.
    int value_trust_depth = 0;

    // Per-deck OPT-IN rollout allowance for the up-front escalation skip (`escalation_skip_r` key in
    // <deck>.value.json; see MTG_ESC_SKIP_PREDICT in TurnSolver.cpp). The skip predicts each heuristic pass as
    // the probe's tree at that depth plus R x its leaves; the fleet runs R = 0 (the bare tree walk, optimistic
    // and measured lossless). A deck that opts in prices the rollouts too, which skips more of the escalations
    // its take rule would discard -- but can skip a takeable one. 0 / absent => the fleet default. Set from the
    // deck's own measured heuristic cost per probe leaf (a low quantile of it), never fleet-wide: Melira's
    // rollouts cost ~1/30 of other decks' per leaf. It is a measurement of the leaf's probe, so valueleaf.sh phase
    // E.6 (scripts/esc_skip_stage.py) re-decides it after every leaf it installs; `valueleaf.sh skipcal` alone.
    // PER DEPTH: the sidecar value may also be an ARRAY, one R per heuristic-pass depth (d = 1, 2, ...; past its
    // end the last entry applies). A rollout from a deeper leaf has fewer turns left to play, so its cost per
    // leaf falls with depth (Selesnya's median: ~200 at d1 to ~23 at d5), and one constant fitted at d1
    // overprices the deep passes the ladder's start gate extrapolates from. A scalar is a one-entry array.
    // Empty => the fleet default (R = 0). Fit with scripts/esc_skip_calibrate.py (q = 0.10 of the deck's own
    // per-leaf rollout cost at each depth). Held-out paired A/B vs R = 0 (2026-10-13, 23,200 games over six
    // decks): 0 games slower; Selesnya -7.8% units with 0 / 6000 changed, where its constant 74 (-12.9%) had
    // turned a T8 win into no win.
    std::vector<double> escalation_skip_r;

    // Per-model "never fall back to the value-leaf line" flag (`value_no_fallback` key in <deck>.value.json).
    // The hybrid escalates an unverified line to the heuristic, then TAKES that result only if it clears the
    // take-crossover (heuristic reached deep enough to beat the value-leaf line, ~ committed - kValueTrustOffset);
    // otherwise it FALLS BACK to the value-leaf line. For a deck whose leaf is weaker than the uniform crossover
    // assumes (Hinata: measured LP 6.0250 with fall-back vs 5.9917 always-take, s1001), that fall-back keeps a
    // worse line ~1/3 of escalations. Setting this true makes the deck ALWAYS take the escalation (never fall
    // back), at ANY depth. Default false => the crossover rule is unchanged (byte-identical). Decks whose leaf
    // IS good at d5 (knights/slivers) must leave this false. See hinata-escalation-budget-restore FOLLOW-UP 13.
    bool value_no_fallback = false;

    // Table-driven take-crossover (`value_fallback_crossover` in <deck>.value.json), DERIVED from the measured
    // value-leaf x heuristic depth table: value_fallback_take_at[c] = the shallowest heuristic depth hc* that
    // BEATS the leaf committed at depth c (min{hc: H_hc < V_c}). At runtime, after escalating a leaf line
    // committed at depth c, the hybrid TAKES the heuristic iff hcommitted >= value_fallback_take_at[c], else it
    // keeps the leaf. This REPLACES the uniform offset proxy (kValueTrustOffset assumed every c falls back at
    // c-offset) with the per-committed-depth measured crossover -- weak-leaf decks fall back sooner, strong-leaf
    // decks keep the leaf longer. Indexed by committed depth (index 0 unused); clamp c to [1, size-1]. A value >
    // value_fallback_max_depth means "never fall back at this c" (leaf >= any heuristic). Empty => no table =>
    // use the legacy uniform offset + value_no_fallback. See value-leaf-table-in-metadata; docs learned-d0-policy.
    std::vector<int> value_fallback_take_at;   // [committed depth c] -> hc*; empty = no table
    int value_fallback_max_depth = 0;          // table covers depths <= this (clamp beyond)

    // Per-deck play policy (see the ValuePlay comment above). Absent (present()==false) by default => the
    // resolver falls back to BuiltinDefaultPlay(). Parsed from <deck>.value.json by AttachValueSidecar.
    ValuePlay value_play;

    // The universal fallback play policy for a fully-bare run with no ENABLED value_play: exactly the current
    // d5 gate setting (depth 5, budget 20 virtual-ms). Not a block (never stored in a profile), just the
    // resolver's default. See ResolvePlaySettings below.
    static ValuePlay BuiltinDefaultPlay()
    {
        ValuePlay v;
        v.target_depth = 5;
        v.budget_ms    = 20;
        v.enabled      = false;
        return v;
    }

    // Clamp `committed` to the measured range and return hc* (the heuristic depth at/above which to take the
    // escalation). Precondition: !value_fallback_take_at.empty().
    int FallbackTakeAt(int committed) const
    {
        const int hi = static_cast<int>(value_fallback_take_at.size()) - 1;   // max measured committed depth
        int c = committed < 1 ? 1 : (committed > hi ? hi : committed);
        return value_fallback_take_at[c];
    }

    static MulliganProfile DefaultProfile() { return {}; }
};

// Effective play settings resolved from an explicitly-requested depth/budget and the profile's value_play.
// `source` is a human-readable tag ("cli" | "value_play(derived)" | "value_play(default)" |
// "cli(--ignore-play-profile)") that callers PRINT so the run's play settings are never hidden.
struct PlaySettings
{
    int         depth     = 0;
    int         budget_ms = 0;
    const char* source    = "cli";
};

// Resolve the effective (depth, budget_ms) from an explicit request and the deck's value_play.
//   req_depth / req_budget < 0  => "not given" (no --depth / no --budget-ms / manifest omitted the key).
//   ignore_play                 => bypass an ENABLED block entirely (the --ignore-play-profile escape hatch).
// Only an ENABLED value_play (drives()==true) participates -- an unenabled block is a pure recommendation and
// is ignored here (so recording recommendations is byte-identical).
//
// DEPTH and BUDGET are treated ASYMMETRICALLY, because they are different kinds of thing:
//   * DEPTH is the PLAY POLICY (how deep the deck thinks). An enabled block OWNS it -- overriding it with
//     --depth is the ambiguous/guarded case => ERROR unless --ignore-play-profile.
//   * BUDGET is a RESOURCE KNOB (how long it may think), independent of the policy. --budget-ms freely
//     OVERRIDES the block's budget while keeping the profile's depth -- e.g. the overnight deep bug-net runs
//     the SHIPPED depth under a generous budget (burn d6 / budget-80). No error, and the [play] line shows
//     the per-field source.
// With no enabled block (or --ignore-play-profile), each field falls to the explicit CLI value or its normal
// default (0), byte-identical to today; a fully bare run with no enabled block => the built-in d5/20 default.
// See the truth table in docs/design/value-leaf-fallback-table.md "SETTLED DESIGN".
inline PlaySettings ResolvePlaySettings(const MulliganProfile& p,
                                        int req_depth, int req_budget, bool ignore_play)
{
    const bool depth_given   = (req_depth  >= 0);
    const bool budget_given  = (req_budget >= 0);
    const bool enabled_block = p.value_play.drives();   // adopted policy only; recommendations are ignored

    if (enabled_block && !ignore_play)
    {
        if (depth_given)
        {
            throw std::runtime_error(
                "value_play depth is ENABLED for this deck (target_depth=" +
                std::to_string(p.value_play.target_depth) + "); omit --depth to use it (pass --budget-ms "
                "alone to override just the budget), or --ignore-play-profile to override the depth too.");
        }
        // Profile depth (the policy); budget from the block unless --budget-ms overrides the resource knob.
        const int budget = budget_given ? req_budget : p.value_play.budget_ms;
        return { p.value_play.target_depth, budget,
                 budget_given ? "value_play(depth)+cli(budget)" : "value_play" };
    }
    if (depth_given || budget_given)
    {
        // No enabled block, or --ignore-play-profile. Explicit CLI wins per field; an OMITTED depth falls
        // to the built-in default depth (d5), NOT 0 -- a model-less deck asked to search (a budget given
        // with no --depth) must not silently collapse to greedy depth 0, which ignores the budget. This
        // makes the "budget given, depth omitted" case consistent with the fully-bare d5/20 default below.
        // An explicit --depth still wins ("unless we specify otherwise" -- e.g. the d0/d3 coverage cases).
        const int def_depth = MulliganProfile::BuiltinDefaultPlay().target_depth;
        return { depth_given ? req_depth : def_depth, budget_given ? req_budget : 0,
                 ignore_play ? "cli(--ignore-play-profile)"
                             : (depth_given ? "cli" : "default(depth)+cli(budget)") };
    }
    // Fully bare run, no enabled block: the built-in d5/20 default.
    const ValuePlay d = MulliganProfile::BuiltinDefaultPlay();
    return { d.target_depth, d.budget_ms, "default" };
}
