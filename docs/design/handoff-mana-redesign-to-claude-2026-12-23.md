# Mana redesign handoff: Codex → Claude (2026-12-23)

Read `CLAUDE.md` and the applicable `.claude/skills/*.md` before continuing. This handoff supersedes the work queue in `handoff-one-applier-to-codex-2026-12-22.md`; that file remains the detailed history. The user's latest instruction is to hand this work to Claude. The earlier overnight instruction means the redesign should continue in the Claude session, not wait for an adoption decision before investigating new items.

## Boundary and decisions

The Dec 21 direction remains **one applier, one payer, and an independent mana oracle**. The user deferred **adoption** until the next check-in. Here adoption means accepting the one-applier refactor and its measured ground-truth label exceptions, then landing its source on the shared branch through the push queue. Do not change the shared branch, defaults, profiles, ground truth, or references before that decision. The single-payer study and native haste prototype are separate WIP work; neither is part of the one-applier adoption request. WIP branches are pushed directly.

The active Codex goal was to complete one-applier step 4 and step 5 evidence, fix the independent oracle untapper gap, and advance the single-payer redesign. Step 4 and evidence are done; the payer decision and native haste validation remain open. Claude should continue the redesign goal rather than treating this handoff as its completion.

## Branches and evidence

| Branch / worktree | Pushed head | State and next decision |
|---|---|---|
| `wip/one-applier-20261221` / `.claude/worktrees/one-applier` | `b5a923da1` before this handoff document | Step 4 finished, step 5 evidence complete. `logs/one-applier/step5-adoption-report.md` is the adoption review. Source includes the independent mana-oracle untapper correction, including Wirewood Lodge as unmodeled. Worktree was clean before adding this document. Await the user's adoption decision; do not land it yourself. |
| `wip/one-payer-study-20261222` / `.claude/worktrees/one-payer-study` | `4c578102d` | Default-off experimental A-core selector and copied payer studies. `docs/design/one-payer-study-checkpoint-2026-12-23.md` is the running decision record. Worktree clean and pushed. A-core live selector has unacceptable measured cost; continue toward a cheap expected-use rank shared by search and real apply. |
| `wip/one-applier-native-haste-20261223` / `.claude/worktrees/one-applier-native-haste` | `c1cf7534b` | Isolated native same-plan haste prototype, based on the one-applier branch. Worktree clean and pushed. Do not land before tests, matched play results, and rules review. |

One-applier evidence: 5,327 units / 796 scenarios and 1,132 strict viewer references with no drift; a held-out 9,000-game comparison showed a slight mean gain. Windows CI is green. The report identifies 14 informational `END-FLOAT` labels, small positive held-out Hinata/Maze means, and 15 Niv b30 slower games recovered at d8b0. These are the concrete exceptions for the adoption discussion.

Single-payer evidence: the original copied A study has one known Hinata immediate-win score improvement and no demonstrated live gain. A matched 720-game native versus A-core live-selector run completed all 720 native games and 717 A-core games; three Gods games each exceeded 50 CPU minutes, so the run was interrupted. On the 717 paired games the mean turn delta was +0.002789 ±0.004412 paired SE, with 4 faster, 6 slower, and losses 5→5. Across 15 full matched jobs (600 games), CPU was 1,215,291 ms native versus 6,320,773 ms A-core (5.20×). The censored quality result provides no gain that justifies that cost. See `logs/one-payer-study/l2-live-acore-720-report.md` on the payer branch. Raw scratch is `build/scratch/one-payer-study/l2-live-acore-720-{native,acore}/`.

## Native haste prototype: immediate continuation

The native haste branch cherry-picked prototype `04ceda0c8`, preserved the current one-applier mana bound in the conflict, and added the exact mana gate bypass when `plan_haste_bound == 0`. It has two focused Elves unit tests in `test/unit/test_elves.cpp`: a same-plan `Concordant Crossroads → Priest of Titania → Elvish Clancaller` line, and a scaled-dork line with Crossroads already on the board. Both require the full plan and successful application in both search and real apply worlds. The feature controls are `MTG_SAME_PLAN_HASTE_SEQ` and `MTG_SAME_PLAN_HASTE_APPLY_ORDER` (default on in this prototype). Earlier prototype evidence is `logs/mana-proto-a/a-benefit/report.md` on `wip/mana-proto-a-20261210`: 35 of 37 earlier gains recovered, with no A-off worse, but without current ground-truth validation.

At handoff, the cold Release build was running in `.claude/worktrees/one-applier-native-haste`:

```
bash scripts/box_lane.sh --slots 2 -- ./build.sh release -- --target mtg-test mtg
```

It had reached approximately 250/448 compile steps without an error at 11:37 UTC. Build wrapper PID was 529986, Ninja PID 530427; these are ephemeral. Check the processes and built binary timestamps, and rerun the command through `build.sh` if needed. **The tests and matched haste holdout have not yet run.** Once built, run the two focused unit tests and then the full unit target. The disjoint 1,000-game Elves/Fungus manifest is `logs/one-applier-native-haste/heldout-1000.json` on that branch; compare the same binary with the haste flags off/on at the shipped play settings. Preserve per-game wins, means by deck, slower cases, and work/CPU cost. Investigate every slower game before considering any landing.

An 80-game control on the old one-applier binary finished at `build/scratch/one-applier-native-haste/control-80-old/`. Its first seed block gave Elves 40 games avg 4.1750 and Fungus 40 games avg 4.7500. The old binary hash was `757939be0142879778f49a656866b5014242260cc621ff4a553e435716f941eb`. Use this small control only as a byte-equality check against the new binary with both haste flags off; the full holdout should use same-binary flag off/on. The old run used `MTG_PGO=0`, `MTG_DUMP_WINS=1`, `MTG_RSS_CAP_GB=12`, and `--threads 4` as a deliberately small check; the full holdout should use the machine's available concurrency while respecting the one-big-job lock.

## Other live process and closeout

At 11:37 UTC a separate old `MTG_NC_SEARCH=1` two-job payer run was still present (PID 313252, started ~19 hours earlier) with output under `build/scratch/one-payer-study/nc-off.log`. It predates this handoff and was not part of the A-core result above. Inspect its manifest/log before changing or stopping it; do not infer a result from its age.

Before ending the Claude session, run `python3 scripts/check_references_safe.py` and ensure any new references are committed and pushed in their own tree. At this Codex handoff the repository-wide scan was started and its final result had not yet returned.
