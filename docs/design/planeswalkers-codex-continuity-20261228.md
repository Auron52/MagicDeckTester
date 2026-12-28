# Planeswalkers Codex continuation — 2026-12-28

Owner: `/root`, conversation `01a2be46-8058-7091-9a4a-e610d6d5c9d0`; the active global deck-landings goal covers this work. Primary handoff: `docs/design/claude-to-codex-handoff-20261228.md` in PRIMARY. Same-type backup `/root/continuity_backup` has verified tool access and a 30-minute timer; root watchers are cells 8 (30-minute progress, separate two-hour status, inherited Stage 4 completion) and 16 (PW baseline build). Host-closed survival is not established.

## Objective and current stage

Finish the missing USER-directed Planeswalkers discard buckets/pre-table bucket bottoming, and reduce real search cost without changing legal choices, mulligan policy, or shipped play settings. This isolated worktree starts at `a55ac2d60`; the landing worktree remains frozen while its current-source full unit target builds. No new build or simulation has started here. Exact-storage provider opt-in and an eager/lazy PW fixture are now implemented, awaiting compile/runtime verification; bucket implementation is next.

## Evidence

- Existing Stage 4 runs from **another** worktree: python 738193 / engine 738218, `build/scratch/claude-planeswalkers/stage4.{json,err,done}`. Do not duplicate or cancel it. Latest observed card-score index 678; engine RSS ~4.6 GiB, historical peak 15,430,948 KiB. Five-second CPU sample: 1.0 core, due to inherited memory admission at 25% of 18 GiB. Its worker cap remains 20 following five OOMs.
- Existing landing rebuild: shell PID 1204771, native session 11767, `bash build/scratch/claude-pw-land/build2-codex.sh`, common build lock plus two-slot memory-capped lane. Release rc 0; full unit compilation still active. Root must run units/scenarios after completion.
- Early suite cost probe (small sample): real PW 98,160 vs Hinata 58,165 ms/game = **1.688x**, required <=0.65x; units 1.451x. Final pooled probe remains required after the profile completes.
- Read-only review by continuity_backup: existing exact `PbLazyCompactPreparedActions` is reached for ordinary final candidate lists only in Triad contexts. PW residual walker×cast products retain full action vectors. Minimal experiment: opt PW into exact adjacent-run action rows in `PbAxesAndTwins` after all axes/twins, with `full_view=false` to preserve real representatives. Existing idle/putback/combat/Summit witness guards and eager cache prices must remain intact. Do not enable generically: other providers charge materialized vector size. This reduces retained/nested-list memory; it does not eliminate the initial eager construction peak.
- USER's latest discard rulings are preserved verbatim in `discard-bucket-drafts-curses-pw-triple.md`, copied from `wip/notrade-cantrips-20261222`. Duplicate walkers and duplicate Oath are live, duplicate walkers rank above surplus mana, and an ultimate-on-entry duplicate keeps its normal value. Ral is first except lethal Chandra; additional Season is middling. No new mulligan-profile generation is authorized before all five required deck landings.

## Next actions

1. Implement exact-storage opt-in as its own commit, with an actual PW eager/lazy equality fixture. Use per-job off/on arm; verify exact plans, prices, units/digests, and measure RSS on gi3/5/6/7 before adoption.
2. Implement USER-amended bucket policy, with targeted tests for net-of-board quotas, mana colour restrictions, duplicate walker/Oath handling, Season and lethal-Chandra promotions, and staged/required-piece protection. Measure effort saved and confounded quality before landing.
3. Build only through `./build.sh`, after current PW/Coin builds using the common build lock. Do not mutate their source trees.
4. Integrate validated commits into the PW landing branch; parent alone runs shared push-queue/GT/CI/viewer procedure.

Other agents own `curses-land-20261228` and `coin-fiery-target-20261228`. PRIMARY's `test/ref_bench.json` and untracked `build.lock`, `run4.pid`, `decks/Curses/`, `decks/Planeswalkers/` are unrelated and must be preserved. This tree owns only its new continuation, copied discard draft, and subsequent explicit PW changes.
