# Check of DecisionProviders_cpp_6.md

Read against the snapshot only; nothing built or run. Line numbers are `src/ai/DecisionProviders.cpp` unless a file is named.
READ = read in code or docs. INFERRED = reasoning, not tested.
The snapshot export has no `test/scenarios`, `decks/` or `references/`. For the levers in finding 3, their pair/fuel folds and the
`MTG_LEGACY_BLOODSUN_*` names, I also searched `test/scenarios` and `decks/` in the shrines-rb worktree: no hits.

| Id | Verdict | In one line |
|---|---|---|
| 1 | confirmed (latent) | Key gap is real; no observed wrong game |
| 2 | confirmed | Also contradicts Donate's own order document; one escape exists |
| 3 | corrected | Table mostly right; three entries need moving |
| 4 | confirmed | |
| 5 | corrected | A later USER rework is in a document the report missed |
| 6 | confirmed, with a memory caveat | |
| 7 | confirmed | |
| 8 | confirmed | |
| 9 | confirmed | |
| 10 | confirmed | |
| 11 | confirmed | |
| 12 | corrected (small) | Compare count overstated |
| 13 | confirmed | One more stale line found |
| 14 | confirmed | Counts partly rechecked |
| 15 | corrected (small) | The census does not add the `ez_look` work by default |
| NEW | - | Two Blood Sun tests compare a round number with a turn sequence |

## 1. Confirmed, as a latent defect
- READ: `BuildBreakpointKey` (`TurnSolver.cpp:163523`) folds `EnumerationContextKey`; only Gods overrides it. `FoldPhysicalCards`
  (`:131827`) folds root-open and finite-budget bits, not the root turn, the root's Blood Sun or the root's tutor.
- READ: `BpEnumEntryFor` serves hits across decisions. The epoch scope `MTG_BP_ENUM_EPOCH` is off by default (`:164512`).
  The `HandHoldsPackageTutor` refusal guards only the enum memos (`:132571`, `:132872`), not this cache.
- A shorter first test than a full A/B: run the same Blood Sun games with `MTG_BP_ENUM_EPOCH=1`. That stops cross-decision hits,
  but it also changes units, so use `MTG_BP_ENUM_VERIFY` to show that list content differs.

## 2. Confirmed, with three additions
- READ: `:90085-90103` has no budget test, and `TurnSolver.cpp:129574/129600` skip the land. Costs in `cards.json`: Illusions {3}{U}, Persecutor {2}{B}{B}.
- **Stronger evidence:** `docs/design/donate-cast-ability-order-2026-12-10.md:60` says "A land drop may precede a cast when its mana is needed",
  and `:38-41` warns against deleting either the early or the late land line. The current code deletes the early one.
- **One escape:** the refusal needs an UNTAPPED blue source, so once blue is spent the land returns at a later re-enumeration. The loss is
  therefore for a play that needs the extra land's mana in the same payment, as in the report's four-drop example.
- **Search and playout disagree:** `GreedyLandHonoursOffer` returns `DonateT1IslandPonderOn()`, off by default. So the greedy land choice
  (`LandPlay.cpp:538-544`) may play the land that the search refuses.
- The existing test (`test_donate_buckets.cpp:552`) uses Polluted Delta with no blue source, so it cannot catch this.

## 3. Corrected
Off/on status and readers checked for every row. Three corrections:
- **`MTG_MAZE_ACTIVATE_FIRST` is not "deletable now".** The cited line `analysis-Maze's End.md:891` sits under the heading "Coordinator defaults
  (each a default, USER sign-off pending)" (`:887`), and the code comment says "until measured and adopted by the USER". Move it to the waiting list, with a recommendation to delete.
- **The three Talon variants do have a recorded result.** `analysis-Maze's End.md:4154-4155`: "None / at most one / 'effective' readings ... all measured worse
  (+17 / +6 / +10)". They are measured rejects, though that list too is headed "USER sign-off pending". They test the USER's own wording, so report the numbers when deleting.
  Tests to edit: `test_mazes_end_p5.cpp:321, 425-444`.
- **`MTG_DONATE_T1_ISLAND_PONDER` also has a record:** `analysis-Donate.md:1157` onward, ending "Keep the T1 and bucket restrictions DEFAULT OFF". Its fate follows the keep buckets.

Smaller points:
- `MTG_LEGACY_DONATE_SEARCH` feeds six levers through seven readers, not five. All six were adopted together (`analysis-Donate.md:2284`).
- `MTG_DONATE_PUTBACK_BUCKETS` is already named in the first review (providers.md, "Drafts parked"; README section 5 says Donate's old bucket switches are deletion candidates). Its code comment still says "pending the USER".
- `MTG_BLOODSUN_PLAN_PRICE`: delete only the Blood Sun override. The hook is live for Shades (`:30468`) and also gates the package and extort prices in `TurnSolver.cpp`.
- Four rows have unit tests that arm the off side, beyond the one the report names: `test_lhc_rules.cpp:215, 236, 425`, `test_shadowborn_int9.cpp:162`, `test_mazes_end_p5d6.cpp:159`.
- `MTG_BLOODSUN_LOTUS_SAC_MANA3`: confirmed that all five helpers are reachable only with the flag on.

## 4. Confirmed
READ `:87236`, `:87272`, `:86097-86141`. `RevelationXAdmitted` false leads to a plain `continue` (`TurnSolver.cpp:52248`) without setting `revwave` pending, so no later wave restores that X.
A search of `docs`, `.claude`, `scripts`, `test` and `tools` finds no mention of the Ulamog or refined-X flags.

## 5. Corrected
- COUNTED: 15 on/off flags and one number, all off. Correct.
- **Missed document:** `docs/design/analysis-Blood Sun.md:323-387` ("B12-bis", USER 2026-11-22) holds the V2 specification. It says DROP / BOARD / TW_ANY
  "are superseded (TW_ANY's only evidence was clairvoyant)". So "amended + LATE" is the comparison arm of an unfinished test, not an equal finalist.
- **State of the test:** `handoff-bloodsun-2026-11-22.md` (last lines) says the batch died: d5 results for 333 games per arm remain in `build/scratch/bloodsun/b12bis/`, d3 is partial.
  The next step is to finish those cells, then the d8 b0 recovery, then ask the USER.

## 6. Confirmed, with one caveat
- READ: the inner hash already mixes kind, name, hand slot and sacrifice source, and `Plan::operator==` is memberwise, so the land is compared. Comparing the sink is required, as the report says:
  two blanked plans can match while different cards carried the count.
- **Memory caveat:** `reps` keeps a full Plan per class and is freed per string bucket today. With one global map, all of them live at once. The comment at the top of the function records a
  1.2 GB peak from per-row copies. Group rows by the hash first and process one group at a time, or keep a row index and rebuild the copy on demand.

## 7. Confirmed
READ: four references, none in `ClearPerGameCaches`. `BoardHash` covers hand, library order, graveyard and turn, and the key adds the seed, but no job identity. On for Wellwisher Elves, off for Elves (`:88288`).

## 8, 9, 10. Confirmed
- 8: the four land formulas, the three field-by-field cost sums and the mixed Fastbond reads are as described.
- 9: twelve legacy names, ten of them pairs, and no slot in `HeuristicArm.h` for any of these switches. The three tests are in `test_bloodsun_userprune.cpp:136, 667, 669`.
- 10: `DonateBucketRank` reads `FetchFirstOn()` with no keep-bucket test, and it runs by default through `PutBackRanking`. The document's "Inert while ..." is wrong; the same "under MTG_DONATE_KEEP_BUCKETS" wording is in `HeuristicArm.h`.

## 11. Confirmed
Ties at 20 (three cards) and 40 (three cards), live for Wellwisher Elves. The order is the USER's to change.

## 12. Corrected (small)
The deck and ability tests run before the string compare, so a lookup compares roughly 16 names or fewer, not 25. The label is built on every engine-judged arrangement (`:88848`), and all candidates are copied up front: both correct.
`ElvesOrderPays` also has direct tests in `test_elves.cpp:1481-1617`, which would go with it.

## 13. Confirmed
All seven places read. One more: the Elves ladder comment's rung 5 says "no rung pays: the list order", but the hand walk takes the comparator's order and the engine judge takes the fewest drops.

## 14. Confirmed
Rechecked: 375 lines with `static_cast<std::size_t>`, 13 discard-ranking calls, and lengths 584 / 331 / 321 / 304 / 225. `Retain`'s 325 was not recounted.

## 15. Corrected (small)
`ez_look` is already true before combat because `MTG_ELVES_EZURI_COUNTS` is on by default, so the census adds that work only with the lever off.
`MTG_ELVES_ORDER_TURNS` and both `_DISCARD_FAN` flags do change play, as stated. The fan flags are the documented method for the discard evidence runs, so keep them.

## New: two Blood Sun tests compare a round with a turn sequence
- READ: `DecisionRootTurn()` is `state.TurnSeq()` (`TurnSolver.cpp:4714`), that is, `turn_number` plus extra and free turns taken. `RevelationPriorityPackages` (`:85906`) and
  `RevelationXAdmitted` (`:86117`) compare it with `s.turn_number`. `OffersCastNow` (`:87288`) uses the right accessor, `DecisionRootNominalTurn()`.
- INFERRED: the test is right only while no extra turn has been taken before the root. When the decision is itself in an extra turn, a further extra turn of the same round no longer matches, and an extra turn of a later round can match by accident.
  Blood Sun's plan is an extra-turn chain, so this is reachable.
- **Change:** use `DecisionRootNominalTurn()` in both places. Two lines. May move Blood Sun play (package order and X values). Risk low, effort S plus an A/B. Do it together with finding 1, whose digest needs the same facts.
