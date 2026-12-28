# TurnSolver.cpp 169226-174450 (second half of the stretches report 12 did not read)

Snapshot only; nothing was built or run. READ = seen in the code. COUNTED = counted by script. INFERRED = my reasoning, not tested.
Line numbers are `src/ai/TurnSolver.cpp` unless a file is named. "Viewer only" means `CheckLine` and its helpers: called from `main.cpp`
(viewer, `--validate-line`, scenarios) and unit tests, so games and ground truth cannot move.

**In short.** No play defect found here. The faults are in the viewer's line check (findings 1, 2, 3, 5) and in the diagnostics that people
use to judge the search (finding 4). Most of the code volume can shrink by sharing tables and one payment walk.

## Findings

### TurnSolver_cpp_12y-1. The "can this plan really be paid" test fails for every line with a board activation, a top or exile cast, or a buyback (bug, medium)
- **READ.** `plan_pays` (170621-170658) applies a plan to a copy, then requires that each name in `spec.casts` left the **hand** (170652-170656).
- But `spec.casts` also holds names that never leave the hand. `main.cpp:7162-7164` pushes `casttop=`, `castexile=` and `act=` names into it.
  A bought-back spell leaves and returns, so its count does not drop either. For all of these the answer is always "not payable".
- **Effect (INFERRED from the code, not run).** The sort at 170664 puts payable plans first, then plans that sacrifice less. When every plan reads
  unpayable, only the second rule is left, so the plan **without** the Lotus Bloom sacrifice wins even when it cannot pay. The comment at 170605-170615
  describes that exact fault as fixed; adding one `act=` to such a line brings it back. The splice default (170736) falls to its "none payable" branch
  the same way and picks the largest count, affordable or not.
- **Also:** a line that draws another copy of a declared card reads unpayable.
- **Change.** Build the wanted hand casts as 168874-168878 already does (casts minus `board_acts`, `cast_tops`, `cast_exiles`), also minus `buybacks`, once,
  outside the loop. A sharper test: point `g_play_dropped_cast_sink` at a local list during the trial, as `PlanDumpApplyLosses` does (173012), and ask whether a
  declared name is in it. Set it after `RevealLogPause` is constructed (that scope nulls the sink and restores the old one on exit).
- **Touches** about 12 lines. **Play:** viewer only. **Risk** low; replay the references. **Effort** S. Add a scenario: Lotus Bloom, one `act=`, one
  spell that needs the Bloom.

### TurnSolver_cpp_12y-2. Costed activations missing from the line checker's price table are treated as free (bug, medium)
- **COUNTED.** The checker prices `act=` activations from its own table (170976-171011, 14 rows). The enumerator's table (59772 on) has 28 rows.
  20 enumerator modes are absent from the checker's: `SacDraw`, `Drain`, `ExileTop`, `IceCounter`, `GrantLifelink`, `PayToken`, `PingAll`, `LifeGatedPutCreatures`,
  `TapLifegain`, `SacLandSearch`, `PayCounterSelf`, the three `Figure` modes, `ThresholdLoot`, `SelfBounce`, `SelfPing`, `TeamBasePT`,
  `GrantAttackDespiteDefender`, `ExchangeLifeToughness`. Four of them (`TapLifegain`, `SacLandSearch`, `ExchangeLifeToughness`, `SelfPing`) may
  cost no mana or have their own verb; check those before adding rows. The `Figure` modes have a verb too.
- **READ.** When no row matches, the loop ends without adding anything (171012-171028), so the ability costs nothing in every later walk. An unpayable
  activation is then reported "rules-legal, but the search never enumerated this line". That is the false alarm the table was written to stop
  (170902-170909), and several rows were added one at a time after reports (170980-171009).
- **Example.** `act=Pyrohemia`, `act=Walking Ballista` or `act=Heliod, Sun-Crowned` with no mana.
- **Change.** One shared table `{mode, pointer to CardParams member, human label}` used by the enumerator, by the affordability twin at 7972, and here. The checker
  adds its extra rows (`BloodDraw`, `TapBlood`, `DiscardDamageCreature`, `TapFight`, `TapTargetPump`, `TapTutorPut`). As a stopgap, answer `Unsupported`
  when an activation matches no row.
- **Touches** about 60 lines. **Play:** none if row order in the enumerator is kept exactly (it decides action order). **Risk** low for the checker, medium for the
  shared table. **Effort** S for the missing rows, M for sharing.

### TurnSolver_cpp_12y-3. Four payment walks in one function, and they disagree (refactor + bug, medium)
**READ.** Stage 2 of `CheckLineExact` prices the line four times: `real_pays` (171280), the declared-order walk (171658), the greedy walk (171784) and
the filter/untap retry (172057). Differences that can give a wrong verdict:

| Rule | `real_pays` | Filter/untap retry | Result |
|---|---|---|---|
| The activation's own source is tapped first | yes (171327, 171334) | no | A land can pay for its own `{cost}, {T}` ability: false "legal" |
| Restricted mana checked against a spell only | yes, skips activations (171335-171336) | no (172109-172110) uses the source card | A creature's ability can be paid with creature-spell-only mana |
| Cast creature joins the board | yes (171357) | no | Later casts are priced on a smaller board |
| Ritual mana floats | yes (171401) | no | Same |

Two more, both giving a false "illegal":
- **Casts before the land.** The prefix check (171628) prices with `cur_cost`, whose spectacle flag is still the state before the line. "Burn spell, then a spectacle spell,
  then the land" (`landafter=`) is charged the full cost. It also ignores a Medallion cast earlier in the prefix.
- **Rite of Flame.** Every walk asks `RitualFloatAmount(s, ...)` (171404, 171483, 171749, 171801). `s` never gains the cast copy in a graveyard, so the second Rite is
  credited 2 mana instead of 3 (rule at `SpellEffects.h:54506`). Adding a mana reached only through that extra red makes a real line read illegal.

These matter only when no enumerated plan matched, so they mislead a report; they do not block a listed play.
- **Change.** One `struct LineWalk { GameState board; bool spectacle; reducers; tax; bool PayAndResolve(k); }`. The retry becomes `LineWalk` plus its aura-host and tap-ahead
  search; the prefix check becomes `LineWalk` over the first k casts; resolved spells go to the graveyard on the copy.
- **Removes** about 150 lines. The two local colour ladders (171467, 171577) and the third at 171403-171412 become `AddColorToPool` (`SpellEffects.h`), another 25 lines.
- **Play:** viewer only. **Risk** medium: some verdicts change, which is the aim. **Effort** M. The activation-source fix alone is S.

### TurnSolver_cpp_12y-4. `MTG_PLAN_DUMP` prints wrong action names and skips decisions (bug in a diagnostic, medium)
- **Wrong names, COUNTED.** `PlanDumpKindName` (172948) maps by position. Its list has 36 names; `Action::Kind` has 41. Four kinds were inserted after
  `TapForTokens` (`TapMillToughness`, `PharikaExile`, `BronzePut`, `BankManaTap`), so **every kind after that is off by four**: `Equip` prints `AttachAllEquipment`,
  `ActivatePermAbility` prints `Eternalize`, `ActivatePod` prints `AttachAllFree`.
- `PlanDumpLine` prints the ability mode only for real `ActivatePermAbility` actions, so such a row reads `Eternalize/TapDraw:...`.
- `PlanDumpModeName` (172966): 52 names for 56 modes. `ScepterCast`, `TapSubtypeLifegain` and `TapSacTransform` are rotated, and the last four modes print `mode?`.
- The comment (172951) promises that a missing name shows as `kind?<n>`; insertion in the middle defeats that, and the code never prints a number.
- **Skipped decisions, READ.** "Once per turn and phase" is a pair of thread-local integers (173178) never reset between games. With no seed set, only the first game on each
  worker is dumped, although 172934 says "unset = every game". Key it on the game seed too.
- **Not every pin.** The state dump claims "every scripted next-phase pin the apply left set" (173051). `WritePostApplyStatePins` writes 46 `scripted_*` fields; the dump
  shows 21. Missing: crossing lands, Shrine, Klothys, Keranos, dredge, miracle, Athreos, legend keep and others. Two entries that differ only there look identical.
- **Small:** each listed plan is applied twice (173115, 173157); `fired=` is a difference of a process-wide counter (173013), wrong while other workers run.
- **Why it matters.** `docs/design` uses this dump as evidence (Soldiers, Shadowborn Apostle, Bruna). Dumps taken after the four kinds were added carry wrong labels.
- **Change.** A `switch` with no default for both functions, so the compiler reports a missing case (the build needs that warning on). **Touches** about 110 lines.
  **Play:** none. **Risk** none. **Effort** S.

### TurnSolver_cpp_12y-5. Aura hosts beyond 512 combinations are not tried (bug, low)
- **READ.** The retry gives each land Aura its own host, at most 12 hosts (`kHostPicks`, 171899) and 512 combinations in all (171917). With 9 or more untapped
  lands, a third Aura is never tried on every land (9 x 9 x 9 = 729); its later hosts are simply absent and the line can read "illegal".
- **Change.** When the product exceeds the cap and nothing paid, return `Unsupported` ("too many Aura placements to check") instead of `Illegal`. Group identical untapped
  lands first; that removes most of the product. **Touches** about 10 lines. **Play:** viewer only. **Risk** low. **Effort** S.

### TurnSolver_cpp_12y-6. One searched pin is written out by hand in about 14 places (refactor, medium)
- **COUNTED** for `doth_put_choice`: 12 separate code sites in this file (1823, 36782, 37265, 38434, 72130, 127983, 132329, 134735, 144827, 148286, 158490, 158897)
  before the one in `WritePostApplyStatePins` (173320), plus `AIEngine.cpp:837` and `911` and the state field's own folds. `combat_dig_choice` has 53 mentions in `src/`.
  The code records that omissions happened ("in padding, so the size pin cannot catch it", 127983).
- `WritePostApplyStatePins` (173260-173342) is the clearest list of what such a pin is: plan field, "unset" value, state field, and an optional cursor to reset.
- **Change.** One X-macro `POST_APPLY_PINS(X)` with those columns, in the style of the census table at 172581 that already works well here. Expand it first in the
  safe places: the dump (finding 4), the difference reports (1823, 132329, 158490), the equality lists (72130, 127983). Then the writer. Leave folds with their own tags and
  order alone, or give the tag a column and prove the keys equal.
- `scripted_mihail_pay_choice` is written unconditionally (173329), unlike the rule in the header comment (173257-173259). `ContPinScope.h:37-48` suggests that is
  deliberate; say so there.
- **Removes** about 200 lines over time. **Play:** identical if the key tags stay. **Risk** medium for keys, low for reports. **Effort** M.
  `merged-bugs.md` section 4 lists the same cause for other keys; this names the pin group and a starting table.

### TurnSolver_cpp_12y-7. The observer-isolation list is kept by hand in three places (refactor, medium)
- **READ.** A per-game cache must be named in `ClearPerGameCaches` (135712), in `Stash` (173928-173983), in `SwapAll` (174008-174076) and in the test digest (174292). The comment
  "KEEP THIS TRUE" (173918) records one omission that moved play (Sea Creatures gi 132019).
- `Stash` and `SwapAll` match each other today: I compared the members one by one. `atkrel::Memo` (cleared at 135778) and
  the repeat-abort memory (`repeatabort::t_mem`, 152921) are cleared per game but not swapped. The first replays the stored work on a hit (87892-87905), so it is probably
  harmless; the second I did not trace. The comment names only two intended exceptions, so either swap these or list them. `coinroute::t_memo` is already reported (safety-2).
- **Change.** One X-macro of `(live variable, stash name, empty value)` that expands to the members, the swap and the digest. About 45 rows replace about 110 lines, and
  forgetting one of the three becomes impossible. Style-11's `PerGame<T>` wrapper would later replace the list; this step is smaller and changes no storage.
- **Play:** byte-identical. **Risk** low. **Effort** S-M. Settle the two caches named above first.

### TurnSolver_cpp_12y-8. Split the "what did the human still have to choose" block out of `CheckLineExact` (refactor, medium)
- **READ.** 169592-170543 turns one plan into its questions: about 950 lines inside a loop inside a 3,529-line function, about half of it comments. It depends only on
  `(state, plan, sacout_declared)`.
- Within it the same definition of `a.card_name` is looked up up to eight times per action under different names: `cd2` 169667, `tooth_def` 169672, `trdef` 169719, `bd` 169759,
  `phd` 169798, `mdef` 169899, `adef` 170185, `dvd` 170273. `a.def` is preferred at two of them only; unify after checking face-down and Garth actions, whose `def` can differ.
- "Find the permanent with this number and take its name" is written out at 169872, 170002, 170013, 170032, 170053, 170408, 170474 and 170495.
- **Change.** `static PlanQuestions DescribePlanChoices(const GameState&, const Plan&, bool sacout)`, with one helper per action kind (cast, equip, activation, loyalty, plan-level).
  One `NameOnBoard(state, number)`. Then the matcher loop is short enough to become the table proposed in TurnSolver_cpp_12-4.
- **Removes** about 60 lines, moves 950. **Play:** viewer only; the signature strings must stay byte-identical because they remove duplicates. **Risk** low. **Effort** M.

### TurnSolver_cpp_12y-9. Two action keys written by hand where a maintained one exists (refactor, low)
- **READ.** `PositionedLandTwinIndex` (172391-172425) builds a 40-field text key per action. It has no `kicked`, `kick_count`, `browbeat_flip`, `emerge` or pitch slot. This is
  not a bug: the pair is folded only if the post-apply states also match (172448). It is one more list to maintain and is rebuilt for every candidate twin.
- **Change.** Compare sorted actions with `Action::operator==` (`TurnSolver.h:1101`), or drop the filter and rely on the state key.
- **Removes** about 35 lines. **Play:** viewer menu only; the menu could fold slightly differently, so compare the menus. **Risk** low. **Effort** S.

### TurnSolver_cpp_12y-10. Comments and layout that mislead (docs, low)
- **The free-cast explanation is above the wrong code.** 170365-170373 describes the Maelstrom Archangel choice; the code below it is the planeswalker block. The free-cast code is at
  170484, about 110 lines later, with no comment. Move it.
- **Unit buckets: three numbers, none right.** The census comment says 13 (172548), the table header says 16 (172582), `scripts/turn_census.py:23,57` says 13. The table has 26, matching
  the 26 real sites (COUNTED). Write "one per site" and drop the number.
- **Missing line break after a rule of `=`**, so a heading runs into it: 8 places in the file, for example 172533 and 172906.
- **The "sole caller --validate-line" claim** (169660, 170335, 171107, 171657) is out of date: the viewer's chooser and scenarios call it too (`main.cpp:8389, 12720, 13130`).
  Replace all four by one note at the declaration: "viewer and tests only".
- **History inside the function.** About a dozen comments of 15 to 40 lines retell a report (170289-170357, 170558-170586, 171857 on, 171870-171898). Keep the rule, move the story.
- **Effort** S. **Play:** none.

### TurnSolver_cpp_12y-11. Three settled viewer switches (dead-code, low)
| Switch | Line | State |
|---|---|---|
| `MTG_CHECKLINE_ETB_UNTAP` (default on) | 171857, 172056, 172174 | `=0` only makes legal lines read illegal. Mentioned in one design document, no script or test |
| `MTG_LINE_HAND_CAST_MIRROR` (default on) | 168871 | Same: one document, no script or test |
| `MTG_LINE_COLOR_GATE` (default on) | 167801 | Same; also read with a raw `getenv` instead of `EnvOn` |

- Leave `MTG_SPLICE_PROMPT` (170706): it is a stated way for the user to get the splice question back.
- **Removes** about 25 lines. **Play:** none at the defaults. **Risk** none. **Effort** S.

## Checked and healthy
- **Live-apply scopes** (172241-172326) save and restore every global they set, including on early return.
- **Test seams** (173501-173899, 174176-174390): apart from `RevelationRoundWinStopsForTest`, already reported, every one I counted has a caller in `test/`. They restore what they pin
  on the normal path. They could move to a separate file if the file is split.
- **`BpUnbranchedCanon`, `BpChoiceAt`, `ClassifyBpOccurrence`** (173344-173405): short, single-purpose, shared by both worlds.
- **`ComposeMainSetupPlan`** (174390) refuses anything it cannot map; nothing falls through to a default.
- **The census table** (172581-172838): name and counter sit on one line. A good model for findings 6 and 7.
- **Do nothing.** I found nothing here that removes the pass option.

## Coverage
- **Stretches report 12 did not read closely, in file order:** gaps in 160550-161330; 162806-163418; early `BuildBreakpointKey`; `BpEnumBuildKey`; `BpDeriveContinuationList`;
  the store path of `BpEnumEntryFor`; `BpCanonFront`; `LineSummaryOfPlan`; `BoardActivationIllegalReason`; `CheckLineExact` 168712-172239; 172241-174450. About 10,000 lines; the second
  half starts near 169200.
- **Read in full:** 169226-174450 (about 5,220 lines, comments included), plus 168614-168711 and the setup at 168757-168890 for context.
- **Read outside the range only to check a finding:** `ClearPerGameCaches`, the head of `BoardActivationIllegalReason`, `RitualFloatAmount`, the enumerator's mode table, the verb parser in `main.cpp`.
- **Not done:** decklists are not in the snapshot, so I did not count which decks hold the cards behind findings 2 and 3. `UpkeepResponseScriptKeyOf` (173819) folds only part of each action
  and relies on the menu rank to separate the rest; I did not verify that for main-preparation scripts. No commit history was used.
