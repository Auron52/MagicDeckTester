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
- **Fresh-seed adoption check** (the one big process): chain `build/scratch/one-applier/rp/run-fresh-then-census.sh`.
  - USER condition: adopt the one-applier if Hinata and Maze's End (held-out means slightly worse) are not worse on
    fresh seeds; otherwise fix first.
  - Setup: 10,000 games per deck per arm at the shipped d5 play settings, seeds 1600001+.
    Manifest: `rp/fresh-play-1600001.json`.
  - Arms: old = `build/scratch/one-applier/mtg-r8b`; new = the one-applier Release build.
  - Output: `rp/fresh-{old,new}/wins`; status `rp/fresh.status`; DONE marker `rp/fresh.DONE`.
  - Compare with `rp/compare-confirm.py` (its glob needs `*_fresh_d5_*`).
- **Then the same chain runs the heavy-deck census**: `build/scratch/oa-census/run-heavy.sh`.
  - The 28 decks the 51-deck census did not finish, 20 games each, 20 threads.
  - The first run hit MTG_RSS_CAP_GB=30 at 32 threads, at about 0.85 GB per in-flight heavy oracle game.
  - Status `build/scratch/oa-census/heavy-status` (DONE marker).
- **Census on the 23 lighter decks** (40 games each, both arms complete):
  - The one-applier leaves every oracle class unchanged, except Worldfire DOMINATED-LAND 42 -> 37.
  - Residual totals: PHANTOM 6,158 (Cyclone 3,027, Worldfire 1,066); ENUM-GAP 153 (Mirrorwing, Storage Lands);
    APPLY-DROP(+ORDER) 82 (Stompy, Bruna, Elves); DOMINATED-CREATURE 280 (Elves, Boars, Stompy, Selesnya).
  - Comparison: `build/scratch/oa-census/cmp/cmp23.txt`.
- An old Codex NC probe (PID 313252) is still on its Hinata game. Left alone.
- The haste branch's Windows CI watch (`gh run watch 51333048992`) is still running.

## USER decisions (2026-12-23)
- One-applier: adopt iff the fresh-seed check passes (above); then accept smoke+regression GT and land via the queue.
- Native haste: lands SEPARATELY, after the one-applier, for attribution.
- Payer: A-core rejected (5.2x CPU). Native-based, but the USER asks whether we need "something more than native" to
  converge faster.
  - My proposal: (1) ONE payability description: the enumerator asks the payer whether a line is payable in some order,
    instead of ~15 private gates. That targets PHANTOM, ENUM-GAP and APPLY-DROP together. It needs memoisation and a
    cheap first-try greedy pay, with the cost measured in work units.
  - (2) A cheap expected-use rank inside native (attackers / planned holds / hand) for DOMINATED-CREATURE.

## Next
1. When the census lands: compare per deck and per class, and write `logs/one-applier/oracle-census-report.md`.
2. Pick the next redesign step from the residual classes.
3. NC-mode payer measurement (where the soft tiers should matter), once NC per-game tails are bounded.
