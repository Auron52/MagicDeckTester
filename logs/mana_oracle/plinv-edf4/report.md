# Mana oracle run `plinv-edf4`

1 decks x 1 games, seed 7310005, game index 4, binary `../../../build/scratch/payer-life/mtg.new6`. Engine: `MTG_MANA_ORACLE=2`.

**MISS = 101, ORACLE-GAP = 0.** Play identity with the oracle off: not checked.

```
=== MANA ORACLE leftover fold: tables=78703 folded=161561 checked=0 mismatch=0 conflicts=0 spills=0 ===
=== MANA ORACLE pay-table memo: lookups=126467 hits=47764 kept=13009 budget_full=34255 checked=0 mismatch=0 ===
=== MANA ORACLE: decisions=5 plans=234 skipped=0 applies=586704 frontiers=558475 pruned=348941 options=573416 engine_drops=8 gate_rejects=714(checked 714, skipped 0) MISS=101 ORACLE-GAP=0 UNMODELED=173 CAPPED=0 ms=53681 ===
=== MANA ORACLE classes: PHANTOM=6 DOMINATED-LIFE=101 DOMINATED-LAND=13 DROP-COVERED=2 UNMODELED=173 ===
=== MANA ORACLE enum-gap rejections: noop=0 hidden=0 host_blind=0 cont_land=0 provider=0 ===
=== MANA ORACLE hit-only cuts: 61098 unpayable-payment subtrees not built ===
=== MANA ORACLE order fold: 6 order variants are an earlier order's apply (trailing activations) ===
=== MANA ORACLE board memory: 0 searches capped by MTG_MANA_ORACLE_BOARD_MB, 407345 pruned frontier boards and 0 hit-only outcome boards given back early ===
=== MANA ORACLE shared boards: 8758 outcome boards held for 28229 outcomes (19471 shared); 0 share checks ===
=== MANA ORACLE capped-plan escalation: 42 retried, 42 finished ===
=== MANA ORACLE unmodeled: 4 x combo-route macro ===
=== MANA ORACLE unmodeled: 95 x engine tapped a mana source outside any payment ===
=== MANA ORACLE unmodeled: 296 x gate-rejected loop / combo variant (not driven) ===
=== MANA ORACLE unmodeled: 74 x untap effect chose among different lands ===
=== MANA ORACLE rollback census: lost=0 depth0=0 depth1=0 depth2=0 depth3+=0 inconsistent=0 capped=0 unfaithful=0 no-failed-payment=0 unmodeled=0 reorder=0 off-menu=0 need_in_plan=0 need_later=0 ===
```

## Per deck

| deck | decisions | plans | DOMINATED-LIFE | UNMODELED | PHANTOM | DROP-COVERED | DOMINATED-LAND |
|---|---|---|---|---|---|---|---|
| eldrazi_displacer_flicker | 5 | 234 | 101 | 173 | 6 | 2 | 13 |

## DOMINATED-LIFE (101 flags, 30 signatures)

_another payment of the same plan costs less life (painlands, Ancient Tomb)._

- **eldrazi_displacer_flicker** x9 -- T2 m1 `{land=Adarkar Wastes + cast:Cloud of Faeries + cast:Living Wish}`  
  +1 life -- by paying pay1[(float only)] ; pay2[Kitchen#29:U Adarkar Wastes#1:C] ; pay3[Kitchen#29:G Adarkar Wastes#1:C]; the engine ended board=[Kitchen#29(T), Adarkar Wastes#1(T)(new), Cloud of Faeries#10(new)] hand=[Overgrowth, Emiel the Blessed, Fertile Ground, Brushland, Emiel the Blessed, Dimensional Infiltrator] float=- life=19  
  board: board=[Kitchen#29] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Adarkar Wastes, Fertile Ground, Brushland, Emiel the Blessed] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 8`
- **eldrazi_displacer_flicker** x9 -- T3 m1 `{land=Brushland + cast:Overgrowth@6 + cast:Cloud of Faeries + cast:Living Wish + cast:Peregrine Drake}`  
  +1 life -- by paying pay1[(float only)] ; pay2[Adarkar Wastes#1:C+U Kitchen#29:G] ; pay3[(float only)] ; pay4[Kitchen#29:G Adarkar Wastes#1:C+U Brushland#6:C] ; pay5[Kitchen#29:G Adarkar Wastes#1:C+W] ; pay6[Brushland#6:C keep-floating {C}]; the engine ended board=[Kitchen#29(T), Adarkar Wastes#1(T), Fertile Ground#25@1, Brushland#6(T)(new), Cloud of Faeries#10(new), Peregrine Drake#42(new), Overgrowth#38(new)@6] hand=[Emiel the Blessed, Emiel the Blessed, Dimensional Infiltrator] float={G} life=19  
  board: board=[Kitchen#29, Adarkar Wastes#1, Fertile Ground#25@1] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 8`
- **eldrazi_displacer_flicker** x8 -- T3 m1 `{land=Brushland + cast:Emiel the Blessed + cast:Cloud of Faeries + cast:Peregrine Drake}`  
  +1 life -- by paying pay1[(float only)] ; pay2[Adarkar Wastes#1:C+U Kitchen#29:G] ; pay3[(float only)] ; pay4[Kitchen#29:G Adarkar Wastes#1:C+U Brushland#6:C] ; pay5[Kitchen#29:G Adarkar Wastes#1:W+W Brushland#6:C] ; pay6[(no payment exists)]; the engine ended board=[Kitchen#29(T), Adarkar Wastes#1(T), Fertile Ground#25@1, Brushland#6(T)(new), Cloud of Faeries#10(new), Peregrine Drake#42(new), Emiel the Blessed#21(new)] hand=[Overgrowth, Living Wish, Emiel the Blessed] float=- life=18  
  board: board=[Kitchen#29, Adarkar Wastes#1, Fertile Ground#25@1] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 8`
- **eldrazi_displacer_flicker** x8 -- T3 m1 `{land=Brushland + cast:Overgrowth@1 + cast:Emiel the Blessed + cast:Cloud of Faeries}`  
  +1 life -- by paying pay1[(float only)] ; pay2[Adarkar Wastes#1:C+U Kitchen#29:G] ; pay3[Kitchen#29:G Brushland#6:C] ; pay4[Adarkar Wastes#1:W+W] ; pay5[(no payment exists)]; the engine ended board=[Kitchen#29(T), Adarkar Wastes#1(T), Fertile Ground#25@1, Brushland#6(T)(new), Cloud of Faeries#10(new), Overgrowth#38(new)@1, Emiel the Blessed#21(new)] hand=[Living Wish, Emiel the Blessed, Peregrine Drake] float=- life=18  
  board: board=[Kitchen#29, Adarkar Wastes#1, Fertile Ground#25@1] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 8`
- **eldrazi_displacer_flicker** x8 -- T3 m1 `{land=Brushland + cast:Emiel the Blessed + cast:Cloud of Faeries}`  
  +1 life; keeps Kitchen untapped -- by paying pay1[(float only)] ; pay2[Kitchen#29:U Adarkar Wastes#1:C+W Brushland#6:C] ; pay3[Adarkar Wastes#1:C+W]; the engine ended board=[Kitchen#29(T), Adarkar Wastes#1(T), Fertile Ground#25@1, Brushland#6(T)(new), Cloud of Faeries#10(new), Emiel the Blessed#21(new)] hand=[Overgrowth, Living Wish, Emiel the Blessed, Peregrine Drake] float={G} life=19  
  board: board=[Kitchen#29, Adarkar Wastes#1, Fertile Ground#25@1] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 8`
- **eldrazi_displacer_flicker** x8 -- T3 m1 `{no land + cast:Emiel the Blessed + cast:Cloud of Faeries}`  
  +1 life -- by paying pay1[(float only)] ; pay2[Kitchen#29:U Adarkar Wastes#1:C+W] ; pay3[Kitchen#29:G Adarkar Wastes#1:C+W]; the engine ended board=[Kitchen#29(T), Adarkar Wastes#1(T), Fertile Ground#25@1, Cloud of Faeries#10(new), Emiel the Blessed#21(new)] hand=[Overgrowth, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=19  
  board: board=[Kitchen#29, Adarkar Wastes#1, Fertile Ground#25@1] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 8`
- **eldrazi_displacer_flicker** x6 -- T3 m1 `{land=Brushland + cast:Overgrowth@6 + cast:Cloud of Faeries + cast:Living Wish}`  
  +1 life; keeps Kitchen untapped -- by paying pay1[(float only)] ; pay2[Adarkar Wastes#1:C+U Kitchen#29:G] ; pay3[Adarkar Wastes#1:C+W] ; pay4[Brushland#6:C keep-floating {C}]; the engine ended board=[Kitchen#29(T), Adarkar Wastes#1(T), Fertile Ground#25@1, Brushland#6(T)(new), Cloud of Faeries#10(new), Overgrowth#38(new)@6] hand=[Emiel the Blessed, Emiel the Blessed, Peregrine Drake, Essence Depleter] float=- life=19  
  board: board=[Kitchen#29, Adarkar Wastes#1, Fertile Ground#25@1] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 8`
- **eldrazi_displacer_flicker** x5 -- T3 m1 `{land=Brushland + cast:Cloud of Faeries + cast:Living Wish + cast:Peregrine Drake}`  
  +1 life; keeps Kitchen untapped -- by paying pay1[(float only)] ; pay2[Adarkar Wastes#1:C+U Kitchen#29:G] ; pay3[(float only)] ; pay4[Kitchen#29:G Adarkar Wastes#1:C+U Brushland#6:C] ; pay5[Adarkar Wastes#1:C+G]; the engine ended board=[Kitchen#29(T), Adarkar Wastes#1(T), Fertile Ground#25@1, Brushland#6(new), Cloud of Faeries#10(new), Peregrine Drake#42(new)] hand=[Overgrowth, Emiel the Blessed, Emiel the Blessed, Essence Depleter] float={*x1} life=19  
  board: board=[Kitchen#29, Adarkar Wastes#1, Fertile Ground#25@1] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 8`
- **eldrazi_displacer_flicker** x5 -- T3 m1 `{land=Brushland + cast:Overgrowth@1 + cast:Cloud of Faeries + cast:Living Wish}`  
  +1 life -- by paying pay1[(float only)] ; pay2[Adarkar Wastes#1:C+U Kitchen#29:G] ; pay3[Kitchen#29:G Adarkar Wastes#1:C+G Brushland#6:C] ; pay4[(float only)]; the engine ended board=[Kitchen#29(T), Adarkar Wastes#1(T), Fertile Ground#25@1, Brushland#6(T)(new), Cloud of Faeries#10(new), Overgrowth#38(new)@1] hand=[Emiel the Blessed, Emiel the Blessed, Peregrine Drake, Essence Depleter] float={G}{*x1} life=19  
  board: board=[Kitchen#29, Adarkar Wastes#1, Fertile Ground#25@1] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 8`
- **eldrazi_displacer_flicker** x3 -- T3 m1 `{land=Brushland + cast:Overgrowth@6 + cast:Cloud of Faeries + cast:Living Wish}`  
  +1 life -- by paying pay1[(float only)] ; pay2[Adarkar Wastes#1:C+U Kitchen#29:G] ; pay3[Kitchen#29:G Adarkar Wastes#1:C+G Brushland#6:C] ; pay4[(float only)]; the engine ended board=[Kitchen#29(T), Adarkar Wastes#1(T), Fertile Ground#25@1, Brushland#6(T)(new), Cloud of Faeries#10(new), Overgrowth#38(new)@6] hand=[Emiel the Blessed, Emiel the Blessed, Peregrine Drake, Dimensional Infiltrator] float=- life=19  
  board: board=[Kitchen#29, Adarkar Wastes#1, Fertile Ground#25@1] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 8`
- **eldrazi_displacer_flicker** x2 -- T2 m1 `{land=Adarkar Wastes + cast:Cloud of Faeries + cast:Fertile Ground@1}`  
  +1 life -- by paying pay1[(float only)] ; pay2[Kitchen#29:U Adarkar Wastes#1:C] ; pay3[Kitchen#29:G Adarkar Wastes#1:C]; the engine ended board=[Kitchen#29(T), Adarkar Wastes#1(T)(new), Cloud of Faeries#10(new), Fertile Ground#25(new)@1] hand=[Overgrowth, Emiel the Blessed, Living Wish, Brushland, Emiel the Blessed] float=- life=19  
  board: board=[Kitchen#29] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Adarkar Wastes, Fertile Ground, Brushland, Emiel the Blessed] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 8`
- **eldrazi_displacer_flicker** x2 -- T2 m1 `{land=Adarkar Wastes + cast:Cloud of Faeries + cast:Fertile Ground@29}`  
  +1 life -- by paying pay1[(float only)] ; pay2[Kitchen#29:U Adarkar Wastes#1:C] ; pay3[Kitchen#29:G Adarkar Wastes#1:C]; the engine ended board=[Kitchen#29(T), Adarkar Wastes#1(T)(new), Cloud of Faeries#10(new), Fertile Ground#25(new)@29] hand=[Overgrowth, Emiel the Blessed, Living Wish, Brushland, Emiel the Blessed] float=- life=19  
  board: board=[Kitchen#29] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Adarkar Wastes, Fertile Ground, Brushland, Emiel the Blessed] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 8`
- ... 18 more signatures in flags.jsonl

## UNMODELED (173 flags, 37 signatures)

_the oracle cannot drive something this plan needs, so it gives no verdict._

- **eldrazi_displacer_flicker** x16 -- T2 m1 `{land=Brushland + cast:Cloud of Faeries + cast:Living Wish}`  
  a mana choice the oracle does not drive: (an engine tap-ahead before an untap effect)  
  board: board=[Kitchen#29] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Adarkar Wastes, Fertile Ground, Brushland, Emiel the Blessed] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 8`
- **eldrazi_displacer_flicker** x13 -- T2 m1 `{land=Brushland + cast:Living Wish}`  
  a mana choice the oracle does not drive: (an engine tap-ahead before an untap effect)  
  board: board=[Kitchen#29] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Adarkar Wastes, Fertile Ground, Brushland, Emiel the Blessed] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 8`
- **eldrazi_displacer_flicker** x9 -- T3 m1 `{land=Brushland + cast:Overgrowth@6 + cast:Cloud of Faeries + cast:Living Wish + cast:Peregrine Drake}`  
  a mana choice the oracle does not drive: (an engine tap-ahead before an untap effect), (an untap effect's choice of lands)  
  board: board=[Kitchen#29, Adarkar Wastes#1, Fertile Ground#25@1] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 8`
- **eldrazi_displacer_flicker** x9 -- T3 m1 `{land=Brushland + cast:Overgrowth@1 + cast:Cloud of Faeries + cast:Living Wish}`  
  a mana choice the oracle does not drive: (an engine tap-ahead before an untap effect), (an untap effect's choice of lands)  
  board: board=[Kitchen#29, Adarkar Wastes#1, Fertile Ground#25@1] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 8`
- **eldrazi_displacer_flicker** x9 -- T3 m1 `{land=Brushland + cast:Overgrowth@6 + cast:Cloud of Faeries + cast:Living Wish}`  
  a mana choice the oracle does not drive: (an engine tap-ahead before an untap effect), (an untap effect's choice of lands)  
  board: board=[Kitchen#29, Adarkar Wastes#1, Fertile Ground#25@1] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 8`
- **eldrazi_displacer_flicker** x9 -- T3 m1 `{no land + cast:Overgrowth@29 + cast:Cloud of Faeries + cast:Living Wish}`  
  a mana choice the oracle does not drive: (an engine tap-ahead before an untap effect)  
  board: board=[Kitchen#29, Adarkar Wastes#1, Fertile Ground#25@1] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 8`
- **eldrazi_displacer_flicker** x8 -- T2 m1 `{land=Adarkar Wastes + cast:Cloud of Faeries + cast:Living Wish}`  
  a mana choice the oracle does not drive: (an engine tap-ahead before an untap effect)  
  board: board=[Kitchen#29] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Adarkar Wastes, Fertile Ground, Brushland, Emiel the Blessed] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 8`
- **eldrazi_displacer_flicker** x8 -- T2 m1 `{land=Adarkar Wastes + cast:Living Wish}`  
  a mana choice the oracle does not drive: (an engine tap-ahead before an untap effect)  
  board: board=[Kitchen#29] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Adarkar Wastes, Fertile Ground, Brushland, Emiel the Blessed] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 8`
- **eldrazi_displacer_flicker** x8 -- T3 m1 `{land=Brushland + cast:Emiel the Blessed + cast:Cloud of Faeries + cast:Peregrine Drake}`  
  a mana choice the oracle does not drive: (an untap effect's choice of lands)  
  board: board=[Kitchen#29, Adarkar Wastes#1, Fertile Ground#25@1] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 8`
- **eldrazi_displacer_flicker** x8 -- T3 m1 `{land=Brushland + cast:Cloud of Faeries + cast:Living Wish + cast:Peregrine Drake}`  
  a mana choice the oracle does not drive: (an engine tap-ahead before an untap effect)  
  board: board=[Kitchen#29, Adarkar Wastes#1, Fertile Ground#25@1] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 8`
- **eldrazi_displacer_flicker** x8 -- T3 m1 `{land=Brushland + cast:Overgrowth@1 + cast:Emiel the Blessed + cast:Cloud of Faeries}`  
  a mana choice the oracle does not drive: (an engine tap-ahead before an untap effect), (an untap effect's choice of lands)  
  board: board=[Kitchen#29, Adarkar Wastes#1, Fertile Ground#25@1] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 8`
- **eldrazi_displacer_flicker** x8 -- T3 m1 `{land=Brushland + cast:Emiel the Blessed + cast:Cloud of Faeries}`  
  a mana choice the oracle does not drive: (an untap effect's choice of lands)  
  board: board=[Kitchen#29, Adarkar Wastes#1, Fertile Ground#25@1] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 8`
- ... 25 more signatures in flags.jsonl

## PHANTOM (6 flags, 3 signatures)

_the menu offers a plan no order or payment realises (search noise, not a miss)._

- **eldrazi_displacer_flicker** x2 -- T3 m1 `{land=Brushland + cast:Cloud of Faeries + cast:Peregrine Drake + act:Kitchen(x1)}`  
  engine dropped [cast Kitchen (activation)]; no order or payment realises it  
  board: board=[Kitchen#29, Adarkar Wastes#1, Fertile Ground#25@1] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 8`
- **eldrazi_displacer_flicker** x2 -- T3 m1 `{no land + cast:Cloud of Faeries + act:Kitchen(x1)}`  
  engine dropped [cast Kitchen (activation)]; no order or payment realises it  
  board: board=[Kitchen#29, Adarkar Wastes#1, Fertile Ground#25@1] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 8`
- **eldrazi_displacer_flicker** x2 -- T3 m1 `{land=Brushland + act:Kitchen(x1)}`  
  engine dropped [cast Kitchen (activation)]; no order or payment realises it  
  board: board=[Kitchen#29, Adarkar Wastes#1, Fertile Ground#25@1] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 8`

## DROP-COVERED (2 flags, 1 signatures)

_the engine drops an action of this entry, but another entry with the same actions realises them all (no option lost)._

- **eldrazi_displacer_flicker** x2 -- T3 m1 `{land=Brushland + cast:Overgrowth@6 + cast:Cloud of Faeries}`  
  engine dropped [cast Cloud of Faeries]; another menu entry's engine line wins here (the opponent has lost), so nothing it dropped can matter (would-be APPLY-DROP-ORDER)  
  board: board=[Kitchen#29, Adarkar Wastes#1, Fertile Ground#25@1] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 8`

## DOMINATED-LAND (13 flags, 7 signatures)

_another payment leaves a land untapped -- matters only if something could use it (Stage 3)._

- **eldrazi_displacer_flicker** x3 -- T3 m1 `{land=Brushland + cast:Living Wish}`  
  keeps Kitchen untapped -- by paying pay1[Adarkar Wastes#1:C+G]; the engine ended board=[Kitchen#29(T), Adarkar Wastes#1(T), Fertile Ground#25@1, Brushland#6(new)] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Emiel the Blessed, Peregrine Drake, Adarkar Wastes] float={*x1} life=20  
  board: board=[Kitchen#29, Adarkar Wastes#1, Fertile Ground#25@1] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 8`
- **eldrazi_displacer_flicker** x2 -- T3 m1 `{land=Brushland + cast:Cloud of Faeries + cast:Living Wish}`  
  keeps Kitchen untapped -- by paying pay1[(float only)] ; pay2[Adarkar Wastes#1:C+U Kitchen#29:G] ; pay3[Adarkar Wastes#1:C+U Brushland#6:C] ; pay4[(float only)]; the engine ended board=[Kitchen#29(T), Adarkar Wastes#1(T), Fertile Ground#25@1, Brushland#6(T)(new), Cloud of Faeries#10(new), Dimensional Infiltrator#200007(new)] hand=[Overgrowth, Emiel the Blessed, Emiel the Blessed, Peregrine Drake] float={*x1} life=20  
  board: board=[Kitchen#29, Adarkar Wastes#1, Fertile Ground#25@1] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 8`
- **eldrazi_displacer_flicker** x2 -- T3 m1 `{no land + cast:Overgrowth@1 + cast:Cloud of Faeries}`  
  keeps Kitchen untapped -- by paying pay1[(float only)] ; pay2[Kitchen#29:U Adarkar Wastes#1:C+R] ; pay3[Adarkar Wastes#1:C+G]; the engine ended board=[Kitchen#29(T), Adarkar Wastes#1(T), Fertile Ground#25@1, Cloud of Faeries#10(new), Overgrowth#38(new)@1] hand=[Emiel the Blessed, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float={*x1} life=20  
  board: board=[Kitchen#29, Adarkar Wastes#1, Fertile Ground#25@1] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 8`
- **eldrazi_displacer_flicker** x2 -- T3 m1 `{land=Brushland + cast:Living Wish}`  
  keeps Kitchen untapped -- by paying pay1[Adarkar Wastes#1:C+G] ; pay2[(float only)] ; pay3[Kitchen#29:U Brushland#6:C] ; pay4[Adarkar Wastes#1:C+U]; the engine ended board=[Kitchen#29(T), Adarkar Wastes#1(T), Fertile Ground#25@1, Brushland#6(T)(new), Cloud of Faeries#10(new), Dimensional Infiltrator#200007(new)] hand=[Overgrowth, Emiel the Blessed, Emiel the Blessed, Peregrine Drake] float={*x1} life=20  
  board: board=[Kitchen#29, Adarkar Wastes#1, Fertile Ground#25@1] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 8`
- **eldrazi_displacer_flicker** x2 -- T3 m1 `{no land + cast:Living Wish}`  
  keeps Kitchen untapped -- by paying pay1[Adarkar Wastes#1:C+G] ; pay2[(float only)] ; pay3[Kitchen#29:U Brushland#6:C] ; pay4[Adarkar Wastes#1:C+U]; the engine ended board=[Kitchen#29(T), Adarkar Wastes#1(T), Fertile Ground#25@1, Brushland#6(T)(new), Cloud of Faeries#10(new), Dimensional Infiltrator#200007(new)] hand=[Overgrowth, Emiel the Blessed, Emiel the Blessed, Peregrine Drake] float={*x1} life=20  
  board: board=[Kitchen#29, Adarkar Wastes#1, Fertile Ground#25@1] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 8`
- **eldrazi_displacer_flicker** x1 -- T3 m1 `{land=Brushland + cast:Cloud of Faeries + cast:Living Wish}`  
  keeps Brushland untapped -- by paying pay1[(float only)] ; pay2[Kitchen#29:U Adarkar Wastes#1:C+R] ; pay3[Kitchen#29:G Adarkar Wastes#1:C+R keep-floating {R}] ; pay4[(float only)]; the engine ended board=[Kitchen#29(T), Adarkar Wastes#1(T), Fertile Ground#25@1, Brushland#6(T)(new), Cloud of Faeries#10(new), Vexing Shusher#200005(new)] hand=[Overgrowth, Emiel the Blessed, Emiel the Blessed, Peregrine Drake] float={C} life=20  
  board: board=[Kitchen#29, Adarkar Wastes#1, Fertile Ground#25@1] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 8`
- **eldrazi_displacer_flicker** x1 -- T3 m1 `{no land + cast:Cloud of Faeries + cast:Living Wish}`  
  keeps Kitchen untapped -- by paying pay1[(float only)] ; pay2[Adarkar Wastes#1:C+U Kitchen#29:G] ; pay3[Adarkar Wastes#1:C+G] ; pay4[Brushland#6:G]; the engine ended board=[Kitchen#29(T), Adarkar Wastes#1(T), Fertile Ground#25@1, Cloud of Faeries#10(new), Brushland#6(T)(new), Vexing Shusher#200005(new)] hand=[Overgrowth, Emiel the Blessed, Emiel the Blessed, Peregrine Drake] float={C} life=19  
  board: board=[Kitchen#29, Adarkar Wastes#1, Fertile Ground#25@1] hand=[Overgrowth, Emiel the Blessed, Cloud of Faeries, Living Wish, Brushland, Emiel the Blessed, Peregrine Drake] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310005 --game-index 8`

