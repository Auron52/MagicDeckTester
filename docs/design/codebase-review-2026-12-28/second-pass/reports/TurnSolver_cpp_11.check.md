# Check of TurnSolver_cpp_11.md

All 14 findings were read against the snapshot. Lines are `src/ai/TurnSolver.cpp` unless named. Nothing was built or run.
None of the 14 repeats an item in the first review (grep of `docs/design/codebase-review-2026-12-28/*.md`).

| Id | Verdict | One line |
|---|---|---|
| 1 | corrected | Dead, deletable; but one verdict it quotes was retracted by the same document, and the delete list is incomplete |
| 2 | confirmed | |
| 3 | confirmed | |
| 4 | corrected | The duplication is real; the "re-search" cost is not present in budgeted play |
| 5 | confirmed | With one more effect |
| 6 | confirmed | Smaller than it sounds |
| 7 | corrected | One of about 70 such tests in the engine |
| 8 | confirmed | |
| 9 | confirmed | A fifth copy exists; one consequence is overstated |
| 10 | corrected | One row has a default-ON twin; one count wrong; one row touches a user rule |
| 11 | corrected | The stated effect cannot happen; a narrower one can |
| 12 | corrected | One of the two "missing" scopes is a documented choice |
| 13 | confirmed | |
| 14 | confirmed | |

## 1. Corrected
- **Flags.** `grep -rnoE 'MTG_ESC_[A-Z_]+' scripts test tools docs`: the listed switches occur only in docs and `scripts/attic/`; no `ValueArm`
  or batch field sets them. `MTG_ESC_CLIMB_GROWTH` is in `scripts/beam_growth_merged_ab.sh`, as stated. Deletable.
- **Wrong basis for `MTG_ESC_SINGLE`.** The report quotes "DEAD" from `escalation-interior-reuse.md:270`. Lines 13-36 of that file
  retract it: "Single-depth costs MORE ... is dead -- WRONG", a depth-mismatch confound; at matched depth one pass is ~18% cheaper.
  The right reason to delete the env form is that the per-deck `escalation_cap` path superseded it.
- **Line 174035 is not a test seam.** It is `SwapAll`, which stashes the per-thread caches while an observer continuation runs.
  Remove the `esc_R` member with it.
- **Also goes with the K-predictor:** `MTG_ESC_PREDICT_AUDIT` (1561-1565, reporter at 3582), `g_climb_cmeas` / `g_climb_start`,
  and `g_hlad_*` with its recording at 155457.
- **Must stay:** `g_probe_recording` and the unconditional clear at 156321. The reserve / FIT path arms the recording itself (156429).

## 2. Confirmed
- `fsl_split_keys`, `memo_win_orderfree` and `memo_orderfree_verified_only` occur only in `ValueArm.h`, `BatchRunner.cpp:928-933`,
  this file and docs. `g_emul_warm_pass` has the one reader (149345) and one setter (153798).
- Also becomes dead: `g_fs_memo_order_miss` (only increment 149374) and its trace column (152960, 153802, 153839). The warm-up flag's
  helper struct at 153798 goes too.

## 3. Confirmed
- The eight loops were read side by side; they differ as described. `Shrines` has no `wide` test in its loop because its probe always runs.
- Small fix: the call at 145781 passes eight unnamed `false`s, not nine; its first argument carries a `/*with_echo=*/` comment that the quote drops.
- The re-check `if (!fan.XLive()) return` inside three of the loops repeats the entry gate, so the template needs only one.

## 4. Corrected
- **True:** the loops are near copies, and only some consult `eot_seen` / the dominance archive.
- **Overstated cost.** Both are off in ordinary play:
  - `eot_seen` is non-null only when `WinlessDevelopActive` (141476, needs `UnbudgetedWorkScopeActive()` and a provider proof; its comment names
    Eldrazi Displacer Flicker and Snow) or `MTG_FSW_EOT_DEDUP` > 0 (default 0, also unbudgeted only, 143576).
  - `DomActive()` needs `MTG_DOM_CENSUS` or `MTG_DOM_PRUNE`, both default OFF (140623).
- So "adding the closure to waves moves budgeted play" is wrong: it could only affect unbudgeted or label searches. A repeat there also
  meets the `FSLineWin` memo, so the saving is smaller than a full re-search.
- **"Only the plan loop consults them" is not exact.** The tranche consults the dominance archive, and the single-main tail
  (148151-148245) consults both. That tail is a fifth copy of the loop and should be in the merge plan.
- The tranche's missing `BoundaryFan` is confirmed. It also skips the `m2_fixpoint` step the plan and wave loops take.
- The refactor stands on duplication alone.

## 5. Confirmed
- 12 other stores pass `key_win`; both sites pass `key`. The lookup at 149188-149205 takes a win only from `key_win`, and only a no-win from `key`.
- Extra effect: `FSLineStoreNoWin` never overwrites a win entry, and `FSLineStoreWin` replaces a no-win entry. The misplaced win therefore holds
  the canonical slot, unreadable, and blocks a no-win store there.
- Harmless when `MTG_CANON_SIMKEY=0`, where the two keys are equal. The default is ON.

## 6. Confirmed
- The call sites are as listed and `state` is const. Three limits on size:
  - the calls at 149063, 149103 and 149138 need `g_fsline_nest > 0` and their cache armed, and 149103 also a leafless node;
  - `TwinnedNumberedTapSource` returns at once for a permanent that is not a numbered tap source, so the inner scan is rare;
  - the full state key (`BuildSimKeyBase`) is built at the same node and does far more work. Expect a small gain.

## 7. Corrected
- The block is as described, and it is the only provider-name test in the reviewed range. It is not isolated:
  `grep 'strcmp([^;]*Name()'` over `src` gives about 70 hits, most of them "Worldfire" (ManaPayment.cpp, ManaOracle.cpp, TurnSolver.cpp 80489-117627,
  SpellEffects.cpp:328). A one-off hook for Gods is fine; the pattern deserves one decision for the engine.
- The `seed_scope` comment does say "has not been measured", so listing it as an owed gate is right.

## 8. Confirmed
- The blocks at 149463, 149588 and 149753 were read; the lazy-order verifier and the live path hold the same remap code. 148941 and 150914 were not re-read.

## 9. Confirmed
- `StampBoundaryPins` copies 16 fields, not 17. `BoundaryFan::Record` copies 17, because it has echo as well.
- Add two copies: the reset list at 148268-148283 and `RecordOnState` (144844), which takes 17 positional pins.
- "Falls back to an unsearched pick" is too strong for the axes with an executor crossing node (finding 3): there a missed copy leads to a second
  search. It holds for the others, such as miracle, Klothys, Keranos and Defense of the Heart.

## 10. Corrected

| Lever | Result |
|---|---|
| `MTG_P18_LEAFFREE` | The quoted result is right (`sampled-gate-ladder.md:379-388`: 280/280 identical, units 1.000). The document says "Kept default-off as a sound, inert fold", and the USER's rule keeps sound collapses. It removes no measurable work, so deleting is reasonable, but tell the user rather than calling it rejected |
| `MTG_FIT_CLIMB_CACHE` | Confirmed null (`hydras-shapes-vs-heuristic-ladder.md:129`). Remove `fit_kept_cache` too |
| `MTG_LABEL_COLD_CACHE` | Confirmed, but six ternaries, not four (158123, 158124, 158161, 158162, 158305, 158306) |
| `MTG_ET_NODE_CHAIN_PROOF` | Confirmed unnamed in docs, scripts and tests. **Do not remove its neighbours:** `MTG_ET_ROLLOUT_CHAIN_PROOF` (159274) is a near copy that is default ON, and it shares `g_et_chain_trial_*`, `EtChainStep` and the `chain_only` path. Delete only 146846-146916 |

## 11. Corrected
- **Refuted part:** "a line where we die ... may carry on to the next turn". The inline path crosses with `BoundaryFan::Cross`, which runs
  `SimulateEndAndStartNextTurn`; line 100516 there returns false whenever `SelfHasLost`. The line is then skipped and scores no win.
- **What remains:** after we have died, the inline path still plays the remaining extra combats, the second main and the post-main combats. If the
  opponent dies there (tested first), or life gain brings us above 0, it can score a win that the shared scorer refuses.
- **Reach:** only Primeval Titan has `land_search_on_enter_or_attack` in `cards.json`. The case needs it plus self damage, and for most shapes an extra combat too.
- **Routing is not a drop-in.** `ScoreAfterCurrentCombat` also runs `FinishCombatMain2Head` (the deferred main-1 tail), opens
  `MainContinuationScope` and `greedywindow::Frame`, and bills dead crossings. Expect play and unit changes beyond the self-loss test.
- Treat as low priority. A unit test should make us die first and the opponent die later in the same turn.

## 12. Corrected
- The four copies of `incomplete` are identical, and the struct is a good small change.
- `ChooseRealAttackLand` starts from `int chosen = 0; // standing attack-search policy, distinct from a completed scored pass`,
  so its missing pass-0 scope is at least a written-down fallback. `ChooseAttackDefenders` also documents its fallback ("legal but is not a completed searched
  pass"). Neither comment says why the scope is absent, so the question is fair but it is not a slip in one copy.

## 13. Confirmed
- All four comment problems and the unused `state` were read. The `FSLineCache` claim at 153588 is still true of that cache;
  only the "byte-identical by construction" conclusion needs re-checking.
- `MTG_LADDER_VALUE_LEAF` itself is in active use (`deck_compare.py:1406`, `tourney_cases.py:155`), so fix the comment, not the lever.

## 14. Confirmed
- 148387, 148484 and 148827 hold the same expression. `FsNextLeafConstant` (just above 141967) is a fourth, partial statement of the rule.

## Not checked
- The report's own unread parts (body of `FullSearchLine`, most of `FSLineWin`'s combat and wave phases) stay unreviewed.
- History: a `git log -S` for the Extra Turns lever was stopped because it ran too long; the commit the report names (825bf061c, 2026-11-09) does add it.
