# Allowance inner-node continuation gap + output-channel frame: handoff (2026-12-18)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-allowance-inner`, branch
`wip/mana-proto-a-allowance-inner-20261218`, based on candidate `d22ef42c3` (`HEAD:src` `a4fe2c369983`). Predecessor
handoffs: `.claude/worktrees/mana-proto-a-allowance-leak/logs/mana-proto-a/allowance-leak-handoff{,-2,-3}.md`.
Scratch: `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/inner/`.

Do NOT edit, rebuild or check out anything in `.claude/worktrees/mana-proto-a-allowance-leak`: a population screen runs
from its binary.

## Done (WIP commit, see `git log`; nothing measured yet)

### Diagnosis of NivMizzetCombo 1542367 (from the predecessor's traces, `build/scratch/mana-proto-a/leak/niv-fsw`)
- Sidecar (prior A): T2 decision (1,984 units) plays `Izzet Signet, Sol Ring, Preordain, Generator Servant` and commits a
  T3 line; T3 plays `Preordain` with 0 units (committed replay), wins T3.
- Allowance p50: the same T2 plan, but T3 searches (3,196 units) and plays `Niv-Mizzet, Preordain`; T4.
- Preordain is a plain cantrip, so its continuation is hosted by the **breakpoint NODE** (`node_snap.pending`, MTG_BP_NODE):
  the node's children are ranks `0 .. node_n` of the continuation list plus EMPTY. Under the split, the base view caps the
  list at its old prefix (`BpEnumEntry::View`, `augview::OldOnly`), so A's continuation entries were never children, at
  any budget. The walker A tails (FSLineWin m1 wave, m2 wave) never see node-hosted plans: the node owns them. The real
  decision (root) goes through `FullSearchLineHybrid` -> `FSLineWin` (`bp_root`), so the same node loop is the root's.

### Task 1 code (src/ai/TurnSolver.cpp, uncommitted-to-shared, on this branch)
1. **Both breakpoint-node child loops** (FSLineWin m1 host, search `int node_aug = 0;` ~line 135067; FSLineTail m2 host
   ~line 131440): after the old children `0 .. node_n` and EMPTY, the loop runs `node_aug` more children,
   `k = node_n+1 .. node_n+node_aug`, each:
   - `v.bp_choice = k - 1` (full-list rank `node_n + j`), `v.mana_solver_added = true` (ApplyPlanDirect's FullScope then
     resolves against the full list; the executor's `AugFullViewScope` does the same on replay);
   - inside `AugAllowanceScope(budget, a_outer)` opened BEFORE the child's `ConsumeAt(kFsBpNode)`; when the allowance is
     spent (`augallow::RefusesTag`) the tail stops;
   - no base-state writes: no put-back fold `Folds/Record`, no devseq seed (`m1_dvs_seeds`/`m2_dvs_seeds`), private dedup
     (`post_dup(aug_outer || a_child)` / `m2_aug_child`), `aug_twins.Close`, no `node_best_val` update, and it replaces
     the incumbent only when STRICTLY better (no IdHint tie-break win);
   - `node_aug` is read from child 0's apply (`augview::t_cands_aug_last`, beside `node_n`), and only when
     `augallow::Live(budget)`; it is 0 with the switch off, at unlimited budget, under an A-tagged base plan and inside an
     allowance scope. The EMPTY pre-skip now `continue`s (instead of `break`) when an A tail is owed.
   - The old children are literally unchanged, so the base trajectory is the original's by construction.
2. **New helpers** `augallow::OuterTag(b, tagged)` / `RefusesTag(b, tagged)` (next to `Outer`/`Refuses`).
3. **Group and rev walkers in FSLineWin** (`gw_walker`, `rv_walker` in the Revelation package phase) now pass
   `aug_tail = augallow::Live(budget)`; their scorers (`score_tranche_plan`, `score_rev_plan`) already bill A-tagged plans.
4. **Not converted, with reasons:**
   - `SolveWithLookahead`'s walkers (main, group, rev copies ~145418/145706/145761): SolveWithLookahead has no allowance
     scoping at all, so an A tail there would bill base. It runs in rollouts, which are native (`MTG_MANA_NATIVE_TAIL=1`
     in every A job), so its lists carry no A entries there. Needs scoping first if a non-native caller matters.
   - `RevContWaves` (the breakpoint continuation waves): it charges `ChargeDecisionUnits(budget, 1)` per hand-out before
     the scorer opens a scope, so an A tail would bill base. Left without A tails.
   - Demoted lists (`MTG_BP_NEW_ONLY_DEMOTE`): default OFF (a USER-owned lever) and no deck enables it, so the gap is
     inert. Note: the demoted list is NOT capped by the base view (`g_bp_demoted_last = bp_ent->demoted.size()`), so if
     the lever is ever turned on with the split, base would see A's demoted entries (a latent leak).
   - A children open no devseq / nested-slot discovery (their seeds would hand out base-view plans whose rank points
     past the old list).

### Task 2 (staged, NOT applied): `logs/mana-proto-a/inner/task2_patch.py`
Run from the worktree root: `python3 logs/mana-proto-a/inner/task2_patch.py` (asserts each edit is unique). It:
- adds `augout::Frame`: a registry of output channels, each registered ONCE beside its own definition with
  `AUG_OUT_CHANNEL(var)` (or `AUG_OUT_SAVER(fn)` for the ContPendScope count). The frame captures every registered channel
  at construction and restores them all at destruction, so there is one swap point;
- registers the six hand-listed channels (`g_bp_derive_interrupted`, `g_walk_abandon_acc`, `decisionwork::t_charge_acc`,
  `foldsel::g_from_odometer`, `revwave::g_state`, the innermost `ContPendScope::n`) **plus a seventh found this pass:
  `groupwave::g_state`**. Its OUT fields `max_dropped` / `call_active` / `bound_exceeded` are reset by a host, written by
  its enumeration and read after it, and the delta walk runs inside that window (not on the old list; unmeasured whether it
  ever moved base);
- replaces the delta walk's hand-kept save/restore in `EnumeratePlansCore` with the frame;
- opens the same frame in the thread's outermost `AugAllowanceScope` (every A-billed subtree: A plans, A tails, A
  children). Behind `MTG_AUG_OUT_FRAME_SCOPES` (default ON; =0 limits the frame to the delta walk, the old list's scope)
  so its effect can be attributed separately.
- **Why not fully structural:** C++ cannot enumerate thread-locals (564 `thread_local` in TurnSolver.cpp, ~600 more in
  headers), and inputs and outputs are the same unclassified globals, so A's work cannot be run in an isolated copy of
  "all thread state" (a separate thread would lose the inputs). The registry makes the list live at each channel's
  definition with a single swap point; a channel nobody registers can still leak, and the base == original drift check
  remains the detector. That is the honest limit to report to the user.
- Not compiled yet. Possible compile needs: `<optional>`/`<functional>` (very likely already included).

## Build state
- `build0` (Release, Task 1 tree, via box_lane 2 slots): see `build/scratch/mana-proto-a/inner/build0.log` and the
  result line at the end of this file. Binary: this worktree's `build/Release/mtg` (a symlink into
  `/workspaces/MagicDeckTester/build/wt/...`). **Copy it to `build/scratch/mana-proto-a/inner/mtg.inner1` before the
  next build overwrites it.**

## Remaining, in order (no gate has run on this branch)
1. Copy the binary: `cp build/Release/mtg /workspaces/MagicDeckTester/build/scratch/mana-proto-a/inner/mtg.inner1`.
2. Niv check (p100 and p50, executed-plan trace):
   `bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots 2 --cap-gb 12 -- python3 logs/mana-proto-a/leak/focus_arms.py /workspaces/MagicDeckTester/build/scratch/mana-proto-a/inner/mtg.inner1 /workspaces/MagicDeckTester/build/scratch/mana-proto-a/inner/niv1 p100,p50 gain__NivMizzetCombo_1542367 -e MTG_AUG_EXEC_TRACE=1`
   Target: T3 (sidecar digest 58f4ea5d). `focus_arms.py` here also writes `--game-trace-dir <arm>/trace`.
   If still T4: trace with `-e MTG_FSW_TRACE=1 -e MTG_FSW_TURN=3 -e MTG_AUG_LEAK_TRACE=1` and look for `node-child aug=1`
   lines (FswDeclinedTrace prints the child's tag) and `[lt] refuse`.
3. Focused gate at p100 (the screened setting):
   `AF_EXTRA="MTG_AUG_ALLOWANCE_PCT=100" bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots 2 --cap-gb 12 -- python3 logs/mana-proto-a/allowance/run-allowance-focused.py inner1p100 /workspaces/MagicDeckTester/build/scratch/mana-proto-a/inner/mtg.inner1`
   then `python3 logs/mana-proto-a/leak/drift.py inner1p100` (gate 1 vs `focused-m2p50` + drift) and
   `python3 logs/mana-proto-a/allowance/compare-allowance-focused.py inner1p100` (gate 2).
   Note `run-allowance-focused.py` asserts its output dir does not exist and refuses a dirty `src` only by recording it.
4. Witnesses, base vs original (gate 3): `logs/mana-proto-a/leak/run_arms.py` with arms old and p100 on Bruna 1543641,
   AA 1543259/1543267/1543227/1541749, 1DropBurn 1543353/1543709/1543738, AA 1543088, EDF 1543574; EDF 1541798 needs
   `RA_ALLOW=build/scratch/mana-proto-a/allowance-p50-published` (see handoff-3 for the exact forms).
5. Apply Task 2 (`python3 logs/mana-proto-a/inner/task2_patch.py`), wait ~200 s (9p clock lag), build through box_lane,
   copy to `mtg.inner2`, rerun 3 and 4 as `inner2p100`. Attribute with `MTG_AUG_OUT_FRAME_SCOPES=0` (frame at the delta
   walk only) if anything moves: with =0 and groupwave excluded it must equal inner1 byte-for-byte.
6. Commit, push `wip/mana-proto-a-allowance-inner-20261218`, report: diff size vs `d22ef42c3`, gates, restore-list
   outcome, `HEAD` and `HEAD:src`. Do NOT launch population screens.

## Gates (from the brief; focused 46 at p100)
1. Switch off: identical to `focused-m2p50`'s off, sidecar and original arms.
2. At p100: >= 33 of 34 gains incl. NivMizzetCombo 1542367 T3; every control; Bruna 1543641 T5; AA 1543088 T4.
3. Base == original on the witnesses: Bruna 1543641, AA 1543259/1543267/1543227/1541749, 1DropBurn
   1543353/1543709/1543738, AA 1543088, EDF 1543574, EDF 1541798.
4. Drift (sum |base - original| where A leaves the result unchanged) no worse than the candidate's 2,845.

## USER rulings (verbatim, as given in the brief)
- *"the biggest concern is that we struggle to support the new case without breaking something else ... The point is to
  keep things moving forward and not constantly churn on changes."*
- *"It has to show a signficantly accelerated development effort and that we can converge toward a solution."*
- *"I think I would rather cost CPU than quality"*
- *"the augment route must leave the play budget essentially untouched"*
- *"everything should be findable at unlimited or large budgets. Adding more budget should fill in more of these lines
  proportionally."*
- Earlier (handoff-3): *"For the average test you can feel free to try additional seeds and add them together. ... I would
  focus on play settings if you can, since those are the most important. I don't particularly care to prioritize only the
  regression seeds."*; *"I'm not talking about unrecoverable games in the d8 b0 sense. If they cannot be recovered there
  that is a bug to fix. This is just for variance in the averages."*; *"6% is potentially okay if it solves our problem. My
  bigger concern is that A might not meet our other needs. It has to show a signficantly accelerated development effort
  and that we can converge toward a solution."*

## Brief constraints
- Experimental only; never touch `phase-1-2-deck-analyzer`, shared defaults, profiles, GT or `references/`. Push only this
  `wip/*` branch.
- Build only with `./build.sh`, ~200 s after editing source. No timeouts, no `pkill -f`.
- Every engine job and build through `box_lane.sh --slots 2 --cap-gb 12`; never the big slot.
- Wait on jobs with `run_in_background` + PID/DONE marker. No greedy pick in the search window. Completeness at unlimited
  budget is the invariant (all changes here are inert at unlimited budget: `augview::Split()` requires a budgeted game).
- Do NOT launch population screens.

## Running jobs at handoff (none: the probe below finished)
- A queued lane job of mine, `focus_arms.py mtg.rv1 .../inner/niv-tr sidecar,p100 gain__NivMizzetCombo_1542367` (old
  binary rv1, trace only; harmless). Its output, if it ran, is in `build/scratch/mana-proto-a/inner/niv-tr`. It can be
  ignored or killed (it is my own probe).

## Build result
- build0: **SUCCEEDED** (EXIT 0, 44/44; `build/scratch/mana-proto-a/inner/build0.log`). It compiled the Task 1 source:
  TurnSolver.cpp.o 02:42 UTC, after the last source edit at 02:30. It does **not** include Task 2.
- Binary copied to `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/inner/mtg.inner1` (sha256 prefix
  b58590a87455dd54), so step 1 of "Remaining" is done. Start at step 2.
- The old-binary probe finished (`inner/niv-tr`, mtg.rv1 = the candidate): sidecar T3 58f4ea5d (19,995 units); p100 **T4**
  8af5c273 (units 61,121, allow 17,485, base 43,636, scopes 12,971, refused 1,944). That reconfirms the candidate loses
  Niv at p100, so p100 is not just a cap problem. Game traces: `inner/niv-tr/{sidecar,p100}/trace/`.
