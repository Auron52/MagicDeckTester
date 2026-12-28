# PHANTOM admission folds: handoff (2026-12-28)

Worktree: `.claude/worktrees/phantom-plans`; branch: `wip/phantom-plans-20261228`.
Source commit: `aa9325837`. Measurements and rationale: `logs/phantom-plans/report.md`.

The candidate folds three known classes of unpayable plan at admission: ritual subsets that cannot fund their ritual or coloured follow-up, Needle Drop without a possible damaged target, and Kaheera fee-plus-cast without enough coloured mana. Each has a default-on A/B flag. The independent mana oracle and `MTG_UNPRUNED` retain their full menus.

Validation so far:

- Release engine build passed. The focused `mtg-test` build is still running in `build/scratch/phantom/test-build.log`; run `build/Release/mtg-test --test-case='phantom plans*'` and the storage-lands test when it finishes.
- Light PHANTOM flags: 5,409 off, 4,138 on (23.5% fewer); heavy: 284 both arms. The light oracle's seven extra ORACLE-GAP flags are all one changed Beasts gi33 decision. Cyclone gained six net APPLY-DROP-ORDER flags through changed play. See the report for the full table and the residual mechanisms.
- Held-out A/B: 12 decks × 200 paired games. Net seven turns gained and work-unit ratio 0.9969. Five slower games: four recover the off-arm turn at d8/b0. Worldfire gi166 is a clairvoyance exception: off T3 vs on T4 with future knowledge, but both reach T5 with `MTG_NC_SEARCH=1` at d8/b0.

Before landing: finish focused units; check the new Beasts/Cyclone oracle signatures for payable lines lost by admission; then include this candidate in a normal push-queue batch with the required build, smoke/GT audit and primary reference check. Do not infer a wall-time speedup from the loaded A/B host.
