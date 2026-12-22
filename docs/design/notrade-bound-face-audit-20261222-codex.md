# No-trade ceiling audit — 2026-12-22

Scope: source9d600040cc823f16cd0f322371720ac708cbf470, combined resource and
strictly-positive-source experimental guards, defaultOFF. This is a source audit, not an exactness
certificate. Executed counterexamples and measurements are in
`notrade-bound-results-20261222-codex.md`.

## The claim that would be needed

For every payment the full refinement could accept, the measured maximum for
source i must bound that source's contribution in its actual candidate context.
A released source must have strictly positive maximum contribution for equality
of the total ceiling and required output to exclude its release. Equal mana
output also cannot by itself exclude improvements in non-mana resources.

`BuildSources(masked,...)` builds the table from original tapped sources; other
untapped permanents are masked tapped. `MeasureFace` applies one real tap to a
scratch board, and prefills mana for a fed face. `RefinePaymentImpl::consider`
executes candidates from the unmasked pre-payment board and requires a tapped
subset, identical battlefield size and resource coverage. Those are different
contexts. A measured result on the former is not automatically an upper bound
on the latter.

## Face families inspected

| Family | Relevant implementation | What the reading establishes |
| --- | --- | --- |
| Fixed plain land/rock/dork, fixed bundle, fixed one-color burst | `TapSourceIntoFloat`, `ManaProducedPerTap` | Output amount is fixed while effective definition, bonuses and spending context stay fixed. The scalar mana part is additive under those conditions. |
| Fixed filters: hybrid pair, Signet bundle, one-in/one-out conversion | `ManaTapOfferFor`, `ApplyPreTapImpl` conversion branches | Feed costs are subtracted from measured output. Extra prefilling supplies the feed; it does not increase a fixed output. Color/spending restrictions remain a separate coverage check. |
| Storage, depletion, charge and energy sources | source activation branches; per-source class key | Stored counters and available faces affect yield/legality. A source's own counter spend cannot increase that same once-only tap's yield. Energy/free alternatives explain the demonstrated resource defect. Shared resource availability still needs conservative treatment. |
| Creature/subtype/keyword-scaled dorks and creature/devotion-scaled fed lands | `ScaledDorkCount`, `ScaledManaYieldFor` | Mere tapped-state changes leave ordinary counts/devotion fixed. This is conditional on no admitted side effect changing the counted board or source definition. |
| Life-gained and own-power-scaled dorks | `ScaledDorkCount` | Reads this-turn life-gain history or live combat power. These inputs require a side-effect/context argument, not just a statement that no face raises current life. No general composition proof recorded. |
| Land Auras, static land bonuses, imprint bonuses | `LandAuraAddToPool`, `CreditConversionLandAura`, `LandManaModeRecipesFor` | Fixed attached/static bonuses are bounded if source identity, attachment, chosen colors and qualifying board remain fixed. Granted/dynamic definitions and callback effects prevent claiming this unconditionally from isolated measurement. |
| Creature/subtype/big-spell restricted reserves | `OracleCreatureTap` | Uses the actual tap helper and current paying identity, then books the restricted pool. Scalar amount and restriction coverage are different obligations. |
| Sacrifice, untap, granted or token-producing tap effects | `ApplyPreTapImpl`, `ManaDefOf`, tap callbacks | Not certified additive by `Face::regular`; that field checks battlefield identity/size and tapped transitions, not every dependency above. Some such candidates are rejected later. Their existence is not itself evidence that the shortcut skips a successful refine. |

The `SrcClass` key folds name, offered faces, attached Auras, counter state and
selected identity distinctions. Proving equivalence of all class copies under
every dynamic callback remains part of a full table proof.

## What is disproven versus still unproven

The original equality condition is disproven: free faces preserve life/energy
without increasing mana output. The resource guard keeps full refinement when
the original payment reduced either resource. Both specific examples now pass
ON, including the next-turn colored-payment consequence.

The legacy Arbor Elf test proves an observed engine output can exceed the manual
face table: the legacy payer re-taps Forest + Wild Growth, while the human face
table omits the literal untapper. It does **not** show an accepted improvement
that the shortcut alone loses: full refinement also finds no payment in that
fixture. Treating this as a third demonstrated gameplay failure would overstate
the evidence.

`made` also includes the change in haste-tagged colorless units in addition to
ordinary pool totals, whereas `Face::net` measures ordinary pools. That accounting
must be included in any complete proof; matching those expressions informally
as simply "mana made" is insufficient.

No source audit here proves the guarded condition exact over all admitted
combinations. The life/energy-only guard has a demonstrated residual failure: Forest #1,
Arcum's Astrolabe #2, Forest #3, Wild Growth attached to #1 pay `{1}` by tapping #1 then #2. Astrolabe's
net contribution is zero. OFF releases #2; ON skips, leaving it tapped. Only OFF
can then feed Astrolabe with Forest #3 to pay `{U}` that same phase. The three-arm
OFF/ON/DIAG test passes 58 assertions and DIAG reports one better eligible payment.
This directly violates the strictly-positive-contribution premise above, with
identical life and energy. One green remains floating in both payments, satisfying
the automatic refinement caller's two-taps-plus-surplus trigger. Private commit
eabb428d4 now retains refinement if any source class has `max_net <= 0`. The
OFF/ON/DIAG converter arms all preserve the subsequent blue payment; focused
6cases/225assertions and all986cases/3,404,841assertions pass global-ON. The
repair is cherry-picked to PRIMARY as6e80b767d. Final guarded PGO and the strict census/A-B report are complete; frozen evidence is preserved in build/scratch/notrade-resource-guard-20261222.

The quick 128-game DIAG found zero better payments among 67,633 retained eligible
calls, but missed this constructed case. Repeating that sample with the combined
guard yields identical digests/outcomes/work and the same67,633 eligible calls,
zero better results and zero zero-net vetoes. The actual Selesnya witness is
repaired to the original OFF sequence in both arms. The independent guarded census/A-B measured5,120 physical pairs with identical outcomes, win turns and play digests; balanced wall/CPU ratio about0.995, roughly0.5% saved. The new three-arm life-policy study is prepared separately to isolate the life guard; no result for that study is claimed yet. A restricted
proven-family eligibility rule remains available for any further demonstrated
context-dependent failure.


## Charge-counter hypothesis narrowed by source reading — 17:24 UTC

This is a **static observation on PRIMARY sourcea7bb2d71, not an executed
counterexample or proof of the guarded bound**. The actual database implements
Tendo Ice Bridge/Vivid Creek charge counters and Gemstone Mine mining counters.
Their spend is not the same representation as Aether Hub's player energy.

For the isolated suggested Tendo analogue of the Hub witness, changing a paid
colored face to free colorless with the same tapped source, identical floating
pools, and unchanged life/energy does not by itself yield an improvement that
full refinement accepts. `RefinePaymentImpl::consider` ranks release, life,
energy, then enumeration order; with no source released it also requires a
strict resource gain. `CoversBoards` detects different charge/storage counters
and falls back to `Resources`; that table gives permanent class keys (including
counters) only to untapped sources/haste resources. With the same source tapped
in both supplied outcomes and nothing else changed, those resource tables and
floats are equal, so both strict tests are false and the candidate is rejected.
Relevant code: ManaOracle.cpp ClassKey~755, Resources~1023,
CoversBoards~1140, consider~3769–3804.

Thus merely replacing Hub's energy counter with Tendo's charge counter is not
yet a bound-specific counterexample. It can instead expose a limitation of the
full refinement's resource objective; preserving that counter may be useful
after untapping, but the isolated equal-pool candidate is not selected by the
reference either. Different floating colors, released sources, callbacks,
sacrificing the last Mine counter, or other board changes need separate exact
fixtures and are not resolved by this reading. No claim that the whole charge/
storage family is safe or irrelevant in1v1 follows. No source/default changed.

## Gross-life-gain/Alchemist candidate excluded from the automatic caller — 17:38 UTC

Static inspection on PRIMARY sourcea7bb2d71, **not an executed counterexample**.
A suggested construction used Tamanoa, Manabarbs, two painlands and Accomplished
Alchemist: resolve damage and compensating life gain between taps, increasing
`life_gained_this_turn` while current life stays fixed, then tap the Alchemist
for more than its isolated initial yield. The scalar bound does not itself
inspect gross life-gain history, so that dependency warrants checking.

This construction does not demonstrate an actual shortcut failure in the current
automatic payment path. `TapForCostShared` creates its refinement snapshot only
when `can_snap` includes `!state.dmg_events_armed` (ManaPayment.cpp~14765).
The damage-event board this construction requires is therefore excluded before
`PayRefineAfter` can invoke either bound setting. Separately,
`ManaOracle.cpp::PerformTaps`~1985 applies its named taps consecutively without
an intervening damage-event flush; `ApplyEnginePreTap`~20250 does not add that
flush. The ordinary outer armed payment flush is after payment (~14848), not
between these taps. Manually flushing a hand-built sequence would thus change
the reference execution as well as bypass the caller's eligibility condition.

The engine's separate end-of-main pain-tapping policy does flush between taps,
but that is not this refinement call. No fixture was run and no source or
default changed. This excludes this particular proposed automatic failure; it
does not prove the life-gain/power-scaled source families generally additive,
nor certify a future direct caller or an expanded eligibility domain.
