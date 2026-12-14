# Mana prototype A: Codex continuation — 2026-12-14 04:27 UTC

Continue the active goal from
[`handoff-mana-redesign-to-codex-2026-12-14.md`](handoff-mana-redesign-to-codex-2026-12-14.md).
The user's latest instructions are, verbatim: “Please pick up from
docs/design/handoff-mana-redesign-to-codex-2026-12-14.md on the mana redesign
prototype branch.” and “Please create a goal for this work so it continues.”
All earlier user rulings quoted verbatim in the initial handoff remain binding;
there has been no new design ruling or adoption authorization. **Do not adopt A,
change defaults on the shared branch, accept ground truth, update the clean-deck
ledger, cancel long runs, or touch references.**

## Worktree and validated source

- Worktree `/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a`, branch
  `wip/mana-proto-a-20261210`; push this private branch directly. HEAD at this
  handoff is `9dac9c3a6` (docs/logs). It is clean and pushed.
- No source edits in this Codex continuation. `HEAD:src` remains
  `af72a96edba169359c4d9b0ca5653be1109c6c9a`, last source commit
  `c2d7d3ff5`. Validated Release binary `S8/mtg-i137-fd`, SHA-256
  `9a0abbc0105df56ab488eb4e40040bee9ce5bb2b28570db5a1057d8f760379af`.
  `S8=/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8`.
- Primary checkout stays on `phase-1-2-deck-analyzer`, untouched. Candidate
  source is in `mana-proto-a-fd`, branch `wip/mana-proto-a-bpcomp-20261214`,
  commit `1a63140c1`; candidate binary `S8/bpcomp1057/mtg-bpc1`, SHA-256
  `7b9a54c5571f1154517ce05ada0b71111dcadb6e6f4ee8af71eaf4459f356cc0`.
  Do not edit or cherry-pick that worktree while its owner/sample is live.

## Live jobs: inspect authoritative state first

1. **fresh1055** i137 population, 69 decks × 1,000 seeds per arm,
   1521000–1521999. Driver PID 355413, engine PID 355481, log
   `S8/fresh1055.log`, batch `S8/fresh1055/`. At 04:22 UTC, 13,798/13,800
   chunks finished; only old/trial Hinata c69 remain. Slowest trial seed
   1521692 had run 3.40 h with active heartbeat; do not cancel. The 68
   completed decks: 3 better (Elves -0.014, EDF -0.005, Bruna -0.002), 64 tied,
   NivMizzetCombo worse +0.002; 23 earlier / 4 later games. The 9 FD seeds
   seen are all in both arms. All four known later games were replayed at
   d8/b0 with i137 and recover; archive `logs/mana-proto-a/fresh1055-complete/recover/`.
   Completed-deck A/original thread CPU ratio 1.07282, excluding Hinata.
2. **fresh1057** i137 population, same setup, 1522000–1522999. Driver PID
   387783, engine PID 388311, log `S8/fresh1057.log`, batch `S8/fresh1057/`.
   At 04:27 UTC about 10,335/13,800 chunks finished; at 04:22 UTC 49,690
   paired games had one later A win (AA 1522482, T5->T6), replayed d8/b0
   as T5/T5 same digest, no FD. Archive
   `logs/mana-proto-a/fresh1057-complete/recover/f1057a/`.
   Five provisional FD seeds are all both-arm; reclassify from all `batch*.err`
   after finish. Re-scan paired wins for new later seeds as jobs complete.
3. **bpcomp1057 q1** focused candidate sample, 880 jobs / 4,400 games per
   arm across 10 decks, engine PID 376654, `S8/bpcomp1057/q1/`. At 04:27 UTC
   779/880 job results were written, process active with two workers. The
   candidate worktree is owned by an earlier Claude agent; check its branch
   log and `logs/mana-proto-a/bpcomp1057-handoff.md` there when it finishes.

The Codex tool waiters for fresh1055, fresh1057 and q1 are yielded cell IDs
22, 95 and 311 respectively; each was verified live. If a cell cannot be
resumed, inspect the captured engine PID and batch/meta directly. A finalized
turn alone does not prove a job will wake the agent. `automations.peek` found
no tasks and this tool session exposes no `automations.create` action; the
active goal supplies ongoing continuations.

## Published evidence and current recommendation

- [`mana-proto-a-validation-status-2026-12-14.md`](mana-proto-a-validation-status-2026-12-14.md)
  is the current decision memo. **Hold adoption.** Five complete fresh
  populations pool to 8 better / 60 tied / 1 worse deck, with JumboCactuar
  +2 summed turns across 5,000 paired seeds per deck, even though both losses
  recover at d8/b0. Mixed-binary A/original thread CPU ratio 1.0733.
- [`mana-redesign-checkpoint.md`](mana-redesign-checkpoint.md) has each Codex
  continuation update, committed and pushed. The main source is unchanged.
- [`bpcomp1057-edf-focused`](../../logs/mana-proto-a/bpcomp1057-edf-focused/):
  candidate restores EDF 1519700 A from T6 to T5 at play and d8/b0; reverse
  EDF 1519243 (6/5) and 1519309 (4/3) persist. EDF 1519426 improves both
  arms T5->T4 at play but i137 already finds T4 at d8/b0, so it is a finite
  budget gain.
- [`bpcomp1057-gods1519162`](../../logs/mana-proto-a/bpcomp1057-gods1519162/):
  candidate lever ON makes both arms T8 instead of T7 at play settings; OFF
  reproduces baseline T7. Work rises 57,019->79,930 units; first changed
  action is turn-3 Faithless Looting postponed. FSW trace shows that line is
  considered in both modes, but final selection cause remains unknown.
  This is a candidate quality blocker before cherry-pick.
- [`bpcomp1057-backstop`](../../logs/mana-proto-a/bpcomp1057-backstop/):
  identical 128-job depth-3/5 capped manifests, 1,602 shared completed games.
  Candidate matched work +10.63% units, reported total job thread CPU 1.311x;
  three extra cap abandonments (Cyclone d3/d5 gi1, Hinata d5 gi1).
  Fluctuator gi17 improves at both depths; no shared completed game worsens.
  This is not a play-settings or uncapped completeness verdict.
- `python3 scripts/check_references_safe.py` passed across 148 worktrees
  earlier in this continuation and again at 04:42 UTC after this handoff was
  committed. No references have been touched.

## Next actions

1. Wait on the three live jobs without cancelling or restarting them. Keep
   the big-run slot busy under the CLAUDE.md tail exception, but do not start
   a third overlapping large process while fresh1055 and fresh1057 are live.
2. When fresh1055 finishes, confirm `final rc=0`, `meta.json` COMPLETE and
   `result.json` 69 decks / 69,000 games per arm. Copy `all-games.json.gz`,
   `main69-table.md`, `manifest.json`, `meta.json`, `result.json` and `wall/`
   into `logs/mana-proto-a/fresh1055-complete/`; `git add -f` ignored logs.
   Reclassify every FD by arm from all stderr. Check Hinata for any later game
   and replay at d8/b0 using `recover1019.py` directly. Update checkpoint,
   commit and push.
3. When fresh1057 finishes, do the same, including every later seed beyond
   already archived AA 1522482. Its `freshN.py` launcher automatically runs
   `analyze1017.py` on successful engine exit. Use the next unused seed block
   1523000+ for another i137 population only when capacity allows; do not
   move to the candidate binary until its quality regression is resolved.
4. When q1 finishes, inspect its exact paired per-game outcomes versus the
   same-seed i137 `fresh1049` archive, deterministic units and measured CPU.
   The only changed win turns through ~3,500 paired q1 games were Gods
   1519162 both arms T7->T8 and EDF 1519426 both arms T5->T4. Recompute on
   all 4,400 pairs. Do not cherry-pick the candidate with the Gods regression.
   If a revised candidate resolves it, run the specified identity, focus,
   69-deck and d8/b0 gates before bringing source into the prototype branch.
5. Revisit JumboCactuar's +2 finite-budget losses. Earlier measurements put
   AskImpl gate at ~1,248 s and ResourceAugmentWalkExtra at ~1,400–2,000 s
   of fresh1036's A cost; the user ruled not to give up useful lines. Preserve
   candidate coverage in any CPU optimization unless a design decision and
   evidence justify changing it. The empty-menu WalkExtra shortcut was already
   tested and removed; do not repeat it.

Read root `CLAUDE.md` and applicable `.claude/skills/` before source or
regression changes. Build only with `./build.sh` through `bash scripts/box_lane.sh`;
no bare CMake, timeout, broad kill, or play viewer. The full initial handoff
contains every earlier user ruling verbatim and the background to EDF 1519700.
