# PHANTOM admission folds: handoff (2026-12-29)

Worktree: `.claude/worktrees/phantom-plans`; branch:
`wip/phantom-plans-20261228`. Baseline shared branch:
`65d037567` (Odometer batch 13). Full rationale and audit:
`logs/phantom-plans/report.md`.

The candidate folds three known unpayable-plan classes at admission: ritual
subsets that cannot fund a ritual or its coloured follow-up, Needle Drop with
no possible damaged target, and Kaheera fee-plus-cast without enough coloured
mana. Each flag defaults on. Soundness guards decline the ritual fold when a
filter, land untapper, scaled/domain/graveyard mana source, splice, random
discard or graveyard shuffler can defeat its start-board bound. The independent
mana oracle and `MTG_UNPRUNED` keep their
full menus. A separate `AIEngine` scope fix restores the caller's searched-play
mode after a nested response engine, removing cross-game thread-state leakage.

The guarded Release binary is `build/scratch/phantom/mtg.ph4`. Its ten focused
PHANTOM cases pass (271 assertions), as does the storage-lands case (90
assertions). Its regression unit target passed all 992 cases and 3,405,066
assertions. The fresh paired light oracle census has PHANTOM 5,425 off to
4,393 on (−19.0%) with no new flag class; ENUM-GAP stays 45. A narrowed
three-deck heavy pair is class-identical (PHANTOM 218 in both arms). A targeted
Hinata oracle pair on an old Irencrag Feat flag (seed 7310011 gi10) is also
class-identical: 10 decisions, PHANTOM 12, no MISS or ORACLE-GAP in either arm.
The full 20-game Hinata oracle census remains unmeasured. The guarded held-out
A/B (12 decks × 200 paired games) gains seven net
turns; work-unit ratio 0.9968. Its five slower games are unchanged from the
earlier source: four recover at depth 8, budget 0, and Worldfire gi166 is a
clairvoyance exception (its corrected non-clairvoyant pair both win T5).

The corrected full `regression.sh --both` completed 334 smoke and 548
regression jobs, all 860 scenarios, 1,163 strict viewer references with zero
play drift/enum gap, and both required beats. Expected GT drift remains
unaccepted. The per-game audit has seven searched slowdowns; six recover at
depth 8, budget 0. The seventh, Cantrips smoke gi29 T5→T6, is independent of
the three PHANTOM folds, wins T5 at four times its play budget, and is still
running at depth 8, budget 0 in `build/scratch/phantom/can29-d8.*`.

PHANTOM released the push-queue head at 05:58 UTC for another landing session;
that session later left without moving the shared branch, and PHANTOM remains
outside the queue. Next: join the queue, fetch and rebase if origin moved, then
repeat the required full gate and changed-game audit on the guarded source
while the Cantrips depth-8 replay continues. Release the queue head if that
replay remains pending after validation and another session needs to land.
Accept smoke/regression GT with
its regression rationale, run `test/check_gt_logs.py` and the fast primary
reference check, then land and watch Windows CI. The earlier full-gate result
and detailed per-game evidence are in the report and
`build/scratch/phantom/landing3-both.log`; the guarded regression unit gate
has already passed separately (`guarded-regunit-run.log`).
