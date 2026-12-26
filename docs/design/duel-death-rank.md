# MTG_DUEL_DEATH_RANK (D-7): default ON, and the two census flips

**USER ruling (2026-12-26, verbatim):** "Yes, staying on seems to make sense here. We should try to survive as long
as possible. Though I would look at why this made things worse in a game."

**What changed:** `MTG_DUEL_DEATH_RANK` / heurarm `DUEL_DEATH_RANK` is DEFAULT ON (`EnvOn(..., true)`, `=0` disables),
commit 878de135e on `wip/duel-deathrank` (off wip/ctl-integrated e01ddc579). A duel side's rollout that dies on the
projected opponent's turn publishes `kOppDeathBase - <death turn>` instead of `kInvalid`, so among no-win candidates
alive-at-horizon > dies later > dies earlier (TurnSolver `SimulateToEnd`; the ranking is SolveWithLookahead's root
loop). The sweep-17 unit test pins it off for its hold-alone block.

## Census and what it actually measured

Census: wip/duel-stage3-stack a7036f467, PGO binary sha256 7bb45463..., 200 paired deals over EE / Stompy / Merfolk /
Cyclone / MBurn (`build/scratch/duel/stage3_stack/`). Result: 2 flips, CPU 1.00x.

**Only SIDE A had DR.** The manifest put `b_flags` at the job's top level, but BatchRunner reads it only inside `"duel"`,
so side B played on defaults (DR off) in every `__DR` (and `__AH`) job. Any future manifest must put side-B flags inside
`"duel": {"b_flags": {...}}`. Per deck, the DR seat moved: MBurn -1 (flip 1), Cyclone +1 (flip 2), nothing else.

## Both flips are deterministic (not execution-context variance)

Isolated replay of the four jobs on the census binary (2 threads, lane): every digest and winner is byte-identical to
the census (`build/scratch/duel/deathrank/r1.err`). A second, traced replay (`MTG_NCK_TRACE=1`) of the MBurn DR game
is identical too (`t1.err`).

## Flip 1: CEN__MBurn__Merfolk__09 (MBurn = A, DR on), base MBurn won T5, DR lost round 6

- **First divergence:** MBurn's T1 (the opening hand is Mountain, Swiftspear, 2x Rift Bolt, Light Up the Stage,
  Mountain). Base: Mountain, Swiftspear in main 1, attack for 1. DR: Mountain, Swiftspear in **main 2**, so it gives up
  the free haste point. Merfolk (B, DR off) makes identical decisions until the boards differ. From there the games are
  unrelated (B plays Hexcatcher T3 rather than Adept, double-blocks Swiftspear T3, and so on).
- **Mechanism:** NC-K (K=8 joint samples) at T1. Win turn per candidate on each sample (`[nc-k]` trace):

  | candidate | k0 | k1 | k2 | k3 | k4 | k5 | k6 | k7 |
  |---|---|---|---|---|---|---|---|---|
  | Mountain + Swiftspear main 1 (attacks) | 4 | 6 | 4 | 4 | 4 | **no win** | 4 | 10 |
  | Mountain only (Swiftspear main 2) | 4 | 6 | 5 | 4 | 4 | **8** | 4 | 10 |
  | idle pass | 5 | 7 | 5 | 5 | 5 | **5** | 5 | 9 |

  Seven of eight samples' own searches proposed Swiftspear in main 1 (agree0=7). `nck::Pick` ranks by samples WON
  first, so 8/8 beat 7/8 and sample k5 alone flipped the play (`pick=1 changed=1`).
- **Why DR is involved at all:** in the base game every T1 line on every sample was "no win", so NC-K had nothing to
  aggregate (cands=1) and the majority answer played. With DR on, the rollout's own-turn plans (RolloutPreCombatSolve ->
  SolveWithLookahead at depth >= 1) prefer the line that survives longer, so rollouts survive and reach wins. The win
  turns then become finite, and the aggregate starts to discriminate on them. DR is doing what it was built for. The
  flip is NC-K reading one sample's noise.
- **k5's scores are inconsistent among themselves:** the idle pass wins T5, the land-only line T8, and cast-and-attack
  not at all. Not making the land drop cannot really be three turns faster than making it. The per-sample
  restricted-root scoring (depth 4, ~90K units each) is noisy, and "samples won first" lets one noisy sample outvote
  seven. The extra point of damage is the only thing that separates cand 0 from cand 1. Neither line needs hidden
  information, so this is a non-clairvoyant loss of 1 point on T1. The game result after that is the chaotic
  downstream of a different board.
- **Verdict:** a real, deterministic flip on the DR side's own decision. It is **not (a)**: the death-turn score is never
  compared against a valid line here, and every candidate in question WINS on most samples. It is **not (b)**: B had DR
  off, and its play did not move until the boards differed. It is **not (c)**: it reproduces byte-identically in
  isolation. The root cause sits outside the lever: NC-K's per-sample scores are noisy, and the samples-won-first
  aggregate is fragile to that noise. DR only made T1 win turns finite, which exposed it. No DR change fixes this. Note
  also that `nck::Aggregate` counts every no-win sample as `max_turns + 1`, whatever the death turn, so the K
  aggregate ignores DR's ordering entirely.

## Flip 2: CEN__Cyclone__Merfolk__05 (Cyclone = A, DR on), base Merfolk won round 4, DR Cyclone won round 5

- **First divergence:** Cyclone's T1. DR cycles Street Wraith in main 1 (pays 2 life) where base waited until T2. DR's
  sample searches now find T5 wins for the cycle line ("no win" for everything in base). The DR game goes on with
  Ponder T2, Remand held up T3 (it counters Merfolk's Hexcatcher, which in the base game countered Seething Song T4),
  then Cyclone -> extra turn -> Emrakul T4, and the kill in round 5.
- **Verdict:** a GAIN for the DR side, not a Merfolk regression. Merfolk had DR off, and its decisions are identical
  until Cyclone's changed board. Deterministic (isolated replay identical).

## Follow-ups (not done here; neither is a DR defect)

1. **NC-K sample noise / aggregate fragility** (flip 1). On one sample, the idle pass scored T5, the land drop T8, and
   cast-and-attack no win. A fix would either make the per-sample restricted-root scores consistent or make the
   aggregate robust to a single outlier sample. That is NC-K valuation work: user-owned, and needs its own A/B.
2. **DR inside the K aggregate.** No-win samples all count as `max_turns + 1`, so "survive longer" does not reach the
   K = 8 choice. Whether the aggregate should break ties among no-win samples by death turn (as the K = 1 root does)
   is a valuation question for the USER.
3. **Both-sides measurement.** The census never ran DR on side B. A re-run with `"duel": {"b_flags": ...}` (or simply
   the new default) on a fresh seed set would measure the default as it will actually ship.

## DR in the K aggregate: the death-turn tie-break (2026-12-26, follow-up 2 implemented)

The USER's D-7 ruling ("We should try to survive as long as possible") settles follow-up 2, so it is implemented as
part of DR (no new lever; `MTG_DUEL_DEATH_RANK=0` / heurarm `DUEL_DEATH_RANK` off disables it with the rest of DR).

- **The order** (`nck::Pick`, NcK.h): (1) more samples won; (2) lower summed win turn, no-win = `max_turns + 1`;
  **(2b) NEW: the larger summed survival turn over each candidate's no-win samples** (`Agg::surv`); (3) the root's
  land-drop order (`LandTieKey`); (4) the candidate order. (2b) only separates candidates EXACTLY tied on (1) and (2):
  it never outranks a sample won or a turn of mean win turn, and it removes no candidate (the idle pass stays scored on
  every sample). A candidate with no survival data counts as alive everywhere, so it is never ranked down for missing
  data.
- **The measurement** (AIEngine K block): only when two or more candidates tie with the best on (1) and (2) and one of
  them has a no-win sample. For each such (candidate, no-win sample): the side's own lookahead
  (`SolveWithLookahead`, the K = 1 engine's no-win fallback, at the decision depth with one decision budget) on that
  sample's view with its root restricted to the candidate (`nck::t_swl_filter`), and the committed line's graded leaf
  (`TurnSolver::LastCommittedTieBreak`) mapped by `nck::SurvivalTurn`: `kOwnDeath` -> 0, DR's
  `kOppDeathBase - d` -> d, anything else (alive at the horizon, a win, unmeasured) -> `max_turns + 1`.
- **The lookahead root filter** (`nck::t_swl_filter`, read by `SolveWithLookahead`'s outermost solve outside a rollout,
  which takes it so nothing nested sees it): drops every root candidate whose key is not admitted; the idle pass is
  appended only when `"<pass>"` is a key and is then SCORED even alone; nothing admitted returns an empty plan with no
  grade. A root candidate that dies on the opponent's FIRST notional turn leaves SWL's ranking at the root, so when
  every admitted candidate did, nothing committed and no grade existed; under the filter only, SWL then publishes DR's
  own value for that death (`kOppDeathBase - turn`). Inactive filter = byte-identical.
- **Trace**: `[nc-k]   death c= k= admitted= win= tb= surv=` per measurement; the decision line gains `drtie=` (the
  tie-break changed the pick) and `drm=` (measurements made).
- **Tests**: `test/unit/test_duel_nck.cpp` -- "the death-turn tie-break orders exact ties by how late each candidate
  dies, never more" (pure order) and "the lookahead root filter scores only the admitted root decision and measures its
  death turn" (Nourish at 3 life: pass dies after T4, Nourish after T9; absent key; DR off).
- It does not touch flip 1: there cand 1 won 8/8 samples against cand 0's 7/8, so (1) decides before (2b) is read.

## Flip 1, world k5 root-caused: a FIT rollout-depth (budget) artefact, not a bug (2026-12-26)

Replay: round 1 only (`MTG_DUEL_STOP_AFTER_ROUND=1`) of `CEN__MBurn__Merfolk__09__DR` on the e7bc7fbaa Release binary,
with `MTG_NCK_TRACE MTG_P12_FIT_TRACE MTG_FS_ROOT_DUMP=1 MTG_FS_ROOT_DUMP_SIM=1 MTG_DUEL_FC_TRACE`
(`build/scratch/duel/deathrank2/a1.err`). The K = 8 table reproduces exactly.

**How a sample's win turn is made.** Midrange Burn's sidecar is `{ladder: single, leaf: none}`, i.e. the FIT shape: a
LEAFLESS probe ladders as deep as the decision budget (90,000 units here) allows, then ONE rollout pass runs at the
deepest probe depth whose estimated cost fits what the probe LEFT (`dpass`; at least d1). The `want_depth` /
`reached` in the `[nc-k]` lines is the probe depth, not the rollout depth that produced the win turn.

**k5, per candidate (`[p12fit]`):**

| candidate | search | probe used / left | rollout pass | win |
|---|---|---|---|---|
| Mountain + Swiftspear (cand 0) | restricted | 90,474 / 0 (d4) | **d1**, 362 units | none |
| Mountain only (cand 1) | own, UNRESTRICTED (budget split over every root plan) | 96,750 / 0 (d4) | **d1**, 3,872 units | T8 |
| idle pass (cand 2) | restricted | 49,467 / 40,533 (d4) | **d3**, 40,308 units | T5 |

- k5 is a race the side loses unless it kills by T5: sample 5's Merfolk forecast hits for 7 over its three forecast
  turns and its board keeps attacking after that. Every d1 rollout of cand 0 (a greedy playout from T2) dies on Merfolk's
  turn 4 or 5 with Merfolk at 9-12 life (362 units for 11 root variants: short, dying rollouts).
- The pass's T5 win is a d3 line: searched T2-T3 that DEVELOP Swiftspear, then the rollout's T4 Light Up the Stage +
  Skewer, T5 Rift Bolt + Skewer and the Swiftspear attack. Cand 0 is the same plan one turn earlier, and it would find at
  least that line. It never looked: its leafless probe (the land drop opens a wider tree, d4 cost 87,080 against the
  pass's 48,950) spent the whole budget, so only the d1 pass could run.
- So the three k5 values come from three DIFFERENT fidelities (d1 restricted, d1 unrestricted, d3 restricted). That is
  the inconsistency ("the pass three turns faster than the land drop"), and samples-won-first lets that one sample
  decide. The other seven samples show the same pattern (the land-drop searches get d1-d2, the pass gets d2-d3) but win
  turns are close there.
- **The opponent side was checked**: Merfolk's forecast for sample 5 is a strong but legal draw (Vial, Kumena's Speaker
  development), the hook applies it unchanged to every candidate (nothing on our T1 board alters a forecast at T1), and
  the dying rollouts die to that board. No defect in the opponent model or in the per-sample continuation (each
  restricted search runs on its own sample's view with that sample's forecast installed; caches are cleared per sample).
- **Verdict: (b), a budget/horizon artefact of FIT inside the K aggregate**, not a bug: every candidate on every sample
  gets one decision budget, but how deep its ROLLOUT pass goes depends on how much the leafless probe of that candidate
  spent, so per-sample win turns are compared across fidelities.
- **Confirmed at 4x budget, and more budget does NOT cure it.** Replay with `duel.a_turn_budget_ms` 400 (360,000 units;
  the job-level `budget_ms` and `duel.budget_ms` do not set side A's in-duel budget, so two earlier "b80" replays
  repeated the b20 numbers exactly): cand 0 on k5 still runs its probe to d4 (345,796 units; 366,262 used, 0 left), so
  its rollout pass is again **d1** (400 units, no win), while the idle pass's probe costs 49,467 and its pass runs at
  **d3** (T5). The land-drop tree's leafless d4 grows to whatever the budget is, so the land-drop candidates' rollout pass
  stays at d1 at any shipped budget: a FIT allocation artefact, not a shortage. Same K table otherwise (cand 0 7/8 vs
  cand 1 8/8; a completeness round added `Mountain + Rift Bolt`). This is the case `MTG_NCK_COMMON_FIDELITY` targets:
  the probe's own d3 estimate for cand 0 (117,352 at b100) is far inside the 25x overrun allowance.

## Robustness proposal (task 3; DEFAULT OFF, the USER's call)

1. **Shipped as a lever: `MTG_NCK_RESCORE_OWN`** (heurarm `NCK_RESCORE_OWN`, per job). Each sample's own proposal is
   re-valued by the same restricted search the rivals get, instead of reusing the unrestricted search whose budget was
   split over every root plan. This removes one of the two asymmetries (in k5: the land drop's T8). It does NOT fix the
   larger one (cand 0's d1 against the pass's d3, both restricted). Cost: about K more restricted searches per
   K decision that has two or more candidates.
2. **Built as a lever (default OFF): common fidelity per sample (`MTG_NCK_COMMON_FIDELITY`, heurarm
   `NCK_COMMON_FIDELITY`, per job).** Each outermost FullSearchLineHybrid records the depth of the FIT rollout pass behind
   its line (`nck::t_fit_depth`; 0 = no pass ran, e.g. a verified probe win; sample 0's own depth comes from the K = 1
   search that precedes the K block). After the score pass and the completeness rounds, `nck::FidelityTargets` lists, per
   sample, every present candidate with a known depth below the deepest known depth on that sample; each is re-scored by
   the same restricted search with the FIT pass floored at that depth (`nck::FitFloorScope` / `FloorFitDepth`: never
   below the affordable depth, never above the probe's depth; the 25x overrun ceiling and the step-shallower retry are
   unchanged, so the pass always ends). The new value replaces the old one only if the re-score really ran deeper. Only
   the outermost hybrid search obeys the floor or records (`nck::t_fsh_nest == 1`, outside rollouts), so a nested
   opponent model never does. A re-pricing of where budget goes: no candidate is removed, `<pass>` included. Inert on
   decks whose hybrid shape is not FIT (no rollout depth is recorded, so no target exists). Trace: `[nc-k]   fid c= k=
   depth a->b (floor f) win x->y used= taken|kept`, and `fid=` on the summary line. Cost: one extra decision budget per
   target plus the floored pass's overrun allowance. In k5 it would re-score cand 0 at d3 (and the land drop at d3).
   **Checked on the flip decision** (CEN__MBurn__Merfolk__09 T1, `MTG_DUEL_STOP_AFTER_ROUND=1`, binary fbc48a79c):
   OFF reproduces the census table exactly (`fid=0`). ON re-scores 13 (candidate, sample) values, all deeper
   (`depth 1|2 -> 2|3`). Cand 0 (Swiftspear main 1) goes `4 6 4 4 4 nw 4 10` -> `4 6 4 4 4 5 4 5` (k5 no win -> T5,
   k7 T10 -> T5), cand 1 (land only) `... 8 4 10` -> `... 5 4 7`, the pass is unchanged. Pick: cand 0, the DR0 choice
   (`changed=0`), so the flip disappears. K-stage cost: extra units 870,171 -> 2,494,742 (about 2.9x on this decision).
3. **Measurement plan for either lever:** a both-sides paired A/B on fresh seeds over the five-deck small set (DR on in
   both arms, `"duel": {"b_flags": ...}` for side B), 200+ deals, reporting per-deck win rate and win turn with
   standard error, `[nc-k] changed=` rate, and CPU ratio. Then root-cause every deal that flips to a loss (two-stage,
   with a second seed set for variance) before any adoption question goes to the USER.
