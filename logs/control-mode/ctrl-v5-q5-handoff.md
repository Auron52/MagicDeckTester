# ctrl-v5-q5 handoff (control-mode v5 Q5: EE enchantments as targetable objects)

Branch `wip/ctrl-v5-q5` (worktree `.claude/worktrees/ctrl-v5-q5`, base ab878b71f). Pushed to origin.

## Done
* 3025c0123 -- engine + harness + schedule: `perm` kind, `id=` / `src=` / `grove` fields (harness doc section 13),
  SyncOurPermanents, value-ordered removal picks (ctrlperm::Value), Archdruid's Charm / Farm Animals prunes lifted
  while the opponent holds a targetable artifact/enchantment, lock ends at once via GameState::ctrl_zt_src; unit tests
  test/unit/test_ctrl_perms.cpp (8 cases).
* 7dccce6f5 -- control_replay_test.py: legacy tests pin with_perms=False; test_ee_perms added (python suites pass).
* 9a85d1078 -- doc: validation + measurement.
* Goldfish identity 195/195 vs gf_v4. Measurement: doc section 13 table (all decks kill -0.057 rounds, elementals
  -0.333, beasts -0.067, others 0; beasts cpu x2.2).

## Remaining (in order)
1. mtg-test build (lane, `build/scratch/ctrl-v5-q5/build3.log`, ends with an `EXIT n` line), then run
   `bash scripts/box_lane.sh --slots 2 -- build/wt/ctrl-v5-q5/Release/mtg-test` from the worktree and fix any failure
   (new cases: "ctrl perms:*"; existing ctrl_inject / ctrl_block cases must still pass).
2. Push; the parent cherry-picks.

## USER rulings (verbatim)
* Q5 default 2026-12-04: "Artifact/enchantment removal never targets EE's enchantments -> **Model it** (a gap, not
  deliberate). Target choice: the permanent the removal's owner would value most (EE's highest-value enchantment; ties
  by mana value)."
* 2026-12-04: "Please try your best to come up with good defaults. ... I'm treating this more as a prototype with the
  goal being to model the advantage in real play. ... control cards on the gauntlet decks side are undermodeled and this
  itself might be an issue."
* 2026-12-04: "we shouldn't be using the shared branch for this work" (push only wip/ctrl-v5-q5, no push_queue).
