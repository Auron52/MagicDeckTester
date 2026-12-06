# duel-critter handoff (exp7 Critter -7.0 pp root cause), 2026-12-06

Scratch: /workspaces/MagicDeckTester/build/scratch/duel/critter (flips.py, cmp.py, board.py, show.py, scan.py; traces
ts/ = exp7 TS binary 1d0cbc749c9f, old/ = bud binary 2c21d92b09b4, fix/ = fixed binary; both repro arms 13/13
digest-identical to exp7 / bud1+bud2).

## Verdict: VARIANCE (plus one small completeness hole, fixed)
* 13 flips, 3 to the new model / 10 away: sign test two-sided p = 0.092; the most extreme of 15 decks
  (P(some deck at p <= 0.092) ~ 0.77). Critter's flip count (13/100) is ordinary (creature_giving 26, giants 23).
* Mechanism of all 13 (wins and losses alike): the SHOCK/FETCH TIMING model. First EE divergence is a land/fetch
  choice at T1-T2 (e042: T6 shock pay for a Sterling Grove tutor): the old model cracked fetches on play and paid
  shocks for nothing (e096 old T1 life 14, e095/e120/e057 paid 2-3 life with nothing cast); the new one holds and
  cracks at the end of the opponent's turn. The library is then shuffled at a different time / without a different
  card, so EE's draws diverge (12 of 13 pairs; e076 is a pure searched-play difference). Devil rule: not involved
  (Critter has no Devil). FoV/shroud fix: no first divergence touches FoV.
* One real hole (e096): T2 Parallax Wave needed the held Heath + Foothills cracked AND Exploration's second land drop.
  The second drop is reached only by the site-10 continuation, which cannot crack a held fetch first
  (AppendHeldFetchCrackFirstPlans top-level only), and DuelLandTimingFold dropped the first section's cracks. A
  diagnostic build counted 0 Wave plans at T2 (root or continuation): unfindable at any budget.

## Fix: wip/duel-critter a10c83b00 (rebased on origin/wip/duel-s1 2c1c4dc68)
DuelLandTimingFold keeps a crack / pin plan when its section can open an extra-drop continuation (LandDropNewlyOpen's
test). Unit test in test/unit/test_duel.cpp ("an open extra land drop keeps the crack...").
* Goldfish/control identity: 12/12 jobs identical (s11/ident/gf.json, exp7 binary vs fixed, same basis 4a91dc8d3).
* 13 pairs re-run (fixed binary on the exp7 basis): 10/13 byte-identical to exp7 TS; changed e006 (loss -> WIN),
  e096 (still a loss, now round 4), e145 (still a win). Wins: old 10, TS 3, fix 4.
* e096 under the fix exposes a second issue (NOT fixed, reported): SearchFetchCrack (DuelRunner.cpp ~:949-950 at
  4a91dc8d3) cracks the candidate THEN shuffles with the shared seed. The candidates' libraries differ by the
  fetched card (and "hold" by length), so the shared seed does NOT pair the draws: each candidate is scored on
  different draws, one turn deep. In e096-fix it cracked the Heath for a Forest with Wave / Opalescence / EE (all WW)
  in hand. Suggested fix: fix one reference order (shuffle the uncracked library once) and order every candidate's
  library by it (common random numbers).

## PENDING (detached chain, PID in scratch units.pid)
units.sh: lane build of mtg + mtg-test on the rebased worktree, then scripts/unit_par.sh with 2 shards.
Markers: critter/build_test.rc, critter/units/rc, critter/units.DONE; log critter/units/units.log. NOT yet run
when this was written: the unit test has NOT been executed. Check units/rc before merging the fix.
