# PHANTOM admission folds: handoff (2026-12-28)

Worktree: `.claude/worktrees/phantom-plans`; branch: `wip/phantom-plans-20261228`.
Source baseline: `aa9325837`. Measurements and rationale: `logs/phantom-plans/report.md`.

The candidate folds three known classes of unpayable plan at admission: ritual subsets that cannot fund their ritual or coloured follow-up, Needle Drop without a possible damaged target, and Kaheera fee-plus-cast without enough coloured mana. Each has a default-on A/B flag. The independent mana oracle and `MTG_UNPRUNED` retain their full menus. A subsequent soundness review added guards for land untappers, scalable mana sources (including domain mana and graveyard-land mana), and splice mana. They build and pass the focused tests; play/census remeasurement is pending the large-run slot.

Validation so far:

- Release engine and focused `mtg-test` builds passed. After the soundness guards, `phantom plans*` passed 8 cases and 226 assertions; the changed storage-lands case passed 90 assertions. Logs: `build/scratch/phantom/{test-build2.log,test-build3.log,unit-phantom2.log,unit-storage2.log,domain2-build.log,domain2-unit.log}`.
- Light PHANTOM flags: 5,409 off, 4,138 on (23.5% fewer); heavy: 284 both arms. The light oracle's seven extra ORACLE-GAP flags are all one changed Beasts gi33 decision. Cyclone gained six net APPLY-DROP-ORDER flags through changed play. See the report for the full table and the residual mechanisms.
- Held-out A/B: 12 decks × 200 paired games. Net seven turns gained and work-unit ratio 0.9969. Five slower games: four recover the off-arm turn at d8/b0. Worldfire gi166 is a clairvoyance exception: off T3 vs on T4 with future knowledge, but both reach T5 with `MTG_NC_SEARCH=1` at d8/b0.

Before landing: recheck census/play identity on the corrected source. The new Beasts/Cyclone oracle signatures occur on different off/on starting boards, as documented in the report. Include any adoptable candidate in a normal push-queue batch with the required build, smoke/GT audit and primary reference check. Do not infer a wall-time speedup from the loaded A/B host.
