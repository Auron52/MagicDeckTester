# Orchard recovery: settings proposed for adoption

2026-12-16 user response: "Adopting sounds reasonable as long as there isn't any
added search." Adopted Stuffy's ordering and Creature Giving's greedy scoring:
neither adds candidates. Hinata's Soulfire preparation remains OFF: it adds no
mana-colour axis, but its prepared stream can add multi-spell candidates alongside
ordinary plans. An explicit follow-up asks whether that specific extra collection
is approved; elapsed time is not approval. The attached original three-setting
proposal is preserved for review, not a claim that all three are now enabled.
No new comparison is required to establish this source-level distinction.

The implementation assigns automatic Orchard mana through the selected plan's
ordinary payer. It emits one timing choice per physical Orchard, without a
colour fan. Human taps keep explicit colours. Scarce Hinata colours are retained
across breakpoints, including Soulfire followed by Reality Spasm.

The attached patch enables the three provider settings used in the validated
candidate. It is staged as a patch; live defaults have not changed.

| Setting | Change in automatic play |
| --- | --- |
| MTG_HINATA_SOULFIRE_ORCHARD_PREP | Include selected physical Orchard preparation for Soulfire; allocate colours against its plan; retain ordinary alternative casts. |
| MTG_STUFFY_ESCAPE_SCRY_LAST | Search scry-only Escape plans after other plans in the same winning tier. Every option remains reachable. |
| MTG_CG_ORCHARD_HOLD_EVAL | In greedy play, prefer an actual zero-valued creature cast over an otherwise unused Orchard tap. Search retains its ordinary ordering and options. |

The results below compare the complete corrected candidate, including these
settings, with the preserved original inputs/results. They do not isolate the
three settings from the rules repairs or establish a general deck-strength gain.

| Existing searched sample | Result |
| --- | --- |
| Hinata, 300 games | 5 fewer summed win turns; all four slower rows recover at depth8/budget0 (three distinct inputs). |
| Stuffy Doll, 275 games | Same win turns in every game. |
| Creature Giving, 400 games | Raw six more summed turns; six old wins relied on an unavailable Defense trigger. The other394 games are neutral; their eleven slower cases all recover at depth8/budget0. |

The invalid recorded CG wins are standard game indices40,135,136,161,247,264.
At the start of the relevant upkeep they have only1/2/2/2/2/2 creatures.
Varchild's later payment cannot create a Defense trigger after its intervening-if
predicate has failed. Each raw difference is one turn. Gi10's old winning line
is legal and is explicitly retained in the recovery requirement; it recovers.

Fast existing2000-game samples improve Hinata2 and Stuffy8 summed turns versus
originalMAIN. Those small differences are validation evidence, not a claim of a
statistically general improvement. The original three hard CG cases retain
turns4/4/5 with38–73% fewer charged work units than the colour-branch candidate.

Fresh native tests:923 cases/3403601 assertions PASS. Eight focused scenarios
PASS. Forty saved human references replay strictly with unchanged hashes. Coin's
ten saved references benchmark at human4.9/AI4.4, zero shortfalls and two faster.
No new references, mulligan tables or value leaves were generated. No ground
truth has been accepted for this proposal. Shared integration/rebase smoke is
still required; WindowsCI is watched independently and does not block unless red.

Artifacts and exact provenance: docs/design/orchard-finish-20261216-codex.md.
The proposal patch is orchard-provider-adoption-20261216.patch.
