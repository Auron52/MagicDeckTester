# PHANTOM plans: mechanism census and candidate folds (2026-12-28)

Status: **WIP.** Source `aa9325837` builds in Release (`build/scratch/phantom/build0.DONE`, rc 0). The focused unit target, before/after oracle census and held-out play A/B are pending. Do not land from this report yet.

## Baseline mechanism census

`python3 build/scratch/phantom/ana/mech.py` over `census1227/{light,heavy}-new-flags.jsonl` grouped the first dropped action in 7,107 PHANTOM flags. This is a first-drop classification, so a plan can also contain another mechanism.

| first-drop mechanism | flags | main examples |
|---|---:|---|
| ritual itself dropped | 1,869 | Seething Song on too few sources; Worldfire 842, Cyclone 771 |
| other action with ritual in plan | 1,196 | Brainstorm, Ponder or Curator after Song; Cyclone 881 |
| companion fee plus cast | 405 | Beasts: Kaheera |
| damaged-target requirement | 360 | 1-drop Burn: Needle Drop |
| land or permanent activation | 1,208 | Myriad Landscape 518, Scrying Sheets 357, Contested Cliffs 190 |
| continuation cast | 468 | Cyclone 365, Worldfire 51 |
| other cast or X spell | 1,569 | Curator 445; Genesis Wave 139; many unrelated mechanisms |
| graveyard activation pip | 32 | Grim Lavamancer |

The first four rows are the candidate's targeted set. The other rows require separate work after this branch's verdict; this change does not claim to remove all PHANTOM flags.

## Admission sites and candidate

- `SubsetRitualPhantom` in `TurnSolver.cpp`, called at both the greedy solve and plan enumeration subset gates, declines only when a ritual cannot be funded from an optimistic supply bound, or its fixed-colour float cannot pay the plan's other coloured pips. It includes possible library/hand funders after a draw; unfamiliar effects decline the fold through `ritual_fold_inert` in `CardDatabase.cpp`. Flag: `MTG_RITUAL_PHANTOM_FOLD`, default on in the candidate.
- `SubsetDamageGatePhantom` at those same two gates rejects an all-Needle-Drop subset when no target has taken damage and neither the board nor a cast in the subset can deal it first. Flag: `MTG_DAMAGE_GATE_PHANTOM_FOLD`, default on in the candidate.
- `CollectActions` admits Kaheera's compound fee and cast. Its previous lower bound counted the fee and generic cast cost but omitted printed coloured pips. `MTG_COMPANION_PIP_BOUND` adds them only when no exceptional way to pay or reduce them is present.

All three are subset admission changes; they do not add payer branches or cast orders. The `MTG_UNPRUNED` audit arm and human play retain the full menu.

## Verification still required

1. Focused `mtg-test --test-case="phantom plans*"` and storage-lands unit test after the queued unit build.
2. Before/after oracle census: `build/scratch/phantom/census.sh`; compare class totals, deck breakdown and any new classes. A PHANTOM reduction alone is insufficient if a payable plan disappears.
3. Held-out play A/B: `build/scratch/phantom/ab/run_ab.sh`; inspect every changed game and replay any slower game at d8 b0. Check unit and CPU costs.
4. Ground truth and reference check as part of the eventual landing batch.
