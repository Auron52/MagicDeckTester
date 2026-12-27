# Mana oracle run `plinv-sel34-tap`

1 decks x 1 games, seed 7310035, game index 34, binary `../../../build/scratch/payer-life/mtg.new6`. Engine: `MTG_MANA_ORACLE=2`.

**MISS = 2, ORACLE-GAP = 0.** Play identity with the oracle off: not checked.

```
=== MANA ORACLE leftover fold: tables=3136 folded=0 checked=0 mismatch=0 conflicts=0 spills=0 ===
=== MANA ORACLE pay-table memo: lookups=3795 hits=659 kept=1015 budget_full=0 checked=0 mismatch=0 ===
=== MANA ORACLE: decisions=9 plans=29 skipped=0 applies=5650 frontiers=5266 pruned=1471 options=4650 engine_drops=0 gate_rejects=221(checked 221, skipped 0) MISS=2 ORACLE-GAP=0 UNMODELED=0 CAPPED=0 ms=271 ===
=== MANA ORACLE classes: DOMINATED-LIFE=2 DOMINATED-LAND=1 ===
=== MANA ORACLE enum-gap rejections: noop=0 hidden=0 host_blind=0 cont_land=0 provider=0 ===
=== MANA ORACLE hit-only cuts: 2697 unpayable-payment subtrees not built ===
=== MANA ORACLE board memory: 0 searches capped by MTG_MANA_ORACLE_BOARD_MB, 1471 pruned frontier boards and 0 hit-only outcome boards given back early ===
=== MANA ORACLE shared boards: 259 outcome boards held for 384 outcomes (125 shared); 0 share checks ===
=== MANA ORACLE unmodeled: 53 x gate-rejected loop / combo variant (not driven) ===
=== MANA ORACLE rollback census: lost=0 depth0=0 depth1=0 depth2=0 depth3+=0 inconsistent=0 capped=0 unfaithful=0 no-failed-payment=0 unmodeled=0 reorder=0 off-menu=0 need_in_plan=0 need_later=0 ===
```

## Per deck

| deck | decisions | plans | DOMINATED-LIFE | DOMINATED-LAND |
|---|---|---|---|---|
| selesnya_lifegain | 9 | 29 | 2 | 1 |

## DOMINATED-LIFE (2 flags, 1 signatures)

_another payment of the same plan costs less life (painlands, Ancient Tomb)._

- **selesnya_lifegain** x2 -- T4 m1 `{no land + cast:Feed the Clan + cast:Elvish Archdruid}`  
  +1 life -- by paying pay1[Brushland#17:C Blighted Steppe#5:C Priest of Titania#53:G Llanowar Elves#46:G] ; pay2[(float only)]; the engine ended board=[Brushland#17(T), Blighted Steppe#5(T), Priest of Titania#53(T), Llanowar Elves#46(T), Elvish Archdruid#25(new)] hand=[Blossoming Bogbeast, Nykthos Paragon] float={G} life=27  
  board: board=[Brushland#17, Blighted Steppe#5, Priest of Titania#53, Llanowar Elves#46] hand=[Blossoming Bogbeast, Nykthos Paragon, Feed the Clan, Elvish Archdruid] float=- life=23  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310035 --game-index 68`

## DOMINATED-LAND (1 flags, 1 signatures)

_another payment leaves a land untapped -- matters only if something could use it (Stage 3)._

- **selesnya_lifegain** x1 -- T3 m1 `{no land + cast:Feed the Clan + cast:Llanowar Elves}`  
  keeps Blighted Steppe untapped -- by paying pay1[Brushland#17:G] ; pay2[Priest of Titania#53:G]; the engine ended board=[Brushland#17(T), Blighted Steppe#5(T), Priest of Titania#53(T), Llanowar Elves#46(new)] hand=[Blossoming Bogbeast, Nykthos Paragon, Feed the Clan] float=- life=23  
  board: board=[Brushland#17, Blighted Steppe#5, Priest of Titania#53] hand=[Blossoming Bogbeast, Feed the Clan, Nykthos Paragon, Feed the Clan, Llanowar Elves] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310035 --game-index 68`

