# Check of mana.md

Short names as in the report: MP = `src/ai/ManaPayment.cpp`, MO = `ManaOracle.cpp`, LP = `LinePayProbe.cpp`,
SE = `src/core/SpellEffects.cpp`, TS = `TurnSolver.cpp`. READ = seen in the code, COUNTED = grep. Nothing was built or run.
All 13 items were checked. None repeats the first review. No item was refuted; nine need a correction before anyone acts on them.

| Id | Verdict | Short reason |
|---|---|---|
| 1 | corrected | Key holes are real; no wrong result is shown. Medium, not "fix first" |
| 2 | corrected | Counts hold; step 1 must not carry the payment-variant half into the provider |
| 3 | confirmed | One reader, off, no script; two more documents mention it |
| 4 | corrected | The snapshots are of two kinds; one plain "union" struct is wrong for both |
| 5 | corrected | Redundant copy is real; one early failure exit was missed, and seven attempts is a ceiling |
| 6 | corrected | A sixth pool exists, the best one; only four are the same class |
| 7 | corrected | True, but the sibling report perf_hot-9 has it with a better first step |
| 8 | confirmed | Fields, scopes and hidden order all as stated |
| 9 | corrected | `MTG_COLOR_SEQ` has a third site; other rows hold |
| 10 | corrected | The viewer also runs the "checking" half; helpers above line 1343 are shared |
| 11 | corrected | Counts reproduce; the example switch has a second reader |
| 12 | confirmed | Sizes hold; the fed-filter branches differ in what they yield |
| 13 | confirmed | Counts reproduce |

## mana-1. Corrected (severity and proof)
- Confirmed, READ and COUNTED: `g_scripted_tapmode` is read at SE:5035 and 8174 and in MP, and appears in neither
  `ManaCacheKey`, `PayContextDigest` (MP:19077-19125) nor `CtxDigest` (LP:2144-2177). The same holds for the four `t_wf_*` flags.
- (a) Audit only: mode 1 is emitted at TS:118944-118976 under `UnprunedGate::TapReserve`, off by default. **Add:** recorded
  TapReserve measurements were suspect for another reason too. `docs/design/searched-choice-audit.md:167-181` says the executor had no
  pin for the mode. That pin exists now (`ContPinScope.h`, `AIEngine.cpp:867`).
- (b) Possible, not shown. A stored refusal comes from the line search (`Dfs`), which also enumerates other payments of each cast, so
  the mode matters only where the mode's payment is one the enumeration lacks. That can happen: the enumeration skips sources whose
  route is `SacAction` (in the `GenEnum` constructor). Part of the state is already in the key: modes 4 and 7 set
  `GameState::scripted_early_ondemand_crack` (TS:88245), and the memo compares whole boards.
- **Where to fold it:** `PayContextDigest` also keys the refine memo (MO:4277) and the second-tier mana cache (SE:6803), so one fold covers
  those. Fold only non-zero values, so other decks keep their keys.
- Rank it medium: an S-sized correctness fix to confirm with the two verify switches, not a known wrong result.

## mana-2. Corrected (scope of step 1)
- Confirmed, COUNTED: 19 + 9 Worldfire name tests, 41 switches all default on, 28 in no unit test, 16 trial set-ups, 759 lines.
- **The missing rule.** Some of these blocks are the paying half of searched plan variants (`tapmode_choice` 2-8, built at TS:117300-117740).
  The USER ruled on 2026-12-16 "we should not be branching on mana". Moving that half behind a provider hook would keep the
  branching. Decide the variants first (TurnSolver_cpp_9 item 1). Step 1 should move only the blocks with no variant behind them.
- "Makes the oracle agree with the payer" is too strong for MO:2780-2826 and 5741-5765. READ: they widen which extra taps the oracle
  enumerates; they do not accept a payment it could not make. The maintenance objection stands.

## mana-3. Confirmed
- COUNTED: 150 MP, 4 `ManaPayment.h`, 6 TS, 4 GameEngine, 3 AIEngine, 1 `ManaOracle.h`, 2 tests = 170. The only non-pass-through use is
  MP:1808, behind `s_legacy_cco` (MP:1802, default off).
- Minor: besides `post-breakpoint-search.md`, `analysis-Selesnya Lifegain.md` and `trailing-activation-payment-hole.md` also name it.
  exec_vs_rollout.md:180 notes this argument is the only difference it found between two payers, so the deletion helps there too.

## mana-4. Corrected (design)
- The table is right for every row I read (MP:3916-3943, 11139-11182, 16517-16562, 16642-16673, 16730-16768, `DamageEvents.h:829`).
- **The rows are not one thing.** Five undo a FAILED payment, where no permanent has left, so the compact `PermPaySnap` is enough.
  `PayAttemptSnap` and `PayRefineSnap` undo a SUCCESSFUL one. The first copies the whole battlefield on purpose: its comment
  says a successful attempt may have sacrificed a source. The second stores only the graveyard's size.
- So use one field list with two battlefield modes (compact and full). A single compact struct would break the pain-aware payer; a
  single full one would slow the hottest path.

## mana-5. Corrected
- Confirmed: the failure path at MP:4623-4636 restores every field `held_attempt` restores except `available`, and more (energy, kept
  `{C}`). Only Deathrite's tap touches the graveyard inside a solve (MP:742; SE:8120), and one card has the parameter.
- "No top-level failure exit before the snapshot" is wrong: MP:2115-2125 returns false earlier. It is harmless, because it runs only on
  oracle threads, nothing is tapped yet, and it restores all the floating pools itself.
- "Up to about seven" is a ceiling. The seven call sites include seed-split and Spirits-only ones; the common one runs only when
  `rmask != 0`. Expect the gain mostly from the graveyard copy at MP:3935, which every payment makes.
- Keep the outer snapshot when `dmg_events_armed`: `PainAwarePay` (`DamageEvents.h:1345`) may restore a paid board between tries.

## mana-6. Corrected
- **Missed:** `PayScratch` (TS:1531) is the original; the comments on `RampScratch` and `OracleScratch` name it. It loads through
  `LoadPlanState`, not a plain assignment. Start the shared class from it.
- Same class: `PayScratch`, `RampScratch`, `OracleScratch`, `Scratch` (the last without the copy). `GenSlot` is a stack whose boards are kept
  after the next is leased, and `t_rb_pool` is indexed by line step. Those two can share storage but not a scoped lease.
- The four `make_unique` sites run only when a crackable source is ready (after the exit at MP:14788), and three need further conditions.
- The library trap in the first review's performance 1 applies: some payment code reads the library, so "do not copy it" cannot be the
  default for every user of the class.

## mana-7. Corrected (duplicate of a sibling report, order of work)
- True as read: the provider name is compared before the cost and the paying card in most blocks (first at MP:14026).
- perf_hot-9 proposes the same guard and, first, an `operator==` for literals that checks length: one place, no call sites. Do that first.
- The guard is byte-identical: variants 6 and 8 are emitted only under Worldfire (checked at TS:117405-117465), and the two plan recognisers
  (MP:18448, 18483) test the provider.
- COUNTED: 136 `m_name == "` plus 5 `m_name != "` in MP, which gives the reported 141.

## mana-8. Confirmed
- READ `ManaPayment.h:1236-1254`: `LineUnpaidCostScope` resets the has-acts flag, reducer credit, both noncreature fields, keep bound and
  sequence. It does not touch haste takers, "opens unseen" or the carried flag, so a nested walk inherits those three unless it binds them.
- The open note at SE:7493-7498 says either the payer context or the plan traits alone removes the 40 hits. It fits the claim, but does
  not prove these fields are the cause.

## mana-9. Corrected (one row)
- **`MTG_COLOR_SEQ`:** also delete the use at MP:9547 and what then becomes unused: the `prod` sum, and `prod_mv`
  (`ManaPayment.h:847`, MP:9308, 9324, 9546; no other reader). The document kept it on purpose ("Kept default-off rather than deleted ... so its
  measurement is reproducible"), which is an agent's choice, not a USER decision, so deletion is fine. Update that paragraph.
- **Double switches:** three are pairs as described. The fourth (MO:4346) pairs a switch with a number: `MTG_PAY_REFINE_MEMO_CAP=0` gives
  the same 8192, so it is deletable too.
- **TEMP DIAG:** confirmed. The prints at TS:78139 and 78154 also use bare `std::getenv`, so `MTG_TAPDBG=0` turns them ON, against the flag
  convention. `manual_tap_check.py:553` reads only "tap" lines from real payments, so the deletion does not affect it.
- Test-only wrappers and `NoteHiddenEvent`: confirmed (`HumanPreTapFaces` appears in `main.cpp` only in a comment).

## mana-10. Corrected (the boundary)
- **Missed user:** `AuditLine` (MO:9003) is called by the viewer's line validation (`src/main.cpp:8529, 8548`) with no `MTG_MANA_ORACLE`. It
  answers "can the search find this line". So the second file is "audit and viewer", not audit only, and must stay linked in `mtg`.
- Refine code uses helpers defined above MO:1343 (`CoversBoards`, `ClassKey`, `ResClassKey`, `AttachedKey`, `KeyedApart`; COUNTED in MO:1343-4350).
  They need a shared header, as well as the thread-locals the report names.
- COUNTED: 57 distinct `MTG_ORACLE_*` names in MO, not about 70 (66 in all of `src`).

## mana-11. Corrected (example)
- 238 and 176 reproduce exactly.
- `MTG_ENERGY_REFUND` has a second reader at SE:8134 (the cache replay half). Deleting only the MP one leaves a switch that turns off
  half of the fix. Rule for every batch: search all of `src/` for the name, not the six files.

## mana-12 and mana-13. Confirmed
- MP:3825-3895: the ramp branch adds every colour in `produces` and accepts "any"; the any-colour branch adds one unit of the needed colour
  and skips "any". The feed steps between are the same. Share the feed, keep two yields.
- Comment counts reproduce (4,542 of 19,252; 1,618 of 9,161).

## Effect on the suggested order
1. mana-3, mana-5 (with the armed-board exception) and mana-9 first: byte-identical and independent.
2. mana-1 next, with its verify runs. 3. mana-6 built from `PayScratch`. 4. Settle the Worldfire variants before mana-2 step 1.

## Not checked
The claim that no function in the three files is unused (I did not repeat that count), the "9 / 6 / 7 / 6 / 1" binding counts in mana-8 site by
site, and every `MTG_WF_*` block's behaviour. No cost was measured.
