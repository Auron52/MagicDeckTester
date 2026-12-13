# Creature Giving Orchard slowdown: handoff 9 (Claude agent #9, 2026-12-13 ~20:45 UTC)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/cg-orchard-claude`, branch `wip/cg-orchard-claude`.
Scratch S=`/workspaces/MagicDeckTester/build/scratch/claude-cg-orchard`. Run everything from the worktree.

## USER rulings, complete and VERBATIM
Unchanged from logs/cg-orchard/handoff8.md ("USER rulings, complete and VERBATIM" and "USER rulings 2026-12-13 relayed
by the coordinator", plus the coordinator rules and the parent brief). Read them there; every one still applies.
Parent brief for agent #9 (2026-12-13), the goals in order: (1) find which later check treats twin Orchards
asymmetrically, fix it or prove it a genuine difference, retry the search-route twin fold, re-VERIFY to unmatched=0
before it may default ON; (2) root-cause gi12 s30001 b0 (abandons T1 at 2M units, MAIN 703K/448K; 54% duplicate
candidates vs MAIN 7%), collapse soundly with VERIFY + unit test + census; (3) the USER's central test is no extra
branches vs MAIN; (4) then the 17 residual games, each must recover at d8 b0 or be proven a justified loss.
Hard rules: never accept GT; never push phase-1-2-deck-analyzer or use push_queue.py (push wip/cg-orchard-claude only);
never touch PRIMARY's branch/files, Codex PID 2688203, Coin launchers 2760531 2761584 2775190 2805337; no timeouts;
PID/marker waiters only; MTG_RSS_CAP_GB <= 20; rebase only; never json.dumps cards.json; sound folds default ON,
lossy default OFF and USER-owned; rebuild mtg-test before trusting unit results; big runs under
build/scratch/claude_box.lock, small work via scripts/box_lane.sh --slots <=2; 250K handoff.

## Commit of this handoff (WIP, NOT validated)
Source changes (all in src/ai/TurnSolver.cpp + new src/ai/OrchardTwinDiffFields.inc + test/unit/test_rfx_pipeline.cpp):
1. `SelectedOrchardTwinNonCanonical` re-added (the CGF12 check: canonical-prefix rule for twin Orchard taps in the
   search enumeration's selected-prefix block, label `selected-orchard-twin`). It is LIVE in this commit, i.e. the
   twin fold now folds the selected route too. IT STILL FAILS VERIFY (gi5 unmatched=108, residual 17 unmatched=3508,
   identical to CGF12) -- so before anything ships either fix the asymmetry below or remove/gate this check again.
2. VERIFY diagnostics: `MTG_ORCHARD_TWIN_VERIFY_TRACE=<n>`: for the first n unmatched plans, re-enumerate folded and
   unfolded with every Orchard-tap subset's gate printed (`[chain] ... Forbidden Orchard#<id>/t<tagged>o<ord>`), and
   print `[orchard-twin-diff] FOLDED/UNFOLDED` boards of the folded twin-renamed counterpart plus
   `[orchard-twin-diff] FIELDS <GameState fields that differ> | bf[i]<perm>:<Permanent fields that differ>`
   (X-macro field lists generated into OrchardTwinDiffFields.inc by a python regex over GameState.h / Permanent.h /
   TurnSolver.h Action; regenerate if those structs change, or delete the .inc with the diagnostic).
3. VERIFY Canon now also renames `created_by_number` (token provenance) through the twin map. This did NOT move
   unmatched (still 108), so it is not the (only) cause.
4. `MTG_ORCHARD_ROUTE_NEAR` now names the Action fields that differ ("other:<card>(<fields>)").
5. `MTG_DUP_DIFF_EX=<n>`: first n example pairs per MTG_DUP_DIFF class (plans with ids, [sel]/[walk] route, bp).
6. Unit tests: "CG Orchard: twin Orchards fold to the oldest copy in both routes; non-twins keep both" now asserts the
   selected route too, and the capacity test asserts 23102 is never tapped. NOT YET RUN (mtg-test build was killed by
   an external SIGTERM at 20:25, rc=143; relaunched, see below).

## Findings
### Goal 1: twin asymmetry (not solved yet)
- Trace of the first unmatched menu (gi5 b0, T4 pre-combat, twins 24/25, Orchard 26 not a twin): the SELECTED route is
  symmetric: folded offers {Crop Rotation, [Soul Warden], [Sylvan Scrying], tap#24} exactly as unfolded offers them for
  #24 and #25 (both two-tap subsets refused by selected-prefix-cap in both). So no downstream GATE is asymmetric.
- The unmatched plan is the APPLIED BOARD: {Soul Warden, Sylvan Scrying, Crop Rotation, tap#25} does not reach (up to
  the twin rename) the board of {..., tap#24}. The printed boards (names, ids, tapped, controller, life, pool) are
  IDENTICAL, so the difference is a field the print does not show. created_by_number (Spirit provenance) was the
  first suspect and is now canonicalised: no change. NEXT: read `[orchard-twin-diff] FIELDS` from the running v15
  verify (S/g/ver15g5/err) -- it names the GameState / Permanent fields that differ. Candidates: a per-turn id list
  in tap order (e.g. sources tapped/spent this turn), Crop Rotation's sacrificed land (SacLandPayVictim ties broken
  by battlefield order), payer battlefield-order tie-breaks. If the field is never read for an Orchard (pure
  bookkeeping), canonicalise it in Canon (instrument fix) and document why; if it is read, the twins are genuinely
  different on that board and OrchardsInterchangeable must decline there.
### Goal 2: gi12 duplicates (root-caused, fix not written)
MTG_DUP_DIFF on gi12 d3 T1 (CGF11; S/g/dd12/CGF11.err, examples S/g/dd13/err): 206,485 duplicates (MAIN 16,318):
- ORDER 81,247 + PL[bp] ORDER 23,931 + tutor 1,041 (~106K, 51%): `[sel] {Suture Priest, Tutor, tap#24}` vs
  `[walk] {tap#24; Suture Priest; Tutor}`. The cross-route dedup (`duplicate_of_ordinary`, EnumeratePlansCore) misses
  them: MTG_ORCHARD_ROUTE_NEAR on gi12 (S/g/near13/err) shows 400/400 near-misses are `same_state=1
  diff=other:Forbidden Orchard;` -- the selected route's tap Action and the walk's prefix tap differ in a field other
  than eval/cost/tags. near15 (running) names that field. FIX: normalise that field in `clear_tags`/`taps_first`
  if no applier reads it (then ROUTE_DEDUP_VERIFY must show 0 STATE MISMATCH), or fall back to an applied-state
  comparison on a RouteKey hit. Expected: about half of gi12's duplicate candidates gone.
- A+{tap Orchard} B+{} ~70K (56,037 + 5,823 + 5,352 + 2,035 + ...): `[sel] {Suture Priest, tap#24}` == `[sel] {Suture
  Priest}`: the payer taps the Orchard to pay Priest (Spirit enters while Priest is on the stack), the same state as
  the explicit pre-tap. Not yet designed; candidates: drop the explicit-tap plan when every selected cast is paid
  from the tap's float and the payer would take that Orchard anyway (needs proof), or the existing MTG_CAND_DEDUP
  (post-apply state dedup, default OFF, an older measured decision -- do not flip without the USER).
- COPY[Forbidden Orchard] 11,174 + 286: the selected-route twin duplicates goal 1 removes.
- SAMEACTS ~18K: the same as MAIN's (bp/tutor plan-level variants).

## Running jobs (launched from agent #9's shell; they may die when it stops)
- `bash S/tools/v15.sh` (PID 3754925): waits for build14t (done, rc=143), then lane `./build.sh` -> S/arms/CGF15,
  then VERIFY gi5 with trace (S/g/ver15g5/err) and ROUTE_NEAR gi12 d3 (S/g/near15/err). Status: S/g/v15.STATUS
  (DONE line at the end). Relaunch if dead: `rm -f S/g/v15.STATUS; echo "x build rc=0" >> S/build14t.log; bash S/tools/v15.sh`
  (the script waits for "build rc=" in S/build14t.log).
- mtg-test build + unit suite (background shell, waits for "built" in v15.STATUS): writes S/build15t.log ("build rc=")
  and S/unit15.log ("EXIT n"). Relaunch: `cd <worktree>; bash scripts/box_lane.sh --slots 2 --cap-gb 5 -- ./build.sh release -- --target mtg-test > S/build15t.log 2>&1; cp build/Release/mtg-test S/mtg-test-cgf15; bash scripts/box_lane.sh --slots 1 --cap-gb 6 -- S/mtg-test-cgf15 --no-colors > S/unit15.log 2>&1`
  Never run two builds in the same build dir at once (wait for v15's build first).
- Note: the lane was saturated all session (a sibling's 4 h d8 b0 on 2 slots + other agents' builds); expect waits.

## Remaining, in order
1. Read S/g/ver15g5/err `[orchard-twin-diff] FIELDS` -> fix the asymmetry (or decline the fold on such boards), re-run
   gi5 + residual VERIFY (S/tools/v14.sh pattern: gi5 = S/g/b0g5.json 1 thread; residual = S/g/ver11r/manifest.json
   2 threads) to unmatched=0. Until then the selected-route check must NOT ship default ON (remove or gate it).
2. Read S/g/near15/err -> the differing tap field -> normalise in the route dedup; MTG_ORCHARD_ROUTE_DEDUP_VERIFY=1
   must show 0 STATE MISMATCH; then census gi12 d3/d5 and gi5 (S/tools/cen.sh <out> <manifest> <arm>) vs MAIN.
3. Unit suite (S/unit15.log) must pass on the final source; then big11-style pooled batch for the step table.
4. Design the A+{tap} B+{} collapse; then the 17 residual games at d8 b0.
## Open USER questions (unchanged from handoff 8)
Holds MTG_ORCHARD_GREEDY_HOLD / MTG_CG_ORCHARD_HOLD_EVAL; greedy levers A/B/C/H; Varchild acceptance standard; extra
branching vs MAIN still x1.35-1.85 units and gi12 still abandons at b0.
