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

The guarded-source queue-head full `regression.sh --both` completed 334 smoke and 548
regression jobs, all 860 scenarios, 1,163 strict viewer references with zero
play drift/enum gap, and both required beats. Expected GT drift remains
unaccepted. The per-game audit has seven searched slowdowns; six recover at
depth 8, budget 0 on the guarded `mtg.ph4` binary (`landing-replay4.out`).
The seventh, Cantrips smoke gi29 T5→T6, is independent of
the three PHANTOM folds, wins T5 at four times its play budget, and is still
running at depth 8, budget 0 in `build/scratch/phantom/can29-d8.*`.

PHANTOM rejoined and is the push-queue head; the guarded-source gate ended
09:24 UTC. Its expected exit 1 is solely GT drift (15 smoke, 24 regression
configs); `landing4-gtcheck.log` confirms all 1,948 committed cases
consistent. No other queue entry was waiting at the last status check.
Wait for Cantrips' exact replay, or requeue if another session needs the
head before it finishes. Then accept smoke/regression GT with
its regression rationale, run `test/check_gt_logs.py` and the fast primary
reference check, land and watch Windows CI. The detailed gate and per-game
evidence is in the report and `build/scratch/phantom/landing4-both.log`;
the guarded regression unit gate passed separately (`guarded-regunit-run.log`).

## 2026-12-31 06:09 UTC continuation

The exact Cantrips smoke gi29 replay is still live as PID 2932248
(`mtg.ph2`, `can29-d8.json`), consuming CPU after about 50 hours; its
`can29-d8.err` heartbeat still reports the one game running. Do not
restart it merely because observing it times out. The push queue has
since moved to the Last Stand/Grozoth branch, so PHANTOM must rejoin,
rebase onto the then-current shared head, rebuild and revalidate before
landing. A separate guarded-binary non-clairvoyant pair at depth 5,
20 ms is running in process/session 37286 / 79848, with manifest
`build/scratch/phantom/can29-nc-play-20261231.json` and output of the
same stem. This is a diagnosis of whether the shipped-setting loss
depends on future information; it does not replace the depth-8 gate.
The primary reference scan and `node test/viewer_reference_backup_check.js`
both passed on the current shared source. No GT was accepted here.

## 2026-12-31 fold isolation

The non-clairvoyant Cantrips diagnostic above did not finish its first game
after about 20 minutes. It was stopped by its exact PID; exit 143 is an
intentional termination, and the probe supplies no verdict. The required
depth-8, budget-0 replay remains active under PID 2932248.

An independent work branch, `wip/phantom-folds-isolated-20261231`, stages only
the three guarded PHANTOM admission folds and their tests on shared commit
`c23459066`. It leaves this branch's separate `AIEngine` searched-play scope
fix out so the payment folds and the Cantrips scope change can be gated
independently. See `docs/design/phantom-folds-isolation-2026-12-31.md` on that
branch. This is a new candidate, not a landing verdict; it must pass its own
current-source gates.
