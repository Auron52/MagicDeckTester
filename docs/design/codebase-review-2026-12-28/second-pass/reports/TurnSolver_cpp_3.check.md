# Check of TurnSolver_cpp_3.md

Read-only check against the snapshot. Nothing was built or run. Line numbers are `src/ai/TurnSolver.cpp` unless another file is named.
READ = seen in the code; COUNTED = grep or a throwaway field-name script. No finding here is in the first review, except the overlap noted under 4 and 5.

| Id | Verdict | One line |
|---|---|---|
| 1 | confirmed | 33 missing fields reproduced exactly; both live callers are real |
| 2 | confirmed | 18 positional values; `vial` and `mint` stay true |
| 3 | confirmed, with an addition | an Action X-macro already exists and has already drifted |
| 4 | **corrected** | two of the rows are the only way round a live completeness hole: not dead code |
| 5 | confirmed, with a citation fix | and it contradicts the first review on `MTG_PB_STRAND_FOLD` |
| 6 | confirmed | |
| 7 | confirmed | |
| 8 | confirmed | |
| 9 | **corrected** | `vampaxis` was extended for a second deck on 2026-12-13 |
| 10 | confirmed | |
| 11 | **corrected** | the suggested parameter rule disagrees with the current list on the two fetch lands |
| 12 | unclear | not checked in depth |
| 13 | **corrected** | the axis builders also call `PlanHasCombatPin`, which covers 7 of the 14 pins |
| 14 | confirmed (weak) | outline advice only |
| 15 | confirmed | items 1-6 all hold |

## The correction that matters: finding 4, `MTG_FREE_CAST_WATCHER_CARVE` and `MTG_FREE_CAST_HOLD_LINE`
The report files both as settled levers whose losing side can go. The code's own comments say the shipped default DELETES a line:
- READ 33857-33868: with a draw watcher still in hand "dominance fails"; the free-cast hoist "does not merely mis-rank that line, it DELETES
  it ... the search cannot find it at any depth or budget".
- READ 78091-78095 and 108832-108837: keeping the Equipment "is the one line here that no position can express".
- READ 77385-77400: with both levers off, the hoist (`MTG_FREE_CAST_HOIST`, default ON) forces the {0} Equipment into every subset.
- `IdlePassMissing` (37289) does not fully restore it: `IsApplyEmptyPlan` needs `land_to_play` empty, and the line here is "play the land, cast nothing".

By CLAUDE.md ("a line must be findable at large budget"; a default-off flag gating a missing searched capability "is the same defect") this
is an open completeness defect, not dead code. "Declined" (`kittyv2-win-turn-repair-2026-10-03.md`:98-104) means the evaluator did not
pick the line on the two games named there. It does not show that the line is never best.
**Better advice:** delete only the 2^k `WATCHER_CARVE`. Turn the one-plan `HOLD_LINE` on as a play change (one evaluated plan per affected
frame) and tell the user, or fold the hoist only where no uncastable watcher is in hand. Deleting both also removes the only code that detects the
case (`UncastableDrawWatcherInHand`, 33893: three callers, all behind these levers).

Other rows of finding 4:
- `EQUIP_POWER_FIRST`: the deletion is sound (33630-33645 measured it lossy), but it is the USER's own ordering idea (56592 and
  `slow-rollout-tail-and-the-uncharged-greedy-walk.md`:1779). Tell the user when deleting. The comment at 56604 still claims it is "inert
  at an unlimited budget", which 33633 refutes; that comment goes with it.
- `M2_KEY_COARSE`: verdict confirmed (mode 1 unsound, mode 2 merged no states on the Kitty games). A later Donate probe
  (`analysis-Donate.md`:1402) also found nothing.
- `BP_PARTITION_CANTRIP`: the two unit tests (`test_observed_continuation.cpp`:518, `test_passive_bp_records.cpp`:77) write the slot by name, so
  they stop compiling when it is removed. Edit them in the same commit; smoke will not catch it.
- `BP_NODE_KEEPWAVE3`: `search-recoverability-audit.md`:349 and :392 say an unlimited-budget arm "MUST" set it. That text is stale: the wave drop
  is now applied only where the node hosts (`BpNodeWaveDropAt`, 36458). Fix the doc when deleting.
- `SAC_COLOR_CAP`, `PONDER_PARTIAL`, `CANTRIP_FIRST`, `EQUIP_DRAW_BP_DEFER`, `BP_NEST_FANOUT`, `BP_NODE_D56`: confirmed by grep over the whole tree.

## Finding 1
Confirmed. My script gives the same 33 names. More evidence: `rock_mana` is compared on 7 fields only (not `wild_c`, `wild_phantom`, `wild_conv` or
`snow_units`, ManaPool.h:27-53), and `breakpoint_casts` only by size. `==` covers these too. One caution: `==` compares `cont_pins` and the other
`shared_ptr` fields by address, so equal contents in two objects would stop the fold. That is the safe direction, but check digests.

## Finding 2
Confirmed. COUNTED 18 `false`; declaration order at 30261-30294 puts `vial` 19th and `mint` 20th. Only assignments: 31305 and 31380, both `true`.
Readers: 75583, 105482, 105669. Each block does nothing without a candidate, so byte-identical is right. The cost is one short walk over
the selected candidates per subset that reaches it: real, probably small.

## Finding 3
Confirmed for the lists I recounted (`IsApplyEmptyPlan`, the axis test, `BpCandFingerprint`, `ExactFalseActionDiff`), within one or two.
**Addition:** the proposed X-macro half exists. `SPSX_FIELDS` (16638) says it lists "EVERY Action member", and it has already drifted: it lacks
`ascension_copy_count`, `browbeat_flip`, `kick_count` and `rec_s9d_seg` (COUNTED, 121 entries). So a macro alone is not enough; move it beside the struct and
add a compile-time check, as `kPlanDomAssertedSize` does for `Plan` (127876). The size check has a known gap: a new field that fits in padding
(comment at 127982).
The `BpCandFingerprint` claim holds: every use I read is a census or verify path, or the `BpLenKey` memo (default 0, and limited to
unbudgeted work unless `MTG_BP_NSKIP_ATPLAY` is set, 114814-114816). That memo was "a DUD on Snow" (`breakpoint-condemnation-status.md`:2206), so deleting it is an
alternative to repairing its key.

## Finding 5
The list is right. `MTG_METALCRAFT_EQUIP_HOIST` is called "A USER decision" in `slow-rollout-tail-and-the-uncharged-greedy-walk.md`:1389, not in
`free-equip-dominance-collapse.md`.
**Conflict with the first review:** `providers.md` item 5 lists `MTG_PB_STRAND_FOLD` as a settled lever to retire. It is an open question to the user (Q54,
`analysis-Unpredictable Cyclone.md`:2654). Finding 5 is right; the first review should be corrected.

## Finding 9
- `vampaxis` did not answer only "one deck's cost question of 2026-10-21". READ 38258-38260: axes for buyback, convoke split, chosen X and put-back rank were
  added for the Buyback deck on 2026-12-13, two weeks before the snapshot. Treat it as a live general instrument with a misleading name: move and rename it with
  `nodekind` and `cantripattr` rather than delete it. The warning about its incomplete hashes still applies.
- `sacpoolprobe` can go: its result is written up (`sac-pool-colour-gate.md` section 2).
- Net: about 85 lines deleted (the namespace and its call site), not 400; the rest is moved.

## Finding 11
The duplicate list is confirmed (30006-30009, 30023-30026). The suggested rule, "a land with no mill, discard, **sacrifice** or landfall
parameter", would NOT agree on the eight lands: Scalding Tarn has `land_search_activation_sacrifice_self: true` in cards.json, and Polluted Delta is also a
fetch land. As written it would weaken the prune. A self-sacrifice only fills its owner's graveyard, so the rule must exempt it. The simple shared list is the S-size
version; the parameter rule needs a test over the eight names.

## Finding 13
The 14 absences are real, but the effect is overstated.
- 124216, 124375 and 124512 test `PlanIsAxisVariantExceptOrder(p) || PlanHasCombatPin(p)`. `PlanHasCombatPin` (1085) covers `bruna_gather`,
  `combat_aura_swap`, `attack_attach`, `fb_hold` and, through `PlanHasAttackTriggerPin`, the Tectonic mode / keep and Flinger pins. Those seven are not fanned again.
- Those combat pins are read only in combat, so two such variants can share a post-apply state and still differ. Adding them to this test would let the post-apply
  dedup skip a different line, unless the pin is folded into the key first. That is a completeness risk, so do not add them as "plain omissions".
- Left to classify: `echo_choice`, `doth_put_choice`, `vial_charge_choice`, `saga_target_choice`, `saga_ch1_choice`, `sac_pins`, `rad_mode`. Several builders already list
  most of these by hand (e.g. 124634, 125594), which supports one named helper more than widening the skip.

## Findings 6, 7, 8, 10, 14, 15
- 6: every row I checked matches (39629, 39648, 36237, 36319, 42947). `MTG_NO_LOTUS_PREFIX` is also cited at 74900. `MTG_BP_NO_GREEDY_CONT` is still set by
  `scripts/wall_probe.sh`:56, `units_probe.sh`:33 and `gen_soundrecipe_gate.py`:45, so those arms now measure nothing: fix or retire them too.
- 7: confirmed (41034-41077 against 41280-41313).
- 8: confirmed; `EnvInt` calls `getenv` each time (EnvFlags.h:53). Nine call sites use the function.
- 10: the four scans are equivalent, and `PrefixClassViolation` and `LandAuraHostPrefixViolated` run in the same order in both forms.
- 14: reasonable, but it names few seams.
- 15: `acts` is set at 43595 and never read through `NivHoistCtx`; `PonderOrderAxis` has two uses.

## Not checked
Finding 12 beyond its names, line counts per lever, and the Plan columns of `PbVerifyFieldDiff`, `PbPlanMemberDiff`, `PlanDomCensus` and `vampaxis::PlanH`.
