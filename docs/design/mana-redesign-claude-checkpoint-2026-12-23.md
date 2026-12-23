# Mana redesign: Claude session checkpoint (2026-12-23)

Continues `handoff-mana-redesign-to-claude-2026-12-23.md`. Nothing on the shared branch, defaults, profiles, GT or
references has changed; the one-applier adoption is still the USER's open decision.

## Done this session
- **Native same-plan haste** (`wip/one-applier-native-haste-20261223`, head `4d5abb5ea`): built, tested and holdout-measured.
  - Found and fixed a real conflict with the USER's Elves cast-order ladder. The prototype's apply-side order domain
    reordered the ladder's forced-order trial, so the trial of the ideal order read as paying. Fixed with
    `src/ai/CastOrderPin.h` (`681d74add`).
  - An independent Opus rules review found no rules violation. Its four code findings were fixed in `96c4e6985`.
  - Full unit suite 5,331/5,331.
  - Holdout at d5 b20 with matched off/on runs on the same binary:
    - Elves: 11 faster / 0 slower of 500 (4.2180 -> 4.1960), +0.5% work units.
    - Fungus (500 games) and Wellwisher Elves (1,000 games): unchanged.
    - Flags off is byte-identical to the one-applier binary.
  - Report: `logs/one-applier-native-haste/holdout-report.md` on that branch.
- **Payer recommendation**: native is the single payer. A-core is rejected on cost (5.2x CPU, no gain). Recorded on
  `wip/one-payer-study-20261222` (`aa96ff2d8`).

## Running
- **Paired mana-oracle census**, the one big process. Launcher PID 556287, script
  `build/scratch/oa-census/run.sh`, status file `build/scratch/oa-census/status` (DONE marker).
  - Arms: the one-applier merge-base `c38d98e1f` plus the two oracle-only commits (`acc8fb996`, `f821504a6`), in
    worktree `.claude/worktrees/oa-base`; versus the one-applier binary. The oracle source is identical, so only the
    engine differs.
  - Games: 51 decks x 40 games, seed 7310001.
  - Reports: `logs/mana_oracle/oa-census-{base,oa}/report.md` and `flags.jsonl` in the one-applier worktree.
  - Purpose: what one applier removed, and what remains by class (ENUM-GAP / APPLY-DROP / DOMINATED / PHANTOM).
    This chooses the next redesign step ("two descriptions": the enumerator's gates vs the applier).
- An old Codex probe, `MTG_NC_SEARCH=1` (PID 313252), is still on its single Hinata game, about 20 h in. ptrace is
  blocked, so it cannot be inspected; it uses 1 core. Left alone.

- Watchers (session-only): a PID waiter on 556287; a 2-hourly status cron (`6da8c844`, :07) — CronDelete it once the
  census is reported; a `gh run watch 51333048992 --interval 60` on the haste branch's Windows CI (log:
  `build/scratch/one-applier-native-haste/ci-watch.log`). Report the CI result when it lands.

## Open questions for the USER (repeat in closing summaries)
1. One-applier adoption (unchanged from the handoff).
2. Single payer: recommend native (A-core 5.2x CPU, no gain).
3. Native haste: ride along with the one-applier landing? Default: stays on its WIP branch until the USER says.

## Next
1. When the census lands: compare per deck and per class, and write `logs/one-applier/oracle-census-report.md`.
2. Pick the next redesign step from the residual classes.
3. NC-mode payer measurement (where the soft tiers should matter), once NC per-game tails are bounded.
