# Check of TurnSolver_cpp_12x.md and TurnSolver_cpp_12y.md

Method: each finding was read against the snapshot; counts were redone by script. Nothing was built or run, so every "effect" below is
from reading the code. Lines are `src/ai/TurnSolver.cpp` unless a file is named. None of the 24 findings is already in `out/merged-*.md`
(searched by function, flag and variable name). Two overlap: 12x-8 with the condemnation drop modes, 12y-8 with TurnSolver_cpp_12-4.

**Result:** 17 confirmed, 7 corrected, 0 refuted. The two changes that matter most:
- **12x-2 is not latent.** Blood Sun plays both Diabolic Revelation and Dimir Machinations.
- **12x-3's missing link exists.** Site 9 after a deferred continuation runs with the pre-draw hand bound.

## Corrected

### 12x-2 (two derivation entry points): stronger than reported
- The report found no deck with both halves. `docs/design/analysis-Blood Sun.md:4-7` lists 4 Diabolic Revelation and 2 Dimir Machinations.
  In `cards.json`, Dimir Machinations carries `look_top_target_player_exile_reorder`, one of the three parameters `BpCanonFrontPays` tests in hand (167338-167350).
- So `BpCanonFront` can derive with a Revelation in hand and leave `revwave::g_state.pending` set (no save or restore at 167460-167476; the twin has it at 166857-166866).
- A host clears the flag, enumerates, then reads it (159370-159374, 163312-163316). The enumeration applies plans on copies that reach breakpoints (comment at 166121), so the leak path exists.
- Likely effect: extra Revelation waves whose tranche is empty. That is wasted, budget-charged work (`RevWaveTranche`, 148664) that depends on cache hits.
- **Therefore "byte-identical for current decks" is wrong.** Blood Sun's work units, and so its budgeted play, can move. Treat it as a play change for that deck. Fix the flag first (3 lines); the shared helper can follow.

### 12x-3 (kill list filtered as "old cards"): the nested case is in the code
- The report could not show that a site 9 re-plan runs with a hand bound. It does: `CantripOrderScope _cos` is built at 98551, and the site 9 block at 98700-98760
  (`MTG_SITE9_AFTER_DEFERRED`, on by default, written for Accomplished Alchemist) is in the same scope and re-derives through `bp_searched_plan(9, ...)`, with re-opens after each continuation.
- A pure kill plan has one action. If that is `CastFromHand` of a card held before the draw and the outer plan does not cast it, `keep()` returns false (165605-165619), and nothing restores the full list.
- Limits: only for a plan that targets the second breakpoint; the Combo Off route may find the same kill. No game was shown to lose a turn.
- If it occurs, no budget recovers that continuation, which the project's completeness rule forbids. The 3-line fix is right. Run the suggested trace first.

### 12x-4 (one-off diagnostics): right, except two rows
- Flags, line ranges and "not named in test/, scripts/, tools/" are correct. The total is about 600 lines.
- `MTG_BP_VERIFY_WATCH` and `MTG_BP_VERIFY_STATE_SWAP` each found a real key fault, and the code says so (131849, 131750). They are how a `CONTENT-DIFF` from `MTG_BP_ENUM_VERIFY`,
  which the report keeps, is traced to a field. **Keep these two, or decide deliberately.** That leaves about 470 lines to delete.
- `MTG_BP_DERIVE_HIST` and `_DUMP` work only with `MTG_BP_DERIVE_SLOW_MS`. Deleting them leaves that flag working.
- I did not check the claim that the re-enumeration census misreports Blood Sun.

### 12x-5 (whole switch table compared per key): true, but low until profiled
- 1,229 slots recounted. The compare is one `memcmp` of 1.2 KB; it already replaced a loop that cost 1.8% of one game (164582-164586), so what is left is probably small.
- `ManaPayment.cpp:19117-19122` is the better target: about 154 multiply-mix steps per digest.
- **The report's list of users is incomplete.** Other whole-table readers: 16739, 137807, 137901, `GameEngine.cpp:263`, `BatchRunner.cpp:2579`. Other writers: 88029-88032, 173705-173725, 174322-174330, 174367-174375.
- With about 230 files naming the table, this is M effort for an unmeasured gain. Profile first.

### 12y-2 (activations priced as free): confirmed, with the exceptions settled
- Recounted: 28 enumerator rows, 14 checker rows, 20 modes absent.
- `TapLifegain`, `SelfPing`, `SacLandSearch` and the three `Figure` modes have their own verbs in `main.cpp` (about 3680-3790), so they do not arrive as `act=`.
- Real costs that are charged as nothing: Pyrohemia {R}, Walking Ballista {4}, Heliod {1}{W}, Slimefoot {4}, King Darien {3}{G}{W}, Usher of the Fallen {1}{W}, Essence Depleter {1}{C},
  Scholar of Athreos {2}{B}, Dimensional Infiltrator {1}{C}, Rimefeather Owl {1}{S}, Allosaurus Shepherd {4}{G}{G}, Clue {2}, Oboro {1}.
- Do the missing rows (S) now. Sharing the enumerator's table is a separate step, because its row order sets action order.

### 12y-3 (four payment walks): confirmed, three details
- "Every walk" asks `RitualFloatAmount(s, ...)` is wrong: the filter/untap retry floats no ritual at all, as the report's own table says. The other three do.
- One more difference: the retry charges `full_cost` (172107-172109), so it also ignores a Medallion, a Warchief or a noncreature tax cast earlier in the line.
- The retry runs only with a filter source, a pending land Aura or an ETB land-untapper (171867-171868). The false "legal" from the first two rows is limited to those boards.

### 12y-9 (hand-written action key): the first proposed change would break the fold
- **Do not use `Action::operator==`.** It is the defaulted comparison (`TurnSolver.h:1101`), so it includes `hand_index` and `eval`. A positioned plan is indexed on the hand after the land drop, an
  after-all-casts plan on the hand before it (44601-44605). True twins would differ and the menu would show both again.
- Dropping the filter is sound, because the post-apply state decides, but it adds full plan applies per pair on a menu that is already slow. Leaving it alone is reasonable.
- Pitch is partly covered: `pitch_name` is in the key (172402), only `pitch_slot` is missing. The other four missing fields are as reported.

## Confirmed

| Id | What I checked, and anything to add |
|---|---|
| 12x-1 | All rows read true. The early "illegal" also cancels the land-first retry (168650). Same fault in two more verbs: `sacnamed=` needs a copy on the battlefield although its comment says the line's casts can supply it, and `gyreturn=` cannot see a Haven played with `landafter=`. For `blink=`, only the first copy as target is refused |
| 12x-6 | 166656-166659 saves no channels. 167480-167483 re-derives after `fr_chan.Restore()` and does not set the verifying flag. A shared helper needs a "mute the work counters" option, which one of the listed sites uses (166445) |
| 12x-7 | The test is written twice in the same form (163021, 163080) and once differently. Pins missing from the trial's list: the Champion, Incinerator and reflection cursors, and the bounce pin (compare 97781-97787). `best = cand` at 163155 is dead: every later read of `best` also requires `verified` |
| 12x-8 | Four jobs, as described. The lazy and plain loops differ only in how they store survivors. The drop modes are already on the merged page |
| 12x-9 | `land_pick_index` runs before the action loop for every plan. An early return on `uses_new` keeps the result and the counters, because that reason is tested first |
| 12x-10 | 15 `live` tests, 13 with the same wording. `ap` is read in one expression |
| 12x-11 | Bytes are C3 A2 C2 86 C2 92, a doubly encoded arrow |
| 12x-12 | The caches are cleared per game at 135755-135757, against the comment at 164571. `MTG_BP_NEW_ONLY_MANA` and `BpDemoteCondemnedPlans` exist only in comments. About 290 of 486 lines in the key builder are comments |
| 12x-13 | One code caller (14585), none in `test/`. It keeps `MTG_SITE9_TRACE` working if the trace takes a copy |
| 12y-1 | `act=`, `casttop=` and `castexile=` names go into `spec.casts` (`main.cpp:7162-7164`), and 170652-170656 counts only the hand. One step was left out: `convoke_rank` is compared before the sacrifice count. The comment at 170674 already says this test can fail wrongly for chooser-driven combos, so it must stay an ordering rule, never a gate |
| 12y-4 | 41 kinds against 36 names, 56 modes against 52. `Equip` prints `AttachAllEquipment`, `ActivatePermAbility` prints `Eternalize`. 46 fields written, 21 pins dumped. The per-thread "seen" pair is never reset. The STATE-DUP mark uses the real key, so it is right even where the printed pins are not |
| 12y-5 | 9 lands and 3 Auras: 729 placements, 512 tried, so the third Aura reaches only the first 7 hosts. Also, with 13 or more untapped lands even a single Aura never tries the 13th |
| 12y-6 | 12 sites in this file before the writer, two in `AIEngine.cpp`, all at the lines given |
| 12y-7 | `atkrel::Memo` and `repeatabort::t_mem` are cleared per game (135772, `RepeatAbortClear`) but not in `SwapAll`, and the "left out" comment does not name them. I did not trace whether the observer can write to the second |
| 12y-8 | Eight lookups at the lines given; two prefer `a.def`. Do it together with TurnSolver_cpp_12-4 |
| 12y-10 | The Archangel comment sits above the loyalty block; its code is at 170484. 26 unit buckets against "13" and "16". 8 joined heading lines |
| 12y-11 | All three are on by default, named by no script or test, and used only by the line check |

## Order I would act in
1. The flag leak in 12x-2 and the filter skip in 12x-3: few lines, but both can move play, so test them as play changes.
2. The viewer verdicts: 12x-1, 12y-1 and the missing rows of 12y-2. All small, and no game can move.
3. 12y-4, before the plan dump is used as evidence again.
4. The refactors, after the diagnostics in 12x-4 are gone.

## Not checked
No line was replayed and no profile was taken. I did not verify the estimates of lines removed, or the "Checked and healthy" sections.
