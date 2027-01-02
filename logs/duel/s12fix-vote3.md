# s12fix-vote3: set 11 FIX-QUEUE #37 (vote bound vs later steps) and #38 (land drawn by a cycle not played)

Branch `wip/s12fix-vote3`, from `wip/ctl-int13kf` (6fa7ac7463). Inference only: no build, no replay (neither item needed
one). Syntax check of the three touched translation units through the small-job lane (1 slot).

| item | flag | default | kind |
|---|---|---|---|
| #37 dropping / unexecutable leader | `MTG_NCK_BOUND_CLEAN_LEAD` (existing, s12fix-cyc #19; now also covers `m_unexec_keys`) | ON | sound ordering fix |
| #37 idle-yield rival cut by the bound | `MTG_NCK_BOUND_YIELD_READMIT` (new) | ON | sound fix (re-admission, nothing removed) |
| #37 bound under a non-(wins, sum) first key | `MTG_NCK_BOUND_LEVER_GUARD` (new) | ON | sound; inert at defaults (both levers OFF) |
| #38 seed re-solve lost under nc_redraw | `MTG_NC_SEED_RESOLVE_KEEP` (new) | ON | completeness fix (a land drop must stay findable) |

## #37. The sound bound cuts against a leader that a later step removes (AB__vADK__Cyclone__MBurn__00 r4 seq 51)

**Evidence.** Cyclone on one land, Island / Island / Mountain in hand, 16 worlds (vADK). Vote: cand 3 {Island + Seething
Song + Ponder} 14/16 leads; cands 1, 2, 5, 6 (the land plans, 9-11/16) are "dropped by the sound bound"; DroppingFilter
then removes 0 and 3 (Song declared on two lands); `<pass>` (6/16) is the only survivor and is PLAYED
(`dropped=6 bound=6 pick=4`). No land, an Island discarded at cleanup.

**Mechanism.** AIEngine.cpp `score` (the `decide` lambda, ~6855): `nck::CannotBeat(lead, ...)` drops a candidate whose
best case is strictly worse than the leader on (1) worlds won, (2) summed win turn. The aggregate (~7790) then applies
DroppingFilter, which can remove the leader. Bounded candidates never reach the aggregate.

**This exact shape is already fixed in the base.** The set 11 A/B ran int13j (d84df32520), which has no
`BoundCleanLeadOn` (grep: 0 hits). int13k-f carries s12fix-cyc #19 (1d7cf91885, `MTG_NCK_BOUND_CLEAN_LEAD`, DEFAULT ON):
a candidate whose known line drops a declared cast is not `LeadEligible`, neither as the bound's first-scored leader
(`BoundLeader`) nor through `offer_lead`, and the re-score's pick uses `KeepClean`. #19 (S10r__Cyclone__EE__00 seq 19) and
#37 are the same defect. It also covers the adaptive-futures path seen here (K 8 -> 16): `bounded` is reset and
`score(0)` re-runs with the same `lead_ok`. So the seq-51 repro should already play a land on the int13k-f binary.

**Audit of every other filter / cut ordering in the vote** (what can remove the leader, or play a candidate worse than
it on (1)(2), after the bound):

| later step | can it defeat the bound? | action |
|---|---|---|
| absent on a world (aggregate) | no: a leader must be `complete` (playable, scored on every world) | none |
| no line (aggregate) | no: `complete` requires `line_k < K`, and `take_line` stores only a line whose root is the candidate | none |
| `m_unexec_keys` (drop re-solve exclusions) | in principle (the leader is not checked); in practice such a candidate is absent (the root filter excludes it) | added to `lead_ok` under `MTG_NCK_BOUND_CLEAN_LEAD` (belt and braces, no normal-case change) |
| DroppingFilter | yes, fixed by #19 | none (base) |
| **idle yield** (`IdleRival`, `MTG_NCK_IDLE_YIELDS` ON) | **yes**: a picked idle pass / land-only plan yields to a rival with EQUAL worlds won whatever its summed turn, and the land-first key ranks a drop-maker above a better-summed rival. A candidate cut on the summed key ALONE can be that rival, e.g. `land=Mountain + Curator` cut against the land-only `land=Mountain`, which is the yield's own extension (`MTG_NCK_IDLE_LANDONLY`) | **fixed: `MTG_NCK_BOUND_YIELD_READMIT`** |
| `MTG_NCK_ALIVE_LAMBDA` (OFF) | yes: first key wins + lambda x alive | **fixed: `MTG_NCK_BOUND_LEVER_GUARD`** (only the absent cut under it) |
| `MTG_NCK_LIFE_TWIN_POOL` (OFF) | yes: a cheaper twin takes its pricier twin's values, so a cut cheaper twin of the leader would tie it and win the cost key | **fixed: same guard** |
| exact-tie keys (land, cost, DR, future damage, own life) | no: the bound keeps exact (1)(2) ties (`BetterOnWinTurns`) | none |
| cycler conservation (OFF) | handled: hold twins are exempt from the bound (`cyc_twin`) | none |
| `MTG_NCK_RESCORE_NW` (ON) | a different shape: it re-prices kept candidates' deciding no-win cells at a larger budget (only improving them); a bound-cut candidate's known no-wins are never re-priced. Not a filter; the bound is exact for the values at the vote's budget | **not changed** (noted for the parent; a fix would mean re-pricing every cut candidate's no-win cells) |

**Fix: the idle-yield re-admission** (AIEngine.cpp, right after the re-scores, before the N3 check and the aggregate).
- At every cut, `decide` records whether it was on the summed key alone (`nck::SumOnlyCut`: the best case ties the leader on
  worlds won) and the leader's worlds won (`bsum`, `bwins`; reset with `bounded` on an adaptive step).
- After all scoring, the set the aggregate will keep is computed with the aggregate's own tests (playable and scored on
  every world, unbounded, a line or pass / proposal line, not an unexec key, `KeepClean` for the dropping filter). If a
  kept candidate that can LEAD the yield (the pass, or a land-only plan under `MTG_NCK_IDLE_LANDONLY`) has the TOP
  worlds-won count (`nck::IdleLeadAtTop`), every sum-only-cut candidate whose leader had that count and that may be a
  rival (`nck::YieldReadmitSet`: not the pass; in a first main with a searched main 2 only land-only plans, the yield's
  `excl`) is un-bounded, its remaining cells are scored (sequential `eval`, or one lane cell at a time under parworlds,
  as the FcastAfford lead does), and it joins the aggregate like any candidate.
- Sound and cheap: re-admission adds candidates, removes none. A re-admitted candidate cannot become Pick's choice (its
  cut-time leader stays in the aggregate and beats it on (1)(2); re-scores only improve the leader); it can only be the
  yield's rival, which it was denied. It costs cells only when an idle candidate ties the top AND such a cut happened.
  Under a wins-key cut nothing changes (its worlds won < leader's <= top, so it can never tie the pick).
- Alternative rejected: forbidding sum-only cuts whenever the yield is on. Sound too, but it gives up the bound's summed-
  key cuts in every vote (main 2 and one-main decks entirely), against the USER's speed target.
- Known approximation: a re-admitted candidate is not re-scored at the larger budget (`MTG_NCK_RESCORE_NW`), as it never
  was while cut. No survival (`surv`) is needed: DR measures only candidates tied with the best on (1)(2), which a
  re-admitted candidate never is.
- Trace: `[nc-k]   bound readmit cand N {key}: ...` (under `MTG_NCK_TRACE` / the fd trace). The `[nc-k]` summary line is
  unchanged (`bound=` still counts cuts made).

**"Do nothing more"**: untouched (the pass is never cut, and is never re-admitted since it is never bounded).

**Unit test** (`test/unit/test_s12fix_vote3.cpp`, registered in CMakeLists.txt):
- seq 51 with its 16-world values: every candidate eligible -> the pass is played (the defect, cut vector
  {0,1,2,5,6}); with `LeadEligible` -> `{Island + Curator}` (11/16) is played.
- the yield shape: land-only pick + its extension cut sum-only -> `SumOnlyCut`, `IdleLeadAtTop`, `YieldReadmitSet` = {2},
  and `IdleRival` then yields to it while `Pick` still plays the leader; negatives (no idle at the top, a wins cut, a
  leader below the top, a first-main non-land-only plan, already unbounded).
- `BoundValueCutsAllowed` (the lever guard).

**Repro** (parent's combined build; also runnable on the existing `mtg-int13kf`, which already has #19):
```
bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots 1 --cap-gb 6 -- env -C <tree> env MTG_PGO=0 MTG_NCK_TRACE=1 \
  <binary> --batch /workspaces/MagicDeckTester/build/scratch/s12fix-vote3/m37.json --threads 1 \
  --cards-json /workspaces/MagicDeckTester/build/scratch/duel/set11/cards.json \
  --game-log-dir <dir> --game-trace-dir <dir>
```
(`m37.json` = AB__vADK__Cyclone__MBurn__00 from set11 `manifest.full.json`, flags `MTG_NCK_ADAPT_K`, `"stop_after_round": 4`
in its `duel` object.) Expected at r4 (the old seq 51): Cyclone's T4 vote plays a land (a clean land plan, e.g.
`{Island + Curator}` / `{Mountain + Curator}`), not `<pass>`, and no Island is discarded at cleanup. `[nc-k]` T4 line: `pick`
!= the pass. `MTG_NCK_BOUND_CLEAN_LEAD=0` restores the pass. The game diverges earlier only if int13k-f's other changes
move rounds 1-3; if so, judge the T4 vote on whatever board it reaches (a dropping leader must not leave the pass alone).
For the yield re-admission, grep a smoke/tier stderr for `bound readmit` (with `MTG_NCK_TRACE=1`).

## #38. A land drawn by a cycle is not played (AB__CH__Cyclone__MBurn__00 r2 seq 21-26)

**Evidence.** Cyclone on one land (Xander's Lounge), no land in hand. Vote 1 (3 candidates): Ponder. Ponder looks at
{Seething Song, Mountain, Island}, keeps that order, draws the Song. Breakpoint re-search (vote 2, 2 candidates): cycle
Street Wraith. The cycle draws the Mountain. Then NOTHING: batch.err has exactly two `[nc-k]` T2 lines for Cyclone (20401,
20473) and no third, no `[exec-bp-noprog]`; the duel record goes straight to the cleanup discard (Ponder, 8 cards).

**Mechanism (settled by inference; no replay needed).**
1. The cycle is the plan's searched CYCLE SEED, realised at end of main by `UseSurplusLandAbilities(..., eom_seed)`
   (AIEngine.cpp ~14338). For a `CyclesAreSearched` provider (Cyclone) it stops after the seed and returns true; TakeTurn
   then sets `m_seed_resolve` (E7: "what to do with the drawn card is a new decision ... That decision is the re-solve")
   and returns true.
2. GameEngine::MainPhase (GameEngine.cpp ~1864 and the loop ~1920): on a non-clairvoyant side (`nc_redraw`), the pass's
   return is OVERWRITTEN by `nc_unknown_draws > 0`, and then only the window, drop and breakpoint requests are re-asserted.
   The seed request is not.
3. The Mountain was KNOWN when vote 2 decided (Ponder had shown it; `MTG_NC_REDRAW_SEEN` marks the library at every
   decision), so the cycle made zero unknown draws -> `may_draw_spells = false` -> the loop never re-enters -> the phase
   ends with the land drop unused. The drop re-solve's own comment records the identical loss for that request ("under
   nc_redraw the pass's return value above was overwritten by the unknown-draw count, which is how the request used to be
   lost"); the seed re-solve was simply missed. (Had the cycled card been unknown, the draw count would have re-entered.)

**Fix.** `execdrop::PhaseReentryWanted` (ExecDropResolve.h, pure): the whole post-pass decision -- nc draw-count override,
then window / drop / breakpoint re-assert, then the SEED re-solve (`MTG_NC_SEED_RESOLVE_KEEP`, DEFAULT ON) -- used at both
MainPhase sites (the old window/drop/bp `if`s after it are now redundant, kept for their notes). The loop bound for seed
passes (`seed_reentries` = library + 1) and the idea-mburn R1 backstop (a seed request is an "other" request, never a
repeat) already exist. The re-entered pass is a normal phase search on the post-cycle board: the land drop is open and
searched, and "do nothing more" is offered (IdlePassOwed). No greedy: it only restores a search that was skipped.

**Unit test** (`test_s12fix_vote3.cpp`): the #38 inputs (nc_redraw, TakeTurn true, zero unknown draws, seed requested)
re-enter with the flag and not without; turn over -> no; the window / drop / bp / unknown-draw / non-nc behaviour is
unchanged.

**Repro** (parent's build): as above with `m38.json` (AB__CH__Cyclone__MBurn__00, `"stop_after_round": 2`). Expected in r2:
after the Street Wraith cycle draws the Mountain, a THIRD Cyclone T2 `[nc-k]` vote appears, and it plays the Mountain
(or, if the search prefers otherwise, at least offers it: the vote's candidates include a `land=Mountain` plan). No
8-card cleanup discard of Ponder. `MTG_NC_SEED_RESOLVE_KEEP=0` restores the two-vote turn. Same caveat on earlier drift.

## Notes for the parent / USER
- No USER question: both fixes are sound / completeness fixes, default ON by the standing rules.
- Finding (not a question): `MTG_NCK_RESCORE_NW` re-prices only kept candidates, so the bound can cut a candidate whose
  known no-win cell a re-score would have turned into a win. It is a budget re-pricing rather than a filter; left as is.
- Both fixes change budgeted play: validate as a play change (unit + smoke + the two repros) and accept GT.

## Files
- `src/ai/NcK.h`: `BoundYieldReadmitOn`, `BoundLeverGuardOn`, `BoundValueCutsAllowed`, `SumOnlyCut`, `IdleLeadAtTop`,
  `YieldReadmitSet`.
- `src/ai/AIEngine.cpp`: `bsum` / `bwins` / `n_readmit`; `lead_ok` unexec check; `value_cuts_ok` in `decide`; the
  re-admission block.
- `src/ai/ExecDropResolve.h`: `NcSeedResolveKeepOn`, `ReentryAfterPass`, `PhaseReentryWanted` (+ `core/EnvFlags.h` include).
- `src/core/GameEngine.cpp`: both post-pass sites use `PhaseReentryWanted`.
- `test/unit/test_s12fix_vote3.cpp`, `CMakeLists.txt`.
- `logs/duel/s12fix-vote3-syntax.sh` (the lane syntax check).
