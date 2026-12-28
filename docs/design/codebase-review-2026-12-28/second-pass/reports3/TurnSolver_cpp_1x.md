# TurnSolver.cpp, lines 1-14537: the stretches the first reviewer did not read closely (first half)

Read-only review of the snapshot. Nothing was built or run. Lines are `src/ai/TurnSolver.cpp` unless a file is named.
**READ** = seen in the code. **COUNTED** = by grep or an inline script. **INFERRED** = my reasoning, not reproduced.

**In short.** No rules error and no wrong play found. The most useful item is a rule of yours that does not apply to ten kinds of
activation, so their continuations are always searched again. Next are one finished speed-up that was left switched off, and several
diagnostics that print nothing, or too little, when used as documented. The lazy plan lists (5736-6720) are sound but need tidying.

## Findings

### TurnSolver_cpp_1x-1. "Only new options at a breakpoint" never applies to ten activation kinds -- inefficiency
- **Background.** `MTG_BP_NEW_ONLY` (your rule, on everywhere) drops a continuation that only repeats what the plan could already do.
  For abilities it compares against a list of activations available at the start, built by `BpAvailablePermAbilityModes` (7967-8142).
- **READ, COUNTED.** `PermAbilityMode` has 55 real values; that function never sets a bit for 13 of them. An ability with no bit is
  missing from the list, so 165654 reads it as new every time and keeps the continuation.
- Three of the 13 do not matter here: `UntapLand` is offered only to a human player (60229), and `TurnFaceUp` / `TurnFaceUpLate` are flips.
- The other ten: `FadeSaproling` (Saproling Burst), `TapSubtypeSteal` (Captivating Vampire), `TapSubtypeLifegain` (Ancestor's Prophet),
  `TapSacTransform` (Westvale Abbey), `SacTutorTop` (Sterling Grove), `SacNamedTutorPut` (Shadowborn Apostle), `FreneticStack`
  (Frenetic Efreet), `TavernFlip` (Tavern Scoundrel), `TransformSelf`, `TapPing`.
- **It errs on the safe side:** no line is lost, only repeated. `analysis-Vampires.md:723` records this for two of the modes. I found no
  such note for the rest, and the comment at 40895 says there is one key per activation the enumerator would emit.
- **Change.** Add the missing bits one mode at a time, copying the exact conditions of the emitting block. Start with a mode whose deck
  shows a high `kept_act` in the existing `bp_newonly` statistics line (printed at about 2846-2858). A bit that is set too freely **would**
  drop a real line, so each needs a test: source tapped, sick, short of counters, no target.
- **Play** can move at a finite budget. **Lines** about 5-10 per mode. **Risk** medium. **Effort** S per mode.
- **Not measured:** how much work this is. Read `kept_act` first; if it is near zero for a deck, skip that mode.

### TurnSolver_cpp_1x-2. The same ability list is written three times, and has already drifted -- refactor
- **READ, COUNTED.** The "which ability has which cost" table exists at 7972 (32 rows), 40244 (37 rows) and 59772 (28 rows).
  Each is followed by its own chain of special conditions, and the comments ask people to append "in the same order in all three tables".
- The order already differs. `TapTargetPump`, `TargetPump`, `TapFight` and `CounterDestroyArtEnch` are table rows at 40244 but separate
  blocks at 8085-8130. `SacTutorTop` is in the second table only, which is one of the gaps in item 1.
- **Change.** One table of (mode, cost member) and one `AbilityOfferedNow(state, source, mode)` for the shared conditions. Keep the
  payability test with each caller: the first tests colours and the second only totals, on purpose. Site-9 keys depend on table
  position (40330), so key them by mode value instead; keys only need to differ from each other.
- **Guard.** The two assertions at 7893 and 7895 name single modes, so a new mode past 63 would not be caught. The enum
  already uses 56 of the 64 bits. Add a `kCount` entry and assert on that.
- **Lines** about -120. **Play** should be byte-identical; check with smoke. **Risk** medium. **Effort** M. Do it before item 1 if both are wanted.

### TurnSolver_cpp_1x-3. Every permanent is tested against every ability, plain lands included -- inefficiency
- **READ.** For each permanent we control, `BpAvailablePermAbilityModes` checks 32 optional costs and then eight more parameters. The
  caller (40902) builds the mana pool first, even when nothing on the board has an ability. A share between sibling plans already exists (86598).
- **Why it may matter.** A comment at 40915 records that looping over the resulting bits alone cost 1.03% of all instructions in
  generation. That loop was fixed; the table scan that feeds it was not. The gain is **not measured**.
- **Change.** When a card definition is loaded, store one 64-bit mask of the abilities it has at all. Skip a permanent whose mask is
  zero, loop only over set bits, and build the pool on the first permanent with a mask. `CollectActivationKeys` can use the same mask.
- **Play** byte-identical. **Lines** about 30. **Risk** low, if the mask covers the out-of-table abilities too. **Effort** S-M, after item 2.

### TurnSolver_cpp_1x-4. An exact ordering speed-up is finished, tested and switched off -- inefficiency
- **READ.** `PbLazyIndexOrder` (6557) sorts every entry of a lazy list and does two position lookups per comparison.
  `PbLazyRunOrder` (6575) sorts whole runs and expands them. It gives the same order by construction, a unit test compares the two
  (`test_triad_permissions.cpp:3463`), and `MTG_PB_LAZY_RUN_ORDER_VERIFY` compares them live.
- `MTG_PB_LAZY_RUN_ORDER` is off (6657) and called an "exact ordering experiment". The only record I found is
  `triple-viewer-readiness-integration-20261215-codex.md:65`: "default OFF remains OFF", with no measurement and no reason.
- **Change.** Time it on one game with large fans (Triple Triad or Niv-Mizzet). If it is not slower, make it the only route and move
  `PbLazyIndexOrder` into the test helper. If it is slower, delete the run version. Both flags go either way.
- The comment at 6581 justifies it by "Locate's linear block scan". `Locate` is now a binary search (6171-6184), so the gain may be smaller.
- **Play** byte-identical. **Lines** about -20 either way. **Risk** low. **Effort** S.

### TurnSolver_cpp_1x-5. Diagnostic switches that print nothing on their own -- tests and tooling
- **READ.** These switches collect data, but only `RolloutStatsReporter` prints it, and that returns at once unless `MTG_ROLLOUT_STATS`
  (or the turn census) is on (2429): `MTG_BF_CENSUS`, `MTG_DEDUP_CENSUS`, `MTG_NOWIN_VERIFY`, `MTG_BP_CONDEMN_WHYNOT`,
  `MTG_BP_PATHDEP_PROBE`, `MTG_BP_CASTSET_PROBE`, `MTG_FREE_EQUIP_DIAG`.
- It has already caused one false reading. `slow-rollout-tail-and-the-uncharged-greedy-walk.md:300` records that `MTG_BF_CENSUS` alone
  read as "0", "indistinguishable from this deck has no greedy walk".
- `MTG_NOWIN_VERIFY` matters most: it is a soundness check whose "UNSOUND" line stays hidden. It also reads as a pass.
- **Change.** Print each switch's block when that switch is on, whatever `MTG_ROLLOUT_STATS` says. Smallest version: print one warning
  at start when one of the seven is on without it.
- **Play** byte-identical. **Lines** about 20. **Risk** none. **Effort** S. It fits the split proposed in `TurnSolver_cpp_1-5`.

### TurnSolver_cpp_1x-6. The "units spent after the budget ran out" figure misses the bulk charges -- bug (statistics only)
- **READ.** `ConsumeAt` (2286) counts a unit charged after the budget is spent. `ConsumeAtN` (2405), its bulk twin, does not. The rest
  of the two bodies is the same eight lines.
- Missed charges: enumeration (102725, 102731), plan price (123390, 123655, 129002), Aura route (5065) and cache hits (5050, 5052). The
  printed share (3259) divides by a total that includes them, so it reads too low on decks with large plan lists.
- **Change.** Make `ConsumeAt` call `ConsumeAtN(budget, site, 1)` and put the counter there, adding the billed amount.
  Check that an inlined call costs the same: this is the hottest charge site.
- **Play** byte-identical. **Lines** about -10. **Risk** low. **Effort** S.

### TurnSolver_cpp_1x-7. Three ways to unpack a lazy list, with different memory accounting -- refactor
- **READ.** `PbLazyMaterialize` (6322), `CandSeq::Materialised` (6480) and `PbLazyMaterializeOrdered` (6690) do one job. The first two
  build three fan kinds by copy, because assigning into an empty plan can leave larger string buffers, and the plan cache prices buffer
  size (6350-6352). The third has no such branch, and in the first two the other seven kinds still use assignment.
- The kind test is written out four times (6348, 6354, 6488, 6496). A new kind has to be added to each by hand.
- **I found no wrong result.** The ordered version feeds `FSLineWin`; I did not find its list being cached. The risk is a later kind or
  a later cache.
- **Change.** One `BuildEntry(layout, fan, k)` that always copies then edits, and one unpack function taking an optional order. Name the
  difference at 6500-6505, where a prepared-action row is copied again to trim its buffer: it looks deliberate but has no reason written.
- **Play:** using the copy route for all ten kinds can change what the cache admits, so treat it as play-moving for fan decks. Merging
  the code while keeping today's kind list is byte-identical. **Lines** about -40. **Risk** low, then medium. **Effort** S-M.
- With it, replace the hard-coded `10` at 6332-6339 with a kind count. An eleventh kind would be reported as put-back.

### TurnSolver_cpp_1x-8. Counters that are written and never printed, and logs nobody asked for -- dead code
- **COUNTED** over every counter declared in 1-9120.
  - `cachecharge::g_replays` (4812; written 5039, 132116), `g_replay_refused` (written 5022, 132108): no reader. `g_replayed_priced`:
    never written or read. **Delete.** This corrects `TurnSolver_cpp_1-6`, which proposes gating `g_replays`.
- **New sites of the known "ungated shared counter" pattern** (`TurnSolver_cpp_1-6`):
  - `pblazycands::g_lazy`, `g_avoided`, `g_materialised`, `g_tut_*`, `g_ctt_fans`, `g_bp_lists`, `g_bp_avoided`, `g_m2_lists` (6325, 6694, 118454,
    120477, 120657, 121329, 123315, 125816, 133033, 166053). Their printer (6229) has no switch, so `[pb-lazy-cands]` lines appear on
    every run of a deck with a fan.
  - `tutorpinalias::NoteDerivation` (6901): two to four shared writes per derived list, though its printer has a switch (6911).
  - `g_axis_dup_skips` (151312, 161302, 161565), `g_etbc_inert_dropped/kept` (120805), `g_dig_folded` (147344, 150701, 160816).
- **Change.** Gate them on `s_rollout_stats` or their own switch. Keep MISMATCH lines unconditional.
- **Play** byte-identical. **Lines** about 20. **Risk** none. **Effort** S.

### TurnSolver_cpp_1x-9. Finished investigations still in the file -- dead code
All are print-only and off. None is named in `test`, `scripts` or `tools`; the documents below mention them as history.

| Block | Where | Status |
|---|---|---|
| `MTG_BP_ENUM_LIBCHECK` | 6823-6884, 166645-166668, 167132, 167258-167288, `lib_num` / `lib_name` / `game` in `BpEnumEntry` | Question closed: 766,137 hits, none under a different library (6833-6841). **Delete**, keep the result in `batch-run-to-run-nondeterminism.md` |
| `MTG_BB_AXIS_CENSUS` | 2345-2404, 160662 | Buyback perf part 3 (12-13). Names one card in the engine (2375). Delete once that work is closed |
| `MTG_BP_USE_CENSUS` | 6762-6821, about 20 uses near 166684-167209 | Two EDF documents of 10-17 use it. Same condition |
| `MTG_KE_PARK_STATS` | 8348-8397, uses 8529, 77354, 104736 | Belongs to the Kemba loop. Goes if you retire that loop (`TurnSolver_cpp_1-3`) |

- Keep `MTG_IDPROJ_TRACE` (`merged-tests-tooling.md` relies on it), `MTG_LA_HIST` and `MTG_DUP_DIFF` (used across several decks), and `mcstats`.
- **Known already:** `MTG_XTURN_DUP_CENSUS` / `MTG_XTURN_M2_FOLD_PROBE` (2130-2155), in `merged-dead-code.md`.
- **Play** byte-identical. **Lines** roughly 150 for the first, 300 for all. **Risk** low. **Effort** S each.

### TurnSolver_cpp_1x-10. `MTG_DUP_DIFF` can name the wrong reason -- tests and tooling
- **READ, COUNTED.** `dupdiff::Record` (1780-1889) lists by hand the plan fields that differ. It omits at least 20 choice fields, among them
  `putback_choice`, `ponder_choice`, `cast_trigger_target_choice`, `landfall_target_choice`, `champion_pins`, `prophets_sac_choice`,
  `looktake_choice`, `sac_pins`, `le_fire_choice` and `lackey_choice`.
- **Effect.** Two plans that differ only in one of these print as `SAMEACTS`, "identical", which would send a reader after a
  repeated-plan defect that is not there. The omitted put-back and Ponder choices are the largest fans.
- **Change.** `PbPlanMemberDiff` (132317) already names differing plan members. Use it here if its output is short enough to
  group on. Otherwise add the fields. Either way it is another reason for the single field table (`merged-refactor.md` item 7).
- **Play** byte-identical. **Lines** about -45. **Risk** none. **Effort** S.

### TurnSolver_cpp_1x-11. Comments on the wrong code, or out of date -- docs

| Line | Problem | Fix |
|---|---|---|
| 5706-5735 | 30 lines on `MTG_BP_CONDEMN_ORDER_AWARE` stand above the lazy-list code; the switch is at 7068 | Move |
| 5817-5825 | The tutor-fan explanation stands above `PbLazyDredgeOn`; its switch is at 5852 | Move |
| 8788-8793 | The `MTG_M2_YIELD_STATS` explanation stands above `greedysite`; `m2yield` starts at 8936 | Move |
| 2206-2207 | "Charge one work unit and attribute it" stands 80 lines above `ConsumeAt` (2286) | Move |
| 2868-2885 | "Drop mode" explanation stands above the no-win verifier, two blocks early | Move |
| 6012-6014 | `fan_kind` and pin comments list three kinds; there are ten (5858) | Point at the enum |
| 6417-6419 | `Proto` "carries every field except the one its fan varies"; for prepared actions the prototype has **no actions** | Say so, and point readers to `Shared` (6430), which handles it |
| 6581 | "Locate's linear block scan" | It is a binary search |
| 763-767 | Hash values "reach disk via the memo/keep artifacts" | `FungibilityKey` has one caller, a census (832), and reaches no file |

- I checked the callers of `Proto` and of `protos[...]` against the 6417 trap. Those I read use only shared fields or test the kind first.
- **Play** byte-identical. **Effort** S.

### TurnSolver_cpp_1x-12. Small items -- style
- `PricedTraceAt` (2263) and `PricedTraceEv` (2274) parse the same variable with the same six lines. One shared range reader.
- `greedysite` (8794-8820) takes a site number but supports only 90, and its printer is a leftover of nine deleted sites. Two counters
  and one line in `m2yield` replace it: about -25 lines. Remove the site argument at 159255 and 159265.
- `BpEnumEntry` (6714) carries seven diagnostic fields, about 80 bytes, in every cache entry. Put them behind one pointer that is
  created only when a diagnostic is on. Three of them go with item 9.
- `CounterDestroyAdmittedTargets` and `FadeExileAdmittedTargets` (7863, 7880) share a ten-line filter: keep only legal targets, without
  repeats. `TapTargetPumpSamePlanTargets` (7927) does it by hand too, without the repeat check. One `AdmitSubset(legal, offered)`.
- **Play** byte-identical. **Lines** about -50. **Effort** S.

## Healthy; leave alone
- `PbLazyLayout::Locate` / `FullOf`, `PbLazyOrderFs`, `PbLazyRotateFs`: exact, each with a stated reason and a verifier.
- `PbPlanPrototypes`: sharing is limited to equal plans of equal price, and editing a shared one copies it first.
- `TapTargetPumpSamePlanTargets`: a provider can only remove or reorder; the engine offers every name.
- `canonaudit`: off by default and it enforces a rule nothing else checks. Keep it.
- `BpAvailablePermAbilityModes` apart from the missing modes: errors go to "new", the safe side.

## Suggested order
1. Items 5, 6, 8 and 10: small, byte-identical, and they make later measurements trustworthy.
2. Item 4: one timing run settles it.
3. Item 2, then 3, then 1 mode by mode, guided by `kept_act`.
4. Items 7, 9, 11 and 12 as the code is touched.

## Coverage
- **Unread stretches, in file order** (from the first report): 345-560, 700-878, 1780-3606, 5700-6950, 7860-8206, 8345-8522, 8800-9120, then
  9531-9880, 10111-10836, 10910-12911, 12914-13606, 13999-14204 and 14357-14537. About 8,300 lines; the first seven are about 4,300 and are mine.
- **Read in full:** 345-560, 700-878, 1780-2425, 5700-6952, 7860-8206, 8345-8524, 8798-9122.
- **Read quickly, looking for wrong or missing output:** the reporters, 2425-3606.
- **Read outside the range to check findings:** parts of 40237-40341, 40895-40925, 59760-59778, 60225-60247, 88085-88135, 165465-165530, 165630-165665,
  132443-132465, 42560-42592, 127005-127030, 127222-127245.
- **Left for the colleague:** 9531 onward.
- **Not verified:** nothing was run. The cost of items 1, 3 and 4 is unmeasured. For item 1 I did not check the emission conditions of the
  ten modes one by one.
