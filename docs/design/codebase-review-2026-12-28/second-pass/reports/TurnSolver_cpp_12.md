# TurnSolver.cpp 159913-174450: the per-turn search loop, plan entry points, memo hosts, breakpoint list cache, line checking, test seams

Snapshot only; nothing was built or run. "Read" means seen in the code. "Inferred" means my reasoning, not tested.
All line numbers are `src/ai/TurnSolver.cpp` unless a file is named.

## What is in the range

| Lines | What | Size |
|---|---|---|
| 159913-162408 | Tail of `SolveWithLookahead` (whole function 159118-162408, about 3,290 lines): two width diagnostics, fold setup, the candidate loop, breakpoint waves, group waves, Revelation waves, commit, condemnation escalation | 2,496 |
| 162409-163418 | Human-menu helpers, automatic Orchard setup, `MainPlanSeq`, `EnumerateMainPlans` (about 490 lines, mostly the human "combo off" offer), `EnumerateMainPlansExhaustive` | 1,010 |
| 163419-164151 | `BuildBreakpointKey` (290), the main-2 plan memo `SearchedSecondMainMemoized` (120), the main-1 plan memo `RolloutPreCombatSolve` (110) | 730 |
| 164152-167520 | Breakpoint list cache: `BpEnumBuildKey` (490), `BpDeriveContinuationList` (850), `BpEnumEntryFor` (980), `BpCanonFront` (170), and their diagnostics | 3,370 |
| 167521-172240 | Line text and checking: `LineSummaryOfPlan` (240), `BoardActivationIllegalReason` (490), the matchers, `CheckLineExact` (3,529) | 4,720 |
| 172241-174450 | Live-apply scopes, turn census field table, plan dump, canon helpers, test seams, observer isolation | 2,210 |

Comment lines are about 24% of the range (3,562 whole-line comments in 14,538 lines).

## Findings, most valuable first

### TurnSolver_cpp_12-1. The main-2 plan memo stores answers computed under a budget cut; its main-1 twin refuses to (bug, high)
- **Read.** `RolloutPreCombatSolve` (164036) bypasses the memo while the budget is overrun (164043). Under a finite budget it stores a
  result only if no truncation was booked, no budget cut bound beneath it, and the decision limit was not exceeded (164118-164121).
  Its header (163937-163970) gives the reason: "a plan scored against fake no-wins must never be replayed as a real one".
- `SearchedSecondMainMemoized` (163818) has none of these guards. It stores every result (163931) and, on a hit, replays only the two
  counters (163889-163893). The caller learns that a truncation happened, but still gets the plan chosen under it, for the rest of the epoch.
- **Recorded evidence.** `docs/design/analysis-Donate.md:1404-1410`: `MTG_SOLVE_MEMO_VERIFY=1` on one d5 game reported 84 main-2 plan
  mismatches with the exact key, and the doc leaves them unexplained. Kitty's run of 839,490 hits had none
  (`kitty-interior-m2-tail.md`). A budget cut would explain that difference, but I have not shown it: the verifier recomputes with the
  same live budget, so part of the 84 may come from the verifier itself.
- **The keys differ too.** Main 1 folds `max_turns`, `second_main` and the three forced-leaf flags (164051-164054); main 2 folds only
  `depth` (163834) and shared tags. The epoch is bumped at each `FSLineWin` root (149700) and each enforcing decision (159209), so
  these probably cannot vary within one epoch (inferred). If so main 1's folds are redundant; if not, main 2 has a hole.
- **Change.** First find the cause of the 84: verify with an unlimited budget on the fresh solve, as main 1 does (164083-164085), and
  split hits by `trunc_delta != 0`. Then give both hosts one store rule and one key helper.
- **Touches** about 40 lines. **Play:** the diagnosis is print-only; the store rule may move play on second-main decks and costs units
  (fewer hits). **Risk** medium: needs an A/B. **Effort** S to diagnose, M to adopt.
- Not covered by `search.md`, which lists the main-2 memo as sound because it replays its counts. The plan itself is the gap.

### TurnSolver_cpp_12-2. Split the candidate loop of `SolveWithLookahead`; start with the "skipped candidate" block, copied five times (refactor, high)
- **Read.** The loop 160566-161767 is about 1,200 lines. Each candidate must reset the same breakpoint counters. That reset is written out
  at 160869-160878 (put fold), 160899-160908 (in-plan bounce fold), 160927-160940 (Summit twin fold), 160987-160997 (enters-with-counters
  fold) and 161023-161042 (the real apply).
- **The copies have drifted.** The last three clear `g_bp_demoted_last`; the first two do not (160869, 160899). `w0len_record` then stores
  that value (160482). It matters only when the folded plan is itself a rank variant, so I expect no effect today (inferred).
- **Change, in order.** (a) `struct CandidateCounters { void Reset(...); void FromTrace(...); }` holding the five `*_before` values, used at
  all five sites. (b) One function for the pre-apply skips (160623-161002), returning skip or run. (c) One function for the leaf comparison
  (161718-161763).
- `FSLineWin` has the same resets (150626, 150671, 150790, 150827), so (a) serves both.
- **Removes** about 50 lines for (a); (b) and (c) move about 430. **Play:** byte-identical. **Risk** low for (a), medium for (b).
  **Effort** S for (a), M for the rest.

### TurnSolver_cpp_12-3. The duplicate census is pasted twice inside the hot loop (refactor, high)
- **Read and compared.** The `if (DedupCensusOn())` blocks at 161118-161256 (main 1) and 161408-161546 (main 2) are 117 code lines each. A
  diff with comments stripped shows no difference.
- **Change.** Move to `static void DedupCensusRecord(...)` marked no-inline, taking the four census sets as one struct. That struct also
  replaces the sets declared at 160188-160225, which are constructed on every pass even when the census is off.
- **Removes** about 140 lines from the function. **Play:** byte-identical. **Risk** low. **Effort** S.

### TurnSolver_cpp_12-4. `CheckLineExact`: replace 36 hand-written verb lists with a table (refactor, high)
- **Counted.** The function is 3,529 lines. It declares 36 `sorted*` vectors (168882-169020, each a copy plus a sort), and has 32
  `if (v2 != sorted...) { continue; }` checks (`grep -c 'if (v2 != sorted'`), each preceded by a copy and a sort of the plan's names.
- A verb such as `tap_draws` appears in at least four places: the "is this a pass" test (168788), the sorted copy and flag (168990-168992),
  the action collection (169221) and the match (169427-169432). Leaving out one place is silent.
- **Two conventions are mixed.** Some verbs are compared only when declared (tapdraw, selfping), some always (tapping, teampump, adventure),
  some when either side has one (suspend, 169482). The difference is deliberate for some verbs (the note at 168500 on blinks) but is not
  visible as a list.
- **Change.** A static table with one row per verb: the `LineSpec` member, a predicate on `Action`, and the rule (`Always`,
  `WhenDeclared`, `EitherSide`). One loop collects, sorts and compares. Copy today's rule for each verb exactly.
- **Removes** roughly 250-300 lines. **Play:** none; this is the viewer and line-check path. **Risk** medium: a wrong rule makes the viewer
  accept or refuse a line. Reference replay and the viewer line tests cover it. **Effort** M.
- **Then split the rest.** 170602-172197 is a separate stage that explains why a line was refused (illegal, or not payable). It can become
  its own function, and the whole group 167521-172240 can be its own file: this is the coldest part of seam 1 in `search.md` item 7.

### TurnSolver_cpp_12-5. Delete five breakpoint-key switches that were refuted, unsound, or do nothing alone (dead-code, medium)
All are in `BpEnumBuildKey`, are default off, and have no reference in `test/`, `scripts/` or `tools/` (`grep -rlw`).

| Flag | Line | Why it can go |
|---|---|---|
| `MTG_BP_KEY_CASTS_NONE` | 164766 | Documented as "deliberately UNSOUND as play" (`breakpoint-condemnation-status.md:1991`); its table is recorded |
| `MTG_BP_KEY_SNAPSHOT_NONE` | 164570 | Same note |
| `MTG_BP_KEY_CASTS_CANON` | 164810 | Worth about 0.1% of units by its own comment, which says that does not justify moving the default |
| `MTG_BP_KEY_CASTS_NARROW` | 164788 | Read only inside the branch that `CASTS_CANON` opens, so `=1` alone changes nothing, although the comment presents it as a working switch |
| `MTG_BP_KEY_NARROW` | 164650 | Opt-in since it was measured; the comment gives a case (a card bounced back to hand) where it would merge different lists |

- **Removes** about 110 lines, half of them comments, from a function run on every list lookup. **Play:** byte-identical at the defaults.
  **Risk** low. **Effort** S. Leave one line pointing to the document.
- **Keep** `MTG_BP_ENUM_EPOCH` (164514): its comment says it is a play change "for the user to decide".

### TurnSolver_cpp_12-6. Delete the coarse main-2 key, closed by its own document (dead-code, medium)
- **Read.** `docs/design/kitty-interior-m2-tail.md:33` on: mode 1 "UNSOUND -- refuted", mode 2 "SOUND but WORTHLESS" (identical hits, misses and
  units), verdict "CLOSED". A Donate check on 2026-12-11 also found no gain (`analysis-Donate.md:1402`).
- **Delete** `BuildM2CoarseKey` (163787), the branch at 163830, `M2KeyCoarseMode` (36114) and the `g_simkey_m2coarse` tests in `BuildSimKey`
  (note at 135902).
- Two other keys also fold the flag (148402, 148492); remove those terms too. The key values change, the answers do not.
- **Removes** about 60 lines and three tests in the state-key builder. **Play:** byte-identical. **Risk** low. **Effort** S.

### TurnSolver_cpp_12-7. Functions with no caller (dead-code, medium)
Counted with `grep -rn` over `src test tools scripts docs`. Each has only its declaration and definition (plus comments).

| Function | Where | Note |
|---|---|---|
| `TurnSolver::PickBreakpointPlan` | 164443, `TurnSolver.h:3825` | The header says the executor's four replay sites use it. No call exists in `AIEngine.cpp` or elsewhere |
| `TurnSolver::EnumerateBreakpointDemoted` | 164416, `TurnSolver.h:3809` | Named otherwise only in a header comment (3802) |
| `TurnSolver::TraceAuraHostProof` | 173408-173506, `TurnSolver.h:4342` | So `MTG_TRACE=hostproof`, which `analysis-Bruna.md:1074` lists as an instrument, prints nothing |
| `TurnSolver::RevelationRoundWinStopsForTest` | 173778, `TurnSolver.h:4560` | No test reads it |

- `EnumerateBreakpointPlansAtWave` (164436) is called only by `test_bloodsun_revelation.cpp`; its name should say `ForTest`.
- **Removes** about 150 lines with the header comments. **Play:** byte-identical. **Risk** low. **Effort** S.
- Before deleting `TraceAuraHostProof`, check whether its call was dropped by mistake; if the instrument is wanted, restore the call.

### TurnSolver_cpp_12-8. Remove finished one-off diagnostics from the search loop (dead-code, medium)
All are default off. The first four are print-only or probes; the last restores an old human-menu rule.

| Item | Lines | State |
|---|---|---|
| `MTG_BLOODSUN_WIDE_DIAG` | 160529-160564 | Compares names with "Diabolic Revelation", "Time Warp" and "Emrakul, the Aeons Torn". No mention in `docs/`, `test/`, `scripts/` |
| Nonconvergence witness | 161668-161674, helpers 14625-14663 and on, `SimulateToEnd` 138570-138592 | Its own comment says "Temporary diagnostic". Prints only for turn 3, sub-depth 1, win turn 4. Called temporary in `coin-flip-codex-handoff.md:631` |
| `MTG_XTURN_M2_FOLD_PROBE` | 161547-161558, namespace `xtdup` 2130 | "probe only, NOT a lever"; its price is in `analysis-Donate.md:533-547`. The scope object is still built on every call (159126) |
| `MTG_EDF_HAND_GOFF_DEBUG` | 163086, 163142 (and 23715, 23727, 63190, 105304) | Six reads, no mention in `docs/` |
| `MTG_COMBO_OFF_STANDALONE` | 162914 | "restores the old one-candidate rule"; no other reference |

- **Removes** roughly 200 lines. **Play:** byte-identical at the defaults. **Risk** low. Confirm with the owners of the Donate and Coin work.
  **Effort** S.

### TurnSolver_cpp_12-9. Move the branching-factor census and list dump out of `SolveWithLookahead` (refactor, medium)
- **Read.** From 159883 to about 160180, some 300 lines, the function builds text, maps and sets for `MTG_BF_CENSUS` and `MTG_BF_DUMP`, before any
  search work. Both are still used (`keepmana-search-cost.md:23`, `analysis-Donate.md:263`), so move them, do not delete them.
- With findings 3 and 8 this takes about 500 lines of reporting out of a 3,290-line function.
- **Play:** byte-identical. Keep the test at 159359 that turns the lazy candidate list off while they run. **Risk** low. **Effort** S.

### TurnSolver_cpp_12-10. Four copies of "apply, fight, second main, boundary, roll out" inside one function (refactor, medium)
- **Read.** The main loop (161044-161667), the breakpoint waves (161857-161986), `score_gw` (161994-162075) and `esc_eval`
  (162293-162337) each repeat: apply; combat; win check; second main; kill-only skip; boundary choice; turn change; rollout.
- **They differ, and one difference is a hole the code admits.**
  - `score_gw` uses `BoundaryChooseCrossingLandsByRollout` (158982), which chooses only the crossing-land and Shrine digits. Its comment
    (158975-158981) says the other boundary choices (echo, Defense of the Heart, face-up) are left unfanned there: "a pre-existing hole, owed",
    and that fixing it moves those decks' play and is the USER's call. It also explains the `cl_only=true` at 162045. This is worth
    putting to the USER, because a choice left out here falls to its default inside the search window.
  - An incomplete or truncated boundary choice stops the pass (161602), stops the waves (161960) and aborts the escalation (162332). Those
    fields concern the upkeep choices (158920-158938), which `score_gw` does not fan, so it needs the same test once the hole is closed.
  - The bound test before rollout is in the main loop and the waves but not in `score_gw`.
- **Change.** One `ScoreAfterApply(copy, plan, cutoff, options)` returning `{won, skipped, incomplete, win_turn, boundary}`, with each difference
  a named option. Convert `score_gw` and `esc_eval` first (about 130 lines), then the waves.
- **Play:** byte-identical if the options keep today's behaviour; closing the hole moves play and needs an A/B. **Risk** medium. **Effort** M.

### TurnSolver_cpp_12-11. Condemnation escalation scores the winner twice, using one of its three places (inefficiency, medium)
- **Read.** 162342 re-scores the committed winner first, on purpose, because it may come from a wave and not be in the pool. The loop at 162354
  then scores the top `K` of the pool, sorted by win turn (162283-162286). When the winner did come from the pool, it has the best win turn
  there and is normally among those `K`, so it is applied and charged (`ConsumeAt`, 162297) again; the shared table `esc_tt` may shorten the rollout. It cannot replace itself (`w < esc_best_win`).
- So with `MTG_CONDEMN_ESC_K` = 3, usually only two other candidates are looked at.
- **Change.** Record the committed plan's pool index (-1 for a wave plan) and skip it in the loop, so K means K alternatives.
- **Touches** about 6 lines. **Play:** may move on the two decks that condemn (Five Colour, Anti-Lifegain). **Risk** low.
  **Effort** S plus an A/B. Do it together with item 5 of `search.md` (K does not grow with the budget).

### TurnSolver_cpp_12-12. `BpEnumEntryFor` is mostly verification code (refactor, medium)
- **Read.** The function is about 980 lines (166342-167325). On a hit, 166438-166643 is about 200 lines of three verifiers, and
  `MTG_BP_ENUM_VERIFY=3` (166478-166518) repeats, by its own words, the comparison in `SameBpListExact` (166320-166341): the comment
  there says it is "MTG_BP_ENUM_VERIFY=3's test".
- `s_lvl3` (166477) and `s_lvl` (166598) are two statics holding the same value.
- **Change.** `VerifyServedList(entry, state, ...)` as a no-inline function; let `SameBpListExact` return the first differing index so level 3
  can use it. The "save channels, mute, derive, restore" block (166442-166449 and 166462-166470) becomes one helper.
- **Removes** about 45 lines and moves 200. **Play:** byte-identical. **Risk** low. **Effort** S-M.

### TurnSolver_cpp_12-13. One backtracking matcher instead of four (refactor, low)
- **Read.** `EquipAssign` (168384), `PodAssign` (168403), `BlinkAssign` (168481) and `UntapActAssign` (168520) are the same recursion with a
  different field test. Their wrappers (168422, 168436, 168507, 168537) repeat the size check; `BlinksMatch` alone accepts an empty request.
- **Change.** `template<class Spec, class Fits> bool MatchAll(want, have, fits)`; keep the `BlinksMatch` exception at its call.
- **Removes** about 70 lines. **Play:** none (viewer). **Risk** low. **Effort** S.

### TurnSolver_cpp_12-14. Comments that no longer match the code (docs, low)
- 160445-160466: about 20 lines on the site-9 flag say it is "SUPERSEDED" and "redundant here", yet the condition still tests
  `NobpSite9FixOn()` (160465). Drop the test and the history. Byte-identical if the comment is right; check with the flag on.
- `TurnSolver.h:3813-3825` describes `PickBreakpointPlan` as the executor's method. It has no caller (finding 7).
- 163784 refers to `M2KeyCoarseEnabled`; the function is `M2KeyCoarseMode`.
- 163835-163838 calls the main-2 memo's scope "per decision", while the main-1 header (163937 on) calls the same scope "per pass". Both hold in
  different hosts (149700 against 159209). State the rule once, at `g_decision_epoch` (5079).
- **Play:** none, apart from the check noted. **Effort** S.

### TurnSolver_cpp_12-15. Small copies in the Orchard setup check (inefficiency, low)
- **Read.** `MainSetupLibrariesEqual(Library a, Library b)` (162595) copies both libraries to clear one cached pointer before comparing, for each
  player on each trial; `MainSetupSemanticCardEqual` (162582) copies both cards on every comparison.
- **Change.** A comparison that ignores `m_def`, taking references. Compare sizes first.
- **Touches** about 20 lines. **Play:** byte-identical. Affects only decks whose provider offers the automatic Orchard setup, so the saving is
  probably small (not measured). **Risk** low, but the comparison must cover every other `Card` field. **Effort** S.

## Checked and healthy
- **Do nothing.** The human menu adds an explicit pass when only synthetic plans exist (162425-162478).
- **Name comparisons.** Outside diagnostics, my search for comparisons with a capitalised name found one card: Braingeyser in `CheckLineExact`
  (169978), for Garth. The hot path uses parameters and name hashes.
- **`BuildBreakpointKey`'s pin folds** (163590-163740) are long but regular: gated on a live value, each with its reason.
- **The deck-arm hash cache** in `BpEnumBuildKey` (164583-164600) is sound: it compares the whole arm before reuse.
- **`MTG_NO_KAROO_DEFER`** is read at four places in the engine (72465, 88671, 129850, 168830) and one axis rides on it. Do not remove one alone.
- **`MTG_DONATE_BP_ENUM_32K`** (166372) is a per-job cache-size arm with a measurement in `analysis-Donate.md`; I did not establish whether a
  decision is pending, so I do not call it dead.

## Coverage
- **Read closely:** the candidate loop, waves, commit and escalation of `SolveWithLookahead` (with some gaps in 160550-161330, where
  comments were filtered out); 162409-162805; both plan memos; the later half of `BuildBreakpointKey`; the matchers; the hit path of `BpEnumEntryFor`.
- **Skimmed, by outline and search:** `EnumerateMainPlans` and its combo-off block, `BpEnumBuildKey`, `CheckLineExact` (declarations, some
  match blocks, one stretch of the payment walk), `LineSummaryOfPlan`, test seams.
- **Not read:** the body of `BpDeriveContinuationList` (165192-166065), the store path of `BpEnumEntryFor` (166656-167325), `BpCanonFront`,
  `BoardActivationIllegalReason`, most of the payment walk in `CheckLineExact` (171035-171950), the turn-census field table, the observer
  isolation code (173926-174175). Nothing here says those are healthy.
- History search (`git log -S`) did not finish in two minutes and was stopped, so no finding rests on commit history.
