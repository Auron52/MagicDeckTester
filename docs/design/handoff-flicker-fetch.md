# Flicker fetch ranking (USER) -- handoff (2026-12-21 ~22:45 UTC)

## Codex takeover note (2026-12-22)

The running A/B uses immutable `mtg.u1` and measures the original colour-slots-before-shock ranking. The USER's later ruling in `handoff-flicker-2026-12-21.md` says castability first, shocks second, next G/W/U colour third. Codex changed the source comparator to `tier, pip gain, shock, slots, name`, updated its comment, and added a conflicting shock-versus-U1 unit fixture in `test/unit/test_flicker_fetch_rank.cpp`. These edits are **unbuilt and untested** while the immutable A/B runs. After it finishes, use its results as diagnosis of the old ranking; build and measure the corrected ranking before adoption. The main Flicker owner tracks this in the main handoff.
`MTG_BUILD_JOBS=1 ./build.sh release -- --target mtg-test` was launched from this worktree as PID `3228078` (exec session `44314`, yielded completion waiter cell `88` verified running). It uses one build job beside the six-thread immutable fetch A/B and the one-job perf 16 build. Check its rc, then run the fetch unit cases and routing pin.

Codex continuation: the first unit build was intentionally interrupted with SIGINT at `[35/417]` to free a slot for the situational blink build; completed objects remain. It exited 130, so it was not a code failure. The same command was resumed at one job as exec session `18526`, completion waiter cell `237`, after the perf16 scenario suite freed a slot. The immutable A/B PID `3187940` remained active (19/44 jobs at ~01:42 UTC). Check the new session's rc, then run the tests; after the A/B finishes, measure the corrected ranking.

Worktree /workspaces/MagicDeckTester2/.claude/worktrees/flicker-panh, branch flicker-fetch. LOCAL ONLY, never push.
Do not touch .claude/worktrees/flicker (another agent). Sequencer state here is stale: cherry-pick ONE commit at a time.

## Done
- cdf51c9f8 (WIP, on 12d73f207): FlickerProvider : DeckProvider + the USER's fetch ranking.
  * src/ai/DecisionProviders.cpp: block "THE FLICKER FETCH RANKING" (ReadFlickerFetchCtx, FlickerFetchKeyOf,
    FlickerFetchOrder, FlickerFetchNeedForTest) + FlickerProvider fetch hooks (FetchCandidates ordered; FetchSearchCandidates
    top-1; LandSearchFetchPickOrder/Width via OrderFetchPicksByProvider / FetchPicksWidthByProvider; memo key declined;
    FetchLineRankEnabled false). The full definition (need N1/N2/N3, keys 1-5) is the code comment -- copy it into the ledger.
  * Need this turn: M = mana our untapped permanents make now (lands, rocks, untapped dork that can tap, Karoo amount,
    floating); NEEDED iff (N1) a hand subset of nonland MVs sums to exactly M+1, (N2) a card with MV<=M is colour-blocked
    but payable with one more G/W/U source, or (N3) a card that is NOT hold_cast_audited (can draw: walls, Channeler) has MV<=M+1.
  * Order: (1) not needed -> tapped G/W/U land (Spara's HQ) first; needed -> untapped first; (2) needed -> pip gain
    (ReadFetchPipState); (3) colour slots G1 W1 U1 G2 W2 U2 lexicographic, sources = battlefield lands + non-fetch hand
    lands (fetches in hand and Birds not counted); (4) shock; (5) name.
    INTERPRETATION TO SURFACE: colour slot before shock (a basic beats a shock only when it fills an earlier G/W/U slot
    no remaining shock can, e.g. TGs gone and W1 open: Plains over Breeding Pool).
  * Deleted: FlickerDeckBaseProvider, MTG_FLICKER_AL_FETCH/_DISCARD/_ATTACK/_SPLIT, MTG_FLICKER_FETCH_UNTAPPED.
  * TEMPORARY A/B levers (delete after the A/B): MTG_FLICKER_AL_BASE now DEFAULT OFF (=1 -> FlickerAlBaseProvider :
    AntiLifegainProvider + hold fold = the old default); MTG_FLICKER_FETCH_RANK DEFAULT ON (=0 -> DeckProvider fetch
    hooks; + MTG_FETCH_RANK_PIPS=1 = arm G). heurarm slots updated in src/ai/HeuristicArm.h.
  * test/unit/test_flicker_fetch_rank.cpp added to CMakeLists (NOT yet built or run).
- Release build of cdf51c9f8 OK; snapshot build/scratch/flicker/fetch/mtg.u1.

## Running
- A/B batch launched ~22:44 UTC, 2 threads (CHAIN1_DONE absent at launch), PID 3186914 (setsid; mtg.u1 --batch).
  Script build/scratch/flicker/fetch/run.sh, manifest ab.json (44 jobs, 2,880 games), out/err in
  build/scratch/flicker/fetch/ab/{out,err,time,rc}, DONE marker build/scratch/flicker/fetch/ab/DONE.
  Env: MTG_PGO=0 MTG_RSS_CAP_GB=12 MTG_FD_ORACLE=1 MTG_ENDSTEP_BLINK_STATS=2 MTG_DUMP_WINS=1.
  Arms: AL {MTG_FLICKER_AL_BASE:1}, G {MTG_FLICKER_FETCH_RANK:0, MTG_FETCH_RANK_PIPS:1}, U {}, UF {MTG_FLICKER_HOLD_FETCH_FOLD:1}.
  Shapes (all 4 arms): d5b40 s9001 x40; d5b20 s2002/s3003 x60; d3b10 s2002/s3003 x60; held-out d5b20 + d3b10 s7007/s8008 x60.
  Plus U and UF only: d5b20 s11011/12012/13013/14014 x100 (the hold-fetch-fold play-settings test, ruling below).
  Rough projection: ~114K core-s -> ~16 h at 2 threads. [play] lines print provider=Flicker for every arm (parse-time
  print ignores the job arm; the old G arm printed the same) -- the AL identity check below is the real test.
  Waiter: `while kill -0 3186914 2>/dev/null; do sleep 60; done` or the DONE marker (never pgrep -f).
- Analysis: python3 build/scratch/flicker/fetch/ana.py build/scratch/flicker/fetch/ab  (every arm vs AL, vs G, UF vs U;
  per-game slower lists; seed = base + gi, game_index = gi for single-game replays).

## AL-arm identity references (other agent's perf15 ab1, binary mtg.c1 = perf 15 default, ENDSTEP_CERT on)
d5b20 s2002 a603154c8c96b3e2 / 23,450,662; s3003 505b0a9f9f1113e4 / 14,155,418; s7007 9dda0b682c0696bc / 21,095,132;
s8008 d6b7ccbe21ff816a / 22,415,829; d3b10 s2002 7b48caa0a740062d / 11,001,372; s3003 ce377861d82be3d2 / 7,621,033;
s7007 99627d645391a71e / 10,788,365; s8008 25aacdc0b0b8b6c4 / 11,489,661. AL rows should match (assumes mtg.c1 src ==
5f9746b83 src; MTG_FREE_TURN_REACH_AUDIT there assumed print-only). A mismatch -> investigate before reading the A/B.

## Remaining, in order
1. While the batch runs (once CHAIN1_DONE exists: /workspaces/MagicDeckTester2/build/wt/flicker/scratch/flicker/perf15/CHAIN1_DONE,
   you may use 2 MORE threads, never more than 4 total): build mtg-test
   (`MTG_BUILD_JOBS=2 ./build.sh release -- --target mtg-test`; full rebuild, headers changed) and run
   `build/Release/mtg-test -tc="*flicker fetch*"` + the routing pin (test_pirates_provider "Flicker"); fix the tests if a
   fixture is wrong (the expectations were reasoned, not yet run). Then scenarios: `MTG_PGO=0 bash test/scenarios.sh`
   (expect 843/843 or explain; check its thread count fits the cap). NOTE: building mtg-test rebuilds build/Release/mtg-test
   only; the batch uses the mtg.u1 snapshot so it is safe.
2. When the batch is DONE: ana.py. Report per arm avg turns, faster/slower lists vs AL and vs G, units ratio; census
   (searched-frame 0, overflow 0, 0 [fd-diverge]); UF vs U on all shapes and separately on the 400 play-settings games.
3. Replay EVERY slower game of U (vs AL and vs G) and every slower UF game (vs U, play-settings seeds) at --depth 8
   --budget-ms 0, one pooled batch (manifest jobs: games 1, seed base+gi, game_index gi, flags of the arm), at most the
   thread cap, MTG_RSS_CAP_GB 12 for the batch. Compare with the baseline arm's turn (replay the baseline game at d8 b0
   too where it is not already known).
4. If U measures worse than G or AL: root-cause the games it loses (which key moved the pick), propose an amended
   ranking and measure it -- never silently fall back (USER rule).
5. Hold-fetch fold: if UF net <= 0 on the 400 play-settings games AND every slower UF game recovers at d8 b0 -> make
   MTG_FLICKER_HOLD_FETCH_FOLD default ON (EnvOn(..., true) in DecisionProviders.cpp FlickerHoldLandFoldArmed + the
   HeuristicArm.h comment), rebuild, scenarios, commit.
6. After the A/B: delete FlickerAlBaseProvider + MTG_FLICKER_AL_BASE and MTG_FLICKER_FETCH_RANK (heurarm slots, kNames,
   routing in DecisionProviders.cpp DetectDecisionProvider, the FlickerAlBase fold methods, the test case that flips
   FLICKER_FETCH_RANK) once U is the adopted default; rebuild; scenarios; commit.
7. Ledger: section "Flicker fetch ranking (USER)" in docs/design/analysis-Flicker.md (definition copied from the code
   comment, numbers, slower-game table with d8 b0 results, the colour-slot-before-shock interpretation, open USER
   decisions). Commit. Final report: numbers first, then USER decisions left.

## USER rulings (verbatim)
- "1. I assume that yes we do want the generic base and with its own fetch ranking. The ranking shouldn't be too difficult as you can just prioritize fetching shocks (or Spara's Headquarters if no mana is needed this turn) and getting the first Green White Blue in that priority order and then the second green white blue. Naturally what you fetch should depend on need for this turn and lands you have in hand."
- "So essentially our goal here is to make these decisions close to as easy for the search as they are for the human."
- "Search cuts cut the cost of mulligan trials so I reject that premise." (never change mulligan/keep policy)
- "Why do we want Azorius Chancery to bounce a land? That is a drawback in this deck."
- If the USER's rule measures worse than an alternative, root-cause it and propose an amendment; never silently fall back.
- Hold-fetch fold: "3. That seems to make sense to adopt then. It's unfortunate it had one slower game, though, but its only at depth 3 which is less crucial and there are likely some clairvoyance lines causing issues. Possibly we should do a larger test at play settings first."
  Coordinator's instruction with it: arms U and U + MTG_FLICKER_HOLD_FETCH_FOLD=1 at d5 b20 on fresh held-out seeds
  11011, 12012, 13013, 14014 x 100 games each (in the same pooled batch -- done); report net turns, faster/slower lists,
  units; replay every slower game at --depth 8 --budget-ms 0; if net <= 0 and all slower games recover, make the fold
  default ON (commit, scenarios).

## Resource rules from the brief
- Until CHAIN1_DONE exists: AT MOST 2 threads total (the batch uses them now). After: at most 4. Never more.
- MTG_RSS_CAP_GB 12 batch / 4 single game; free -g first; one big batch at a time; no `timeout`; build only with ./build.sh.
- Scratch on the build volume: build/scratch/flicker/fetch/.

## Measurements so far
None (batch just launched).
