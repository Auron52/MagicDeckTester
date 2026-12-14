# Merfolk paid-top grouping diagnostic — 2026-12-14

Owner: Codex `/root/artifact_fallback_readiness`; root retains orchestration.
Objective: attribute the remaining Merfolk physical seed1044/game-index43/d3/b10
digest difference using fresh matched NO_TOP and no-top-family Release arms.
This is a bounded development diagnostic, not production adoption or a quality gate.

## Current stage: PREPARED, source unchanged

Authoritative preparation:
`build/scratch/claude-triple-fold/rb/merfolk-top-family-20261214/plan.txt`, including
the 13:18 correction: old NO_TOP predates `UpkeepPriority.h` change1a56668a0.
Broad context: `docs/design/triple-orchard-codex-handoff.md`.

Evidence/output root (PRIMARY build volume):
`/workspaces/MagicDeckTester/build/scratch/claude-triple-fold/rb/merfolk-top-family-20261214/matched`.
Exact historical physical replay is taken from `rb/merfolk-attribution-20261214/run.py`:

```
<immutable-engine> 'decks/Merfolk Turns/Merfolk Turns.cod' --profile 'decks/Merfolk Turns/Merfolk Turns.profile.json' --ignore-play-profile --cards-json /workspaces/MagicDeckTester/build/scratch/claude-triple-fold/rb/cards-G4.json --games 1 --seed 1044 --game-index 43 --depth 3 --budget-ms 10 --threads 1 --log-dir <arm-output>
```

Both arms use the same cards, deck/profile/sidecars, flags, compiler and other source
files. Fresh control starts from `rb/codex-pre-nativefold-TurnSolver.cpp` minus
the historical paid-top `PlanOpensBreakpoint` block. Candidate additionally removes
only `if (a.kind == Action::Kind::CastFromHand && a.cast_from_top) { return -9000000; }`.
The prepared candidate/control SHA256 values are b46745dd9e32e84412bf9cdaedd4dee0d7ebbbf98d37a03cfe7a97ac5839dff1
and d87b1d47b7ba94f3ccd16d6d79619b6997cc65e26ed4bc879b8d1d0f3776ae0a.

## Commands, ownership and continuation

Runner (being prepared): `matched/run.py`; launch exclusively through
`bash scripts/box_lane.sh --slots 1 --cap-gb 4 -- python3 <matched/run.py>`.
Each build uses `./build.sh release -- --target mtg --parallel 1` with
`MTG_BUILD_JOBS=1`, `MTG_PGO=0`. No BIG lock, PGO, full units, full quality,
500-game batch, production default change or shared-branch push is authorized.

Only this tree's `src/ai/TurnSolver.cpp` is temporarily writable. Snapshot its
original bytes before replacement and restore them in `finally`; assert hashes of
every other source file before/after each build/replay and at terminal exit.
Preserve immutable binaries, source patches, commands, hashes and status receipts.
If the fresh NO_TOP control differs physically from old immutable NO_TOP, stop
before candidate and resolve that provenance difference first.

Shared same-type standby `continuity_backup` acknowledged repository/tool access
and <=30-minute checks; no recursive backup. Own30-minute and separate2-hour
timers and an exact completion waiter must be verified before launch. No
closed-host wakeup guarantee is claimed; the owner remains active through completion.

Other owners: root owns PRIMARY, Coin viewer tree, and broad integration; H/S4
owns orchard-recover-claude. Do not edit those trees, their scripts, or artifacts.
The root grants this diagnostic temporary exclusive TurnSolver ownership in
triple-triad-codex and will not edit it until release.

Next: preserve provenance, arm timers, commit/push this checkpoint on
`origin/wip/triple-triad-codex`, then launch the single-slot runner, verify an exact
completion waiter, and inspect the fresh control before any counterfactual build.
