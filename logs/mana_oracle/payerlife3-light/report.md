# Mana oracle run `payerlife3-light`

1 decks x 40 games, seed 7310001, binary `../../../build/scratch/payer-life/mtg.new6`. Engine: `MTG_MANA_ORACLE=2`.

**MISS = 49, ORACLE-GAP = 0.** Play identity with the oracle off: not checked.

```
=== MANA ORACLE leftover fold: tables=137767 folded=64573 checked=0 mismatch=0 conflicts=0 spills=0 ===
=== MANA ORACLE pay-table memo: lookups=213026 hits=75259 kept=41906 budget_full=0 checked=0 mismatch=0 ===
=== MANA ORACLE: decisions=328 plans=2393 skipped=0 applies=814302 frontiers=465818 pruned=252821 options=749700 engine_drops=20 gate_rejects=6231(checked 6231, skipped 0) MISS=49 ORACLE-GAP=0 UNMODELED=3 CAPPED=0 ms=85424 ===
=== MANA ORACLE classes: APPLY-DROP-ORDER=3 PHANTOM=9 DOMINATED-CREATURE=14 DOMINATED-LIFE=32 DOMINATED-LAND=73 CONTINUATION-DIFFERS=29 UNMODELED=3 ===
=== MANA ORACLE enum-gap rejections: noop=7 hidden=0 host_blind=0 cont_land=0 provider=0 ===
=== MANA ORACLE hit-only cuts: 117790 unpayable-payment subtrees not built ===
=== MANA ORACLE order fold: 18 order variants are an earlier order's apply (trailing activations) ===
=== MANA ORACLE board memory: 0 searches capped by MTG_MANA_ORACLE_BOARD_MB, 252821 pruned frontier boards and 3643 hit-only outcome boards given back early ===
=== MANA ORACLE shared boards: 76158 outcome boards held for 344813 outcomes (268655 shared); 0 share checks ===
=== MANA ORACLE capped-plan escalation: 30 retried, 30 finished ===
=== MANA ORACLE unmodeled: 4620 x creature-untap burst on Wirewood Lodge ===
=== MANA ORACLE unmodeled: 2 x engine tapped a mana source outside any payment ===
=== MANA ORACLE unmodeled: 703 x gate-rejected loop / combo variant (not driven) ===
=== MANA ORACLE rollback census: lost=3 depth0=0 depth1=0 depth2=0 depth3+=0 inconsistent=0 capped=0 unfaithful=0 no-failed-payment=0 unmodeled=0 reorder=3 off-menu=0 need_in_plan=0 need_later=0 ===
```

## Per deck

| deck | decisions | plans | APPLY-DROP-ORDER | DOMINATED-CREATURE | DOMINATED-LIFE | UNMODELED | PHANTOM | CONTINUATION-DIFFERS | DOMINATED-LAND |
|---|---|---|---|---|---|---|---|---|---|
| selesnya_lifegain | 328 | 2393 | 3 | 14 | 32 | 3 | 9 | 29 | 73 |

## Rollback census

_Lost lines: APPLY-DROP split by DEPTH -- how many of the engine's mana decisions before the failing payment must be re-made (0 = the failing payment itself had a way; 1 = the payment before it, i.e. a one-step rollback); reorder = only another cast order pays (APPLY-DROP-ORDER); off-menu = a mana gate kept it off the menu (ENUM-GAP); need-later = a lost action the plan did not declare; unmodeled = every paying line rests on an engine mana choice the oracle does not drive (no depth)._

| deck | reorder |
|---|---|
| selesnya_lifegain | 3 |

## APPLY-DROP-ORDER (3 flags, 2 signatures)

_as APPLY-DROP, but the payable realisation needs a different cast order._

- **selesnya_lifegain** x2 -- T3 m1 `{no land + cast:Elvish Archdruid + cast:Priest of Titania + cast:Fyndhorn Elves + cast:Elvish Archdruid}`  
  engine dropped [cast Elvish Archdruid]; the order Elvish Archdruid > Fyndhorn Elves > Elvish Archdruid > Priest of Titania pays every action with pay1[Horizon Canopy#42:G Fyndhorn Elves#36:G Llanowar Elves#44:G] ; pay2[Horizon Canopy#43:G] ; pay3[Priest of Titania#52:G] ; pay4[(float only)]  
  board: board=[Horizon Canopy#42, Fyndhorn Elves#36, Horizon Canopy#43, Priest of Titania#52, Llanowar Elves#44] hand=[Elvish Archdruid, Priest of Titania, Fyndhorn Elves, Elvish Archdruid] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310038 --game-index 37`
- **selesnya_lifegain** x1 -- T3 m1 `{no land + cast:Heroes' Reunion + cast:Elvish Archdruid + cast:Llanowar Elves}`  
  engine dropped [cast Heroes' Reunion]; the order Heroes' Reunion > Llanowar Elves > Elvish Archdruid pays every action with pay1[Fyndhorn Elves#36:G Brushland#18:W] ; pay2[Razorverge Thicket#58:G] ; pay3[Elvish Archdruid#25:G]  
  board: board=[Razorverge Thicket#58, Fyndhorn Elves#36, Brushland#18, Elvish Archdruid#25] hand=[Branchloft Pathway, Heroes' Reunion, Elvish Archdruid, Genesis Wave, Llanowar Elves] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310009 --game-index 8`

## DOMINATED-CREATURE (14 flags, 9 signatures)

_the engine's payment taps a creature that could attack, where another payment keeps it untapped and loses nothing._

- **selesnya_lifegain** x3 -- T4 m1 `{land=Horizon Canopy + cast:Elvish Archdruid + cast:Heroes' Reunion}`  
  keeps Llanowar Elves untapped (attacker) -- by paying pay1[Llanowar Elves#44:G Elvish Mystic#26:G Brushland#17:C] ; pay2[Razorverge Thicket#56:W Elvish Archdruid#22:G] ; pay3[(float only)] ; pay4[Fyndhorn Elves#36:G]; the engine ended board=[Razorverge Thicket#56(T), Llanowar Elves#44(T), Llanowar Elves#45(T), Elvish Mystic#26(T), Brushland#17(T), Elvish Archdruid#22(T), Fyndhorn Elves#36(T), Elvish Archdruid#23(new), Ageless Entity#1(new)] hand=[] float=- life=27  
  board: board=[Razorverge Thicket#56, Llanowar Elves#44, Llanowar Elves#45, Elvish Mystic#26, Brushland#17, Elvish Archdruid#22, Fyndhorn Elves#36] hand=[Elvish Archdruid, Heroes' Reunion, Horizon Canopy] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310002 --game-index 1`
- **selesnya_lifegain** x2 -- T4 m1 `{land=Blighted Steppe + cast:Elvish Archdruid + act:Blighted Steppe(x1)}`  
  +1 life; keeps Fyndhorn Elves untapped (attacker); keeps Horizon Canopy untapped; keeps Llanowar Elves untapped (attacker) -- by paying pay1[Priest of Titania#52:G Horizon Canopy#42:W] ; pay2[(float only)]; the engine ended board=[Horizon Canopy#42(T), Fyndhorn Elves#36(T), Horizon Canopy#43(T), Priest of Titania#52(T), Llanowar Elves#44(T), Elvish Archdruid#22, Priest of Titania#53, Fyndhorn Elves#37, Elvish Archdruid#23(new)] hand=[] float={G}{G}{G}{G} life=27  
  board: board=[Horizon Canopy#42, Fyndhorn Elves#36, Horizon Canopy#43, Priest of Titania#52, Llanowar Elves#44, Elvish Archdruid#22, Priest of Titania#53, Fyndhorn Elves#37] hand=[Elvish Archdruid, Blighted Steppe] float=- life=15  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310038 --game-index 37`
- **selesnya_lifegain** x2 -- T5 m1 `{no land + cast:Ageless Entity + cast:Elvish Archdruid + act:Blighted Steppe(x1) + untapcreature:Wirewood Lodge}`  
  keeps Blighted Steppe untapped; keeps Llanowar Elves untapped (attacker) -- by paying pay1[Priest of Titania#52:G] ; pay2[Priest of Titania#55:G] ; pay3[Fyndhorn Elves#36:G Razorverge Thicket#57:W] ; pay4[(float only)]; the engine ended board=[Forest#34, Llanowar Elves#47(T), Wirewood Lodge#60(T), Priest of Titania#52, Fyndhorn Elves#36(T), Ageless Entity#1, Elvish Mystic#27, Priest of Titania#55(T), Blighted Steppe#5(T), Ageless Entity#2, Razorverge Thicket#57(T), Elvish Archdruid#22(new), Ageless Entity#4(new)] hand=[] float={G}{G} life=38  
  board: board=[Forest#34, Llanowar Elves#47, Wirewood Lodge#60, Priest of Titania#52, Fyndhorn Elves#36, Ageless Entity#1, Blighted Steppe#6, Elvish Mystic#27, Priest of Titania#55, Blighted Steppe#5, Ageless Entity#2, Razorverge Thicket#57] hand=[Ageless Entity, Elvish Archdruid] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310026 --game-index 25`
- **selesnya_lifegain** x2 -- T5 m1 `{no land + cast:Elvish Archdruid + act:Blighted Steppe(x1) + untapcreature:Wirewood Lodge}`  
  keeps Llanowar Elves untapped (attacker) -- by paying pay1[Priest of Titania#52:G] ; pay2[Fyndhorn Elves#36:G Blighted Steppe#5:C Razorverge Thicket#57:W] ; pay3[(float only)]; the engine ended board=[Forest#34, Llanowar Elves#47(T), Wirewood Lodge#60(T), Priest of Titania#52, Fyndhorn Elves#36(T), Ageless Entity#1, Elvish Mystic#27, Priest of Titania#55, Blighted Steppe#5(T), Ageless Entity#2, Razorverge Thicket#57(T), Elvish Archdruid#22(new)] hand=[Ageless Entity] float={G}{G} life=36  
  board: board=[Forest#34, Llanowar Elves#47, Wirewood Lodge#60, Priest of Titania#52, Fyndhorn Elves#36, Ageless Entity#1, Blighted Steppe#6, Elvish Mystic#27, Priest of Titania#55, Blighted Steppe#5, Ageless Entity#2, Razorverge Thicket#57] hand=[Ageless Entity, Elvish Archdruid] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310026 --game-index 25`
- **selesnya_lifegain** x1 -- T4 m1 `{land=Razorverge Thicket + cast:Feed the Clan + cast:Elvish Archdruid + cast:Elvish Archdruid}`  
  keeps Branchloft Pathway untapped; keeps Elvish Mystic untapped (attacker) -- by paying pay1[Elvish Archdruid#22:G] ; pay2[Priest of Titania#52:G Razorverge Thicket#56:W keep-floating {W}{G}] ; pay3[(float only)]; the engine ended board=[Branchloft Pathway#13(T), Elvish Mystic#26(T), Priest of Titania#52(T), Elvish Archdruid#22(T), Razorverge Thicket#56(T)(new), Elvish Archdruid#23(new), Elvish Archdruid#24(new)] hand=[Ageless Entity, Blossoming Bogbeast, Ageless Entity] float={G}{G}{G}{G} life=30  
  board: board=[Branchloft Pathway#13, Elvish Mystic#26, Priest of Titania#52, Elvish Archdruid#22] hand=[Feed the Clan, Ageless Entity, Elvish Archdruid, Blossoming Bogbeast, Elvish Archdruid, Ageless Entity, Razorverge Thicket] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310007 --game-index 6`
- **selesnya_lifegain** x1 -- T4 m1 `{land=Blighted Steppe + cast:Feed the Clan + cast:Priest of Titania + act:Blighted Steppe(x1)}`  
  keeps Fyndhorn Elves untapped (attacker) -- by paying pay1[Branchloft Pathway#13:G Llanowar Elves#44:G] ; pay2[Brushland#17:W Elvish Archdruid#22:G Blighted Steppe#6:C keep-floating {W}{G}{G}{C}] ; pay3[(float only)]; the engine ended board=[Brushland#17(T), Fyndhorn Elves#36(T), Elvish Archdruid#22(T), Branchloft Pathway#13(T), Llanowar Elves#44(T), Ageless Entity#1, Blighted Steppe#6(T)(new), Priest of Titania#52(new)] hand=[Blossoming Bogbeast] float=- life=37  
  board: board=[Brushland#17, Fyndhorn Elves#36, Blighted Steppe#5, Elvish Archdruid#22, Branchloft Pathway#13, Llanowar Elves#44, Ageless Entity#1] hand=[Feed the Clan, Blighted Steppe, Blossoming Bogbeast, Priest of Titania] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310031 --game-index 30`
- **selesnya_lifegain** x1 -- T4 m1 `{land=Blighted Steppe + cast:Feed the Clan + cast:Priest of Titania + act:Blighted Steppe(x1)}`  
  keeps Fyndhorn Elves untapped (attacker) -- by paying pay1[Blighted Steppe#5:C Branchloft Pathway#13:G] ; pay2[Elvish Archdruid#22:G Brushland#17:W] ; pay3[Llanowar Elves#44:G]; the engine ended board=[Brushland#17(T), Fyndhorn Elves#36(T), Blighted Steppe#5(T), Elvish Archdruid#22(T), Branchloft Pathway#13(T), Llanowar Elves#44(T), Ageless Entity#1, Priest of Titania#52(new)] hand=[Blossoming Bogbeast] float=- life=37  
  board: board=[Brushland#17, Fyndhorn Elves#36, Blighted Steppe#5, Elvish Archdruid#22, Branchloft Pathway#13, Llanowar Elves#44, Ageless Entity#1] hand=[Feed the Clan, Blighted Steppe, Blossoming Bogbeast, Priest of Titania] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310031 --game-index 30`
- **selesnya_lifegain** x1 -- T6 m1 `{land=Branchloft Pathway + cast:Heroes' Reunion + cast:Priest of Titania + act:Blighted Steppe(x1)}`  
  keeps Llanowar Elves untapped (attacker) -- by paying pay1[Fyndhorn Elves#36:G Branchloft Pathway#14:G] ; pay2[Razorverge Thicket#56:W Elvish Archdruid#22:G] ; pay3[Boulderloft Pathway#13:W]; the engine ended board=[Razorverge Thicket#56(T), Llanowar Elves#44(T), Elvish Archdruid#22(T), Boulderloft Pathway#13(T), Fyndhorn Elves#36(T), Nykthos Paragon#48, Branchloft Pathway#14(T)(new), Priest of Titania#52(new)] hand=[Ageless Entity, Ageless Entity] float=- life=37  
  board: board=[Blighted Steppe#5, Razorverge Thicket#56, Llanowar Elves#44, Elvish Archdruid#22, Boulderloft Pathway#13, Fyndhorn Elves#36, Nykthos Paragon#48] hand=[Ageless Entity, Heroes' Reunion, Ageless Entity, Priest of Titania, Branchloft Pathway] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310011 --game-index 10`
- **selesnya_lifegain** x1 -- T6 m1 `{land=Branchloft Pathway + cast:Heroes' Reunion + cast:Priest of Titania + act:Blighted Steppe(x1)}`  
  keeps Llanowar Elves untapped (attacker) -- by paying pay1[Fyndhorn Elves#36:G Boulderloft Pathway#14:W] ; pay2[Razorverge Thicket#56:W Elvish Archdruid#22:G] ; pay3[Boulderloft Pathway#13:W]; the engine ended board=[Razorverge Thicket#56(T), Llanowar Elves#44(T), Elvish Archdruid#22(T), Boulderloft Pathway#13(T), Fyndhorn Elves#36(T), Nykthos Paragon#48, Boulderloft Pathway#14(T)(new), Priest of Titania#52(new)] hand=[Ageless Entity, Ageless Entity] float=- life=37  
  board: board=[Blighted Steppe#5, Razorverge Thicket#56, Llanowar Elves#44, Elvish Archdruid#22, Boulderloft Pathway#13, Fyndhorn Elves#36, Nykthos Paragon#48] hand=[Ageless Entity, Heroes' Reunion, Ageless Entity, Priest of Titania, Branchloft Pathway] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310011 --game-index 10`

## DOMINATED-LIFE (32 flags, 15 signatures)

_another payment of the same plan costs less life (painlands, Ancient Tomb)._

- **selesnya_lifegain** x8 -- T3 m1 `{land=Horizon Canopy + cast:Ageless Entity + cast:Elvish Mystic}`  
  +1 life; keeps Horizon Canopy untapped -- by paying pay1[Horizon Canopy#43:G Brushland#17:C] ; pay2[Priest of Titania#52:G]; the engine ended board=[Horizon Canopy#42(T), Elvish Mystic#26, Brushland#17(T), Llanowar Elves#44, Priest of Titania#52(T), Horizon Canopy#43(T)(new), Ageless Entity#1(new), Elvish Mystic#27(new)] hand=[Genesis Wave, Craterhoof Behemoth] float=- life=16  
  board: board=[Horizon Canopy#42, Elvish Mystic#26, Brushland#17, Llanowar Elves#44, Priest of Titania#52] hand=[Genesis Wave, Ageless Entity, Craterhoof Behemoth, Elvish Mystic, Horizon Canopy] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310029 --game-index 28`
- **selesnya_lifegain** x8 -- T3 m1 `{land=Horizon Canopy + cast:Ageless Entity}`  
  +1 life; keeps Horizon Canopy untapped -- by paying pay1[Horizon Canopy#42:G Brushland#17:C Priest of Titania#52:G]; the engine ended board=[Horizon Canopy#42(T), Elvish Mystic#26, Brushland#17(T), Llanowar Elves#44, Priest of Titania#52(T), Horizon Canopy#43(T)(new), Ageless Entity#1(new)] hand=[Genesis Wave, Craterhoof Behemoth, Elvish Mystic] float={G} life=16  
  board: board=[Horizon Canopy#42, Elvish Mystic#26, Brushland#17, Llanowar Elves#44, Priest of Titania#52] hand=[Genesis Wave, Ageless Entity, Craterhoof Behemoth, Elvish Mystic, Horizon Canopy] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310029 --game-index 28`
- **selesnya_lifegain** x2 -- T4 m1 `{no land + cast:Feed the Clan + cast:Elvish Archdruid}`  
  +1 life -- by paying pay1[Brushland#17:C Blighted Steppe#5:C Priest of Titania#53:G Llanowar Elves#46:G] ; pay2[(float only)]; the engine ended board=[Brushland#17(T), Blighted Steppe#5(T), Priest of Titania#53(T), Llanowar Elves#46(T), Elvish Archdruid#25(new)] hand=[Blossoming Bogbeast, Nykthos Paragon] float={G} life=27  
  board: board=[Brushland#17, Blighted Steppe#5, Priest of Titania#53, Llanowar Elves#46] hand=[Blossoming Bogbeast, Nykthos Paragon, Feed the Clan, Elvish Archdruid] float=- life=23  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310035 --game-index 34`
- **selesnya_lifegain** x2 -- T3 m1 `{no land + cast:Elvish Archdruid + cast:Fyndhorn Elves + cast:Elvish Archdruid}`  
  +1 life; keeps Horizon Canopy untapped -- by paying pay1[Horizon Canopy#42:G Fyndhorn Elves#36:G Llanowar Elves#44:G] ; pay2[Priest of Titania#52:G] ; pay3[(float only)]; the engine ended board=[Horizon Canopy#42(T), Fyndhorn Elves#36(T), Horizon Canopy#43(T), Priest of Titania#52(T), Llanowar Elves#44(T), Elvish Archdruid#22(new), Fyndhorn Elves#37(new), Elvish Archdruid#23(new)] hand=[Priest of Titania] float={G}{G} life=15  
  board: board=[Horizon Canopy#42, Fyndhorn Elves#36, Horizon Canopy#43, Priest of Titania#52, Llanowar Elves#44] hand=[Elvish Archdruid, Priest of Titania, Fyndhorn Elves, Elvish Archdruid] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310038 --game-index 37`
- **selesnya_lifegain** x2 -- T4 m1 `{land=Blighted Steppe + cast:Elvish Mystic + act:Blighted Steppe(x1)}`  
  +1 life -- by paying pay1[Brushland#19:W Brushland#17:C Priest of Titania#52:G Blighted Steppe#5:C] ; pay2[(float only)]; the engine ended board=[Brushland#19(T), Llanowar Elves#45, Brushland#17(T), Priest of Titania#52(T), Ageless Entity#2, Blighted Steppe#5(T)(new), Elvish Mystic#28(new)] hand=[Feed the Clan, Branchloft Pathway] float={G} life=24  
  board: board=[Brushland#19, Llanowar Elves#45, Brushland#17, Priest of Titania#52, Blighted Steppe#8, Ageless Entity#2] hand=[Blighted Steppe, Feed the Clan, Branchloft Pathway, Elvish Mystic] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310017 --game-index 16`
- **selesnya_lifegain** x1 -- T3 m1 `{land=Razorverge Thicket + cast:Nykthos Paragon + cast:Llanowar Elves}`  
  +1 life -- by paying pay1[Brushland#17:W Fyndhorn Elves#36:G Brushland#18:C Razorverge Thicket#56:W] ; pay2[Elvish Archdruid#22:G]; the engine ended board=[Brushland#17(T), Fyndhorn Elves#36(T), Brushland#18(T), Elvish Archdruid#22(T), Razorverge Thicket#56(T)(new), Llanowar Elves#44(new), Nykthos Paragon#48(new)] hand=[Feed the Clan, Forest, Nykthos Paragon] float=- life=16  
  board: board=[Brushland#17, Fyndhorn Elves#36, Brushland#18, Elvish Archdruid#22] hand=[Feed the Clan, Forest, Nykthos Paragon, Nykthos Paragon, Llanowar Elves, Razorverge Thicket] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310001 --game-index 0`
- **selesnya_lifegain** x1 -- T3 m1 `{land=Branchloft Pathway + cast:Heroes' Reunion + cast:Elvish Archdruid + cast:Llanowar Elves}`  
  +1 life -- by paying pay1[Fyndhorn Elves#36:G Brushland#18:C Branchloft Pathway#14:G] ; pay2[Elvish Archdruid#25:G Razorverge Thicket#58:W] ; pay3[(float only)]; the engine ended board=[Razorverge Thicket#58(T), Fyndhorn Elves#36(T), Brushland#18(T), Elvish Archdruid#25(T), Branchloft Pathway#14(T)(new), Elvish Archdruid#24(new), Llanowar Elves#46(new)] hand=[Genesis Wave] float=- life=26  
  board: board=[Razorverge Thicket#58, Fyndhorn Elves#36, Brushland#18, Elvish Archdruid#25] hand=[Branchloft Pathway, Heroes' Reunion, Elvish Archdruid, Genesis Wave, Llanowar Elves] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310009 --game-index 8`
- **selesnya_lifegain** x1 -- T3 m1 `{land=Branchloft Pathway + cast:Heroes' Reunion + cast:Elvish Archdruid + cast:Llanowar Elves}`  
  +1 life -- by paying pay1[Razorverge Thicket#58:G Fyndhorn Elves#36:G Brushland#18:C] ; pay2[Elvish Archdruid#25:G Boulderloft Pathway#14:W] ; pay3[(float only)]; the engine ended board=[Razorverge Thicket#58(T), Fyndhorn Elves#36(T), Brushland#18(T), Elvish Archdruid#25(T), Boulderloft Pathway#14(T)(new), Elvish Archdruid#24(new), Llanowar Elves#46(new)] hand=[Genesis Wave] float=- life=26  
  board: board=[Razorverge Thicket#58, Fyndhorn Elves#36, Brushland#18, Elvish Archdruid#25] hand=[Branchloft Pathway, Heroes' Reunion, Elvish Archdruid, Genesis Wave, Llanowar Elves] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310009 --game-index 8`
- **selesnya_lifegain** x1 -- T3 m1 `{no land + cast:Heroes' Reunion + cast:Elvish Archdruid}`  
  +1 life -- by paying pay1[Fyndhorn Elves#36:G Brushland#18:C Elvish Archdruid#25:G Razorverge Thicket#58:W] ; pay2[(float only)]; the engine ended board=[Razorverge Thicket#58(T), Fyndhorn Elves#36(T), Brushland#18(T), Elvish Archdruid#25(T), Elvish Archdruid#24(new)] hand=[Branchloft Pathway, Genesis Wave, Llanowar Elves] float=- life=26  
  board: board=[Razorverge Thicket#58, Fyndhorn Elves#36, Brushland#18, Elvish Archdruid#25] hand=[Branchloft Pathway, Heroes' Reunion, Elvish Archdruid, Genesis Wave, Llanowar Elves] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310009 --game-index 8`
- **selesnya_lifegain** x1 -- T4 m1 `{land=Branchloft Pathway + cast:Feed the Clan + cast:Elvish Mystic + act:Blighted Steppe(x1)}`  
  +1 life -- by paying pay1[Llanowar Elves#45:G] ; pay2[Brushland#19:C Brushland#17:C Priest of Titania#52:G Boulderloft Pathway#14:W keep-floating {W}{G}{C}{C}] ; pay3[(float only)]; the engine ended board=[Brushland#19(T), Llanowar Elves#45(T), Brushland#17(T), Priest of Titania#52(T), Ageless Entity#2, Boulderloft Pathway#14(T)(new), Elvish Mystic#28(new)] hand=[Blighted Steppe] float=- life=35  
  board: board=[Brushland#19, Llanowar Elves#45, Brushland#17, Priest of Titania#52, Blighted Steppe#8, Ageless Entity#2] hand=[Blighted Steppe, Feed the Clan, Branchloft Pathway, Elvish Mystic] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310017 --game-index 16`
- **selesnya_lifegain** x1 -- T3 m1 `{land=Branchloft Pathway + cast:Priest of Titania + cast:Feed the Clan + cast:Fyndhorn Elves}`  
  +1 life; keeps Horizon Canopy untapped -- by paying pay1[Branchloft Pathway#13:G Branchloft Pathway#14:G] ; pay2[Elvish Archdruid#22:G] ; pay3[(float only)]; the engine ended board=[Horizon Canopy#42(T), Elvish Mystic#26, Branchloft Pathway#13(T), Elvish Archdruid#22(T), Branchloft Pathway#14(T)(new), Priest of Titania#52(new), Fyndhorn Elves#36(new)] hand=[Ageless Entity] float=- life=22  
  board: board=[Horizon Canopy#42, Elvish Mystic#26, Branchloft Pathway#13, Elvish Archdruid#22] hand=[Priest of Titania, Feed the Clan, Branchloft Pathway, Fyndhorn Elves, Ageless Entity] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310010 --game-index 9`
- **selesnya_lifegain** x1 -- T3 m1 `{land=Branchloft Pathway + cast:Priest of Titania + cast:Feed the Clan + cast:Fyndhorn Elves}`  
  +1 life; keeps Horizon Canopy untapped -- by paying pay1[Branchloft Pathway#13:G Boulderloft Pathway#14:W] ; pay2[Elvish Archdruid#22:G] ; pay3[(float only)]; the engine ended board=[Horizon Canopy#42(T), Elvish Mystic#26, Branchloft Pathway#13(T), Elvish Archdruid#22(T), Boulderloft Pathway#14(T)(new), Priest of Titania#52(new), Fyndhorn Elves#36(new)] hand=[Ageless Entity] float=- life=22  
  board: board=[Horizon Canopy#42, Elvish Mystic#26, Branchloft Pathway#13, Elvish Archdruid#22] hand=[Priest of Titania, Feed the Clan, Branchloft Pathway, Fyndhorn Elves, Ageless Entity] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310010 --game-index 9`
- ... 3 more signatures in flags.jsonl

## UNMODELED (3 flags, 2 signatures)

_the oracle cannot drive something this plan needs, so it gives no verdict._

- **selesnya_lifegain** x2 -- T4 m1 `{land=Blighted Steppe + cast:Genesis Wave(x6)}`  
  a mana choice the oracle does not drive: Wirewood Lodge  
  board: board=[Forest#34, Llanowar Elves#47, Wirewood Lodge#60, Priest of Titania#52, Fyndhorn Elves#36, Ageless Entity#1] hand=[Genesis Wave, Ageless Entity, Blighted Steppe] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310026 --game-index 25`
- **selesnya_lifegain** x1 -- T5 m1 `{no land + cast:Ageless Entity + cast:Elvish Archdruid}`  
  the engine reached a board the oracle cannot (creature-untap burst on Wirewood Lodge)  
  board: board=[Forest#34, Llanowar Elves#47, Wirewood Lodge#60, Priest of Titania#52, Fyndhorn Elves#36, Ageless Entity#1, Blighted Steppe#6, Elvish Mystic#27, Priest of Titania#55, Blighted Steppe#5, Ageless Entity#2, Razorverge Thicket#57] hand=[Ageless Entity, Elvish Archdruid] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310026 --game-index 25`

## PHANTOM (9 flags, 8 signatures)

_the menu offers a plan no order or payment realises (search noise, not a miss)._

- **selesnya_lifegain** x2 -- T5 m1 `{land=Branchloft Pathway + cast:Fyndhorn Elves + cast:Priest of Titania + act:Blighted Steppe(x1)}`  
  engine dropped [cast Blighted Steppe (activation)]; no order or payment realises it  
  board: board=[Blighted Steppe#5, Razorverge Thicket#56, Llanowar Elves#44, Elvish Archdruid#22] hand=[Ageless Entity, Heroes' Reunion, Nykthos Paragon, Ageless Entity, Fyndhorn Elves, Priest of Titania, Branchloft Pathway] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310011 --game-index 10`
- **selesnya_lifegain** x1 -- T3 m1 `{no land + cast:Elvish Archdruid + cast:Feed the Clan}`  
  engine dropped [cast Feed the Clan]; no order or payment realises it  
  board: board=[Branchloft Pathway#13, Elvish Mystic#26, Priest of Titania#52] hand=[Elvish Archdruid, Feed the Clan, Ageless Entity, Elvish Archdruid, Blossoming Bogbeast, Elvish Archdruid, Ageless Entity] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310007 --game-index 6`
- **selesnya_lifegain** x1 -- T4 m1 `{land=Razorverge Thicket + cast:Feed the Clan + cast:Ageless Entity + cast:Elvish Archdruid + cast:Elvish Archdruid}`  
  engine dropped [cast Feed the Clan]; no order or payment realises it  
  board: board=[Branchloft Pathway#13, Elvish Mystic#26, Priest of Titania#52, Elvish Archdruid#22] hand=[Feed the Clan, Ageless Entity, Elvish Archdruid, Blossoming Bogbeast, Elvish Archdruid, Ageless Entity, Razorverge Thicket] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310007 --game-index 6`
- **selesnya_lifegain** x1 -- T4 m1 `{no land + cast:Ageless Entity + cast:Elvish Archdruid + cast:Elvish Archdruid}`  
  engine dropped [cast Ageless Entity]; no order or payment realises it  
  board: board=[Branchloft Pathway#13, Elvish Mystic#26, Priest of Titania#52, Elvish Archdruid#22] hand=[Feed the Clan, Ageless Entity, Elvish Archdruid, Blossoming Bogbeast, Elvish Archdruid, Ageless Entity, Razorverge Thicket] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310007 --game-index 6`
- **selesnya_lifegain** x1 -- T4 m1 `{land=Razorverge Thicket + cast:Feed the Clan + cast:Elvish Archdruid + cast:Blossoming Bogbeast + cast:Elvish Archdruid}`  
  engine dropped [cast Feed the Clan]; no order or payment realises it  
  board: board=[Branchloft Pathway#13, Elvish Mystic#26, Priest of Titania#52, Elvish Archdruid#22] hand=[Feed the Clan, Ageless Entity, Elvish Archdruid, Blossoming Bogbeast, Elvish Archdruid, Ageless Entity, Razorverge Thicket] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310007 --game-index 6`
- **selesnya_lifegain** x1 -- T4 m1 `{no land + cast:Elvish Archdruid + cast:Blossoming Bogbeast + cast:Elvish Archdruid}`  
  engine dropped [cast Blossoming Bogbeast]; no order or payment realises it  
  board: board=[Branchloft Pathway#13, Elvish Mystic#26, Priest of Titania#52, Elvish Archdruid#22] hand=[Feed the Clan, Ageless Entity, Elvish Archdruid, Blossoming Bogbeast, Elvish Archdruid, Ageless Entity, Razorverge Thicket] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310007 --game-index 6`
- **selesnya_lifegain** x1 -- T4 m1 `{no land + cast:Feed the Clan + cast:Ageless Entity + cast:Elvish Archdruid}`  
  engine dropped [cast Feed the Clan]; no order or payment realises it  
  board: board=[Branchloft Pathway#13, Elvish Mystic#26, Priest of Titania#52, Elvish Archdruid#22] hand=[Feed the Clan, Ageless Entity, Elvish Archdruid, Blossoming Bogbeast, Elvish Archdruid, Ageless Entity, Razorverge Thicket] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310007 --game-index 6`
- **selesnya_lifegain** x1 -- T4 m1 `{no land + cast:Feed the Clan + cast:Elvish Archdruid + cast:Blossoming Bogbeast}`  
  engine dropped [cast Feed the Clan]; no order or payment realises it  
  board: board=[Branchloft Pathway#13, Elvish Mystic#26, Priest of Titania#52, Elvish Archdruid#22] hand=[Feed the Clan, Ageless Entity, Elvish Archdruid, Blossoming Bogbeast, Elvish Archdruid, Ageless Entity, Razorverge Thicket] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310007 --game-index 6`

## CONTINUATION-DIFFERS (29 flags, 6 signatures)

_the engine dropped a continuation cast; the oracle's payable lines continued differently._

- **selesnya_lifegain** x17 -- T3 m1 `{no land + cast:Genesis Wave(x5)}`  
  every oracle realisation continued with different cards (the engine's continuation solver saw a different board)  
  board: board=[Forest#34, Llanowar Elves#47, Wirewood Lodge#60, Priest of Titania#52, Fyndhorn Elves#36] hand=[Genesis Wave, Ageless Entity, Ageless Entity] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310026 --game-index 25`
- **selesnya_lifegain** x5 -- T4 m1 `{land=Blighted Steppe + cast:Genesis Wave(x6)}`  
  every oracle realisation continued with different cards (the engine's continuation solver saw a different board)  
  board: board=[Forest#34, Llanowar Elves#47, Wirewood Lodge#60, Priest of Titania#52, Fyndhorn Elves#36, Ageless Entity#1] hand=[Genesis Wave, Ageless Entity, Blighted Steppe] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310026 --game-index 25`
- **selesnya_lifegain** x3 -- T3 m1 `{no land + cast:Genesis Wave(x2) + cast:Llanowar Elves}`  
  every oracle realisation continued with different cards (the engine's continuation solver saw a different board)  
  board: board=[Razorverge Thicket#58, Fyndhorn Elves#36, Brushland#18, Elvish Archdruid#25] hand=[Branchloft Pathway, Heroes' Reunion, Elvish Archdruid, Genesis Wave, Llanowar Elves] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310009 --game-index 8`
- **selesnya_lifegain** x2 -- T4 m1 `{land=Blighted Steppe + cast:Feed the Clan + cast:Elvish Mystic + act:Blighted Steppe(x1)}`  
  engine dropped [cast Blighted Steppe (activation)]; the oracle's full realisations continued with different cards  
  board: board=[Brushland#19, Llanowar Elves#45, Brushland#17, Priest of Titania#52, Blighted Steppe#8, Ageless Entity#2] hand=[Blighted Steppe, Feed the Clan, Branchloft Pathway, Elvish Mystic] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310017 --game-index 16`
- **selesnya_lifegain** x1 -- T4 m1 `{no land + cast:Feed the Clan + cast:Priest of Titania + act:Blighted Steppe(x1)}`  
  engine dropped [cast Blighted Steppe (activation)]; the oracle's full realisations continued with different cards  
  board: board=[Brushland#17, Fyndhorn Elves#36, Blighted Steppe#5, Elvish Archdruid#22, Branchloft Pathway#13, Llanowar Elves#44, Ageless Entity#1] hand=[Feed the Clan, Blighted Steppe, Blossoming Bogbeast, Priest of Titania] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310031 --game-index 30`
- **selesnya_lifegain** x1 -- T6 m1 `{no land + cast:Heroes' Reunion + cast:Priest of Titania + act:Blighted Steppe(x1)}`  
  engine dropped [cast Blighted Steppe (activation)]; the oracle's full realisations continued with different cards  
  board: board=[Blighted Steppe#5, Razorverge Thicket#56, Llanowar Elves#44, Elvish Archdruid#22, Boulderloft Pathway#13, Fyndhorn Elves#36, Nykthos Paragon#48] hand=[Ageless Entity, Heroes' Reunion, Ageless Entity, Priest of Titania, Branchloft Pathway] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310011 --game-index 10`

## DOMINATED-LAND (73 flags, 54 signatures)

_another payment leaves a land untapped -- matters only if something could use it (Stage 3)._

- **selesnya_lifegain** x7 -- T3 m1 `{land=Horizon Canopy + cast:Blossoming Bogbeast}`  
  keeps Brushland untapped -- by paying pay1[Brushland#17:C Priest of Titania#52:G Horizon Canopy#42:G]; the engine ended board=[Brushland#17(T), Fyndhorn Elves#36, Brushland#18(T), Priest of Titania#52(T), Llanowar Elves#44, Horizon Canopy#42(T)(new), Blossoming Bogbeast#9(new)] hand=[Craterhoof Behemoth, Branchloft Pathway] float={G} life=17  
  board: board=[Brushland#17, Fyndhorn Elves#36, Brushland#18, Priest of Titania#52, Llanowar Elves#44] hand=[Blossoming Bogbeast, Craterhoof Behemoth, Branchloft Pathway, Horizon Canopy] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310014 --game-index 13`
- **selesnya_lifegain** x4 -- T3 m1 `{land=Blighted Steppe + act:Blighted Steppe(x1)}`  
  keeps Horizon Canopy untapped -- by paying pay1[Brushland#17:W Priest of Titania#52:G]; the engine ended board=[Horizon Canopy#42(T), Llanowar Elves#44, Brushland#17(T), Priest of Titania#52(T), Fyndhorn Elves#36] hand=[Branchloft Pathway, Feed the Clan, Branchloft Pathway, Blighted Steppe] float={G} life=23  
  board: board=[Horizon Canopy#42, Llanowar Elves#44, Brushland#17, Priest of Titania#52, Fyndhorn Elves#36] hand=[Branchloft Pathway, Feed the Clan, Branchloft Pathway, Blighted Steppe, Blighted Steppe] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310037 --game-index 36`
- **selesnya_lifegain** x2 -- T6 m1 `{no land + cast:Fyndhorn Elves + act:Blighted Steppe(x1)}`  
  keeps Blighted Steppe untapped -- by paying pay1[Fyndhorn Elves#37:G Razorverge Thicket#57:W] ; pay2[Priest of Titania#54:G]; the engine ended board=[Fyndhorn Elves#37(T), Razorverge Thicket#57(T), Priest of Titania#54(T), Blighted Steppe#6(T), Blossoming Bogbeast#10, Fyndhorn Elves#36(new)] hand=[Ageless Entity] float={G} life=32  
  board: board=[Fyndhorn Elves#37, Blighted Steppe#8, Razorverge Thicket#57, Priest of Titania#54, Blighted Steppe#6, Blossoming Bogbeast#10] hand=[Ageless Entity, Fyndhorn Elves] float=- life=24  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310015 --game-index 14`
- **selesnya_lifegain** x2 -- T4 m1 `{land=Blighted Steppe + act:Blighted Steppe(x1)}`  
  keeps Brushland untapped -- by paying pay1[Razorverge Thicket#57:W Priest of Titania#52:G Blighted Steppe#8:C]; the engine ended board=[Razorverge Thicket#57(T), Brushland#18(T), Priest of Titania#52(T), Elvish Archdruid#22, Blighted Steppe#8(T)(new)] hand=[Blossoming Bogbeast, Branchloft Pathway] float={G} life=28  
  board: board=[Razorverge Thicket#57, Brushland#18, Priest of Titania#52, Blighted Steppe#6, Elvish Archdruid#22] hand=[Blossoming Bogbeast, Blighted Steppe, Branchloft Pathway] float=- life=24  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310040 --game-index 39`
- **selesnya_lifegain** x2 -- T5 m1 `{no land + cast:Heroes' Reunion + act:Blighted Steppe(x1)}`  
  keeps Blighted Steppe untapped -- by paying pay1[Razorverge Thicket#57:W Brushland#18:W Elvish Archdruid#22:G Priest of Titania#52:G] ; pay2[(float only)]; the engine ended board=[Razorverge Thicket#57(T), Brushland#18(T), Priest of Titania#52(T), Elvish Archdruid#22(T), Blighted Steppe#8(T), Blossoming Bogbeast#11] hand=[Branchloft Pathway] float={G} life=36  
  board: board=[Razorverge Thicket#57, Brushland#18, Priest of Titania#52, Blighted Steppe#6, Elvish Archdruid#22, Blighted Steppe#8, Blossoming Bogbeast#11] hand=[Branchloft Pathway, Heroes' Reunion] float=- life=24  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310040 --game-index 39`
- **selesnya_lifegain** x2 -- T3 m1 `{land=Blighted Steppe + cast:Llanowar Elves + act:Blighted Steppe(x1)}`  
  keeps Blighted Steppe untapped -- by paying pay1[Fyndhorn Elves#36:G Brushland#17:W] ; pay2[Elvish Archdruid#22:G]; the engine ended board=[Brushland#17(T), Fyndhorn Elves#36(T), Elvish Archdruid#22(T), Blighted Steppe#6(T)(new), Llanowar Elves#44(new)] hand=[Ageless Entity, Feed the Clan, Branchloft Pathway, Blossoming Bogbeast] float={G} life=23  
  board: board=[Brushland#17, Fyndhorn Elves#36, Blighted Steppe#5, Elvish Archdruid#22] hand=[Ageless Entity, Feed the Clan, Branchloft Pathway, Llanowar Elves, Blighted Steppe, Blossoming Bogbeast] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310031 --game-index 30`
- **selesnya_lifegain** x2 -- T5 m1 `{no land + act:Blighted Steppe(x1)}`  
  keeps Brushland untapped -- by paying pay1[Razorverge Thicket#57:W Priest of Titania#52:G Blighted Steppe#8:C]; the engine ended board=[Razorverge Thicket#57(T), Brushland#18(T), Priest of Titania#52(T), Elvish Archdruid#22, Blighted Steppe#8(T), Blossoming Bogbeast#11] hand=[Branchloft Pathway, Heroes' Reunion] float={G} life=30  
  board: board=[Razorverge Thicket#57, Brushland#18, Priest of Titania#52, Blighted Steppe#6, Elvish Archdruid#22, Blighted Steppe#8, Blossoming Bogbeast#11] hand=[Branchloft Pathway, Heroes' Reunion] float=- life=24  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310040 --game-index 39`
- **selesnya_lifegain** x2 -- T4 m1 `{land=Blighted Steppe + act:Blighted Steppe(x1)}`  
  keeps Brushland untapped -- by paying pay1[Brushland#19:W Priest of Titania#52:G Blighted Steppe#5:C]; the engine ended board=[Brushland#19(T), Llanowar Elves#45, Brushland#17(T), Priest of Titania#52(T), Ageless Entity#2, Blighted Steppe#5(T)(new)] hand=[Feed the Clan, Branchloft Pathway, Elvish Mystic] float={G} life=23  
  board: board=[Brushland#19, Llanowar Elves#45, Brushland#17, Priest of Titania#52, Blighted Steppe#8, Ageless Entity#2] hand=[Blighted Steppe, Feed the Clan, Branchloft Pathway, Elvish Mystic] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310017 --game-index 16`
- **selesnya_lifegain** x2 -- T4 m1 `{land=Blighted Steppe + act:Blighted Steppe(x1)}`  
  keeps Blighted Steppe untapped -- by paying pay1[Brushland#17:W Elvish Archdruid#22:G]; the engine ended board=[Brushland#17(T), Fyndhorn Elves#36, Elvish Archdruid#22(T), Branchloft Pathway#13, Llanowar Elves#44, Ageless Entity#1, Blighted Steppe#6(T)(new)] hand=[Feed the Clan, Blossoming Bogbeast, Priest of Titania] float={G} life=25  
  board: board=[Brushland#17, Fyndhorn Elves#36, Blighted Steppe#5, Elvish Archdruid#22, Branchloft Pathway#13, Llanowar Elves#44, Ageless Entity#1] hand=[Feed the Clan, Blighted Steppe, Blossoming Bogbeast, Priest of Titania] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310031 --game-index 30`
- **selesnya_lifegain** x2 -- T4 m1 `{no land + cast:Nykthos Paragon}`  
  keeps Horizon Canopy untapped -- by paying pay1[Horizon Canopy#42:W Brushland#17:W Priest of Titania#52:G]; the engine ended board=[Horizon Canopy#42(T), Elvish Mystic#26, Brushland#17(T), Llanowar Elves#44, Priest of Titania#52(T), Horizon Canopy#43(T), Ageless Entity#1, Elvish Mystic#27, Nykthos Paragon#48(new)] hand=[Genesis Wave, Craterhoof Behemoth] float={G} life=14  
  board: board=[Horizon Canopy#42, Elvish Mystic#26, Brushland#17, Llanowar Elves#44, Priest of Titania#52, Horizon Canopy#43, Ageless Entity#1, Elvish Mystic#27] hand=[Genesis Wave, Craterhoof Behemoth, Nykthos Paragon] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310029 --game-index 28`
- **selesnya_lifegain** x2 -- T5 m1 `{no land + cast:Ageless Entity + act:Blighted Steppe(x1) + untapcreature:Wirewood Lodge}`  
  keeps Blighted Steppe untapped -- by paying pay1[Priest of Titania#52:G] ; pay2[Priest of Titania#55:G Razorverge Thicket#57:W] ; pay3[(float only)]; the engine ended board=[Forest#34, Llanowar Elves#47, Wirewood Lodge#60(T), Priest of Titania#52, Fyndhorn Elves#36, Ageless Entity#1, Elvish Mystic#27, Priest of Titania#55(T), Blighted Steppe#5(T), Ageless Entity#2, Razorverge Thicket#57(T), Ageless Entity#4(new)] hand=[Elvish Archdruid] float={G}{G} life=36  
  board: board=[Forest#34, Llanowar Elves#47, Wirewood Lodge#60, Priest of Titania#52, Fyndhorn Elves#36, Ageless Entity#1, Blighted Steppe#6, Elvish Mystic#27, Priest of Titania#55, Blighted Steppe#5, Ageless Entity#2, Razorverge Thicket#57] hand=[Ageless Entity, Elvish Archdruid] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310026 --game-index 25`
- **selesnya_lifegain** x2 -- T5 m1 `{no land + act:Blighted Steppe(x1) + untapcreature:Wirewood Lodge}`  
  keeps Blighted Steppe untapped -- by paying pay1[Priest of Titania#52:G Razorverge Thicket#57:W] ; pay2[(float only)]; the engine ended board=[Forest#34, Llanowar Elves#47, Wirewood Lodge#60(T), Priest of Titania#52, Fyndhorn Elves#36, Ageless Entity#1, Elvish Mystic#27, Priest of Titania#55, Blighted Steppe#5(T), Ageless Entity#2, Razorverge Thicket#57(T)] hand=[Ageless Entity, Elvish Archdruid] float={G}{G} life=34  
  board: board=[Forest#34, Llanowar Elves#47, Wirewood Lodge#60, Priest of Titania#52, Fyndhorn Elves#36, Ageless Entity#1, Blighted Steppe#6, Elvish Mystic#27, Priest of Titania#55, Blighted Steppe#5, Ageless Entity#2, Razorverge Thicket#57] hand=[Ageless Entity, Elvish Archdruid] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310026 --game-index 25`
- ... 42 more signatures in flags.jsonl

