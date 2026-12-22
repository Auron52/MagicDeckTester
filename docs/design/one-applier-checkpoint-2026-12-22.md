# One-applier continuation checkpoint (2026-12-22)

Branch/worktree: `wip/one-applier-20261221`, `/workspaces/MagicDeckTester/.claude/worktrees/one-applier`. The authoritative incoming handoff is `docs/design/handoff-one-applier-to-codex-2026-12-22.md`; its step 4 is active. Scratch is `/workspaces/MagicDeckTester/build/scratch/one-applier` (`$S`). Do not touch the shared branch, defaults, profiles, GT, or references pending the user's adoption decision.

## Last completed stage

The 4b baseline (`177dd78d2`) did **not** converge. Against `rp/r8b-B/wins`, its 78,100-game d0 screen moved 56 games: EDF 16, Dragonstorm 31, KeepMana 9. Its lever-on searched smoke moved one game, Dragonstorm d5 gi149, from T5 to unwon.

Tracing showed that an unplanned main 2 still needs the applier's end-of-main effects. The 4b early return skipped EDF's go-off and Dragonstorm's same-main result. A change to apply an empty plan with `dig_choice=0` and `land_decided=true` restored EDF and Dragonstorm exactly in the three-deck d0 screen and restored Dragonstorm d5 gi149 and Fluctuator d3 gi8 individually. The remaining nine KeepMana d0 differences were a post-combat tail: Kozilek drew cards, but the applier ended the phase without the executor's second pass. Returning for a second pass when the tail gains a card reduced those nine to two; those two cast the drawn spell before playing the land, opposite the executor's order. A blanket empty continuation for every d0 tail fixed those two but created a new KeepMana gi461 loss: Eye of Ugin's activated tutor must resolve inline so Emrakul can be cast in that main phase. Narrowing the handoff to tails with a cast-trigger draw (`CardParams::cast_trigger_draw`) passes the **full 78,100-game d0 screen: zero digest differences** against `rp/r8b-B/wins` with D0_BP off.

## Current source/build state

`src/ai/AIEngine.cpp` has three **uncommitted** edits: the empty-plan end effects with land/dig suppressed; the d0 tail second-pass handoff after a gained card; and a d0 tail live-resolve hook that returns an empty continuation for a cast-trigger draw so the second pass plays a land before solving. They build (`$S/build-s4f.log`, `BUILDRC=0`) and pass the d0 screen. The branch also has the approved 1v1 held-mana interface draft and an intent-axis correction to the deferred breakpoint design document; neither changes play.

The `s4f` chain finished: `SCENFAIL=0`, all 796 scenario outputs and exit codes match `scenpa-r8b`, and all 232 searched smoke configs match `wins-r8b-on` byte for byte. The 79 d0 configs use D0_BP on by default and are assessed separately. The smoke has 191 GT passes / 120 failures, versus 206 / 105 in `r8b-on`; searched files are identical. Its outputs are `$S/build-s4f.log`, `$S/chain-s4f.scen`, `$S/smoke-s4f.log`, `$S/s4f-pa.jsonl`, `$S/wins-s4f`. The old reference is `$S/mtg-r8b`; its lever-on smoke is `$S/wins-r8b-on`, and d0 with `MTG_ONE_APPLIER_D0_BP=0` is `$S/rp/r8b-B/wins`.

Reference safety scan `python3 scripts/check_references_safe.py` passed: all untracked/modified references are on origin or the autosave branch. The low-priority AA d8 b0 replay PID 2570806 was still running.

## Next steps, in order

1. Commit the converged lever reference, cherry-pick `s4-del-wip` (`660000692`) onto it, preserve the empty-plan and tail handoff behavior in the conflict, wait 200 seconds, build, and rerun the same chain without the lever. Require byte identity on all 311 configs and scenarios.
2. Build and run the current unit target, audit final payments with `logs/one-applier/pa_compare.py`, write `logs/one-applier/step4-report.md`, commit/push the WIP branch, and check Windows CI.
3. Then proceed to step 5 adoption from the incoming handoff. The mana-oracle untapper gap and 1v1 interface are separate follow-ups; the latter document is already drafted on this branch.
