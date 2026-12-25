# W1-1 handoff (Wizards + typecycling + bounce) -- 2026-12-24 ~20:40 UTC

**Why handed off now:** the merged code is written and committed, and its first build is running. The rest is
build -> fix compile errors -> units -> identity -> probes -> smoke. That is hours of waiting, and it would carry this
agent (~165K context) past 250K. A fresh agent should take it from here (brief: this file plus the parent's
original W1-1 brief).

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/control-w0`, branch **`wip/ctl-w1`** (off acdce2a69),
**pushed to origin at 39638cb25**.
- The code was written by six sub-batch agents (A-F) in sparse worktrees `.claude/worktrees/ctl-w1-{a..f}`
  (branches `wip/ctl-w1-{a..f}`, not pushed, all content cherry-picked here).
- Common sub-agent brief: `logs/control-decks/w1-1-agent-brief.md`.
- **Nothing has been compiled yet.** Every unit test still has to run for the first time.

## Commits on wip/ctl-w1 (oldest first)
| hash | what |
|---|---|
| a726746dc | A: Faerie Seer, Serum Visionary, Sage of Epityr. Nonland own-ETB look (`etb_scry` on nonland, new `etb_self_reorder`) SEARCHED on `Action::scry_pin` for the cast and the Vial put (`EtbLookPinScope`). |
| 5be4964ea | B: Sea Gate Oracle. `"Card"` filter and `etb_dig_mandatory`. Pick on `Plan::etbdig_choice`; human prompt `dig_take_one`. |
| 0252db232 | C: Boomerang (`bounce_target_permanent`), Step Through (`bounce_target_creatures` 2 + wizardcycling), Vedalken AEthermage (wizardcycling; Sliver bounce inert-deferred), Lorien Revealed (islandcycling), Karakas data. Typecycling = `cycling_search_subtype` on the cycle seed. Shared `BounceTargetCandidates/Index/ByNumber` + `BounceScope`. |
| c86ab0ec1 | D: Archmage of Echoes (`cast_copy_permanent_spell_subtypes`, token copy enters first), Thassa's Oracle (`etb_devotion_look_*`, alt win), Triskaidekaphile (`upkeep_win_exact_hand_size`, no max hand), Harbinger (`nonbasic_lands_are_islands`), Azami and Patron data. `WizardsProvider` + `WizardsDuel` (legend-keep prune `LegendKeepCardOverTokenCopy`). |
| b30e2a81c | D tests |
| **b80221685** | **E5**: the ETB CHOICE AXIS fans `ActivateVial` (`chosen_x` -> `vial_kx` -> `etb_kx` in both worlds); duel end-step / combat window Vial puts get one option per pin. |
| 598962144 | B: Aether Channeler. `etb_modal_modes` (token / bounce_other_nonland / draw) + `etb_modal_draw`; mode = `chosen_x`; bounce via `PendingEtbBounce` (mandatory, exclude source). |
| **39d6c680d** | **E6**: Preordain's DrawSpell `cast_scry` is twinned in the Magma Jet pass (lever `MTG_CAST_SCRY_SEARCH`, default ON); pin consumed in `ResolveDrawSpell` and apply_one. |
| **d618bc1fd** | **E7**: hand cycling is a searched seed for every deck in the window; the in-window legacy hand-cycle loop is deleted (it keeps sacrifice-to-draw lands only). Treasure Hunt is carved out (its provider gates the dig, per USER 2026-10-14). |
| 214a5fb05, 1fa54e1a8 | E: Naban (`etb_trigger_doubler_subtype`, `deck_has_etb_doubler`, deck-setup self-guard exit 3). Per-instance searched pins (scry_pin is now int16, digit groups; `chosen_x` digit per instance; etbdig queue). Archmage copy pins come from the cast. Tests. |
| 26d5552f3, a49eb3806, 4b5e72531 | F: Azami `TapSubtypeDraw` (`tap_subtype_draw_subtype`), Triskaidekaphile `PayDraw` (`pay_draw_cost`), Karakas `TapBounceLegend` (+ site 10 on an own-legend bounce), duel end-step draw-go option. Patron duel counter re-checked: still deferred. Tests. |
| 39638cb25 | Integration fixes from a read-only review: (1) the same-charge Vial-put collapse (Solve partition ~70585, EnumeratePlansCore ~92655) now also keys `scry_pin` (it dropped every Vial look twin); (2) the duel opposing-target widening in `BounceTriggerLegal` / `BounceTriggerAxisWidth` is gated to MANDATORY (Channeler) instances, so Brinelin / Hullbreaker stay byte-identical in the duel; (3) a test called `Library::back()`, which does not exist. |

The review agent reported no other compile errors. Signatures, forward declarations, the StackEntry 384 /
GameState 1896 asserts, enum tables and CMake test registration were all checked by reading only.

## RUNNING JOB (updated 20:45 UTC)
- My lane build (PID 383433) was stopped by the PARENT at ~20:42 and replaced with a full-core burst build:
  `build/scratch/ctl-w1/burst_build.sh`. It pauses the K A/B, holds both box locks and runs `MTG_BUILD_JOBS=10`.
  - Log: `build/scratch/ctl-w1/build_burst.out`; script log: `burst.log`.
  - **DONE markers:** `build_burst.rc` (also copied to `build_base.rc`) and `BURST.DONE`. The K A/B resumes after.
- The burst script already touched the possibly-stale in-flight TUs (`touch_burst.txt`, 27 sources), so the
  stale-object hazard is handled. Make no src/ edits while a build runs.
- Binaries land in `<wt>/build/Release/` (a symlink to `build/wt/control-w0/Release`).
- For any rebuild after a compile fix, use the lane: `nohup bash build/scratch/ctl-w1/build.sh r2`, or the parent's
  burst route.

## REMAINING, in order
1. **When `build_burst.rc` lands:**
   - Non-zero: fix the compile errors. Most likely spots are listed in each sub-batch section below.
   - Then touch the in-flight TUs (above) and rebuild: `nohup bash build/scratch/ctl-w1/build.sh r2`.
2. **Post-build validation, one lane admission:**
   `bash scripts/box_lane.sh --slots 2 --cap-gb 6 -- bash build/scratch/ctl-w1/post.sh v1`
   - Steps, in order: freeze binaries -> `mtg-test -tc='W1-1*'` -> goldfish identity (W0's `ident_manifest.json`) -> duel identity (`build/scratch/ctl-w1/duel_ident_manifest.json`, 10 games, the small set in both seats) -> probes (`build/scratch/ctl-w1/probe_manifest.json`, 36 jobs).
   - The identity runs compare base binary `build/scratch/control-w0/mtg` against this build.
   - Probe decks: `logs/control-decks/probe/W1 Wizards` (the USER's list verbatim) and `W1 Probe UW` (Boomerang, Lorien, Karakas, plus extra copies). Each plays 8 goldfish games and duels both seats against EE, Stompy, Merfolk, Cyclone and Midrange Burn.
   - DONE marker: `build/scratch/ctl-w1/val_v1/POST.DONE`.
   - Compare the `digest=` lines in `id_before/batch.out` vs `id_after/batch.out`, and the same for `dd_*`.
   - Expected to move: **Hinata only (E6 Preordain).** Every other identity row must be byte-identical. Cyclone is CyclesAreSearched already, so E7 leaves it unchanged. Merfolk has a Vial but no ETB-choice creature, so E5 leaves it unchanged.
3. **Full `mtg-test`** through the lane, `--slots 2 --cap-gb 8`. Agent C warned that E7 can break existing tests that count plans with a cycler in hand: EDF (Cloud of Faeries), mill (Fractured Sanity), speaker (Basri), boars/attack (Zagoth Triome, Jetmir's Garden).
   - It already rewrote `test_dig_searched_choice` (3 cases) and `test_fluctuator_order` (1 case).
   - Fix the tests where the new count is right, and say so.
4. **Smoke digests moved** (no `--accept`): `env -C <wt> env THREADS=2 SIDE_STAGES_SERIAL=1 MTG_PGO=0 bash scripts/box_lane.sh --slots 2 --cap-gb 6 -- bash test/regression.sh --smoke`.
   - Attribute every moved case. E6: Hinata, NivMizzetCombo, Worldfire (+2HG). E7: edf, fivecolour, fluctuator, mill, whiteknights. E5: expected none.
   - Any other moved deck is an identity bug in a card-gated change. Find it and fix it.
   - Ideally attribute per E-item by building each E-commit separately. That costs one incremental build per commit; per-deck attribution is the fallback.
5. **Viewer audit with the sweep:** `python3 scripts/audit_viewer_decisions.py "<probe .cod>"` (no `--no-sweep`), once the binary exists.
   - The static audit is already clean, except for advisory "search" flags on the typecyclers. They are disclosed: the human uses the tutor/land-search chooser.
6. Add `{"Wizards","Wizards"}` to `test/unit/test_pirates_provider.cpp` routing when `decks/Wizards` lands on a branch (D's note).
   - Add DECISIONS.md rows for Sage's no-shuffle reorder (A) and Thassa's dig (D). B already added its rows.
7. Write the final W1-1 report to the parent. Do not accept GT.

## Done checks
- `--coverage-only`: W1 Wizards 18/18 full, W1 Probe UW 16/16 full. Saved as `build/scratch/ctl-w1/cov_*.json`.
- `audit_viewer_decisions.py --no-sweep`: expected types attack_mode, dig, legend_keep, reorder, scry, target, vial_charge.
- `cards.json`: 17 cards added, 0 existing entries changed or removed (checked by diff). Wave-0 data is untouched.

## Per-item status
**Cards**
- Implemented: Faerie Seer, Serum Visionary, Sage of Epityr, Sea Gate Oracle, Aether Channeler, Naban, Archmage of Echoes, Thassa's Oracle, Step Through, Lorien Revealed, Boomerang, Karakas, Azami, Triskaidekaphile.
- Partial:
  - Harbinger: lands' entry-time abilities are not removed.
  - Vedalken AEthermage: the Sliver ETB is inert. No Sliver exists in any pairing.
  - Patron Wizard: the duel tax counter is DEFERRED. It needs a per-tax counter option with a which-Wizards-tap choice, an after-cast window for a tap-cost source, the active-side counter, and an opponent-turn projection.
- Duel windows are partial (deferred and noted in each card's bracket):
  - Boomerang only uses Sink's windows.
  - Karakas is not offered on the opponent's turn.
  - A response-window Vial put of Seer / Visionary / Sage / Sea Gate / Thassa takes the provider's look or pick (review G2).
  - A Channeler window put offers token and draw only.
  - Goldfish has no opponent-end-step activation window, so Azami and Triskaidekaphile draw in main.
- **E5: done.** No suite deck is expected to move (static audit: none of the 13 Vial decks holds an ETB-choice creature).
- **E6: confirmed real, done.** Nothing pinned Preordain's scry anywhere. Moves Hinata, NivMizzetCombo, Worldfire.
- **E7: done**, with the Treasure Hunt carve-out. Moves edf, fivecolour, fluctuator, mill, whiteknights. Conflict question 1 below applies.
- **New duel finding (not yet an E-item):** the passive opponent-side bounce fold also applied in the duel. So Brinelin and Hullbreaker (Sea Creatures) could never bounce an opposing permanent there.
  - B lifted the fold. I re-gated it to Channeler only, so Sea Creatures stays identical.
  - Lifting it for Brinelin and Hullbreaker is a separate duel play change. Sea Creatures' provider may decline-only anyway (`BounceTriggerDeclineOnly`).

## Open questions for the USER (each with the default taken)
1. **E7 conflicts with a recorded USER ruling.** On 2026-09-29 the USER said that generic decks should not search their digs: *"that would be mostly just when using clairvoyance. I believe a non-clairvoyant engine would not want to do so (or only very rarely)."* (GenericProvider comment, `docs/design/generic-dig-gate.md`).
   - The integration plan's Q20 default ("E7 converts existing decks") reverses that for edf, fivecolour, fluctuator, mill and whiteknights.
   - Risk: a clairvoyant rollout cycles exactly when it sees a better top card, which manufactures fake gains. Fluctuator (16 cyclers) may also cost noticeably more.
   - Default: E7 is implemented as its own commit (d618bc1fd), so it can be dropped. Do not adopt it without the USER's call and a held-out A/B.
2. **Treasure Hunt carve-out.** Its gate-pruned dig still picks which cycler to cycle. Default: unchanged (USER 2026-10-14 "the deck wants its dig").
3. **Naban + Archmage fan cap.** Past 128 per-instance pin combinations, the fan varies one instance at a time with the others at default. That is a structural cap, so some combined lines are unfindable even at unlimited budget, which makes it lossy by the completeness rule. It only occurs with both Naban and Archmage copies out. Default: keep the cap, pending the USER.
4. **Aether Channeler's bounce mode in goldfish** is offered only when one of OUR nonland permanents can be the target. Bouncing the passive opponent's permanent is never better than the token or the draw. That restriction currently lives in the engine (`EtbModalBounceMayHaveTarget`), not a provider. Default: keep. Alternative: move it into a provider.
5. **Kitesail Larcenist (Pirates):** its Vial put still takes the provider's treasure-target pick, the same kind of in-window greedy pick that E5 removes. Default: unchanged. Schedule it as an E-item?
6. **Brinelin / Hullbreaker duel opposing bounce** (the finding above). Default: kept off (identical). Schedule it as a duel play change?

## USER rulings (verbatim, binding)
- Legend rule (Wizards, Archmage of Echoes token copies): "Yeah, I think it's fine to just keep the card when you have
  a legend. I don't think there is any benefit to keeping the token in the deck." / "Technically that should probably
  be a provider prune rather than a forced decision, though, since it is possible some other deck could have a reason
  to keep the token." -> engine offers both; only WizardsProvider restricts to the card.
- No greedy pick inside the search window: heuristics live only in a DecisionProvider, only to restrict or order;
  "do nothing more" is always an option; a lossy prune needs data + the USER's agreement, so a NEW prune ships default
  OFF unless it is a sound fold.
- Q20 default (cycling): new decks are searched; E7 converts existing decks.
- Constraints from the parent brief:
  - Builds only via `scripts/box_lane.sh --slots 2 --cap-gb 4 -- env -C <wt> env MTG_PGO=0 ./build.sh`.
  - Units and games go through the lane too (`--slots 1|2`, cap 6-8).
  - Never use BOX.lock or claude_box.lock.
  - Do NOT accept GT.
  - Push only `wip/ctl-w1`.
  - Scratch goes under `build/scratch/ctl-w1/`; summaries go to `logs/control-decks/`.
