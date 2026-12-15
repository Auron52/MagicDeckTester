# Triple single-game memory isolation audit

Read-only preparation, 2026-12-15. No engine launched, source changed, or
baseline/profile generated. Frozen candidate source is
`6b63bd916d387fd7efb42ac3a848d19021efab8b`.

R6's scoring seed is CLI analyzer seed 2215001 + scoring offset 3000000.
Consequently scoring gi54 uses seed 5215055; gi2 uses 5215003. A normal CLI
replay with the original game index is a different opponent setup: the analyzer
does not call PopulateOpponentSpawns, whereas the CLI does. Pattern zero is an
empty vector, so a possible isolation command uses `--game-index 0` with the
actual scoring seed, one game/thread, depth5/budget20/max8, and no logging or
forced mulligan. This is preparation, NOT a proven exact R6 replay or a command
authorized to overlap the current Donate scout/Coin verification.

## Source evidence

- AnalyzerEngine.cpp RunForRecords129–198 constructs AIEngine(profile, depth,
  timeout), applies DeckUsesSecondMain, and calls SetupGame(seed+gi, gi).
  ComputeCardScoresOnly315–345 passes an initially default profile to scoring;
  the NO_GATE threshold and card scores are assigned AFTER scoring returns.
  Triple has spells of MV<=2, so the high-curve curve-check exception is inert.
- GoldFishRunner.cpp Run1259–1284 uses the same AI construction and second-main
  setting, then SetupGame and PopulateOpponentSpawns. SetupGame's only use of
  game_index is the legacy placeholder-land pattern2965, whose insertion loop
  is empty with the standard opponent_plays_lands setup. Seed, rather than
  game_index, controls the real opponent deal and play/draw.
- PopulateOpponentSpawns1090–1114 assigns the static pattern pointer; patterns
  zero and one are empty. All direct reads of opponent_spawns were inventoried:
  FreeTurns.h125, GameEngine.cpp611, TurnSolver.cpp94848 are spawn loops;
  SpellEffects.h21865 is a provider-gated passive-burn prune; TurnSolver.cpp127806
  reports a diagnostic mismatch. The empty loops add no spawn.
- The passive-burn gate is false for Triple: DecisionProvider.h361 defaults it
  false; the only override is MidrangeBurnProvider (DecisionProviders.h2041,
  cpp75726). TripleTriadProvider470 derives through DeckProvider/GenericProvider
  without that override. Empty-vs-null cannot activate this prune for Triple.
- CLI main.cpp13797 default-constructs the profile when the autodetected file is
  absent, then attaches keep/eval/value sidecars if present. All must remain
  absent for this diagnosis; recheck at launch rather than silently loading a
  subsequently created artifact. Explicit depth/budget resolve at13945.
- With no logging or forced mulligan, the CLI does not repeat AssignCardNumbers
  after SetupGame. PROF_RESET_GAME is a no-op outside MTG_PROFILE builds
  (Profiler.h267); it is not a search setting.
- Existing MTG_PREP_CENSUS=4 reports preparation DFS/frontier/completed sizes,
  root board/hand, per-call RSS and large real/lazy plan composition. It needs
  no new source flag or build. It does NOT measure allocation ownership or
  prove that DFS scratch dominates retained tails.

## Remaining limits and next decision

A better native isolation candidate emerged during the audit: use analyzer
CLI seed2215055 so scoring gi0 is seed5215055 (original R6 gi54). Run one worker
for diagnosis. Both calls then use the actual RunForRecords path with a null
opponent_spawns pointer and initially default profile. Changing SetupGame's
game_index54 to0 only affects the unused legacy placeholder-land pattern under
the current setup: OpponentDeck.h170 sets opponent_plays_lands from the diverse
pool, which SetupGame2922–2925 enables for the standard opponent.

This is a TARGETED DIAGNOSTIC with a shifted seed, never a replacement baseline
recipe or an adoptable profile. The binary writes a profile at the end of the
whole analyzer (main.cpp1080–1094); it has no ordinary output-disable flag.
Therefore any future wrapper must use an exact-byte deck COPY under its
isolated diagnostic output directory (same filename), keep all real deck/profile
pins unchanged, and explicitly stop its owned session after the first slow-game
completion line for gi0. A predeclared wall/resource bound also stops a missing
or unmatched completion; no automatic retry or phase continuation. The expected
line is `Card-score slow game: gi=0 elapsed=...ms`; if the first game is under30s
that marker is absent and the diagnostic cannot claim first-game completion.
Any scratch profile is untrusted diagnostic output and cannot enter the real
deck tree. Record stop reason/returncode, exact image/deck/settings, per-case
census and memory observations. No native diagnostic wrapper is launched yet.

This avoids the CLI pointer substitution below but still does not reproduce
earlier games' retained worker state or R6's concurrent RSS. It is a way to
reach the same game setup first, not a whole-run memory reproduction.

GameState's defaulted equality (GameState.h2545) includes opponent_spawns.
BoardIdentity.h23 forwards to that equality; sixteen call sites compare stored,
copied, or simulated boards. A named-field grep alone does not establish that
substituting one stable pointer preserves every cache identity. Do not call the
CLI path exactly equivalent before completing that argument or obtaining a
native analyzer comparison.

More fundamentally, a fresh one-game process cannot reproduce the retained
worker capacities, memo contents, allocator state, or concurrent games of R6.
Even if game decisions match, its RSS is a LOCAL isolation measurement, not the
whole R6 peak. A low result cannot clear the baseline memory blocker. A high
result plus existing census could identify a specific phase worth fixing.

Preferred next diagnostic remains unlaunched: choose between this bounded local
isolation (once its behavior setup is closed) and the unchanged native analyzer
recipe with one worker and existing census. Any lower worker count is explicitly
for measured memory diagnosis. Run ALONE with exact image/input pins, captured
PID/start identity, completion waiter, separate status timers and a resource
guard. Do not edit the baseline recipe, reuse a partial profile, or apply the
separate unmeasured lifetime patch as though it were validated. Current order
is healthy Donate scout terminal review/archive, then Coin-only final gates;
this diagnosis is not a reason to delay those gates.

One specific question for the census is whether the expensive call is inside
the search window or beyond its horizon. TurnSolver::Solve70198 also invokes
MainPreparationPlans before selecting its best greedy tail, even though entry
requires a GreedyPermit. That identifies a possible cost location, NOT a defect
or permission to drop preparation choices. Inspect actual `ctx depth/narrow`
and plan counts first; any later provider policy needs its own quality evidence,
and positive-depth legal alternatives remain searched.

## Viewer profile gate checked separately

The CLI's default-profile capability is not the current viewer's readiness
contract. server.js resolveDeck accepts a missing profile, but tierFrom labels
it unplayable; index.html fillVersions/init disable such selections. The
analyze-deck Stage4 workflow requires a measured baseline and the onboarding
hardening document requires correct autonomous play before user review. No
synthetic profile or blanket no-profile viewer enablement was introduced by
this audit. Triple's baseline/tractability and PRIMARY HTTP gates remain owed.


## How to interpret the existing census

Read-only lifetime check at17:06 UTC, same frozen source. MainPreparationPlans
creates its CensusFlush after pending/visited and both memo containers, but
before deferred. C++ reverse destruction order therefore destroys deferred and
its remaining ScriptLink references BEFORE CensusFlush reports CALL rss_mb;
pending, visited and both memos are still alive at that report. Returned plans
and their shared materialised scripts also remain alive (the returned value is
constructed before local destruction). The RSS sample is neither an emission
peak nor a clean post-scratch sample. An RSS drop can also be hidden by the
allocator retaining freed pages. PROGRESS shows frontier/memo counts, not their
allocation sizes or a per-line RSS reading. CALL rss_mb itself reads process-wide
/proc/self/statm, and appears only at census level>=3 with children>200. Other
workers can contribute to that number; it cannot attribute bytes to this call.

Script links retain their ancestors through shared_ptr. Each emitted endpoint
materialises one UpkeepResponseScript, shared by its real tails and lazy
prototypes; this avoids one full script copy per tail but not the base plan
list or the separate scripts for other endpoints. Deferred survivors also
retain their prefix chains until function exit. The proposed lifetime patch
releases five DFS containers before emission; it does not release deferred
chains, output plans, lazy data, or allocator pages. No observed bound on those
remaining allocations follows from the patch.

At the future diagnostic review, correlate the external process/session peak,
CALL/PROGRESS context (depth/narrow and budget), base_calls/tails/endpoints, and
BIGLIST real/lazy/script counts. A large frontier supports a scratch-memory
lead; large emitted lists support an output-memory lead. Neither count alone
proves allocation ownership. A low fresh-worker peak does not reproduce the
original concurrent/retained R6 peak. Missing completion or a resource/wall stop
remains incomplete diagnostic evidence. Do not infer a patch PASS, permission to
drop legal preparation choices, or a replacement baseline from any one of these
signals. No source change or engine run was performed for this check.
