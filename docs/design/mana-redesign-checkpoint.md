# Mana redesign checkpoint — 2026-12-12

Worktree `.claude/worktrees/mana-proto-a`, branch `wip/mana-proto-a-20261210`.
Goal ACTIVE. No adoption, defaults, GT or mana-clean ledger changes.
Scratch `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8`.

## Current validated source

Published base55d7a699c contains captured-payment context, FIT proof-horizon,
per-game aspiration ownership and current-round crossing-land corrections.
This batch adds end-step timing/coverage/readiness corrections (report129).

- i105/789 build and focused test own0. Engine SHA256
  `3dbea06c628bc699342309fc11c8dd1ea2498715276c345694ef4cdf2fa81b41`;
  test `408df573903df433547a42d94154c2ec0fc7e42d7309d8b96763a6bb16d419ce`.
  TurnSolver.cpp SHA `97d521faa475ffd9740fc0d32e015d096b94099f1b178cc28de33d39dca8d808`.
  i105-source.json includes exact input and binary receipts.
- Focused122 assertions pass, zero FaceUp searched/real/unfanned gaps.
  Full792:4,856 cases /3,858,295 assertions /zero skips /own0.
- All680 controls791 match i104 play/work/final fingerprints exactly,
  zeroFD/board/enabler mismatch. These are work controls, not populationCPU.
- NativeMaze793 original/A actual8 bothT6/original digest/8,875 units,
  with and without verification. Zero inwin hits to recheck: not a general
  cache-clean claim. All local validation drivers terminal, actual exits kept.
- Evidence endstep775-793 verifies771 members, including red/intermediate
  results, exact red788/final789 test inputs, full units and controls.

## What this evaluation establishes

- Grace/Bond gain mode can win now; original crossing advanced the round.
  Shared OpponentHasLost before advance fixes this. Timing-only source already
  recovers direct/deferredGrace8 and directGrace1 through existing cast pins.
- Replenish returns Grace outside that cast-only fan. The current-round
  boundary handles its modes; next-upkeep Emeria keeps the future-leaf fold.
  Replenish subcase actually runs after reorder788;786 did not execute it.
  Explicit mainGraceaxisOFF790 is old/new isolation, not default-source quality.
- Soulstoke780: main put unaffordable, Awakening funds opponent-end-step put;
  default Wanderer body versus lethalLynx. Timing-only actual8 missesT3.
- Intermediatei104 recovers the simple win and passes full784/680controls783,
  but census786 still finds2 searched gaps. GDB787 traces the pre-crossing
  live-source test after combat taps Soulstoke. Strict788 needs attack2 plus
  Lynx10 versus twelve life; actual8 still missesT3 in both main modes.
  Final pre-check anticipates Awakening readiness, then learns the actual menu.
  Existing current-round choices restored; no new cast ordering or menu.
- These are supported-card constructed states, not population frequencies.
  Fixture778 missing-include and779 absent-Thunderblust errors are retained.
  No family is declared useless merely by card name or expected verdict.

## Historical measurement / remaining scope

- whole651:177,000 games on frozeni91. Fixed-Hollow main69:8 better means /
  58 ties /3 worse (Gods,Maze,Cyclone),43 earlier/6 later,0 lost. Balanced
  threadCPU+10.5%. Historical same-seed worker history invalidates assigning
  those metrics to the corrected source; all raw historical results remain.
- Source corrections and utility reviews are in reports122–129 and
  mana-resource-coverage.md. Actual Grove C, canonical playable-exile audit
  input and explicit oracle cap reports are corrected; Goblins remains capped.
- No currenti105PGO yet. PriorPGO703/i96 parity712 was exact for its source.
  Corrected-source quality/CPU and every later/lost/FD review remain owed.

## Running / Windows

- No local engine/build/validation live. Reference777 own0:145 trees safe.
- Windows5106 run48967822539 active at last check; unified74643 owned ONLY
  by functions5871, ci753.json/log.55d7 run48971863343 queued; unified81516
  owned ONLY by functions5955, ci774.json/log. Do not restart/cancel activeCI.
- After publishing this batch, find/watch its run by exact HEAD SHA with
  `gh run watch --interval60 --exit-status`; record actual status/own exit.

## Next

1. Freeze validated clean source, build canonicalPGO with `./build.sh pgo`
   under heavy lock; record source stamp and freeze binary. No C++ edits while
   building. Verify compiler parity on680controls plus native Maze/EDF cases.
2. Run a new matched quality/CPU population with existing pooled harnesses,
   both original and A on this corrected source. Preserve all later/lost/FD
   outcomes and actual8/b0 checks. Historical651 is not the new baseline claim.
3. Continue measured model/usefulness gaps. Notable costs need useful original
   actual8/b0 misses and optimization; additional payment options and strategic
   branches remain distinct. No adoption/default/GT/ledger change. Goal incomplete.
