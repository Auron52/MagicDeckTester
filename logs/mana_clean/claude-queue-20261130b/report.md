# Mana-clean gate `claude-queue-20261130b`

Mana-clean gate run: 5 decks, games (seed 30000000 + game index) treefolk 0-4999, landfall_elementals 17000-21999, bruna 61000-65999, fungus 100000-104999, jumbo_cactuar 130000-134999; src `97a96663e8cc`, binary `build/PGO/mtg`, `MTG_MANA_ORACLE=2`. ISSUE classes: ENUM-GAP, APPLY-DROP, APPLY-DROP-ORDER, DOMINATED-CREATURE, DOMINATED-ONESHOT, DOMINATED-HASTE, DOMINATED-OTHER, ORACLE-GAP, UNMODELED, CAPPED, CAPPED-DECISION (disclosed, not failed: DOMINATED-LIFE). The sections below the verdict table read only the first 5000 whole flag lines per deck and class; the table's counts are exact.

## Verdict per deck

| deck | games | verdict | issues | ENUM-GAP | APPLY-DROP | APPLY-DROP-ORDER | DOMINATED-CREATURE | DOMINATED-LIFE | ORACLE-GAP | UNMODELED | CAPPED | CAPPED-DECISION | PHANTOM | CONTINUATION-DIFFERS | DROP-COVERED | DOMINATED-LAND | HIDDEN-INFO |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| treefolk | 5000 | clean | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 1624 | 0 | 108 | 1179 | 0 |
| landfall_elementals | 5000 | issues | 127745 | 0 | 1627 | 69 | 8 | 8036 | 1034 | 67 | 104 | 124836 | 140 | 2782 | 8303 | 84145 | 6 |
| bruna | 5000 | issues | 1159 | 28 | 381 | 76 | 620 | 0 | 54 | 0 | 0 | 0 | 7224 | 683 | 2324 | 5113 | 0 |
| fungus | 5000 | issues | 405 | 220 | 6 | 14 | 124 | 109 | 13 | 0 | 28 | 0 | 2455 | 361 | 378 | 692 | 0 |
| jumbo_cactuar | 5000 | issues | 443 | 171 | 21 | 5 | 174 | 0 | 72 | 0 | 0 | 0 | 9073 | 650 | 223 | 158230 | 1 |

**MISS = 3544, ORACLE-GAP = 1173.** Play identity with the oracle off: byte-identical.

```
=== MANA ORACLE leftover fold: tables=15328376 folded=55265806 checked=0 mismatch=0 conflicts=0 spills=0 ===
=== MANA ORACLE pay-table memo: lookups=27727056 hits=12852564 kept=5135488 budget_full=625040 checked=0 mismatch=0 ===
=== MANA ORACLE: decisions=87650 plans=971819 skipped=0 applies=131436455 frontiers=86142872 pruned=56487975 options=120554833 engine_drops=4585 gate_rejects=1395469(checked 1395469, skipped 0) MISS=473 ORACLE-GAP=13 UNMODELED=0 CAPPED=28 ms=7934958 ===
=== MANA ORACLE classes: ORACLE-GAP=13 ENUM-GAP=220 APPLY-DROP=6 APPLY-DROP-ORDER=14 PHANTOM=4079 DOMINATED-CREATURE=124 DOMINATED-LIFE=109 DOMINATED-LAND=1871 CONTINUATION-DIFFERS=361 DROP-COVERED=486 CAPPED=28 ===
=== MANA ORACLE enum-gap rejections: noop=2 hidden=0 host_blind=30 cont_land=0 provider=0 ===
=== MANA ORACLE hit-only cuts: 14226859 unpayable-payment subtrees not built ===
=== MANA ORACLE order fold: 2264 order variants are an earlier order's apply (trailing activations) ===
=== MANA ORACLE goal fold: 966506 plans, 72080 frontiers not expanded, 8 plans realised again in full, 0 checked ===
=== MANA ORACLE board memory: 25 searches capped by MTG_MANA_ORACLE_BOARD_MB, 58136465 pruned frontier boards and 0 hit-only outcome boards given back early ===
=== MANA ORACLE shared boards: 8469811 outcome boards held for 38483853 outcomes (30014042 shared); 0 share checks ===
=== MANA ORACLE capped-plan escalation: 7433 retried, 7405 finished ===
=== MANA ORACLE unmodeled: 7225 x gate-rejected loop / combo variant (not driven) ===
=== MANA ORACLE rollback census: lost=240 depth0=0 depth1=0 depth2=1 depth3+=3 inconsistent=0 capped=2 unfaithful=0 no-failed-payment=0 unmodeled=0 reorder=14 off-menu=220 need_in_plan=0 need_later=6 pay_rollback_rescued=0/6 ===
```

## Per deck

| deck | decisions | plans | ENUM-GAP | APPLY-DROP | APPLY-DROP-ORDER | DOMINATED-CREATURE | ORACLE-GAP | UNMODELED | CAPPED | CAPPED-DECISION |
|---|---|---|---|---|---|---|---|---|---|---|
| treefolk | 47437 | 693159 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| landfall_elementals | 38159 | 1417273 | 0 | 1627 | 69 | 8 | 1034 | 67 | 104 | 5000 |
| bruna | 43265 | 380267 | 28 | 381 | 76 | 620 | 54 | 0 | 0 | 0 |
| fungus | 40213 | 278660 | 220 | 6 | 14 | 124 | 13 | 0 | 28 | 0 |
| jumbo_cactuar | 35712 | 707348 | 171 | 21 | 5 | 174 | 72 | 0 | 0 | 0 |

## Rollback census

_Lost lines: APPLY-DROP split by DEPTH -- how many of the engine's mana decisions before the failing payment must be re-made (0 = the failing payment itself had a way; 1 = the payment before it, i.e. a one-step rollback); reorder = only another cast order pays (APPLY-DROP-ORDER); off-menu = a mana gate kept it off the menu (ENUM-GAP). rescued = MTG_PAY_ROLLBACK forced on recovers the APPLY-DROP; need-later = a lost action the plan did not declare; unmodeled = every paying line rests on an engine mana choice the oracle does not drive (no depth)._

| deck | depth1 | depth2 | depth3+ | capped | reorder | off-menu | rescued | need-later |
|---|---|---|---|---|---|---|---|---|
| landfall_elementals | 1338 | 285 | 4 | 0 | 69 | 0 | 173 | 140 |
| bruna | 253 | 100 | 24 | 4 | 76 | 28 | 15 | 73 |
| fungus | 0 | 1 | 3 | 2 | 14 | 220 | 0 | 6 |
| jumbo_cactuar | 11 | 3 | 7 | 0 | 5 | 171 | 0 | 16 |

## ENUM-GAP (419 flags, 302 signatures)

_a mana gate kept this plan off the menu, yet an order and payment realise it, reaching a board no menu entry reaches._

- **jumbo_cactuar** x17 -- T4 m1 `{land=Forest + cast:Tooth and Nail + cast:Finale of Devastation(x3)}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Forest#10:G] ; pay2[Forest#11:G Forest#12:G Arbor Elf#1:G]  
  board: board=[Forest#10, Utopia Sprawl#49@10, Forest#11, Wild Growth#57@10, Wild Growth#58@10, Utopia Sprawl#50@10, Surrak and Goreclaw#43] hand=[Tooth and Nail, Finale of Devastation, Forest] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Jumbo Cactuar/Jumbo Cactuar.cod' --profile 'decks/Jumbo Cactuar/Jumbo Cactuar.profile.json' --games 1 --seed 30133956 --game-index 133956`
- **jumbo_cactuar** x13 -- T4 m1 `{no land + cast:Finale of Devastation(x1) + cast:Tooth and Nail}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Voyaging Satyr#55:G] ; pay2[Forest#18:G Forest#27:G Arbor Elf#3:G]  
  board: board=[Forest#18, Utopia Sprawl#51@18, Forest#27, Wild Growth#57@18, Voyaging Satyr#55, Surrak and Goreclaw#44] hand=[Finale of Devastation, Tooth and Nail, Utopia Sprawl] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Jumbo Cactuar/Jumbo Cactuar.cod' --profile 'decks/Jumbo Cactuar/Jumbo Cactuar.profile.json' --games 1 --seed 30130188 --game-index 130188`
- **jumbo_cactuar** x11 -- T4 m1 `{land=Forest + cast:Tooth and Nail + cast:Finale of Devastation(x2)}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Forest#10:G] ; pay2[Forest#12:G Arbor Elf#1:G]  
  board: board=[Forest#10, Utopia Sprawl#49@10, Forest#11, Wild Growth#57@10, Wild Growth#58@10, Utopia Sprawl#50@10, Surrak and Goreclaw#43] hand=[Tooth and Nail, Finale of Devastation, Forest] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Jumbo Cactuar/Jumbo Cactuar.cod' --profile 'decks/Jumbo Cactuar/Jumbo Cactuar.profile.json' --games 1 --seed 30133956 --game-index 133956`
- **jumbo_cactuar** x11 -- T4 m1 `{no land + cast:Tooth and Nail + cast:Finale of Devastation(x2)}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Forest#10:G] ; pay2[Forest#11:G Arbor Elf#1:G]  
  board: board=[Forest#10, Utopia Sprawl#49@10, Forest#11, Wild Growth#57@10, Wild Growth#58@10, Utopia Sprawl#50@10, Surrak and Goreclaw#43] hand=[Tooth and Nail, Finale of Devastation, Forest] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Jumbo Cactuar/Jumbo Cactuar.cod' --profile 'decks/Jumbo Cactuar/Jumbo Cactuar.profile.json' --games 1 --seed 30133956 --game-index 133956`
- **jumbo_cactuar** x8 -- T5 m1 `{no land + cast:Chariot of Victory + cast:Finale of Devastation(x10) + cast:Voyaging Satyr}`  
  a mana gate kept this plan off the menu, but casting Voyaging Satyr > Finale of Devastation > Chariot of Victory pays every action with pay1[Voyaging Satyr#56:G] ; pay2[Forest#14:G Arbor Elf#2:G Arbor Elf#1:G] ; pay3[Voyaging Satyr#53:G]  
  board: board=[Forest#14, Arbor Elf#2, Voyaging Satyr#56, Chariot of Victory#6, Utopia Sprawl#52@14, Arbor Elf#1, Overgrowth#39@14] hand=[Chariot of Victory, Finale of Devastation, Voyaging Satyr] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Jumbo Cactuar/Jumbo Cactuar.cod' --profile 'decks/Jumbo Cactuar/Jumbo Cactuar.profile.json' --games 1 --seed 30133970 --game-index 133970`
- **jumbo_cactuar** x7 -- T4 m1 `{no land + cast:Tooth and Nail + cast:Finale of Devastation(x2) + cast:Overgrowth@14}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Arbor Elf#3:G] ; pay2[Forest#14:G] ; pay3[Forest#26:G Arbor Elf#4:G]  
  board: board=[Forest#14, Arbor Elf#3, Forest#26, Overgrowth#40@14, Surrak and Goreclaw#43] hand=[Tooth and Nail, Forest, Finale of Devastation, Overgrowth] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Jumbo Cactuar/Jumbo Cactuar.cod' --profile 'decks/Jumbo Cactuar/Jumbo Cactuar.profile.json' --games 1 --seed 30132643 --game-index 132643`
- **jumbo_cactuar** x7 -- T4 m1 `{land=Forest + cast:Tooth and Nail + cast:Finale of Devastation(x1)}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Forest#10:G] ; pay2[Arbor Elf#1:G]  
  board: board=[Forest#10, Utopia Sprawl#49@10, Forest#11, Wild Growth#57@10, Wild Growth#58@10, Utopia Sprawl#50@10, Surrak and Goreclaw#43] hand=[Tooth and Nail, Finale of Devastation, Forest] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Jumbo Cactuar/Jumbo Cactuar.cod' --profile 'decks/Jumbo Cactuar/Jumbo Cactuar.profile.json' --games 1 --seed 30133956 --game-index 133956`
- **jumbo_cactuar** x7 -- T4 m1 `{no land + cast:Tooth and Nail + cast:Finale of Devastation(x1)}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Forest#10:G] ; pay2[Arbor Elf#1:G]  
  board: board=[Forest#10, Utopia Sprawl#49@10, Forest#11, Wild Growth#57@10, Wild Growth#58@10, Utopia Sprawl#50@10, Surrak and Goreclaw#43] hand=[Tooth and Nail, Finale of Devastation, Forest] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Jumbo Cactuar/Jumbo Cactuar.cod' --profile 'decks/Jumbo Cactuar/Jumbo Cactuar.profile.json' --games 1 --seed 30133956 --game-index 133956`
- **bruna** x4 -- T3 m1 `{no land + cast:Glittering Wish}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Forest#30:G Skycloud Expanse#54:WU]  
  board: board=[Skycloud Expanse#54, Forest#30, Wild Growth#60@54] hand=[Bruna, Light of Alabaster, Somberwald Sage, Mother of Runes, Glittering Wish] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Bruna/Bruna.cod' --profile 'decks/Bruna/Bruna.profile.json' --games 1 --seed 30061658 --game-index 61658`
- **jumbo_cactuar** x4 -- T4 m1 `{no land + cast:Tooth and Nail + cast:Finale of Devastation(x1) + cast:Overgrowth@14}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Arbor Elf#3:G] ; pay2[Forest#14:G] ; pay3[Arbor Elf#4:G]  
  board: board=[Forest#14, Arbor Elf#3, Forest#26, Overgrowth#40@14, Surrak and Goreclaw#43] hand=[Tooth and Nail, Forest, Finale of Devastation, Overgrowth] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Jumbo Cactuar/Jumbo Cactuar.cod' --profile 'decks/Jumbo Cactuar/Jumbo Cactuar.profile.json' --games 1 --seed 30132643 --game-index 132643`
- **jumbo_cactuar** x3 -- T3 m1 `{no land + cast:Chariot of Victory + cast:Chariot of Victory + cast:Arbor Elf + equip:Chariot of Victory + equip:Chariot of Victory}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Voyaging Satyr#53:G] ; pay2[Forest#11:G] ; pay3[Forest#10:G] ; pay4[Arbor Elf#1:G] ; pay5[(float only)]  
  board: board=[Forest#10, Utopia Sprawl#49@10, Forest#11, Utopia Sprawl#50@10, Voyaging Satyr#53] hand=[Chariot of Victory, Chariot of Victory, Green Sun's Zenith, Jumbo Cactuar, Arbor Elf] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Jumbo Cactuar/Jumbo Cactuar.cod' --profile 'decks/Jumbo Cactuar/Jumbo Cactuar.profile.json' --games 1 --seed 30131765 --game-index 131765`
- **jumbo_cactuar** x3 -- T4 m1 `{no land + cast:Tooth and Nail + cast:Finale of Devastation(x1) + cast:Overgrowth@14}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Arbor Elf#3:G] ; pay2[Forest#14:G] ; pay3[Arbor Elf#4:G] ; pay4[Forest#25:G] ; pay5[Arbor Elf#2:G]  
  board: board=[Forest#14, Arbor Elf#3, Forest#26, Overgrowth#40@14, Surrak and Goreclaw#43] hand=[Tooth and Nail, Forest, Finale of Devastation, Overgrowth] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Jumbo Cactuar/Jumbo Cactuar.cod' --profile 'decks/Jumbo Cactuar/Jumbo Cactuar.profile.json' --games 1 --seed 30132643 --game-index 132643`
- ... 290 more signatures in flags.jsonl

## APPLY-DROP (2035 flags, 354 signatures)

_the menu offers the plan; the engine's payment drops an action that a legal payment pays._

- **landfall_elementals** x84 -- T3 m1 `{land=Forest + cast:Akoum Hellhound + cast:Risen Reef + cast:Flamekin Harbinger}`  
  engine dropped [cast Flamekin Harbinger]; every action pays with pay1[Smokebraider#48:*(Elemental-only)] ; pay2[Island#26:U Forest#17:G] ; pay3[Mountain#32:R] || ROLLBACK depth1: keep the engine's first 1 mana decision, re-make the rest (decision #3 is the payment that failed) and every action pays: pay1[(the engine's own)] ; pay2[Forest#17:G Island#26:U Smokebraider#48:*(Elemental-only)] ; pay3[(float only)]; MTG_PAY_ROLLBACK (forced on) does not recover it  
  board: board=[Mountain#32, Island#26, Smokebraider#48] hand=[Akoum Hellhound, Fury, Forest, Risen Reef, Flamekin Harbinger, Aether Vial] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30018532 --game-index 18532`
- **landfall_elementals** x66 -- T4 m1 `{land=Island + cast:Akoum Hellhound + cast:Mossborn Hydra + cast:Flamekin Harbinger}`  
  engine dropped [cast Flamekin Harbinger]; every action pays with pay1[Smokebraider#49:*(Elemental-only)] ; pay2[Forest#19:G Forest#18:G] ; pay3[Mountain#32:R], reaching a board the menu's other order of these actions does not (Island#26 tapped by engine only; Akoum Hellhound#5 pump differs; Mossborn Hydra#29 counters engine{0:1,} oracle{0:2,}; Flamekin Harbinger#13 only in engine; hand cards differ; library size differs; spells cast differs; float engine - oracle -) || ROLLBACK depth2: keep the engine's first 0 mana decisions, re-make the rest (decision #3 is the payment that failed) and every action pays: pay1[Smokebraider#49:*(Elemental-only)] ; pay2[Forest#19:G Forest#18:G] ; pay3[Mountai  
  board: board=[Mountain#32, Forest#19, Smokebraider#49, Forest#18, Risen Reef#43] hand=[Akoum Hellhound, Mossborn Hydra, Flamekin Harbinger, Island] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30020276 --game-index 20276`
- **landfall_elementals** x42 -- T5 m1 `{land=Terramorphic Expanse + cast:Akoum Hellhound + cast:Risen Reef + act:Myriad Landscape(x1)}`  
  engine dropped [cast Risen Reef]; every action pays with pay1[Mountain#33:R Forest#18:G] ; pay2[Mountain#32:R] ; pay3[Mountain#34:R Smokebraider#50:*(Elemental-only)], reaching a board the menu's other order of these actions does not (Mossborn Hydra#31 counters engine{0:32,} oracle{0:16,}; Akoum Hellhound#6 pump differs; Terramorphic Expanse#55 only in engine; Forest#17 only in engine; Island#26 only in engine; Unclaimed Territory#59 only in oracle; Unclaimed Territory#56 only in oracle; hand size differs; library order differs at 0; float engine - oracle -) || ROLLBACK depth1: keep the engine's first 1 mana decision, re-make the rest (decision #3 is the payment that failed) and every action  
  board: board=[Mountain#33, Flamekin Harbinger#14, Forest#18, Myriad Landscape#38, Smokebraider#50, Mountain#32, Risen Reef#41, Mountain#34, Mossborn Hydra#31] hand=[Akoum Hellhound, Risen Reef, Terramorphic Expanse] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30020673 --game-index 20673`
- **landfall_elementals** x37 -- T5 m1 `{no land + cast:Fulminator Mage + cast:Flamekin Harbinger}`  
  engine dropped [cast Flamekin Harbinger]; every action pays with pay1[Myriad Landscape#39:C Smokebraider#49:*(Elemental-only)] ; pay2[Secluded Courtyard#46:R(creature-only)] || ROLLBACK depth1: keep the engine's first 0 mana decisions, re-make the rest (decision #2 is the payment that failed) and every action pays: pay1[Myriad Landscape#39:C Smokebraider#49:*(Elemental-only)] ; pay2[Secluded Courtyard#46:R(creature-only)]; MTG_PAY_ROLLBACK (forced on) does not recover it  
  board: board=[Secluded Courtyard#46, Forest#17, Smokebraider#49, Risen Reef#40, Akoum Hellhound#4, Akoum Hellhound#7, Myriad Landscape#39] hand=[Brushfire Elemental, Brushfire Elemental, Fulminator Mage, Mossborn Hydra, Flamekin Harbinger] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30020745 --game-index 20745`
- **landfall_elementals** x36 -- T4 m1 `{no land + cast:Flamekin Harbinger + cast:Brushfire Elemental + cast:Akoum Hellhound + cast:Aether Vial}`  
  engine dropped [cast Akoum Hellhound]; every action pays with pay1[Smokebraider#48:*(Elemental-only)] ; pay2[Forest#17:G] ; pay3[Mountain#32:R] ; pay4[Myriad Landscape#39:C] || ROLLBACK depth1: keep the engine's first 1 mana decision, re-make the rest (decision #3 is the payment that failed) and every action pays: pay1[(the engine's own)] ; pay2[Forest#17:G Smokebraider#48:*(Elemental-only)] ; pay3[(float only)] ; pay4[Myriad Landscape#39:C]; MTG_PAY_ROLLBACK (forced on) does not recover it  
  board: board=[Mountain#32, Flamekin Harbinger#13, Forest#17, Smokebraider#48, Risen Reef#40, Akoum Hellhound#4, Myriad Landscape#39] hand=[Flamekin Harbinger, Brushfire Elemental, Akoum Hellhound, Akoum Hellhound, Aether Vial] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30021044 --game-index 21044`
- **landfall_elementals** x33 -- T4 m1 `{no land + cast:Akoum Hellhound + cast:Mossborn Hydra + cast:Flamekin Harbinger}`  
  engine dropped [cast Flamekin Harbinger]; every action pays with pay1[Smokebraider#49:*(Elemental-only)] ; pay2[Forest#19:G Forest#18:G] ; pay3[Mountain#32:R] || ROLLBACK depth2: keep the engine's first 0 mana decisions, re-make the rest (decision #3 is the payment that failed) and every action pays: pay1[Smokebraider#49:*(Elemental-only)] ; pay2[Forest#19:G Forest#18:G] ; pay3[Mountain#32:R]; MTG_PAY_ROLLBACK (forced on) does not recover it  
  board: board=[Mountain#32, Forest#19, Smokebraider#49, Forest#18, Risen Reef#43] hand=[Akoum Hellhound, Mossborn Hydra, Flamekin Harbinger, Island] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30020276 --game-index 20276`
- **landfall_elementals** x33 -- T7 m1 `{no land + cast:Brushfire Elemental + cast:Flamekin Harbinger + vial:Risen Reef}`  
  engine dropped [cast Flamekin Harbinger]; every action pays with pay1[Forest#17:G Smokebraider#48:*(Elemental-only)] ; pay2[(float only)] || ROLLBACK depth1: keep the engine's first 0 mana decisions, re-make the rest (decision #2 is the payment that failed) and every action pays: pay1[Forest#17:G Smokebraider#48:*(Elemental-only)] ; pay2[(float only)]; MTG_PAY_ROLLBACK (forced on) does not recover it  
  board: board=[Forest#17, Island#26, Aether Vial#1, Flamekin Harbinger#13, Smokebraider#48] hand=[Brushfire Elemental, Foundation Breaker, Brushfire Elemental, Fulminator Mage, Flamekin Harbinger, Akoum Hellhound, Risen Reef, Flamekin Harbinger] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=7 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30021017 --game-index 21017`
- **landfall_elementals** x31 -- T5 m1 `{land=Forest + cast:Mossborn Hydra + cast:Flamekin Harbinger + cast:Mossborn Hydra + cast:Brushfire Elemental}`  
  engine dropped [cast Flamekin Harbinger]; every action pays with pay1[Forest#19:G Gruul Turf#24:R] ; pay2[Mountain#34:R Smokebraider#49:*(Elemental-only)] ; pay3[Mountain#35:R Forest#18:G] ; pay4[Unclaimed Territory#59:R(creature-only)], reaching a board the menu's other order of these actions does not (Mossborn Hydra#29 counters engine{0:16,} oracle{0:8,}; Brushfire Elemental#8 pump differs; Unclaimed Territory#58 only in engine; Unclaimed Territory#57 only in engine; Secluded Courtyard#46 only in engine; Mountain#32 only in oracle; hand size differs; graveyard size differs; library size differs; spells cast differs; float engine - oracle -) || ROLLBACK depth1: keep the engine's first 2 man  
  board: board=[Unclaimed Territory#59, Smokebraider#49, Risen Reef#42, Mountain#34, Forest#19, Risen Reef#41, Fulminator Mage#21, Gruul Turf#24, Mountain#35] hand=[Akoum Hellhound, Forest, Mossborn Hydra, Flamekin Harbinger, Mossborn Hydra, Secluded Courtyard, Brushfire Elemental] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30020795 --game-index 20795`
- **landfall_elementals** x30 -- T3 m1 `{land=Forest + cast:Flamekin Harbinger + cast:Risen Reef + cast:Flamekin Harbinger}`  
  engine dropped [cast Flamekin Harbinger]; every action pays with pay1[Smokebraider#49:*(Elemental-only)] ; pay2[Forest#18:G Forest#17:G] ; pay3[Mountain#34:R] || ROLLBACK depth2: keep the engine's first 0 mana decisions, re-make the rest (decision #3 is the payment that failed) and every action pays: pay1[Smokebraider#49:*(Elemental-only)] ; pay2[Forest#18:G Forest#17:G] ; pay3[Mountain#34:R]; MTG_PAY_ROLLBACK (forced on) does not recover it  
  board: board=[Mountain#34, Forest#18, Smokebraider#49] hand=[Flamekin Harbinger, Risen Reef, Flamekin Harbinger, Forest] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30018106 --game-index 18106`
- **landfall_elementals** x28 -- T3 m1 `{no land + cast:Flamekin Harbinger + cast:Brushfire Elemental + cast:Akoum Hellhound}`  
  engine dropped [cast Akoum Hellhound]; every action pays with pay1[Smokebraider#48:*(Elemental-only)] ; pay2[Forest#17:G] ; pay3[Mountain#32:R] || ROLLBACK depth1: keep the engine's first 1 mana decision, re-make the rest (decision #3 is the payment that failed) and every action pays: pay1[(the engine's own)] ; pay2[Forest#17:G Smokebraider#48:*(Elemental-only)] ; pay3[(float only)]; MTG_PAY_ROLLBACK (forced on) does not recover it  
  board: board=[Mountain#32, Flamekin Harbinger#13, Forest#17, Smokebraider#48] hand=[Flamekin Harbinger, Brushfire Elemental, Risen Reef, Akoum Hellhound, Akoum Hellhound] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30021044 --game-index 21044`
- **landfall_elementals** x28 -- T4 m1 `{no land + cast:Akoum Hellhound + cast:Risen Reef + cast:Flamekin Harbinger}`  
  engine dropped [cast Flamekin Harbinger]; every action pays with pay1[Smokebraider#49:*(Elemental-only)] ; pay2[Waterlogged Grove#60:G Forest#17:G] ; pay3[Mountain#34:R] || ROLLBACK depth1: keep the engine's first 1 mana decision, re-make the rest (decision #3 is the payment that failed) and every action pays: pay1[(the engine's own)] ; pay2[Forest#17:G Waterlogged Grove#60:U Smokebraider#49:*(Elemental-only)] ; pay3[(float only)]; MTG_PAY_ROLLBACK (forced on) does not recover it  
  board: board=[Mountain#34, Flamekin Harbinger#14, Waterlogged Grove#60, Smokebraider#49, Risen Reef#43, Forest#17] hand=[Akoum Hellhound, Risen Reef, Flamekin Harbinger] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30021288 --game-index 21288`
- **landfall_elementals** x26 -- T5 m1 `{land=Myriad Landscape + cast:Akoum Hellhound + cast:Risen Reef + cast:Brushfire Elemental}`  
  engine dropped [cast Brushfire Elemental]; every action pays with pay1[Smokebraider#51:*(Elemental-only)] ; pay2[Forest#19:G Myriad Landscape#37:C] ; pay3[Mountain#34:R Forest#18:G] || ROLLBACK depth2: keep the engine's first 0 mana decisions, re-make the rest (decision #3 is the payment that failed) and every action pays: pay1[Smokebraider#51:*(Elemental-only)] ; pay2[Forest#19:G Myriad Landscape#37:C] ; pay3[Mountain#34:R Forest#18:G]; MTG_PAY_ROLLBACK (forced on) does not recover it  
  board: board=[Mountain#34, Aether Vial#2, Forest#19, Forest#18, Brushfire Elemental#10, Myriad Landscape#37, Risen Reef#41, Smokebraider#51] hand=[Myriad Landscape, Akoum Hellhound, Risen Reef, Brushfire Elemental] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30018020 --game-index 18020`
- ... 342 more signatures in flags.jsonl

## APPLY-DROP-ORDER (164 flags, 47 signatures)

_as APPLY-DROP, but the payable realisation needs a different cast order._

- **landfall_elementals** x29 -- T4 m1 `{no land + cast:Risen Reef + cast:Brushfire Elemental}`  
  engine dropped [cast Brushfire Elemental]; the order Brushfire Elemental > Risen Reef pays every action with pay1[Mountain#35:R Smokebraider#49:*(Elemental-only)] ; pay2[Island#26:U Myriad Landscape#38:C]  
  board: board=[Mountain#35, Island#26, Smokebraider#49, Mossborn Hydra#28, Aether Vial#1, Myriad Landscape#38] hand=[Risen Reef, Brushfire Elemental, Myriad Landscape] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30017629 --game-index 17629`
- **bruna** x8 -- T3 m1 `{land=Forest + cast:Glittering Wish + cast:Lightning Greaves + cast:Avacyn's Pilgrim + equip:Lightning Greaves}`  
  engine dropped [cast Lightning Greaves]; the order Avacyn's Pilgrim > Lightning Greaves > Glittering Wish > equip:Lightning Greaves@36 pays every action with pay1[Forest#27:G] ; pay2[Botanical Sanctum#12:G Avacyn's Pilgrim#3:W] ; pay3[(float only)] ; pay4[Seaside Citadel#52:G Avacyn's Pilgrim#4:W]  
  board: board=[Seaside Citadel#52, Botanical Sanctum#12, Mother of Runes#39, Avacyn's Pilgrim#3] hand=[Glittering Wish, Arcanum Wings, Lightning Greaves, Forest, Avacyn's Pilgrim] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Bruna/Bruna.cod' --profile 'decks/Bruna/Bruna.profile.json' --games 1 --seed 30063204 --game-index 63204`
- **bruna** x8 -- T3 m1 `{land=Forest + cast:Arcanum Wings@39 + cast:Lightning Greaves + cast:Avacyn's Pilgrim + equip:Lightning Greaves}`  
  engine dropped [cast Lightning Greaves]; the order Avacyn's Pilgrim > Lightning Greaves > Arcanum Wings > equip:Lightning Greaves@36 pays every action with pay1[Forest#27:G] ; pay2[Botanical Sanctum#12:G Avacyn's Pilgrim#3:W] ; pay3[(float only)] ; pay4[Seaside Citadel#52:U Avacyn's Pilgrim#4:W]  
  board: board=[Seaside Citadel#52, Botanical Sanctum#12, Mother of Runes#39, Avacyn's Pilgrim#3] hand=[Glittering Wish, Arcanum Wings, Lightning Greaves, Forest, Avacyn's Pilgrim] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Bruna/Bruna.cod' --profile 'decks/Bruna/Bruna.profile.json' --games 1 --seed 30063204 --game-index 63204`
- **bruna** x7 -- T4 m1 `{land=Forest + cast:Bruna, Light of Alabaster + cast:Troyan, Gutsy Explorer + equip:Lightning Greaves}`  
  engine dropped [cast Troyan, Gutsy Explorer]; the order Troyan, Gutsy Explorer > Bruna, Light of Alabaster > equip:Lightning Greaves@36 pays every action with pay1[Azorius Chancery#6:W Forest#27:G Seaside Citadel#52:W keep-floating {W}{W}] ; pay2[(float only)] ; pay3[Sol Ring#55:C Troyan, Gutsy Explorer#200005:G(creature-only)]  
  board: board=[Seaside Citadel#52, Wild Growth#60@52, Sol Ring#55, Lightning Greaves#36, Azorius Chancery#6] hand=[Bruna, Light of Alabaster, Colossification, Troyan, Gutsy Explorer, Forest, Colossification] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Bruna/Bruna.cod' --profile 'decks/Bruna/Bruna.profile.json' --games 1 --seed 30063220 --game-index 63220`
- **bruna** x7 -- T7 m1 `{land=Forest + cast:Bruna, Light of Alabaster + cast:Avacyn's Pilgrim + cast:Troyan, Gutsy Explorer + equip:Lightning Greaves}`  
  engine dropped [cast Troyan, Gutsy Explorer]; the order Avacyn's Pilgrim > Troyan, Gutsy Explorer > Bruna, Light of Alabaster > equip:Lightning Greaves@37 pays every action with pay1[Forest#29:G] ; pay2[Razorverge Thicket#46:G Birds of Paradise#9:U Somberwald Sage#57:W(creature-only)] ; pay3[(float only)] ; pay4[Sol Ring#55:C Troyan, Gutsy Explorer#200005:G(creature-only)]  
  board: board=[Sol Ring#55, Lightning Greaves#37, Razorverge Thicket#46, Somberwald Sage#57, Birds of Paradise#9] hand=[Bruna, Light of Alabaster, Avacyn's Pilgrim, Colossification, Avacyn's Pilgrim, Troyan, Gutsy Explorer, Forest] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=7 build/Release/mtg 'decks/Bruna/Bruna.cod' --profile 'decks/Bruna/Bruna.profile.json' --games 1 --seed 30064427 --game-index 64427`
- **bruna** x7 -- T7 m1 `{no land + cast:Bruna, Light of Alabaster + cast:Troyan, Gutsy Explorer + equip:Lightning Greaves}`  
  engine dropped [cast Troyan, Gutsy Explorer]; the order Troyan, Gutsy Explorer > Bruna, Light of Alabaster > equip:Lightning Greaves@37 pays every action with pay1[Razorverge Thicket#46:G Birds of Paradise#9:U Somberwald Sage#57:W(creature-only)] ; pay2[(float only)] ; pay3[Sol Ring#55:C Troyan, Gutsy Explorer#200005:G(creature-only)]  
  board: board=[Sol Ring#55, Lightning Greaves#37, Razorverge Thicket#46, Somberwald Sage#57, Birds of Paradise#9] hand=[Bruna, Light of Alabaster, Avacyn's Pilgrim, Colossification, Avacyn's Pilgrim, Troyan, Gutsy Explorer, Forest] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=7 build/Release/mtg 'decks/Bruna/Bruna.cod' --profile 'decks/Bruna/Bruna.profile.json' --games 1 --seed 30064427 --game-index 64427`
- **bruna** x7 -- T4 m1 `{no land + cast:Troyan, Gutsy Explorer + cast:Somberwald Sage + equip:Lightning Greaves}`  
  engine dropped [cast Somberwald Sage]; the order Somberwald Sage > Troyan, Gutsy Explorer > equip:Lightning Greaves@38 pays every action with pay1[Azorius Chancery#6:W Botanical Sanctum#15:G Avacyn's Pilgrim#4:W] ; pay2[(float only)] ; pay3[Somberwald Sage#59:G(creature-only)]  
  board: board=[Avacyn's Pilgrim#4, Lightning Greaves#38, Azorius Chancery#6, Botanical Sanctum#15] hand=[Colossification, Bruna, Light of Alabaster, Forest, Azorius Chancery, Troyan, Gutsy Explorer, Somberwald Sage] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Bruna/Bruna.cod' --profile 'decks/Bruna/Bruna.profile.json' --games 1 --seed 30064625 --game-index 64625`
- **landfall_elementals** x6 -- T4 m1 `{no land + cast:Risen Reef + cast:Brushfire Elemental}`  
  engine dropped [cast Brushfire Elemental]; the order Brushfire Elemental > Risen Reef pays every action with pay1[Mountain#34:R Smokebraider#49:*(Elemental-only)] ; pay2[Island#26:U Myriad Landscape#36:C] ; pay3[(float only)]  
  board: board=[Mountain#34, Flamekin Harbinger#14, Island#26, Smokebraider#49, Myriad Landscape#36, Mossborn Hydra#29] hand=[Risen Reef, Brushfire Elemental, Terramorphic Expanse] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30017640 --game-index 17640`
- **fungus** x6 -- T4 m1 `{no land + cast:Utopia Mycon + cast:Saproling Migration + cast:Undercellar Myconid}`  
  engine dropped [cast Saproling Migration]; the order Saproling Migration > Utopia Mycon > Undercellar Myconid pays every action with pay1[Hickory Woodlot#33:G] ; pay2[Forest#17:G] ; pay3[Forest#18:G 1/1 Saproling Token#1000:W(eat) 1/1 Saproling Token#1001:W(eat)]  
  board: board=[Forest#17, Thallid#51, Forest#18, Sporecrown Thallid#47, Hickory Woodlot#33, Sporecrown Thallid#48] hand=[Utopia Mycon, Concordant Crossroads, Doubling Season, Saproling Migration, Undercellar Myconid] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Fungus/Fungus.cod' --profile 'decks/Fungus/Fungus.profile.json' --games 1 --seed 30102919 --game-index 102919`
- **landfall_elementals** x5 -- T4 m1 `{no land + cast:Mossborn Hydra + cast:Brushfire Elemental + cast:Fury}`  
  engine dropped [cast Brushfire Elemental]; the order Brushfire Elemental > Fury > Mossborn Hydra pays every action with pay1[Mountain#32:R Smokebraider#48:*(Elemental-only)] ; pay2[(float only)] ; pay3[Mountain#33:R Myriad Landscape#37:C]  
  board: board=[Mountain#32, Flamekin Harbinger#13, Mountain#33, Smokebraider#48, Risen Reef#40, Myriad Landscape#37, Akoum Hellhound#4] hand=[Mossborn Hydra, Brushfire Elemental, Aether Vial, Brushfire Elemental, Smokebraider, Fury] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30018983 --game-index 18983`
- **bruna** x4 -- T4 m1 `{land=Azorius Chancery + cast:Troyan, Gutsy Explorer + cast:Somberwald Sage + equip:Lightning Greaves}`  
  engine dropped [cast Somberwald Sage]; the order Somberwald Sage > Troyan, Gutsy Explorer > equip:Lightning Greaves@38 pays every action with pay1[Azorius Chancery#6:W Botanical Sanctum#15:G Avacyn's Pilgrim#4:W] ; pay2[(float only)] ; pay3[Somberwald Sage#59:G(creature-only)]  
  board: board=[Avacyn's Pilgrim#4, Lightning Greaves#38, Azorius Chancery#6, Botanical Sanctum#15] hand=[Colossification, Bruna, Light of Alabaster, Forest, Azorius Chancery, Troyan, Gutsy Explorer, Somberwald Sage] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Bruna/Bruna.cod' --profile 'decks/Bruna/Bruna.profile.json' --games 1 --seed 30064625 --game-index 64625`
- **landfall_elementals** x4 -- T4 m1 `{no land + cast:Risen Reef + cast:Akoum Hellhound + vial:Mossborn Hydra}`  
  engine dropped [cast Akoum Hellhound]; the order Akoum Hellhound > Risen Reef > vial:Mossborn Hydra pays every action with pay1[Smokebraider#48:*(Elemental-only)] ; pay2[Forest#19:G Myriad Landscape#36:C]  
  board: board=[Forest#19, Aether Vial#3, Myriad Landscape#36, Flamekin Harbinger#16, Smokebraider#48] hand=[Risen Reef, Akoum Hellhound, Mossborn Hydra, Mountain] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30017809 --game-index 17809`
- ... 35 more signatures in flags.jsonl

## DOMINATED-CREATURE (926 flags, 386 signatures)

_the engine's payment taps a creature that could attack, where another payment keeps it untapped and loses nothing._

- **fungus** x21 -- T3 m1 `{land=Ancient Tomb + cast:Saproling Burst}`  
  keeps 1/1 Saproling Token untapped (attacker) -- by paying pay1[Hickory Woodlot#33:G Ancient Tomb#1:C Ancient Tomb#2:C] ; pay2[(float only)] ; pay3[(float only)]; the engine ended board=[Ancient Tomb#1(T), Brightcap Badger#12, 1/1 Saproling Token#1000(T), Ancient Tomb#2(T)(new), Saproling Burst#39(new), Wild Growth#59(new)@1, 0/0 Saproling Token#1001(new), 0/0 Saproling Token#1002(new), 0/0 Saproling Token#1003(new)] hand=[Forest, Forest, Forest] float={C} life=14  
  board: board=[Hickory Woodlot#33, Ancient Tomb#1, Brightcap Badger#12, 1/1 Saproling Token#1000] hand=[Saproling Burst, Forest, Forest, Ancient Tomb, Forest, Wild Growth] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Fungus/Fungus.cod' --profile 'decks/Fungus/Fungus.profile.json' --games 1 --seed 30101301 --game-index 101301`
- **bruna** x14 -- T3 m1 `{land=Azorius Chancery + cast:Avacyn's Pilgrim}`  
  keeps Somberwald Sage untapped (attacker) -- by paying pay1[Forest#27:G]; the engine ended board=[Remote Farm#49, Somberwald Sage#56(T), Avacyn's Pilgrim#3(new), Azorius Chancery#6(T)(new)] hand=[Eldrazi Conscription, Bruna, Light of Alabaster, Prodigious Growth, Mother of Runes, Botanical Sanctum, Forest] float={G} creature-float={G}{G} life=20  
  board: board=[Remote Farm#49, Forest#27, Somberwald Sage#56] hand=[Azorius Chancery, Eldrazi Conscription, Bruna, Light of Alabaster, Prodigious Growth, Mother of Runes, Avacyn's Pilgrim, Botanical Sanctum] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Bruna/Bruna.cod' --profile 'decks/Bruna/Bruna.profile.json' --games 1 --seed 30062365 --game-index 62365`
- **bruna** x13 -- T2 m1 `{land=Azorius Chancery + cast:Wild Growth@12}`  
  keeps Birds of Paradise untapped (attacker) -- by paying pay1[Botanical Sanctum#12:G]; the engine ended board=[Birds of Paradise#9(T), Azorius Chancery#6(T)(new)] hand=[Remote Farm, Skycloud Expanse, Colossification, Glittering Wish, Arcanum Wings, Botanical Sanctum] float={G}{G} life=20  
  board: board=[Botanical Sanctum#12, Birds of Paradise#9] hand=[Remote Farm, Skycloud Expanse, Colossification, Glittering Wish, Wild Growth, Azorius Chancery, Arcanum Wings] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Bruna/Bruna.cod' --profile 'decks/Bruna/Bruna.profile.json' --games 1 --seed 30061105 --game-index 61105`
- **bruna** x12 -- T5 m1 `{land=Azorius Chancery + cast:Avacyn's Pilgrim}`  
  keeps Somberwald Sage untapped (attacker) -- by paying pay1[Botanical Sanctum#13:G]; the engine ended board=[Remote Farm#51, Avacyn's Pilgrim#4, Azorius Chancery#8, Somberwald Sage#56(T), Avacyn's Pilgrim#3(new), Azorius Chancery#6(T)(new)] hand=[Forest, Almost Perfect, Botanical Sanctum] float={G} creature-float={G}{G} life=20  
  board: board=[Remote Farm#51, Avacyn's Pilgrim#4, Azorius Chancery#8, Botanical Sanctum#13, Somberwald Sage#56] hand=[Forest, Almost Perfect, Azorius Chancery, Avacyn's Pilgrim] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Bruna/Bruna.cod' --profile 'decks/Bruna/Bruna.profile.json' --games 1 --seed 30061116 --game-index 61116`
- **fungus** x12 -- T3 m1 `{land=Ancient Tomb + cast:Saproling Burst}`  
  keeps 1/1 Saproling Token untapped (attacker) -- by paying pay1[Ancient Tomb#1:C Ancient Tomb#2:C] ; pay2[Hickory Woodlot#33:G] ; pay3[(float only)]; the engine ended board=[Ancient Tomb#1(T), Wild Growth#58@1, Brightcap Badger#9, 1/1 Saproling Token#1000(T), Ancient Tomb#2(T)(new), Saproling Burst#37(new), Sporecrown Thallid#47(new), 0/0 Saproling Token#1001(new), 0/0 Saproling Token#1002(new), 0/0 Saproling Token#1003(new)] hand=[Shroofus Sproutsire, Beastmaster Ascension] float={C} life=14  
  board: board=[Hickory Woodlot#33, Ancient Tomb#1, Wild Growth#58@1, Brightcap Badger#9, 1/1 Saproling Token#1000] hand=[Shroofus Sproutsire, Saproling Burst, Ancient Tomb, Sporecrown Thallid, Beastmaster Ascension] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Fungus/Fungus.cod' --profile 'decks/Fungus/Fungus.profile.json' --games 1 --seed 30101670 --game-index 101670`
- **jumbo_cactuar** x10 -- T3 m1 `{no land + cast:Green Sun's Zenith(x1) + cast:Voyaging Satyr + equip:Lightning Greaves + equip:Lightning Greaves}`  
  keeps Arbor Elf untapped (attacker); keeps Forest untapped -- by paying pay1[Forest#10:G] ; pay2[(float only)] ; pay3[Arbor Elf#3:G] ; pay4[(float only)] ; pay5[(float only)] ; pay6[(float only)]; the engine ended board=[Forest#11(T), Arbor Elf#4(T), Forest#10(T), Utopia Sprawl#51@10, Lightning Greaves#37, Arbor Elf#1, Arbor Elf#3(T)(new), Voyaging Satyr#56(new), Forest#17(new)] hand=[] float={G}{G}{G} life=20  
  board: board=[Forest#11, Arbor Elf#4, Forest#10, Utopia Sprawl#51@10, Lightning Greaves#37, Arbor Elf#1] hand=[Green Sun's Zenith, Forest, Voyaging Satyr] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Jumbo Cactuar/Jumbo Cactuar.cod' --profile 'decks/Jumbo Cactuar/Jumbo Cactuar.profile.json' --games 1 --seed 30132651 --game-index 132651`
- **jumbo_cactuar** x10 -- T3 m1 `{no land + cast:Green Sun's Zenith(x1) + cast:Voyaging Satyr + equip:Lightning Greaves}`  
  keeps Arbor Elf untapped (attacker); keeps Forest untapped -- by paying pay1[Forest#10:G] ; pay2[(float only)] ; pay3[Arbor Elf#3:G] ; pay4[(float only)]; the engine ended board=[Forest#11(T), Arbor Elf#4(T), Forest#10(T), Utopia Sprawl#51@10, Lightning Greaves#37, Arbor Elf#1, Arbor Elf#3(T)(new), Voyaging Satyr#56(new), Forest#17(new)] hand=[] float={G}{G}{G} life=20  
  board: board=[Forest#11, Arbor Elf#4, Forest#10, Utopia Sprawl#51@10, Lightning Greaves#37, Arbor Elf#1] hand=[Green Sun's Zenith, Forest, Voyaging Satyr] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Jumbo Cactuar/Jumbo Cactuar.cod' --profile 'decks/Jumbo Cactuar/Jumbo Cactuar.profile.json' --games 1 --seed 30132651 --game-index 132651`
- **bruna** x9 -- T3 m1 `{land=Azorius Chancery + cast:Avacyn's Pilgrim}`  
  keeps Somberwald Sage untapped (attacker) -- by paying pay1[Razorverge Thicket#46:G]; the engine ended board=[Remote Farm#49, Somberwald Sage#56(T), Avacyn's Pilgrim#3(new), Azorius Chancery#6(T)(new)] hand=[Birds of Paradise, Colossification, Glittering Wish, Bruna, Light of Alabaster, Azorius Chancery, Razorverge Thicket] float={G} creature-float={G}{G} life=20  
  board: board=[Remote Farm#49, Razorverge Thicket#46, Somberwald Sage#56] hand=[Birds of Paradise, Colossification, Glittering Wish, Bruna, Light of Alabaster, Azorius Chancery, Azorius Chancery, Avacyn's Pilgrim] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Bruna/Bruna.cod' --profile 'decks/Bruna/Bruna.profile.json' --games 1 --seed 30061327 --game-index 61327`
- **bruna** x9 -- T2 m1 `{land=Azorius Chancery + cast:Wild Growth@46}`  
  keeps Birds of Paradise untapped (attacker) -- by paying pay1[Razorverge Thicket#46:G]; the engine ended board=[Birds of Paradise#9(T), Azorius Chancery#6(T)(new)] hand=[Bruna, Light of Alabaster, Skycloud Expanse, Colossification, Open the Armory, Razorverge Thicket] float={G}{G} life=20  
  board: board=[Razorverge Thicket#46, Birds of Paradise#9] hand=[Bruna, Light of Alabaster, Skycloud Expanse, Colossification, Azorius Chancery, Open the Armory, Wild Growth] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Bruna/Bruna.cod' --profile 'decks/Bruna/Bruna.profile.json' --games 1 --seed 30061758 --game-index 61758`
- **fungus** x9 -- T3 m1 `{land=Ancient Tomb + cast:Saproling Burst}`  
  keeps Undercellar Myconid untapped (attacker) -- by paying pay1[Forest#17:G Ancient Tomb#2:C Ancient Tomb#1:C] ; pay2[(float only)] ; pay3[(float only)]; the engine ended board=[Forest#17(T), Wild Growth#58@17, Ancient Tomb#1(T), Wild Growth#59@17, Undercellar Myconid#53(T), 1/1 Saproling Token#1000, Ancient Tomb#2(T)(new), Saproling Burst#37(new), 1/1 Saproling Token#1001(new), 1/1 Saproling Token#1002(new), 0/0 Saproling Token#1003(new), 0/0 Saproling Token#1004(new), 0/0 Saproling Token#1005(new)] hand=[Forest, Forest] float={C} life=14  
  board: board=[Forest#17, Wild Growth#58@17, Ancient Tomb#1, Wild Growth#59@17, Undercellar Myconid#53, 1/1 Saproling Token#1000] hand=[Saproling Migration, Saproling Burst, Ancient Tomb, Forest, Forest] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Fungus/Fungus.cod' --profile 'decks/Fungus/Fungus.profile.json' --games 1 --seed 30101213 --game-index 101213`
- **bruna** x8 -- T4 m1 `{land=Forest + cast:Bruna, Light of Alabaster + cast:Arcanum Wings@200000}`  
  keeps Avacyn's Pilgrim untapped (attacker) -- by paying pay1[Botanical Sanctum#12:U Avacyn's Pilgrim#3:W Razorverge Thicket#46:G Forest#29:G Somberwald Sage#56:U(creature-only) Skycloud Expanse#54:WU] ; pay2[(float only)]; the engine ended board=[Botanical Sanctum#12(T), Avacyn's Pilgrim#3(T), Razorverge Thicket#46(T), Avacyn's Pilgrim#4(T), Skycloud Expanse#54(T), Somberwald Sage#56(T), Forest#29(T)(new), Bruna, Light of Alabaster#200000(new), Arcanum Wings#1(new)@200000] hand=[Colossification] float=- creature-float={G} life=20  
  board: board=[Botanical Sanctum#12, Avacyn's Pilgrim#3, Razorverge Thicket#46, Avacyn's Pilgrim#4, Skycloud Expanse#54, Somberwald Sage#56] hand=[Bruna, Light of Alabaster, Colossification, Arcanum Wings, Forest] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Bruna/Bruna.cod' --profile 'decks/Bruna/Bruna.profile.json' --games 1 --seed 30061272 --game-index 61272`
- **bruna** x8 -- T5 m1 `{no land + cast:Arcanum Wings@3 + act:Troyan, Gutsy Explorer(x1)}`  
  keeps Avacyn's Pilgrim untapped (attacker) -- by paying pay1[Azorius Chancery#6:W Botanical Sanctum#12:U] ; pay2[(float only)]; the engine ended board=[Avacyn's Pilgrim#3(T), Lightning Greaves#36, Azorius Chancery#6(T), Botanical Sanctum#12(T), Troyan, Gutsy Explorer#200005(T), Arcanum Wings#1(new)@3] hand=[Bruna, Light of Alabaster, Eldrazi Conscription, Mythic Proportions, Eldrazi Conscription, Glittering Wish] float={W} life=20  
  board: board=[Avacyn's Pilgrim#3, Lightning Greaves#36, Azorius Chancery#6, Botanical Sanctum#12, Troyan, Gutsy Explorer#200005] hand=[Bruna, Light of Alabaster, Eldrazi Conscription, Mythic Proportions, Arcanum Wings, Eldrazi Conscription, Wild Growth] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Bruna/Bruna.cod' --profile 'decks/Bruna/Bruna.profile.json' --games 1 --seed 30062064 --game-index 62064`
- ... 374 more signatures in flags.jsonl

## ORACLE-GAP (1173 flags, 312 signatures)

_the oracle could not reproduce the engine's own outcome -- the oracle is incomplete here._

- **landfall_elementals** x28 -- T5 m1 `{land=Gruul Turf + cast:Fury + cast:Risen Reef + act:Terramorphic Expanse(x1)}`  
  7 oracle outcomes, none covers the engine's -- nearest pay1[(float only)] ; pay2[(float only)] ; pay3[Myriad Landscape#39:C Secluded Courtyard#45:U(creature-only) Secluded Courtyard#47:G(creature-only)] ; pay4[Forest#17:G Mountain#32:R]: Mountain#33 only in engine; Smokebraider#48 only in engine; Forest#17 only in oracle; hand cards differ; graveyard size differs; float engine - oracle -; engine ended board=[Secluded Courtyard#45(T), Secluded Courtyard#47(T), Risen Reef#41, Mountain#32(T), Risen Reef#42, Terramorphic Expanse#54, Akoum Hellhound#6, Myriad Landscape#39(T), Mountain#33(T)(new), Gruul Turf#24(T)(new), Risen Reef#43(new), Forest#18(T)(new), Smokebraider#48(new), Secluded Courtyar  
  board: board=[Forest#17, Secluded Courtyard#45, Secluded Courtyard#47, Risen Reef#41, Mountain#32, Risen Reef#42, Terramorphic Expanse#52, Terramorphic Expanse#54, Akoum Hellhound#6, Myriad Landscape#39] hand=[Fury, Gruul Turf, Risen Reef, Flamekin Harbinger, Mountain] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30017930 --game-index 17930`
- **landfall_elementals** x26 -- T4 m1 `{land=Gruul Turf + cast:Flamekin Harbinger + cast:Foundation Breaker}`  
  9 oracle outcomes, none covers the engine's -- nearest pay1[Secluded Courtyard#44:R(creature-only)] ; pay2[Fiery Islet#12:U]: Forest#17 only in engine; Fiery Islet#12 only in oracle; hand cards differ; float engine - oracle -; engine ended board=[Secluded Courtyard#44(T), Brushfire Elemental#8, Forest#17(T), Risen Reef#40, Gruul Turf#24(T)(new), Flamekin Harbinger#13(new)] hand=[Mossborn Hydra, Akoum Hellhound, Brushfire Elemental, Mountain, Fiery Islet, Brushfire Elemental, Metallic Mimic] float=- life=17  
  board: board=[Fiery Islet#12, Secluded Courtyard#44, Brushfire Elemental#8, Forest#17, Risen Reef#40] hand=[Gruul Turf, Flamekin Harbinger, Mossborn Hydra, Foundation Breaker, Akoum Hellhound, Brushfire Elemental, Mountain] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30018287 --game-index 18287`
- **landfall_elementals** x26 -- T4 m1 `{land=Gruul Turf + cast:Flamekin Harbinger + cast:Brushfire Elemental}`  
  9 oracle outcomes, none covers the engine's -- nearest pay1[Secluded Courtyard#44:R(creature-only)] ; pay2[Fiery Islet#12:R]: Forest#17 only in engine; Fiery Islet#12 only in oracle; hand cards differ; float engine - oracle -; engine ended board=[Secluded Courtyard#44(T), Brushfire Elemental#8, Forest#17(T), Risen Reef#40, Gruul Turf#24(T)(new), Flamekin Harbinger#13(new), Brushfire Elemental#9(new)] hand=[Mossborn Hydra, Foundation Breaker, Akoum Hellhound, Mountain, Fiery Islet, Brushfire Elemental, Metallic Mimic] float=- life=17  
  board: board=[Fiery Islet#12, Secluded Courtyard#44, Brushfire Elemental#8, Forest#17, Risen Reef#40] hand=[Gruul Turf, Flamekin Harbinger, Mossborn Hydra, Foundation Breaker, Akoum Hellhound, Brushfire Elemental, Mountain] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30018287 --game-index 18287`
- **landfall_elementals** x24 -- T4 m1 `{land=Myriad Landscape + cast:Brushfire Elemental}`  
  3 oracle outcomes, none covers the engine's -- nearest pay1[Fiery Islet#12:R Unclaimed Territory#56:G(creature-only)] ; pay2[Myriad Landscape#37:C]: Waterlogged Grove#60 only in engine; Fiery Islet#12 only in oracle; graveyard cards differ (engine vs oracle: +Fiery Islet -Waterlogged Grove); float engine - oracle -; engine ended board=[Waterlogged Grove#60(T), Akoum Hellhound#4, Unclaimed Territory#56(T), Risen Reef#40, Myriad Landscape#37(T), Myriad Landscape#36(T)(new), Brushfire Elemental#8(new), Unclaimed Territory#57(T)(new)] hand=[Forest, Gruul Turf, Myriad Landscape, Foundation Breaker] float=- life=16  
  board: board=[Waterlogged Grove#60, Fiery Islet#12, Akoum Hellhound#4, Unclaimed Territory#56, Risen Reef#40, Myriad Landscape#37] hand=[Forest, Brushfire Elemental, Myriad Landscape, Gruul Turf, Myriad Landscape] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30018914 --game-index 18914`
- **landfall_elementals** x22 -- T4 m1 `{land=Gruul Turf + cast:Risen Reef + cast:Fury}`  
  1 oracle outcomes, none covers the engine's -- nearest pay1[Waterlogged Grove#60:G Secluded Courtyard#44:U(creature-only)] ; pay2[(float only)]: Myriad Landscape#36 only in engine; Secluded Courtyard#44 only in oracle; hand cards differ; float engine - oracle -; engine ended board=[Waterlogged Grove#60(T), Brushfire Elemental#8, Myriad Landscape#36(T), Brushfire Elemental#9, Gruul Turf#24(T)(new), Risen Reef#40(new)] hand=[Akoum Hellhound, Terramorphic Expanse, Secluded Courtyard, Risen Reef, Flamekin Harbinger] float=- life=17  
  board: board=[Secluded Courtyard#44, Waterlogged Grove#60, Brushfire Elemental#8, Myriad Landscape#36, Brushfire Elemental#9] hand=[Gruul Turf, Risen Reef, Akoum Hellhound, Fury, Fulminator Mage, Terramorphic Expanse] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30018901 --game-index 18901`
- **landfall_elementals** x22 -- T5 m1 `{land=Gruul Turf + cast:Flamekin Harbinger + cast:Fulminator Mage}`  
  68 oracle outcomes, none covers the engine's -- nearest pay1[(float only)] ; pay2[Unclaimed Territory#56:C Mountain#32:R Unclaimed Territory#57:B(creature-only)]: Mountain#33 only in engine; Unclaimed Territory#56 only in oracle; hand cards differ; float engine - oracle -; engine ended board=[Flamekin Harbinger#13, Flamekin Harbinger#14, Mountain#33(T), Unclaimed Territory#57(T), Incandescent Soulstoke#25, Mountain#32(T), Risen Reef#40, Akoum Hellhound#6, Gruul Turf#24(T)(new), Flamekin Harbinger#15(new), Fulminator Mage#21(new), Terramorphic Expanse#55(T)(new)] hand=[Smokebraider, Risen Reef, Unclaimed Territory, Mossborn Hydra] float=- life=20  
  board: board=[Unclaimed Territory#56, Flamekin Harbinger#13, Flamekin Harbinger#14, Mountain#33, Unclaimed Territory#57, Incandescent Soulstoke#25, Mountain#32, Risen Reef#40, Akoum Hellhound#6] hand=[Smokebraider, Risen Reef, Flamekin Harbinger, Fulminator Mage, Gruul Turf] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30020555 --game-index 20555`
- **landfall_elementals** x22 -- T4 m1 `{land=Gruul Turf + cast:Fury + cast:Foundation Breaker}`  
  1 oracle outcomes, none covers the engine's -- nearest pay1[(float only)] ; pay2[Secluded Courtyard#46:C Unclaimed Territory#59:G(creature-only)]: Waterlogged Grove#60 only in engine; Secluded Courtyard#46 only in oracle; hand cards differ; float engine - oracle -; engine ended board=[Waterlogged Grove#60, Aether Vial#2(T), Brushfire Elemental#8, Unclaimed Territory#59(T), Risen Reef#41, Gruul Turf#24(T)(new), Mossborn Hydra#31(new), Secluded Courtyard#47(T)(new)] hand=[Terramorphic Expanse, Secluded Courtyard, Smokebraider] float=- life=17  
  board: board=[Waterlogged Grove#60, Aether Vial#2, Secluded Courtyard#46, Brushfire Elemental#8, Unclaimed Territory#59, Risen Reef#41] hand=[Terramorphic Expanse, Fury, Gruul Turf, Foundation Breaker, Flamekin Harbinger] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30021977 --game-index 21977`
- **landfall_elementals** x20 -- T4 m1 `{land=Gruul Turf + cast:Flamekin Harbinger + cast:Akoum Hellhound}`  
  9 oracle outcomes, none covers the engine's -- nearest pay1[Secluded Courtyard#44:R(creature-only)] ; pay2[Fiery Islet#12:R]: Forest#17 only in engine; Secluded Courtyard#44 only in oracle; hand cards differ; float engine - oracle {G}; engine ended board=[Fiery Islet#12(T), Brushfire Elemental#8, Forest#17, Risen Reef#40, Gruul Turf#24(T)(new), Flamekin Harbinger#13(new), Akoum Hellhound#4(new)] hand=[Mossborn Hydra, Foundation Breaker, Brushfire Elemental, Mountain, Secluded Courtyard, Brushfire Elemental, Metallic Mimic] float=- life=17  
  board: board=[Fiery Islet#12, Secluded Courtyard#44, Brushfire Elemental#8, Forest#17, Risen Reef#40] hand=[Gruul Turf, Flamekin Harbinger, Mossborn Hydra, Foundation Breaker, Akoum Hellhound, Brushfire Elemental, Mountain] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30018287 --game-index 18287`
- **landfall_elementals** x19 -- T5 m1 `{land=Mountain + cast:Risen Reef + cast:Mossborn Hydra}`  
  40 oracle outcomes, none covers the engine's -- nearest pay1[Myriad Landscape#37:C Smokebraider#48:*(Elemental-only)] ; pay2[Secluded Courtyard#45:C Myriad Landscape#39:C Secluded Courtyard#44:G(creature-only)] ; pay3[Unclaimed Territory#59:C Mountain#35:R]: Brushfire Elemental#9 only in engine; Metallic Mimic#27 only in oracle; hand cards differ; float engine - oracle -; engine ended board=[Unclaimed Territory#59(T), Secluded Courtyard#45(T), Smokebraider#48(T), Myriad Landscape#39(T), Risen Reef#41, Myriad Landscape#37(T), Mossborn Hydra#31, Secluded Courtyard#44(T), Flamekin Harbinger#14, Risen Reef#42(new), Mossborn Hydra#29(new), Mountain#35(T)(new), Brushfire Elemental#9(new), Myriad L  
  board: board=[Unclaimed Territory#59, Secluded Courtyard#45, Smokebraider#48, Myriad Landscape#39, Risen Reef#41, Myriad Landscape#37, Mossborn Hydra#31, Secluded Courtyard#44, Flamekin Harbinger#14] hand=[Mountain, Risen Reef, Mossborn Hydra, Fulminator Mage] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30021825 --game-index 21825`
- **landfall_elementals** x19 -- T5 m1 `{no land + cast:Risen Reef + cast:Mossborn Hydra}`  
  40 oracle outcomes, none covers the engine's -- nearest pay1[Myriad Landscape#37:C Smokebraider#48:*(Elemental-only)] ; pay2[Secluded Courtyard#45:C Myriad Landscape#39:C Secluded Courtyard#44:G(creature-only)] ; pay3[Unclaimed Territory#59:C Mountain#35:R]: Brushfire Elemental#9 only in engine; Metallic Mimic#27 only in oracle; hand cards differ; float engine - oracle -; engine ended board=[Unclaimed Territory#59(T), Secluded Courtyard#45(T), Smokebraider#48(T), Myriad Landscape#39(T), Risen Reef#41, Myriad Landscape#37(T), Mossborn Hydra#31, Secluded Courtyard#44(T), Flamekin Harbinger#14, Risen Reef#42(new), Mossborn Hydra#29(new), Mountain#35(T)(new), Brushfire Elemental#9(new), Myriad L  
  board: board=[Unclaimed Territory#59, Secluded Courtyard#45, Smokebraider#48, Myriad Landscape#39, Risen Reef#41, Myriad Landscape#37, Mossborn Hydra#31, Secluded Courtyard#44, Flamekin Harbinger#14] hand=[Mountain, Risen Reef, Mossborn Hydra, Fulminator Mage] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30021825 --game-index 21825`
- **landfall_elementals** x17 -- T5 m1 `{land=Gruul Turf + cast:Risen Reef + cast:Flamekin Harbinger}`  
  2 oracle outcomes, none covers the engine's -- nearest pay1[Unclaimed Territory#56:U(creature-only) Unclaimed Territory#57:G(creature-only)] ; pay2[Mountain#32:R]: Mountain#33 only in engine; Unclaimed Territory#56 only in oracle; hand cards differ; float engine - oracle -; engine ended board=[Flamekin Harbinger#13, Flamekin Harbinger#14, Mountain#33(T), Unclaimed Territory#57(T), Incandescent Soulstoke#25, Mountain#32(T), Risen Reef#40, Akoum Hellhound#6, Gruul Turf#24(T)(new), Risen Reef#41(new), Flamekin Harbinger#15(new)] hand=[Smokebraider, Fulminator Mage, Unclaimed Territory, Risen Reef, Aether Vial, Aether Vial, Mossborn Hydra] float=- life=20  
  board: board=[Unclaimed Territory#56, Flamekin Harbinger#13, Flamekin Harbinger#14, Mountain#33, Unclaimed Territory#57, Incandescent Soulstoke#25, Mountain#32, Risen Reef#40, Akoum Hellhound#6] hand=[Smokebraider, Risen Reef, Flamekin Harbinger, Fulminator Mage, Gruul Turf] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30020555 --game-index 20555`
- **landfall_elementals** x16 -- T4 m1 `{land=Forest + cast:Brushfire Elemental}`  
  4 oracle outcomes, none covers the engine's -- nearest pay1[Fiery Islet#12:R Unclaimed Territory#56:G(creature-only)] ; pay2[Forest#17:G]: Waterlogged Grove#60 only in engine; Myriad Landscape#37 tapped by engine only; Forest#17 tapped by oracle only; Fiery Islet#12 only in oracle; graveyard cards differ (engine vs oracle: +Fiery Islet -Waterlogged Grove); float engine - oracle -; engine ended board=[Waterlogged Grove#60(T), Akoum Hellhound#4, Unclaimed Territory#56(T), Risen Reef#40, Myriad Landscape#37(T), Brushfire Elemental#8(new), Unclaimed Territory#57(T)(new), Forest#17(new)] hand=[Myriad Landscape, Gruul Turf, Myriad Landscape, Foundation Breaker] float=- life=16  
  board: board=[Waterlogged Grove#60, Fiery Islet#12, Akoum Hellhound#4, Unclaimed Territory#56, Risen Reef#40, Myriad Landscape#37] hand=[Forest, Brushfire Elemental, Myriad Landscape, Gruul Turf, Myriad Landscape] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30018914 --game-index 18914`
- ... 300 more signatures in flags.jsonl

## UNMODELED (67 flags, 10 signatures)

_the oracle cannot drive something this plan needs, so it gives no verdict._

- **landfall_elementals** x22 -- T4 m1 `{no land + vial:Risen Reef + cast:Fury + cast:Flamekin Harbinger}`  
  a mana choice the oracle does not drive: Myriad Landscape  
  board: board=[Secluded Courtyard#44, Aether Vial#1, Myriad Landscape#36, Fiery Islet#12, Mossborn Hydra#28] hand=[Incandescent Soulstoke, Risen Reef, Akoum Hellhound, Forest, Fury, Flamekin Harbinger] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30020533 --game-index 20533`
- **landfall_elementals** x9 -- T4 m1 `{no land + vial:Risen Reef + cast:Fury}`  
  a mana choice the oracle does not drive: Myriad Landscape  
  board: board=[Secluded Courtyard#44, Aether Vial#1, Myriad Landscape#36, Fiery Islet#12, Mossborn Hydra#28] hand=[Incandescent Soulstoke, Risen Reef, Akoum Hellhound, Forest, Fury, Flamekin Harbinger] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30020533 --game-index 20533`
- **landfall_elementals** x7 -- T5 m1 `{no land + vial:Risen Reef + act:Terramorphic Expanse(x1)}`  
  a mana choice the oracle does not drive: Myriad Landscape  
  board: board=[Secluded Courtyard#46, Aether Vial#1, Myriad Landscape#36, Secluded Courtyard#44, Incandescent Soulstoke#25, Akoum Hellhound#4, Terramorphic Expanse#54, Risen Reef#40, Unclaimed Territory#59] hand=[Forest, Risen Reef] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30020397 --game-index 20397`
- **landfall_elementals** x6 -- T4 m1 `{no land + vial:Fulminator Mage + cast:Fury}`  
  a mana choice the oracle does not drive: Myriad Landscape  
  board: board=[Secluded Courtyard#45, Aether Vial#2, Unclaimed Territory#57, Flamekin Harbinger#13, Smokebraider#48, Brushfire Elemental#8, Risen Reef#42, Myriad Landscape#38, Akoum Hellhound#4] hand=[Fulminator Mage, Fury, Brushfire Elemental] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30017325 --game-index 17325`
- **landfall_elementals** x6 -- T4 m1 `{no land + vial:Fulminator Mage}`  
  a mana choice the oracle does not drive: Myriad Landscape  
  board: board=[Secluded Courtyard#45, Aether Vial#2, Unclaimed Territory#57, Flamekin Harbinger#13, Smokebraider#48, Brushfire Elemental#8, Risen Reef#42, Myriad Landscape#38, Akoum Hellhound#4] hand=[Fulminator Mage, Fury, Brushfire Elemental] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30017325 --game-index 17325`
- **landfall_elementals** x6 -- T4 m1 `{no land + cast:Brushfire Elemental}`  
  a mana choice the oracle does not drive: Myriad Landscape  
  board: board=[Secluded Courtyard#45, Aether Vial#2, Unclaimed Territory#57, Flamekin Harbinger#13, Smokebraider#48, Brushfire Elemental#8, Risen Reef#42, Myriad Landscape#38, Akoum Hellhound#4] hand=[Fulminator Mage, Fury, Brushfire Elemental] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30017325 --game-index 17325`
- **landfall_elementals** x4 -- T4 m1 `{no land + cast:Fury + cast:Brushfire Elemental}`  
  a mana choice the oracle does not drive: Myriad Landscape  
  board: board=[Secluded Courtyard#45, Aether Vial#2, Unclaimed Territory#57, Flamekin Harbinger#13, Smokebraider#48, Brushfire Elemental#8, Risen Reef#42, Myriad Landscape#38, Akoum Hellhound#4] hand=[Fulminator Mage, Fury, Brushfire Elemental] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30017325 --game-index 17325`
- **landfall_elementals** x3 -- T4 m1 `{no land + vial:Fulminator Mage + cast:Brushfire Elemental}`  
  a mana choice the oracle does not drive: Myriad Landscape  
  board: board=[Secluded Courtyard#45, Aether Vial#2, Unclaimed Territory#57, Flamekin Harbinger#13, Smokebraider#48, Brushfire Elemental#8, Risen Reef#42, Myriad Landscape#38, Akoum Hellhound#4] hand=[Fulminator Mage, Fury, Brushfire Elemental] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30017325 --game-index 17325`
- **landfall_elementals** x2 -- T4 m1 `{no land + cast:Fury}`  
  a mana choice the oracle does not drive: Myriad Landscape  
  board: board=[Secluded Courtyard#45, Aether Vial#2, Unclaimed Territory#57, Flamekin Harbinger#13, Smokebraider#48, Brushfire Elemental#8, Risen Reef#42, Myriad Landscape#38, Akoum Hellhound#4] hand=[Fulminator Mage, Fury, Brushfire Elemental] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30017325 --game-index 17325`
- **landfall_elementals** x2 -- T5 m1 `{no land + vial:Risen Reef}`  
  a mana choice the oracle does not drive: Myriad Landscape  
  board: board=[Secluded Courtyard#46, Aether Vial#1, Myriad Landscape#36, Secluded Courtyard#44, Incandescent Soulstoke#25, Akoum Hellhound#4, Terramorphic Expanse#54, Risen Reef#40, Unclaimed Territory#59] hand=[Forest, Risen Reef] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30020397 --game-index 20397`

## CAPPED (132 flags, 62 signatures)

_the payment search hit MTG_MANA_ORACLE_NODES and then the _RETRY escalation (400000); the complete side is partial._

- **fungus** x12 -- T5 m1 `{no land + cast:Doubling Season + cast:Utopia Mycon + cast:Saproling Migration}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Forest#21, 1/1 Saproling Token#1000, 1/1 Saproling Token#1001, Ancient Tomb#1, Sol Ring#46, Saproling Burst#37, 0/0 Saproling Token#1002, 0/0 Saproling Token#1003, 0/0 Saproling Token#1004, Ancient Tomb#3, Shroofus Sproutsire#45, 0/0 Saproling Token#1005, 1/1 Saproling Token#1006, 1/1 Saproling Token#1007, 1/1 Saproling Token#1008, 1/1 Saproling Token#1009, 1/1 Saproling Token#1010, 1/1 Sap  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Fungus/Fungus.cod' --profile 'decks/Fungus/Fungus.profile.json' --games 1 --seed 30104835 --game-index 104835`
- **landfall_elementals** x4 -- T5 m1 `{land=Unclaimed Territory + cast:Akoum Hellhound + cast:Brushfire Elemental + act:Myriad Landscape(x1)}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Unclaimed Territory#56, Aether Vial#1, Secluded Courtyard#44, Forest#17, Risen Reef#40, Secluded Courtyard#45, Smokebraider#48, Mountain#33, Mountain#32, Risen Reef#41, Incandescent Soulstoke#25, Myriad Landscape#36, Unclaimed Territory#57, Smokebraider#49, Unclaimed Territory#58] hand=[Akoum Hellhound, Forest, Brushfire Elemental, Unclaimed Territory] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30017864 --game-index 17864`
- **landfall_elementals** x4 -- T5 m1 `{land=Forest + cast:Akoum Hellhound + cast:Brushfire Elemental + act:Myriad Landscape(x1)}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Unclaimed Territory#56, Aether Vial#1, Secluded Courtyard#44, Forest#17, Risen Reef#40, Secluded Courtyard#45, Smokebraider#48, Mountain#33, Mountain#32, Risen Reef#41, Incandescent Soulstoke#25, Myriad Landscape#36, Unclaimed Territory#57, Smokebraider#49, Unclaimed Territory#58] hand=[Akoum Hellhound, Forest, Brushfire Elemental, Unclaimed Territory] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30017864 --game-index 17864`
- **landfall_elementals** x4 -- T5 m1 `{land=Unclaimed Territory + cast:Akoum Hellhound + cast:Brushfire Elemental}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Unclaimed Territory#56, Aether Vial#1, Secluded Courtyard#44, Forest#17, Risen Reef#40, Secluded Courtyard#45, Smokebraider#48, Mountain#33, Mountain#32, Risen Reef#41, Incandescent Soulstoke#25, Myriad Landscape#36, Unclaimed Territory#57, Smokebraider#49, Unclaimed Territory#58] hand=[Akoum Hellhound, Forest, Brushfire Elemental, Unclaimed Territory] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30017864 --game-index 17864`
- **landfall_elementals** x4 -- T5 m1 `{land=Forest + cast:Akoum Hellhound + cast:Brushfire Elemental}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Unclaimed Territory#56, Aether Vial#1, Secluded Courtyard#44, Forest#17, Risen Reef#40, Secluded Courtyard#45, Smokebraider#48, Mountain#33, Mountain#32, Risen Reef#41, Incandescent Soulstoke#25, Myriad Landscape#36, Unclaimed Territory#57, Smokebraider#49, Unclaimed Territory#58] hand=[Akoum Hellhound, Forest, Brushfire Elemental, Unclaimed Territory] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30017864 --game-index 17864`
- **fungus** x4 -- T5 m1 `{no land + cast:Doubling Season + cast:Utopia Mycon}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Forest#21, 1/1 Saproling Token#1000, 1/1 Saproling Token#1001, Ancient Tomb#1, Sol Ring#46, Saproling Burst#37, 0/0 Saproling Token#1002, 0/0 Saproling Token#1003, 0/0 Saproling Token#1004, Ancient Tomb#3, Shroofus Sproutsire#45, 0/0 Saproling Token#1005, 1/1 Saproling Token#1006, 1/1 Saproling Token#1007, 1/1 Saproling Token#1008, 1/1 Saproling Token#1009, 1/1 Saproling Token#1010, 1/1 Sap  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Fungus/Fungus.cod' --profile 'decks/Fungus/Fungus.profile.json' --games 1 --seed 30104835 --game-index 104835`
- **fungus** x4 -- T5 m1 `{no land + cast:Utopia Mycon + cast:Saproling Migration}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Forest#21, 1/1 Saproling Token#1000, 1/1 Saproling Token#1001, Ancient Tomb#1, Sol Ring#46, Saproling Burst#37, 0/0 Saproling Token#1002, 0/0 Saproling Token#1003, 0/0 Saproling Token#1004, Ancient Tomb#3, Shroofus Sproutsire#45, 0/0 Saproling Token#1005, 1/1 Saproling Token#1006, 1/1 Saproling Token#1007, 1/1 Saproling Token#1008, 1/1 Saproling Token#1009, 1/1 Saproling Token#1010, 1/1 Sap  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Fungus/Fungus.cod' --profile 'decks/Fungus/Fungus.profile.json' --games 1 --seed 30104835 --game-index 104835`
- **fungus** x4 -- T5 m1 `{no land + cast:Utopia Mycon}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Forest#21, 1/1 Saproling Token#1000, 1/1 Saproling Token#1001, Ancient Tomb#1, Sol Ring#46, Saproling Burst#37, 0/0 Saproling Token#1002, 0/0 Saproling Token#1003, 0/0 Saproling Token#1004, Ancient Tomb#3, Shroofus Sproutsire#45, 0/0 Saproling Token#1005, 1/1 Saproling Token#1006, 1/1 Saproling Token#1007, 1/1 Saproling Token#1008, 1/1 Saproling Token#1009, 1/1 Saproling Token#1010, 1/1 Sap  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Fungus/Fungus.cod' --profile 'decks/Fungus/Fungus.profile.json' --games 1 --seed 30104835 --game-index 104835`
- **landfall_elementals** x3 -- T5 m1 `{land=Unclaimed Territory + cast:Brushfire Elemental + putfromhand:Akoum Hellhound + act:Myriad Landscape(x1)}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Unclaimed Territory#56, Aether Vial#1, Secluded Courtyard#44, Forest#17, Risen Reef#40, Secluded Courtyard#45, Smokebraider#48, Mountain#33, Mountain#32, Risen Reef#41, Incandescent Soulstoke#25, Myriad Landscape#36, Unclaimed Territory#57, Smokebraider#49, Unclaimed Territory#58] hand=[Akoum Hellhound, Forest, Brushfire Elemental, Unclaimed Territory] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30017864 --game-index 17864`
- **landfall_elementals** x3 -- T5 m1 `{land=Forest + cast:Brushfire Elemental + putfromhand:Akoum Hellhound + act:Myriad Landscape(x1)}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Unclaimed Territory#56, Aether Vial#1, Secluded Courtyard#44, Forest#17, Risen Reef#40, Secluded Courtyard#45, Smokebraider#48, Mountain#33, Mountain#32, Risen Reef#41, Incandescent Soulstoke#25, Myriad Landscape#36, Unclaimed Territory#57, Smokebraider#49, Unclaimed Territory#58] hand=[Akoum Hellhound, Forest, Brushfire Elemental, Unclaimed Territory] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30017864 --game-index 17864`
- **landfall_elementals** x3 -- T5 m1 `{land=Unclaimed Territory + cast:Brushfire Elemental + putfromhand:Akoum Hellhound}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Unclaimed Territory#56, Aether Vial#1, Secluded Courtyard#44, Forest#17, Risen Reef#40, Secluded Courtyard#45, Smokebraider#48, Mountain#33, Mountain#32, Risen Reef#41, Incandescent Soulstoke#25, Myriad Landscape#36, Unclaimed Territory#57, Smokebraider#49, Unclaimed Territory#58] hand=[Akoum Hellhound, Forest, Brushfire Elemental, Unclaimed Territory] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30017864 --game-index 17864`
- **landfall_elementals** x3 -- T5 m1 `{land=Forest + cast:Brushfire Elemental + putfromhand:Akoum Hellhound}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Unclaimed Territory#56, Aether Vial#1, Secluded Courtyard#44, Forest#17, Risen Reef#40, Secluded Courtyard#45, Smokebraider#48, Mountain#33, Mountain#32, Risen Reef#41, Incandescent Soulstoke#25, Myriad Landscape#36, Unclaimed Territory#57, Smokebraider#49, Unclaimed Territory#58] hand=[Akoum Hellhound, Forest, Brushfire Elemental, Unclaimed Territory] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30017864 --game-index 17864`
- ... 50 more signatures in flags.jsonl

## CAPPED-DECISION (5000 flags, 160 signatures)

_the decision spent its priced work budget (MTG_MANA_ORACLE_DECISION_S, default 1300 priced s) before this plan's audit finished, so it has no verdict._

- **landfall_elementals** x102 -- T5 m1 `{land=Myriad Landscape + cast:Akoum Hellhound + cast:Mossborn Hydra + cast:Mossborn Hydra + cast:Brushfire Elemental + act:Terramorphic Expanse(x1)}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Aether Vial#1, Gruul Turf#24, Secluded Courtyard#46, Risen Reef#43, Smokebraider#48, Unclaimed Territory#56, Risen Reef#40, Terramorphic Expanse#53, Metallic Mimic#27, Mountain#34, Smokebraider#49, Myriad Landscape#39, Flamekin Harbinger#13, Waterlogged Grove#60] hand=[Akoum Hellhound, Mossborn Hydra, Mossborn Hydra, Brushfire Elemental, Myriad Landscape] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30019354 --game-index 19354`
- **landfall_elementals** x96 -- T5 m1 `{land=Myriad Landscape + cast:Akoum Hellhound + vial:Mossborn Hydra + cast:Mossborn Hydra + cast:Brushfire Elemental + act:Terramorphic Expanse(x1) + act:Myriad Landscape(x1)}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Aether Vial#1, Gruul Turf#24, Secluded Courtyard#46, Risen Reef#43, Smokebraider#48, Unclaimed Territory#56, Risen Reef#40, Terramorphic Expanse#53, Metallic Mimic#27, Mountain#34, Smokebraider#49, Myriad Landscape#39, Flamekin Harbinger#13, Waterlogged Grove#60] hand=[Akoum Hellhound, Mossborn Hydra, Mossborn Hydra, Brushfire Elemental, Myriad Landscape] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30019354 --game-index 19354`
- **landfall_elementals** x95 -- T5 m1 `{land=Myriad Landscape + cast:Mossborn Hydra + cast:Mossborn Hydra + cast:Brushfire Elemental + act:Terramorphic Expanse(x1) + act:Myriad Landscape(x1)}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Aether Vial#1, Gruul Turf#24, Secluded Courtyard#46, Risen Reef#43, Smokebraider#48, Unclaimed Territory#56, Risen Reef#40, Terramorphic Expanse#53, Metallic Mimic#27, Mountain#34, Smokebraider#49, Myriad Landscape#39, Flamekin Harbinger#13, Waterlogged Grove#60] hand=[Akoum Hellhound, Mossborn Hydra, Mossborn Hydra, Brushfire Elemental, Myriad Landscape] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30019354 --game-index 19354`
- **landfall_elementals** x88 -- T5 m1 `{land=Myriad Landscape + cast:Mossborn Hydra + cast:Mossborn Hydra + act:Terramorphic Expanse(x1) + act:Myriad Landscape(x1)}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Aether Vial#1, Gruul Turf#24, Secluded Courtyard#46, Risen Reef#43, Smokebraider#48, Unclaimed Territory#56, Risen Reef#40, Terramorphic Expanse#53, Metallic Mimic#27, Mountain#34, Smokebraider#49, Myriad Landscape#39, Flamekin Harbinger#13, Waterlogged Grove#60] hand=[Akoum Hellhound, Mossborn Hydra, Mossborn Hydra, Brushfire Elemental, Myriad Landscape] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30019354 --game-index 19354`
- **landfall_elementals** x88 -- T5 m1 `{land=Myriad Landscape + cast:Akoum Hellhound + cast:Brushfire Elemental + act:Terramorphic Expanse(x1) + act:Myriad Landscape(x1)}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Aether Vial#1, Gruul Turf#24, Secluded Courtyard#46, Risen Reef#43, Smokebraider#48, Unclaimed Territory#56, Risen Reef#40, Terramorphic Expanse#53, Metallic Mimic#27, Mountain#34, Smokebraider#49, Myriad Landscape#39, Flamekin Harbinger#13, Waterlogged Grove#60] hand=[Akoum Hellhound, Mossborn Hydra, Mossborn Hydra, Brushfire Elemental, Myriad Landscape] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30019354 --game-index 19354`
- **landfall_elementals** x88 -- T5 m1 `{land=Myriad Landscape + vial:Mossborn Hydra + cast:Brushfire Elemental + act:Terramorphic Expanse(x1) + act:Myriad Landscape(x1)}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Aether Vial#1, Gruul Turf#24, Secluded Courtyard#46, Risen Reef#43, Smokebraider#48, Unclaimed Territory#56, Risen Reef#40, Terramorphic Expanse#53, Metallic Mimic#27, Mountain#34, Smokebraider#49, Myriad Landscape#39, Flamekin Harbinger#13, Waterlogged Grove#60] hand=[Akoum Hellhound, Mossborn Hydra, Mossborn Hydra, Brushfire Elemental, Myriad Landscape] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30019354 --game-index 19354`
- **landfall_elementals** x88 -- T5 m1 `{land=Myriad Landscape + cast:Akoum Hellhound + cast:Mossborn Hydra + act:Terramorphic Expanse(x1) + act:Myriad Landscape(x1)}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Aether Vial#1, Gruul Turf#24, Secluded Courtyard#46, Risen Reef#43, Smokebraider#48, Unclaimed Territory#56, Risen Reef#40, Terramorphic Expanse#53, Metallic Mimic#27, Mountain#34, Smokebraider#49, Myriad Landscape#39, Flamekin Harbinger#13, Waterlogged Grove#60] hand=[Akoum Hellhound, Mossborn Hydra, Mossborn Hydra, Brushfire Elemental, Myriad Landscape] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30019354 --game-index 19354`
- **landfall_elementals** x88 -- T5 m1 `{land=Myriad Landscape + vial:Mossborn Hydra + cast:Mossborn Hydra + act:Terramorphic Expanse(x1) + act:Myriad Landscape(x1)}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Aether Vial#1, Gruul Turf#24, Secluded Courtyard#46, Risen Reef#43, Smokebraider#48, Unclaimed Territory#56, Risen Reef#40, Terramorphic Expanse#53, Metallic Mimic#27, Mountain#34, Smokebraider#49, Myriad Landscape#39, Flamekin Harbinger#13, Waterlogged Grove#60] hand=[Akoum Hellhound, Mossborn Hydra, Mossborn Hydra, Brushfire Elemental, Myriad Landscape] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30019354 --game-index 19354`
- **landfall_elementals** x85 -- T5 m1 `{land=Myriad Landscape + cast:Mossborn Hydra + cast:Mossborn Hydra + cast:Brushfire Elemental + act:Terramorphic Expanse(x1)}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Aether Vial#1, Gruul Turf#24, Secluded Courtyard#46, Risen Reef#43, Smokebraider#48, Unclaimed Territory#56, Risen Reef#40, Terramorphic Expanse#53, Metallic Mimic#27, Mountain#34, Smokebraider#49, Myriad Landscape#39, Flamekin Harbinger#13, Waterlogged Grove#60] hand=[Akoum Hellhound, Mossborn Hydra, Mossborn Hydra, Brushfire Elemental, Myriad Landscape] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30019354 --game-index 19354`
- **landfall_elementals** x84 -- T5 m1 `{land=Myriad Landscape + cast:Mossborn Hydra + cast:Brushfire Elemental + act:Terramorphic Expanse(x1) + act:Myriad Landscape(x1)}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Aether Vial#1, Gruul Turf#24, Secluded Courtyard#46, Risen Reef#43, Smokebraider#48, Unclaimed Territory#56, Risen Reef#40, Terramorphic Expanse#53, Metallic Mimic#27, Mountain#34, Smokebraider#49, Myriad Landscape#39, Flamekin Harbinger#13, Waterlogged Grove#60] hand=[Akoum Hellhound, Mossborn Hydra, Mossborn Hydra, Brushfire Elemental, Myriad Landscape] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30019354 --game-index 19354`
- **landfall_elementals** x84 -- T5 m1 `{land=Myriad Landscape + cast:Akoum Hellhound + vial:Mossborn Hydra + cast:Mossborn Hydra + cast:Brushfire Elemental + act:Terramorphic Expanse(x1)}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Aether Vial#1, Gruul Turf#24, Secluded Courtyard#46, Risen Reef#43, Smokebraider#48, Unclaimed Territory#56, Risen Reef#40, Terramorphic Expanse#53, Metallic Mimic#27, Mountain#34, Smokebraider#49, Myriad Landscape#39, Flamekin Harbinger#13, Waterlogged Grove#60] hand=[Akoum Hellhound, Mossborn Hydra, Mossborn Hydra, Brushfire Elemental, Myriad Landscape] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30019354 --game-index 19354`
- **landfall_elementals** x84 -- T5 m1 `{land=Myriad Landscape + cast:Akoum Hellhound + vial:Mossborn Hydra + cast:Mossborn Hydra + cast:Brushfire Elemental + act:Myriad Landscape(x1)}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Aether Vial#1, Gruul Turf#24, Secluded Courtyard#46, Risen Reef#43, Smokebraider#48, Unclaimed Territory#56, Risen Reef#40, Terramorphic Expanse#53, Metallic Mimic#27, Mountain#34, Smokebraider#49, Myriad Landscape#39, Flamekin Harbinger#13, Waterlogged Grove#60] hand=[Akoum Hellhound, Mossborn Hydra, Mossborn Hydra, Brushfire Elemental, Myriad Landscape] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 30019354 --game-index 19354`
- ... 148 more signatures in flags.jsonl

