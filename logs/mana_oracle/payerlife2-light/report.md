# Mana oracle run `payerlife2-light`

7 decks x 40 games, seed 7310001, binary `../../../build/scratch/payer-life/mtg.new5`. Engine: `MTG_MANA_ORACLE=2`.

**MISS = 98, ORACLE-GAP = 0.** Play identity with the oracle off: not checked.

```
=== MANA ORACLE leftover fold: tables=794113 folded=313933 checked=0 mismatch=0 conflicts=0 spills=0 ===
=== MANA ORACLE pay-table memo: lookups=1252549 hits=458436 kept=247514 budget_full=67092 checked=0 mismatch=0 ===
=== MANA ORACLE: decisions=2351 plans=24473 skipped=0 applies=5018509 frontiers=2645363 pruned=1383542 options=4693524 engine_drops=713 gate_rejects=58748(checked 54179, skipped 4569) MISS=98 ORACLE-GAP=0 UNMODELED=318 CAPPED=0 ms=485876 ===
=== MANA ORACLE classes: ENUM-GAP=2 APPLY-DROP-ORDER=3 PHANTOM=417 DOMINATED-CREATURE=20 DOMINATED-LIFE=73 DOMINATED-LAND=229 CONTINUATION-DIFFERS=29 DROP-COVERED=285 UNMODELED=318 ===
=== MANA ORACLE enum-gap rejections: noop=7 hidden=0 host_blind=0 cont_land=0 provider=0 ===
=== MANA ORACLE hit-only cuts: 762294 unpayable-payment subtrees not built ===
=== MANA ORACLE order fold: 102 order variants are an earlier order's apply (trailing activations) ===
=== MANA ORACLE chained feeds: 478 fed-tap reorders tried, 91 paid ===
=== MANA ORACLE feed colours: 2051 named feed units tried, 41 paid ===
=== MANA ORACLE hit-only cuts: 9208 frontiers below a dropped action not built ===
=== MANA ORACLE goal fold: 12510 plans, 8327 frontiers not expanded, 0 plans realised again in full, 0 checked ===
=== MANA ORACLE board memory: 0 searches capped by MTG_MANA_ORACLE_BOARD_MB, 1384755 pruned frontier boards and 5379 hit-only outcome boards given back early ===
=== MANA ORACLE shared boards: 455893 outcome boards held for 2358523 outcomes (1902630 shared); 0 share checks ===
=== MANA ORACLE capped-plan escalation: 348 retried, 348 finished ===
=== MANA ORACLE unmodeled: 4620 x creature-untap burst on Wirewood Lodge ===
=== MANA ORACLE unmodeled: 317 x engine tapped a mana source outside any payment ===
=== MANA ORACLE unmodeled: 847 x floating pool too large to enumerate set-asides ===
=== MANA ORACLE unmodeled: 6953 x gate-rejected loop / combo variant (not driven) ===
=== MANA ORACLE rollback census: lost=5 depth0=0 depth1=0 depth2=0 depth3+=0 inconsistent=0 capped=0 unfaithful=0 no-failed-payment=0 unmodeled=0 reorder=3 off-menu=2 need_in_plan=0 need_later=0 ===
```

## Per deck

| deck | decisions | plans | ENUM-GAP | APPLY-DROP-ORDER | DOMINATED-CREATURE | DOMINATED-LIFE | UNMODELED | PHANTOM | CONTINUATION-DIFFERS | DROP-COVERED | DOMINATED-LAND |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 1_drop_burn | 243 | 3587 | 0 | 0 | 0 | 0 | 0 | 392 | 0 | 4 | 0 |
| cmc_burn | 335 | 1651 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| creature_giving | 313 | 4554 | 0 | 0 | 6 | 30 | 315 | 0 | 0 | 81 | 13 |
| gods | 383 | 2223 | 0 | 0 | 0 | 3 | 0 | 2 | 0 | 2 | 9 |
| keep_mana | 466 | 4875 | 2 | 0 | 0 | 6 | 0 | 14 | 0 | 15 | 47 |
| selesnya_lifegain | 328 | 2393 | 0 | 3 | 14 | 31 | 3 | 9 | 29 | 0 | 73 |
| treasure_hunt | 283 | 5190 | 0 | 0 | 0 | 3 | 0 | 0 | 0 | 183 | 87 |

## Rollback census

_Lost lines: APPLY-DROP split by DEPTH -- how many of the engine's mana decisions before the failing payment must be re-made (0 = the failing payment itself had a way; 1 = the payment before it, i.e. a one-step rollback); reorder = only another cast order pays (APPLY-DROP-ORDER); off-menu = a mana gate kept it off the menu (ENUM-GAP); need-later = a lost action the plan did not declare; unmodeled = every paying line rests on an engine mana choice the oracle does not drive (no depth)._

| deck | reorder | off-menu |
|---|---|---|
| keep_mana | 0 | 2 |
| selesnya_lifegain | 3 | 0 |

## ENUM-GAP (2 flags, 2 signatures)

_a mana gate kept this plan off the menu, yet an order and payment realise it, reaching a board no menu entry reaches._

- **keep_mana** x1 -- T5 m1 `{land=Misty Rainforest + cast:Awakening + cast:Nature's Lore}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Forest#20:G Breeding Pool#7:G] ; pay2[Boseiju, Who Endures#5:G Forest#22:G Breeding Pool#6:G Breeding Pool#8:G]  
  board: board=[Boseiju, Who Endures#5, Forest#22, Breeding Pool#6, Omnath, Locus of Mana#48, Forest#20(new)] hand=[Awakening, Wilderness Reclamation, Nature's Lore, Awakening, Misty Rainforest] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Keep Mana/Keep Mana.cod' --profile 'decks/Keep Mana/Keep Mana.profile.json' --games 1 --seed 7310040 --game-index 39`
- **keep_mana** x1 -- T5 m1 `{no land + cast:Awakening + cast:Nature's Lore}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Breeding Pool#6:G Forest#20:G] ; pay2[Boseiju, Who Endures#5:G Forest#22:G Breeding Pool#7:G Breeding Pool#8:G]  
  board: board=[Boseiju, Who Endures#5, Forest#22, Breeding Pool#6, Omnath, Locus of Mana#48, Forest#20(new)] hand=[Awakening, Wilderness Reclamation, Nature's Lore, Awakening, Misty Rainforest] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Keep Mana/Keep Mana.cod' --profile 'decks/Keep Mana/Keep Mana.profile.json' --games 1 --seed 7310040 --game-index 39`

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

## DOMINATED-CREATURE (20 flags, 15 signatures)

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
- **creature_giving** x1 -- T2 m1 `{land=Breeding Pool + cast:Crop Rotation}`  
  keeps Birds of Paradise untapped (attacker) -- by paying pay1[Temple Garden#51:W Breeding Pool#6:G] ; pay2[(float only)]; the engine ended board=[Temple Garden#51(T), Birds of Paradise#5(T), Forbidden Orchard#27(T)(new), Suture Priest#45(new)] hand=[Forbidden Orchard] float=- life=15  
  board: board=[Temple Garden#51, Birds of Paradise#5] hand=[Suture Priest, Crop Rotation, Breeding Pool, Forbidden Orchard] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Creature Giving/Creature Giving.cod' --profile 'decks/Creature Giving/Creature Giving.profile.json' --games 1 --seed 7310036 --game-index 35`
- **creature_giving** x1 -- T3 m1 `{land=City of Brass + cast:Crop Rotation}`  
  keeps Birds of Paradise untapped (attacker) -- by paying pay1[Forbidden Orchard#24:G] ; pay2[Stomping Ground#42:G]; the engine ended board=[Forbidden Orchard#24(T), Birds of Paradise#3(T), Essence Warden#22, Varchild's War-Riders#54, Forbidden Orchard#26(T)(new), Forbidden Orchard#27(new)] hand=[Forest] float={R}{R} life=24  
  board: board=[Forbidden Orchard#24, Birds of Paradise#3, Stomping Ground#42, Essence Warden#22, Varchild's War-Riders#54] hand=[Forest, Crop Rotation, Crop Rotation, City of Brass] float=- life=22  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Creature Giving/Creature Giving.cod' --profile 'decks/Creature Giving/Creature Giving.profile.json' --games 1 --seed 7310009 --game-index 8`
- **creature_giving** x1 -- T3 m1 `{land=Forest + cast:Crop Rotation}`  
  keeps Birds of Paradise untapped (attacker) -- by paying pay1[Forbidden Orchard#24:G] ; pay2[Stomping Ground#42:G]; the engine ended board=[Forbidden Orchard#24(T), Birds of Paradise#3(T), Essence Warden#22, Varchild's War-Riders#54, Forbidden Orchard#26(T)(new), Forbidden Orchard#27(new)] hand=[City of Brass] float={R}{R} life=24  
  board: board=[Forbidden Orchard#24, Birds of Paradise#3, Stomping Ground#42, Essence Warden#22, Varchild's War-Riders#54] hand=[Forest, Crop Rotation, Crop Rotation, City of Brass] float=- life=22  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Creature Giving/Creature Giving.cod' --profile 'decks/Creature Giving/Creature Giving.profile.json' --games 1 --seed 7310009 --game-index 8`
- ... 3 more signatures in flags.jsonl

## DOMINATED-LIFE (73 flags, 36 signatures)

_another payment of the same plan costs less life (painlands, Ancient Tomb)._

- **selesnya_lifegain** x8 -- T3 m1 `{land=Horizon Canopy + cast:Ageless Entity + cast:Elvish Mystic}`  
  +1 life; keeps Horizon Canopy untapped -- by paying pay1[Horizon Canopy#43:G Brushland#17:C] ; pay2[Priest of Titania#52:G]; the engine ended board=[Horizon Canopy#42(T), Elvish Mystic#26, Brushland#17(T), Llanowar Elves#44, Priest of Titania#52(T), Horizon Canopy#43(T)(new), Ageless Entity#1(new), Elvish Mystic#27(new)] hand=[Genesis Wave, Craterhoof Behemoth] float=- life=16  
  board: board=[Horizon Canopy#42, Elvish Mystic#26, Brushland#17, Llanowar Elves#44, Priest of Titania#52] hand=[Genesis Wave, Ageless Entity, Craterhoof Behemoth, Elvish Mystic, Horizon Canopy] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310029 --game-index 28`
- **selesnya_lifegain** x8 -- T3 m1 `{land=Horizon Canopy + cast:Ageless Entity}`  
  +1 life; keeps Horizon Canopy untapped -- by paying pay1[Horizon Canopy#42:G Brushland#17:C Priest of Titania#52:G]; the engine ended board=[Horizon Canopy#42(T), Elvish Mystic#26, Brushland#17(T), Llanowar Elves#44, Priest of Titania#52(T), Horizon Canopy#43(T)(new), Ageless Entity#1(new)] hand=[Genesis Wave, Craterhoof Behemoth, Elvish Mystic] float={G} life=16  
  board: board=[Horizon Canopy#42, Elvish Mystic#26, Brushland#17, Llanowar Elves#44, Priest of Titania#52] hand=[Genesis Wave, Ageless Entity, Craterhoof Behemoth, Elvish Mystic, Horizon Canopy] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310029 --game-index 28`
- **gods** x3 -- T3 m1 `{land=City of Brass + cast:Faithless Looting + cast:Magus of the Bazaar}`  
  +1 life; keeps City of Brass untapped; keeps Vivid Creek untapped -- by paying pay1[City of Brass#7:R]; the engine ended board=[Vivid Creek#57(T), City of Brass#7(T), Magus of the Bazaar#30(T), City of Brass#8(T)(new)] hand=[Replenish, Magus of the Bazaar, City of Brass, Cephalid Coliseum] float={U}{*x1} life=17  
  board: board=[Vivid Creek#57, City of Brass#7, Magus of the Bazaar#30(T)] hand=[City of Brass, Replenish, Mystic Retrieval, Magus of the Bazaar, Faithless Looting, Golgari Grave-Troll] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Gods/Gods.cod' --profile 'decks/Gods/Gods.profile.json' --games 1 --seed 7310019 --game-index 18`
- **keep_mana** x3 -- T6 m1 `{land=Simic Growth Chamber + cast:Horizon Stone}`  
  +2 life -- by paying pay1[Forest#22:G keep-floating {G}{G}{G}{G}{G}]; the engine ended board=[Exploration#13, Forest#22, Forest#24, Forest#18, Omnath, Locus of Mana#45, Awakening#4, Horizon Stone#25(new), Simic Growth Chamber#53(T)(new), Breeding Pool#7(new)] hand=[Kruphix, God of Horizons, Kruphix, God of Horizons] float={G}{G}{G}{G}{G} life=15  
  board: board=[Breeding Pool#7, Exploration#13, Forest#22, Forest#24, Forest#18, Omnath, Locus of Mana#45, Awakening#4] hand=[Kruphix, God of Horizons, Kruphix, God of Horizons, Horizon Stone, Simic Growth Chamber] float={G}{G}{G}{G}{G}{G}{G}{G}{G} life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Keep Mana/Keep Mana.cod' --profile 'decks/Keep Mana/Keep Mana.profile.json' --games 1 --seed 7310017 --game-index 16`
- **keep_mana** x3 -- T6 m1 `{land=Simic Growth Chamber + cast:Horizon Stone}`  
  +2 life -- by paying pay1[Forest#22:G keep-floating {G}{G}{G}{G}{G}] ; pay2[Breeding Pool#7:U]; the engine ended board=[Exploration#13, Forest#22, Forest#24, Forest#18, Omnath, Locus of Mana#45, Awakening#4, Horizon Stone#25(new), Simic Growth Chamber#53(T)(new), Breeding Pool#7(T)(new), Kruphix, God of Horizons#33(new)] hand=[Kruphix, God of Horizons] float={G} life=15  
  board: board=[Breeding Pool#7, Exploration#13, Forest#22, Forest#24, Forest#18, Omnath, Locus of Mana#45, Awakening#4] hand=[Kruphix, God of Horizons, Kruphix, God of Horizons, Horizon Stone, Simic Growth Chamber] float={G}{G}{G}{G}{G}{G}{G}{G}{G} life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Keep Mana/Keep Mana.cod' --profile 'decks/Keep Mana/Keep Mana.profile.json' --games 1 --seed 7310017 --game-index 16`
- **treasure_hunt** x3 -- T3 m1 `{land=Fiery Islet + cast:Treasure Hunt + cast:Treasure Hunt}`  
  +1 life; keeps Fiery Islet untapped -- by paying pay1[Saprazzan Skerry#40:U Sandstone Needle#36:R] ; pay2[(float only)]; the engine ended board=[Saprazzan Skerry#40(T), Sandstone Needle#36(T), Fiery Islet#9(T)(new)] hand=[Frostboil Snarl, Thundering Falls, Temple of Epiphany, Steam Vents, Frostboil Snarl, Fiery Islet, Cascade Bluffs, Sandstone Needle, Saprazzan Skerry, Forgotten Cave, Reliquary Tower, Reliquary Tower, Thundering Falls, Ferrous Lake, Island, Steam Vents, Frostboil Snarl, Cascade Bluffs, Fiery Islet, Land's Edge, Treasure Hunt] float={R} life=19  
  board: board=[Saprazzan Skerry#40, Sandstone Needle#36] hand=[Frostboil Snarl, Treasure Hunt, Thundering Falls, Temple of Epiphany, Fiery Islet, Treasure Hunt, Steam Vents] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Treasure Hunt/Treasure Hunt.txt' --profile 'decks/Treasure Hunt/Treasure Hunt.profile.json' --games 1 --seed 7310032 --game-index 31`
- **creature_giving** x3 -- T2 m1 `{land=Stomping Ground + cast:Crop Rotation + cast:Crop Rotation + banktap:Forbidden Orchard}`  
  +1 life -- by paying pay1[Stomping Ground#42:G] ; pay2[Forbidden Orchard#26:G] ; pay3[Birds of Paradise#3:G] ; pay4[Forbidden Orchard#27:W]; the engine ended board=[Birds of Paradise#3(T), Forbidden Orchard#26(T)(new), Forbidden Orchard#27(T)(new), Essence Warden#22(new), Varchild's War-Riders#54(new)] hand=[Forest] float=- life=19  
  board: board=[Forbidden Orchard#24, Birds of Paradise#3] hand=[Stomping Ground, Varchild's War-Riders, Forest, Crop Rotation, Essence Warden, Crop Rotation] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Creature Giving/Creature Giving.cod' --profile 'decks/Creature Giving/Creature Giving.profile.json' --games 1 --seed 7310009 --game-index 8`
- **creature_giving** x3 -- T2 m1 `{land=Stomping Ground + banktap:Forbidden Orchard + cast:Crop Rotation + cast:Crop Rotation}`  
  +1 life -- by paying pay1[Stomping Ground#42:G] ; pay2[Forbidden Orchard#26:G] ; pay3[Birds of Paradise#3:G] ; pay4[Forbidden Orchard#27:W]; the engine ended board=[Birds of Paradise#3(T), Forbidden Orchard#26(T)(new), Forbidden Orchard#27(T)(new), Essence Warden#22(new), Varchild's War-Riders#54(new)] hand=[Forest] float=- life=19  
  board: board=[Forbidden Orchard#24, Birds of Paradise#3] hand=[Stomping Ground, Varchild's War-Riders, Forest, Crop Rotation, Essence Warden, Crop Rotation] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Creature Giving/Creature Giving.cod' --profile 'decks/Creature Giving/Creature Giving.profile.json' --games 1 --seed 7310009 --game-index 8`
- **creature_giving** x3 -- T2 m1 `{land=Forest + cast:Crop Rotation + cast:Crop Rotation + banktap:Forbidden Orchard}`  
  +1 life -- by paying pay1[Forest#28:G] ; pay2[Forbidden Orchard#26:G] ; pay3[Birds of Paradise#3:G] ; pay4[Forbidden Orchard#27:W]; the engine ended board=[Birds of Paradise#3(T), Forbidden Orchard#26(T)(new), Forbidden Orchard#27(T)(new), Essence Warden#22(new), Varchild's War-Riders#54(new)] hand=[Stomping Ground] float=- life=21  
  board: board=[Forbidden Orchard#24, Birds of Paradise#3] hand=[Stomping Ground, Varchild's War-Riders, Forest, Crop Rotation, Essence Warden, Crop Rotation] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Creature Giving/Creature Giving.cod' --profile 'decks/Creature Giving/Creature Giving.profile.json' --games 1 --seed 7310009 --game-index 8`
- **creature_giving** x3 -- T2 m1 `{land=Forest + banktap:Forbidden Orchard + cast:Crop Rotation + cast:Crop Rotation}`  
  +1 life -- by paying pay1[Forest#28:G] ; pay2[Forbidden Orchard#26:G] ; pay3[Birds of Paradise#3:G] ; pay4[Forbidden Orchard#27:W]; the engine ended board=[Birds of Paradise#3(T), Forbidden Orchard#26(T)(new), Forbidden Orchard#27(T)(new), Essence Warden#22(new), Varchild's War-Riders#54(new)] hand=[Stomping Ground] float=- life=21  
  board: board=[Forbidden Orchard#24, Birds of Paradise#3] hand=[Stomping Ground, Varchild's War-Riders, Forest, Crop Rotation, Essence Warden, Crop Rotation] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Creature Giving/Creature Giving.cod' --profile 'decks/Creature Giving/Creature Giving.profile.json' --games 1 --seed 7310009 --game-index 8`
- **selesnya_lifegain** x2 -- T4 m1 `{land=Blighted Steppe + cast:Elvish Mystic + act:Blighted Steppe(x1)}`  
  +1 life -- by paying pay1[Brushland#19:W Brushland#17:C Priest of Titania#52:G Blighted Steppe#5:C] ; pay2[(float only)]; the engine ended board=[Brushland#19(T), Llanowar Elves#45, Brushland#17(T), Priest of Titania#52(T), Ageless Entity#2, Blighted Steppe#5(T)(new), Elvish Mystic#28(new)] hand=[Feed the Clan, Branchloft Pathway] float={G} life=24  
  board: board=[Brushland#19, Llanowar Elves#45, Brushland#17, Priest of Titania#52, Blighted Steppe#8, Ageless Entity#2] hand=[Blighted Steppe, Feed the Clan, Branchloft Pathway, Elvish Mystic] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310017 --game-index 16`
- **selesnya_lifegain** x2 -- T4 m1 `{no land + cast:Feed the Clan + cast:Elvish Archdruid}`  
  +1 life -- by paying pay1[Brushland#17:C Blighted Steppe#5:C Priest of Titania#53:G Llanowar Elves#46:G] ; pay2[(float only)]; the engine ended board=[Brushland#17(T), Blighted Steppe#5(T), Priest of Titania#53(T), Llanowar Elves#46(T), Elvish Archdruid#25(new)] hand=[Blossoming Bogbeast, Nykthos Paragon] float={G} life=27  
  board: board=[Brushland#17, Blighted Steppe#5, Priest of Titania#53, Llanowar Elves#46] hand=[Blossoming Bogbeast, Nykthos Paragon, Feed the Clan, Elvish Archdruid] float=- life=23  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310035 --game-index 34`
- ... 24 more signatures in flags.jsonl

## UNMODELED (318 flags, 42 signatures)

_the oracle cannot drive something this plan needs, so it gives no verdict._

- **creature_giving** x79 -- T4 m1 `{no land + cast:Crop Rotation}`  
  a mana choice the oracle does not drive: Forbidden Orchard  
  board: board=[Forbidden Orchard#24, Reflecting Pool#38, Varchild's War-Riders#53, Temple Garden#51, Hunted Phantasm#29] hand=[Hunted Phantasm, Windswept Heath, Crop Rotation] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Creature Giving/Creature Giving.cod' --profile 'decks/Creature Giving/Creature Giving.profile.json' --games 1 --seed 7310012 --game-index 11`
- **creature_giving** x24 -- T2 m1 `{land=Reflecting Pool + cast:Crop Rotation}`  
  a mana choice the oracle does not drive: Forbidden Orchard  
  board: board=[Forbidden Orchard#24, Essence Warden#20] hand=[Varchild's War-Riders, Reflecting Pool, Suture Priest, Crop Rotation, City of Brass, Enlightened Tutor, Varchild's War-Riders] float=- life=22  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Creature Giving/Creature Giving.cod' --profile 'decks/Creature Giving/Creature Giving.profile.json' --games 1 --seed 7310003 --game-index 2`
- **creature_giving** x20 -- T2 m1 `{land=Forest + cast:Crop Rotation + cast:Crop Rotation}`  
  a mana choice the oracle does not drive: Forbidden Orchard  
  board: board=[Forbidden Orchard#24, Birds of Paradise#3] hand=[Stomping Ground, Varchild's War-Riders, Forest, Crop Rotation, Essence Warden, Crop Rotation] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Creature Giving/Creature Giving.cod' --profile 'decks/Creature Giving/Creature Giving.profile.json' --games 1 --seed 7310009 --game-index 8`
- **creature_giving** x18 -- T2 m1 `{land=Forest + cast:Crop Rotation}`  
  a mana choice the oracle does not drive: Forbidden Orchard  
  board: board=[Forbidden Orchard#24, Birds of Paradise#3] hand=[Stomping Ground, Varchild's War-Riders, Forest, Crop Rotation, Essence Warden, Crop Rotation] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Creature Giving/Creature Giving.cod' --profile 'decks/Creature Giving/Creature Giving.profile.json' --games 1 --seed 7310009 --game-index 8`
- **creature_giving** x16 -- T4 m1 `{land=City of Brass + cast:Crop Rotation}`  
  a mana choice the oracle does not drive: Forbidden Orchard  
  board: board=[Forbidden Orchard#24, Essence Warden#21, Breeding Pool#6, Forest#28, Hunted Phantasm#30] hand=[Defense of the Heart, Massacre Wurm, City of Brass, Crop Rotation] float=- life=24  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Creature Giving/Creature Giving.cod' --profile 'decks/Creature Giving/Creature Giving.profile.json' --games 1 --seed 7310007 --game-index 6`
- **creature_giving** x16 -- T3 m1 `{no land + cast:Crop Rotation + cast:Crop Rotation}`  
  a mana choice the oracle does not drive: Forbidden Orchard  
  board: board=[Forbidden Orchard#24, Birds of Paradise#3, Stomping Ground#42, Essence Warden#22, Varchild's War-Riders#54] hand=[Forest, Crop Rotation, Crop Rotation, City of Brass] float=- life=22  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Creature Giving/Creature Giving.cod' --profile 'decks/Creature Giving/Creature Giving.profile.json' --games 1 --seed 7310009 --game-index 8`
- **creature_giving** x13 -- T4 m1 `{land=Windswept Heath + cast:Crop Rotation}`  
  a mana choice the oracle does not drive: Forbidden Orchard  
  board: board=[Forbidden Orchard#24, Reflecting Pool#38, Varchild's War-Riders#53, Temple Garden#51, Hunted Phantasm#29] hand=[Hunted Phantasm, Windswept Heath, Crop Rotation] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Creature Giving/Creature Giving.cod' --profile 'decks/Creature Giving/Creature Giving.profile.json' --games 1 --seed 7310012 --game-index 11`
- **creature_giving** x12 -- T4 m1 `{no land + cast:Crop Rotation + cast:Sylvan Scrying}`  
  a mana choice the oracle does not drive: Forbidden Orchard  
  board: board=[Forbidden Orchard#24, Soul Warden#39, Overgrown Tomb#37, Varchild's War-Riders#53, Temple Garden#51, Varchild's War-Riders#54, Birds of Paradise#2] hand=[Crop Rotation, Hunted Phantasm, Birds of Paradise, Sylvan Scrying] float=- life=27  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Creature Giving/Creature Giving.cod' --profile 'decks/Creature Giving/Creature Giving.profile.json' --games 1 --seed 7310039 --game-index 38`
- **creature_giving** x8 -- T4 m1 `{no land + cast:Sylvan Scrying}`  
  a mana choice the oracle does not drive: Forbidden Orchard  
  board: board=[Forbidden Orchard#26, Birds of Paradise#2, Breeding Pool#6, Suture Priest#46, Reflecting Pool#38] hand=[Windswept Heath, Sylvan Scrying] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Creature Giving/Creature Giving.cod' --profile 'decks/Creature Giving/Creature Giving.profile.json' --games 1 --seed 7310020 --game-index 19`
- **creature_giving** x8 -- T3 m1 `{land=City of Brass + cast:Crop Rotation + cast:Crop Rotation}`  
  a mana choice the oracle does not drive: Forbidden Orchard  
  board: board=[Forbidden Orchard#24, Birds of Paradise#3, Stomping Ground#42, Essence Warden#22, Varchild's War-Riders#54] hand=[Forest, Crop Rotation, Crop Rotation, City of Brass] float=- life=22  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Creature Giving/Creature Giving.cod' --profile 'decks/Creature Giving/Creature Giving.profile.json' --games 1 --seed 7310009 --game-index 8`
- **creature_giving** x7 -- T2 m1 `{land=Stomping Ground + cast:Crop Rotation}`  
  a mana choice the oracle does not drive: Forbidden Orchard  
  board: board=[Forbidden Orchard#24, Birds of Paradise#3] hand=[Stomping Ground, Varchild's War-Riders, Forest, Crop Rotation, Essence Warden, Crop Rotation] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Creature Giving/Creature Giving.cod' --profile 'decks/Creature Giving/Creature Giving.profile.json' --games 1 --seed 7310009 --game-index 8`
- **creature_giving** x7 -- T2 m1 `{land=Forbidden Orchard + cast:Crop Rotation}`  
  a mana choice the oracle does not drive: Forbidden Orchard  
  board: board=[Forbidden Orchard#24, Essence Warden#21] hand=[Forbidden Orchard, Forbidden Orchard, Defense of the Heart, Crop Rotation, Sylvan Scrying] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Creature Giving/Creature Giving.cod' --profile 'decks/Creature Giving/Creature Giving.profile.json' --games 1 --seed 7310037 --game-index 36`
- ... 30 more signatures in flags.jsonl

## PHANTOM (417 flags, 34 signatures)

_the menu offers a plan no order or payment realises (search noise, not a miss)._

- **1_drop_burn** x127 -- T2 m1 `{land=Mountain + cast:Needle Drop}`  
  engine dropped [cast Needle Drop]; no order or payment realises it  
  board: board=[Mountain#31] hand=[Fireblast, Boltwave, Boltwave, Mountain, Lava Spike, Mountain, Needle Drop] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/1 Drop Burn/1 Drop Burn.cod' --profile 'decks/1 Drop Burn/1 Drop Burn.profile.json' --games 1 --seed 7310001 --game-index 0`
- **1_drop_burn** x127 -- T2 m1 `{no land + cast:Needle Drop}`  
  engine dropped [cast Needle Drop]; no order or payment realises it  
  board: board=[Mountain#31] hand=[Fireblast, Boltwave, Boltwave, Mountain, Lava Spike, Mountain, Needle Drop] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/1 Drop Burn/1 Drop Burn.cod' --profile 'decks/1 Drop Burn/1 Drop Burn.profile.json' --games 1 --seed 7310001 --game-index 0`
- **1_drop_burn** x21 -- T3 m1 `{no land + cast:Needle Drop + cast:Monastery Swiftspear}`  
  engine dropped [cast Needle Drop]; no order or payment realises it  
  board: board=[Mountain#43, Goblin Guide#13, Mountain#32] hand=[Skewer the Critics, Needle Drop, Needle Drop, Monastery Swiftspear] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/1 Drop Burn/1 Drop Burn.cod' --profile 'decks/1 Drop Burn/1 Drop Burn.profile.json' --games 1 --seed 7310015 --game-index 14`
- **1_drop_burn** x14 -- T3 m1 `{no land + cast:Needle Drop + cast:Needle Drop}`  
  engine dropped [cast Needle Drop, cast Needle Drop]; no order or payment realises it  
  board: board=[Mountain#43, Goblin Guide#13, Mountain#32] hand=[Skewer the Critics, Needle Drop, Needle Drop, Monastery Swiftspear] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/1 Drop Burn/1 Drop Burn.cod' --profile 'decks/1 Drop Burn/1 Drop Burn.profile.json' --games 1 --seed 7310015 --game-index 14`
- **1_drop_burn** x8 -- T1 m1 `{land=Sunbaked Canyon + cast:Needle Drop}`  
  engine dropped [cast Needle Drop]; no order or payment realises it  
  board: board=[] hand=[Sunbaked Canyon, Mountain, Mountain, Fireblast, Needle Drop, Mountain, Goblin Guide] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=1 build/Release/mtg 'decks/1 Drop Burn/1 Drop Burn.cod' --profile 'decks/1 Drop Burn/1 Drop Burn.profile.json' --games 1 --seed 7310004 --game-index 3`
- **keep_mana** x7 -- T3 m1 `{no land + suspend:Search for Tomorrow + cast:Search for Tomorrow}`  
  engine dropped [cast Search for Tomorrow]; no order or payment realises it  
  board: board=[Exploration#13, Myriad Landscape#38, Simic Growth Chamber#53] hand=[Search for Tomorrow, Forest, Wilderness Reclamation, Misty Rainforest, Forest, Search for Tomorrow] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Keep Mana/Keep Mana.cod' --profile 'decks/Keep Mana/Keep Mana.profile.json' --games 1 --seed 7310002 --game-index 1`
- **keep_mana** x7 -- T7 m1 `{no land + cast:Kozilek, Butcher of Truth + act:Eye of Ugin}`  
  engine dropped [cast Eye of Ugin (activation)]; no order or payment realises it  
  board: board=[Breeding Pool#8, Forest#23, Forest#17, Breeding Pool#7, Kruphix, God of Horizons#32, Eye of Ugin#14, Forest#22, Forest#21, Wilderness Reclamation#57, Emrakul, the Aeons Torn#10, Exploration#13] hand=[Kozilek, Butcher of Truth, Forest] float={C}{C}{C}{C}{C}{C}{C}{C} life=14  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=7 build/Release/mtg 'decks/Keep Mana/Keep Mana.cod' --profile 'decks/Keep Mana/Keep Mana.profile.json' --games 1 --seed 7310029 --game-index 28`
- **1_drop_burn** x7 -- T3 m1 `{land=Mountain + cast:Needle Drop + cast:Skewer the Critics}`  
  engine dropped [cast Needle Drop]; no order or payment realises it  
  board: board=[Mountain#31, Mountain#32] hand=[Fireblast, Lava Spike, Mountain, Needle Drop, Skewer the Critics] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/1 Drop Burn/1 Drop Burn.cod' --profile 'decks/1 Drop Burn/1 Drop Burn.profile.json' --games 1 --seed 7310001 --game-index 0`
- **1_drop_burn** x7 -- T3 m1 `{no land + cast:Needle Drop + cast:Skewer the Critics}`  
  engine dropped [cast Needle Drop, cast Skewer the Critics]; no order or payment realises it  
  board: board=[Mountain#31, Mountain#32] hand=[Fireblast, Lava Spike, Mountain, Needle Drop, Skewer the Critics] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/1 Drop Burn/1 Drop Burn.cod' --profile 'decks/1 Drop Burn/1 Drop Burn.profile.json' --games 1 --seed 7310001 --game-index 0`
- **1_drop_burn** x7 -- T4 m1 `{no land + cast:Lightning Bolt + gy-exile:Grim Lavamancer + gy-exile:Grim Lavamancer}`  
  engine dropped [act Grim Lavamancer unpaid(pip stranded)]; no order or payment realises it  
  board: board=[Mountain#31, Goblin Guide#12, Mountain#32, Grim Lavamancer#16, Mountain#33, Grim Lavamancer#17] hand=[Lightning Bolt] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/1 Drop Burn/1 Drop Burn.cod' --profile 'decks/1 Drop Burn/1 Drop Burn.profile.json' --games 1 --seed 7310008 --game-index 7`
- **1_drop_burn** x7 -- T4 m1 `{no land + cast:Lightning Bolt + gy-exile:Grim Lavamancer@500000 + gy-exile:Grim Lavamancer}`  
  engine dropped [act Grim Lavamancer unpaid(pip stranded)]; no order or payment realises it  
  board: board=[Mountain#31, Goblin Guide#12, Mountain#32, Grim Lavamancer#16, Mountain#33, Grim Lavamancer#17] hand=[Lightning Bolt] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/1 Drop Burn/1 Drop Burn.cod' --profile 'decks/1 Drop Burn/1 Drop Burn.profile.json' --games 1 --seed 7310008 --game-index 7`
- **1_drop_burn** x7 -- T4 m1 `{no land + cast:Lightning Bolt + gy-exile:Grim Lavamancer + gy-exile:Grim Lavamancer@500000}`  
  engine dropped [act Grim Lavamancer unpaid(pip stranded)]; no order or payment realises it  
  board: board=[Mountain#31, Goblin Guide#12, Mountain#32, Grim Lavamancer#16, Mountain#33, Grim Lavamancer#17] hand=[Lightning Bolt] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/1 Drop Burn/1 Drop Burn.cod' --profile 'decks/1 Drop Burn/1 Drop Burn.profile.json' --games 1 --seed 7310008 --game-index 7`
- ... 22 more signatures in flags.jsonl

## CONTINUATION-DIFFERS (29 flags, 6 signatures)

_the engine dropped a continuation cast; the oracle's payable lines continued differently._

- **selesnya_lifegain** x17 -- T3 m1 `{no land + cast:Genesis Wave(x2)}`  
  every oracle realisation continued with different cards (the engine's continuation solver saw a different board)  
  board: board=[Razorverge Thicket#58, Fyndhorn Elves#36, Brushland#18, Elvish Archdruid#25] hand=[Branchloft Pathway, Heroes' Reunion, Elvish Archdruid, Genesis Wave, Llanowar Elves] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310009 --game-index 8`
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

## DROP-COVERED (285 flags, 40 signatures)

_the engine drops an action of this entry, but another entry with the same actions realises them all (no option lost)._

- **creature_giving** x40 -- T2 m1 `{no land + banktap:Forbidden Orchard + cast:Crop Rotation}`  
  engine dropped [cast Crop Rotation]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Forbidden Orchard#24, Essence Warden#20] hand=[Varchild's War-Riders, Reflecting Pool, Suture Priest, Crop Rotation, City of Brass, Enlightened Tutor, Varchild's War-Riders] float=- life=22  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Creature Giving/Creature Giving.cod' --profile 'decks/Creature Giving/Creature Giving.profile.json' --games 1 --seed 7310003 --game-index 2`
- **treasure_hunt** x24 -- T4 m1 `{land=Fiery Islet + cast:Treasure Hunt + cast:Treasure Hunt}`  
  engine dropped [cast Treasure Hunt]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Ferrous Lake#5, Thundering Falls#53, Ferrous Lake#6, Land's Edge#25] hand=[Fiery Islet, Fiery Islet, Treasure Hunt, Frostboil Snarl, Treasure Hunt, Saprazzan Skerry] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Treasure Hunt/Treasure Hunt.txt' --profile 'decks/Treasure Hunt/Treasure Hunt.profile.json' --games 1 --seed 7310002 --game-index 1`
- **treasure_hunt** x20 -- T3 m1 `{land=Ferrous Lake + cast:Treasure Hunt + cast:Treasure Hunt}`  
  engine dropped [cast Treasure Hunt]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Sandstone Needle#38, Steam Vents#44, Land's Edge#25] hand=[Treasure Hunt, Thundering Falls, Treasure Hunt, Ferrous Lake, Fiery Islet, Frostboil Snarl] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Treasure Hunt/Treasure Hunt.txt' --profile 'decks/Treasure Hunt/Treasure Hunt.profile.json' --games 1 --seed 7310013 --game-index 12`
- **treasure_hunt** x15 -- T4 m1 `{land=Cascade Bluffs + cast:Treasure Hunt + cast:Land's Edge}`  
  engine dropped [cast Land's Edge]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Saprazzan Skerry#41, Steam Vents#45, Thundering Falls#53] hand=[Treasure Hunt, Cascade Bluffs, Thundering Falls, Land's Edge, Treasure Hunt] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Treasure Hunt/Treasure Hunt.txt' --profile 'decks/Treasure Hunt/Treasure Hunt.profile.json' --games 1 --seed 7310016 --game-index 15`
- **treasure_hunt** x15 -- T4 m1 `{land=Cascade Bluffs + cast:Treasure Hunt + cast:Treasure Hunt}`  
  engine dropped [cast Treasure Hunt]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Saprazzan Skerry#41, Steam Vents#45, Thundering Falls#53] hand=[Treasure Hunt, Cascade Bluffs, Thundering Falls, Land's Edge, Treasure Hunt] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Treasure Hunt/Treasure Hunt.txt' --profile 'decks/Treasure Hunt/Treasure Hunt.profile.json' --games 1 --seed 7310016 --game-index 15`
- **treasure_hunt** x14 -- T3 m1 `{land=Frostboil Snarl + cast:Treasure Hunt + cast:Treasure Hunt}`  
  engine dropped [cast Treasure Hunt]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Sandstone Needle#38, Steam Vents#44, Land's Edge#25] hand=[Treasure Hunt, Thundering Falls, Treasure Hunt, Ferrous Lake, Fiery Islet, Frostboil Snarl] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Treasure Hunt/Treasure Hunt.txt' --profile 'decks/Treasure Hunt/Treasure Hunt.profile.json' --games 1 --seed 7310013 --game-index 12`
- **treasure_hunt** x14 -- T4 m1 `{no land + cast:Treasure Hunt + cast:Treasure Hunt}`  
  engine dropped [cast Treasure Hunt]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Saprazzan Skerry#41, Steam Vents#45, Thundering Falls#53] hand=[Treasure Hunt, Cascade Bluffs, Thundering Falls, Land's Edge, Treasure Hunt] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Treasure Hunt/Treasure Hunt.txt' --profile 'decks/Treasure Hunt/Treasure Hunt.profile.json' --games 1 --seed 7310016 --game-index 15`
- **treasure_hunt** x14 -- T3 m1 `{land=Steam Vents + cast:Treasure Hunt + cast:Treasure Hunt}`  
  engine dropped [cast Treasure Hunt]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Sandstone Needle#36, Frostboil Snarl#17, Land's Edge#25] hand=[Saprazzan Skerry, Steam Vents, Treasure Hunt, Sandstone Needle, Saprazzan Skerry, Treasure Hunt] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Treasure Hunt/Treasure Hunt.txt' --profile 'decks/Treasure Hunt/Treasure Hunt.profile.json' --games 1 --seed 7310030 --game-index 29`
- **treasure_hunt** x10 -- T3 m1 `{land=Reliquary Tower + cast:Treasure Hunt + cast:Land's Edge}`  
  engine dropped [cast Land's Edge]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Saprazzan Skerry#41, Sandstone Needle#38] hand=[Treasure Hunt, Cascade Bluffs, Fiery Islet, Reliquary Tower, Sandstone Needle, Reliquary Tower, Land's Edge, Forgotten Cave] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Treasure Hunt/Treasure Hunt.txt' --profile 'decks/Treasure Hunt/Treasure Hunt.profile.json' --games 1 --seed 7310023 --game-index 22`
- **keep_mana** x9 -- T5 m1 `{land=Eye of Ugin + act:Eye of Ugin}`  
  engine dropped [cast Eye of Ugin (activation)]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Breeding Pool#6, Breeding Pool#7, Forest#24, Breeding Pool#8, Omnath, Locus of Mana#45, Forest#16, Wilderness Reclamation#57] hand=[Horizon Stone, Eye of Ugin, Omnath, Locus of Mana, Emrakul, the Aeons Torn] float={G}{G}{G}{G}{G}{G}{G} life=13  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Keep Mana/Keep Mana.cod' --profile 'decks/Keep Mana/Keep Mana.profile.json' --games 1 --seed 7310012 --game-index 11`
- **creature_giving** x9 -- T3 m1 `{no land + banktap:Forbidden Orchard + cast:Crop Rotation + cast:Enlightened Tutor}`  
  engine dropped [cast Crop Rotation]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Forbidden Orchard#24, Essence Warden#20, Reflecting Pool#38, Varchild's War-Riders#53] hand=[Suture Priest, Crop Rotation, City of Brass, Enlightened Tutor, Varchild's War-Riders, Hunted Phantasm] float=- life=27  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Creature Giving/Creature Giving.cod' --profile 'decks/Creature Giving/Creature Giving.profile.json' --games 1 --seed 7310003 --game-index 2`
- **creature_giving** x9 -- T3 m1 `{no land + banktap:Forbidden Orchard + cast:Crop Rotation + cast:Birds of Paradise}`  
  engine dropped [cast Crop Rotation]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Forbidden Orchard#24, Soul Warden#39, Overgrown Tomb#37, Varchild's War-Riders#53] hand=[Crop Rotation, Varchild's War-Riders, Birds of Paradise, Temple Garden, Hunted Phantasm, Birds of Paradise] float=- life=23  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Creature Giving/Creature Giving.cod' --profile 'decks/Creature Giving/Creature Giving.profile.json' --games 1 --seed 7310039 --game-index 38`
- ... 28 more signatures in flags.jsonl

## DOMINATED-LAND (229 flags, 94 signatures)

_another payment leaves a land untapped -- matters only if something could use it (Stage 3)._

- **treasure_hunt** x16 -- T3 m1 `{land=Reliquary Tower + retrace:Throes of Chaos}`  
  keeps Reliquary Tower untapped -- by paying pay1[Saprazzan Skerry#43:U Sandstone Needle#38:R]; the engine ended board=[Sandstone Needle#38(T), Reliquary Tower#33(T)(new)] hand=[Saprazzan Skerry, Cascade Bluffs, Forgotten Cave, Lonely Sandbar, Fiery Islet, Thundering Falls, Sandstone Needle, Ferrous Lake, Frostboil Snarl, Cascade Bluffs, Thundering Falls, Thundering Falls, Land's Edge] float={U} life=20  
  board: board=[Saprazzan Skerry#43, Sandstone Needle#38] hand=[Saprazzan Skerry, Cascade Bluffs, Forgotten Cave, Reliquary Tower, Lonely Sandbar, Fiery Islet, Thundering Falls, Reliquary Tower] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Treasure Hunt/Treasure Hunt.txt' --profile 'decks/Treasure Hunt/Treasure Hunt.profile.json' --games 1 --seed 7310031 --game-index 30`
- **treasure_hunt** x11 -- T3 m1 `{land=Cascade Bluffs + cast:Treasure Hunt}`  
  keeps Cascade Bluffs untapped -- by paying pay1[Saprazzan Skerry#41:U]; the engine ended board=[Reliquary Tower#33, Cascade Bluffs#3(T)(new)] hand=[Reliquary Tower, Forgotten Cave, Steam Vents, Temple of Epiphany, Reliquary Tower, Island, Fiery Islet, Forgotten Cave, Island, Cascade Bluffs, Remote Isle, Lonely Sandbar, Sandstone Needle, Ferrous Lake, Land's Edge] float={U} life=20  
  board: board=[Saprazzan Skerry#41, Reliquary Tower#33] hand=[Reliquary Tower, Forgotten Cave, Steam Vents, Temple of Epiphany, Reliquary Tower, Island, Fiery Islet, Forgotten Cave, Cascade Bluffs, Island, Cascade Bluffs, Remote Isle, Treasure Hunt, Lonely Sandbar] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Treasure Hunt/Treasure Hunt.txt' --profile 'decks/Treasure Hunt/Treasure Hunt.profile.json' --games 1 --seed 7310003 --game-index 2`
- **treasure_hunt** x8 -- T4 m1 `{land=Island + cast:Treasure Hunt + retrace:Throes of Chaos}`  
  keeps Island untapped -- by paying pay1[Sandstone Needle#37:R Saprazzan Skerry#42:U Sandstone Needle#38:R keep-floating {R}{R}{R}{R}] ; pay2[(float only)]; the engine ended board=[Sandstone Needle#38(T), Island#23(T)(new), Land's Edge#26(new)] hand=[Treasure Hunt] float={U} life=20  
  board: board=[Sandstone Needle#37, Saprazzan Skerry#42, Sandstone Needle#38] hand=[Island, Island, Frostboil Snarl, Cascade Bluffs, Fiery Islet, Ferrous Lake, Treasure Hunt, Cascade Bluffs] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Treasure Hunt/Treasure Hunt.txt' --profile 'decks/Treasure Hunt/Treasure Hunt.profile.json' --games 1 --seed 7310007 --game-index 6`
- **treasure_hunt** x8 -- T4 m1 `{land=Island + retrace:Throes of Chaos}`  
  keeps Island untapped -- by paying pay1[Sandstone Needle#37:R Sandstone Needle#38:R]; the engine ended board=[Saprazzan Skerry#42, Sandstone Needle#38(T), Island#23(T)(new)] hand=[Frostboil Snarl, Cascade Bluffs, Fiery Islet, Ferrous Lake, Cascade Bluffs, Treasure Hunt, Steam Vents, Ferrous Lake, Temple of Epiphany, Land's Edge] float={R} life=20  
  board: board=[Sandstone Needle#37, Saprazzan Skerry#42, Sandstone Needle#38] hand=[Island, Island, Frostboil Snarl, Cascade Bluffs, Fiery Islet, Ferrous Lake, Treasure Hunt, Cascade Bluffs] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Treasure Hunt/Treasure Hunt.txt' --profile 'decks/Treasure Hunt/Treasure Hunt.profile.json' --games 1 --seed 7310007 --game-index 6`
- **selesnya_lifegain** x7 -- T3 m1 `{land=Horizon Canopy + cast:Blossoming Bogbeast}`  
  keeps Brushland untapped -- by paying pay1[Brushland#17:C Priest of Titania#52:G Horizon Canopy#42:G]; the engine ended board=[Brushland#17(T), Fyndhorn Elves#36, Brushland#18(T), Priest of Titania#52(T), Llanowar Elves#44, Horizon Canopy#42(T)(new), Blossoming Bogbeast#9(new)] hand=[Craterhoof Behemoth, Branchloft Pathway] float={G} life=17  
  board: board=[Brushland#17, Fyndhorn Elves#36, Brushland#18, Priest of Titania#52, Llanowar Elves#44] hand=[Blossoming Bogbeast, Craterhoof Behemoth, Branchloft Pathway, Horizon Canopy] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 7310014 --game-index 13`
- **keep_mana** x7 -- T8 m1 `{no land + cast:Ulamog, the Ceaseless Hunger + act:Eye of Ugin}`  
  keeps Breeding Pool untapped -- by paying pay1[Simic Growth Chamber#53:G Forest#24:G Forest#21:G keep-floating {G}{C}{C}{C}{C}{C}{C}] ; pay2[(float only)]; the engine ended board=[Simic Growth Chamber#53(T), Breeding Pool#6(T), Breeding Pool#7, Eye of Ugin#15(T), Horizon Stone#28, Wilderness Reclamation#58, Breeding Pool#8, Emrakul, the Aeons Torn#9, Forest#21(T), Ulamog, the Ceaseless Hunger#55(new)] hand=[Emrakul, the Aeons Torn] float=- life=13  
  board: board=[Simic Growth Chamber#53, Exploration#13, Breeding Pool#6, Breeding Pool#7, Eye of Ugin#15, Forest#24, Horizon Stone#28, Wilderness Reclamation#58, Breeding Pool#8, Emrakul, the Aeons Torn#9, Forest#21] hand=[Ulamog, the Ceaseless Hunger] float={C}{C}{C}{C}{C}{C}{C}{C}{C}{C}{C} life=13  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=8 build/Release/mtg 'decks/Keep Mana/Keep Mana.cod' --profile 'decks/Keep Mana/Keep Mana.profile.json' --games 1 --seed 7310036 --game-index 35`
- **keep_mana** x5 -- T5 m1 `{no land + cast:Wilderness Reclamation + cast:Horizon Stone + cast:Search for Tomorrow}`  
  keeps Forest untapped -- by paying pay1[(float only)] ; pay2[Forest#16:G keep-floating {G}{G}] ; pay3[Simic Growth Chamber#53:G]; the engine ended board=[Forest#16(T), Breeding Pool#8, Forest#23(T), Omnath, Locus of Mana#45, Simic Growth Chamber#53(T), Awakening#1, Horizon Stone#25(new), Forest#21(new), Breeding Pool#6(new), Wilderness Reclamation#57(new)] hand=[Ulamog, the Ceaseless Hunger] float={G} life=13  
  board: board=[Forest#16, Breeding Pool#8, Forest#23, Omnath, Locus of Mana#45, Simic Growth Chamber#53, Awakening#1] hand=[Wilderness Reclamation, Ulamog, the Ceaseless Hunger, Horizon Stone, Breeding Pool, Search for Tomorrow] float={G}{G}{G}{G}{G}{G}{G}{G}{G} life=15  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Keep Mana/Keep Mana.cod' --profile 'decks/Keep Mana/Keep Mana.profile.json' --games 1 --seed 7310032 --game-index 31`
- **keep_mana** x5 -- T5 m1 `{no land + cast:Horizon Stone + cast:Search for Tomorrow}`  
  keeps Forest untapped -- by paying pay1[(float only)] ; pay2[Forest#16:G keep-floating {G}{G}] ; pay3[Simic Growth Chamber#53:G]; the engine ended board=[Forest#16(T), Breeding Pool#8, Forest#23(T), Omnath, Locus of Mana#45, Simic Growth Chamber#53(T), Awakening#1, Horizon Stone#25(new), Forest#21(new), Breeding Pool#6(new), Wilderness Reclamation#57(new)] hand=[Ulamog, the Ceaseless Hunger] float={G} life=13  
  board: board=[Forest#16, Breeding Pool#8, Forest#23, Omnath, Locus of Mana#45, Simic Growth Chamber#53, Awakening#1] hand=[Wilderness Reclamation, Ulamog, the Ceaseless Hunger, Horizon Stone, Breeding Pool, Search for Tomorrow] float={G}{G}{G}{G}{G}{G}{G}{G}{G} life=15  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Keep Mana/Keep Mana.cod' --profile 'decks/Keep Mana/Keep Mana.profile.json' --games 1 --seed 7310032 --game-index 31`
- **treasure_hunt** x5 -- T4 m1 `{land=Cascade Bluffs + cast:Treasure Hunt}`  
  keeps Reliquary Tower untapped -- by paying pay1[Sandstone Needle#37:R Ferrous Lake#7:UR] ; pay2[Cascade Bluffs#2:UU]; the engine ended board=[Ferrous Lake#7(T), Reliquary Tower#31(T), Cascade Bluffs#2(T)(new)] hand=[Frostboil Snarl, Thundering Falls, Fiery Islet, Saprazzan Skerry, Frostboil Snarl, Island, Fiery Islet, Reliquary Tower, Frostboil Snarl, Lonely Sandbar, Sandstone Needle, Temple of Epiphany, Steam Vents, Reliquary Tower, Fiery Islet, Thundering Falls, Frostboil Snarl, Island, Steam Vents, Island, Forgotten Cave, Ferrous Lake, Sandstone Needle, Cascade Bluffs, Cascade Bluffs, Cascade Bluffs, Ferrous Lake, Saprazzan Skerry, Temple of Epiphany, Treasure Hunt] float={R} life=20  
  board: board=[Sandstone Needle#37, Ferrous Lake#7, Reliquary Tower#31] hand=[Cascade Bluffs, Frostboil Snarl, Thundering Falls, Fiery Islet, Saprazzan Skerry, Frostboil Snarl, Island, Fiery Islet, Reliquary Tower, Frostboil Snarl, Lonely Sandbar, Sandstone Needle, Temple of Epiphany, Steam Vents, Reliquary Tower, Fiery Islet, Thundering Falls, Frostboil Snarl, Island, Steam Vents, Island, Forgotten Cave,  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Treasure Hunt/Treasure Hunt.txt' --profile 'decks/Treasure Hunt/Treasure Hunt.profile.json' --games 1 --seed 7310039 --game-index 38`
- **treasure_hunt** x5 -- T4 m1 `{land=Frostboil Snarl + cast:Treasure Hunt}`  
  keeps Reliquary Tower untapped -- by paying pay1[Sandstone Needle#37:R Ferrous Lake#7:UR] ; pay2[Frostboil Snarl#19:U]; the engine ended board=[Ferrous Lake#7(T), Reliquary Tower#31(T), Frostboil Snarl#19(T)(new)] hand=[Cascade Bluffs, Thundering Falls, Fiery Islet, Saprazzan Skerry, Frostboil Snarl, Island, Fiery Islet, Reliquary Tower, Frostboil Snarl, Lonely Sandbar, Sandstone Needle, Temple of Epiphany, Steam Vents, Reliquary Tower, Fiery Islet, Thundering Falls, Frostboil Snarl, Island, Steam Vents, Island, Forgotten Cave, Ferrous Lake, Sandstone Needle, Cascade Bluffs, Cascade Bluffs, Cascade Bluffs, Ferrous Lake, Saprazzan Skerry, Temple of Epiphany, Treasure Hunt] float={R} life=20  
  board: board=[Sandstone Needle#37, Ferrous Lake#7, Reliquary Tower#31] hand=[Cascade Bluffs, Frostboil Snarl, Thundering Falls, Fiery Islet, Saprazzan Skerry, Frostboil Snarl, Island, Fiery Islet, Reliquary Tower, Frostboil Snarl, Lonely Sandbar, Sandstone Needle, Temple of Epiphany, Steam Vents, Reliquary Tower, Fiery Islet, Thundering Falls, Frostboil Snarl, Island, Steam Vents, Island, Forgotten Cave,  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Treasure Hunt/Treasure Hunt.txt' --profile 'decks/Treasure Hunt/Treasure Hunt.profile.json' --games 1 --seed 7310039 --game-index 38`
- **treasure_hunt** x5 -- T4 m1 `{land=Fiery Islet + cast:Treasure Hunt}`  
  keeps Reliquary Tower untapped -- by paying pay1[Sandstone Needle#37:R Ferrous Lake#7:UR] ; pay2[Fiery Islet#12:U]; the engine ended board=[Ferrous Lake#7(T), Reliquary Tower#31(T), Fiery Islet#12(T)(new)] hand=[Cascade Bluffs, Frostboil Snarl, Thundering Falls, Saprazzan Skerry, Frostboil Snarl, Island, Fiery Islet, Reliquary Tower, Frostboil Snarl, Lonely Sandbar, Sandstone Needle, Temple of Epiphany, Steam Vents, Reliquary Tower, Fiery Islet, Thundering Falls, Frostboil Snarl, Island, Steam Vents, Island, Forgotten Cave, Ferrous Lake, Sandstone Needle, Cascade Bluffs, Cascade Bluffs, Cascade Bluffs, Ferrous Lake, Saprazzan Skerry, Temple of Epiphany, Treasure Hunt] float={R} life=19  
  board: board=[Sandstone Needle#37, Ferrous Lake#7, Reliquary Tower#31] hand=[Cascade Bluffs, Frostboil Snarl, Thundering Falls, Fiery Islet, Saprazzan Skerry, Frostboil Snarl, Island, Fiery Islet, Reliquary Tower, Frostboil Snarl, Lonely Sandbar, Sandstone Needle, Temple of Epiphany, Steam Vents, Reliquary Tower, Fiery Islet, Thundering Falls, Frostboil Snarl, Island, Steam Vents, Island, Forgotten Cave,  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Treasure Hunt/Treasure Hunt.txt' --profile 'decks/Treasure Hunt/Treasure Hunt.profile.json' --games 1 --seed 7310039 --game-index 38`
- **treasure_hunt** x5 -- T4 m1 `{land=Island + cast:Treasure Hunt}`  
  keeps Reliquary Tower untapped -- by paying pay1[Sandstone Needle#37:R Ferrous Lake#7:UR] ; pay2[Island#21:U]; the engine ended board=[Ferrous Lake#7(T), Reliquary Tower#31(T), Island#21(T)(new)] hand=[Cascade Bluffs, Frostboil Snarl, Thundering Falls, Fiery Islet, Saprazzan Skerry, Frostboil Snarl, Fiery Islet, Reliquary Tower, Frostboil Snarl, Lonely Sandbar, Sandstone Needle, Temple of Epiphany, Steam Vents, Reliquary Tower, Fiery Islet, Thundering Falls, Frostboil Snarl, Island, Steam Vents, Island, Forgotten Cave, Ferrous Lake, Sandstone Needle, Cascade Bluffs, Cascade Bluffs, Cascade Bluffs, Ferrous Lake, Saprazzan Skerry, Temple of Epiphany, Treasure Hunt] float={R} life=20  
  board: board=[Sandstone Needle#37, Ferrous Lake#7, Reliquary Tower#31] hand=[Cascade Bluffs, Frostboil Snarl, Thundering Falls, Fiery Islet, Saprazzan Skerry, Frostboil Snarl, Island, Fiery Islet, Reliquary Tower, Frostboil Snarl, Lonely Sandbar, Sandstone Needle, Temple of Epiphany, Steam Vents, Reliquary Tower, Fiery Islet, Thundering Falls, Frostboil Snarl, Island, Steam Vents, Island, Forgotten Cave,  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Treasure Hunt/Treasure Hunt.txt' --profile 'decks/Treasure Hunt/Treasure Hunt.profile.json' --games 1 --seed 7310039 --game-index 38`
- ... 82 more signatures in flags.jsonl

