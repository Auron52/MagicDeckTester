# Mana redesign: Claude session checkpoint (2026-12-23)

Continues `handoff-mana-redesign-to-claude-2026-12-23.md`. Nothing on the shared branch, defaults, profiles, GT or
references has changed yet; the one-applier passed the USER's adoption condition and is being landed.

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

## Fresh-seed check: first run FAILED, fixed, re-measured PASS
- First fresh run (old r8b vs pre-fix one-applier `a29e`): Hinata -0.0005 +- 0.0002 (0 slower / 5 faster); Maze's
  End +0.0013 +- 0.0007 (23 slower / 12 faster) -- FAIL, so fixed first (USER condition).
- Root causes (two Opus agents; all three are played != scored, the real apply diverging from the scored one):
  `6e1a056ac` line-keep rung gated on the hold-up rung deciding, not on its route; `23e5cdf10` an untargeted first
  site-9 occurrence keeps the section window; `1f51f3f67` record playback: only a sink-pushing occurrence takes a
  segment. All 23 slower games back to old (totals old 122 / a29e 237 / final 122). Unit 5327/5327, scen 796/796.
- Re-measure, old r8b vs final (`mtg-fix2`), one pooled 925-job batch (`rp/fix2-all.json`, `rp/cmpall.py`):
  fresh hinata -0.00050 (0/5), mazesend -0.00030 +- 0.00048 (10/13); confirm hinata 0.0 (0/0), mazesend +0.00025
  +- 0.00083 (6/5); heldout 9 decks all <= 0 except hinata +0.001 (one game). PASS.
- The 21 slower games replay at d8 b0 in the lane (`rp/slow-d8b0/`, baseline.tsv, DONE marker).

## Landing (in progress)
- Branch `land/one-applier-20261223`: the wip branch squashed to one commit and rebased onto origin `9c829d2fc`.
  The only conflict was origin's Green Stompy edits to the deleted executor: Garruk -3's put pick now goes in the
  applier's loyalty log mirror; Mosswort's hideaway pins were already in ApplyPlanDirect.
- Then: unit tests, `push_queue.py join`, `regression.sh --both` under `hold`, audit, accept, `land`, CI watch.

## Census (paused for the A/B and the landing)
- 23 lighter decks (40 games, both arms): every oracle class unchanged except Worldfire DOMINATED-LAND 42 -> 37.
  Residuals: PHANTOM 6,158 (Cyclone 3,027, Worldfire 1,066); ENUM-GAP 153 (Mirrorwing, Storage Lands);
  APPLY-DROP(+ORDER) 82 (Stompy, Bruna, Elves); DOMINATED-CREATURE 280 (Elves, Boars, Stompy, Selesnya).
  `build/scratch/oa-census/cmp/cmp23.txt`.
- 11 common heavy decks (20 games): unchanged except Dragonstorm DOMINATED-LAND 117 -> 96. `cmp/cmp-heavy11.txt`.
- 17 heavy decks lack a base arm (the base arm hit the 30 GB cap): rerun `build/scratch/oa-census/run-base-rest.sh`
  (14 threads) after the landing.
- An old Codex NC probe (PID 313252) is still on its Hinata game. Left alone.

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
