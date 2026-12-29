# PHANTOM admission folds: handoff (2026-12-29)

Worktree: `.claude/worktrees/phantom-plans`; branch:
`wip/phantom-plans-20261228`. Baseline shared branch:
`65d037567` (Odometer batch 13). Full rationale and audit:
`logs/phantom-plans/report.md`.

The candidate folds three known unpayable-plan classes at admission: ritual
subsets that cannot fund a ritual or its coloured follow-up, Needle Drop with
no possible damaged target, and Kaheera fee-plus-cast without enough coloured
mana. Each flag defaults on. Soundness guards decline the ritual fold when a
filter, land untapper, scaled/domain/graveyard mana source or splice can defeat its
start-board bound. The independent mana oracle and `MTG_UNPRUNED` keep their
full menus. A separate `AIEngine` scope fix restores the caller's searched-play
mode after a nested response engine, removing cross-game thread-state leakage.

The corrected Release binary is `build/scratch/phantom/mtg.ph2`. The focused
PHANTOM and storage-lands units pass; the regression gate passed 992 unit cases
and 3,405,066 assertions. The light oracle census has PHANTOM 5,425 off to
4,166 on (−23.2%) with no new flag class. A narrowed three-deck heavy pair is
class-identical (PHANTOM 218 in both arms); Hinata still needs a paired oracle
check because its Irencrag Feat is a ritual. The held-out A/B (12 decks × 200
paired games) gains seven net turns; work-unit ratio 0.9968. Four of its five
slower games recover their old turns at depth 8, budget 0. Worldfire gi166 is
a clairvoyance exception: its corrected non-clairvoyant pair both win T5.

The corrected full `regression.sh --both` completed 334 smoke and 548
regression jobs, all 860 scenarios, 1,163 strict viewer references with zero
play drift/enum gap, and both required beats. Expected GT drift remains
unaccepted. The per-game audit has seven searched slowdowns; six recover at
depth 8, budget 0. The seventh, Cantrips smoke gi29 T5→T6, is independent of
the three PHANTOM folds, wins T5 at four times its play budget, and is still
running at depth 8, budget 0 in `build/scratch/phantom/can29-d8.*`.

PHANTOM released the push-queue head at 05:58 UTC so the waiting
`phase-1-2-deck-analyzer` session could land. Next: finish the Cantrips replay;
join the queue, wait for head, rebase onto any intervening landing, then build
and recheck the new filter/Gamble/graveyard-shuffler guards and Hinata census. Repeat
the required full gate and changed-game audit, accept smoke/regression
GT with its regression rationale, run `test/check_gt_logs.py` and the primary
reference check, then land and watch Windows CI. The existing full-gate result
and detailed per-game evidence are in the report and
`build/scratch/phantom/landing3-both.log`.
