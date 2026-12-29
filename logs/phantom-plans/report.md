# PHANTOM plans: mechanism census and candidate folds (2026-12-28)

Status: **WIP.** Source `aa9325837` builds in Release (`build/scratch/phantom/build0.DONE`, rc 0). The before/after
oracle census and held-out play A/B completed. The post-census soundness guards build in Release (engine and tests) and the
focused PHANTOM units pass (8 cases, 226 assertions). The corrected source was remeasured on Black Drain and
Dragonstorm (the two affected held-out decks), 200 games each: their aggregate win turn, digest and work units are
identical to the previous on arm. The Dragonstorm 20-game oracle census has MISS=0 and ORACLE-GAP=0, with eight
PHANTOM flags. One Dragonstorm game with 0 ms elapsed was omitted from the per-game timing diagnostic; the
200-game aggregate still matches. Full landing regression and reference validation remain.

Post-census soundness review found that the ritual fold's start-board pool is not an upper bound when an untapper can
reuse a high-yield land, a scaled mana creature can grow after another cast, or a land's output scales with
creatures/devotion. The WIP source now declines the fold on those boards, including Wirewood Lodge, Voyaging Satyr,
Marwyn and Nykthos. Outside Desperate Rituals also decline it: their splice mana can exceed the ordinary cast net.
The follow-up review also found Bloom Tender/Faeburrow Elder's colour-domain output and Deathrite Shaman's
graveyard-land mana can grow after an earlier action; the fold now declines those board sources. `test_phantom_plans.cpp`
checks tapped Lotus Field + Voyaging Satyr and a Bloom Tender whose output grows after an inert cast. The incremental
builds passed (`build/scratch/phantom/test-build2.log`, `test-build3.log`, `engine-build2.log`, `domain-build.log`,
`domain2-build.log`), the focused cases passed (latest `domain2-unit.log`), and the changed storage-lands case passed
(90 assertions). A direct Deathrite-plus-cycle menu test was removed because the search records DigDraw in the
continuation, not in top-level plan actions; it did not exercise this fold. The census and play A/B above are for the
preceding source commit and must be rechecked if the guards change their decisions.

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

## Candidate census result (2026-12-28, 21:59 UTC)

`build/scratch/phantom/census.sh` completed all four arms and wrote `cmp-light.txt` / `cmp-heavy.txt`. The oracle
reports return rc 1 when they find misses; all four produced complete reports and the comparison succeeded.

| class | light off | light on | heavy off | heavy on |
|---|---:|---:|---:|---:|
| PHANTOM | 5,409 | 4,138 | 284 | 284 |
| ORACLE-GAP | 42 | 49 | 0 | 0 |
| ENUM-GAP | 56 | 56 | 4 | 4 |
| APPLY-DROP-ORDER | 10 | 16 | 18 | 18 |

Light PHANTOM falls by 1,271 (23.5%): Worldfire 1,110→506, Cyclone 3,025→2,430, 1-drop Burn 392→343, and
Beasts 643→620. The heavy tier's PHANTOM count does not move. Light decisions move 2,024→2,008, and the play
digests for Beasts and Cyclone change, so the raw oracle-gap increase cannot be read as seven new defects on
identical decision states. The seven additional Beasts reports are one T5 plan in gi33 (Packleader, Wild Growth,
Kaheera); its engine outcome casts the first two and drops Kaheera. The paired off-arm gi33 board already has
Kaheera on the battlefield, while the on-arm board has Herald of Ilharg instead, so these are not the same
decision. Cyclone contributes eight additional
APPLY-DROP-ORDER reports (gi22 and gi30 newly appear, gi12 disappears), offset by two fewer Beasts reports. In
both gi22 and gi30, the off/on T4 boards and hands differ before the reported plan. These are changed census
decisions, not an identical-board regression claim. The pooled A/B (`ab/run_ab.sh`, 12 decks ×
200 games × two arms)
acquired the big-run lock at 21:59 UTC.

## Held-out play A/B (2026-12-28, 22:15 UTC)

`build/scratch/phantom/ab/report.txt` pairs 2,400 games, seed 9810001, at each deck's play settings. All 12 decks
meet the net <= 0 turn bar: Cyclone -2 turns, Worldfire -5, Beasts 0, all other decks 0. Total net -7 turns;
work units on/off 0.9969 and wall-milliseconds ratio 1.0100 (loaded host, not a speed verdict). Five games are
slower: Beasts gi139 and Worldfire gi49, gi57, gi141, gi166.

At depth 8 with budget 0, the first four recover their off-arm turns exactly (Beasts 5, Worldfire 4/5/5).
Worldfire gi166 is **not recovered**: off T3, on T4, and on at d8/b0 still T4. The off arm at d8/b0 remains T3.
Paired `MTG_NC_SEARCH=1` checks completed at d8/b0. The off arm loses its apparent T3 win and reaches T5
(`digest=9de2464660d2f7ea`); the on arm also reaches T5 (`digest=739baca9adf77e3b`). Thus the off-arm T3
advantage depends on revealed future information, and the changed admission does not worsen the turn when future
information is hidden. The play lines differ, so this is a turn-level clairvoyance exception rather than
byte-identical play. The other four slower games recover their off-arm turns at d8/b0. Source evidence:
`build/scratch/phantom/ab/gi166-{off,on}-nc.{out,err}` and the paired replay report.
