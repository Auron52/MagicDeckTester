# Sunday artifact queue — 2026-11-29

USER order: Maze's End mulligan profile and adoption → Maze's End value leaf and
adoption → Merfolk Turns value leaf and adoption → Beasts mulligan profile and
value leaf, each with validation and adoption. Run one heavy job at a time. Keep
the primary-checkout play viewer running.

## Current stage: Maze's End mulligan profile

- Resumed 2026-11-29 10:00 UTC from the intact K=20 `fast` journal in
  `.claude/worktrees/maze-gen2` at frozen `HEAD:src` `d8c96049196af00aa2dbee0f867496a895b7e4a2`.
- Before resuming, copied the journal to a sibling ending
  `.journal.codex-resume-20261129`. The launcher is
  `build/scratch/maze-gen2/mullgen.sh`; logs/status/DONE are alongside it.
- Preflight printed `MATCH recipe fast`; PGO binary selected. The engine
  confirmed `RESUME(journal): reloaded 1312788 cell-sides` at 10:02 UTC.
- A two-hour checker writes timestamped snapshots to
  `build/scratch/maze-gen2/checkins.log` (first entry 10:02 UTC). Its live
  shell session remains attached to this conversation and exits after DONE.
- 2026-11-29 23:43 UTC: all sub-refine waves finished; final refine is at
  96,868/943,928 frozen cell-sides (10.2%), ~51–70 size-7 rollouts/s recently,
  idle 0%. Empirical estimate: 8–12 h more generation, then validation.
- On `VALIDATION PASSED`, follow `docs/design/mazes-end-work-queue.md`:
  commit the table in the generation worktree, rebase and land, accept the
  Maze's End smoke and regression GT, check logs and reference safety.

## Next stages

1. Maze's End value leaf: run `scripts/valueleaf.sh run decks/Maze's End`
   only after its table lands; inspect the driver decisions and validation,
   then land the chosen sidecar and required GT.
2. Merfolk Turns value leaf: its keep table and profile are already present.
   Run the same value-leaf driver after the Maze's End stage is fully landed;
   inspect and land its decision and validation.
3. Beasts: the analysis ledger's 2026-11-24 checkpoint says implementation,
   profile, three suite tiers, Stage 5 verification, references and cost gate
   are complete and pushed. It has no keep table or value sidecar. Generate
   and adopt the mulligan profile, then generate and adopt the value leaf,
   each through its standard driver and validation.

The source of truth for progress is each driver's log and decision record.
An agent must stay active for dependent stages; a background shell job finishing
does not advance this queue on its own.
