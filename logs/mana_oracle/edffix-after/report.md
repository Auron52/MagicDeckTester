# Mana oracle run `edffix-after`

1 decks x 20 games, seed 7310001, binary `../../../build/scratch/payer-life3/mtg.edf1`. Engine: `MTG_MANA_ORACLE=2`.

**MISS = 210, ORACLE-GAP = 0.** Play identity with the oracle off: not checked.

```
=== MANA ORACLE leftover fold: tables=1353867 folded=384661186 checked=0 mismatch=0 conflicts=0 spills=0 ===
=== MANA ORACLE pay-table memo: lookups=1608190 hits=254323 kept=96462 budget_full=451319 checked=0 mismatch=0 ===
=== MANA ORACLE: decisions=142 plans=2832 skipped=0 applies=31474921 frontiers=31155819 pruned=19970833 options=31654984 engine_drops=455 gate_rejects=8103(checked 7420, skipped 465) MISS=210 ORACLE-GAP=0 UNMODELED=1368 CAPPED=68 ms=9673862 ===
=== MANA ORACLE classes: ENUM-GAP=2 PHANTOM=142 DOMINATED-LIFE=183 DOMINATED-OTHER=25 DOMINATED-LAND=114 DROP-COVERED=84 UNMODELED=1368 CAPPED=68 CAPPED-DECISION=826 ===
=== MANA ORACLE enum-gap rejections: noop=0 hidden=0 host_blind=5 cont_land=0 provider=0 ===
=== MANA ORACLE hit-only cuts: 171508 unpayable-payment subtrees not built ===
=== MANA ORACLE order fold: 1038 order variants are an earlier order's apply (trailing activations) ===
=== MANA ORACLE hit-only cuts: 16542 frontiers below a dropped action not built ===
=== MANA ORACLE decision budget: 6 decisions spent it, 813 plans not audited ===
=== MANA ORACLE board memory: 0 searches capped by MTG_MANA_ORACLE_BOARD_MB, 29137093 pruned frontier boards and 13734 hit-only outcome boards given back early ===
=== MANA ORACLE shared boards: 115449 outcome boards held for 288324 outcomes (172875 shared); 0 share checks ===
=== MANA ORACLE capped-plan escalation: 190 retried, 116 finished ===
=== MANA ORACLE unmodeled: 36 x combo-route macro ===
=== MANA ORACLE unmodeled: 991 x engine tapped a mana source outside any payment ===
=== MANA ORACLE unmodeled: 73282 x floating pool too large to enumerate set-asides ===
=== MANA ORACLE unmodeled: 3829 x gate-rejected loop / combo variant (not driven) ===
=== MANA ORACLE unmodeled: 13 x more than two any-colour land Auras on Yavimaya Coast ===
=== MANA ORACLE unmodeled: 6 x tap-ahead enumeration capped ===
=== MANA ORACLE unmodeled: 346 x untap effect chose among different lands ===
=== MANA ORACLE rollback census: lost=2 depth0=0 depth1=0 depth2=0 depth3+=0 inconsistent=0 capped=0 unfaithful=0 no-failed-payment=0 unmodeled=0 reorder=0 off-menu=2 need_in_plan=0 need_later=0 ===
```

## Per deck

| deck | decisions | plans | ENUM-GAP | DOMINATED-LIFE | DOMINATED-OTHER | UNMODELED | CAPPED | CAPPED-DECISION | PHANTOM | DROP-COVERED | DOMINATED-LAND |
|---|---|---|---|---|---|---|---|---|---|---|---|
| eldrazi_displacer_flicker | 142 | 3427 | 2 | 183 | 25 | 1368 | 68 | 826 | 142 | 84 | 114 |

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

## DOMINATED-LIFE (183 flags, 79 signatures)

_another payment of the same plan costs less life (painlands, Ancient Tomb)._

- **eldrazi_displacer_flicker** x10 -- T4 m1 `{no land + cast:Peregrine Drake + cast:Eldrazi Displacer + cast:Living Wish}`  
  +1 life -- by paying pay1[(float only)] ; pay2[Conservatory#13:G Yavimaya Coast#57:U Mariposa Military Base#35:C] ; pay3[Conservatory#13:W Yavimaya Coast#57:C] ; pay4[Mariposa Military Base#35:C] ; pay5[(no payment exists)]; the engine ended board=[Conservatory#13(T), Yavimaya Coast#57(T), Mariposa Military Base#35(T), Overgrowth#38@13, Peregrine Drake#42(new), Eldrazi Displacer#18(new), Adarkar Wastes#200001(T)(new)] hand=[Emiel the Blessed, Dimensional Infiltrator, Training Grounds] float={C} life=18  
  board: board=[Conservatory#13, Yavimaya Coast#57, Mariposa Military Base#35, Overgrowth#38@13] hand=[Peregrine Drake, Eldrazi Displacer, Emiel the Blessed, Dimensional Infiltrator, Training Grounds, Living Wish] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310018 --game-index 17`
- **eldrazi_displacer_flicker** x9 -- T3 m1 `{land=Brushland + cast:Overgrowth@6 + cast:Cloud of Faeries + cast:Living Wish + cast:Peregrine Drake}`  
  +1 life -- by paying pay1[(float only)] ; pay2[Adarkar Wastes#1:C+U Kitchen#29:G] ; pay3[(float only)] ; pay4[Kitchen#29:G Adarkar Wastes#1:C+U Brushland#6:C] ; pay5[Kitchen#29:G Adarkar Wastes#1:C+W] ; pay6[Brushland#6:C keep-floating {C}]; the engine ended board=[Kitchen#29(T), Adarkar Wastes#1(T), Fertile Ground#25@1, Brushland#6(T)(new), Cloud of Faeries#10(new), Peregrine Drake#42(new), Overgrowth#38(new)@6] hand=[Emiel the Blessed, Emiel the Blessed, Dimensional Infiltrator] float={G} life=19  
  board: board=[Kitchen#29, Adarkar Wastes#1, Fertile Ground#25@1] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 4`
- **eldrazi_displacer_flicker** x8 -- T3 m1 `{land=Brushland + cast:Emiel the Blessed + cast:Cloud of Faeries + cast:Peregrine Drake}`  
  +1 life -- by paying pay1[(float only)] ; pay2[Adarkar Wastes#1:C+U Kitchen#29:G] ; pay3[(float only)] ; pay4[Kitchen#29:G Adarkar Wastes#1:C+U Brushland#6:C] ; pay5[Kitchen#29:G Adarkar Wastes#1:W+W Brushland#6:C] ; pay6[(no payment exists)]; the engine ended board=[Kitchen#29(T), Adarkar Wastes#1(T), Fertile Ground#25@1, Brushland#6(T)(new), Cloud of Faeries#10(new), Peregrine Drake#42(new), Emiel the Blessed#21(new)] hand=[Overgrowth, Living Wish, Emiel the Blessed] float=- life=18  
  board: board=[Kitchen#29, Adarkar Wastes#1, Fertile Ground#25@1] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 4`
- **eldrazi_displacer_flicker** x8 -- T3 m1 `{land=Brushland + cast:Overgrowth@1 + cast:Emiel the Blessed + cast:Cloud of Faeries}`  
  +1 life -- by paying pay1[(float only)] ; pay2[Adarkar Wastes#1:C+U Kitchen#29:G] ; pay3[Kitchen#29:G Brushland#6:C] ; pay4[Adarkar Wastes#1:W+W] ; pay5[(no payment exists)]; the engine ended board=[Kitchen#29(T), Adarkar Wastes#1(T), Fertile Ground#25@1, Brushland#6(T)(new), Cloud of Faeries#10(new), Overgrowth#38(new)@1, Emiel the Blessed#21(new)] hand=[Living Wish, Emiel the Blessed, Peregrine Drake] float=- life=18  
  board: board=[Kitchen#29, Adarkar Wastes#1, Fertile Ground#25@1] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 4`
- **eldrazi_displacer_flicker** x8 -- T3 m1 `{land=Brushland + cast:Emiel the Blessed + cast:Cloud of Faeries}`  
  +1 life; keeps Kitchen untapped -- by paying pay1[(float only)] ; pay2[Kitchen#29:U Adarkar Wastes#1:C+W Brushland#6:C] ; pay3[Adarkar Wastes#1:C+W]; the engine ended board=[Kitchen#29(T), Adarkar Wastes#1(T), Fertile Ground#25@1, Brushland#6(T)(new), Cloud of Faeries#10(new), Emiel the Blessed#21(new)] hand=[Overgrowth, Living Wish, Emiel the Blessed, Peregrine Drake] float={G} life=19  
  board: board=[Kitchen#29, Adarkar Wastes#1, Fertile Ground#25@1] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 4`
- **eldrazi_displacer_flicker** x8 -- T3 m1 `{no land + cast:Emiel the Blessed + cast:Cloud of Faeries}`  
  +1 life -- by paying pay1[(float only)] ; pay2[Kitchen#29:U Adarkar Wastes#1:C+W] ; pay3[Kitchen#29:G Adarkar Wastes#1:C+W]; the engine ended board=[Kitchen#29(T), Adarkar Wastes#1(T), Fertile Ground#25@1, Cloud of Faeries#10(new), Emiel the Blessed#21(new)] hand=[Overgrowth, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=19  
  board: board=[Kitchen#29, Adarkar Wastes#1, Fertile Ground#25@1] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 4`
- **eldrazi_displacer_flicker** x8 -- T3 m1 `{land=Yavimaya Coast + cast:Emiel the Blessed + cast:Cloud of Faeries + cast:Fertile Ground@57 + cast:Trace of Abundance@4}`  
  +1 life -- by paying pay1[Aether Hub#4:C+W] ; pay2[(float only)] ; pay3[Yavimaya Coast#57:C+U] ; pay4[Aether Hub#4:C+W Yavimaya Coast#57:C+W] ; pay5[(float only)]; the engine ended board=[Aether Hub#4(T), Wild Growth#54@4, Fertile Ground#26@4, Yavimaya Coast#57(T)(new), Fertile Ground#27(new)@57, Cloud of Faeries#12(new), Trace of Abundance#49(new)@4, Emiel the Blessed#23(new)] hand=[Fertile Ground] float={*x1} life=19  
  board: board=[Aether Hub#4, Wild Growth#54@4, Fertile Ground#26@4] hand=[Emiel the Blessed, Cloud of Faeries, Fertile Ground, Fertile Ground, Trace of Abundance, Yavimaya Coast] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310015 --game-index 14`
- **eldrazi_displacer_flicker** x8 -- T3 m1 `{land=Yavimaya Coast + cast:Emiel the Blessed + cast:Cloud of Faeries + cast:Fertile Ground@4}`  
  +1 life -- by paying pay1[Aether Hub#4:C+U] ; pay2[(float only)] ; pay3[Yavimaya Coast#57:C] ; pay4[Aether Hub#4:C+W+W]; the engine ended board=[Aether Hub#4(T), Wild Growth#54@4, Fertile Ground#26@4, Yavimaya Coast#57(new), Fertile Ground#27(new)@4, Cloud of Faeries#12(new), Emiel the Blessed#23(new)] hand=[Fertile Ground, Trace of Abundance] float=- life=19  
  board: board=[Aether Hub#4, Wild Growth#54@4, Fertile Ground#26@4] hand=[Emiel the Blessed, Cloud of Faeries, Fertile Ground, Fertile Ground, Trace of Abundance, Yavimaya Coast] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310015 --game-index 14`
- **eldrazi_displacer_flicker** x6 -- T4 m1 `{land=Mariposa Military Base + cast:Trace of Abundance@6 + cast:Eldrazi Displacer + cast:Living Wish}`  
  +1 life -- by paying pay1[Aether Hub#3:W+G] ; pay2[Brushland#6:C+W Mariposa Military Base#36:C keep-floating {G}{C}] ; pay3[(float only)]; the engine ended board=[Aether Hub#3(T), Brushland#6(T), Fertile Ground#25@3, Mariposa Military Base#35(T), Overgrowth#38@6, Mariposa Military Base#36(new), Trace of Abundance#47(new)@6, Eldrazi Displacer#200003(new)] hand=[Training Grounds, Cloud of Faeries] float=- life=18  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3, Mariposa Military Base#35, Overgrowth#38@6] hand=[Mariposa Military Base, Training Grounds, Trace of Abundance, Eldrazi Displacer, Living Wish] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x6 -- T3 m1 `{land=Brushland + cast:Overgrowth@6 + cast:Cloud of Faeries + cast:Living Wish}`  
  +1 life; keeps Kitchen untapped -- by paying pay1[(float only)] ; pay2[Adarkar Wastes#1:C+U Kitchen#29:G] ; pay3[Adarkar Wastes#1:C+W] ; pay4[Brushland#6:C keep-floating {C}]; the engine ended board=[Kitchen#29(T), Adarkar Wastes#1(T), Fertile Ground#25@1, Brushland#6(T)(new), Cloud of Faeries#10(new), Overgrowth#38(new)@6] hand=[Emiel the Blessed, Emiel the Blessed, Peregrine Drake, Essence Depleter] float=- life=19  
  board: board=[Kitchen#29, Adarkar Wastes#1, Fertile Ground#25@1] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 4`
- **eldrazi_displacer_flicker** x6 -- T4 m1 `{land=Shivan Gorge + cast:Peregrine Drake + cast:Eldrazi Displacer + cast:Wild Growth@1 + act:Shivan Gorge(x1)}`  
  +1 life -- by paying pay1[Adarkar Wastes#1:C+U+G] ; pay2[(float only)] ; pay3[Aether Hub#4:C Yavimaya Coast#57:C Shivan Gorge#46:C] ; pay4[Adarkar Wastes#1:C+W+R keep-floating {R}] ; pay5[Aether Hub#4:C Yavimaya Coast#57:C] ; pay6[(no payment exists)]; the engine ended board=[Adarkar Wastes#1(T), Aether Hub#4(T), Yavimaya Coast#57(T), Fertile Ground#25@1, Fertile Ground#26@1, Shivan Gorge#46(T)(new), Wild Growth#55(new)@1, Peregrine Drake#43(new), Eldrazi Displacer#200003(new)] hand=[Mariposa Military Base] float={C} life=18  
  board: board=[Adarkar Wastes#1, Aether Hub#4, Yavimaya Coast#57, Fertile Ground#25@1, Fertile Ground#26@1] hand=[Peregrine Drake, Shivan Gorge, Mariposa Military Base, Eldrazi Displacer, Wild Growth] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310013 --game-index 12`
- **eldrazi_displacer_flicker** x5 -- T3 m1 `{land=Brushland + cast:Cloud of Faeries + cast:Living Wish + cast:Peregrine Drake}`  
  +1 life; keeps Kitchen untapped -- by paying pay1[(float only)] ; pay2[Adarkar Wastes#1:C+U Kitchen#29:G] ; pay3[(float only)] ; pay4[Kitchen#29:G Adarkar Wastes#1:C+U Brushland#6:C] ; pay5[Adarkar Wastes#1:C+G]; the engine ended board=[Kitchen#29(T), Adarkar Wastes#1(T), Fertile Ground#25@1, Brushland#6(new), Cloud of Faeries#10(new), Peregrine Drake#42(new)] hand=[Overgrowth, Emiel the Blessed, Emiel the Blessed, Essence Depleter] float={*x1} life=19  
  board: board=[Kitchen#29, Adarkar Wastes#1, Fertile Ground#25@1] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 4`
- ... 67 more signatures in flags.jsonl

## DOMINATED-OTHER (25 flags, 13 signatures)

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
- **eldrazi_displacer_flicker** x1 -- T4 m1 `{land=Brushland + cast:Trace of Abundance@4 + cast:Overgrowth@4 + cast:Trace of Abundance@4}`  
  +1 energy -- by paying pay1[Kitchen#29:G Mariposa Military Base#37:C Brushland#6:C] ; pay2[Aether Hub#4:C+W] ; pay3[(no payment exists)]; the engine ended board=[Kitchen#29(T), Aether Hub#4(T), Mariposa Military Base#37(T), Fertile Ground#26@4, Cloud of Faeries#200002, Eldrazi Displacer#18, Brushland#6(T)(new), Overgrowth#39(new)@4, Trace of Abundance#49(new)@4] hand=[Trace of Abundance] float={G}{*x1} life=20  
  board: board=[Kitchen#29, Aether Hub#4, Mariposa Military Base#37, Fertile Ground#26@4, Cloud of Faeries#200002, Eldrazi Displacer#18] hand=[Trace of Abundance, Overgrowth, Trace of Abundance, Brushland] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310009 --game-index 8`
- **eldrazi_displacer_flicker** x1 -- T4 m1 `{land=Brushland + cast:Trace of Abundance@4 + cast:Overgrowth@4}`  
  +1 energy -- by paying pay1[Kitchen#29:G Mariposa Military Base#37:C Brushland#6:C] ; pay2[Aether Hub#4:C+W] ; pay3[(no payment exists)]; the engine ended board=[Kitchen#29(T), Aether Hub#4(T), Mariposa Military Base#37(T), Fertile Ground#26@4, Cloud of Faeries#200002, Eldrazi Displacer#18, Brushland#6(T)(new), Overgrowth#39(new)@4, Trace of Abundance#49(new)@4] hand=[Trace of Abundance] float={G}{*x1} life=20  
  board: board=[Kitchen#29, Aether Hub#4, Mariposa Military Base#37, Fertile Ground#26@4, Cloud of Faeries#200002, Eldrazi Displacer#18] hand=[Trace of Abundance, Overgrowth, Trace of Abundance, Brushland] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310009 --game-index 8`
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
- **eldrazi_displacer_flicker** x1 -- T4 m1 `{land=Mariposa Military Base + cast:Trace of Abundance@6 + cast:Living Wish}`  
  +1 energy -- by paying pay1[Aether Hub#3:C+W Brushland#6:C] ; pay2[(float only)]; the engine ended board=[Aether Hub#3(T), Brushland#6(T), Fertile Ground#25@3, Mariposa Military Base#35, Overgrowth#38@6, Mariposa Military Base#36(new), Trace of Abundance#47(new)@6] hand=[Training Grounds, Eldrazi Displacer, Cloud of Faeries] float={G}{*x1} life=19  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3, Mariposa Military Base#35, Overgrowth#38@6] hand=[Mariposa Military Base, Training Grounds, Trace of Abundance, Eldrazi Displacer, Living Wish] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- ... 1 more signatures in flags.jsonl

## UNMODELED (1368 flags, 344 signatures)

_the oracle cannot drive something this plan needs, so it gives no verdict._

- **eldrazi_displacer_flicker** x43 -- T2 m1 `{no land + cast:Living Wish}`  
  a mana choice the oracle does not drive: (an engine tap-ahead before an untap effect)  
  board: board=[Yavimaya Coast#58, Wild Growth#56@58] hand=[Cloud of Faeries, Conservatory, Living Wish, Emiel the Blessed] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310012 --game-index 11`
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
- **eldrazi_displacer_flicker** x19 -- T2 m1 `{land=Mariposa Military Base + cast:Living Wish}`  
  a mana choice the oracle does not drive: (an engine tap-ahead before an untap effect)  
  board: board=[Brushland#6, Wild Growth#53@6] hand=[Cloud of Faeries, Living Wish, Fertile Ground, Emiel the Blessed, Mariposa Military Base, Cloud of Faeries, Training Grounds] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310011 --game-index 10`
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
- **eldrazi_displacer_flicker** x16 -- T4 m1 `{no land + comboroute:Combo Off(x999)}`  
  a combo-route macro (a loop with its own payment and tap-ahead machinery) -- not driven by the oracle  
  board: board=[Aether Hub#3, Wild Growth#53@3, Conservatory#13, Fertile Ground#25@3, Kitchen#29, Emiel the Blessed#21] hand=[Emiel the Blessed, Peregrine Drake, Kitchen, Yavimaya Coast] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310020 --game-index 19`
- **eldrazi_displacer_flicker** x16 -- T2 m1 `{land=Brushland + cast:Cloud of Faeries + cast:Living Wish}`  
  a mana choice the oracle does not drive: (an engine tap-ahead before an untap effect)  
  board: board=[Kitchen#29] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Adarkar Wastes, Fertile Ground, Brushland, Emiel the Blessed] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 4`
- ... 332 more signatures in flags.jsonl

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

## PHANTOM (142 flags, 44 signatures)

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
- **eldrazi_displacer_flicker** x4 -- T3 m1 `{land=Conservatory + cast:Cloud of Faeries}`  
  engine dropped [cast Cloud of Faeries]; no order or payment realises it  
  board: board=[Conservatory#16, Mariposa Military Base#37] hand=[Cloud of Faeries, Cloud of Faeries, Trace of Abundance, Eldrazi Displacer, Aether Hub, Conservatory] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310010 --game-index 9`
- **eldrazi_displacer_flicker** x4 -- T2 m1 `{land=Mariposa Military Base + cast:Fertile Ground@6 + cast:Training Grounds}`  
  engine dropped [cast Training Grounds]; no order or payment realises it  
  board: board=[Brushland#6, Wild Growth#53@6] hand=[Cloud of Faeries, Living Wish, Fertile Ground, Emiel the Blessed, Mariposa Military Base, Cloud of Faeries, Training Grounds] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310011 --game-index 10`
- **eldrazi_displacer_flicker** x4 -- T2 m1 `{land=Mariposa Military Base + cast:Training Grounds}`  
  engine dropped [cast Training Grounds]; no order or payment realises it  
  board: board=[Brushland#6, Wild Growth#53@6] hand=[Cloud of Faeries, Living Wish, Fertile Ground, Emiel the Blessed, Mariposa Military Base, Cloud of Faeries, Training Grounds] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310011 --game-index 10`
- **eldrazi_displacer_flicker** x4 -- T2 m1 `{no land + cast:Training Grounds}`  
  engine dropped [cast Training Grounds]; no order or payment realises it  
  board: board=[Brushland#6, Wild Growth#53@6] hand=[Cloud of Faeries, Living Wish, Fertile Ground, Emiel the Blessed, Mariposa Military Base, Cloud of Faeries, Training Grounds] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310011 --game-index 10`
- **eldrazi_displacer_flicker** x4 -- T2 m1 `{land=Mariposa Military Base + cast:Fertile Ground@1}`  
  engine dropped [cast Fertile Ground]; no order or payment realises it  
  board: board=[Adarkar Wastes#1] hand=[Peregrine Drake, Shivan Gorge, Living Wish, Fertile Ground, Aether Hub, Mariposa Military Base, Fertile Ground] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310013 --game-index 12`
- ... 32 more signatures in flags.jsonl

## DROP-COVERED (84 flags, 17 signatures)

_the engine drops an action of this entry, but another entry with the same actions realises them all (no option lost)._

- **eldrazi_displacer_flicker** x24 -- T2 m1 `{land=Mariposa Military Base + cast:Living Wish}`  
  engine dropped [cast Living Wish]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Conservatory#13] hand=[Yavimaya Coast, Peregrine Drake, Eldrazi Displacer, Overgrowth, Mariposa Military Base, Living Wish, Emiel the Blessed] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310018 --game-index 17`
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
- **eldrazi_displacer_flicker** x7 -- T4 m1 `{land=Mariposa Military Base + cast:Training Grounds + cast:Trace of Abundance@6 + cast:Eldrazi Displacer}`  
  engine dropped [cast Eldrazi Displacer]; another menu entry's engine line wins here (the opponent has lost), so nothing it dropped can matter (would-be APPLY-DROP)  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3, Mariposa Military Base#35, Overgrowth#38@6] hand=[Mariposa Military Base, Training Grounds, Trace of Abundance, Eldrazi Displacer, Living Wish] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x6 -- T3 m1 `{land=Mariposa Military Base + cast:Eldrazi Displacer}`  
  engine dropped [cast Eldrazi Displacer]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Conservatory#13, Yavimaya Coast#57] hand=[Peregrine Drake, Eldrazi Displacer, Overgrowth, Mariposa Military Base, Emiel the Blessed, Dimensional Infiltrator, Training Grounds] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310018 --game-index 17`
- **eldrazi_displacer_flicker** x2 -- T3 m1 `{land=Mariposa Military Base + cast:Trace of Abundance@4 + cast:Fertile Ground@4}`  
  engine dropped [cast Trace of Abundance]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Kitchen#29, Aether Hub#4] hand=[Mariposa Military Base, Eldrazi Displacer, Trace of Abundance, Overgrowth, Trace of Abundance, Cloud of Faeries, Fertile Ground] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310009 --game-index 8`
- **eldrazi_displacer_flicker** x2 -- T3 m1 `{land=Mariposa Military Base + cast:Overgrowth@4}`  
  engine dropped [cast Overgrowth]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Kitchen#29, Aether Hub#4] hand=[Mariposa Military Base, Eldrazi Displacer, Trace of Abundance, Overgrowth, Trace of Abundance, Cloud of Faeries, Fertile Ground] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310009 --game-index 8`
- **eldrazi_displacer_flicker** x2 -- T3 m1 `{land=Brushland + cast:Overgrowth@6 + cast:Cloud of Faeries}`  
  engine dropped [cast Cloud of Faeries]; another menu entry's engine line wins here (the opponent has lost), so nothing it dropped can matter (would-be APPLY-DROP-ORDER)  
  board: board=[Kitchen#29, Adarkar Wastes#1, Fertile Ground#25@1] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 4`
- **eldrazi_displacer_flicker** x1 -- T3 m1 `{land=Mariposa Military Base + cast:Overgrowth@13}`  
  engine dropped [cast Overgrowth]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Conservatory#13, Yavimaya Coast#57] hand=[Peregrine Drake, Eldrazi Displacer, Overgrowth, Mariposa Military Base, Emiel the Blessed, Dimensional Infiltrator, Training Grounds] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310018 --game-index 17`
- **eldrazi_displacer_flicker** x1 -- T2 m1 `{land=Mariposa Military Base + cast:Fertile Ground@3}`  
  engine dropped [cast Fertile Ground]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Aether Hub#3] hand=[Mariposa Military Base, Mariposa Military Base, Fertile Ground, Overgrowth, Living Wish, Brushland, Training Grounds] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- ... 5 more signatures in flags.jsonl

## DOMINATED-LAND (114 flags, 54 signatures)

_another payment leaves a land untapped -- matters only if something could use it (Stage 3)._

- **eldrazi_displacer_flicker** x9 -- T2 m1 `{land=Conservatory + cast:Cloud of Faeries + cast:Living Wish}`  
  keeps Conservatory untapped -- by paying pay1[(float only)] ; pay2[Yavimaya Coast#58:U] ; pay3[Yavimaya Coast#58:C]; the engine ended board=[Yavimaya Coast#58(T), Wild Growth#56@58, Conservatory#13(T)(new), Cloud of Faeries#10(new)] hand=[Emiel the Blessed, Dimensional Infiltrator] float={G} life=18  
  board: board=[Yavimaya Coast#58, Wild Growth#56@58] hand=[Cloud of Faeries, Conservatory, Living Wish, Emiel the Blessed] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310012 --game-index 11`
- **eldrazi_displacer_flicker** x8 -- T3 m1 `{land=Conservatory + cast:Cloud of Faeries + cast:Eldrazi Displacer + cast:Fertile Ground@29 + cast:Cloud of Faeries}`  
  keeps Conservatory untapped -- by paying pay1[(float only)] ; pay2[Kitchen#29:U] ; pay3[(float only)] ; pay4[Kitchen#29:U Conservatory#13:G] ; pay5[Conservatory#13:G] ; pay6[Kitchen#29:G+W] ; pay7[(no payment exists)]; the engine ended board=[Kitchen#29(T), Conservatory#13(T), Wild Growth#53@29, Conservatory#14(T)(new), Cloud of Faeries#10(new), Cloud of Faeries#11(new), Fertile Ground#25(new)@29, Eldrazi Displacer#18(new)] hand=[Overgrowth, Trace of Abundance] float={*x1} life=20  
  board: board=[Kitchen#29, Conservatory#13, Wild Growth#53@29] hand=[Overgrowth, Cloud of Faeries, Eldrazi Displacer, Trace of Abundance, Fertile Ground, Conservatory, Cloud of Faeries] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310003 --game-index 2`
- **eldrazi_displacer_flicker** x8 -- T3 m1 `{land=Conservatory + cast:Cloud of Faeries + cast:Eldrazi Displacer + cast:Cloud of Faeries}`  
  keeps Conservatory untapped -- by paying pay1[(float only)] ; pay2[Kitchen#29:U] ; pay3[(float only)] ; pay4[Kitchen#29:U Conservatory#13:W] ; pay5[Kitchen#29:G]; the engine ended board=[Kitchen#29(T), Conservatory#13(T), Wild Growth#53@29, Conservatory#14(new), Cloud of Faeries#10(new), Cloud of Faeries#11(new), Eldrazi Displacer#18(new)] hand=[Overgrowth, Trace of Abundance, Fertile Ground] float={G} life=20  
  board: board=[Kitchen#29, Conservatory#13, Wild Growth#53@29] hand=[Overgrowth, Cloud of Faeries, Eldrazi Displacer, Trace of Abundance, Fertile Ground, Conservatory, Cloud of Faeries] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310003 --game-index 2`
- **eldrazi_displacer_flicker** x8 -- T4 m1 `{no land + cast:Peregrine Drake + cast:Dimensional Infiltrator + cast:Living Wish}`  
  keeps Mariposa Military Base untapped -- by paying pay1[(float only)] ; pay2[Conservatory#13:G Yavimaya Coast#57:U Mariposa Military Base#35:C] ; pay3[Conservatory#13:W Yavimaya Coast#57:U] ; pay4[(float only)]; the engine ended board=[Conservatory#13(T), Yavimaya Coast#57(T), Mariposa Military Base#35(T), Overgrowth#38@13, Peregrine Drake#42(new), Dimensional Infiltrator#200007(new)] hand=[Eldrazi Displacer, Emiel the Blessed, Training Grounds, Adarkar Wastes] float={G} life=18  
  board: board=[Conservatory#13, Yavimaya Coast#57, Mariposa Military Base#35, Overgrowth#38@13] hand=[Peregrine Drake, Eldrazi Displacer, Emiel the Blessed, Dimensional Infiltrator, Training Grounds, Living Wish] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310018 --game-index 17`
- **eldrazi_displacer_flicker** x7 -- T4 m1 `{no land + cast:Emiel the Blessed}`  
  keeps Mariposa Military Base untapped -- by paying pay1[Brushland#8:C+W Aether Hub#4:C+W keep-floating {C}]; the engine ended board=[Mariposa Military Base#37(T), Brushland#8(T), Wild Growth#54@8, Aether Hub#4(T), Trace of Abundance#47@4, Trace of Abundance#50@8, Emiel the Blessed#22(new)] hand=[Brushland, Living Wish] float={G}{C} life=16  
  board: board=[Mariposa Military Base#37, Brushland#8, Wild Growth#54@8, Aether Hub#4, Trace of Abundance#47@4, Trace of Abundance#50@8] hand=[Brushland, Emiel the Blessed, Living Wish] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310019 --game-index 18`
- **eldrazi_displacer_flicker** x3 -- T3 m1 `{land=Brushland + cast:Living Wish}`  
  keeps Kitchen untapped -- by paying pay1[Adarkar Wastes#1:C+G]; the engine ended board=[Kitchen#29(T), Adarkar Wastes#1(T), Fertile Ground#25@1, Brushland#6(new)] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Emiel the Blessed, Peregrine Drake, Adarkar Wastes] float={*x1} life=20  
  board: board=[Kitchen#29, Adarkar Wastes#1, Fertile Ground#25@1] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 4`
- **eldrazi_displacer_flicker** x3 -- T4 m1 `{no land + cast:Emiel the Blessed + cast:Cloud of Faeries}`  
  keeps Brushland untapped -- by paying pay1[(float only)] ; pay2[Brushland#6:W Yavimaya Coast#57:U Brushland#7:C keep-floating {W}{C}] ; pay3[Brushland#6:W]; the engine ended board=[Brushland#6(T), Wild Growth#53@6, Brushland#7(T), Yavimaya Coast#57(T), Training Grounds#51, Cloud of Faeries#10(new), Emiel the Blessed#21(new)] hand=[Conservatory, Emiel the Blessed, Conservatory] float={G} life=14  
  board: board=[Brushland#6, Wild Growth#53@6, Brushland#7, Yavimaya Coast#57, Training Grounds#51] hand=[Emiel the Blessed, Conservatory, Emiel the Blessed, Cloud of Faeries, Conservatory] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310008 --game-index 7`
- **eldrazi_displacer_flicker** x2 -- T3 m1 `{land=Aether Hub + cast:Cloud of Faeries}`  
  keeps Aether Hub untapped -- by paying pay1[Aether Hub#5:U] ; pay2[Conservatory#16:G]; the engine ended board=[Conservatory#16, Mariposa Military Base#37, Aether Hub#5(T)(new), Cloud of Faeries#12(new)] hand=[Cloud of Faeries, Trace of Abundance, Eldrazi Displacer, Conservatory] float={G} life=20  
  board: board=[Conservatory#16, Mariposa Military Base#37] hand=[Cloud of Faeries, Cloud of Faeries, Trace of Abundance, Eldrazi Displacer, Aether Hub, Conservatory] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310010 --game-index 9`
- **eldrazi_displacer_flicker** x2 -- T2 m1 `{land=Mariposa Military Base + cast:Cloud of Faeries + cast:Living Wish + cast:Fertile Ground@35 + cast:Cloud of Faeries}`  
  keeps Brushland untapped -- by paying pay1[Brushland#6:C] ; pay2[(float only)] ; pay3[Mariposa Military Base#35:C+U] ; pay4[(float only)] ; pay5[Mariposa Military Base#35:C+U Brushland#6:C] ; pay6[Mariposa Military Base#35:C+U keep-floating {C}] ; pay7[(float only)]; the engine ended board=[Brushland#6(T), Wild Growth#53@6, Mariposa Military Base#35(T)(new), Fertile Ground#25(new)@35, Cloud of Faeries#10(new), Cloud of Faeries#11(new), Dimensional Infiltrator#200007(new)] hand=[Emiel the Blessed, Training Grounds] float={G}{C} life=19  
  board: board=[Brushland#6, Wild Growth#53@6] hand=[Cloud of Faeries, Living Wish, Fertile Ground, Emiel the Blessed, Mariposa Military Base, Cloud of Faeries, Training Grounds] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310011 --game-index 10`
- **eldrazi_displacer_flicker** x2 -- T2 m1 `{land=Mariposa Military Base + cast:Cloud of Faeries + cast:Living Wish + cast:Fertile Ground@35}`  
  keeps Brushland untapped -- by paying pay1[Brushland#6:C] ; pay2[(float only)] ; pay3[Mariposa Military Base#35:C+U] ; pay4[Brushland#6:C] ; pay5[(float only)] ; pay6[Mariposa Military Base#35:C+U] ; pay7[Mariposa Military Base#35:C+U]; the engine ended board=[Brushland#6(T), Wild Growth#53@6, Mariposa Military Base#35(T)(new), Fertile Ground#25(new)@35, Cloud of Faeries#10(new), Cloud of Faeries#11(new), Dimensional Infiltrator#200007(new)] hand=[Emiel the Blessed, Training Grounds] float={G}{C} life=19  
  board: board=[Brushland#6, Wild Growth#53@6] hand=[Cloud of Faeries, Living Wish, Fertile Ground, Emiel the Blessed, Mariposa Military Base, Cloud of Faeries, Training Grounds] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310011 --game-index 10`
- **eldrazi_displacer_flicker** x2 -- T3 m1 `{land=Mariposa Military Base + cast:Trace of Abundance@4 + cast:Cloud of Faeries + cast:Fertile Ground@4}`  
  keeps Kitchen untapped -- by paying pay1[Kitchen#29:G Mariposa Military Base#37:C] ; pay2[(float only)] ; pay3[Aether Hub#4:C+U] ; pay4[Aether Hub#4:W+G]; the engine ended board=[Kitchen#29(T), Aether Hub#4(T), Mariposa Military Base#37(T)(new), Fertile Ground#26(new)@4, Cloud of Faeries#200002(new), Trace of Abundance#49(new)@4] hand=[Eldrazi Displacer, Overgrowth, Trace of Abundance] float={*x1} life=20  
  board: board=[Kitchen#29, Aether Hub#4] hand=[Mariposa Military Base, Eldrazi Displacer, Trace of Abundance, Overgrowth, Trace of Abundance, Cloud of Faeries, Fertile Ground] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310009 --game-index 8`
- **eldrazi_displacer_flicker** x2 -- T4 m1 `{no land + cast:Peregrine Drake + cast:Dimensional Infiltrator + cast:Living Wish}`  
  keeps Mariposa Military Base untapped -- by paying pay1[(float only)] ; pay2[Conservatory#13:G Yavimaya Coast#57:U Mariposa Military Base#35:C] ; pay3[Conservatory#13:G Yavimaya Coast#57:U] ; pay4[(float only)] ; pay5[Adarkar Wastes#200001:U]; the engine ended board=[Conservatory#13(T), Yavimaya Coast#57(T), Mariposa Military Base#35(T), Overgrowth#38@13, Peregrine Drake#42(new), Dimensional Infiltrator#200007(new), Adarkar Wastes#200001(T)(new), Training Grounds#51(new)] hand=[Eldrazi Displacer, Emiel the Blessed] float={G} life=17  
  board: board=[Conservatory#13, Yavimaya Coast#57, Mariposa Military Base#35, Overgrowth#38@13] hand=[Peregrine Drake, Eldrazi Displacer, Emiel the Blessed, Dimensional Infiltrator, Training Grounds, Living Wish] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310018 --game-index 17`
- ... 42 more signatures in flags.jsonl

