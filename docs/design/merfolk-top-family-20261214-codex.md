# Merfolk paid-top grouping diagnostic — 2026-12-14

Owner: Codex `/root/artifact_fallback_readiness`; root retains orchestration.
Objective: attribute the remaining Merfolk physical seed1044/game-index43/d3/b10
digest difference using fresh matched NO_TOP and no-top-family Release arms.
This is a bounded development diagnostic, not production adoption or a quality gate.

## Current stage: fresh control PASS; candidate building (13:40 UTC)

Fresh official Release control build completed normally. Immutable binary
`matched/attempt2/mtg-fresh-no-top` SHA256
00bb75ab41f342ebcbec68278e4181014127b80efcf93f556c30d9048d96c50a.
`attempt2/control-comparison.json`: old6fb and fresh control both WIN5,
digest9761e863fb2011f3, units9841, identical opening/mulligan and all22 physical
turn entries (runId excluded). The new replay of old6fb also exactly matches its
preserved historical JSON. Thus the changed UpkeepPriority header causes no
additional observed provenance difference for this physical case.

Second official one-slot Release build is active, child105177 under unchanged
runner102549/session4828/completion47. Candidate CPP SHA256 remains the prepared
b46745dd9e32e84412bf9cdaedd4dee0d7ebbbf98d37a03cfe7a97ac5839dff1;
the sole matched-arm difference is removal of the top PlanGroupKey return.
No candidate result or production-adoption conclusion exists yet.


Private checkpoint1982da327 pushed before launch. First launch stopped before any
build/source replacement because a generic text anchor was not unique. Its
`matched/status.json` records FAILED_SOURCE_RESTORED and unchanged other source.
Those receipts remain intact. Attempt2 uses the complete, unique PlanGroupKey
declaration as anchor and verifies the exact prepared control/candidate hashes.

Active runner PID102549, toolsession4828, completioncell47. Independent exact
pidfd waiter PID102812/session89090 printed VERIFIED and waits on runner102549.
Own timer86869/session21913/observercell42 is verified live: owner30m due13:57:59,
separate2h15:27:59 UTC. Shared continuity_backup confirmed coverage13:28:58.
Actual runner: `matched/attempt2/run.py`; status and all immutable evidence are
under `matched/attempt2/`. The original runner and failed receipts remain in
`matched/`. No BIG lane was acquired; lane admission was13:30 UTC, one slot/cap4.

Original tracked CPP SHA256 f271588e36af9255590cb001bc49e40086e1f147ce090f9db270dfde4dd0f87b;
HEAD:src9c49b69414a3cd7e574095bb1d7d57bd75fd0632;
current UpkeepPriority.h blob287f5005538fafd918d90a56d849d97ef6897238.
Every other source file is enumerated/hash-pinned in `attempt2/other-src.json`.
The runner snapshots all Merfolk deck-directory inputs plus cards-G4 and asserts
them around each build/replay. Physical CLI replay is followed by a one-game
official batch receipt at seed1044/globalgi43 to obtain digest and work units;
this is the same bounded physical case, not a broader sample. Old NO_TOP and
GEN5 are replayed as immutable historical crosschecks. Control must match the
old NO_TOP physical JSON (excluding runId), digest and units before candidate.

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

Next: inspect terminal receipt. On fresh-control parity, runner builds the one-line
candidate and compares both matched arms plus historical GEN5. On a control
provenance mismatch, it stops before candidate. In either case it restores the
original CPP in finally and verifies every other source hash. Report to root
before any broader sample or production change.
