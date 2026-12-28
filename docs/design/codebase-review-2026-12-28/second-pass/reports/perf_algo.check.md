# Check of perf_algo.md

Method: read every cited site in the snapshot; nothing was run. `TS` = src/ai/TurnSolver.cpp, `DP` = src/ai/DecisionProviders.cpp.
Summary: no item is wrong at its core except where the code cited is not the code that costs. Items 1, 2, 3, 5, 6, 7 and 8 need the
corrections below before anyone acts on them. Items 1 (as written) and 6 (as rated) would mislead most.

## perf_algo-1: CORRECTED (the diagnosis holds; the change as written is unsafe)
Confirmed: the bump at TS:149700, one or more root FSLineWin calls per pass (155338, 155349, 155412), the six memos. Extra support: the main-2
memo's own comment (TS:163804-163806) says entries are reused by "deeper passes", which the per-pass bump prevents.

Corrections:
1. **The memo list is incomplete, and the missing ones are the dangerous ones.** `TurnSolver::DecisionEpoch()` returns the same counter to
   the equip route: the transposition table (DP:62110) and the verdict memo (DP:62828). Leaving `g_decision_epoch` to the drivers widens
   both silently. The verdict memo stores budget-cut "no" answers (`memo[key] = r`, DP:62862, refused only for abandoned games); its
   stated reason is "the budget only shrinks" within a decision (DP:62820-62822). That fails across passes and across probe -> escalation,
   where the escalation is searched under its own `esc_budget` (TS:157728). A cut "no" could hide a kill. Point both at the pass epoch.
   Also decide the scope of the priced-ledger shadows (`pledger::t_enum_epoch`, 132615, 132900), which must follow the memo they
   mirror, and of `bpallpaths` (5677), where the epoch means "last decision".
2. **The table is wrong for the two plan-list memos.** Under `MTG_CACHE_HIT_CHARGE` (default mode 1, TS:4782-4790) a computation that
   charged any unit, or reached the equip route (`subsearch`), is not stored (`storable`, TS:4902-4905). So a list hit does not skip billed
   units. The greedy solve memo has no such rule (72824, 72871), so its row stands.
3. **Stage B has a measured counter-example already in the code.** TS:154374-154384: when these memos were warm for the ladder's pass 1, that
   pass looked cheaper than it is and the start gate then admitted passes it refuses today (Hinata 13220014 T1: pass 1 9,125 -> 246
   units; Gods 13210007 T1: a pass 3 the ladder refuses). `P18EpochIsolate` exists to prevent this. Carrying hits between passes feeds the
   same gate (cost ratio of successive passes).
4. **The main-2 memo cannot simply be carried.** It stores results that were cut (TS:163931: no bind or truncation test, unlike the main-1
   memo at 164122-164124), and its key folds no leaf mode, unlike the main-1 key (164053-164054). A plan cut in an aborted probe pass, or
   scored under the constant leaf, would be served to the escalation. It needs both guards first.
Verdict on play: stage A is byte-identical only if the equip memos stay per pass, and it must be checked on decks that reach the
priced ceiling as well as on Snow. Severity medium until sized: the document's own arithmetic gives little on rollout ladders.

## perf_algo-2: CORRECTED (mechanism confirmed, the Hydras cost evidence does not apply)
Confirmed: the root is refused by the list memo (132552); the census key is mixed with the epoch (67068), and single-consideration.md:33 reads
889 calls / 889 distinct. A repeat across passes cannot show there. Good find.
Not supported: the Hydras runaway was not a root list. uncharged-enumeration-backstop-hole.md:18-21 gives the stack
`... SimulateToEnd -> RolloutPreCombatSolve -> SolveWithLookahead -> ApplySecondMainInSearch -> SolveSecondMainInSearch -> ...`, a main-2
enumeration inside a horizon rollout. The Shrines line (analysis-Shrines.md:115) says "Turn-6 lists", plural, and does not say they are root
lists. So there is no evidence yet that root lists cost anything noticeable. Do the census correction first; build the carry only if it
shows a cost. Severity: low-medium, not high.

## perf_algo-3: CORRECTED (no such stop exists; "same win turn per solve" is too strong)
Confirmed: the pass loop (159700 on) has no win-based exit, nested solves have `gate == false` (unless `prep_inherit_gate`), and a direct
this-turn win returns at once in every pass (161314, 161399, and after the searched main 2 at 161360).
Correction: the argument proves a deeper pass cannot be EARLIER. It does not prove it would not be LATER. Today the deeper pass's
own answer overwrites the shallow one (162230-162232), deliberately: the header comment above the loop calls the shallow win turn "often
optimistic" and says the deeper ranking "wins outright". The report's own item 8 lists such games. So the reported win turn can change, not only ties and
freed units. Also exempt `prep_inherit_gate` solves or argue them separately. Still a reasonable A/B; describe it as a play change.

## perf_algo-4: CONFIRMED (gain probably small)
`nested_bail` needs a limited budget (159555) and `gate` needs enforcement, so nothing rolls back to a shallow pass at an unlimited or null
budget, apart from a void game. On the non-clairvoyant site the solve is called with a null table (`HonestTeacher`, around TS:138870), so there
the shallow pass does not even warm the leaf table. But at depth 2 it skips only pass 0, the greedy-rollout pass, which is the cheap one.
Read the `warm` field before writing code. The structural reason must be stated in the comment (CLAUDE.md, no unbudgeted-only changes).

## perf_algo-5: CORRECTED (asymmetry real, evidence and identity claim not)
Confirmed: FSLineWin enumerates each tranche in place (around 152000); the twin keeps `gw_tranches`.
- The Hydras quote describes a horizon rollout, i.e. SolveWithLookahead under SolveSecondMainInSearch: the twin that already keeps its tranches
  within one solve. It is not evidence about FSLineWin.
- The 12% / 9% figures are wall for the whole tranche phase, scoring included, so they are only an upper bound for enumeration.
- The memo stores plans on the second visit only, so a ladder needs three passes to gain, and it still refuses the root.
- It depends on item 1 and inherits its corrections. Keep it as "measure first".

## perf_algo-6: CORRECTED (code reading right, impact nearly nil)
Confirmed: HandleMulligan clears after bottoming (AE:1680-1685) and RolloutKeepWinTurn does not (AE:2773-2787).
The question left open is answerable. `grep -rn 'RolloutKeepWinTurn(' src`: the shipped exhaustive generator (ExhaustiveKeep.cpp:3221-3222),
equivalence discovery (EquivalenceDiscovery.cpp:114) and the hand scorer (analyzer/main.cpp:661) all pass `mulligan_count` 0, so BottomCards never
runs there. Only two callers pass a count: the read-only `MTG_MULL_EV` probe (main.cpp:749) and the old KeepModelTrainer (:660), which
analyzer.md already lists as removable. So no shipped keep table is affected, a running generation is not at risk, and the fix is a
consistency tidy-up. Low, not a medium bug. The document's sentence about the keep generator needs the same correction.

## perf_algo-7: CORRECTED (small)
Hook, overrides and the "planned shared commit" comment confirmed. The scope is slightly wider than extra-turn decks: a game that ends at the turn
boundary is also credited to the current turn (TS:159007-159020; Maze's End's off-main win), so test that deck too. Removing the hook also arms
`edge_stop_here` for every deck (159841), which stays gated by `EdgeBoundLiveHere`. The Blood Sun switch is documented as a sound
identity fold, default on, so no USER verdict is pending on it.

## perf_algo-8: CORRECTED (half of it already exists)
Confirmed: completion overwrites without comparing (155427, 162230). But `MTG_IDPROJ_TRACE` already prints, per top-level FullSearchLine pass, the
job, seed, turn, depth, aborted flag, win turn, the previous pass's win turn (`prev=`) and the plan (TS:155354-155373). Selecting lines with
`aborted=0` and `win > prev` gives the proposed list with no code (`prev` starts at a no-win value, so pass 1 is not a false hit). What is missing is the
SolveWithLookahead half and a cheap total. Smaller job than stated. "Defect" should read "worth looking at": the project already records
non-monotone rollout ladders as a known class.

## perf_algo-9: CONFIRMED
The quoted texts are there. For bottoming-rollout-cache-carry.md, also correct its keep-generator paragraph (item 6). The TS:163804 comment
("deeper passes") belongs on the list.

## Overlap with the first review
None of the nine repeats a first-review item. Item 9 / 6 touches the same document that performance.md item 11 cites as open.
