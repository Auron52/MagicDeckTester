# Check of flags_a.md

Read-only check against `build/scratch/review2/tree` (history from the `shrines-rb` worktree). Nothing was built or run.
"byte-identical" is reasoning from the code. Short paths as in the report.

## Corrections that matter before anyone acts

1. **Finding 12: `MTG_GALADRIEL_LAND_TIMING` is not a diagnostic. Do not delete it.** `DP` reads it with default **ON**; the comment calls it "the USER's rule; 24 held-out seeds x 1000: -0.0055 t". It is a per-job slot and `test_galadriel.cpp` names it. Deleting it as a trace would change Galadriel's play.
2. **Finding 5: `MTG_CONDEMN_TRANCHE` (with `TRANCHE_VACSKIP`) is a kept audit tool, not a rejected experiment.** `TS:147974-147990` and `antilife-main-phase-split.md:347-354` prescribe it: when condemnation is wired into a new provider, run its probe with `=1` plus `MTG_TRANCHE_TRACE=1`. `search-recoverability-audit.md:394-399` uses it too. Keep it, or replace that procedure first.
3. **Finding 7: `FIT_GATE_LADDER` waits for the USER.** `fit-climb-fleet-screen.md`, "Open USER questions": (1) adopt `fit_gate: "ladder"` on the 7 TRADE decks? (2) confirm dropping `ladder_rem`. It belongs in finding 9. It is also wired through `ValueArm.h` (sidecar key), `AIE:4017` and `test/unit/test_fit_gate.cpp`, none of which the report mentions. No deck sets the key (confirmed on `shrines-rb`).
4. **Finding 1 misses a seventh flag: `MTG_ACQ_DIG`** (`EF:2572` `AcqDigEnabled`, default ON). It has no caller. `git log -S` ends at the same commit, `1d53c873c`. The USER adopted it on 2026-08-19 for the depth-0 runner (Knights: a Contender dig, then the found Knight cast in the second pass). So the item is not only cleanup: check that the applier still gives that second pass, then delete the reader.
5. **Finding 8: `MTG_BLOODSUN_NO_FAILED_GRIM_BP` no longer controls play.** Its reader is called only at `ExhaustiveKeep.cpp:871`, where it stamps the mulligan journal fingerprint. (`AIE:21` still includes the header.) When removing it, keep folding the literal `"bloodsun-failed-grim-bp-v1:on"`; dropping the fold changes the fingerprint and makes existing Blood Sun journals refuse to resume. Its `=0` arm already restores nothing but the stamp.

## Per finding

**1. Confirmed, incomplete.** The six named readers have no caller (whole-word search of the snapshot). The two untraced ones, `ExecSite8ContInlineOn` and `BpResolveLandEnabled`, also lost their calls in `1d53c873c`. A full scan of zero-argument readers in `src/` finds ten uncalled: these six, `AcqDigEnabled`, and the three N-Z ones the report names. `AIE:6638-6655` does request the second pass for a held drop. The five default-ON flags were adopted behaviour, so the per-game check should come before deletion, not be optional.

**2. Confirmed.** All three arms of `discard_pick_bound.sh` are the same play. `cleanup-discard-measured.md` records its result and says the arms were to be deleted. `wall_probe.sh`: `noderoot`, `screcipe`, `canonall`, `tightrecipe` and `recroot` differ only in dead names, so they are one arm. In `analyze-deck.md` section 5i, steps 1 and 2 are dead, but the two guardrails and the worked example are still useful: delete the steps, not the section.

**3. Confirmed.** `AIEngine.h:430`, `TurnSolver.h:1040, 2430, 5272` read as described; add `TS:140089` ("experimental, MTG_FULL_DEPTH"). The wrong Alchemist file name occurs on 7 lines in `src/`. Not every name in the "check the same way" list was checked.

**4. Confirmed.** V2 returns first in `CastOrderRank`, `CastOrderTierName` and `LandDropCastOrderRank`. Details:
- `AaCastOrderSlotName` must stay as well as `AaCastOrderSlot`: V2's tier names fall through to it.
- If V2's `=0` is kept, its fallback is the generic order, as its comment says.
- The test work is larger than "trimming": `test_accomplished_alchemist.cpp` has order fixtures from about 3446 to 3900 built on these slots. Effort M.

**5. Corrected.** The recorded verdicts and default OFF hold for the rows I read (all except `EQUIP_DRAW_BP_DEFER`'s full block). Changes:
- Remove `CONDEMN_TRANCHE` / `TRANCHE_VACSKIP` (item 2 above). That leaves about 20 flags and about 600 lines.
- `BP_VARIANT_FIRST` is more than 10 lines: `Plan::bp_sched` exists only for it and appears in the comparator (`TS:3863`), copies, a key (`TS:127990`), two diff printers and the host condition at `TS:150124`. The one-line flag removal is safe; removing the field is a separate step.
- `CB_BROWBEAT_M2_RESTRICT` is also read in `GoldFishRunner.cpp:106`, and declared at `DecisionProviders.h:3234`. Both readers must go together, or a main-2 Browbeat is lost.
- `EDF_VAL_RAMP`: delete `test/edf_valtb_ab.sh` in the same commit.

**6. Corrected.** All four are OFF with the call sites given, and deletable. But only three are leave-one-out arms. `HINATA_GAMBLE_LATE` is an order proposal ("the ORDER-side fix for the condemnation root-cause"). It is deletable on its measurement instead: `hinata-cast-order.md:184` has it worse in most cells (+9, +2, +71, -2, -6, -13). The code comment at `DP:20062` still says the order is "pending the USER"; correct it in the same commit if the 2026-10-14 ruling stands.

**7. Corrected.** `ESC_SINGLE` (environment route), `ESC_JUMP` and `ESC_PREDICT` are research-only and their scripts are in `attic/`. Two cautions:
- At least ten shipped sidecars set `escalation_cap`, so the single-pass block is live for them. Only the environment side of each `eff_single_*` choice may go. `ESC_SINGLE_BOUND` / `_WARM` are read on the shared path too, and `g_probe_leaves` is also used by `MTG_ESC_TO_TRUST` (comment at `TS:156307`).
- The `FIT_GATE_*` part is wrong as advice (item 3 above). `ladder_rem` can go once the USER confirms; the doc calls it "not a usable shape".

**8. Corrected.** 40 of the 42 have a live reader with default ON as claimed; the batch idea is sound. Exceptions:
- `BLOODSUN_NO_FAILED_GRIM_BP`: item 5 above.
- `FILTER_FEED_STRICT` is set through its slot in `test_mana_payment.cpp:549-632`, including an off arm, so it does need a fixture change. The report's "named nowhere in tests" test looked for `MTG_X` only. Tests use `heurarm::X`. Counting slot names, unreferenced booleans are 461 ON and 396 OFF, not 513 and 431.
- Second read sites not listed: `DOMAIN_WIDEN` also at `TS:4284`, `HELD_FETCH_CRACK_FIRST` also at `TS:127334`.
- Not bug fixes, but measured policies: `EQUIP_INERT_FOLD_GREEDY` ("a playout-POLICY change"), `HINATA_SRC_TIEBREAK`, `ET_CHAIN_DISCARD` (a discard order), and the two Heroism flags, besides the two the report names. Discard and tap policy is USER-owned, so removing the off side is fine only as "the adopted choice is final".

**9. Confirmed, with three edits.** All flags I looked up (57 of the list) default OFF; the Critter, Bruna and Equipment document quotes check out. `GALADRIEL_CRACKLE_HELD` is really `GALADRIEL_SCRY_CRACKLE_HELD`.
- Add `FIT_GATE_LADDER`.
- `DONATE_PUTBACK_BUCKETS` can be reconciled now: `donate-keep-buckets.md:100` marks it "OFF (superseded by the two rows below)". It moves to the deletable list, in line with the first review.
- `HINATA_ALL_MAIN2` is already answered in the doc: "stays off: all-main-2 measured worse" (`hinata-cast-order.md:12`). It was USER-requested, so report that rather than ask again.

**10. Confirmed.** All six default OFF, each comment says what the report says. `EDF_ETB_CREDIT` is an uncached `EnvOn` at `TS:55264`, evaluated only for cards with `etb_untap_lands`, so the cost is small.

**11. Corrected.** As a "decide each" list it is useful, but several entries are mislabelled:
- `FLOW_SCARCITY` is default **ON** (inert unless `FLOW_ORDER` is on).
- `NO_CANTRIP_FIRST` is the off switch for a **live** rule: `CantripFirstEnabled` returns `force || g_searched_play` (`TS:43484-43487`). Deleting both variables is safe; deleting the function is not.
- `BP_PARTITION_CANTRIP` is named in two unit tests (`test_observed_continuation.cpp`, `test_passive_bp_records.cpp`), so "named in no test" is wrong for it.
- `FLOW_ORDER` does have a verdict in its comment: both arms measured worse, kept because the mechanism is "cheap to re-test".
- `DONATE_SOLVE_MEMO_64K` also has one: saves 1-2% CPU, keep the default.
- `EQUIP_LOG_TRUTH` changes no play, only a false log line. That is a bug fix to adopt, not a delete candidate.

**12. Corrected.** Item 1 above. Also `DBG_MULTI`, `DBG_ORDER_PROBE`, `BLOODSUN_WIDE_DIAG`, `BLOODSUN_X_DIAG` are integer knobs, not booleans. `DBG_MULTI` is named in a unit test and several design documents, and `DBG_SEQ` in many documents: these two are general payment traces, so keep them. The other eleven look like one-incident traces.

**13. Corrected.** The "default 0 = experiment" group is right as a description, but two need a decision, not a deletion:
- `BP_NSKIP_GLOBAL` is a sound skip (its comment gives the argument and a verifier), measured a "DUD on Snow". CLAUDE.md says sound collapses are kept, so decide adoption. It is also limited to unlimited-budget play, which the "no unbudgeted-only changes" rule asks to fix or justify.
- `BP_CONDEMN_ACTIVATION` mode 1 is the USER's own rule ("only ... the same ability from an identical card"). Ask before deleting. `scripts/turn_census.py` names both.
- `DECISION_WORK_X` at `mullgen.sh:709`: confirmed.

**14. Confirmed.** The first check is worth having: my version found `ACQ_DIG`. The second, matching whole files, gives no false positives: 1,229 slots, and the only ones unused outside `HA` are the three already in the first review. It cannot see a slot whose only use is an uncalled reader, so both checks are needed.

## The numbers

I recounted: 1,720 names mentioned, 1,649 quoted, 829 ON, 546 OFF, 513 / 431 unreferenced. All match, subject to the slot-name point under finding 8.

## Not checked

The line-count estimates; every off branch in finding 8 (I read about 15 of 42 comments); about a third of finding 9's rulings; the bodies of the eleven remaining traces in finding 12; the 17 Goblins constants.
