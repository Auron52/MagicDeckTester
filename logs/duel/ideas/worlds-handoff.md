# idea-worlds handoff (2027-01-02)

Branch `wip/idea-worlds` (worktree `.claude/worktrees/idea-worlds`, base `wip/ctl-int13ke` 9e201dfc89).
Done commit: 255d8804c1 (code + doc + tools), plus this handoff commit. Pushed.

## Done
- Design doc: `docs/design/duel-idea-worlds.md` (ranking, mechanisms, numbers, validation, risks, 3 USER questions).
- B (code, DEFAULT OFF): `src/ai/NcK.h` nck::RivalPosterior / HasContenderPaired / NoReliableConsensus
  (MTG_NCK_ADAPT_PAIRED, MTG_NCK_ADAPT_ALPHA_PCT=20) and nck::AdaptStepAffordable (MTG_NCK_ADAPT_COST_PCT, default 0 =
  unbounded); wired into the adaptive-futures loop in `src/ai/AIEngine.cpp` (~6837). heurarm slot NCK_ADAPT_PAIRED.
- A (code, DEFAULT OFF, MTG_DUEL_NC_UNSPENT): Player::nc_unspent (assumed pad byte after pending_death_scry),
  duelhook::t_track_unspent, NoteTurnEndUnspent (HandEntry.h) called in GameEngine::RunDuelTurn, nckeep::UnspentFactorFor
  (per-deck table), UnspentImplausible, Pack/UnpackUnspent, trial factor in ConditionedHand, duel-wire carry
  (DuelWire.h/.cpp, DuelProc.cpp, FcDiagMembers.inc). heurarm slot DUEL_NC_UNSPENT.
- Unit tests `test/unit/test_idea_worlds.cpp` (+ CMakeLists.txt).
- Tools `logs/duel/ideas/worlds/{holdrate,implausible,closeness}.py`.

## PENDING (not run: the lane queue never reached it)
- Syntax check: `build/scratch/idea-worlds/syn_all.sh` queued in box_lane (1 slot); output
  `build/scratch/idea-worlds/syn_all.log`, DONE marker `build/scratch/idea-worlds/syn_all.DONE`, lane log `lane_all.out`.
  Also an older probe-only job (`syn.sh probe.cpp`, prints to the agent task only; superseded by syn_all).
  Files: probe.cpp (intentional static_assert failure printing offsetof(staged_cards)-offsetof(pending_death_scry);
  expect 2 if the pad byte existed), dom_tu.cpp (Dominance.h sizeof(Player)==256 tripwire), test_idea_worlds.cpp,
  NcKeepCond.cpp, GameEngine.cpp, DuelWire.cpp, DuelProc.cpp, AIEngine.cpp, DuelRunner.cpp.

## Remaining, in order
1. Read syn_all.log. If dom_tu fails the sizeof(Player) tripwire, there was no pad byte: move nc_unspent elsewhere or
   update the tripwire (COMPUTED 264, measure) -- prefer finding a pad byte. Fix any syntax errors; write
   logs/duel/ideas/worlds/syntax.txt (the doc section 8 points there).
2. Parent integration build + unit tests; byte-identity digest check with all flags off.
3. Add a ConditionedHand fixture test for the unspent factor (doc 3, validation 1).
4. A/Bs per doc: A1 (UN0/UN1 both sides), A2 LANDMISS, B1 arms (ADAPT_K / +PAIRED / +COST_PCT 50); belief-calibration
   metric from [nckeep] traces vs real hands.

## Measurements (set10+set11 non-AB traces)
- Opponent turn ends with unspent mana: uniform-sampled hands holding a castable sorcery-speed card vs REAL hands:
  MBurn 0.44/0.03 (f=0.04->0.05), Stompy 0.62/0.21 (0.16), EE 0.55/0.25 (0.27), Cyclone 0.33/0.23 (0.61),
  Merfolk 0.54/0.45 (0.70). Per-card hold rate r_hold 0.02-0.06 (Cyclone 0.18).
- Votes: 1,726 decisions, 852 votes; margin-1 and paired(0.20) both fire on 364 (21.1% of decisions); 124 decisions (7%)
  have no world win; 342 votes (40%) have two 8/8 candidates.
- Prior K A/B (vote-adaptive.md): EE 74/72/76 wins of 191 at K 8/12/16, CPU x1.52 / x2.07 per escalated decision.

## USER rulings relied on (verbatim)
- "Even if we want to do 16 futures some of the time we could only do that when we can't come to a reliable consensus."
- "this also makes me think we might need more than 8 futures. Maybe 12 or something? I do want the lookahead to be relatively accurate."
- "If the 8 futures are telling us something that seems bad we need to either fully prune it when we are sure and, when we are not entirely sure but relatively confident, try additional futures to corroborate or refute what the futures are saying."
- "The only tricky thing that a real player does that I'm not sure we can fully include is the idea of 'if they had this they would have played it previously'. That is usually to see with lands when none were played and sometimes with counterspells or something of that nature."
- "Mulligans must be taken into account when modelling the opponent's hand; revealed cards must be tracked."
- "Ideally the median would be closer to 5 seconds, but we can make do with 10 if needed. I also agree that we don't want it taking longer than a minute to make its plays."
- "It does need to maintain determinism."
- K >= 8 floor; never fewer or shorter forecasts as a speed lever.

## Running jobs
- Lane job for syn_all.sh (box_lane ticket, my shell waiters). No engine runs. Waiters are harmless if the session ends.

## Update: layout probe result (box_lane 09:47)
`probe.cpp` with nc_unspent present: offsetof(staged_cards) - offsetof(pending_death_scry) = **2**, so nc_unspent sits in
the former pad byte and staged_cards did not move (sizeof(Player) should stay 256; dom_tu.cpp in syn_all confirms).
Player.h / GameState.h / HandEntry.h-free headers parsed with no other error. syn_all.sh still pending.

## Update: full syntax check DONE (clean)
`syn_all.log` (copied to logs/duel/ideas/worlds/syntax.txt): 0 errors in test_idea_worlds.cpp, NcKeepCond.cpp,
GameEngine.cpp, DuelWire.cpp, DuelProc.cpp, AIEngine.cpp, DuelRunner.cpp; dom_tu.cpp passes the sizeof(Player) == 256
tripwire. The only error is probe.cpp's intentional layout assert. Remaining step 1 is done; next is step 2.
