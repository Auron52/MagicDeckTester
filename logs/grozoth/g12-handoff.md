# Grozoth G12 handoff (2026-12-27)

Worktree `/workspaces/MagicDeckTester2/.claude/worktrees/grozoth`, branch `grozoth-analysis` (LOCAL: never push, never
merge; the parent lands). Ledger: `docs/design/analysis-Grozoth.md`, section **G12**. Scratch:
`/workspaces/MagicDeckTester2/build/scratch/claude/grozoth/g12/` (binaries: `mtg.base` = src 0c5cbbf1e, `mtg.diag` =
+dup-diff samples, `mtg.ttf` = HEAD src 4d4eaa8e0, the transmute-twin fold build).

## Done
- `4d4eaa8e0` G12: transmute-twin fold (`MTG_TRANSMUTE_TWIN_FOLD`, SOUND identity fold, default ON, env-only -- no
  heurarm slot yet, adding one rebuilds 237 TUs) + `MTG_DUP_DIFF_SAMPLES` / field-level dup-diff diag; ledger G12.
- Task 1 finding: `MTG_CAND_DEDUP` is inert because a duplicate is only recognisable post-apply, after its `la_cand`
  unit, copy and apply; everything a post-apply skip removes is already free (solve memo / leaf TT are unbilled
  per-search memos; axis variants are already skipped post-apply). Re-run: OFF == ON byte-identical on g04 (digest
  bfaab536d590718e, 177,124 units, solve-memo hits 11,397 both). The removable cost is unit+copy+apply, and needs a
  PRE-apply witness fold. Dup classes on g04 (14,861): transmute twins ~6,000; Grozoth ETB tutor fan 1,668;
  positioned-land twins 2,171; bp variants 1,797; Karoo self-LOOP bounce pins 652-1,444. No plain repeats
  (`dedup_exact NON-BP repeats=0`).
- The transmute fold folds only 268 of 14,196 matched twins on g04 (verify 268 ok / 0 MISMATCH; 177,124 -> 176,864
  units): 11,284 bases ran NO transmute step (hypothesis, unverified: the apply stops at a pending hand-entry node
  before the trailing pass), 2,644 hit a breakpoint.
- Task 2 investigated, not built (ledger G12 "The no-win fallback"): the fallback adds the graded no-win ranking
  (leafeval t_tb, then plan.value) that FSLineWin lacks; g20 T2-T5's completed passes are 1-unit memo answers and the
  last pass truncates, so no grades exist to reuse; the design (grade in SearchLine, carried through every no-win memo,
  counted only from full-cutoff no-wins) is written in the ledger.

## Remaining, in order
1. Read the 24-game fold A/B (`g12/ab24/{on,off}.log`, `.gamecost` in `g12/ab24/{on,off}/`; DONE marker
   `g12/ab24/DONE`) -- see "Measurements" below for what was in at handoff.
2. Check the BOUNCE FOLD on Karoo LOOP pins (possible soundness hole, flag to the parent): `BounceFoldMemo::SiblingOf`
   computes `min(bounce_choice, width - 1)` and a loop pin is `n*64 + k` (kKarooLoopStride), so a loop variant could
   map onto a non-loop sibling. Run g04 with `MTG_BOUNCE_FOLD_VERIFY=1 MTG_BOUNCE_STATS=1` (single game, 1 thread,
   `MTG_RSS_CAP_GB=4`) and read `[bounce-stats] fold verify ok= bad=`; bad > 0 is a defect to fix (decode the loop pin).
3. Larger dup classes (pre-apply witness folds, same shape as SummitTwinFold): find why 11,284 transmute bases run no
   step (`MTG_DUP_DIFF_SAMPLES` pairs + a probe of where the apply stops); Grozoth ETB tutor fan (`tutor_choice`
   resolving to take-all); Karoo loop pins in BounceFoldMemo (loop-aware resolved key).
4. Task 2 (the no-win fallback) per the ledger design: TurnSolver.h `SearchLine` grade field (wide rebuild), FSLineWin /
   FSLineTail best-updates, every no-win memo store/hit, full-cutoff-only grades; then validate as a play change.
5. Task 3 (first-pass ordering heuristic, flag default OFF) only if 1-2 leave the gate failing (they will: the fold is
   ~0.2%, the fallback ~7.6% for Grozoth; the gate needs ~24%).
6. Task 4: the 100+100 gate run (`g12/gate100.sh`, manifest `g12/gate100.json`, binary `mtg.ttf`, 2 threads) -- see
   "Running jobs". Read with G11's method (`g11/gate.py` reads `.gamecost`: real units = units - bottom units).
   NOTE: `scripts/suite_gate.py` in this worktree has NO `--probe` option (the brief named it; it may exist on the
   shared branch); the gate is computed like G11's gate.py.

## Running jobs at handoff
- None. (Finished: task 4 gate run, PID 1263332 (`setsid nohup g12/gate100.sh`), 200 jobs (100 Grozoth d5 b20 + 100 Hinata shipped,
  seeds 2002-2101 gi 0-99, interleaved), 2 threads, binary `g12/mtg.ttf`. Output `g12/gate100/batch.{log,err}`,
  `.gamecost` / `.wins` in `g12/gate100/logs/`, DONE marker `g12/gate100/DONE` (`rc=N`). Read it with G11's
  `g11/gate.py` method (point `new` at `g12/gate100/logs/*.gamecost`; real units = units - bottom units). Done; result in the ledger.)

## Measurements
- g04 (s2006 gi4): base 177,124 units, digest bfaab536d590718e; `MTG_CAND_DEDUP=1` identical; transmute fold ON
  176,864 (same digest); verify 268 ok / 0 MISMATCH.
- 24 cost-probe games (`g12/ab24/`): fold ON vs OFF 24/24 identical digests, win-turn sum 116 / 116, real units
  1,473,823 vs 1,474,207 (-0.03%). 1,788 folded of 68,726 matched; 61,046 bases ran no single unpaid step; 5,892 hit a
  breakpoint.
- Pointer for the "no step" question: the final trailing pass is `apply_trailing_activations(own_final)` near
  TurnSolver.cpp:97390 (`if (!human_seq)`); look for ApplyPlanDirect returns between the cast loop and there (a
  pending breakpoint / hand-entry node), and whether those count in the EtbcFold witness's breakpoint channel.

- GATE (100 Grozoth + 100 Hinata, complete, rc=0): units **0.934 +- 0.134 (1 SE), FAIL vs 0.65** (Grozoth 63,992 /
  Hinata 68,490 real units per game); ms 2.26x +- 0.51 (contended). Ledger updated.

## Open questions for the USER (surfaced; not blocking)
- Carried: move the breakpoint roadmap / bounced-land exemption ahead? Default: keep the USER's order (last).
- Billing evidence only (unit calibration is the USER's): a post-apply duplicate pays its la_cand unit + copy + apply
  (~8% of g04's units); unchanged.

## USER rulings (verbatim)
From the G12 brief (2026-12-26 / cache):
- "We can't break "the hit charges what a miss would" for the shared cache. That was an intention design decision to
  keep games consistent everywhere."
- "I consider it a bug if we have to open main 2 just to reconsider options."
- "Unless it is truly something relevant to going after combat … it should be either considered by the original line
  or after a breakpoint. We often seem to use the second main as a crutch to fix issues with our line or breakpoint
  handling."
Carried from g11-handoff.md (verbatim there; copied):
- "Are single plans not able to play multiple land drops? That seems kind of suboptimal if they cannot for any decks
  that have cards that allow more than one. If we don't allow this then what is the reasoning and how to we avoid
  issues?"
- "Yeah, I can't see a great reason for the additional breakpoints on additional lands. We could potentially even
  allow additional lands when an exploration or fastbond is played in the line. But yes, the question is whether doing
  it this way is an actual positive. I would initially expect that to be the case since it avoids reconsidering
  cards. It would be great if it actually helped decks like Blood Sun and Maze's End which are difficult cases."
- "But this is a follow-up step." (the broad bounced-land exemption)
- "The 0.65 is preferably wall time, but on this box we should use work units because of contention." (2026-12-26,
  via the G10 brief) -- gate on units, report ms beside them.
- Cost bar shape: "I guess comparing play settings of the deck to play settings on Hinata is the primary thing. They
  don't need to be the same settings, but what we ship for the deck." PRIMARY = Grozoth d5 b20 (no profile) vs Hinata
  shipped (value_play d5 b30), interleaved, real-game cost only; d3 vs d3 secondary.
- THE GOAL: "real-game cost at most 0.65x Hinata. Real game means excluding the new deck's bottoming (mulligan trial)
  cost. Only the USER grants exceptions, and agents never propose one."
- Breakpoint minimisation (LAST): "I would also be curious as to whether we need the ability breakpoints after landing
  or if we should add all of that to the plan at the start. This item can wait until last, but really the only 100%
  required breakpoints are for cards going into hand, particularly those that are unknown. For now we can keep it
  limited to cards going into hand and abilities and then consider whether we want to integrate the ability option.
  If removing the breakpoints is a big help we could even consider then allowing access to tutored cards or the like.
  I'm not sure this is a good idea or needs to be done, but it is an option if there is headroom to be gained.
  Essentially the only breakpoints we can't really avoid are those requiring clairvoyance (potentially ignorable in
  clairvoyant goldfishing) or started by opponent action in 1v1. That said, it might not be worth doing this level of
  breakpoint pruning, because the complexity of putting together plans can be higher."
- Karoo cycle: "I see. I wonder if it makes sense not to count the bounceland cycle as a breakpoint. I think it does
  because the Bounceland is not a new card. It was in the hand originally and ends in the hand. Essentially we should
  be able to use the land drops there just as generators of mana." / "Though I guess we need to be a bit careful to
  ensure we can multi-play those lands. If they were in hand originally and returned we should be able to play them
  again as part of the same plan or this won't work." / "So that would be as true for the regular land you bounced as
  the bounce land you returned as-is." / "Yes, that simplifies things for now. We might want to try allowing replay of
  any bounced land without a breakpoint if skipping that more common breakpoint would be a notable saving. That could
  be particularly helpful for decks that don't have multiple land drops as they wouldn't even need to consider
  replaying."
- Coordinator 2026-12-26 (mid G10): "On v2's default: if v2 is a SOUND cover, meaning nothing is unfindable at
  unlimited budget and the deferred wave still fans any plan that fails the check, then by repo rule it is a sound fold
  and defaults ON. It is not a USER-owned decision. ... It only becomes a USER decision if the A/B shows slower games
  that do not recover at d8 b0 ..., or if v2 turns out to be lossy." Also: "Hand off only once you pass ~250K."
- Coordinator (G10 brief): v2 is PLANNED work, not an open question. Re-pricing that only re-prices a finite budget is
  allowed; lossy routes need an A/B and a USER decision, default OFF. Caches must never change units or a decision.

## Standing brief rules (G12 brief)
- 2 threads total (engine + build; `MTG_BUILD_JOBS=2`); box shared under an 8-thread cap. `MTG_RSS_CAP_GB` on every
  engine run (12 batch / 4 single). No timeouts. Long runs `setsid nohup` + `$!` + DONE marker + a run_in_background
  waiter on `kill -0` (115-min cap, re-arm). Never pgrep/pkill by name; never kill what you did not start. Build only
  with `./build.sh` (a TurnSolver.cpp rebuild is ~18 min at 2 jobs). Scratch under `g12/` (or a new `g13/`).
- No greedy pick in the search window; "do nothing" at every root; a budget may re-price, never make a line unfindable
  at unlimited budget; sound folds default ON; lossy needs A/B + USER, default OFF. Never change mulligan/keep policy
  or play settings; never propose a cost exception; don't change unit pricing/calibration (open USER question).
- References commit-only; rebase only; commit locally, never push. 250K handoff (stop 250-350K, never above 400K).
  Commit trailer: `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
