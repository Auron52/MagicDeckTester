# Merfolk paid-top grouping diagnostic — 2026-12-14

Owner: Codex `/root/artifact_fallback_readiness`; root retains orchestration.
**Status: COMPLETE, bounded result; production source restored.**

## Finding and limits

For physical seed1044/global game-index43/d3/b10, removing only the paid-top
`PlanGroupKey` return restores GEN5's complete physical game, digest and work
units. This attributes this remaining witness to that grouping line. It is
consistent with an enumeration/tie-order effect; the test does not establish a
production repair, general quality, or parity for all28 of500 historical digest
movers. No500-game batch was launched and no production change was adopted.

| Arm | Win turn | Per-game digest | Work units |
|---|---:|---|---:|
| Historical NO_TOP6fb | 5 | 9761e863fb2011f3 | 9841 |
| Fresh matched NO_TOP | 5 | 9761e863fb2011f3 | 9841 |
| Fresh matched no-top-family | 5 | e06aebd0a59891b1 | 9837 |
| Historical GEN5 | 5 | e06aebd0a59891b1 | 9837 |

Old and fresh NO_TOP have identical opening, mulligan and all22 physical turn
entries, with only runId excluded. Old NO_TOP's new replay also matches the
preserved historical game JSON. This removes the changed UpkeepPriority header
as an observed provenance ambiguity for this case. Candidate and GEN5 also
match every physical entry, opening, mulligan, digest and unit count.

Fresh control/candidate differ in two turn entries. The first is entry20,
T5/extraTurn1/MAIN_1. Both cast Seahunter#38 and equip Lightning Greaves#26 to
it; control casts Rishadan Dockhand#32 between those actions, whereas candidate
and GEN5 cast Silvergill Douser#42. Both still winT5. There is no measured win
quality improvement or loss in this one-case diagnostic.

## Exact provenance and preserved evidence

Authoritative preparation:
`build/scratch/claude-triple-fold/rb/merfolk-top-family-20261214/plan.txt`, including
its13:18 correction; broad context is `docs/design/triple-orchard-codex-handoff.md`.
Old NO_TOP dates04:08 and predates UpkeepPriority optimization1a56668a0.
Both fresh builds use current identical other source files; the control is the
exact saved `rb/codex-pre-nativefold-TurnSolver.cpp` minus the historical paid-top
`PlanOpensBreakpoint` block. The candidate additionally removes exactly:

```cpp
if (a.kind == Action::Kind::CastFromHand && a.cast_from_top) { return -9000000; }
```

Source SHA256 values:

- Restored original CPP: f271588e36af9255590cb001bc49e40086e1f147ce090f9db270dfde4dd0f87b.
- Fresh control CPP: d87b1d47b7ba94f3ccd16d6d79619b6997cc65e26ed4bc879b8d1d0f3776ae0a.
- Candidate CPP: b46745dd9e32e84412bf9cdaedd4dee0d7ebbbf98d37a03cfe7a97ac5839dff1.
- HEAD:src stayed9c49b69414a3cd7e574095bb1d7d57bd75fd0632.
- Current UpkeepPriority.h git blob:287f5005538fafd918d90a56d849d97ef6897238.

Immutable engine SHA256 values:

- Fresh control:00bb75ab41f342ebcbec68278e4181014127b80efcf93f556c30d9048d96c50a.
- Candidate:244fc6f1c57f6eb4fc1ee36700780d6620b2195b2b110aac13c96c27984e3699.
- Old NO_TOP:6fb1027b618ad32aaa748a4f69783bf813ff97068fb95d254e7f68dab6cfa82f.
- GEN5:1aeca7b7ffce8482f35acfc06e42edc7814c2e3717b7ccfa4892f6138708ef75.

All results live on the PRIMARY build volume at:
`/workspaces/MagicDeckTester/build/scratch/claude-triple-fold/rb/merfolk-top-family-20261214/matched/attempt2/`.
Important receipts are `status.json`, `control-comparison.json`,
`comparisons.json`, `other-src.json`, each arm's `stdout.log`/`batch.log`, physical
`game/*.json`, and official per-game `wins/*.wins`/`*.units`. Immutable binaries
are `mtg-fresh-no-top` and `mtg-no-top-family`; exact source snapshots and patches
are stored alongside them. `status.json` pins every Merfolk deck-directory file,
cards-G4, inherited MTG flags, commands and engine hashes. All other source hashes
and all deck/cards/profile/sidecar hashes were asserted around each stage.

## Commands and completed execution

Both builds used only ONE small slot/cap4:

```
bash scripts/box_lane.sh --slots 1 --cap-gb 4 -- python3 -u /workspaces/MagicDeckTester/build/scratch/claude-triple-fold/rb/merfolk-top-family-20261214/matched/attempt2/run.py
./build.sh release -- --target mtg --parallel 1
```

Build flags were MTG_BUILD_JOBS=1 and MTG_PGO=0. Both official optimized Release
mtg target builds passed. No BIG lock, PGO build, unit suite, regression tier,
full quality run or GT change occurred. The physical CLI invocation was copied
from historical `rb/merfolk-attribution-20261214/run.py`:

```
<immutable-engine> 'decks/Merfolk Turns/Merfolk Turns.cod' --profile 'decks/Merfolk Turns/Merfolk Turns.profile.json' --ignore-play-profile --cards-json /workspaces/MagicDeckTester/build/scratch/claude-triple-fold/rb/cards-G4.json --games 1 --seed 1044 --game-index 43 --depth 3 --budget-ms 10 --threads 1 --log-dir <arm-output>/game
```

Every arm then ran an official one-game batch receipt for this SAME physical
case (seed1044, game_index43, depth3, budget_ms10, ignore_play_profile=true), with
MTG_DUMP_UNITS=1, to preserve actual digest and work counts. The manifest,
commands and logs are saved. This added no new physical seed to the sample.

Runner PID102549/toolsession4828 completed exit0 at13:43:59. Its exact pidfd
completion waiter PID102812/session89090 printed VERIFIED and later TERMINAL;
observercell47 was harvested normally. Finally restored the original CPP and
verified every other source hash unchanged. Source was never committed in a
temporary diagnostic state. **The tree's build/Release/mtg now holds the diagnostic
candidate, whose source differs from restored tracked CPP; use the immutable
receipts or rebuild before any later current-source verification.**

Private tracked checkpoints before/after material stages:1982da327 (preparation),
632af2b01 (active build/continuity),6e3c55507 (fresh control parity); this final
report is pushed only to origin/wip/triple-triad-codex. Initial preflight launch
stopped before any build or source replacement because a generic text anchor
was not unique. Its original `matched/status.json` and runner remain preserved;
attempt2 uses the complete unique PlanGroupKey declaration and exact SHA checks.

## Continuity and ownership release

Own timer PID86869/session21913/observer42 was verified live with30-minute owner
checks (first13:57:59) and a separate2-hour timer (first15:27:59). Shared same-type
standby continuity_backup acknowledged repository/tool access and <=30-minute
checks. No closed-host wakeup guarantee was claimed. Build/replay/waiter stages
have ended; own status timers cover this final handoff and are stopped after the
private final push. The final close receipt is `matched/final-close.json`.

Root owns PRIMARY, Coin viewer tree and broad integration; H/S4 owns
orchard-recover-claude. None was edited. Temporary TurnSolver ownership in
triple-triad-codex is released after the final report to root. Root reviews this
bounded attribution before deciding any broader sample or production repair;
no follow-up run is queued by this diagnostic.
