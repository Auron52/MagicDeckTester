# Check of TurnSolver_cpp_7.md

Method: read the cited code and grepped `src test scripts tools docs .claude` in the snapshot. Nothing was built or run.
`TS` = `src/ai/TurnSolver.cpp`. Most facts hold. Corrections that matter: finding 13 can move budgeted play; finding 10
marks flags deletable that fall under a recorded keep decision; finding 12 would strip a live verify mode; finding 1 reaches two decks, not three.

| id | verdict | in one line |
|---|---|---|
| 1 | corrected | Both omissions are real. Modern Auras has Spellskite only in the sideboard, so two decks |
| 2 | confirmed | The five functions have no production caller |
| 3 | confirmed | Copies are real; the cost is small and unmeasured |
| 4 | corrected | Counts right; the 11 action call sites are not interchangeable |
| 5 | confirmed | 27 / 27 identical lines; saving nearer 25 for the lambda alone |
| 6 | corrected | True; the ten names listed give 99 lines in 12 files, not 115 in 13 |
| 7 | confirmed | `def` is unset in `inject` and set in the twin |
| 8 | corrected | Three blocks fit the helper; the Cyclone walk does not, and the viewer change is not free |
| 9 | corrected | Ranges identical, but two of the five are not the untap reset and one is the spawn loop |
| 10 | corrected | Mechanically right; four "deletable" rows fall under a recorded user keep |
| 11 | confirmed | Matches the code and analysis-Fluctuator.md:882-887 |
| 12 | corrected | Drop `MTG_PB_EXACT_WIDTH_DEBUG` from the list |
| 13 | corrected | Changing the memo's retention can change budgeted play |
| 14 | corrected | One sub-item overstated; the rest hold |

## Details

**1.** The assigned `rec.` names at TS:91757-91927 contain neither `awaken` nor `trick_redirect`; `CastRiders::Of` reads both
(TurnSolver.h:1388, 1390), and `arm_cast_action` (TS:88641) feeds `Of` from the played-back action. Both are really used by the
cast (TS:90909, 91004, 93976, 94403). Primary checkout: `Extra Turns.cod:23` and `Morph.cod:21` are in the main zone;
`Modern Auras.cod:31` is after `<zone name="side">` (line 28). So "may move those three decks" should read two. No failing game
is shown; call it a latent fidelity bug until one is.

**2.** Calls outside comments: `UseSurplusLandAbilities` only from the test seam; `PerformDig` likewise; `PerformDigFull` from
those two and tests; `LandDrawCensusAfterDig` only at AIEngine.cpp:7286; `ExecBindContinuationLine` none. The census also has
live-looking calls at GameEngine.cpp:285 and 365 to remove. Do NOT delete the helpers they use along with them:
`SelectDigSource` (TS:98867) and `DropOpenLandEnablesCast` (TS:99076, 99087) are live in the applier.

**3.** The six `std::function` declarations and `[&, apply_one_with_sba]` (TS:95121) are as described; `apply_one_with_sba` is a
const local, so the captured copy is const and is copied again when the wrapper is stored. The by-reference fix is safe on
reading: the wrapper is only called inside this function. The benefit is two allocations and two closure copies per apply. Treat it as a free tidy-up,
not as a proven performance item.

**4.** 21 calls, 11 from an action and 10 from defaults: right. But the 11 differ. `sacrifice_land` is `a.sacrifice_land`, `true` or
`false` by site (95737, 95883, 96066); graveyard sites pass `alt_cost = false`, `discard_lands` and `GyCastTutorTarget(a)`
(95438, 95747, 96212). 95438 and 97719 do not arm the restart (`RsArm(4)`) at all. A bare `cast_action(a)` would change
behaviour; it needs a mode argument (hand / sac-land / graveyard) and a decision on those two sites. Keep the direct sites'
current behaviour in the byte-identical step. Function size is already in `search.md` item 7; the split order is what is new.

**5.** A comment-stripped comparison is equal. One lambda saves about 25 lines; "-45" needs the shared pin struct as well.

**6.** All ten names have zero non-comment hits. Counting lines with those ten names gives 99 lines in 12 files, 53 in TurnSolver.cpp.
The conclusion is unchanged.

**7.** TS:101562 `inject` never sets `def`; the only code between it and the pay memo is the twin and
`DropUnreachableSurgicalCandidates`. Many readers require `a.def != nullptr` (for example TS:9691, 9997, 13216), so a play change
is possible. Test it as one.

**8.** Shuffle-reveal, cascade and the enter-trigger drain do share the tail, and the drain does gate the human prompt on the provider's
yes (`if (take && g_play_free_cast_chooser)`). Corrections:
- The Cyclone walk (TS:94880-94900) does not ask `TakeFreeCast` there, uses a searched pin, rotates the card to the front of the hand,
  sets Remand riders and `suppress_cast_record`, and has no `LegendRuleSbaCheckpoint` after its `apply_one`. Leave it out.
- The missing legend check there may be worth its own look; I did not trace whether another checkpoint covers it.
- The drain must still respect its mana-value cap: offer on "cap and legality", not legality alone.
- A new viewer prompt can shift the recorded choices of a saved reference. Replay the references before landing that half; the
  refactor itself does not need it.
- The three misses dispose of the card differently (exile, library bottom, hand), so the helper must leave the card with the caller.
  Expect nearer -40 than -70 lines.

**9.** Comment-stripped, 100319-100378, 100381-100452, 100142-100164 and 99973-100020 equal their GameEngine ranges; 100476-100501 differs
only by a closing brace. But 100476-100501 is the opponent-spawn loop (under the `MTG_LEGACY_SEARCH` gate in the rollout), 100142-100164
is the cleanup reset and 99973-100020 the end step. One `ResetTurnScopedState` covers only the first two (about 118 lines by my
count, braces included). They are not plain assignments either: they call `CrossManaBoundary`, the pending-bounce drains, `ResolveDrawTriggers`
and others, so the order must be kept. The rollout also has `++combatpin::t_reads` between them (TS:100379 on). Use two or three helpers.

**10.** The reads and the absence of setters are right. Three corrections:
- `code-pruning-and-refactor-backlog.md:125` says "NOT deleted: the `MTG_LEGACY_*` hatches (user chose keep), all `MTG_NO_*`
  hatches". The table still marks `MTG_NO_DEFER_CANTRIP`, `MTG_NO_KAROO_DEFER` and `MTG_LEGACY_STAGED_HANDLIMIT` as deletable outright. All
  belong in the one question to the user. Only `MTG_ET_ROLLOUT_LAND_RANKER`, `MTG_ORDER_DROP_LABEL` and `MTG_FB_SBA` are outside
  that ruling.
- `MTG_LEGACY_SEARCH` has another user the table misses: the regression triage recipe in
  `.claude/skills/regression-testing.md:680` (default against legacy on one game). Retiring the flag means rewriting that recipe.
- `MTG_ORDER_DROP_LABEL` also gates `MTG_HUMAN_DROP_PROBE_ALL` (`HumanDropProbeAllOn`), so it is not labels only.

**11.** Default off and "measuring" at TS:100915-100943; the quoted figures are in the document. The ranker applies to the
beyond-horizon playout, where a greedy policy is allowed. The measurement predates `MTG_ROLLOUT_LAND_ACT_COLOR`, so a
re-measure is needed, as the finding says.

**12.** `MTG_PB_EXACT_WIDTH_DEBUG` is the detail print for `MTG_PB_EXACT_WIDTH_VERIFY` (TS:35685-35700): it says which fan mismatched.
That is the same kind of check the finding keeps elsewhere. Delete both or neither. The other four are print-only.
`MTG_BP5_TRACE` is described as a usable tool in `bp-new-only-continuations.md:505`, so that line needs an edit. `MTG_BP_DUP_SAMPLE` is about
28 lines, not 40, and sits inside the `s_rollout_stats` block, so ordinary play never reaches it. Whether each investigation is closed was not established.

**13.** The scan and the storage are as described. Corrections:
- "Play: none" is wrong. A hit replays the stored work; the comment (from TS:87480) says a hit's replayed work can differ from the
  re-apply's: "a warmer cache; the work is re-priced, the decision not". `Work::Replay` adds to `workctr::t_priced`, which
  the priced decision ceiling reads (DecisionWorkMeter.h:61). Fewer entries or a different eviction order changes which applies hit, so
  a budgeted search may stop elsewhere. A hash index that keeps the same ring order and capacity is safe; `h % kMemoN` or 128
  entries is a play change to test.
- The comment does give a clue about size: "most hits are within 64 armed applies".
- The scan runs only for an armed release (past the pre-check, lost-attack and idle-source tests), after two whole-board hashes, and
  instead of a full re-apply. 1,024 integer compares are unlikely to matter there. The memory is the better argument.

**14.** Line-length counts (30 and 10), the `guard < 9` cap, the three Garth tests, the two lease pools and `Quiet` all check out.
Overstated: `SubsetHasUnenabledRestrictedAura` does not rebuild target vectors "for every subset". It runs only when `pre.aura_target`
is set (TS:105475), and `frozen_legal` runs only once a restricted Aura is in the subset. The stale header comment is real.

## Not checked
No timing or line-saving figure was measured. The finding 1 path was not reproduced in a game, and the branches the report
lists as unread were not read here either.
