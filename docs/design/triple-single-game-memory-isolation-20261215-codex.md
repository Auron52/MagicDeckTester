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
