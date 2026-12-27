# Mana oracle run `payerlife4-heavy`

4 decks x 20 games, seed 7310001, binary `../../../build/scratch/payer-life2/mtg.memo2`. Engine: `MTG_MANA_ORACLE=2`.

**MISS = 1633, ORACLE-GAP = 251.** Play identity with the oracle off: not checked.

```
=== MANA ORACLE leftover fold: tables=4048305 folded=384711051 checked=0 mismatch=0 conflicts=0 spills=0 ===
=== MANA ORACLE pay-table memo: lookups=6220248 hits=2172560 kept=246457 budget_full=2626908 checked=0 mismatch=0 ===
=== MANA ORACLE: decisions=598 plans=46876 skipped=0 applies=48804286 frontiers=42240018 pruned=26427547 options=48043419 engine_drops=542 gate_rejects=23466(checked 18029, skipped 5219) MISS=1633 ORACLE-GAP=251 UNMODELED=1368 CAPPED=68 ms=18565162 ===
=== MANA ORACLE classes: ORACLE-GAP=251 ENUM-GAP=2 PHANTOM=147 DOMINATED-LIFE=1605 DOMINATED-OTHER=26 DOMINATED-LAND=1178 CONTINUATION-DIFFERS=34 DROP-COVERED=166 UNMODELED=1368 CAPPED=68 CAPPED-DECISION=826 ===
=== MANA ORACLE enum-gap rejections: noop=0 hidden=0 host_blind=5 cont_land=0 provider=0 ===
=== MANA ORACLE hit-only cuts: 710625 unpayable-payment subtrees not built ===
=== MANA ORACLE order fold: 1038 order variants are an earlier order's apply (trailing activations) ===
=== MANA ORACLE hit-only cuts: 16542 frontiers below a dropped action not built ===
=== MANA ORACLE goal fold: 43957 plans, 16422 frontiers not expanded, 16 plans realised again in full, 0 checked ===
=== MANA ORACLE decision budget: 6 decisions spent it, 813 plans not audited ===
=== MANA ORACLE board memory: 0 searches capped by MTG_MANA_ORACLE_BOARD_MB, 35593711 pruned frontier boards and 13734 hit-only outcome boards given back early ===
=== MANA ORACLE shared boards: 1551001 outcome boards held for 6532958 outcomes (4981957 shared); 0 share checks ===
=== MANA ORACLE capped-plan escalation: 1778 retried, 1704 finished ===
=== MANA ORACLE unmodeled: 36 x combo-route macro ===
=== MANA ORACLE unmodeled: 992 x engine tapped a mana source outside any payment ===
=== MANA ORACLE unmodeled: 73282 x floating pool too large to enumerate set-asides ===
=== MANA ORACLE unmodeled: 4518 x gate-rejected loop / combo variant (not driven) ===
=== MANA ORACLE unmodeled: 13 x more than two any-colour land Auras on Yavimaya Coast ===
=== MANA ORACLE unmodeled: 6 x tap-ahead enumeration capped ===
=== MANA ORACLE unmodeled: 345 x untap effect chose among different lands ===
=== MANA ORACLE rollback census: lost=2 depth0=0 depth1=0 depth2=0 depth3+=0 inconsistent=0 capped=0 unfaithful=0 no-failed-payment=0 unmodeled=0 reorder=0 off-menu=2 need_in_plan=0 need_later=0 ===
```

## Per deck

| deck | decisions | plans | ENUM-GAP | DOMINATED-LIFE | DOMINATED-OTHER | ORACLE-GAP | UNMODELED | CAPPED | CAPPED-DECISION | PHANTOM | CONTINUATION-DIFFERS | DROP-COVERED | DOMINATED-LAND |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| eldrazi_displacer_flicker | 142 | 3427 | 2 | 228 | 26 | 0 | 1368 | 68 | 826 | 142 | 0 | 84 | 110 |
| fungus | 154 | 928 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 5 | 0 | 6 | 2 |
| landfall_elementals | 148 | 4891 | 0 | 2 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 67 | 372 |
| melira_pod | 154 | 38225 | 0 | 1375 | 0 | 251 | 0 | 0 | 0 | 0 | 34 | 9 | 694 |

## Rollback census

_Lost lines: APPLY-DROP split by DEPTH -- how many of the engine's mana decisions before the failing payment must be re-made (0 = the failing payment itself had a way; 1 = the payment before it, i.e. a one-step rollback); reorder = only another cast order pays (APPLY-DROP-ORDER); off-menu = a mana gate kept it off the menu (ENUM-GAP); need-later = a lost action the plan did not declare; unmodeled = every paying line rests on an engine mana choice the oracle does not drive (no depth)._

| deck | off-menu |
|---|---|
| eldrazi_displacer_flicker | 2 |

## ENUM-GAP (2 flags, 2 signatures)

_a mana gate kept this plan off the menu, yet an order and payment realise it, reaching a board no menu entry reaches._

- **eldrazi_displacer_flicker** x1 -- T3 m1 `{land=Yavimaya Coast + cast:Peregrine Drake + cast:Overgrowth@57 + cast:Training Grounds + cast:Overgrowth@13}`  
  a mana gate kept this plan off the menu, but casting Peregrine Drake > Overgrowth > Overgrowth > Training Grounds pays every action with pay1[(float only)] ; pay2[Brushland#6:C+U Conservatory#13:G Yavimaya Coast#57:C] ; pay3[Brushland#6:C+U Conservatory#13:G keep-floating {U}] ; pay4[Yavimaya Coast#57:C keep-floating {U}] ; pay5[(float only)]  
  board: board=[Brushland#6, Wild Growth#53@6, Conservatory#13, Trace of Abundance#47@6] hand=[Peregrine Drake, Overgrowth, Training Grounds, Overgrowth, Yavimaya Coast] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310016 --game-index 15`
- **eldrazi_displacer_flicker** x1 -- T3 m1 `{land=Yavimaya Coast + cast:Emiel the Blessed + cast:Cloud of Faeries}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[(float only)] ; pay2[Aether Hub#4:C+W Yavimaya Coast#57:U] ; pay3[Aether Hub#4:C+W]  
  board: board=[Aether Hub#4, Wild Growth#54@4, Fertile Ground#26@4] hand=[Emiel the Blessed, Cloud of Faeries, Fertile Ground, Fertile Ground, Trace of Abundance, Yavimaya Coast] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310015 --game-index 14`

## DOMINATED-LIFE (1605 flags, 171 signatures)

_another payment of the same plan costs less life (painlands, Ancient Tomb)._

- **melira_pod** x226 -- T5 m1 `{land=Branchloft Pathway + cast:Chord of Calling(x2) + cast:Ranger of Eos + pod:Birthing Pod}`  
  +1 life -- by paying pay1[Llanowar Wastes#38:C Llanowar Wastes#39:C Birds of Paradise#1:W Caves of Koilos#20:C] ; pay2[Branchloft Pathway#12:G Ignoble Hierarch#32:R Branchloft Pathway#15:G] ; pay3[(float only)]; the engine ended board=[Llanowar Wastes#38(T), Birds of Paradise#1(T), Llanowar Wastes#39(T), Caves of Koilos#20(T), Birthing Pod#3(T), Branchloft Pathway#12(T), Ignoble Hierarch#32(T), Celes, Rune Knight#22(T), Carrion Feeder#19(T), Branchloft Pathway#15(T)(new), Ranger of Eos#48(new), Voice of Resurgence#60(new), Murderous Redcap#45(new)] hand=[Carrion Feeder, Birds of Paradise] float=- life=14  
  board: board=[Llanowar Wastes#38, Birds of Paradise#1, Llanowar Wastes#39, Caves of Koilos#20, Birthing Pod#3, Branchloft Pathway#12, Ignoble Hierarch#32, Kitchen Finks#34, Celes, Rune Knight#22, Carrion Feeder#19] hand=[Chord of Calling, Ranger of Eos, Branchloft Pathway] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310014 --game-index 13`
- **melira_pod** x226 -- T5 m1 `{land=Branchloft Pathway + cast:Chord of Calling(x2) + cast:Ranger of Eos + pod:Birthing Pod + sacoutlet:Carrion Feeder}`  
  +1 life -- by paying pay1[Llanowar Wastes#38:C Birds of Paradise#1:W Caves of Koilos#20:C Branchloft Pathway#15:G] ; pay2[Branchloft Pathway#12:G Ignoble Hierarch#32:G] ; pay3[Llanowar Wastes#39:C] ; pay4[(float only)]; the engine ended board=[Llanowar Wastes#38(T), Llanowar Wastes#39(T), Caves of Koilos#20(T), Birthing Pod#3(T), Branchloft Pathway#12(T), Ignoble Hierarch#32(T), Celes, Rune Knight#22(T), Carrion Feeder#19(T), Branchloft Pathway#15(T)(new), Ranger of Eos#48(new), Voice of Resurgence#60(new), Murderous Redcap#45(new)] hand=[Carrion Feeder, Birds of Paradise] float=- life=14  
  board: board=[Llanowar Wastes#38, Birds of Paradise#1, Llanowar Wastes#39, Caves of Koilos#20, Birthing Pod#3, Branchloft Pathway#12, Ignoble Hierarch#32, Kitchen Finks#34, Celes, Rune Knight#22, Carrion Feeder#19] hand=[Chord of Calling, Ranger of Eos, Branchloft Pathway] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310014 --game-index 13`
- **melira_pod** x152 -- T5 m1 `{land=Llanowar Wastes + cast:Chord of Calling(x1) + pod:Birthing Pod}`  
  +1 life -- by paying pay1[Razorverge Thicket#53:G Llanowar Wastes#38:C] ; pay2[Blooming Marsh#11:G Llanowar Wastes#41:C]; the engine ended board=[Razorverge Thicket#53(T), Blooming Marsh#11(T), Melira, Sylvok Outcast#42(T), Llanowar Wastes#41(T), Birthing Pod#3(T), Llanowar Wastes#38(T)(new), Carrion Feeder#19(new), Kitchen Finks#36(new), Celes, Rune Knight#22(new)] hand=[Murderous Redcap, Reclamation Sage, Blooming Marsh] float=- life=21  
  board: board=[Razorverge Thicket#53, Blooming Marsh#11, Melira, Sylvok Outcast#42, Llanowar Wastes#41, Birthing Pod#3, Kitchen Finks#36] hand=[Murderous Redcap, Chord of Calling, Reclamation Sage, Llanowar Wastes] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310007 --game-index 6`
- **melira_pod** x78 -- T5 m1 `{land=Branchloft Pathway + cast:Chord of Calling(x2) + pod:Birthing Pod + sacoutlet:Carrion Feeder}`  
  +1 life; keeps Llanowar Wastes untapped -- by paying pay1[Birds of Paradise#1:G Branchloft Pathway#12:G] ; pay2[Llanowar Wastes#38:G Boulderloft Pathway#15:W] ; pay3[(float only)]; the engine ended board=[Llanowar Wastes#38(T), Llanowar Wastes#39(T), Caves of Koilos#20, Birthing Pod#3(T), Branchloft Pathway#12(T), Ignoble Hierarch#32, Celes, Rune Knight#22(T), Carrion Feeder#19(T), Boulderloft Pathway#15(T)(new), Voice of Resurgence#60(new), Murderous Redcap#46(new)] hand=[Ranger of Eos] float=- life=15  
  board: board=[Llanowar Wastes#38, Birds of Paradise#1, Llanowar Wastes#39, Caves of Koilos#20, Birthing Pod#3, Branchloft Pathway#12, Ignoble Hierarch#32, Kitchen Finks#34, Celes, Rune Knight#22, Carrion Feeder#19] hand=[Chord of Calling, Ranger of Eos, Branchloft Pathway] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310014 --game-index 13`
- **melira_pod** x78 -- T5 m1 `{no land + cast:Chord of Calling(x2) + pod:Birthing Pod + sacoutlet:Carrion Feeder}`  
  +1 life; keeps Llanowar Wastes untapped -- by paying pay1[Birds of Paradise#1:G Branchloft Pathway#12:G] ; pay2[Llanowar Wastes#38:G Caves of Koilos#20:C] ; pay3[(float only)]; the engine ended board=[Llanowar Wastes#38(T), Llanowar Wastes#39(T), Caves of Koilos#20(T), Birthing Pod#3(T), Branchloft Pathway#12(T), Ignoble Hierarch#32, Celes, Rune Knight#22(T), Carrion Feeder#19(T), Voice of Resurgence#60(new), Murderous Redcap#46(new), Branchloft Pathway#15(new)] hand=[Ranger of Eos] float=- life=15  
  board: board=[Llanowar Wastes#38, Birds of Paradise#1, Llanowar Wastes#39, Caves of Koilos#20, Birthing Pod#3, Branchloft Pathway#12, Ignoble Hierarch#32, Kitchen Finks#34, Celes, Rune Knight#22, Carrion Feeder#19] hand=[Chord of Calling, Ranger of Eos, Branchloft Pathway] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310014 --game-index 13`
- **melira_pod** x65 -- T4 m1 `{land=Branchloft Pathway + cast:Chord of Calling(x1) + pod:Birthing Pod}`  
  +1 life -- by paying pay1[Razorverge Thicket#50:G Ignoble Hierarch#32:G] ; pay2[Caves of Koilos#20:C Llanowar Wastes#41:C Branchloft Pathway#14:G]; the engine ended board=[Razorverge Thicket#50(T), Caves of Koilos#20(T), Llanowar Wastes#41(T), Birthing Pod#6(T), Kitchen Finks#34(T), Ranger of Eos#48(T), Branchloft Pathway#14(T)(new), Carrion Feeder#16(new), Voice of Resurgence#60(new)] hand=[Darkbore Pathway, Carrion Feeder, Birds of Paradise] float=- life=19  
  board: board=[Razorverge Thicket#50, Ignoble Hierarch#32, Caves of Koilos#20, Llanowar Wastes#41, Birthing Pod#6, Kitchen Finks#34, Ranger of Eos#48] hand=[Branchloft Pathway, Darkbore Pathway, Carrion Feeder, Birds of Paradise, Chord of Calling] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310005 --game-index 4`
- **melira_pod** x65 -- T4 m1 `{land=Darkbore Pathway + cast:Chord of Calling(x1) + pod:Birthing Pod}`  
  +1 life -- by paying pay1[Razorverge Thicket#50:G Ignoble Hierarch#32:G] ; pay2[Caves of Koilos#20:C Llanowar Wastes#41:C Slitherbore Pathway#26:G]; the engine ended board=[Razorverge Thicket#50(T), Caves of Koilos#20(T), Llanowar Wastes#41(T), Birthing Pod#6(T), Kitchen Finks#34(T), Ranger of Eos#48(T), Slitherbore Pathway#26(T)(new), Carrion Feeder#16(new), Voice of Resurgence#60(new)] hand=[Branchloft Pathway, Carrion Feeder, Birds of Paradise] float=- life=19  
  board: board=[Razorverge Thicket#50, Ignoble Hierarch#32, Caves of Koilos#20, Llanowar Wastes#41, Birthing Pod#6, Kitchen Finks#34, Ranger of Eos#48] hand=[Branchloft Pathway, Darkbore Pathway, Carrion Feeder, Birds of Paradise, Chord of Calling] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310005 --game-index 4`
- **melira_pod** x60 -- T5 m1 `{land=Branchloft Pathway + cast:Chord of Calling(x3) + pod:Birthing Pod + sacoutlet:Carrion Feeder}`  
  +1 life; keeps Llanowar Wastes untapped -- by paying pay1[Birds of Paradise#1:G Branchloft Pathway#12:G Boulderloft Pathway#15:W] ; pay2[Llanowar Wastes#38:G Caves of Koilos#20:C] ; pay3[(float only)]; the engine ended board=[Llanowar Wastes#38(T), Llanowar Wastes#39(T), Caves of Koilos#20(T), Birthing Pod#3(T), Branchloft Pathway#12(T), Ignoble Hierarch#32, Celes, Rune Knight#22(T), Carrion Feeder#19(T), Boulderloft Pathway#15(T)(new), Kitchen Finks#37(new), Murderous Redcap#46(new)] hand=[Ranger of Eos] float=- life=17  
  board: board=[Llanowar Wastes#38, Birds of Paradise#1, Llanowar Wastes#39, Caves of Koilos#20, Birthing Pod#3, Branchloft Pathway#12, Ignoble Hierarch#32, Kitchen Finks#34, Celes, Rune Knight#22, Carrion Feeder#19] hand=[Chord of Calling, Ranger of Eos, Branchloft Pathway] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310014 --game-index 13`
- **melira_pod** x36 -- T5 m1 `{land=Branchloft Pathway + cast:Chord of Calling(x2) + pod:Birthing Pod}`  
  +1 life; keeps Llanowar Wastes untapped -- by paying pay1[Llanowar Wastes#38:G Birds of Paradise#1:G] ; pay2[Branchloft Pathway#12:G Boulderloft Pathway#15:W]; the engine ended board=[Llanowar Wastes#38(T), Llanowar Wastes#39(T), Caves of Koilos#20, Birthing Pod#3(T), Branchloft Pathway#12(T), Ignoble Hierarch#32, Kitchen Finks#34(T), Celes, Rune Knight#22(T), Carrion Feeder#19(T), Boulderloft Pathway#15(T)(new), Voice of Resurgence#60(new), Bloodthrone Vampire#7(new)] hand=[Ranger of Eos] float=- life=15  
  board: board=[Llanowar Wastes#38, Birds of Paradise#1, Llanowar Wastes#39, Caves of Koilos#20, Birthing Pod#3, Branchloft Pathway#12, Ignoble Hierarch#32, Kitchen Finks#34, Celes, Rune Knight#22, Carrion Feeder#19] hand=[Chord of Calling, Ranger of Eos, Branchloft Pathway] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310014 --game-index 13`
- **melira_pod** x36 -- T5 m1 `{no land + cast:Chord of Calling(x2) + pod:Birthing Pod}`  
  +1 life; keeps Llanowar Wastes untapped -- by paying pay1[Llanowar Wastes#38:G Birds of Paradise#1:G] ; pay2[Caves of Koilos#20:C Branchloft Pathway#12:G]; the engine ended board=[Llanowar Wastes#38(T), Llanowar Wastes#39(T), Caves of Koilos#20(T), Birthing Pod#3(T), Branchloft Pathway#12(T), Ignoble Hierarch#32, Kitchen Finks#34(T), Celes, Rune Knight#22(T), Carrion Feeder#19(T), Voice of Resurgence#60(new), Bloodthrone Vampire#7(new), Branchloft Pathway#15(new)] hand=[Ranger of Eos] float=- life=15  
  board: board=[Llanowar Wastes#38, Birds of Paradise#1, Llanowar Wastes#39, Caves of Koilos#20, Birthing Pod#3, Branchloft Pathway#12, Ignoble Hierarch#32, Kitchen Finks#34, Celes, Rune Knight#22, Carrion Feeder#19] hand=[Chord of Calling, Ranger of Eos, Branchloft Pathway] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310014 --game-index 13`
- **melira_pod** x30 -- T5 m1 `{land=Branchloft Pathway + cast:Chord of Calling(x3) + pod:Birthing Pod}`  
  +1 life; keeps Llanowar Wastes untapped -- by paying pay1[Llanowar Wastes#38:G Birds of Paradise#1:G Caves of Koilos#20:C] ; pay2[Branchloft Pathway#12:G Boulderloft Pathway#15:W]; the engine ended board=[Llanowar Wastes#38(T), Llanowar Wastes#39(T), Caves of Koilos#20(T), Birthing Pod#3(T), Branchloft Pathway#12(T), Ignoble Hierarch#32, Kitchen Finks#34(T), Celes, Rune Knight#22(T), Carrion Feeder#19(T), Boulderloft Pathway#15(T)(new), Kitchen Finks#37(new), Voice of Resurgence#60(new)] hand=[Ranger of Eos] float=- life=17  
  board: board=[Llanowar Wastes#38, Birds of Paradise#1, Llanowar Wastes#39, Caves of Koilos#20, Birthing Pod#3, Branchloft Pathway#12, Ignoble Hierarch#32, Kitchen Finks#34, Celes, Rune Knight#22, Carrion Feeder#19] hand=[Chord of Calling, Ranger of Eos, Branchloft Pathway] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310014 --game-index 13`
- **melira_pod** x22 -- T5 m1 `{land=Darkbore Pathway + cast:Melira, Sylvok Outcast + pod:Birthing Pod + pod:Birthing Pod}`  
  +2 life -- by paying pay1[Ignoble Hierarch#31:G Darkbore Pathway#27:B] ; pay2[Branchloft Pathway#12:G] ; pay3[Razorverge Thicket#50:G Razorverge Thicket#51:G] ; pay4[(no payment exists)]; the engine ended board=[Razorverge Thicket#50(T), Razorverge Thicket#51(T), Carrion Feeder#16, Branchloft Pathway#12(T), Birthing Pod#3(T), Birthing Pod#4(T), Darkbore Pathway#27(T)(new), Melira, Sylvok Outcast#43(new), Bloodthrone Vampire#7(new), Murderous Redcap#46(new)] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod] float=- life=8  
  board: board=[Razorverge Thicket#50, Razorverge Thicket#51, Carrion Feeder#16, Branchloft Pathway#12, Ignoble Hierarch#31, Birthing Pod#3, Birthing Pod#4, Recruiter of the Guard#55] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod, Melira, Sylvok Outcast, Darkbore Pathway] float=- life=12  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310009 --game-index 8`
- ... 159 more signatures in flags.jsonl

## DOMINATED-OTHER (26 flags, 14 signatures)

_another payment keeps a resource the engine's spends (energy, counters)._

- **eldrazi_displacer_flicker** x7 -- T4 m1 `{land=Mariposa Military Base + cast:Training Grounds + cast:Trace of Abundance@3 + cast:Eldrazi Displacer + cast:Living Wish}`  
  +1 energy -- by paying pay1[Brushland#6:W] ; pay2[Aether Hub#3:C+W+U] ; pay3[Mariposa Military Base#35:C Mariposa Military Base#36:C keep-floating {G}{C}] ; pay4[(float only)]; the engine ended board=[Aether Hub#3(T), Brushland#6(T), Fertile Ground#25@3, Mariposa Military Base#35(T), Overgrowth#38@6, Mariposa Military Base#36(T)(new), Trace of Abundance#47(new)@3, Training Grounds#51(new), Eldrazi Displacer#200003(new)] hand=[Cloud of Faeries] float=- life=18  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3, Mariposa Military Base#35, Overgrowth#38@6] hand=[Mariposa Military Base, Training Grounds, Trace of Abundance, Eldrazi Displacer, Living Wish] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x3 -- T3 m1 `{land=Mariposa Military Base + cast:Training Grounds}`  
  +1 energy -- by paying pay1[Aether Hub#3:C+U]; the engine ended board=[Aether Hub#3(T), Brushland#6, Fertile Ground#25@3, Mariposa Military Base#35(new), Training Grounds#51(new)] hand=[Mariposa Military Base, Overgrowth, Living Wish, Trace of Abundance] float={*x1} life=19  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3] hand=[Mariposa Military Base, Mariposa Military Base, Overgrowth, Living Wish, Training Grounds, Trace of Abundance] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x2 -- T3 m1 `{land=Mariposa Military Base + cast:Trace of Abundance@3}`  
  +1 energy -- by paying pay1[Aether Hub#3:C+W Brushland#6:G]; the engine ended board=[Aether Hub#3(T), Brushland#6(T), Fertile Ground#25@3, Mariposa Military Base#35(new), Trace of Abundance#47(new)@3] hand=[Mariposa Military Base, Overgrowth, Living Wish, Training Grounds] float={*x1} life=18  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3] hand=[Mariposa Military Base, Mariposa Military Base, Overgrowth, Living Wish, Training Grounds, Trace of Abundance] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x2 -- T3 m1 `{no land + cast:Training Grounds}`  
  +1 energy -- by paying pay1[Aether Hub#3:C+U]; the engine ended board=[Aether Hub#3(T), Brushland#6, Fertile Ground#25@3, Training Grounds#51(new)] hand=[Mariposa Military Base, Mariposa Military Base, Overgrowth, Living Wish, Trace of Abundance] float={*x1} life=19  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3] hand=[Mariposa Military Base, Mariposa Military Base, Overgrowth, Living Wish, Training Grounds, Trace of Abundance] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x2 -- T4 m1 `{land=Mariposa Military Base + cast:Training Grounds + act:Mariposa Military Base(x1)}`  
  +1 energy -- by paying pay1[Aether Hub#3:C+U Mariposa Military Base#36:C] ; pay2[Brushland#6:C]; the engine ended board=[Aether Hub#3(T), Brushland#6(T), Fertile Ground#25@3, Mariposa Military Base#35(T), Overgrowth#38@6, Mariposa Military Base#36(T)(new), Training Grounds#51(new)] hand=[Trace of Abundance, Eldrazi Displacer, Living Wish, Cloud of Faeries] float=- life=19  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3, Mariposa Military Base#35, Overgrowth#38@6] hand=[Mariposa Military Base, Training Grounds, Trace of Abundance, Eldrazi Displacer, Living Wish] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x2 -- T4 m1 `{no land + cast:Cloud of Faeries + cast:Cloud of Faeries + cast:Fertile Ground@5}`  
  +1 energy; keeps Mariposa Military Base untapped -- by paying pay1[Conservatory#16:G Mariposa Military Base#37:C] ; pay2[(float only)] ; pay3[Aether Hub#5:C+U] ; pay4[Aether Hub#5:C+U] ; pay5[(float only)]; the engine ended board=[Conservatory#16, Mariposa Military Base#37(T), Aether Hub#5, Eldrazi Displacer#18, Fertile Ground#26(new)@5, Cloud of Faeries#12(new), Cloud of Faeries#10(new)] hand=[Trace of Abundance, Conservatory] float={*x1} life=20  
  board: board=[Conservatory#16, Mariposa Military Base#37, Aether Hub#5, Eldrazi Displacer#18] hand=[Cloud of Faeries, Cloud of Faeries, Trace of Abundance, Conservatory, Fertile Ground] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310010 --game-index 9`
- **eldrazi_displacer_flicker** x1 -- T3 m1 `{no land + cast:Trace of Abundance@3}`  
  +1 energy -- by paying pay1[Aether Hub#3:C+W Brushland#6:G]; the engine ended board=[Aether Hub#3(T), Brushland#6(T), Fertile Ground#25@3, Trace of Abundance#47(new)@3] hand=[Mariposa Military Base, Mariposa Military Base, Overgrowth, Living Wish, Training Grounds] float={*x1} life=18  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3] hand=[Mariposa Military Base, Mariposa Military Base, Overgrowth, Living Wish, Training Grounds, Trace of Abundance] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x1 -- T4 m1 `{land=Mariposa Military Base + cast:Trace of Abundance@6 + cast:Eldrazi Displacer}`  
  +1 energy -- by paying pay1[Brushland#6:W Aether Hub#3:C+W] ; pay2[(float only)]; the engine ended board=[Aether Hub#3(T), Brushland#6(T), Fertile Ground#25@3, Mariposa Military Base#35, Overgrowth#38@6, Mariposa Military Base#36(new), Trace of Abundance#47(new)@6, Eldrazi Displacer#200003(new)] hand=[Training Grounds, Living Wish] float={*x1} life=18  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3, Mariposa Military Base#35, Overgrowth#38@6] hand=[Mariposa Military Base, Training Grounds, Trace of Abundance, Eldrazi Displacer, Living Wish] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x1 -- T4 m1 `{no land + cast:Trace of Abundance@6 + cast:Eldrazi Displacer}`  
  +1 energy -- by paying pay1[Brushland#6:W Aether Hub#3:C+W] ; pay2[(float only)]; the engine ended board=[Aether Hub#3(T), Brushland#6(T), Fertile Ground#25@3, Mariposa Military Base#35, Overgrowth#38@6, Trace of Abundance#47(new)@6, Eldrazi Displacer#200003(new)] hand=[Mariposa Military Base, Training Grounds, Living Wish] float={*x1} life=18  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3, Mariposa Military Base#35, Overgrowth#38@6] hand=[Mariposa Military Base, Training Grounds, Trace of Abundance, Eldrazi Displacer, Living Wish] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x1 -- T4 m1 `{no land + cast:Trace of Abundance@6 + cast:Living Wish}`  
  +1 energy -- by paying pay1[Brushland#6:W Aether Hub#3:C+U] ; pay2[(float only)]; the engine ended board=[Aether Hub#3(T), Brushland#6(T), Fertile Ground#25@3, Mariposa Military Base#35, Overgrowth#38@6, Trace of Abundance#47(new)@6, Mariposa Military Base#36(new)] hand=[Training Grounds, Eldrazi Displacer, Cloud of Faeries] float={G}{*x1} life=18  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3, Mariposa Military Base#35, Overgrowth#38@6] hand=[Mariposa Military Base, Training Grounds, Trace of Abundance, Eldrazi Displacer, Living Wish] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x1 -- T4 m1 `{land=Brushland + cast:Trace of Abundance@4 + cast:Overgrowth@4 + cast:Trace of Abundance@4}`  
  +1 energy -- by paying pay1[Kitchen#29:G Mariposa Military Base#37:C Brushland#6:C] ; pay2[Aether Hub#4:C+W] ; pay3[(no payment exists)]; the engine ended board=[Kitchen#29(T), Aether Hub#4(T), Mariposa Military Base#37(T), Fertile Ground#26@4, Cloud of Faeries#200002, Eldrazi Displacer#18, Brushland#6(T)(new), Overgrowth#39(new)@4, Trace of Abundance#49(new)@4] hand=[Trace of Abundance] float={G}{*x1} life=20  
  board: board=[Kitchen#29, Aether Hub#4, Mariposa Military Base#37, Fertile Ground#26@4, Cloud of Faeries#200002, Eldrazi Displacer#18] hand=[Trace of Abundance, Overgrowth, Trace of Abundance, Brushland] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310009 --game-index 8`
- **eldrazi_displacer_flicker** x1 -- T4 m1 `{land=Brushland + cast:Trace of Abundance@4 + cast:Overgrowth@4}`  
  +1 energy -- by paying pay1[Kitchen#29:G Mariposa Military Base#37:C Brushland#6:C] ; pay2[Aether Hub#4:C+W] ; pay3[(no payment exists)]; the engine ended board=[Kitchen#29(T), Aether Hub#4(T), Mariposa Military Base#37(T), Fertile Ground#26@4, Cloud of Faeries#200002, Eldrazi Displacer#18, Brushland#6(T)(new), Overgrowth#39(new)@4, Trace of Abundance#49(new)@4] hand=[Trace of Abundance] float={G}{*x1} life=20  
  board: board=[Kitchen#29, Aether Hub#4, Mariposa Military Base#37, Fertile Ground#26@4, Cloud of Faeries#200002, Eldrazi Displacer#18] hand=[Trace of Abundance, Overgrowth, Trace of Abundance, Brushland] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310009 --game-index 8`
- ... 2 more signatures in flags.jsonl

## ORACLE-GAP (251 flags, 10 signatures)

_the oracle could not reproduce the engine's own outcome -- the oracle is incomplete here._

- **melira_pod** x108 -- T5 m1 `{land=Darkbore Pathway + cast:Chord of Calling(x2) + pod:Birthing Pod + pod:Birthing Pod}`  
  4 oracle outcomes, none covers the engine's -- nearest pay1[Razorverge Thicket#50:G Branchloft Pathway#12:G Ignoble Hierarch#31:G] ; pay2[Darkbore Pathway#27:B] ; pay3[Razorverge Thicket#51:G]: Birthing Pod#4 tapped by oracle only; life engine 10 oracle 8; same core; float engine - oracle -; engine ended board=[Razorverge Thicket#50(T), Razorverge Thicket#51(T), Carrion Feeder#16(T), Branchloft Pathway#12(T), Birthing Pod#3(T), Birthing Pod#4, Recruiter of the Guard#55(T), Darkbore Pathway#27(T)(new), Bloodthrone Vampire#7(new)] hand=[Ravenous Chupacabra, Birthing Pod, Melira, Sylvok Outcast] float=- life=10  
  board: board=[Razorverge Thicket#50, Razorverge Thicket#51, Carrion Feeder#16, Branchloft Pathway#12, Ignoble Hierarch#31, Birthing Pod#3, Birthing Pod#4, Recruiter of the Guard#55] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod, Melira, Sylvok Outcast, Darkbore Pathway] float=- life=12  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310009 --game-index 8`
- **melira_pod** x108 -- T5 m1 `{land=Darkbore Pathway + cast:Chord of Calling(x2) + pod:Birthing Pod + pod:Birthing Pod}`  
  7 oracle outcomes, none covers the engine's -- nearest pay1[Branchloft Pathway#12:G Ignoble Hierarch#31:G Slitherbore Pathway#27:G] ; pay2[Razorverge Thicket#50:G] ; pay3[Razorverge Thicket#51:G]: Birthing Pod#4 tapped by oracle only; life engine 10 oracle 8; same core; float engine - oracle -; engine ended board=[Razorverge Thicket#50(T), Razorverge Thicket#51(T), Carrion Feeder#16(T), Branchloft Pathway#12(T), Birthing Pod#3(T), Birthing Pod#4, Recruiter of the Guard#55(T), Slitherbore Pathway#27(T)(new), Bloodthrone Vampire#7(new)] hand=[Ravenous Chupacabra, Birthing Pod, Melira, Sylvok Outcast] float=- life=10  
  board: board=[Razorverge Thicket#50, Razorverge Thicket#51, Carrion Feeder#16, Branchloft Pathway#12, Ignoble Hierarch#31, Birthing Pod#3, Birthing Pod#4, Recruiter of the Guard#55] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod, Melira, Sylvok Outcast, Darkbore Pathway] float=- life=12  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310009 --game-index 8`
- **melira_pod** x8 -- T5 m1 `{land=Darkbore Pathway + cast:Melira, Sylvok Outcast + pod:Birthing Pod + pod:Birthing Pod}`  
  8 oracle outcomes, none covers the engine's -- nearest pay1[Ignoble Hierarch#31:G Darkbore Pathway#27:B] ; pay2[Branchloft Pathway#12:G] ; pay3[Razorverge Thicket#50:G Razorverge Thicket#51:G]: Razorverge Thicket#51 tapped by oracle only; Birthing Pod#4 tapped by oracle only; same core; float engine - oracle -; engine ended board=[Razorverge Thicket#50(T), Razorverge Thicket#51, Carrion Feeder#16, Branchloft Pathway#12(T), Birthing Pod#3(T), Birthing Pod#4, Recruiter of the Guard#55, Darkbore Pathway#27(T)(new), Melira, Sylvok Outcast#43(new)] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod] float=- life=10  
  board: board=[Razorverge Thicket#50, Razorverge Thicket#51, Carrion Feeder#16, Branchloft Pathway#12, Ignoble Hierarch#31, Birthing Pod#3, Birthing Pod#4, Recruiter of the Guard#55] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod, Melira, Sylvok Outcast, Darkbore Pathway] float=- life=12  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310009 --game-index 8`
- **melira_pod** x8 -- T5 m1 `{land=Darkbore Pathway + cast:Melira, Sylvok Outcast + pod:Birthing Pod + pod:Birthing Pod}`  
  14 oracle outcomes, none covers the engine's -- nearest pay1[Ignoble Hierarch#31:B Slitherbore Pathway#27:G] ; pay2[Branchloft Pathway#12:G] ; pay3[Razorverge Thicket#50:G Razorverge Thicket#51:G]: Razorverge Thicket#51 tapped by oracle only; Birthing Pod#4 tapped by oracle only; same core; float engine - oracle -; engine ended board=[Razorverge Thicket#50(T), Razorverge Thicket#51, Carrion Feeder#16, Branchloft Pathway#12(T), Birthing Pod#3(T), Birthing Pod#4, Recruiter of the Guard#55, Slitherbore Pathway#27(T)(new), Melira, Sylvok Outcast#43(new)] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod] float=- life=10  
  board: board=[Razorverge Thicket#50, Razorverge Thicket#51, Carrion Feeder#16, Branchloft Pathway#12, Ignoble Hierarch#31, Birthing Pod#3, Birthing Pod#4, Recruiter of the Guard#55] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod, Melira, Sylvok Outcast, Darkbore Pathway] float=- life=12  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310009 --game-index 8`
- **melira_pod** x6 -- T5 m1 `{no land + cast:Melira, Sylvok Outcast + pod:Birthing Pod + pod:Birthing Pod}`  
  4 oracle outcomes, none covers the engine's -- nearest pay1[Branchloft Pathway#12:G Ignoble Hierarch#31:B] ; pay2[Razorverge Thicket#50:G] ; pay3[Razorverge Thicket#51:G]: Birthing Pod#4 tapped by oracle only; life engine 10 oracle 8; same core; float engine - oracle -; engine ended board=[Razorverge Thicket#50(T), Razorverge Thicket#51(T), Carrion Feeder#16, Branchloft Pathway#12(T), Birthing Pod#3(T), Birthing Pod#4, Recruiter of the Guard#55, Melira, Sylvok Outcast#43(new)] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod, Darkbore Pathway] float=- life=10  
  board: board=[Razorverge Thicket#50, Razorverge Thicket#51, Carrion Feeder#16, Branchloft Pathway#12, Ignoble Hierarch#31, Birthing Pod#3, Birthing Pod#4, Recruiter of the Guard#55] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod, Melira, Sylvok Outcast, Darkbore Pathway] float=- life=12  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310009 --game-index 8`
- **melira_pod** x3 -- T5 m1 `{land=Darkbore Pathway + cast:Birthing Pod + pod:Birthing Pod + pod:Birthing Pod}`  
  5 oracle outcomes, none covers the engine's -- nearest pay1[Branchloft Pathway#12:G Ignoble Hierarch#31:B Darkbore Pathway#27:B] ; pay2[Razorverge Thicket#50:G] ; pay3[Razorverge Thicket#51:G]: Birthing Pod#4 tapped by oracle only; life engine 8 oracle 6; same core; float engine - oracle -; engine ended board=[Razorverge Thicket#50(T), Razorverge Thicket#51(T), Carrion Feeder#16, Branchloft Pathway#12(T), Birthing Pod#3(T), Birthing Pod#4, Recruiter of the Guard#55, Darkbore Pathway#27(T)(new), Birthing Pod#5(new)] hand=[Chord of Calling, Ravenous Chupacabra, Melira, Sylvok Outcast] float=- life=8  
  board: board=[Razorverge Thicket#50, Razorverge Thicket#51, Carrion Feeder#16, Branchloft Pathway#12, Ignoble Hierarch#31, Birthing Pod#3, Birthing Pod#4, Recruiter of the Guard#55] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod, Melira, Sylvok Outcast, Darkbore Pathway] float=- life=12  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310009 --game-index 8`
- **melira_pod** x3 -- T5 m1 `{land=Darkbore Pathway + cast:Birthing Pod + pod:Birthing Pod + pod:Birthing Pod}`  
  5 oracle outcomes, none covers the engine's -- nearest pay1[Branchloft Pathway#12:G Ignoble Hierarch#31:B Slitherbore Pathway#27:G] ; pay2[Razorverge Thicket#50:G] ; pay3[Razorverge Thicket#51:G]: Birthing Pod#4 tapped by oracle only; life engine 8 oracle 6; same core; float engine - oracle -; engine ended board=[Razorverge Thicket#50(T), Razorverge Thicket#51(T), Carrion Feeder#16, Branchloft Pathway#12(T), Birthing Pod#3(T), Birthing Pod#4, Recruiter of the Guard#55, Slitherbore Pathway#27(T)(new), Birthing Pod#5(new)] hand=[Chord of Calling, Ravenous Chupacabra, Melira, Sylvok Outcast] float=- life=8  
  board: board=[Razorverge Thicket#50, Razorverge Thicket#51, Carrion Feeder#16, Branchloft Pathway#12, Ignoble Hierarch#31, Birthing Pod#3, Birthing Pod#4, Recruiter of the Guard#55] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod, Melira, Sylvok Outcast, Darkbore Pathway] float=- life=12  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310009 --game-index 8`
- **melira_pod** x3 -- T5 m1 `{no land + pod:Birthing Pod + pod:Birthing Pod}`  
  3 oracle outcomes, none covers the engine's -- nearest pay1[Branchloft Pathway#12:G Ignoble Hierarch#31:B] ; pay2[Razorverge Thicket#50:G Razorverge Thicket#51:G]: Razorverge Thicket#51 tapped by oracle only; Birthing Pod#4 tapped by oracle only; same core; float engine - oracle -; engine ended board=[Razorverge Thicket#50(T), Razorverge Thicket#51, Carrion Feeder#16, Branchloft Pathway#12(T), Birthing Pod#3(T), Birthing Pod#4, Recruiter of the Guard#55] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod, Melira, Sylvok Outcast, Darkbore Pathway] float=- life=12  
  board: board=[Razorverge Thicket#50, Razorverge Thicket#51, Carrion Feeder#16, Branchloft Pathway#12, Ignoble Hierarch#31, Birthing Pod#3, Birthing Pod#4, Recruiter of the Guard#55] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod, Melira, Sylvok Outcast, Darkbore Pathway] float=- life=12  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310009 --game-index 8`
- **melira_pod** x2 -- T5 m1 `{land=Darkbore Pathway + cast:Melira, Sylvok Outcast + pod:Birthing Pod + pod:Birthing Pod}`  
  8 oracle outcomes, none covers the engine's -- nearest pay1[Ignoble Hierarch#31:G Darkbore Pathway#27:B] ; pay2[Branchloft Pathway#12:G] ; pay3[Razorverge Thicket#50:G Razorverge Thicket#51:G]: Razorverge Thicket#51 tapped by oracle only; Carrion Feeder#16 only in engine; Birthing Pod#4 tapped by oracle only; graveyard size differs; float engine - oracle -; engine ended board=[Razorverge Thicket#50(T), Razorverge Thicket#51, Carrion Feeder#16, Branchloft Pathway#12(T), Birthing Pod#3(T), Birthing Pod#4, Recruiter of the Guard#55, Darkbore Pathway#27(T)(new), Melira, Sylvok Outcast#43(new)] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod] float=- life=10  
  board: board=[Razorverge Thicket#50, Razorverge Thicket#51, Carrion Feeder#16, Branchloft Pathway#12, Ignoble Hierarch#31, Birthing Pod#3, Birthing Pod#4, Recruiter of the Guard#55] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod, Melira, Sylvok Outcast, Darkbore Pathway] float=- life=12  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310009 --game-index 8`
- **melira_pod** x2 -- T5 m1 `{land=Darkbore Pathway + cast:Melira, Sylvok Outcast + pod:Birthing Pod + pod:Birthing Pod}`  
  14 oracle outcomes, none covers the engine's -- nearest pay1[Ignoble Hierarch#31:B Slitherbore Pathway#27:G] ; pay2[Branchloft Pathway#12:G] ; pay3[Razorverge Thicket#50:G Razorverge Thicket#51:G]: Razorverge Thicket#51 tapped by oracle only; Carrion Feeder#16 only in engine; Birthing Pod#4 tapped by oracle only; graveyard size differs; float engine - oracle -; engine ended board=[Razorverge Thicket#50(T), Razorverge Thicket#51, Carrion Feeder#16, Branchloft Pathway#12(T), Birthing Pod#3(T), Birthing Pod#4, Recruiter of the Guard#55, Slitherbore Pathway#27(T)(new), Melira, Sylvok Outcast#43(new)] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod] float=- life=10  
  board: board=[Razorverge Thicket#50, Razorverge Thicket#51, Carrion Feeder#16, Branchloft Pathway#12, Ignoble Hierarch#31, Birthing Pod#3, Birthing Pod#4, Recruiter of the Guard#55] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod, Melira, Sylvok Outcast, Darkbore Pathway] float=- life=12  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310009 --game-index 8`

## UNMODELED (1368 flags, 343 signatures)

_the oracle cannot drive something this plan needs, so it gives no verdict._

- **eldrazi_displacer_flicker** x43 -- T3 m1 `{no land + cast:Living Wish}`  
  a mana choice the oracle does not drive: (an engine tap-ahead before an untap effect)  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3] hand=[Mariposa Military Base, Mariposa Military Base, Overgrowth, Living Wish, Training Grounds, Trace of Abundance] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x30 -- T2 m1 `{land=Brushland + cast:Living Wish}`  
  a mana choice the oracle does not drive: (an engine tap-ahead before an untap effect)  
  board: board=[Kitchen#29] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Adarkar Wastes, Fertile Ground, Brushland, Emiel the Blessed] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 4`
- **eldrazi_displacer_flicker** x24 -- T2 m1 `{land=Mariposa Military Base + cast:Cloud of Faeries + cast:Living Wish + cast:Fertile Ground@35 + cast:Emiel the Blessed + cast:Cloud of Faeries}`  
  a mana choice the oracle does not drive: (an engine tap-ahead before an untap effect)  
  board: board=[Brushland#6, Wild Growth#53@6] hand=[Cloud of Faeries, Living Wish, Fertile Ground, Emiel the Blessed, Mariposa Military Base, Cloud of Faeries, Training Grounds] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310011 --game-index 10`
- **eldrazi_displacer_flicker** x20 -- T3 m1 `{land=Mariposa Military Base + cast:Eldrazi Displacer + cast:Cloud of Faeries}`  
  a mana choice the oracle does not drive: (an untap effect's choice of lands)  
  board: board=[Kitchen#29, Aether Hub#4] hand=[Mariposa Military Base, Eldrazi Displacer, Trace of Abundance, Overgrowth, Trace of Abundance, Cloud of Faeries, Fertile Ground] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310009 --game-index 8`
- **eldrazi_displacer_flicker** x19 -- T3 m1 `{land=Mariposa Military Base + cast:Living Wish}`  
  a mana choice the oracle does not drive: (an engine tap-ahead before an untap effect)  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3] hand=[Mariposa Military Base, Mariposa Military Base, Overgrowth, Living Wish, Training Grounds, Trace of Abundance] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x18 -- T2 m1 `{land=Mariposa Military Base + cast:Cloud of Faeries + cast:Living Wish + cast:Fertile Ground@35 + cast:Cloud of Faeries + cast:Training Grounds}`  
  a mana choice the oracle does not drive: (an engine tap-ahead before an untap effect)  
  board: board=[Brushland#6, Wild Growth#53@6] hand=[Cloud of Faeries, Living Wish, Fertile Ground, Emiel the Blessed, Mariposa Military Base, Cloud of Faeries, Training Grounds] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310011 --game-index 10`
- **eldrazi_displacer_flicker** x18 -- T2 m1 `{land=Mariposa Military Base + cast:Cloud of Faeries + cast:Living Wish + cast:Fertile Ground@35 + cast:Cloud of Faeries}`  
  a mana choice the oracle does not drive: (an engine tap-ahead before an untap effect)  
  board: board=[Brushland#6, Wild Growth#53@6] hand=[Cloud of Faeries, Living Wish, Fertile Ground, Emiel the Blessed, Mariposa Military Base, Cloud of Faeries, Training Grounds] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310011 --game-index 10`
- **eldrazi_displacer_flicker** x18 -- T2 m1 `{land=Mariposa Military Base + cast:Cloud of Faeries + cast:Living Wish + cast:Fertile Ground@35 + cast:Training Grounds}`  
  a mana choice the oracle does not drive: (an engine tap-ahead before an untap effect)  
  board: board=[Brushland#6, Wild Growth#53@6] hand=[Cloud of Faeries, Living Wish, Fertile Ground, Emiel the Blessed, Mariposa Military Base, Cloud of Faeries, Training Grounds] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310011 --game-index 10`
- **eldrazi_displacer_flicker** x18 -- T2 m1 `{land=Mariposa Military Base + cast:Cloud of Faeries + cast:Living Wish + cast:Fertile Ground@35}`  
  a mana choice the oracle does not drive: (an engine tap-ahead before an untap effect)  
  board: board=[Brushland#6, Wild Growth#53@6] hand=[Cloud of Faeries, Living Wish, Fertile Ground, Emiel the Blessed, Mariposa Military Base, Cloud of Faeries, Training Grounds] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310011 --game-index 10`
- **eldrazi_displacer_flicker** x18 -- T2 m1 `{land=Mariposa Military Base + cast:Fertile Ground@35 + cast:Living Wish + cast:Cloud of Faeries}`  
  a mana choice the oracle does not drive: (an engine tap-ahead before an untap effect)  
  board: board=[Brushland#9, Wild Growth#56@9] hand=[Mariposa Military Base, Fertile Ground, Conservatory, Living Wish, Cloud of Faeries] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310014 --game-index 13`
- **eldrazi_displacer_flicker** x16 -- T2 m1 `{land=Brushland + cast:Cloud of Faeries + cast:Living Wish}`  
  a mana choice the oracle does not drive: (an engine tap-ahead before an untap effect)  
  board: board=[Kitchen#29] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Adarkar Wastes, Fertile Ground, Brushland, Emiel the Blessed] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 4`
- **eldrazi_displacer_flicker** x16 -- T2 m1 `{land=Adarkar Wastes + cast:Living Wish}`  
  a mana choice the oracle does not drive: (an engine tap-ahead before an untap effect)  
  board: board=[Kitchen#29] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Adarkar Wastes, Fertile Ground, Brushland, Emiel the Blessed] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 4`
- ... 331 more signatures in flags.jsonl

## CAPPED (68 flags, 39 signatures)

_the payment search hit MTG_MANA_ORACLE_NODES and then the _RETRY escalation (400000); the complete side is partial._

- **eldrazi_displacer_flicker** x7 -- T4 m1 `{no land + cast:Eldrazi Displacer + blink:Eldrazi Displacer(x28)}`  
  payment search hit 400000 applies (MTG_MANA_ORACLE_NODES, then _RETRY); the complete side is partial for this plan  
  board: board=[Brushland#6, Wild Growth#53@6, Conservatory#13, Trace of Abundance#47@6, Yavimaya Coast#57, Peregrine Drake#42, Overgrowth#38@13, Overgrowth#39@13, Training Grounds#51] hand=[Eldrazi Displacer] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310016 --game-index 15`
- **eldrazi_displacer_flicker** x7 -- T4 m1 `{land=Conservatory + cast:Emiel the Blessed + cast:Cloud of Faeries}`  
  payment search hit 400000 applies (MTG_MANA_ORACLE_NODES, then _RETRY); the complete side is partial for this plan  
  board: board=[Brushland#6, Wild Growth#53@6, Brushland#7, Yavimaya Coast#57, Training Grounds#51] hand=[Emiel the Blessed, Conservatory, Emiel the Blessed, Cloud of Faeries, Conservatory] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310008 --game-index 7`
- **eldrazi_displacer_flicker** x5 -- T3 m1 `{land=Kitchen + cast:Cloud of Faeries + cast:Eldrazi Displacer}`  
  payment search hit 400000 applies (MTG_MANA_ORACLE_NODES, then _RETRY); the complete side is partial for this plan  
  board: board=[Brushland#9, Wild Growth#56@9, Mariposa Military Base#35, Fertile Ground#28@35] hand=[Conservatory, Cloud of Faeries, Eldrazi Displacer, Kitchen] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310014 --game-index 13`
- **eldrazi_displacer_flicker** x5 -- T4 m1 `{no land + cast:Eldrazi Displacer}`  
  payment search hit 400000 applies (MTG_MANA_ORACLE_NODES, then _RETRY); the complete side is partial for this plan  
  board: board=[Brushland#6, Wild Growth#53@6, Conservatory#13, Trace of Abundance#47@6, Yavimaya Coast#57, Peregrine Drake#42, Overgrowth#38@13, Overgrowth#39@13, Training Grounds#51] hand=[Eldrazi Displacer] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310016 --game-index 15`
- **eldrazi_displacer_flicker** x3 -- T4 m1 `{land=Mariposa Military Base + cast:Training Grounds + cast:Trace of Abundance@3 + cast:Eldrazi Displacer + cast:Living Wish}`  
  payment search hit 400000 applies (MTG_MANA_ORACLE_NODES, then _RETRY); the complete side is partial for this plan  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3, Mariposa Military Base#35, Overgrowth#38@6] hand=[Mariposa Military Base, Training Grounds, Trace of Abundance, Eldrazi Displacer, Living Wish] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x3 -- T3 m1 `{land=Conservatory + cast:Cloud of Faeries + cast:Eldrazi Displacer}`  
  payment search hit 400000 applies (MTG_MANA_ORACLE_NODES, then _RETRY); the complete side is partial for this plan  
  board: board=[Brushland#9, Wild Growth#56@9, Mariposa Military Base#35, Fertile Ground#28@35] hand=[Conservatory, Cloud of Faeries, Eldrazi Displacer, Kitchen] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310014 --game-index 13`
- **eldrazi_displacer_flicker** x3 -- T4 m1 `{land=Mariposa Military Base + cast:Training Grounds + cast:Eldrazi Displacer + cast:Living Wish}`  
  payment search hit 400000 applies (MTG_MANA_ORACLE_NODES, then _RETRY); the complete side is partial for this plan  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3, Mariposa Military Base#35, Overgrowth#38@6] hand=[Mariposa Military Base, Training Grounds, Trace of Abundance, Eldrazi Displacer, Living Wish] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x2 -- T4 m1 `{land=Conservatory + cast:Cloud of Faeries + cast:Cloud of Faeries + cast:Trace of Abundance@5 + cast:Fertile Ground@5}`  
  payment search hit 400000 applies (MTG_MANA_ORACLE_NODES, then _RETRY); the complete side is partial for this plan  
  board: board=[Conservatory#16, Mariposa Military Base#37, Aether Hub#5, Eldrazi Displacer#18] hand=[Cloud of Faeries, Cloud of Faeries, Trace of Abundance, Conservatory, Fertile Ground] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310010 --game-index 9`
- **eldrazi_displacer_flicker** x2 -- T4 m1 `{land=Mariposa Military Base + cast:Trace of Abundance@6 + cast:Eldrazi Displacer + cast:Living Wish}`  
  payment search hit 400000 applies (MTG_MANA_ORACLE_NODES, then _RETRY); the complete side is partial for this plan  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3, Mariposa Military Base#35, Overgrowth#38@6] hand=[Mariposa Military Base, Training Grounds, Trace of Abundance, Eldrazi Displacer, Living Wish] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x2 -- T4 m1 `{no land + cast:Emiel the Blessed + cast:Cloud of Faeries}`  
  payment search hit 400000 applies (MTG_MANA_ORACLE_NODES, then _RETRY); the complete side is partial for this plan  
  board: board=[Brushland#6, Wild Growth#53@6, Brushland#7, Yavimaya Coast#57, Training Grounds#51] hand=[Emiel the Blessed, Conservatory, Emiel the Blessed, Cloud of Faeries, Conservatory] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310008 --game-index 7`
- **eldrazi_displacer_flicker** x1 -- T4 m1 `{land=Yavimaya Coast + cast:Trace of Abundance@58 + act:Conservatory(x1)}`  
  payment search hit 400000 applies (MTG_MANA_ORACLE_NODES, then _RETRY); the complete side is partial for this plan  
  board: board=[Yavimaya Coast#58, Wild Growth#56@58, Conservatory#13, Cloud of Faeries#10, Adarkar Wastes#200001, Emiel the Blessed#23] hand=[Yavimaya Coast, Trace of Abundance] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310012 --game-index 11`
- **eldrazi_displacer_flicker** x1 -- T4 m1 `{land=Yavimaya Coast + cast:Trace of Abundance@58}`  
  payment search hit 400000 applies (MTG_MANA_ORACLE_NODES, then _RETRY); the complete side is partial for this plan  
  board: board=[Yavimaya Coast#58, Wild Growth#56@58, Conservatory#13, Cloud of Faeries#10, Adarkar Wastes#200001, Emiel the Blessed#23] hand=[Yavimaya Coast, Trace of Abundance] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310012 --game-index 11`
- ... 27 more signatures in flags.jsonl

## CAPPED-DECISION (826 flags, 332 signatures)

_the decision spent its priced work budget (MTG_MANA_ORACLE_DECISION_S, default 1300 priced s) before this plan's audit finished, so it has no verdict._

- **eldrazi_displacer_flicker** x26 -- T4 m1 `{land=Mariposa Military Base + cast:Living Wish + act:Mariposa Military Base(x1)}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3, Mariposa Military Base#35, Overgrowth#38@6] hand=[Mariposa Military Base, Training Grounds, Trace of Abundance, Eldrazi Displacer, Living Wish] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x19 -- T4 m1 `{land=Mariposa Military Base + cast:Eldrazi Displacer + cast:Living Wish}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3, Mariposa Military Base#35, Overgrowth#38@6] hand=[Mariposa Military Base, Training Grounds, Trace of Abundance, Eldrazi Displacer, Living Wish] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x14 -- T4 m1 `{no land + cast:Eldrazi Displacer}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3, Mariposa Military Base#35, Overgrowth#38@6] hand=[Mariposa Military Base, Training Grounds, Trace of Abundance, Eldrazi Displacer, Living Wish] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x13 -- T4 m1 `{land=Mariposa Military Base + cast:Training Grounds + cast:Trace of Abundance@3 + cast:Eldrazi Displacer + cast:Living Wish}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3, Mariposa Military Base#35, Overgrowth#38@6] hand=[Mariposa Military Base, Training Grounds, Trace of Abundance, Eldrazi Displacer, Living Wish] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x13 -- T4 m1 `{land=Mariposa Military Base + cast:Training Grounds + cast:Eldrazi Displacer + cast:Living Wish}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3, Mariposa Military Base#35, Overgrowth#38@6] hand=[Mariposa Military Base, Training Grounds, Trace of Abundance, Eldrazi Displacer, Living Wish] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x13 -- T4 m1 `{land=Mariposa Military Base + cast:Trace of Abundance@6 + cast:Eldrazi Displacer + cast:Living Wish}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3, Mariposa Military Base#35, Overgrowth#38@6] hand=[Mariposa Military Base, Training Grounds, Trace of Abundance, Eldrazi Displacer, Living Wish] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x13 -- T4 m1 `{land=Mariposa Military Base + cast:Training Grounds + cast:Trace of Abundance@6 + cast:Living Wish}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3, Mariposa Military Base#35, Overgrowth#38@6] hand=[Mariposa Military Base, Training Grounds, Trace of Abundance, Eldrazi Displacer, Living Wish] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x13 -- T4 m1 `{land=Mariposa Military Base + cast:Training Grounds + cast:Living Wish}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3, Mariposa Military Base#35, Overgrowth#38@6] hand=[Mariposa Military Base, Training Grounds, Trace of Abundance, Eldrazi Displacer, Living Wish] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x13 -- T4 m1 `{land=Mariposa Military Base + cast:Trace of Abundance@6 + cast:Living Wish}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3, Mariposa Military Base#35, Overgrowth#38@6] hand=[Mariposa Military Base, Training Grounds, Trace of Abundance, Eldrazi Displacer, Living Wish] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x13 -- T4 m1 `{land=Mariposa Military Base + cast:Living Wish}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3, Mariposa Military Base#35, Overgrowth#38@6] hand=[Mariposa Military Base, Training Grounds, Trace of Abundance, Eldrazi Displacer, Living Wish] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x12 -- T4 m1 `{no land + cast:Training Grounds + cast:Eldrazi Displacer + cast:Living Wish}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3, Mariposa Military Base#35, Overgrowth#38@6] hand=[Mariposa Military Base, Training Grounds, Trace of Abundance, Eldrazi Displacer, Living Wish] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x12 -- T4 m1 `{no land + cast:Trace of Abundance@6 + cast:Eldrazi Displacer + cast:Living Wish}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3, Mariposa Military Base#35, Overgrowth#38@6] hand=[Mariposa Military Base, Training Grounds, Trace of Abundance, Eldrazi Displacer, Living Wish] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- ... 320 more signatures in flags.jsonl

## PHANTOM (147 flags, 48 signatures)

_the menu offers a plan no order or payment realises (search noise, not a miss)._

- **eldrazi_displacer_flicker** x16 -- T2 m1 `{land=Mariposa Military Base + cast:Living Wish}`  
  engine dropped [cast Living Wish]; no order or payment realises it  
  board: board=[Adarkar Wastes#1] hand=[Peregrine Drake, Shivan Gorge, Living Wish, Fertile Ground, Aether Hub, Mariposa Military Base, Fertile Ground] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310013 --game-index 12`
- **eldrazi_displacer_flicker** x12 -- T2 m1 `{land=Mariposa Military Base + cast:Cloud of Faeries}`  
  engine dropped [cast Cloud of Faeries]; no order or payment realises it  
  board: board=[Conservatory#16] hand=[Cloud of Faeries, Cloud of Faeries, Mariposa Military Base, Trace of Abundance, Eldrazi Displacer, Aether Hub] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310010 --game-index 9`
- **eldrazi_displacer_flicker** x10 -- T2 m1 `{land=Mariposa Military Base + cast:Living Wish + cast:Training Grounds}`  
  engine dropped [cast Training Grounds]; no order or payment realises it  
  board: board=[Brushland#6, Wild Growth#53@6] hand=[Cloud of Faeries, Living Wish, Fertile Ground, Emiel the Blessed, Mariposa Military Base, Cloud of Faeries, Training Grounds] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310011 --game-index 10`
- **eldrazi_displacer_flicker** x8 -- T2 m1 `{land=Mariposa Military Base + cast:Eldrazi Displacer}`  
  engine dropped [cast Eldrazi Displacer]; no order or payment realises it  
  board: board=[Yavimaya Coast#60, Wild Growth#54@60] hand=[Peregrine Drake, Eldrazi Displacer, Mariposa Military Base, Trace of Abundance, Adarkar Wastes] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310006 --game-index 5`
- **eldrazi_displacer_flicker** x8 -- T2 m2 `{no land + cast:Cloud of Faeries}`  
  engine dropped [cast Cloud of Faeries]; no order or payment realises it  
  board: board=[Conservatory#16, Mariposa Military Base#37(new)] hand=[Cloud of Faeries, Cloud of Faeries, Trace of Abundance, Eldrazi Displacer, Aether Hub] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310010 --game-index 9`
- **eldrazi_displacer_flicker** x8 -- T2 m1 `{land=Shivan Gorge + cast:Living Wish}`  
  engine dropped [cast Living Wish]; no order or payment realises it  
  board: board=[Adarkar Wastes#1] hand=[Peregrine Drake, Shivan Gorge, Living Wish, Fertile Ground, Aether Hub, Mariposa Military Base, Fertile Ground] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310013 --game-index 12`
- **eldrazi_displacer_flicker** x8 -- T3 m1 `{land=Yavimaya Coast + cast:Emiel the Blessed}`  
  engine dropped [cast Emiel the Blessed]; no order or payment realises it  
  board: board=[Aether Hub#4, Wild Growth#54@4, Fertile Ground#26@4] hand=[Emiel the Blessed, Cloud of Faeries, Fertile Ground, Fertile Ground, Trace of Abundance, Yavimaya Coast] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310015 --game-index 14`
- **eldrazi_displacer_flicker** x4 -- T3 m1 `{no land + cast:Cloud of Faeries + act:Kitchen(x1)}`  
  engine dropped [cast Kitchen (activation)]; no order or payment realises it  
  board: board=[Kitchen#29, Conservatory#13, Wild Growth#53@29] hand=[Overgrowth, Cloud of Faeries, Eldrazi Displacer, Trace of Abundance, Fertile Ground, Conservatory, Cloud of Faeries] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310003 --game-index 2`
- **eldrazi_displacer_flicker** x4 -- T3 m1 `{land=Conservatory + cast:Cloud of Faeries}`  
  engine dropped [cast Cloud of Faeries]; no order or payment realises it  
  board: board=[Conservatory#16, Mariposa Military Base#37] hand=[Cloud of Faeries, Cloud of Faeries, Trace of Abundance, Eldrazi Displacer, Aether Hub, Conservatory] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310010 --game-index 9`
- **eldrazi_displacer_flicker** x4 -- T3 m1 `{no land + cast:Training Grounds}`  
  engine dropped [cast Training Grounds]; no order or payment realises it  
  board: board=[Mariposa Military Base#35, Conservatory#13] hand=[Eldrazi Displacer, Emiel the Blessed, Trace of Abundance, Wild Growth, Training Grounds, Wild Growth, Fertile Ground, Brushland] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310001 --game-index 0`
- **eldrazi_displacer_flicker** x4 -- T2 m1 `{land=Mariposa Military Base + cast:Fertile Ground@6 + cast:Training Grounds}`  
  engine dropped [cast Training Grounds]; no order or payment realises it  
  board: board=[Brushland#6, Wild Growth#53@6] hand=[Cloud of Faeries, Living Wish, Fertile Ground, Emiel the Blessed, Mariposa Military Base, Cloud of Faeries, Training Grounds] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310011 --game-index 10`
- **eldrazi_displacer_flicker** x4 -- T2 m1 `{land=Mariposa Military Base + cast:Training Grounds}`  
  engine dropped [cast Training Grounds]; no order or payment realises it  
  board: board=[Brushland#6, Wild Growth#53@6] hand=[Cloud of Faeries, Living Wish, Fertile Ground, Emiel the Blessed, Mariposa Military Base, Cloud of Faeries, Training Grounds] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310011 --game-index 10`
- ... 36 more signatures in flags.jsonl

## CONTINUATION-DIFFERS (34 flags, 2 signatures)

_the engine dropped a continuation cast; the oracle's payable lines continued differently._

- **melira_pod** x28 -- T5 m1 `{land=Darkbore Pathway + cast:Melira, Sylvok Outcast + pod:Birthing Pod + pod:Birthing Pod}`  
  the realisations on the engine's line do not cover it, and one at least as healthy continued with different cards (the engine's continuation solver saw a different board)  
  board: board=[Razorverge Thicket#50, Razorverge Thicket#51, Carrion Feeder#16, Branchloft Pathway#12, Ignoble Hierarch#31, Birthing Pod#3, Birthing Pod#4, Recruiter of the Guard#55] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod, Melira, Sylvok Outcast, Darkbore Pathway] float=- life=12  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310009 --game-index 8`
- **melira_pod** x6 -- T5 m1 `{land=Branchloft Pathway + cast:Chord of Calling(x3) + pod:Birthing Pod + sacoutlet:Carrion Feeder}`  
  the realisations on the engine's line do not cover it, and one at least as healthy continued with different cards (the engine's continuation solver saw a different board)  
  board: board=[Llanowar Wastes#38, Birds of Paradise#1, Llanowar Wastes#39, Caves of Koilos#20, Birthing Pod#3, Branchloft Pathway#12, Ignoble Hierarch#32, Kitchen Finks#34, Celes, Rune Knight#22, Carrion Feeder#19] hand=[Chord of Calling, Ranger of Eos, Branchloft Pathway] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310014 --game-index 13`

## DROP-COVERED (166 flags, 33 signatures)

_the engine drops an action of this entry, but another entry with the same actions realises them all (no option lost)._

- **eldrazi_displacer_flicker** x24 -- T2 m1 `{land=Mariposa Military Base + cast:Living Wish}`  
  engine dropped [cast Living Wish]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Aether Hub#3] hand=[Mariposa Military Base, Mariposa Military Base, Fertile Ground, Overgrowth, Living Wish, Brushland, Training Grounds] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **landfall_elementals** x24 -- T4 m1 `{land=Gruul Turf + vial:Incandescent Soulstoke + cast:Akoum Hellhound + act:Terramorphic Expanse(x1) + act:Myriad Landscape(x1)}`  
  engine dropped [cast Myriad Landscape (activation)]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Fiery Islet#12, Aether Vial#1, Mountain#35, Smokebraider#48, Risen Reef#43, Brushfire Elemental#8, Terramorphic Expanse#55, Myriad Landscape#38] hand=[Gruul Turf, Incandescent Soulstoke, Akoum Hellhound] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 7310017 --game-index 16`
- **landfall_elementals** x12 -- T4 m1 `{land=Gruul Turf + vial:Incandescent Soulstoke + cast:Akoum Hellhound + act:Myriad Landscape(x1)}`  
  engine dropped [cast Myriad Landscape (activation)]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Fiery Islet#12, Aether Vial#1, Mountain#35, Smokebraider#48, Risen Reef#43, Brushfire Elemental#8, Terramorphic Expanse#55, Myriad Landscape#38] hand=[Gruul Turf, Incandescent Soulstoke, Akoum Hellhound] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 7310017 --game-index 16`
- **eldrazi_displacer_flicker** x9 -- T2 m1 `{land=Mariposa Military Base + cast:Living Wish + cast:Fertile Ground@35}`  
  engine dropped [cast Living Wish]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Brushland#6, Wild Growth#53@6] hand=[Cloud of Faeries, Living Wish, Fertile Ground, Emiel the Blessed, Mariposa Military Base, Cloud of Faeries, Training Grounds] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310011 --game-index 10`
- **eldrazi_displacer_flicker** x9 -- T2 m1 `{land=Mariposa Military Base + cast:Fertile Ground@35 + cast:Living Wish}`  
  engine dropped [cast Living Wish]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Brushland#9, Wild Growth#56@9] hand=[Mariposa Military Base, Fertile Ground, Conservatory, Living Wish, Cloud of Faeries] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310014 --game-index 13`
- **eldrazi_displacer_flicker** x8 -- T3 m1 `{land=Mariposa Military Base + cast:Overgrowth@6 + cast:Living Wish}`  
  engine dropped [cast Living Wish]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3] hand=[Mariposa Military Base, Mariposa Military Base, Overgrowth, Living Wish, Training Grounds, Trace of Abundance] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x8 -- T3 m1 `{land=Mariposa Military Base + cast:Living Wish + cast:Trace of Abundance@3}`  
  engine dropped [cast Living Wish]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3] hand=[Mariposa Military Base, Mariposa Military Base, Overgrowth, Living Wish, Training Grounds, Trace of Abundance] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **landfall_elementals** x7 -- T4 m1 `{land=Terramorphic Expanse + vial:Risen Reef + cast:Flamekin Harbinger + act:Terramorphic Expanse(x1)}`  
  engine dropped [cast Smokebraider]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Forest#17, Aether Vial#1, Flamekin Harbinger#13, Mountain#32, Myriad Landscape#36, Akoum Hellhound#4, Smokebraider#48] hand=[Risen Reef, Flamekin Harbinger, Terramorphic Expanse, Brushfire Elemental] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 7310003 --game-index 2`
- **eldrazi_displacer_flicker** x7 -- T4 m1 `{land=Mariposa Military Base + cast:Training Grounds + cast:Trace of Abundance@6 + cast:Eldrazi Displacer}`  
  engine dropped [cast Eldrazi Displacer]; another menu entry's engine line wins here (the opponent has lost), so nothing it dropped can matter (would-be APPLY-DROP)  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3, Mariposa Military Base#35, Overgrowth#38@6] hand=[Mariposa Military Base, Training Grounds, Trace of Abundance, Eldrazi Displacer, Living Wish] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x6 -- T3 m1 `{land=Mariposa Military Base + cast:Eldrazi Displacer}`  
  engine dropped [cast Eldrazi Displacer]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Kitchen#29, Aether Hub#4] hand=[Mariposa Military Base, Eldrazi Displacer, Trace of Abundance, Overgrowth, Trace of Abundance, Cloud of Faeries, Fertile Ground] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310009 --game-index 8`
- **fungus** x6 -- T4 m1 `{no land + cast:Brightcap Badger + cast:Brightcap Badger + cast:Saproling Burst + cast:Thallid}`  
  engine dropped [cast Saproling Burst]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Forest#17, Wild Growth#58@17, Hickory Woodlot#33, Sol Ring#46, Undercellar Myconid#53, 1/1 Saproling Token#1000, Sporecrown Thallid#47, Saproling Burst#37, 0/0 Saproling Token#1001, 0/0 Saproling Token#1002, 0/0 Saproling Token#1003, 0/0 Saproling Token#1004] hand=[Brightcap Badger, Brightcap Badger, Saproling Burst, Thallid] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Fungus/Fungus.cod' --profile 'decks/Fungus/Fungus.profile.json' --games 1 --seed 7310005 --game-index 4`
- **melira_pod** x5 -- T4 m1 `{land=Orzhov Basilica + cast:Vizier of Remedies + cast:Carrion Feeder + pod:Birthing Pod}`  
  engine dropped [cast Carrion Feeder]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Blooming Marsh#8, Ignoble Hierarch#30, Boulderloft Pathway#12, Razorverge Thicket#50, Birthing Pod#3, 0/0 Elemental Token#1000, Recruiter of the Guard#55] hand=[Orzhov Basilica, Vizier of Remedies, Reclamation Sage, Carrion Feeder, Caves of Koilos] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310016 --game-index 15`
- ... 21 more signatures in flags.jsonl

## DOMINATED-LAND (1178 flags, 236 signatures)

_another payment leaves a land untapped -- matters only if something could use it (Stage 3)._

- **melira_pod** x54 -- T5 m1 `{land=Branchloft Pathway + cast:Chord of Calling(x2) + pod:Birthing Pod}`  
  keeps Llanowar Wastes untapped -- by paying pay1[Birds of Paradise#1:G Ignoble Hierarch#32:G] ; pay2[Branchloft Pathway#12:G Branchloft Pathway#15:G]; the engine ended board=[Llanowar Wastes#38(T), Birds of Paradise#1(T), Llanowar Wastes#39, Caves of Koilos#20, Birthing Pod#3(T), Branchloft Pathway#12(T), Kitchen Finks#34(T), Celes, Rune Knight#22(T), Carrion Feeder#19(T), Branchloft Pathway#15(T)(new), Voice of Resurgence#60(new), Bloodthrone Vampire#7(new)] hand=[Ranger of Eos] float=- life=17  
  board: board=[Llanowar Wastes#38, Birds of Paradise#1, Llanowar Wastes#39, Caves of Koilos#20, Birthing Pod#3, Branchloft Pathway#12, Ignoble Hierarch#32, Kitchen Finks#34, Celes, Rune Knight#22, Carrion Feeder#19] hand=[Chord of Calling, Ranger of Eos, Branchloft Pathway] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310014 --game-index 13`
- **melira_pod** x54 -- T5 m1 `{land=Branchloft Pathway + cast:Chord of Calling(x2) + pod:Birthing Pod + sacoutlet:Carrion Feeder}`  
  keeps Llanowar Wastes untapped -- by paying pay1[Ignoble Hierarch#32:G Branchloft Pathway#15:G] ; pay2[Birds of Paradise#1:W Branchloft Pathway#12:G] ; pay3[(float only)]; the engine ended board=[Llanowar Wastes#38(T), Llanowar Wastes#39, Caves of Koilos#20, Birthing Pod#3(T), Branchloft Pathway#12(T), Kitchen Finks#34(T), Celes, Rune Knight#22(T), Carrion Feeder#19(T), Branchloft Pathway#15(T)(new), Voice of Resurgence#60(new), Bloodthrone Vampire#7(new)] hand=[Ranger of Eos] float=- life=17  
  board: board=[Llanowar Wastes#38, Birds of Paradise#1, Llanowar Wastes#39, Caves of Koilos#20, Birthing Pod#3, Branchloft Pathway#12, Ignoble Hierarch#32, Kitchen Finks#34, Celes, Rune Knight#22, Carrion Feeder#19] hand=[Chord of Calling, Ranger of Eos, Branchloft Pathway] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310014 --game-index 13`
- **melira_pod** x32 -- T5 m1 `{land=Darkbore Pathway + cast:Melira, Sylvok Outcast + pod:Birthing Pod + pod:Birthing Pod}`  
  keeps Birthing Pod untapped; keeps Darkbore Pathway untapped -- by paying pay1[Branchloft Pathway#12:G Ignoble Hierarch#31:B] ; pay2[Razorverge Thicket#50:W Razorverge Thicket#51:W] ; pay3[(no payment exists)]; the engine ended board=[Razorverge Thicket#50(T), Razorverge Thicket#51(T), Carrion Feeder#16, Branchloft Pathway#12(T), Ignoble Hierarch#31(T), Birthing Pod#3(T), Birthing Pod#4(T), Darkbore Pathway#27(T)(new), Melira, Sylvok Outcast#43(new)] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod] float=- life=10  
  board: board=[Razorverge Thicket#50, Razorverge Thicket#51, Carrion Feeder#16, Branchloft Pathway#12, Ignoble Hierarch#31, Birthing Pod#3, Birthing Pod#4, Recruiter of the Guard#55] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod, Melira, Sylvok Outcast, Darkbore Pathway] float=- life=12  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310009 --game-index 8`
- **landfall_elementals** x31 -- T4 m1 `{land=Terramorphic Expanse + vial:Risen Reef + cast:Flamekin Harbinger + cast:Brushfire Elemental + act:Terramorphic Expanse(x1)}`  
  keeps Forest untapped -- by paying pay1[Smokebraider#48:*(Elemental-only)] ; pay2[Mountain#32:R] ; pay3[(float only)]; the engine ended board=[Forest#17(T), Aether Vial#1(T), Flamekin Harbinger#13, Mountain#32(T), Myriad Landscape#36, Akoum Hellhound#4, Smokebraider#48(T), Brushfire Elemental#10(new), Risen Reef#40(new), Forest#18(T)(new), Flamekin Harbinger#14(new), Mountain#33(T)(new)] hand=[Mossborn Hydra] float=- life=20  
  board: board=[Forest#17, Aether Vial#1, Flamekin Harbinger#13, Mountain#32, Myriad Landscape#36, Akoum Hellhound#4, Smokebraider#48] hand=[Risen Reef, Flamekin Harbinger, Terramorphic Expanse, Brushfire Elemental] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 7310003 --game-index 2`
- **landfall_elementals** x31 -- T4 m1 `{land=Terramorphic Expanse + vial:Risen Reef + cast:Flamekin Harbinger + cast:Brushfire Elemental}`  
  keeps Forest untapped -- by paying pay1[Mountain#32:R Smokebraider#48:*(Elemental-only)] ; pay2[(float only)]; the engine ended board=[Forest#17(T), Aether Vial#1(T), Flamekin Harbinger#13, Mountain#32(T), Myriad Landscape#36, Akoum Hellhound#4, Smokebraider#48(T), Brushfire Elemental#10(new), Terramorphic Expanse#53(new), Risen Reef#40(new), Forest#18(T)(new), Flamekin Harbinger#14(new)] hand=[Mossborn Hydra] float=- life=20  
  board: board=[Forest#17, Aether Vial#1, Flamekin Harbinger#13, Mountain#32, Myriad Landscape#36, Akoum Hellhound#4, Smokebraider#48] hand=[Risen Reef, Flamekin Harbinger, Terramorphic Expanse, Brushfire Elemental] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 7310003 --game-index 2`
- **melira_pod** x27 -- T5 m1 `{land=Branchloft Pathway + cast:Chord of Calling(x3) + pod:Birthing Pod}`  
  keeps Llanowar Wastes untapped -- by paying pay1[Llanowar Wastes#38:C Birds of Paradise#1:G Ignoble Hierarch#32:G] ; pay2[Branchloft Pathway#12:G Branchloft Pathway#15:G]; the engine ended board=[Llanowar Wastes#38(T), Birds of Paradise#1(T), Llanowar Wastes#39(T), Caves of Koilos#20, Birthing Pod#3(T), Branchloft Pathway#12(T), Kitchen Finks#34(T), Celes, Rune Knight#22(T), Carrion Feeder#19(T), Branchloft Pathway#15(T)(new), Kitchen Finks#37(new), Voice of Resurgence#60(new)] hand=[Ranger of Eos] float=- life=19  
  board: board=[Llanowar Wastes#38, Birds of Paradise#1, Llanowar Wastes#39, Caves of Koilos#20, Birthing Pod#3, Branchloft Pathway#12, Ignoble Hierarch#32, Kitchen Finks#34, Celes, Rune Knight#22, Carrion Feeder#19] hand=[Chord of Calling, Ranger of Eos, Branchloft Pathway] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310014 --game-index 13`
- **melira_pod** x27 -- T5 m1 `{land=Branchloft Pathway + cast:Chord of Calling(x3) + pod:Birthing Pod + sacoutlet:Carrion Feeder}`  
  keeps Llanowar Wastes untapped -- by paying pay1[Branchloft Pathway#12:G Ignoble Hierarch#32:B Branchloft Pathway#15:G] ; pay2[Llanowar Wastes#38:C Birds of Paradise#1:G] ; pay3[(float only)]; the engine ended board=[Llanowar Wastes#38(T), Llanowar Wastes#39(T), Caves of Koilos#20, Birthing Pod#3(T), Branchloft Pathway#12(T), Kitchen Finks#34(T), Celes, Rune Knight#22(T), Carrion Feeder#19(T), Branchloft Pathway#15(T)(new), Kitchen Finks#37(new), Voice of Resurgence#60(new)] hand=[Ranger of Eos] float=- life=19  
  board: board=[Llanowar Wastes#38, Birds of Paradise#1, Llanowar Wastes#39, Caves of Koilos#20, Birthing Pod#3, Branchloft Pathway#12, Ignoble Hierarch#32, Kitchen Finks#34, Celes, Rune Knight#22, Carrion Feeder#19] hand=[Chord of Calling, Ranger of Eos, Branchloft Pathway] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310014 --game-index 13`
- **melira_pod** x26 -- T4 m1 `{no land + cast:Chord of Calling(x3) + sacoutlet:Carrion Feeder}`  
  keeps Blooming Marsh untapped -- by paying pay1[Birds of Paradise#1:W Slitherbore Pathway#26:G Branchloft Pathway#12:G] ; pay2[(float only)]; the engine ended board=[Blooming Marsh#8(T), Slitherbore Pathway#26(T), Carrion Feeder#16(T), Bloodthrone Vampire#7(T), Branchloft Pathway#12(T), Melira, Sylvok Outcast#42(T), Kitchen Finks#37(new)] hand=[Ravenous Chupacabra, Kitchen Finks] float=- life=22  
  board: board=[Blooming Marsh#8, Birds of Paradise#1, Slitherbore Pathway#26, Carrion Feeder#16, Bloodthrone Vampire#7, Branchloft Pathway#12, Melira, Sylvok Outcast#42] hand=[Ravenous Chupacabra, Chord of Calling, Kitchen Finks] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310002 --game-index 1`
- **melira_pod** x26 -- T4 m1 `{no land + cast:Chord of Calling(x3) + sacoutlet:Bloodthrone Vampire}`  
  keeps Blooming Marsh untapped -- by paying pay1[Birds of Paradise#1:W Slitherbore Pathway#26:G Branchloft Pathway#12:G] ; pay2[(float only)]; the engine ended board=[Blooming Marsh#8(T), Slitherbore Pathway#26(T), Carrion Feeder#16(T), Bloodthrone Vampire#7(T), Branchloft Pathway#12(T), Melira, Sylvok Outcast#42(T), Kitchen Finks#37(new)] hand=[Ravenous Chupacabra, Kitchen Finks] float=- life=22  
  board: board=[Blooming Marsh#8, Birds of Paradise#1, Slitherbore Pathway#26, Carrion Feeder#16, Bloodthrone Vampire#7, Branchloft Pathway#12, Melira, Sylvok Outcast#42] hand=[Ravenous Chupacabra, Chord of Calling, Kitchen Finks] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310002 --game-index 1`
- **melira_pod** x26 -- T4 m1 `{no land + cast:Chord of Calling(x3) + sacoutlet:Carrion Feeder + sacoutlet:Bloodthrone Vampire}`  
  keeps Blooming Marsh untapped -- by paying pay1[Birds of Paradise#1:W Slitherbore Pathway#26:G Branchloft Pathway#12:G] ; pay2[(float only)] ; pay3[(float only)]; the engine ended board=[Blooming Marsh#8(T), Slitherbore Pathway#26(T), Carrion Feeder#16(T), Bloodthrone Vampire#7(T), Branchloft Pathway#12(T), Melira, Sylvok Outcast#42(T), Kitchen Finks#37(new)] hand=[Ravenous Chupacabra, Kitchen Finks] float=- life=22  
  board: board=[Blooming Marsh#8, Birds of Paradise#1, Slitherbore Pathway#26, Carrion Feeder#16, Bloodthrone Vampire#7, Branchloft Pathway#12, Melira, Sylvok Outcast#42] hand=[Ravenous Chupacabra, Chord of Calling, Kitchen Finks] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310002 --game-index 1`
- **landfall_elementals** x26 -- T4 m1 `{land=Terramorphic Expanse + vial:Risen Reef + cast:Flamekin Harbinger + cast:Brushfire Elemental + act:Terramorphic Expanse(x1)}`  
  keeps Forest untapped -- by paying pay1[Mountain#32:R Smokebraider#48:*(Elemental-only)] ; pay2[(float only)] ; pay3[(float only)]; the engine ended board=[Forest#17(T), Aether Vial#1(T), Flamekin Harbinger#13, Mountain#32(T), Myriad Landscape#36, Akoum Hellhound#4, Smokebraider#48(T), Brushfire Elemental#10(new), Mountain#33(T)(new), Risen Reef#40(new), Myriad Landscape#39(T)(new), Flamekin Harbinger#14(new)] hand=[Mossborn Hydra] float=- life=20  
  board: board=[Forest#17, Aether Vial#1, Flamekin Harbinger#13, Mountain#32, Myriad Landscape#36, Akoum Hellhound#4, Smokebraider#48] hand=[Risen Reef, Flamekin Harbinger, Terramorphic Expanse, Brushfire Elemental] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 7310003 --game-index 2`
- **landfall_elementals** x26 -- T4 m1 `{land=Terramorphic Expanse + vial:Risen Reef + cast:Flamekin Harbinger + cast:Brushfire Elemental + act:Terramorphic Expanse(x1)}`  
  keeps Forest untapped -- by paying pay1[Mountain#32:R Smokebraider#48:*(Elemental-only)] ; pay2[(float only)]; the engine ended board=[Forest#17(T), Aether Vial#1(T), Flamekin Harbinger#13, Mountain#32(T), Myriad Landscape#36, Akoum Hellhound#4, Smokebraider#48(T), Brushfire Elemental#10(new), Terramorphic Expanse#53(new), Risen Reef#40(new), Forest#18(T)(new), Flamekin Harbinger#14(new)] hand=[Mossborn Hydra] float=- life=20  
  board: board=[Forest#17, Aether Vial#1, Flamekin Harbinger#13, Mountain#32, Myriad Landscape#36, Akoum Hellhound#4, Smokebraider#48] hand=[Risen Reef, Flamekin Harbinger, Terramorphic Expanse, Brushfire Elemental] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 7310003 --game-index 2`
- ... 224 more signatures in flags.jsonl

