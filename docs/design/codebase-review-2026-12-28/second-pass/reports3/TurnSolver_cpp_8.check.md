# Check of TurnSolver_cpp_8x.md and TurnSolver_cpp_8y.md

Every finding was checked against the snapshot. Nothing was built or run, and neither report was edited. Line numbers are `src/ai/TurnSolver.cpp` unless a file is named.

**Result.** 23 findings: 17 confirmed, 6 corrected (8x-1, 8x-4, 8x-5, 8y-3, 8y-4, 8y-6), none refuted. The best one is 8y-1, a real missing entry in a list.

## Corrections that change what to do

### 8x-4. The payer the report asks for is already there
The report says any pair other than the two named ones "is refused at every budget". That is wrong. The gate at 106836-106837 already sends every
subset the flat pool refuses, on a board with a filter, to `SubsetPayableWithFilters` (14035). That function pays each cast in turn on a copy of the board, for any number and shape of
casts (13608 on). The two-card rescue only covers pairs this walk **misses**.
- So the hole is smaller: subsets whose payment the walk cannot find.
- When a payment in the walk fails, the walk is now run again with the line backtracker (13600-13607). This is on by default (`LinePayProbe.cpp:3111`). The rescue
  dates from 2026-12-08 and the line payer from about 2026-12-24 (`LinePayProbe.h:36, 47`), so the rescue may no longer be needed.
- **Better first step:** count how often `existing_filter_uncertain` (106857) still admits a subset, and whether the plan then casts everything. If it never does, delete the
  rescue. Only if it does, try `SubsetPayableAsExecuted`.
- Rated low to medium, not a proven bug. The note about the double use of `hunt_edge_pair` is right.

### 8x-1. The repeated work is real, but the check proposed does not cover the change
- All six board questions are asked inside the per-subset path, and `state` is const. `pool` is `AvailableManaPool(state)` at the start of the function, and I found no later change to it,
  so passing it into the Aura bound is safe.
- **`AuraLineProvablyShort` has a second caller path.** `AuraLineRefused` is also called at 16827, before the sequential walk, where no enumeration exists. The facts must be optional there.
- **The verify flags are not enough.** They count subsets refused although a payment exists. If a cached fact made a ceiling too loose, they would stay silent and only work
  would rise. Compare old and new answers directly in a check run.
- The haste question (106536) is asked only for subsets with a land Aura and no other interaction, so its share is small.
- High is fair only if the instruction count on Beasts and Shrines supports it. Until then: medium.

### 8x-5. Already on the list of decisions waiting for the user
- `RITUAL_SEQ_CREDIT` is in `merged-dead-code.md:273`, and `TurnSolver_cpp_5.md:68` calls it not deletable for the same reason. Only the mode 3 part is new.
- Mode 3 can go: the comment records the same results as mode 2 on every key. Also edit `docs/design/mana-affordability-arc-handoff.md:63`, which lists the values 0 to 3.
- After the deletion, decide what the value 3 means. `seq_mode >= 2` with no `seq_spend` test makes it behave as 2.

### 8y-3. Keep the general half of the tag table
- Lines 111173-111199 tag every action by kind and card. The comment at 101415 gives the purpose: "which option inflates the plan set". That is not a Morph question.
  `flags_a.md:251` keeps `BRANCH_STATS`, and at least eight design documents use it.
- **Safe to delete:** the special probes at 111200-111257 (copy twins, two flips, hand-trail, main 2), about 58 lines. They came from the Morph census (`analysis-Morph.md:812-816`).
- **`sodo_fold`:** the fold it sized does exist (108914), so it can go. It also feeds `aura_calls`, `odo_touched` and `odo_touched_fold`. Remove those and their report line together, and keep `odo_copyfold`.
- `MTG_ORCHARD_PREFIX_CENSUS` is named in `coin-flip-codex-handoff.md:119`, as part of a finished investigation.
- Realistic size: 110 to 150 lines, not 160 to 200.

### 8y-4. Three of the seven are already in the plan
- `HELD_FETCH_CRACK_FIRST`, `BP_DIG_AXIS_FANOUT` and `BP_DIG_SELF_SOURCE` are in `flags_a.md:172`, which `merged-dead-code.md:236` (item 5j) takes over. The new ones are
  `POST_ENTRY_PING_ALL`, `BP_FADE_POST_ENTRY`, `BP_CASCADE_CLAUSE` and `LAND_SIG_COMPLETE`.
- **Missed readers.** `HELD_FETCH_CRACK_FIRST` is also read at 127334, and `BP_FADE_POST_ENTRY` also at 40347. Remove both readers of each together, or the two sites disagree.
- `BP_DIG_HEUR_GATE`, which this report leaves out, is in the same `flags_a` batch. Its on side is the behaviour the user allowed, so dropping only the switch would keep that. The two
  reports should agree.

### 8y-6. Mostly the same as merged item E3
- E3 already proposes one set of board facts per list for `PlanOpensBreakpoint`, which covers the three site-9 scans and `HasTopSpellCastPermission`. A deck constant is a good way to do it.
- **New:** `BpDigFanoutForPlan`, and `cand_mv` at 109409. The table is built on exactly that branch and holds the same value, so the one-line change is safe.
- `BpDigFanoutForPlan` has a third caller, 88126 in the plan apply, on a single plan. Keep a plain version for it.

## Confirmed, with notes

### 8y-1. Confirmed: the strongest finding
- `CollectActivationKeys` lists `figure_two_cost`, `_four_`, `_eight_` and `target_pump_cost` (40273-40276). `CardHasPostEntryActivation` (112586-112673) has none of them.
- Site 9 applies a continuation only to a plan with `bp_choice >= 0` (98265). The comment at 98205 states that there is no greedy fallback. So a plan that is never fanned cannot use the new ability.
- I read all of `DeckUsesSecondMain` against the parameters of Kithkin's thirteen cards. No clause matches, so Kithkin has no second main to rescue the line.
- `PostEntryActivationLive` is true by default (`DecisionProvider.h:6077`), so no provider blocks it.
- **I looked for other gaps and found none that matter.** Assault Formation's grant is also absent, but its `team_pump_cost` already marks the card. Migloz is marked by its oil pump.
  The remaining modes are on lands, or need {T}.
- **Size of the effect.** On turn 2 the line competes with a two-drop, so a gain is likely but not shown. Add a scenario test. Step 1 is two fields; it changes play, so it needs the normal A/B and new ground truth.
- The `analysis-Kithkin.md` play sweep (15 games) did not report it.

### 8y-2. Confirmed, narrow
- 111776-111779 keeps one order above 120 permutations, with no budget test. The count is k! although equal names are not permuted separately (111781).
- For Stuffy Doll the user's order already fixes the grant before the sweeper (111614, `DecisionProviders.cpp:4677`), so only Guilty Conscience with a sweeper opens it.
  Six hand casts including both is rare. Do part (a) and count first.

### 8x-2. Confirmed
Legality on the battlefield, the rank and the mana-creature test depend only on the constant state. "First legal host in the sorted list" gives the same pick as 102985-102997. Two details:
a host with no definition has rank 0 and counts as **not** a mana creature; and with `MTG_AURA_LATE_BIND_RANK=0` all ranks are 0.

### 8x-3. Confirmed
The merged refactor plan (`merged-refactor.md:234`) says to leave the hot body until the shared subset rules are done. The rescue is separate from those rules, so it can go first. Say so when merging.

### 8x-7. Confirmed
`state`, `pool`, `lp_cross` and the arguments are the same at both places, and both overrides only read. The early test runs before any other use, so no refused subset is missed.

### 8x-9. Confirmed; the hybrid risk is latent
I also searched `cards.json` for a hybrid cost on a mana creature, a Treasure maker, a spell-copying creature or an Equipment. Deathrite Shaman is the only one, and it gets no haste credit (24472).

### 8y-5. Confirmed
The two survival loops and the three compaction loops are the same code. The gain is readability: the copies are made only for plans that hold the card, so only Prevent Damage and Slivers pay them.

### 8y-7. Confirmed, latent
`PlanActionMayGainLife` tests no `controller_lifegain_equals_power` and has no token case. Martyr Lifegain holds both Swords and Speaker. Clerics holds the Wardens, the Abbey and Speaker.

### 8y-8. Confirmed
`attach_order_illegal` passes `pl` unmarked at 111491; the other three set `land_decided`.

### 8y-9. Confirmed
`resize(kBounceSearchWidth)` is at `DecisionProviders.cpp:9531`, and the constant also sizes the pin stride (`LandSearch.h:637`) and two arrays at 37401-37402. It goes against the
no-width rule. Counting first is right, because the user's own bounce rule often leaves one candidate already.

### 8y-11. Confirmed
My pattern gives 245 lines in the file; the small difference is the pattern. "Replenish" is compared by name in seven more places in this file (122144-149571) and six in
`DecisionProviders.cpp`, so change them together if at all.

### 8x-6, 8x-8, 8x-10, 8x-11, 8x-12, 8y-10. Confirmed as written
- 8x-6: `EfDevotionTotalTerm` has one caller, and `dev_x` is read only by the print.
- 8x-8: only Surrak and Goreclaw has the parameter in `cards.json`, and the test already requires `c.def`.
- 8x-11: the unrelated statistics flag is shared by three printers (73223, 73528, 102773).
- 8x-12: declared at 105083, assigned at 105151, called only from 105140.
- 8y-10: all three comments sit above the function the table names.

## Not checked
- No performance claim was measured.
- The counts of lines moved or saved are estimates by the authors, except where corrected here.
- I did not follow the cost of the many `ResolveProvider` calls, and I did not replay a Kithkin game for 8y-1.
