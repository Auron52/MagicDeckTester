# One applier, step 3 handoff (after report 8, 2026-12-22)

Branch `wip/one-applier-20261221`, worktree `.claude/worktrees/one-applier`. Read `logs/one-applier/step3-report-8.md`
first, then `step3-report-7.md`, then `step3-report-6.md`, `step3-design-notes.md`.

## Done (hashes)
- Earlier: `c868c01b4`, `a91fc9335`, `7aa079b59`, `0a30455ef` (3g), `1ddeacb95` (3h), `3812b9b45` + `15b3ab5af` (3i).
- `ef1c12242` (3j): every searched first entry on the applier -- record playback for `rec-miss` (`apply-rec-play`,
  `ApplyPlanLive(..., playback)`), searched post-combat tails (`apply-tail-*`, `tail_seen0`); d0 runner plan =
  playout dig policy (`horizon_leaf`); d0 land-block skip respected; `MTG_ONE_APPLIER_D0_ENTRY2` parked OFF.
- The commit carrying this file (3k): the d0 runner's dig shape in the live apply (`TurnSolver::LiveD0DigScope`), report 7.
  Smoke r7g: **OFF ALL PASS 311/311, no play change; ON searched 486 moved, 0 slower, 4 faster, 0 unexplained; 0 applier
  payment findings in unmoved games (searched and d0)**; d0 241 slower / 555 faster, net -233, w->l 44, l->w 238
  (r6b 540 / 626 / +20 / 175 / 295).

- `a86e87e29` (3l): trial games (RolloutWinTurnFrom) on the applier; `MTG_POST_APPLY_ORACLE_ROLLOUT`; `MTG_ONE_APPLIER_HUMAN`
  (default ON under the lever); d0 cycle-seed stop (cycle_chain_step under LiveD0DigScope); d0 extra-drop second pass
  (LandDropNewlyOpen); `MTG_ONE_APPLIER_D0_ENTRY2` default ON under the lever. Smoke r8b: OFF ALL PASS 311/311 no play change;
  ON searched 0 slower / 4 faster, searched digests identical to r7g; d0 226 / 562 / -248 / w->l 35 / l->w 238; 0 applier
  payment findings in unmoved games and in trial games.
- The commit carrying this file: report 8, `step3l-*` evidence.

## Remaining, in order
1. d0 `bp` first entries (`MTG_ONE_APPLIER_D0_BP`, OFF): USER question 1 in report 8 (accept by averages, or port the d0
   executor's second-pass / truncate split first). Per-deck causes traced in report 8 (cyclone gi 2, kittyv3 gi 4, worldfire
   gi 10, snow gi 13).
2. Step 4: delete the twin + transition levers; one GT acceptance of the digest-only classes.
3. NOT in this work unless asked: shared model defects (Gemstone Mine entered-this-turn, 0-counter land timing).

## USER rulings (verbatim, as given in the brief)
- Dec 21: "Making the applier and payer the same seems to make sense from where I'm standing as long as we can be careful to
  avoid introducing payment issues of any type while we do so. In that vein, the Oracle should remain separate so it can
  hopefully catch any such issues. Minimizing these issues is one of the potential few advantages to having multiple
  implementations, but it does seem much less important than avoiding churn and we at least have the Oracle as a backup."
- "the idea is to minimize the work involved and especially ensure don't have to churn a whole lot to complete the
  incremental work."
- Play settings (searched depth) matter most; d0 barely counts. Judge by averages at play settings.
- Repo hard rule: NO GREEDY PICK INSIDE THE SEARCH WINDOW (see CLAUDE.md). A port must not add a greedy choice at a node
  with search depth remaining; the executor's greedy fallbacks are being deleted, not copied.

## Running jobs
None. `build/Release` holds the 3l binary (`a86e87e29`); snapshots `build/scratch/one-applier/mtg-r8a`, `mtg-r8b`.

## Recipes
- Full validation: `build/scratch/one-applier/chain-r6.sh <tag> 200` (build, scenario PA gate, OFF census smoke, ON smoke).
  Analysis: `speed_moves.py wins-<T>-on test/gt_logs`; `d0_summary.py wins-<T>-on test/gt_logs`;
  `step2_moves.py wins-<T>-on test/gt_logs <T>-off-census.jsonl`; `pa_compare.py <T>-off-pa.jsonl <T>-on-pa.jsonl
  --examples 0 --moved wins-<T>-on test/gt_logs`. Do not reuse a tag (used: r7a-r7g, r8a, r8b). Report-8 chain: `chain-r8.sh <tag> 200` (adds the trial-game audit, RA=1).
- d0 screen (~20 s per arm): `BIN=<snapshot> build/scratch/one-applier/d0arm.sh <tag> "$(tr ' ' ',' < d0jobs.txt)" [ENV=1 ...]`,
  then `d0_summary.py rp/<tag>/wins test/gt_logs`. Single game with log: `BIN=... replogb.sh <tag> <job> <gi> ENV=1`,
  `difflog.py <tagA> <tagB>`.
