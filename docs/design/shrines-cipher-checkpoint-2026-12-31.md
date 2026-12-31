# Shrines / Cipher / Panglacial Ramp checkpoint (Claude, from 2026-12-31 08:50 UTC)

Picks up `handoff-codex-to-claude-2026-12-31.md`. Owner: one Claude session. Worktree `.claude/worktrees/shrines-land`,
branch `shrines-int`, pushed as `origin/wip/shrines-int-20261231`. `origin/shrines-land` (2551cd976) is the untouched
pre-integration copy.

## Done
- **Integration.** `shrines-land` squashed onto the current shared branch (it was 194 commits behind). 66 conflict hunks:
  both sides' crossing pins, folds and ability modes kept; `ForcedDiscardMode::OpponentChooses` folded into the shared
  branch's identical `OwnerChooses`; the ladder-aspiration game check dropped because `p18ab` is now cleared per game.
- **Cipher, fourth combat copy.** `kCombatDigMaxOrdinals` 3 -> 4. The pin is an int32, so four 4-bit ranks fit below the
  proliferate half at bit 16. On the WIP branch the focused suite passed 18/18 cases, 565 assertions. The fix and its fixture
  are ported here (not yet run here): `test_cipher.cpp` is on the shared branch now, so nothing waits on the Cantrips branch.
- The Cipher *viewer* commits (98bc291f1, 9a841d6c4, 275f95006, a1a8ad2b7) stay with the active owner of
  `wip/cantrips-ckpt-20261228`; they are not on the shared branch and are not duplicated here.

## Shrines cost: what the 0.715x is made of
The gate is wall time (USER 2026-12-27 / 12-28), so 0.715x is a real failure; the 0.332x units ratio does not excuse it.
- A few games carry it. Regression d5 b20, mismatch-sweep wall: seed 2006 gi 4 2,123 s, seed 3007 gi 4 889 s,
  seed 2013 gi 11 371 s, of about 5,180 s for all 50 games.
- Seed 2013 gi 11 (old source): one turn-1 pass took 120.7 s of about 130 s and was then ABORTED at the priced ceiling. It
  refused 101.5M subset visits after that ceiling had tripped. The shared branch now ends such a walk
  (`MTG_BP_PRICED_STOP_WALK`, 2026-12-28); Hinata had the same waste, so the ratio has to be re-measured, not inferred.
- About 38% of that game is `CastDominanceFold`, mostly its payability questions.

## Next
1. Build, then `mtg-cipher-test` and `mtg-shrines-test` (new focused target), then scenarios.
2. 50 gated Shrines games on the new binary (`build/scratch/claude/shr50.json`), then profile what is still dear.
3. `suite_gate.py --cost decks/Shrines` in one pooled run with Hinata. Then tie-break sample, GT, push queue.
4. Panglacial Ramp: GT after bucket bottoming, then `mullgen.sh run`, then `valueleaf.sh run`, strictly in that order.
