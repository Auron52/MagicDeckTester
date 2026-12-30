# Grozoth G14 handoff (2026-12-27)

Worktree `/workspaces/MagicDeckTester2/.claude/worktrees/grozoth`, branch `grozoth-analysis` (LOCAL: never push, never
merge; the parent lands). Ledger: `docs/design/analysis-Grozoth.md`, section **G14** (review notes, quick check, both
identity censuses, the BP_EMPTY_FIRST result are written there). Scratch: `/workspaces/MagicDeckTester2/build/scratch/claude/grozoth/g14/`
(below `$S`). Binaries: `$S/mtg.nwl` (src `cfdab5f27`), `$S/mtg.bpef` (src `619bebebb`, defaults identical to mtg.nwl:
g04/g20 byte-identical incl. units).

## Done (commits)
- `cfdab5f27` MTG_NOWIN_LINE review fixes (leaf grades under the node's own predicate `GradeNoWinEnabled`; a pass ROOT
  takes no no-win from a memo) + 3 unit cases in `test/unit/test_leaf_kill_only.cpp`. Compiled clean (MTG_BUILD_JOBS=2).
- `c0a98a448`, `63fca4021`, `758358fd8`, `2718dece6` ledger: review notes; quick check (g20 223,724 -> 104,207 units, same
  no-win; g04 identical); census 1 (206/206 play identical, units move on 8 decks, Grozoth kc1 0.926x); census 2 (smoke
  d5 rows, 150/150 play identical, 17 rows' units move, increases up to Hydras 2HG +1.65%); BP_EMPTY_FIRST A/B.
- `619bebebb` MTG_BP_EMPTY_FIRST wired (default OFF; bp-node children moved into the lambda `bp_node_children`, phase A
  EMPTY arms in the base loop, phase B ranked children after it) + stats counters: `inwin_refused`, `leaffree_refused`
  (graded-node refusals) and `karoo_land_first plans= inner_own_land_overwritten=` (task 4's side note).
- `9070567b7` CMake target `mtg-test-g14` (EXCLUDE_FROM_ALL; test_mana_payment (main), test_leaf_kill_only,
  test_bp_wave_empty, test_bp_dev_seq, test_bloodsun_nestedbp, test_passive_bp_records, test_karoo_bounce_search,
  test_grozoth_amulet_karoo, test_grozoth_provider).

## Results so far
- NOWIN_LINE: play identical on 356/356 census pairs; units down overall (census 1 0.945x, census 2 0.966x).
  Refusal counters on g04+g20: memo_refused 0, inwin_refused 0, leaffree_refused 0 (Grozoth pays nothing for them).
- BP_EMPTY_FIRST on Grozoth's 44 kc1 games: units +28.6% (d5) / +19.5% (d3), 30/44 play moved, 0 slower, 1 faster (d3,
  -1 turn). Root cause in the ledger (ranked-child wins of early bases now wait behind every EMPTY subtree; the EMPTY
  pre-skip / put-back fold need child 0's apply). No slower game -> no recovery owed. Default OFF, the USER's call.
- Task 4 side note: g04+g20 `karoo_land_first plans=1,763,845 inner_own_land_overwritten=0` -- the inner enumeration
  never played its own land in those games; no instance of the defect observed (not a proof for other boards).
- Held-out NOWIN A/B (`$S/c3`, partial at handoff, 18 of 28 rows done; read with
  `python3 $S/tools/abcmp.py $S/c3/logs old $S/c3/logs new`; -1 in .wins = no win, the tool maps it to 99):
  Buyback units 0.713 (3 games moved, none slower), Buyback 2HG 0.630 (6 moved, 1 FASTER: gi22 no-win -> T6),
  Coin Flip 2HG 0.970, Gods 0.997, others 1.000-1.004 with no play moved, **Keep Mana gi1 SLOWER in both 1-head and 2HG
  (old T8, new no win), Keep Mana units 1.031 (1-head)**. That game must recover at d8 b0 (queued, see below) and be
  root-caused if it does not: why the graded line differs from the fallback there (`MTG_FD_TRACE=1` on both arms at d5,
  seed 8008002 gi1 -- CHECK first that the single-game repro reproduces the A/B game: the A/B job was seed 8008001
  games 32, I assumed game k = seed 8008001+k with game_index k, as G12's gate manifest does).

## Running jobs at handoff (all detached; 2 threads total at any time)
1. `$S/c3/run.sh` -> mtg PID under bash PID **1348999**; output `$S/c3/c3.log`, per-game `$S/c3/logs/`, marker
   `$S/c3/DONE`. Contents: (A) NOWIN A/B 56 jobs (14 decks x 1-head/2HG x 32 games, seeds 8008001+gi, both arms);
   (B1) BP_EMPTY_FIRST=1 on every smoke d5 row (3 games; pair with `$S/bi5/bi5.log` '__new' via
   `python3 $S/tools/efcmp.py $S/bi5/bi5.log $S/c3/c3.log`); (B2) done (Grozoth kc1, above).
2. `$S/after_c3.sh` (bash PID **1409452**) waits for c3, then runs `$S/chain4.sh` serially: scenarios on mtg.bpef
   (`$S/scen.log`, `$S/scen.done`) -> build + run `mtg-test-g14` (`$S/build_test.log/.done`, `$S/unit.log/.done`) -> d8 b0
   recovery of Keep Mana gi1 both arms (`$S/rec/rec.log`, `$S/rec/DONE`) -> the GATE (`$S/gate/run.sh`: G12's gate100
   manifest on mtg.bpef, `$S/gate/batch.log`, `$S/gate/logs/`, `$S/gate/DONE`) -> `$S/chain4.DONE`.
   Read the gate with `python3 $S/gate/gate.py` (units ratio + se, ms, avg win turn, top-5 share, AND the 100-game
   Grozoth NOWIN A/B vs G12's gate100 = the old-arm-equivalent binary).
   Arm a run_in_background waiter on these (kill -0 1409452, or the markers), 115-min cap, re-arm.

## Remaining, in order
1. When c3 lands: full NOWIN A/B table per deck (net win-turn delta per deck must be <= 0; units per deck), B1 census
   of BP_EMPTY_FIRST (which decks move; their slower games need d8 b0 recovery before reporting).
2. Keep Mana gi1: recovery result; if it does not recover, root-cause (graded line vs fallback choice at the decision
   where they diverge) and find a fix that keeps the fallback removed. The change must end ON by default if validated.
3. Scenarios / unit results (chain4). Fix anything red before anything else.
4. Gate: report units, ms, se, top-5 share; Grozoth's 100-game play comparison.
5. List every deck whose GT moves: from the censuses, play moved nowhere in the tier rows sampled; `.units` move on
   (census 1/2) Grozoth-n/a (not in suite), Storage Lands, Fluctuator, Buyback, Gods, Alchemist, Coin Flip, Keep Mana,
   Hydras, Maze's End, Beasts, Sea Creatures, Creatureless Burn, Mirrorwing, Wellwisher Elves (+ any the A/B adds:
   Keep Mana play moves on seed 8008002). The full smoke/regression accept is the parent's landing step.
6. Ledger: add the A/B table, recovery, gate, GT list; final report.

## Open questions for the USER (surfaced, not blocking)
- BP_EMPTY_FIRST default: measured +25% Grozoth units with no win-turn change; recommend leaving OFF. The USER's call.
- Carried: move the breakpoint roadmap / bounced-land exemption ahead? Default: keep the USER's order (last).
- Carried: unit pricing of post-apply duplicates -- the USER's.

## USER rulings (verbatim, copied from g13-handoff.md)
From the G12 brief (2026-12-26 / cache):
- "We can't break "the hit charges what a miss would" for the shared cache. That was an intention design decision to
  keep games consistent everywhere."
- "I consider it a bug if we have to open main 2 just to reconsider options."
- "Unless it is truly something relevant to going after combat … it should be either considered by the original line
  or after a breakpoint. We often seem to use the second main as a crutch to fix issues with our line or breakpoint
  handling."
Carried from g11-handoff.md (verbatim there; copied):
- "Are single plans not able to play multiple land drops? That seems kind of suboptimal if they cannot for any decks
  that have cards that allow more than one. If we don't allow this then what is the reasoning and how to we avoid
  issues?"
- "Yeah, I can't see a great reason for the additional breakpoints on additional lands. We could potentially even
  allow additional lands when an exploration or fastbond is played in the line. But yes, the question is whether doing
  it this way is an actual positive. I would initially expect that to be the case since it avoids reconsidering
  cards. It would be great if it actually helped decks like Blood Sun and Maze's End which are difficult cases."
- "But this is a follow-up step." (the broad bounced-land exemption)
- "The 0.65 is preferably wall time, but on this box we should use work units because of contention." (2026-12-26,
  via the G10 brief) -- gate on units, report ms beside them.
- Cost bar shape: "I guess comparing play settings of the deck to play settings on Hinata is the primary thing. They
  don't need to be the same settings, but what we ship for the deck." PRIMARY = Grozoth d5 b20 (no profile) vs Hinata
  shipped (value_play d5 b30), interleaved, real-game cost only; d3 vs d3 secondary.
- THE GOAL: "real-game cost at most 0.65x Hinata. Real game means excluding the new deck's bottoming (mulligan trial)
  cost. Only the USER grants exceptions, and agents never propose one."
- Breakpoint minimisation (LAST): "I would also be curious as to whether we need the ability breakpoints after landing
  or if we should add all of that to the plan at the start. This item can wait until last, but really the only 100%
  required breakpoints are for cards going into hand, particularly those that are unknown. For now we can keep it
  limited to cards going into hand and abilities and then consider whether we want to integrate the ability option.
  If removing the breakpoints is a big help we could even consider then allowing access to tutored cards or the like.
  I'm not sure this is a good idea or needs to be done, but it is an option if there is headroom to be gained.
  Essentially the only breakpoints we can't really avoid are those requiring clairvoyance (potentially ignorable in
  clairvoyant goldfishing) or started by opponent action in 1v1. That said, it might not be worth doing this level of
  breakpoint pruning, because the complexity of putting together plans can be higher."
- Karoo cycle: "I see. I wonder if it makes sense not to count the bounceland cycle as a breakpoint. I think it does
  because the Bounceland is not a new card. It was in the hand originally and ends in the hand. Essentially we should
  be able to use the land drops there just as generators of mana." / "Though I guess we need to be a bit careful to
  ensure we can multi-play those lands. If they were in hand originally and returned we should be able to play them
  again as part of the same plan or this won't work." / "So that would be as true for the regular land you bounced as
  the bounce land you returned as-is." / "Yes, that simplifies things for now. We might want to try allowing replay of
  any bounced land without a breakpoint if skipping that more common breakpoint would be a notable saving. That could
  be particularly helpful for decks that don't have multiple land drops as they wouldn't even need to consider
  replaying."
- Coordinator 2026-12-26 (mid G10): "On v2's default: if v2 is a SOUND cover, meaning nothing is unfindable at
  unlimited budget and the deferred wave still fans any plan that fails the check, then by repo rule it is a sound fold
  and defaults ON. It is not a USER-owned decision. ... It only becomes a USER decision if the A/B shows slower games
  that do not recover at d8 b0 ..., or if v2 turns out to be lossy." Also: "Hand off only once you pass ~250K."
- Coordinator (G10 brief): v2 is PLANNED work, not an open question. Re-pricing that only re-prices a finite budget is
  allowed; lossy routes need an A/B and a USER decision, default OFF. Caches must never change units or a decision.

Added by the G13 brief (coordinator): fixes search-side only; never change mulligan/keep policy or play settings; never
propose a cost exception; gate on units, report ms beside them; don't change unit pricing (open USER question); the
breakpoint roadmap and bounced-land exemption stay LAST.


## Standing brief rules (G14 brief)
- 2 threads total (engine + build; `MTG_BUILD_JOBS=2`), box shared under an 8-thread cap. `MTG_RSS_CAP_GB` on every
  engine run (12 batch / 4 single). No timeouts. Long runs `setsid nohup` + DONE marker + a run_in_background waiter
  (kill -0 / marker, 115-min cap, re-arm). Never pgrep/pkill by name; never kill what you did not start. Build only with
  `./build.sh`. Scratch under `g14/`.
- No greedy pick in the search window; "do nothing" at every root; a budget may re-price, never make a line unfindable
  at unlimited budget; the shared cache keeps hit == miss; caches never change a decision.
- References commit-only; rebase only; commit locally, never push. 250K handoff (stop 250-350K, never above 400K).
  Commit trailer: `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
- Brief: fixes search-side only; never change mulligan/keep policy or play settings; never propose a cost exception;
  gate on units, report ms beside them; don't change unit pricing; breakpoint roadmap + bounced-land exemption LAST;
  NOWIN_LINE must end ON by default if validated (no flag that leaves the duplicate search in place by default).
