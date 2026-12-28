# h102: Hinata regression d5 s3003 gi102 went from 50 s to ~2 h (2026-12-28)

Case: `hinata_regression_d5_s3003`, seed 3105, game_index 102, d5 b30, Hinata profile.
Repro manifest: `build/scratch/line-payer/h102/m.json`. Scratch: `build/scratch/h102-bisect/`.

## Culprit

**25402952e** "Cantrips: land the no-trade/Cantrips integration" (squash). The hunk comes from
d66e6f8d8 on `wip/cantrips-integrate-20261224` ("Implement Cantrips cards, owned choices, and Ring
mechanics"), found with `git log -S'd->tmpl != CardTemplate::DirectDamage || d->params.cast_scry <= 0'`.

| binary | result | wall | units | digest |
|---|---|---|---|---|
| mtg.base (4df8cc9d7, parent) | T5 | 50 s | 163,618 | b13668255bdb1fc6 |
| mtg.25402952e (bisect build) | still running at 420 s (killed, own probe) | - | - | - |
| mtg.new (1c03cf1c4) | T6 | 6,962 s | 680,496 | 050af4c1dc7cbac1 |
| mtg.new + `MTG_CAST_SCRY_SEARCH=0` | **T5** | 63 s | 163,618 | **b13668255bdb1fc6** (= base) |
| fix branch, default (`MTG_CAST_SCRY_OPT_IN` on) | **T5** | 53 s | 163,618 | **b13668255bdb1fc6** (= base) |
| fix branch, `MTG_CAST_SCRY_OPT_IN=0` | T6 | 4,826 s | 680,496 | 050af4c1dc7cbac1 (= 1c03cf1c4) |
| fix branch, `MTG_CAST_SCRY_OPT_IN=0 MTG_BP_PRICED_HALT=1` | T6 | 4,644 s | 680,496 | 050af4c1dc7cbac1 |

Hinata's only `cast_scry` card is Preordain (draw_spell, scry 2), so `MTG_CAST_SCRY_SEARCH=0` isolates
exactly the Preordain twins; it restores the base game byte for byte.

## Mechanism

1. **The change.** The CollectActions cast-scry twin post-pass (`MTG_CAST_SCRY_SEARCH`, added 2026-11-21
   for Magma Jet) twinned only `DirectDamage` casts: `if (d == nullptr || d->tmpl != CardTemplate::DirectDamage
   || d->params.cast_scry <= 0 || a.scry_pin >= 0) continue`. d66e6f8d8 replaced the template test with a
   `scry_count` that also covers the Ring-tempt scry (Fiery Inscription), and added a `riders.scry_pin` pin to
   the DrawSpell resolver. Cantrips wanted that for Opt / Preordain (and prunes it with
   `ScrySingleCandidate`). But the template test was the only thing scoping the pass, so **every** deck with a
   non-burn `cast_scry` card now twins it per scry disposition: Preordain (scry 2) becomes 5 casts per hand
   copy in Hinata, NivMizzetCombo, Worldfire and Donate, and Loran's Escape's untwinned base cast in Stuffy
   Doll (already fanned by step 9d) gets a second fan. No per-deck A/B or provider prune came with it, which
   `docs/design/searched-scry-disposition.md` (USER 2026-11-17 ruling) requires for each new scry site
   ("The engine-wide rollout to the other `cast_scry` cards is a separate change, not yet scheduled").
2. **Why the game is a turn slower.** b30 is a unit budget. With each Preordain a 5-way group, the
   per-decision plan lists and every Preordain draw-breakpoint continuation are several times larger, so the
   same budget reaches less of the tree. The breakpoint derivations now run past the decision's priced
   ceiling (`[bp-derive-priced-stop] subset visits refused=268,101,615`; 0 on base), i.e. they are returned
   INTERRUPTED (partial lists, never cached), and the search at those nodes works from partial menus. The
   game loses T5 and wins T6.
3. **Why wall grew 140x while units grew 4x.** A derivation is an enumeration, not a search node: it
   charges no unit. Once the priced stop trips, `eval_and_push_body` refuses each visit, but nothing stops the
   odometer, so the derivation keeps walking its whole subset space (measured below: only ~4% of the wall).
   The bulk is the derivations' real, unmetered enumeration: Hinata has Forbidden Orchard, so the walk is
   `WalkOrchardDomain` (orchard subset collection); each visit pays `OrchardSelectionUsesPreparation` (copy the
   selection's actions, `ApplyCantripFirstOrder`, `PlanCastOrder` sort) and the payability walk
   (`SubsetPayableSequential`), whose payment failures are the 45M `@walk` pass-2 re-runs by the line payer
   (`root_inf=45,293,046`). A derivation charges no unit, so the budget never bounds it. perf (cpu-clock, 300 s window
   inside the slow region, `build/scratch/h102-bisect/perf.data`): `WalkOrchardDomain` 79% inclusive,
   `OrchardSelectionUsesPreparation` 49%, `SubsetPayableSequential` 25%, `Action` copy/move 15% self,
   line payer HookA 7%. The line payer is a victim here, not the cause: it re-runs walks the enumeration
   should never have made.

## Fix (branch `wip/h102-fix-20261228`)

Two commits on `origin/phase-1-2-deck-analyzer` @ c33d6c797:

1. **bd25e4c69 `MTG_CAST_SCRY_OPT_IN`** (EnvOn, DEFAULT ON in the prototype; per-job lever heurarm
   `CAST_SCRY_OPT_IN`). The twin post-pass twins a NON-burn `cast_scry` (Preordain / Opt on a draw spell,
   Loran's Escape's untwinned base) only when the provider opts in through the new hook
   `DecisionProvider::SearchesNonBurnCastScry(state)` (default false; `CantripsProvider` returns true, so the
   Cantrips analysis keeps its Opt / Preordain twins and its `ScrySingleCandidate` prune). Burn (Magma Jet) and
   the Ring-tempt scry (Fiery Inscription) are twinned exactly as before. `=0` reproduces 25402952e.
   On h102 at the shared tip: default **T5, 53 s, 163,618 units, digest b13668255bdb1fc6 (= the pre-Cantrips
   base, byte for byte)**; `MTG_CAST_SCRY_OPT_IN=0` T6, 4,826 s (the 1c03cf1c4 digest).
2. **0db4e6d2f `MTG_BP_PRICED_HALT`** (EnvOn, DEFAULT OFF). A breakpoint derivation whose priced stop has
   tripped (and is already reported interrupted) ends its odometer walk at the next position instead of
   refusing every remaining visit. Not byte-identical by construction (refused visits were counted into
   `enum_charge.visits` before the refusal, so an armed enum charge / canon-wave bill would see fewer), hence
   OFF. On h102 with the twins ON (`MTG_CAST_SCRY_OPT_IN=0 MTG_BP_PRICED_HALT=1`): **T6, 680,496 units,
   digest 050af4c1dc7cbac1 -- identical to the slow game -- in 4,644 s**, against **4,826 s** for the same
   tip binary without the halt run side by side on the same box (T6, 680,496 units, 050af4c1dc7cbac1).
   Refused visits 268,101,615 -> 31,357,360, but the wall moves only -3.8%: the refused visits were cheap.
   The 45M `@walk` pass-2 runs are unchanged; they sit in visits that are NOT refused. So the cost is the
   derivations' REAL enumeration (Forbidden Orchard subset collection + `SubsetPayableSequential` payability
   walks + the line payer re-running each failed walk), which charges no unit and which the Preordain twins
   multiply: that is why units rose 4x and wall 90-140x. The halt is a small, byte-identical-here cleanup;
   the opt-in is the cure. perf of the halt run (60 s window): `WalkOrchardDomain` 67%,
   `SubsetPayableSequential` 44%, `OrchardSelectionUsesPreparation` 26%.
