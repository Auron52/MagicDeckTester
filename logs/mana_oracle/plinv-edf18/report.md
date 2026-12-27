# Mana oracle run `plinv-edf18`

1 decks x 1 games, seed 7310019, game index 18, binary `../../../build/scratch/payer-life/mtg.new6`. Engine: `MTG_MANA_ORACLE=2`.

**MISS = 17, ORACLE-GAP = 0.** Play identity with the oracle off: not checked.

```
=== MANA ORACLE leftover fold: tables=1642 folded=3991 checked=0 mismatch=0 conflicts=0 spills=0 ===
=== MANA ORACLE pay-table memo: lookups=3093 hits=1451 kept=206 budget_full=0 checked=0 mismatch=0 ===
=== MANA ORACLE: decisions=7 plans=110 skipped=0 applies=19046 frontiers=4093 pruned=1001 options=18326 engine_drops=0 gate_rejects=85(checked 85, skipped 0) MISS=17 ORACLE-GAP=0 UNMODELED=6 CAPPED=0 ms=1993 ===
=== MANA ORACLE classes: DOMINATED-LIFE=16 DOMINATED-OTHER=1 DOMINATED-LAND=11 UNMODELED=6 ===
=== MANA ORACLE enum-gap rejections: noop=0 hidden=0 host_blind=0 cont_land=0 provider=0 ===
=== MANA ORACLE hit-only cuts: 132 unpayable-payment subtrees not built ===
=== MANA ORACLE board memory: 0 searches capped by MTG_MANA_ORACLE_BOARD_MB, 1001 pruned frontier boards and 0 hit-only outcome boards given back early ===
=== MANA ORACLE shared boards: 5238 outcome boards held for 14953 outcomes (9715 shared); 0 share checks ===
=== MANA ORACLE capped-plan escalation: 1 retried, 1 finished ===
=== MANA ORACLE unmodeled: 2 x combo-route macro ===
=== MANA ORACLE unmodeled: 2 x engine tapped a mana source outside any payment ===
=== MANA ORACLE unmodeled: 49 x gate-rejected loop / combo variant (not driven) ===
=== MANA ORACLE unmodeled: 2 x untap effect chose among different lands ===
=== MANA ORACLE rollback census: lost=0 depth0=0 depth1=0 depth2=0 depth3+=0 inconsistent=0 capped=0 unfaithful=0 no-failed-payment=0 unmodeled=0 reorder=0 off-menu=0 need_in_plan=0 need_later=0 ===
```

## Per deck

| deck | decisions | plans | DOMINATED-LIFE | DOMINATED-OTHER | UNMODELED | DOMINATED-LAND |
|---|---|---|---|---|---|---|
| eldrazi_displacer_flicker | 7 | 110 | 16 | 1 | 6 | 11 |

## DOMINATED-LIFE (16 flags, 13 signatures)

_another payment of the same plan costs less life (painlands, Ancient Tomb)._

- **eldrazi_displacer_flicker** x4 -- T4 m1 `{land=Brushland + cast:Living Wish}`  
  +1 life -- by paying pay1[Brushland#8:C+G]; the engine ended board=[Mariposa Military Base#37, Brushland#8(T), Wild Growth#54@8, Aether Hub#4, Trace of Abundance#47@4, Trace of Abundance#50@8, Brushland#9(new)] hand=[Emiel the Blessed, Cloud of Faeries] float={*x1} life=15  
  board: board=[Mariposa Military Base#37, Brushland#8, Wild Growth#54@8, Aether Hub#4, Trace of Abundance#47@4, Trace of Abundance#50@8] hand=[Brushland, Emiel the Blessed, Living Wish] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310019 --game-index 36`
- **eldrazi_displacer_flicker** x1 -- T4 m1 `{no land + cast:Living Wish}`  
  +1 life -- by paying pay1[Brushland#8:C+G]; the engine ended board=[Mariposa Military Base#37, Brushland#8(T), Wild Growth#54@8, Aether Hub#4, Trace of Abundance#47@4, Trace of Abundance#50@8, Brushland#9(new)] hand=[Emiel the Blessed, Cloud of Faeries] float={*x1} life=15  
  board: board=[Mariposa Military Base#37, Brushland#8, Wild Growth#54@8, Aether Hub#4, Trace of Abundance#47@4, Trace of Abundance#50@8] hand=[Brushland, Emiel the Blessed, Living Wish] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310019 --game-index 36`
- **eldrazi_displacer_flicker** x1 -- T4 m1 `{land=Brushland + cast:Living Wish}`  
  +1 life -- by paying pay1[Brushland#8:C+U Mariposa Military Base#37:C] ; pay2[(float only)]; the engine ended board=[Mariposa Military Base#37(T), Brushland#8(T), Wild Growth#54@8, Aether Hub#4, Trace of Abundance#47@4, Trace of Abundance#50@8, Brushland#9(new), Dimensional Infiltrator#200007(new)] hand=[Emiel the Blessed] float=- life=15  
  board: board=[Mariposa Military Base#37, Brushland#8, Wild Growth#54@8, Aether Hub#4, Trace of Abundance#47@4, Trace of Abundance#50@8] hand=[Brushland, Emiel the Blessed, Living Wish] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310019 --game-index 36`
- **eldrazi_displacer_flicker** x1 -- T4 m1 `{land=Brushland + cast:Living Wish}`  
  +1 life; keeps Mariposa Military Base untapped -- by paying pay1[Brushland#8:C+G] ; pay2[Aether Hub#4:C+B]; the engine ended board=[Mariposa Military Base#37(T), Brushland#8(T), Wild Growth#54@8, Aether Hub#4(T), Trace of Abundance#47@4, Trace of Abundance#50@8, Brushland#9(new), Essence Depleter#200006(new)] hand=[Emiel the Blessed] float={*x1} life=15  
  board: board=[Mariposa Military Base#37, Brushland#8, Wild Growth#54@8, Aether Hub#4, Trace of Abundance#47@4, Trace of Abundance#50@8] hand=[Brushland, Emiel the Blessed, Living Wish] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310019 --game-index 36`
- **eldrazi_displacer_flicker** x1 -- T4 m1 `{land=Brushland + cast:Living Wish}`  
  +1 life; keeps Mariposa Military Base untapped -- by paying pay1[Brushland#8:C+G] ; pay2[Aether Hub#4:C+W]; the engine ended board=[Mariposa Military Base#37(T), Brushland#8(T), Wild Growth#54@8, Aether Hub#4(T), Trace of Abundance#47@4, Trace of Abundance#50@8, Brushland#9(new), Eldrazi Displacer#200003(new)] hand=[Emiel the Blessed] float={*x1} life=15  
  board: board=[Mariposa Military Base#37, Brushland#8, Wild Growth#54@8, Aether Hub#4, Trace of Abundance#47@4, Trace of Abundance#50@8] hand=[Brushland, Emiel the Blessed, Living Wish] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310019 --game-index 36`
- **eldrazi_displacer_flicker** x1 -- T4 m1 `{land=Brushland + cast:Living Wish}`  
  +1 life -- by paying pay1[Brushland#8:C+G] ; pay2[Aether Hub#4:C+R]; the engine ended board=[Mariposa Military Base#37, Brushland#8(T), Wild Growth#54@8, Aether Hub#4(T), Trace of Abundance#47@4, Trace of Abundance#50@8, Brushland#9(new), Vexing Shusher#200005(new)] hand=[Emiel the Blessed] float={C} life=15  
  board: board=[Mariposa Military Base#37, Brushland#8, Wild Growth#54@8, Aether Hub#4, Trace of Abundance#47@4, Trace of Abundance#50@8] hand=[Brushland, Emiel the Blessed, Living Wish] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310019 --game-index 36`
- **eldrazi_displacer_flicker** x1 -- T4 m1 `{no land + cast:Living Wish}`  
  +2 life; keeps Mariposa Military Base untapped -- by paying pay1[Brushland#8:C+W Aether Hub#4:C+W] ; pay2[Adarkar Wastes#200001:C]; the engine ended board=[Mariposa Military Base#37(T), Brushland#8(T), Wild Growth#54@8, Aether Hub#4(T), Trace of Abundance#47@4, Trace of Abundance#50@8, Adarkar Wastes#200001(T)(new), Emiel the Blessed#22(new)] hand=[Brushland] float={*x1} life=14  
  board: board=[Mariposa Military Base#37, Brushland#8, Wild Growth#54@8, Aether Hub#4, Trace of Abundance#47@4, Trace of Abundance#50@8] hand=[Brushland, Emiel the Blessed, Living Wish] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310019 --game-index 36`
- **eldrazi_displacer_flicker** x1 -- T4 m1 `{no land + cast:Living Wish}`  
  +1 life -- by paying pay1[Brushland#8:C+W Aether Hub#4:C+W] ; pay2[(float only)]; the engine ended board=[Brushland#8(T), Wild Growth#54@8, Aether Hub#4(T), Trace of Abundance#47@4, Trace of Abundance#50@8, Azorius Chancery#200000(T)(new), Emiel the Blessed#22(new)] hand=[Brushland, Mariposa Military Base] float=- life=15  
  board: board=[Mariposa Military Base#37, Brushland#8, Wild Growth#54@8, Aether Hub#4, Trace of Abundance#47@4, Trace of Abundance#50@8] hand=[Brushland, Emiel the Blessed, Living Wish] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310019 --game-index 36`
- **eldrazi_displacer_flicker** x1 -- T4 m1 `{no land + cast:Living Wish}`  
  +1 life -- by paying pay1[Mariposa Military Base#37:C Brushland#8:C+W Aether Hub#4:C+W] ; pay2[(float only)]; the engine ended board=[Mariposa Military Base#37(T), Brushland#8(T), Wild Growth#54@8, Aether Hub#4(T), Trace of Abundance#47@4, Trace of Abundance#50@8, Mariposa Military Base#200004(new), Emiel the Blessed#22(new)] hand=[Brushland] float=- life=15  
  board: board=[Mariposa Military Base#37, Brushland#8, Wild Growth#54@8, Aether Hub#4, Trace of Abundance#47@4, Trace of Abundance#50@8] hand=[Brushland, Emiel the Blessed, Living Wish] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310019 --game-index 36`
- **eldrazi_displacer_flicker** x1 -- T4 m1 `{no land + cast:Living Wish}`  
  +1 life -- by paying pay1[Brushland#8:C+U Mariposa Military Base#37:C] ; pay2[(float only)]; the engine ended board=[Mariposa Military Base#37(T), Brushland#8(T), Wild Growth#54@8, Aether Hub#4, Trace of Abundance#47@4, Trace of Abundance#50@8, Brushland#9(new), Dimensional Infiltrator#200007(new)] hand=[Emiel the Blessed] float=- life=15  
  board: board=[Mariposa Military Base#37, Brushland#8, Wild Growth#54@8, Aether Hub#4, Trace of Abundance#47@4, Trace of Abundance#50@8] hand=[Brushland, Emiel the Blessed, Living Wish] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310019 --game-index 36`
- **eldrazi_displacer_flicker** x1 -- T4 m1 `{no land + cast:Living Wish}`  
  +1 life; keeps Mariposa Military Base untapped -- by paying pay1[Brushland#8:C+G] ; pay2[Aether Hub#4:C+B]; the engine ended board=[Mariposa Military Base#37(T), Brushland#8(T), Wild Growth#54@8, Aether Hub#4(T), Trace of Abundance#47@4, Trace of Abundance#50@8, Brushland#9(new), Essence Depleter#200006(new)] hand=[Emiel the Blessed] float={*x1} life=15  
  board: board=[Mariposa Military Base#37, Brushland#8, Wild Growth#54@8, Aether Hub#4, Trace of Abundance#47@4, Trace of Abundance#50@8] hand=[Brushland, Emiel the Blessed, Living Wish] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310019 --game-index 36`
- **eldrazi_displacer_flicker** x1 -- T4 m1 `{no land + cast:Living Wish}`  
  +1 life; keeps Mariposa Military Base untapped -- by paying pay1[Brushland#8:C+G] ; pay2[Aether Hub#4:C+W]; the engine ended board=[Mariposa Military Base#37(T), Brushland#8(T), Wild Growth#54@8, Aether Hub#4(T), Trace of Abundance#47@4, Trace of Abundance#50@8, Brushland#9(new), Eldrazi Displacer#200003(new)] hand=[Emiel the Blessed] float={*x1} life=15  
  board: board=[Mariposa Military Base#37, Brushland#8, Wild Growth#54@8, Aether Hub#4, Trace of Abundance#47@4, Trace of Abundance#50@8] hand=[Brushland, Emiel the Blessed, Living Wish] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310019 --game-index 36`
- ... 1 more signatures in flags.jsonl

## DOMINATED-OTHER (1 flags, 1 signatures)

_another payment keeps a resource the engine's spends (energy, counters)._

- **eldrazi_displacer_flicker** x1 -- T3 m1 `{land=Aether Hub + cast:Trace of Abundance@8}`  
  +1 energy; keeps Aether Hub untapped -- by paying pay1[Brushland#8:W]; the engine ended board=[Mariposa Military Base#37, Brushland#8(T), Wild Growth#54@8, Aether Hub#4(T)(new), Trace of Abundance#47(new)@8] hand=[Brushland, Trace of Abundance, Emiel the Blessed] float={G} life=16  
  board: board=[Mariposa Military Base#37, Brushland#8, Wild Growth#54@8] hand=[Trace of Abundance, Aether Hub, Brushland, Trace of Abundance, Emiel the Blessed] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310019 --game-index 36`

## UNMODELED (6 flags, 6 signatures)

_the oracle cannot drive something this plan needs, so it gives no verdict._

- **eldrazi_displacer_flicker** x1 -- T4 m1 `{land=Brushland + comboroute:Combo Off(x999)}`  
  a combo-route macro (a loop with its own payment and tap-ahead machinery) -- not driven by the oracle  
  board: board=[Mariposa Military Base#37, Brushland#8, Wild Growth#54@8, Aether Hub#4, Trace of Abundance#47@4, Trace of Abundance#50@8] hand=[Brushland, Emiel the Blessed, Living Wish] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310019 --game-index 36`
- **eldrazi_displacer_flicker** x1 -- T4 m1 `{no land + comboroute:Combo Off(x999)}`  
  a combo-route macro (a loop with its own payment and tap-ahead machinery) -- not driven by the oracle  
  board: board=[Mariposa Military Base#37, Brushland#8, Wild Growth#54@8, Aether Hub#4, Trace of Abundance#47@4, Trace of Abundance#50@8] hand=[Brushland, Emiel the Blessed, Living Wish] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310019 --game-index 36`
- **eldrazi_displacer_flicker** x1 -- T4 m1 `{land=Brushland + cast:Emiel the Blessed + cast:Living Wish}`  
  a mana choice the oracle does not drive: (an engine tap-ahead before an untap effect)  
  board: board=[Mariposa Military Base#37, Brushland#8, Wild Growth#54@8, Aether Hub#4, Trace of Abundance#47@4, Trace of Abundance#50@8] hand=[Brushland, Emiel the Blessed, Living Wish] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310019 --game-index 36`
- **eldrazi_displacer_flicker** x1 -- T4 m1 `{no land + cast:Emiel the Blessed + cast:Living Wish}`  
  a mana choice the oracle does not drive: (an engine tap-ahead before an untap effect)  
  board: board=[Mariposa Military Base#37, Brushland#8, Wild Growth#54@8, Aether Hub#4, Trace of Abundance#47@4, Trace of Abundance#50@8] hand=[Brushland, Emiel the Blessed, Living Wish] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310019 --game-index 36`
- **eldrazi_displacer_flicker** x1 -- T4 m1 `{land=Brushland + cast:Living Wish}`  
  a mana choice the oracle does not drive: (an engine tap-ahead before an untap effect), (an untap effect's choice of lands)  
  board: board=[Mariposa Military Base#37, Brushland#8, Wild Growth#54@8, Aether Hub#4, Trace of Abundance#47@4, Trace of Abundance#50@8] hand=[Brushland, Emiel the Blessed, Living Wish] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310019 --game-index 36`
- **eldrazi_displacer_flicker** x1 -- T4 m1 `{no land + cast:Living Wish}`  
  a mana choice the oracle does not drive: (an engine tap-ahead before an untap effect), (an untap effect's choice of lands)  
  board: board=[Mariposa Military Base#37, Brushland#8, Wild Growth#54@8, Aether Hub#4, Trace of Abundance#47@4, Trace of Abundance#50@8] hand=[Brushland, Emiel the Blessed, Living Wish] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310019 --game-index 36`

## DOMINATED-LAND (11 flags, 4 signatures)

_another payment leaves a land untapped -- matters only if something could use it (Stage 3)._

- **eldrazi_displacer_flicker** x7 -- T4 m1 `{no land + cast:Emiel the Blessed}`  
  keeps Mariposa Military Base untapped -- by paying pay1[Brushland#8:C+W Aether Hub#4:C+W keep-floating {C}]; the engine ended board=[Mariposa Military Base#37(T), Brushland#8(T), Wild Growth#54@8, Aether Hub#4(T), Trace of Abundance#47@4, Trace of Abundance#50@8, Emiel the Blessed#22(new)] hand=[Brushland, Living Wish] float={G}{C} life=16  
  board: board=[Mariposa Military Base#37, Brushland#8, Wild Growth#54@8, Aether Hub#4, Trace of Abundance#47@4, Trace of Abundance#50@8] hand=[Brushland, Emiel the Blessed, Living Wish] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310019 --game-index 36`
- **eldrazi_displacer_flicker** x2 -- T4 m1 `{land=Brushland + cast:Emiel the Blessed}`  
  keeps Mariposa Military Base untapped -- by paying pay1[Brushland#8:C+W Aether Hub#4:C+W keep-floating {C}]; the engine ended board=[Mariposa Military Base#37(T), Brushland#8(T), Wild Growth#54@8, Aether Hub#4(T), Trace of Abundance#47@4, Trace of Abundance#50@8, Brushland#9(new), Emiel the Blessed#22(new)] hand=[Living Wish] float={G}{C} life=16  
  board: board=[Mariposa Military Base#37, Brushland#8, Wild Growth#54@8, Aether Hub#4, Trace of Abundance#47@4, Trace of Abundance#50@8] hand=[Brushland, Emiel the Blessed, Living Wish] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310019 --game-index 36`
- **eldrazi_displacer_flicker** x1 -- T3 m1 `{land=Aether Hub + cast:Trace of Abundance@4 + cast:Trace of Abundance@8}`  
  keeps Mariposa Military Base untapped -- by paying pay1[Brushland#8:W] ; pay2[Aether Hub#4:W+G]; the engine ended board=[Mariposa Military Base#37(T), Brushland#8(T), Wild Growth#54@8, Aether Hub#4(T)(new), Trace of Abundance#47(new)@4, Trace of Abundance#50(new)@8] hand=[Brushland, Emiel the Blessed] float={C} life=16  
  board: board=[Mariposa Military Base#37, Brushland#8, Wild Growth#54@8] hand=[Trace of Abundance, Aether Hub, Brushland, Trace of Abundance, Emiel the Blessed] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310019 --game-index 36`
- **eldrazi_displacer_flicker** x1 -- T3 m1 `{land=Brushland + cast:Trace of Abundance@9 + cast:Trace of Abundance@8}`  
  keeps Mariposa Military Base untapped -- by paying pay1[Brushland#8:W] ; pay2[Brushland#9:G+W]; the engine ended board=[Mariposa Military Base#37(T), Brushland#8(T), Wild Growth#54@8, Brushland#9(T)(new), Trace of Abundance#47(new)@9, Trace of Abundance#50(new)@8] hand=[Aether Hub, Emiel the Blessed] float={C} life=15  
  board: board=[Mariposa Military Base#37, Brushland#8, Wild Growth#54@8] hand=[Trace of Abundance, Aether Hub, Brushland, Trace of Abundance, Emiel the Blessed] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310019 --game-index 36`

