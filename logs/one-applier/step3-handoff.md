# One applier, step 3 handoff (after report 7, 2026-12-21)

Branch `wip/one-applier-20261221`, worktree `.claude/worktrees/one-applier`. Read `logs/one-applier/step3-report-7.md`
first, then `step3-report-6.md`, `step3-design-notes.md`.

## Done (hashes)
- Earlier: `c868c01b4`, `a91fc9335`, `7aa079b59`, `0a30455ef` (3g), `1ddeacb95` (3h), `3812b9b45` + `15b3ab5af` (3i).
- `ef1c12242` (3j): every searched first entry on the applier -- record playback for `rec-miss` (`apply-rec-play`,
  `ApplyPlanLive(..., playback)`), searched post-combat tails (`apply-tail-*`, `tail_seen0`); d0 runner plan =
  playout dig policy (`horizon_leaf`); d0 land-block skip respected; `MTG_ONE_APPLIER_D0_ENTRY2` parked OFF.
- The commit carrying this file (3k): the d0 runner's dig shape in the live apply (`TurnSolver::LiveD0DigScope`), report 7.
  Smoke r7g: **OFF ALL PASS 311/311, no play change; ON searched 486 moved, 0 slower, 4 faster, 0 unexplained; 0 applier
  payment findings in unmoved games (searched and d0)**; d0 241 slower / 555 faster, net -233, w->l 44, l->w 238
  (r6b 540 / 626 / +20 / 175 / 295).

## Remaining, in order
1. d0 second pass on the applier (`MTG_ONE_APPLIER_D0_ENTRY2`, parked): its playout dig cycles Cyclone's key card
   (cyclone d0 gi 21 T5; w->l 11 -> 44). Fix that and re-screen (d0 screen recipe below).
2. d0 `bp` on the applier (`MTG_ONE_APPLIER_D0_BP`, parked after 3 attempts): mazesend +93..+99, melira +33, keepmana +31,
   cyclone w->l 91. Traced: a drop the apply CREATES (Exploration in a bp plan, mazesend gi 843 T2) is not played in the
   same main as the executor does.
3. Step 4 prerequisites: items 1-2; the human-play / rollout / bottoming scopes; one GT acceptance of the digest-only classes.
4. NOT in this work unless asked: shared model defects (Gemstone Mine entered-this-turn, 0-counter land timing).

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
None. `build/Release` holds the 3k binary (source = the commit carrying this file).

## Recipes
- Full validation: `build/scratch/one-applier/chain-r6.sh <tag> 200` (build, scenario PA gate, OFF census smoke, ON smoke).
  Analysis: `speed_moves.py wins-<T>-on test/gt_logs`; `d0_summary.py wins-<T>-on test/gt_logs`;
  `step2_moves.py wins-<T>-on test/gt_logs <T>-off-census.jsonl`; `pa_compare.py <T>-off-pa.jsonl <T>-on-pa.jsonl
  --examples 0 --moved wins-<T>-on test/gt_logs`. Do not reuse a tag (used: r7a-r7g).
- d0 screen (~20 s per arm): `BIN=<snapshot> build/scratch/one-applier/d0arm.sh <tag> "$(tr ' ' ',' < d0jobs.txt)" [ENV=1 ...]`,
  then `d0_summary.py rp/<tag>/wins test/gt_logs`. Single game with log: `BIN=... replogb.sh <tag> <job> <gi> ENV=1`,
  `difflog.py <tagA> <tagB>`.
