# Review 2: mana payment (ManaPayment, ManaOracle, LinePayProbe)

Read-only. Nothing was built or run. Paths are relative to the snapshot. **READ** = seen in the code, **COUNTED** = a grep or
script count, **INFERRED** = reasoned, not run. Short file names: MP = `src/ai/ManaPayment.cpp`, MO = `src/ai/ManaOracle.cpp`,
LP = `src/ai/LinePayProbe.cpp`, SE = `src/core/SpellEffects.cpp`. Items in the first review's `mana.md` are not repeated.

## Short view

- The core algorithm (greedy, then holds, then the backtracker) is sound in shape. The trouble is what has been added around it:
  about 1,400 lines of Worldfire card rules, a parameter used only by a diagnostic, seven kinds of rollback, and about 20
  thread-local "line context" variables that each cache must remember to include in its key.
- Two caches do not include everything the payer reads (mana-1). That is the only item here I would call a bug to fix first.
- Cheapest large cleanup: mana-3 (170 lines touched, no play change). Largest: mana-2.
- **No unused function was found.** COUNTED: every function defined at file level in the three files has a caller outside its own
  definition, except one no-op hook (mana-9). Dead weight here is switches and duplicated code, not orphan functions.

## Findings

### mana-1. Two payment caches omit the searched payment mode from their keys (bug, high)
- **READ.** `g_scripted_tapmode` (`Plan::tapmode_choice`) changes what the payer does:
  - SE:5035: mode 1 skips the "tap mana creatures last" sort, so the backtracker returns a different set of taps.
  - MP:14532, 14736, 14968, 15021-15080: modes 4 and 7 choose other payments.
- **The keys miss it.** COUNTED: `grep -rn g_scripted_tapmode src`. In SE it appears only at 5035 and 8174, so it is absent from
  `ManaCacheKey` (SE:6949-7520). It is also absent from `PayContextDigest` (MP:19077-19125) and from `CtxDigest`
  (LP:2144-2177). The four `t_wf_*` flags (MP:644-647) are absent from all three as well.
- **Consequences (INFERRED):**
  - (a) The mana cache stores the tap set. A mode-0 payment that falls back to "nothing reserved" and a mode-1 payment on the
    same board share a key, so whichever was solved first decides both. Mode 1 is only opened by the audit gate `tapreserve`
    (`src/ai/TurnSolver.cpp:118950`), so normal play is not affected, but **an audit that found "spending the creatures gains
    nothing" may have measured the cache.** Re-check before relying on one.
  - (b) The line payer's memo (default on) stores "this line cannot be paid". Its payments go through `TapForCostDirect` (LP:784)
    into the code that reads modes 4 and 7 and the `t_wf_*` flags. A refusal found under one mode can be reused under another.
    Worldfire only, in shipped play.
- **Related, READ:** `t_wf_ponder_double_blue_bank` and `t_wf_ponder_fetched_vents_blue` clear themselves at the first matching
  payment (MP:14093, 14140) without checking whether the board is the plan's board or a scratch copy. A probe made during the
  plan can use up the flag before the real payment.
- **Change:** fold the mode and the four flags into `PayContextDigest`; fold `g_scripted_tapmode == 1` into `ManaCacheKey` only
  when it is 1, so every existing key is unchanged. About 10 lines.
- **Play:** (a) byte-identical without the audit gate; (b) may move Worldfire. **Risk:** low. **Effort:** S.
- **Verify:** `MTG_LINE_PAYER_MEMO_VERIFY=1` and `MTG_MANA_CACHE_VERIFY=1`, the first on Worldfire, the second with the gate open.

### mana-2. Worldfire card rules sit inside the shared payer and the oracle (refactor, high)
- **READ/COUNTED:**
  - MP:14019-14777 (759 lines) and about 290 more between MP:14788 and 15078, all inside `TapForCostSharedBody`.
    The function is 1,349 lines, and most of it is this.
  - MP:18372-18545: plan recognisers and four scope classes. MP:16299 onward: one more hold.
  - MO:2780-2826 and MO:5741-5953: matching exceptions in the oracle, so that it accepts the payments above.
  - `strcmp(ResolveProvider(..).Name(), "...")`: Worldfire 28 times in MP+MO; BloodSun 2, BlackDrain, Donate, Dragonstorm and
    SeaCreatures 1 each.
  - 41 switches named `MTG_WF_*` or `MTG_ORACLE_WF_*` in these files, all default on; 28 are named in no unit test.
- **Why it matters:**
  - Rules match exact boards ("ready == 3", "needles == 2", seed numbers in comments). They do not generalise.
  - Project rules put heuristics in the provider.
  - The oracle is the checker. Each deck exception added to it makes it agree with the payer instead of testing it.
  - Every other deck passes these tests on each payment (mana-7).
- **The blocks share one shape** (COUNTED: 16 copies of the trial set-up `trial_avail_p = nullptr`, 15 copies of the
  "not the oracle's board" guard): recognise a hand and board, hold some sources, set some floating mana aside or pre-tap,
  try on a copy, then repeat on the real board.
- **Change, in two steps:**
  1. One struct `PayPreference { hold, float_set_aside, pre_taps, crack }`, one function that tries and commits it, and one
     provider hook that returns a list of them. Move the Worldfire recognisers to `WorldfireProvider`. Expected: about 1,000
     lines leave the payer and roughly half disappear. Should be byte-identical if the order is kept.
  2. Then test each rule off, now that the line payer re-pays earlier casts for a later one. Many of these rules do exactly
     that job by hand. Delete those that change nothing.
- **Play:** step 1 byte-identical, step 2 may move Worldfire. **Risk:** medium; step 2 needs a held-out A/B with recovery checks.
  **Effort:** M, then M.
- **See also** the TurnSolver_cpp_4, _6, _8 and _9 reports, which cover the TurnSolver half. Remove both halves together.

### mana-3. Delete `honor_legacy_cco` and `MTG_LEGACY_CCO_PAY` (dead code, high)
- **COUNTED:** the parameter or its switch appears on 170 lines: 150 in MP, 4 in `ManaPayment.h`, 6 in TurnSolver, 4 in
  GameEngine, 3 in AIEngine, 1 in `ManaOracle.h`, 2 in tests.
- **READ:** its only effect is MP:1808, `if (honor_legacy_cco && s_legacy_cco)`, and `s_legacy_cco` is a switch that is off by
  default. It restores a known wrong rule (creature-only lands paying coloured costs of other spells) to measure an old fix.
  No script sets it (`grep` over test/, scripts/, tools/). The only references are in `docs/design/post-breakpoint-search.md`.
- **Change:** drop the parameter everywhere and the switch. Not a pending decision: it is a measurement hatch for a rules fix.
- **Lines:** about 170 touched, about 25 removed. **Play:** byte-identical. **Risk:** very low; the compiler finds every site.
  Rebuilds most of the engine once. **Effort:** S. Do this before mana-2 and mana-4, since it shortens every signature they edit.

### mana-4. Seven rollback implementations with different field lists (refactor, high)
- **READ:**

| Where | Damage-event state (`NoncombatStateSnapshot`) | Energy | Graveyard | Kept `{C}` (`floating_prepay_c`) |
|---|---|---|---|---|
| `TapForCostSharedOnceImpl` MP:3916-3943, 4625-4636 | yes | yes | yes | yes |
| hybrid split MP:16517-16562 | yes | no | yes | no |
| fodder-last MP:16642-16673 | only the dealt-damage bits | no | yes | no |
| `held_attempt` MP:16730-16768 | yes | no | yes | no |
| `PayRefineSnap` MP:11139-11182 | only the dealt-damage bits | yes | size only | no |
| `PayAttemptSnap` `src/core/DamageEvents.h:829` | only the dealt-damage bits | yes | yes | no |
| prepay (`BatchPrepayMainCasts`), by hand | yes | yes | sometimes | not checked |

- COUNTED: `opponent_lost_life_this_turn = <saved>` is written at 9 places in MP, 18 in TurnSolver and 1 in SE.
- The first review's item 8 covers only the prepay. The new point is that the payer's own copies already disagree. I found no
  wrong result: in most places the inner function has already restored the missing field. A new payment side effect must
  currently be added in about seven places.
- **Change:** one `PaymentSnapshot` with `Take` and `Restore`, holding the union of the fields, with the warm buffers that
  `PaySnapScratch` provides. `MTG_PAY_SNAP_VERIFY` already exists to prove it and should then compare the whole state.
- **Lines:** removes about 120 in MP, more in TurnSolver. **Play:** intended byte-identical. **Risk:** low to medium (a field
  restored now that was not before). **Effort:** M.

### mana-5. Hold attempts save and copy what the inner payment already restores (inefficiency, medium)
- **READ:** `held_attempt` (MP:16730) saves the battlefield fields and copies the whole graveyard, then calls
  `TapForCostSharedOnce`. That function takes the same snapshot (MP:3921-3941) and on total failure restores all of it
  (MP:4625-4636). I listed its `return` statements: there is no top-level failure exit before the snapshot. Only `available` is
  deliberately not restored. So the outer snapshot repeats work.
- Up to about seven held attempts can run per payment (MP:16771-16860), each paying for two snapshots.
- **Also READ:** the graveyard copy itself (MP:3935, 16531, 16664, 16745) is needed only for Deathrite Shaman's mana ability. The
  prepay already checks for that first (`gy_fuel_live`, `src/ai/TurnSolver.cpp:81444-81451`: "no such source of ours, no copy").
  The payer copies every card in the graveyard on every payment, in every deck.
- **Change:** in `held_attempt` keep only `available`. Set the graveyard flag once per payment, or as a deck flag, and skip the
  copy when it is off.
- **Lines:** about -30. **Play:** byte-identical. **Risk:** low. Armed damage boards go through `PainAwarePay`, which makes several
  attempts: check that path with `MTG_PAY_SNAP_VERIFY`, or keep the outer snapshot there. **Effort:** S. Gain not measured.

### mana-6. Five pools of scratch boards, plus boards allocated per payment (refactor and inefficiency, medium)
- **READ:** the same "next warm board, give it back at the end" class is written as `RampScratch` (MP:10744), `OracleScratch`
  (MO:1343, line for line the same), `Scratch` (LP:682), `GenSlot` (LP:1125) and `t_rb_pool` (LP:1664).
- **Not using any of them:** `make_unique<GameState>` at MP:15085, 15191, 15200 and 15274, for each payment of a deck with a
  sacrifice-for-mana card in play. Plain copies at MP:16900, 16929, 16945, 18347, 18722, 18739, 18963 and 18967, and
  `const GameState whole = state` at MP:15575.
- **Change:** one `ScratchBoard` class in a header. This is also where the first review's "do not copy the libraries" change
  (performance 1) should go, so that it is made once and not five times.
- **Care:** `Scratch` and `GenSlot` hand out a board without copying into it. Give the class both constructors.
- **Lines:** about -60. **Play:** byte-identical. **Risk:** low. **Effort:** S.

### mana-7. Every payment of every deck walks through the deck-specific tests (inefficiency, medium)
- **READ:** per outermost payment, before any mana is tapped:
  - about 12 blocks that each re-test the same five conditions, call `ResolveProvider(state).Name()` and `strcmp` it
    (first one MP:14023-14029);
  - `PayingSpellCard()->m_name == "Seething Song"` at MP:14294, evaluated for any {2}{R} cost before the deck is checked.
    `InternedName == const char*` compares text (`src/core/NameRegistry.h:71`), not the interned pointer;
  - `OrchardPaymentTriggerScope` scans the battlefield for Forbidden Orchard (MP:15351).
- COUNTED: 141 `m_name == "literal"` comparisons in MP, most of them in hand and battlefield loops.
- **Change:** if mana-2 is not done soon, one `if (is_worldfire)` around MP:14019-14777, with the deck test made once. Give the
  Orchard scan a deck flag, as `deck_has_ondemand_sac` already does at MP:14780. In what remains, use
  `static const InternedName`, which MP already does elsewhere (MP:1364).
- **Lines:** about +5. **Play:** byte-identical. **Risk:** very low. **Effort:** S. Expected gain is small and was not measured.

### mana-8. The "line context" is 14 loose globals with 7 scope classes (refactor, medium)
- **READ:** `ManaPayment.h:1130-1402` declares `g_line_unpaid_cost`, `g_line_hold_has_acts`, `g_line_reducer_credit`,
  `g_line_noncreature_mv`, `g_line_noncreature_left`, `g_line_keep_bound`, `g_line_seq`, `g_line_opens_unseen`,
  `g_line_unseen_carried`, `g_line_haste_takers`, `g_dig_cont_demand` and `t_pay_reserved_host`; `g_act_line_paid` and
  `g_act_line_current` are at 951-952.
- **Binding order is a hidden rule:** `LineUnpaidCostScope` clears six of the others, so they must be bound after it (the comments
  say so). COUNTED binding lines in TurnSolver.cpp: 9 for the hold, 6 for "opens unseen", 7 for haste takers, 6 for reducer
  credit, 1 for noncreature-left. Most sites bind only some of them.
- **Key coverage is by hand:** `PayContextDigest` folds some, `CtxDigest` adds seven more, and the main mana cache folds neither by
  default. mana-1 and the open note at SE:7493-7498 (40 hits with different colours) are both results of this.
- **Change:** one `struct LineContext` with a builder from an action list, one scope that swaps the whole struct, and one `Hash()`
  next to the fields. Binding then sets everything or nothing.
- **Play:** can be byte-identical if each site first reproduces its present partial binding; making the sites agree may move play,
  so do that separately. **Risk:** medium. **Lines:** about -150. **Effort:** M. It is a good preparation for the first
  review's item 5 (one shared payment step).

### mana-9. Small deletable or simplifiable items (dead code, medium)
Searched over src, test, scripts, tools and docs. All byte-identical at default settings.

| Item | Where | Evidence | Action |
|---|---|---|---|
| `MTG_COLOR_SEQ`, `SeqProducerCreditEnabled` | MP:8841-8848, 9582-9601, 9612 | Off. `docs/design/colour-blind-subset-affordability.md:334-341`: measured, "Nothing elsewhere", kept only to repeat the measurement | Delete, about 35 lines |
| `MTG_LINE_HOLD` | MP:10443 | Off. The comment above it records it worse on all three seed sets | Delete the force switch; keep the human-play rule |
| Four double switches: `MTG_X` on by default and also `MTG_LEGACY_X` | MP:12460-12461, MP:16879-16880, MO:4270-4271, MO:4346-4347 | `=0` on the first already does it | Delete the four `MTG_LEGACY_*` names; no test, script or tool uses them |
| `MTG_LEGACY_EDF_WILD_FIRST`, `MTG_LEGACY_RP_ANCHOR_ORDER` | MP:1965, 2444 | Old order of adopted fixes; each has a unit-test branch | Delete with the branches |
| "TEMP DIAG" `g_tapdbg_oracle_apply` | MP:643, MO:6, `TurnSolver.cpp:78136-78160` | `TapForCostDirect` carries 15 lines of print code; `test_cantrips.cpp` tests its unwinding | Keep `MTG_TAPDBG` (used by `test/manual_tap_check.py`), delete the oracle counter and its prints |
| `NoteHiddenEvent` | `LinePayProbe.h:55` | No caller here | **Keep**: its comment says the control-mode branch calls it |
| Test-only wrappers `SurgeCostLive`, `TriadPrepLandPayerEnabled`, `SeedPaySplitHoldMask`, `UntapLandManaModesFor`, `HumanPreTapFaces`, `HumanPreTapFedFaces` | MP:5112, 18291, 10136, 17634, 17667, 17672 | COUNTED: declaration and definition only in src; tests use them | Move to a test header, or test the function they wrap. Low value |

- **Not deletable without the user:** `MTG_ORDER_M1_FIRST`, `MTG_ORDER_RANGE` and `MTG_ORDER_OPAQUE` are cast-order questions in
  `docs/design/cast-order-review-2026-10-14.md`. `MTG_CYCLE_SEED_PAY_SPLIT` is ledger question Q61, "measured first".
  `MTG_CCO_NONCREATURE_POOL` was approved for human menus (`analysis-Stuffy Doll.md:280`).
- **Effort:** S in total.

### mana-10. Split `ManaOracle.cpp` into the part that plays and the part that checks (refactor, medium)
- **READ:** real payments use `RefinePayment` and the payment tables: MO:1343-4350, about 3,000 lines. The rest (`Realize`,
  `AuditPlan`, `EnumGapPlan`, `AuditDecision`, about 5,000 lines) runs only when `MTG_MANA_ORACLE` is set (`AuditDecision` returns
  at once otherwise, MO:8801), or for `PlanPaymentScript` (`MTG_REAL_PAY_SCRIPT`, off, awaiting its A/B) and the tests.
- **Why:** a reader of the payer cannot tell which of about 70 `MTG_ORACLE_*` switches can affect play. It would also show that
  the checker and the payer share the same payment tables, so a shared mistake is invisible to the check.
- **Change:** `PayTable.cpp` (sources, tables, refine and its memo) and `ManaAudit.cpp`. Move only; no edits in the same commit.
- **Play:** byte-identical. **Risk:** low; shared thread-locals need a small internal header. **Effort:** M.

### mana-11. Take the oldest "=0 restores" switches out of the payer (style, medium)
- **COUNTED:** 238 distinct switches are read in the six files. 176 appear in no file under test/, scripts/ or tools/, and most of
  those are "DEFAULT ON; =0 restores". They exist for an A/B that is finished.
- **Change:** in batches of 20-30, by age: delete the switch, keep the on branch. Start with MP. Exclude those named in the
  "not deletable" list above and any with a pending decision. Correctness fixes should go first, for example
  `MTG_ENERGY_REFUND` (MP:3943), whose off state is a known leak.
- **Play:** byte-identical. **Risk:** low, but touches many lines, so do it when few branches are open. **Effort:** M.

### mana-12. Split the two very large payer functions (refactor, medium)
- **COUNTED:** `TapForCostSharedOnceImpl` is 2,863 lines (MP:1783-4649), with the source rank, the produce step, leftover booking and
  rollback as nested lambdas. `TapForCostSharedBody` is 1,349 lines and falls to about 300 after mana-2.
- **Change:** a `struct PayAttempt` that owns what the lambdas capture (`state`, `floating`, `available`, demand arrays), with the
  lambdas as methods. First candidates, because they are self-contained: `commit_leftover` (from about MP:3956) and
  the fed-filter steps in `produce_impl` (MP:3825-3895), whose ramp and any-colour branches are near copies.
- **Play:** byte-identical. **Risk:** medium; this is the hottest function, so compare instruction counts. **Effort:** L. Last.

### mana-13. Comments that are history (docs, low)
- **COUNTED:** comment-only lines are 4,542 of 19,253 in MP and 1,618 of 9,162 in MO. Many record seeds, measurements and rejected
  attempts, for example 50 lines before one rule at MP:1840-1890.
- **Change:** as each block is touched, keep the rule and why it is right, and move the measurement to the design document.
  Do not do this as a separate sweep. **Play:** none. **Effort:** S per block.

## Suggested order

1. mana-1 (small, correct the keys).
2. mana-3, mana-5, mana-6 and the table in mana-9: byte-identical, one landing.
3. mana-4, then mana-2 step 1, once the open Shrines work has landed (it edits the same functions).
4. mana-8 before the first review's "one shared payment step".
5. mana-10, mana-11, mana-12 when few branches are open.

## Healthy, no change suggested

- The payer's memos are cleared per game and set aside for observers (`ClearRefineMemoPerGame`; `MemoStore::Clear`).
- The line payer's memo compares whole boards and not only hashes; only the thread context is a digest (mana-1).
- `LinePayProbe` is structured well: small functions, warm boards, and a verify mode for each shortcut.
- Trying a payment on a copy and then repeating it on the real board is justified where it is used: callers hold references into
  the board (comment before MP:15262).

## Coverage

- **Read closely:** MP 395-515, 1311-1475, 1783-1890, 3830-4060, 4615-4648, 11139-11270, 12325-12600, 13141-13250, 13998-14430,
  14735-14800, 14990-15530, 16484-16870, 18360-18545, 19070-19140; MO 2780-2850, 4100-4372, 5700-5960, 6470-6545; LP 1985-2300; SE
  6640-6830, 6949-7000, 7395-7560; `ManaPayment.h` 1221-1470.
- **Skimmed by function list, reference counts and searches:** the rest of the six files; the backtracker in SE; the TurnSolver
  callers.
- **Not reached:** the cast-order functions (MP 5000-8700) and `ColorFeasibility` beyond their switches; the storage-land and
  provider hold-up code beyond its snapshots; the manual-tap code (MP 17000-17900); the oracle's `Realize` and `AuditPlan`
  bodies; `src/core/ManaPool.h` and `MihailPayChoices.h`.
- **Limits:** no timing was measured. The claims about cache sharing in mana-1 come from reading the keys and should be confirmed
  with the verify switches named there.
