# No-trade ceiling audit — 2026-12-22

Scope: source014c3e52826911ec57e9702236d524034e858e15, resource-guarded
experimental condition, defaultOFF. This is a source audit, not an exactness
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
combinations. Conversely, no residual guarded counterexample has been executed.
The quick128-game DIAG found zero better payments among67,633 retained eligible
calls. The independent full guarded census/A-B is the next empirical check. A
restricted proven-family eligibility rule remains a possible repair if a real
context-dependent failure is found; do not assert its cost retention before
measurement.
