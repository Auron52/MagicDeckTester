# Mana-clean gate `claude-queue-20261128c`

Mana-clean gate run: 9 decks, games (seed 30000000 + game index) boars 20000-24999, bruna 56000-60999, fungus 95000-99999, goblins 140000-144999, gods 40000-44999, kitty_equipment 157000-161999, anti_lifegain 90000-94999, jumbo_cactuar 125000-129999, five_colour 17000-21999; src `a45c79657903`, binary `build/PGO/mtg`, `MTG_MANA_ORACLE=2`. ISSUE classes: ENUM-GAP, APPLY-DROP, APPLY-DROP-ORDER, DOMINATED-CREATURE, DOMINATED-ONESHOT, DOMINATED-HASTE, DOMINATED-OTHER, ORACLE-GAP, UNMODELED, CAPPED, CAPPED-DECISION (disclosed, not failed: DOMINATED-LIFE). The sections below the verdict table read only the first 5000 whole flag lines per deck and class; the table's counts are exact.

## Verdict per deck

| deck | games | verdict | issues | ENUM-GAP | APPLY-DROP | APPLY-DROP-ORDER | DOMINATED-CREATURE | DOMINATED-HASTE | DOMINATED-LIFE | ORACLE-GAP | UNMODELED | CAPPED | CAPPED-DECISION | PHANTOM | CONTINUATION-DIFFERS | DROP-COVERED | DOMINATED-LAND | HIDDEN-INFO |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| boars | 5000 | issues | 2199 | 28 | 19 | 7 | 1969 | 57 | 0 | 22 | 0 | 0 | 97 | 785 | 87 | 1678 | 4362 | 0 |
| bruna | 5000 | issues | 1306 | 46 | 475 | 88 | 615 | 0 | 0 | 82 | 0 | 0 | 0 | 7173 | 456 | 2413 | 5530 | 0 |
| fungus | 5000 | issues | 361 | 158 | 6 | 24 | 146 | 0 | 113 | 15 | 0 | 12 | 0 | 2007 | 383 | 314 | 852 | 0 |
| goblins | 5000 | issues | 15503 | 206 | 589 | 207 | 0 | 0 | 0 | 184 | 0 | 265 | 14052 | 2741 | 1138 | 7124 | 642 | 4 |
| gods | 5000 | issues | 2107 | 2 | 0 | 0 | 0 | 0 | 910 | 0 | 0 | 0 | 2105 | 241 | 50 | 245 | 1271 | 0 |
| kitty_equipment | 5000 | clean | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 4925 | 0 |
| anti_lifegain | 5000 | issues | 3922 | 0 | 0 | 0 | 0 | 0 | 0 | 3922 | 0 | 0 | 0 | 0 | 436 | 0 | 2697 | 0 |
| jumbo_cactuar | 5000 | issues | 585 | 162 | 31 | 28 | 178 | 0 | 0 | 186 | 0 | 0 | 0 | 9310 | 810 | 268 | 153858 | 3 |
| five_colour | 5000 | issues | 16380 | 56 | 2038 | 242 | 1145 | 0 | 0 | 1168 | 513 | 244 | 10974 | 8030 | 193 | 672 | 14496 | 1 |

**MISS = 8522, ORACLE-GAP = 5579.** Play identity with the oracle off: byte-identical.

```

```

## Per deck

| deck | decisions | plans | ENUM-GAP | APPLY-DROP | APPLY-DROP-ORDER | DOMINATED-CREATURE | DOMINATED-HASTE | ORACLE-GAP | UNMODELED | CAPPED | CAPPED-DECISION |
|---|---|---|---|---|---|---|---|---|---|---|---|
| boars | 42626 | 388452 | 28 | 19 | 7 | 1969 | 57 | 22 | 0 | 0 | 97 |
| bruna | 43240 | 378290 | 46 | 475 | 88 | 615 | 0 | 82 | 0 | 0 | 0 |
| fungus | 40275 | 275645 | 158 | 6 | 24 | 146 | 0 | 15 | 0 | 12 | 0 |
| goblins | 32905 | 577990 | 206 | 589 | 207 | 0 | 0 | 184 | 0 | 265 | 5000 |
| gods | 50290 | 283628 | 2 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 2105 |
| kitty_equipment | 33088 | 308970 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| anti_lifegain | 37137 | 139635 | 0 | 0 | 0 | 0 | 0 | 3922 | 0 | 0 | 0 |
| jumbo_cactuar | 35820 | 707323 | 162 | 31 | 28 | 178 | 0 | 186 | 0 | 0 | 0 |
| five_colour | 44743 | 402398 | 56 | 2038 | 242 | 1145 | 0 | 1168 | 513 | 244 | 5000 |

## Rollback census

_Lost lines: APPLY-DROP split by DEPTH -- how many of the engine's mana decisions before the failing payment must be re-made (0 = the failing payment itself had a way; 1 = the payment before it, i.e. a one-step rollback); reorder = only another cast order pays (APPLY-DROP-ORDER); off-menu = a mana gate kept it off the menu (ENUM-GAP). rescued = MTG_PAY_ROLLBACK forced on recovers the APPLY-DROP; need-later = a lost action the plan did not declare; unmodeled = every paying line rests on an engine mana choice the oracle does not drive (no depth)._

| deck | depth0 | depth1 | depth2 | depth3+ | capped | reorder | off-menu | rescued | need-later |
|---|---|---|---|---|---|---|---|---|---|
| boars | 0 | 12 | 3 | 4 | 0 | 7 | 28 | 0 | 19 |
| bruna | 0 | 304 | 144 | 27 | 0 | 88 | 46 | 12 | 74 |
| fungus | 0 | 0 | 6 | 0 | 0 | 24 | 158 | 0 | 6 |
| goblins | 0 | 547 | 36 | 2 | 4 | 207 | 206 | 0 | 60 |
| gods | 0 | 0 | 0 | 0 | 0 | 0 | 2 | 0 | 0 |
| jumbo_cactuar | 0 | 15 | 10 | 6 | 0 | 28 | 162 | 0 | 17 |
| five_colour | 190 | 1335 | 258 | 45 | 210 | 242 | 56 | 17 | 89 |

## ENUM-GAP (658 flags, 544 signatures)

_a mana gate kept this plan off the menu, yet an order and payment realise it, reaching a board no menu entry reaches._

- **jumbo_cactuar** x18 -- T4 m1 `{no land + cast:Finale of Devastation(x2) + cast:Tooth and Nail + cast:Voyaging Satyr + cast:Overgrowth@24}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Arbor Elf#4:G] ; pay2[Forest#24:G] ; pay3[Arbor Elf#2:G] ; pay4[Voyaging Satyr#53:G]  
  board: board=[Forest#24, Arbor Elf#4, Wild Growth#59@24, Utopia Sprawl#51@24, Surrak and Goreclaw#44] hand=[Finale of Devastation, Tooth and Nail, Voyaging Satyr, Overgrowth] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Jumbo Cactuar/Jumbo Cactuar.cod' --profile 'decks/Jumbo Cactuar/Jumbo Cactuar.profile.json' --games 1 --seed 30126862 --game-index 126862`
- **jumbo_cactuar** x17 -- T4 m1 `{no land + cast:Finale of Devastation(x4) + cast:Tooth and Nail + cast:Voyaging Satyr + cast:Overgrowth@24}`  
  a mana gate kept this plan off the menu, but casting Overgrowth > Voyaging Satyr > Finale of Devastation > Tooth and Nail pays every action with pay1[Arbor Elf#4:G] ; pay2[Forest#24:G] ; pay3[Voyaging Satyr#53:G] ; pay4[Arbor Elf#2:G]  
  board: board=[Forest#24, Arbor Elf#4, Wild Growth#59@24, Utopia Sprawl#51@24, Surrak and Goreclaw#44] hand=[Finale of Devastation, Tooth and Nail, Voyaging Satyr, Overgrowth] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Jumbo Cactuar/Jumbo Cactuar.cod' --profile 'decks/Jumbo Cactuar/Jumbo Cactuar.profile.json' --games 1 --seed 30126862 --game-index 126862`
- **jumbo_cactuar** x12 -- T4 m1 `{no land + cast:Finale of Devastation(x1) + cast:Tooth and Nail + cast:Voyaging Satyr}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Arbor Elf#4:G] ; pay2[Arbor Elf#2:G] ; pay3[Forest#24:G Voyaging Satyr#53:G]  
  board: board=[Forest#24, Arbor Elf#4, Wild Growth#59@24, Utopia Sprawl#51@24, Surrak and Goreclaw#44] hand=[Finale of Devastation, Tooth and Nail, Voyaging Satyr, Overgrowth] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Jumbo Cactuar/Jumbo Cactuar.cod' --profile 'decks/Jumbo Cactuar/Jumbo Cactuar.profile.json' --games 1 --seed 30126862 --game-index 126862`
- **jumbo_cactuar** x9 -- T4 m1 `{no land + cast:Finale of Devastation(x2) + cast:Tooth and Nail + cast:Voyaging Satyr + cast:Overgrowth@24}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Arbor Elf#4:G] ; pay2[Forest#24:G] ; pay3[Arbor Elf#2:G] ; pay4[Voyaging Satyr#53:G] ; pay5[(float only)]  
  board: board=[Forest#24, Arbor Elf#4, Wild Growth#59@24, Utopia Sprawl#51@24, Surrak and Goreclaw#44] hand=[Finale of Devastation, Tooth and Nail, Voyaging Satyr, Overgrowth] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Jumbo Cactuar/Jumbo Cactuar.cod' --profile 'decks/Jumbo Cactuar/Jumbo Cactuar.profile.json' --games 1 --seed 30126862 --game-index 126862`
- **jumbo_cactuar** x7 -- T4 m1 `{no land + cast:Finale of Devastation(x1) + cast:Tooth and Nail + cast:Voyaging Satyr + cast:Overgrowth@24}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Arbor Elf#4:G] ; pay2[Forest#24:G] ; pay3[(float only)] ; pay4[Arbor Elf#2:G Voyaging Satyr#53:G]  
  board: board=[Forest#24, Arbor Elf#4, Wild Growth#59@24, Utopia Sprawl#51@24, Surrak and Goreclaw#44] hand=[Finale of Devastation, Tooth and Nail, Voyaging Satyr, Overgrowth] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Jumbo Cactuar/Jumbo Cactuar.cod' --profile 'decks/Jumbo Cactuar/Jumbo Cactuar.profile.json' --games 1 --seed 30126862 --game-index 126862`
- **goblins** x6 -- T2 m1 `{land=Mountain + cast:Goblin Piledriver + cast:Goblin Piledriver}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Mountain#28:R Mountain#37:R] ; pay2[Goblin Piledriver#17:R(eat) Skirk Prospector#57:R(eat)]  
  board: board=[Mountain#28, Skirk Prospector#57] hand=[Goblin Piledriver, Goblin Chieftain, Mountain, Goblin Piledriver, Mountain] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30141393 --game-index 141393`
- **goblins** x5 -- T2 m1 `{no land + cast:Goblin Piledriver + cast:Goblin Lackey}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Mountain#31:R] ; pay2[Goblin Lackey#11:R(eat) Skirk Prospector#56:R(eat)]  
  board: board=[Mountain#31, Skirk Prospector#56] hand=[Goblin Piledriver, Mountain, Goblin Lackey] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30140924 --game-index 140924`
- **jumbo_cactuar** x5 -- T4 m1 `{no land + cast:Finale of Devastation(x1) + cast:Tooth and Nail + cast:Voyaging Satyr + cast:Overgrowth@24}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Arbor Elf#4:G] ; pay2[Forest#24:G] ; pay3[(float only)] ; pay4[Arbor Elf#2:G Voyaging Satyr#53:G] ; pay5[(float only)]  
  board: board=[Forest#24, Arbor Elf#4, Wild Growth#59@24, Utopia Sprawl#51@24, Surrak and Goreclaw#44] hand=[Finale of Devastation, Tooth and Nail, Voyaging Satyr, Overgrowth] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Jumbo Cactuar/Jumbo Cactuar.cod' --profile 'decks/Jumbo Cactuar/Jumbo Cactuar.profile.json' --games 1 --seed 30126862 --game-index 126862`
- **jumbo_cactuar** x5 -- T4 m1 `{no land + cast:Finale of Devastation(x2) + cast:Tooth and Nail + cast:Voyaging Satyr + cast:Overgrowth@24}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Arbor Elf#4:G] ; pay2[Forest#24:G] ; pay3[Arbor Elf#2:G] ; pay4[Voyaging Satyr#53:G] ; pay5[(float only)] ; pay6[Arbor Elf#1:G]  
  board: board=[Forest#24, Arbor Elf#4, Wild Growth#59@24, Utopia Sprawl#51@24, Surrak and Goreclaw#44] hand=[Finale of Devastation, Tooth and Nail, Voyaging Satyr, Overgrowth] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Jumbo Cactuar/Jumbo Cactuar.cod' --profile 'decks/Jumbo Cactuar/Jumbo Cactuar.profile.json' --games 1 --seed 30126862 --game-index 126862`
- **goblins** x4 -- T1 m1 `{land=Mountain + cast:Skirk Prospector + cast:Lightning Bolt}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Mountain#24:R] ; pay2[Skirk Prospector#56:R(eat)]  
  board: board=[] hand=[Mountain, Stingscourger, Skirk Prospector, Goblin Lackey, Muxus, Goblin Grandee, Aether Vial, Lightning Bolt, Siege-Gang Commander] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=1 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30140161 --game-index 140161`
- **jumbo_cactuar** x4 -- T4 m1 `{no land + cast:Chariot of Victory + cast:Arbor Elf + cast:Finale of Devastation(x12)}`  
  a mana gate kept this plan off the menu, but casting Arbor Elf > Finale of Devastation > Chariot of Victory pays every action with pay1[Voyaging Satyr#55:G] ; pay2[Forest#26:G Arbor Elf#1:G Arbor Elf#2:G] ; pay3[Arbor Elf#3:G]  
  board: board=[Forest#26, Utopia Sprawl#50@26, Forest#20, Arbor Elf#1, Voyaging Satyr#55, Overgrowth#39@26, Arbor Elf#2] hand=[Chariot of Victory, Arbor Elf, Finale of Devastation] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Jumbo Cactuar/Jumbo Cactuar.cod' --profile 'decks/Jumbo Cactuar/Jumbo Cactuar.profile.json' --games 1 --seed 30127607 --game-index 127607`
- **goblins** x3 -- T2 m1 `{no land + cast:Skirk Prospector + cast:Goblin Lackey}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Mountain#36:R] ; pay2[Skirk Prospector#57:R(eat)]  
  board: board=[Mountain#36, Aether Vial#2] hand=[Skirk Prospector, Muxus, Goblin Grandee, Goblin Lackey, Mountain, Goblin Lackey, Mountain] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30140771 --game-index 140771`
- ... 532 more signatures in flags.jsonl

## APPLY-DROP (3158 flags, 787 signatures)

_the menu offers the plan; the engine's payment drops an action that a legal payment pays._

- **goblins** x54 -- T3 m1 `{no land + cast:Lightning Bolt + cast:Goblin Matron + vial:Stingscourger}`  
  engine dropped [cast Lightning Bolt]; every action pays with pay1[Goblin Lackey#9:R(eat) Skirk Prospector#56:R(eat) Skirk Prospector#57:R(eat)] ; pay2[Mountain#24:R], reaching a board the menu's other order of these actions does not (Mountain#25 tapped by engine only; Skirk Prospector#56 only in engine; hand cards differ; graveyard size differs; library order differs at 30; float engine - oracle -) || ROLLBACK depth1: keep the engine's first 0 mana decisions, re-make the rest (decision #2 is the payment that failed) and every action pays: pay1[Goblin Lackey#9:R(eat) Skirk Prospector#56:R(eat) Skirk Prospector#57:R(eat)] ; pay2[Mountain#24:R]; MTG_PAY_ROLLBACK (forced on) does not recover it  
  board: board=[Mountain#24, Aether Vial#1, Mountain#25, Skirk Prospector#56, Goblin Lackey#9, Skirk Prospector#57] hand=[Lightning Bolt, Siege-Gang Commander, Goblin Matron, Stingscourger] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30141223 --game-index 141223`
- **goblins** x54 -- T3 m1 `{no land + cast:Goblin Matron + cast:Skirk Prospector + tapfortokens:Krenko, Mob Boss}`  
  engine dropped [cast Skirk Prospector]; every action pays with pay1[Goblin Lackey#10:R(eat) Krenko, Mob Boss#20:R(eat) Skirk Prospector#57:R(eat)] ; pay2[Mountain#43:R] ; pay3[Mountain#36:R], reaching a board the menu's other order of these actions does not (Skirk Prospector#57 only in engine; Goblin Matron#14 only in engine; 1/1 Goblin Token#1003 only in engine; Goblin Piledriver#17 only in engine; hand size differs; graveyard size differs; library order differs at 11; spells cast differs; float engine - oracle -) || ROLLBACK depth1: keep the engine's first 0 mana decisions, re-make the rest (decision #2 is the payment that failed) and every action pays: pay1[Goblin Lackey#10:R(eat) Krenko,  
  board: board=[Mountain#43, Goblin Lackey#10, Mountain#36, Skirk Prospector#57, Goblin Lackey#9, Krenko, Mob Boss#20] hand=[Goblin Matron, Goblin Warchief, Skirk Prospector] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30143421 --game-index 143421`
- **goblins** x54 -- T3 m1 `{no land + cast:Goblin Matron + cast:Skirk Prospector}`  
  engine dropped [cast Skirk Prospector]; every action pays with pay1[Goblin Lackey#10:R(eat) Krenko, Mob Boss#20:R(eat) Skirk Prospector#57:R(eat)] ; pay2[Mountain#43:R] ; pay3[Mountain#36:R], reaching a board the menu's other order of these actions does not (Skirk Prospector#57 only in engine; Goblin Piledriver#17 only in engine; Skirk Prospector#56 only in oracle; Goblin Warchief#19 only in oracle; hand size differs; graveyard size differs; library order differs at 11; spells cast differs; float engine - oracle -) || ROLLBACK depth1: keep the engine's first 0 mana decisions, re-make the rest (decision #2 is the payment that failed) and every action pays: pay1[Goblin Lackey#10:R(eat) Krenko,  
  board: board=[Mountain#43, Goblin Lackey#10, Mountain#36, Skirk Prospector#57, Goblin Lackey#9, Krenko, Mob Boss#20] hand=[Goblin Matron, Goblin Warchief, Skirk Prospector] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30143421 --game-index 143421`
- **goblins** x54 -- T3 m1 `{no land + cast:Skirk Prospector + cast:Goblin Matron + cast:Goblin Chainwhirler}`  
  engine dropped [cast Goblin Chainwhirler]; every action pays with pay1[Mountain#33:R] ; pay2[Goblin Lackey#9:R(eat) Siege-Gang Commander#54:R(eat) 1/1 Goblin Token#1000:R(eat) 1/1 Goblin Token#1001:R(eat) 1/1 Goblin Token#1002:R(eat)] ; pay3[Three Tree City#59:R], reaching a board the menu's other order of these actions does not (Goblin Chieftain#6 only in engine; Goblin Lackey#11 only in oracle; Goblin Matron#14 only in oracle; Goblin Chainwhirler#4 only in oracle; hand size differs; graveyard size differs; library order differs at 2; spells cast differs; float engine - oracle -) || ROLLBACK depth1: keep the engine's first 1 mana decision, re-make the rest (decision #3 is the payment that f  
  board: board=[Mountain#33, Goblin Lackey#9, Three Tree City#59, Goblin Lackey#11, Siege-Gang Commander#54, 1/1 Goblin Token#1000, 1/1 Goblin Token#1001, 1/1 Goblin Token#1002] hand=[Goblin Piledriver, Skirk Prospector, Goblin Matron, Goblin Chainwhirler] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30144655 --game-index 144655`
- **five_colour** x28 -- T4 m2 `{no land + cast:Nicol Bolas, Planeswalker + cast:Bloom Tender + cast:Nicol Bolas, Planeswalker}`  
  engine dropped [cast Bloom Tender]; every action pays with pay1[Mountain#36:R Faeburrow Elder#16:W Zagoth Triome#60:B Steam Vents#45:U] ; pay2[Overgrown Tomb#40:B Deathrite Shaman#12:G] || ROLLBACK depth1: keep the engine's first 0 mana decisions, re-make the rest (decision #2 is the payment that failed) and every action pays: pay1[Mountain#36:R Faeburrow Elder#16:W Zagoth Triome#60:B Steam Vents#45:U] ; pay2[Overgrown Tomb#40:B Deathrite Shaman#12:G]; MTG_PAY_ROLLBACK (forced on) does not recover it  
  board: board=[Overgrown Tomb#40, Deathrite Shaman#12, Mountain#36, Faeburrow Elder#16, Zagoth Triome#60, Maelstrom Archangel#28(T), Steam Vents#45(new)] hand=[Nicol Bolas, Planeswalker, Nicol Bolas, Planeswalker, Bloom Tender] float=- life=13  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Five Colour/Five Colour.cod' --profile 'decks/Five Colour/Five Colour.profile.json' --games 1 --seed 30019140 --game-index 19140`
- **goblins** x27 -- T3 m1 `{no land + cast:Lightning Bolt + cast:Goblin Matron}`  
  engine dropped [cast Lightning Bolt]; every action pays with pay1[Goblin Lackey#9:R(eat) Skirk Prospector#56:R(eat) Skirk Prospector#57:R(eat)] ; pay2[Mountain#24:R], reaching a board the menu's other order of these actions does not (Mountain#25 tapped by engine only; Skirk Prospector#56 only in engine; hand cards differ; graveyard size differs; library order differs at 30; float engine - oracle -) || ROLLBACK depth1: keep the engine's first 0 mana decisions, re-make the rest (decision #2 is the payment that failed) and every action pays: pay1[Goblin Lackey#9:R(eat) Skirk Prospector#56:R(eat) Skirk Prospector#57:R(eat)] ; pay2[Mountain#24:R]; MTG_PAY_ROLLBACK (forced on) does not recover it  
  board: board=[Mountain#24, Aether Vial#1, Mountain#25, Skirk Prospector#56, Goblin Lackey#9, Skirk Prospector#57] hand=[Lightning Bolt, Siege-Gang Commander, Goblin Matron, Stingscourger] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30141223 --game-index 141223`
- **goblins** x27 -- T3 m1 `{no land + cast:Goblin Matron + cast:Goblin Lackey}`  
  engine dropped [cast Goblin Lackey]; every action pays with pay1[Goblin Lackey#12:R(eat) Siege-Gang Commander#52:R(eat) Goblin Chieftain#5:R(eat)] ; pay2[Mountain#29:R], reaching a board the menu's other order of these actions does not (Goblin Piledriver#15 only in engine; Goblin Matron#14 only in oracle; Goblin Lackey#11 only in oracle; hand size differs; graveyard size differs; library order differs at 15; spells cast differs; float engine - oracle -) || ROLLBACK depth1: keep the engine's first 0 mana decisions, re-make the rest (decision #2 is the payment that failed) and every action pays: pay1[Siege-Gang Commander#52:R(eat) Goblin Chieftain#5:R(eat) Skirk Prospector#56:R(eat)] ; pay2[Mo  
  board: board=[Mountain#29, Goblin Lackey#12, Skirk Prospector#56, Siege-Gang Commander#52, Goblin Chieftain#5] hand=[Goblin Matron, Goblin Lackey, Krenko, Mob Boss] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30141974 --game-index 141974`
- **goblins** x27 -- T3 m1 `{no land + cast:Skirk Prospector + cast:Goblin Matron + cast:Goblin Chainwhirler}`  
  engine dropped [cast Goblin Chainwhirler]; every action pays with pay1[Mountain#33:R] ; pay2[1/1 Goblin Token#1000:R(eat) 1/1 Goblin Token#1001:R(eat) 1/1 Goblin Token#1002:R(eat) Three Tree City#59:R] ; pay3[Goblin Matron#14:R(eat)], reaching a board the menu's other order of these actions does not (Goblin Chieftain#6 only in engine; Goblin Lackey#9 only in oracle; Goblin Lackey#11 only in oracle; Siege-Gang Commander#54 only in oracle; Goblin Chainwhirler#4 only in oracle; hand size differs; graveyard size differs; library order differs at 2; spells cast differs; float engine - oracle -) || ROLLBACK depth1: keep the engine's first 1 mana decision, re-make the rest (decision #3 is the payme  
  board: board=[Mountain#33, Goblin Lackey#9, Three Tree City#59, Goblin Lackey#11, Siege-Gang Commander#54, 1/1 Goblin Token#1000, 1/1 Goblin Token#1001, 1/1 Goblin Token#1002] hand=[Goblin Piledriver, Skirk Prospector, Goblin Matron, Goblin Chainwhirler] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30144655 --game-index 144655`
- **goblins** x18 -- T3 m1 `{no land + cast:Goblin Matron + cast:Aether Vial}`  
  engine dropped [cast Aether Vial]; every action pays with pay1[1/1 Goblin Token#1001:R(eat) 1/1 Goblin Token#1004:R(eat) Skirk Prospector#56:R(eat)] ; pay2[Mountain#24:R], reaching a board the menu's other order of these actions does not (Mountain#25 tapped by engine only; Skirk Prospector#56 only in engine; Goblin Chieftain#5 only in engine; Goblin Lackey#9 only in oracle; Siege-Gang Commander#52 only in oracle; 1/1 Goblin Token#1002 only in oracle; 1/1 Goblin Token#1003 only in oracle; Goblin Matron#13 only in oracle; hand size differs; graveyard size differs; library order differs at 36; spells cast differs; float engine - oracle -) || ROLLBACK depth1: keep the engine's first 0 mana decis  
  board: board=[Mountain#24, Goblin Lackey#9, Mountain#25, Skirk Prospector#56, Siege-Gang Commander#52, 1/1 Goblin Token#1001, 1/1 Goblin Token#1002, 1/1 Goblin Token#1003, 1/1 Goblin Token#1004(new)] hand=[Goblin Matron, Aether Vial, Goblin King] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30140620 --game-index 140620`
- **goblins** x18 -- T3 m1 `{no land + cast:Lightning Bolt + cast:Goblin Matron}`  
  engine dropped [cast Lightning Bolt]; every action pays with pay1[Three Tree City#59:C Goblin Chainwhirler#4:R(eat) Skirk Prospector#56:R(eat)] ; pay2[Mountain#33:R], reaching a board the menu's other order of these actions does not (Skirk Prospector#56 only in engine; Goblin Chainwhirler#4 only in engine; Goblin Lackey#12 only in oracle; Goblin Matron#14 only in oracle; hand cards differ; graveyard cards differ (engine vs oracle: +Goblin Lackey +Goblin Matron -Goblin Chainwhirler -Skirk Prospector); library order differs at 5; float engine - oracle -) || ROLLBACK depth1: keep the engine's first 0 mana decisions, re-make the rest (decision #2 is the payment that failed) and every action pays  
  board: board=[Mountain#33, Goblin Lackey#12, Three Tree City#59, Skirk Prospector#56, Goblin Chainwhirler#4] hand=[Goblin King, Lightning Bolt, Goblin Matron] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30144146 --game-index 144146`
- **goblins** x16 -- T3 m1 `{no land + cast:Lightning Bolt + cast:Siege-Gang Commander + cast:Goblin Matron + vial:Stingscourger}`  
  engine dropped [cast Lightning Bolt]; every action pays with pay1[Mountain#24:R Mountain#25:R Goblin Lackey#9:R(eat) Stingscourger#58:R(eat) Skirk Prospector#56:R(eat)] ; pay2[Siege-Gang Commander#52:R(eat) 1/1 Goblin Token#1000:R(eat) 1/1 Goblin Token#1001:R(eat) 1/1 Goblin Token#1002:R(eat)] ; pay3[(float only)], reaching a board the menu's other order of these actions does not (Skirk Prospector#56 only in engine; Siege-Gang Commander#52 only in engine; Skirk Prospector#57 only in oracle; Goblin Matron#13 only in oracle; hand cards differ; graveyard cards differ (engine vs oracle: +Goblin Matron -Siege-Gang Commander); library order differs at 30; float engine - oracle -) || ROLLBACK depth  
  board: board=[Mountain#24, Aether Vial#1, Mountain#25, Skirk Prospector#56, Goblin Lackey#9, Skirk Prospector#57] hand=[Lightning Bolt, Siege-Gang Commander, Goblin Matron, Stingscourger] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30141223 --game-index 141223`
- **five_colour** x16 -- T3 m1 `{land=Scalding Tarn + cast:Maelstrom Archangel + cast:Oko, Thief of Crowns}`  
  engine dropped [cast Oko, Thief of Crowns]; every action pays with pay1[Deathrite Shaman#12:W Breeding Pool#9:G Steam Vents#45:U] ; pay2[Blood Crypt#6:R Faeburrow Elder#16:W] || ROLLBACK depth1: keep the engine's first 0 mana decisions, re-make the rest (decision #2 is the payment that failed) and every action pays: pay1[Deathrite Shaman#12:W Breeding Pool#9:G Steam Vents#45:U] ; pay2[Blood Crypt#6:R Faeburrow Elder#16:W]; MTG_PAY_ROLLBACK (forced on) does not recover it  
  board: board=[Blood Crypt#6, Deathrite Shaman#12, Breeding Pool#9, Faeburrow Elder#16] hand=[Maelstrom Archangel, Oko, Thief of Crowns, Unite the Coalition, Zagoth Triome, Scalding Tarn] float=- life=15  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Five Colour/Five Colour.cod' --profile 'decks/Five Colour/Five Colour.profile.json' --games 1 --seed 30019542 --game-index 19542`
- ... 775 more signatures in flags.jsonl

## APPLY-DROP-ORDER (596 flags, 132 signatures)

_as APPLY-DROP, but the payable realisation needs a different cast order._

- **goblins** x63 -- T3 m1 `{no land + cast:Goblin Matron + cast:Goblin Chainwhirler + cast:Goblin Chieftain}`  
  engine dropped [cast Goblin Chieftain]; the order Goblin Chieftain > Goblin Matron > Goblin Chainwhirler pays every action with pay1[Goblin Lackey#12:R(eat) Siege-Gang Commander#55:R(eat)] ; pay2[Goblin Warchief#19:R(eat) Goblin Chieftain#5:R(eat)] ; pay3[Mountain#31:R Goblin Matron#13:R(eat) Skirk Prospector#57:R(eat)]  
  board: board=[Mountain#31, Goblin Lackey#12, Skirk Prospector#57, Siege-Gang Commander#55, Goblin Warchief#19] hand=[Goblin Matron, Goblin Piledriver, Goblin Chainwhirler, Goblin Chieftain] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30142267 --game-index 142267`
- **goblins** x32 -- T3 m1 `{no land + cast:Goblin Matron + cast:Goblin Piledriver + cast:Goblin Chainwhirler + cast:Goblin Chieftain}`  
  engine dropped [cast Goblin Chieftain]; the order Goblin Chieftain > Goblin Matron > Goblin Piledriver > Goblin Chainwhirler pays every action with pay1[Goblin Lackey#12:R(eat) Siege-Gang Commander#55:R(eat)] ; pay2[Mountain#31:R Goblin Chieftain#5:R(eat)] ; pay3[Goblin Matron#13:R(eat)] ; pay4[Goblin Warchief#19:R(eat) Goblin Piledriver#17:R(eat) Skirk Prospector#57:R(eat)]  
  board: board=[Mountain#31, Goblin Lackey#12, Skirk Prospector#57, Siege-Gang Commander#55, Goblin Warchief#19] hand=[Goblin Matron, Goblin Piledriver, Goblin Chainwhirler, Goblin Chieftain] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30142267 --game-index 142267`
- **goblins** x18 -- T3 m1 `{no land + cast:Goblin Matron + cast:Goblin Chainwhirler + cast:Goblin Chieftain}`  
  engine dropped [cast Goblin Chieftain]; the order Goblin Chieftain > Goblin Matron > Goblin Chainwhirler pays every action with pay1[Mountain#31:R Siege-Gang Commander#55:R(eat)] ; pay2[Goblin Warchief#19:R(eat) Goblin Chieftain#5:R(eat)] ; pay3[Goblin Lackey#12:R(eat) Goblin Matron#13:R(eat) Skirk Prospector#57:R(eat)]  
  board: board=[Mountain#31, Goblin Lackey#12, Skirk Prospector#57, Siege-Gang Commander#55, Goblin Warchief#19] hand=[Goblin Matron, Goblin Piledriver, Goblin Chainwhirler, Goblin Chieftain] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30142267 --game-index 142267`
- **goblins** x17 -- T2 m2 `{no land + cast:Goblin Matron + cast:Goblin Warchief + cast:Goblin King + cast:Siege-Gang Commander + sacoutlet:Siege-Gang Commander}`  
  engine dropped [cast Siege-Gang Commander]; the order Siege-Gang Commander > Goblin Warchief > Goblin King > Goblin Matron > sacoutlet:Siege-Gang Commander@52 pays every action with pay1[Goblin Lackey#9:R(eat) Siege-Gang Commander#52:R(eat) 1/1 Goblin Token#1000:R(eat) 1/1 Goblin Token#1001:R(eat) 1/1 Goblin Token#1002:R(eat)] ; pay2[1/1 Goblin Token#1003:R(eat) 1/1 Goblin Token#1004:R(eat) 1/1 Goblin Token#1005:R(eat)] ; pay3[Mountain#25:R Siege-Gang Commander#53:R(eat)] ; pay4[Goblin Warchief#19:R(eat) Goblin King#7:R(eat)] ; pay5[Goblin Matron#13:R(eat) Skirk Prospector#56:R(eat)]  
  board: board=[Mountain#24(T), Goblin Lackey#9(T), Mountain#25(new), Skirk Prospector#56(new), Siege-Gang Commander#52(new), 1/1 Goblin Token#1000(new), 1/1 Goblin Token#1001(new), 1/1 Goblin Token#1002(new)] hand=[Goblin Matron, Goblin Warchief, Goblin King, Siege-Gang Commander] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30142775 --game-index 142775`
- **goblins** x16 -- T3 m1 `{land=Mountain + cast:Muxus, Goblin Grandee + cast:Goblin King}`  
  engine dropped [cast Goblin King]; the order Goblin King > Muxus, Goblin Grandee pays every action with pay1[Mountain#32:R Mountain#27:R Mountain#24:R] ; pay2[Goblin Piledriver#15:R(eat) Muxus, Goblin Grandee#45:R(eat) Twinshot Sniper#60:R(eat) Goblin King#8:R(eat) Skirk Prospector#56:R(eat) Skirk Prospector#57:R(eat)]  
  board: board=[Mountain#32, Mountain#27, Goblin Piledriver#15, Muxus, Goblin Grandee#45, Skirk Prospector#56, Twinshot Sniper#60, Skirk Prospector#57] hand=[Muxus, Goblin Grandee, Goblin King, Mountain] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30141573 --game-index 141573`
- **five_colour** x14 -- T6 m1 `{no land + cast:Maelstrom Archangel + cast:Oko, Thief of Crowns + cast:Ancient Cornucopia + cast:Birds of Paradise}`  
  engine dropped [cast Birds of Paradise]; the order Ancient Cornucopia > Birds of Paradise > Oko, Thief of Crowns > Maelstrom Archangel pays every action with pay1[Bloom Tender#8:W] ; pay2[Ancient Cornucopia#1:G] ; pay3[Overgrown Tomb#40:G Breeding Pool#9:U] ; pay4[Faeburrow Elder#17:W]  
  board: board=[Overgrown Tomb#40, Deathrite Shaman#15, Breeding Pool#9, Faeburrow Elder#17, Mana Cannons#31, Bloom Tender#8] hand=[Maelstrom Archangel, Cosmic Spider-Man, Oko, Thief of Crowns, Ancient Cornucopia, Birds of Paradise] float=- life=14  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Five Colour/Five Colour.cod' --profile 'decks/Five Colour/Five Colour.profile.json' --games 1 --seed 30020383 --game-index 20383`
- **five_colour** x14 -- T4 m1 `{no land + cast:Oko, Thief of Crowns + cast:Ancient Cornucopia + cast:Deathrite Shaman}`  
  engine dropped [cast Deathrite Shaman]; the order Deathrite Shaman > Ancient Cornucopia > Oko, Thief of Crowns pays every action with pay1[Breeding Pool#9:G] ; pay2[Bloom Tender#7:B] ; pay3[Zagoth Triome#60:G Mountain#36:R Ancient Cornucopia#1:U]  
  board: board=[Zagoth Triome#60, Breeding Pool#9, Bloom Tender#7, Mountain#36, Mana Cannons#31] hand=[Cosmic Spider-Man, Oko, Thief of Crowns, Maelstrom Archangel, Ancient Cornucopia, Deathrite Shaman] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Five Colour/Five Colour.cod' --profile 'decks/Five Colour/Five Colour.profile.json' --games 1 --seed 30020842 --game-index 20842`
- **goblins** x11 -- T3 m1 `{no land + cast:Goblin Warchief + cast:Goblin King + cast:Skirk Prospector + tapfortokens:Krenko, Mob Boss}`  
  engine dropped [cast Goblin Warchief, cast Goblin King]; the order Skirk Prospector > Goblin Warchief > Goblin King > tapfortokens:Krenko, Mob Boss@20 pays every action with pay1[Mountain#24:R] ; pay2[Cavern of Souls#3:C Goblin Lackey#9:R(eat) Krenko, Mob Boss#20:R(eat)] ; pay3[Goblin Warchief#19:R(eat) Skirk Prospector#56:R(eat)]  
  board: board=[Cavern of Souls#3, Goblin Lackey#9, Mountain#24, Krenko, Mob Boss#20] hand=[Goblin Chainwhirler, Goblin Warchief, Mountain, Mountain, Goblin King, Skirk Prospector] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30141399 --game-index 141399`
- **goblins** x9 -- T3 m1 `{no land + cast:Goblin Matron + cast:Goblin Chainwhirler + cast:Goblin Chieftain}`  
  engine dropped [cast Goblin Chieftain]; the order Goblin Chieftain > Goblin Matron > Goblin Chainwhirler pays every action with pay1[Goblin Lackey#12:R(eat) Siege-Gang Commander#55:R(eat)] ; pay2[Mountain#31:R Goblin Chieftain#5:R(eat)] ; pay3[Goblin Warchief#19:R(eat) Goblin Matron#13:R(eat) Skirk Prospector#57:R(eat)]  
  board: board=[Mountain#31, Goblin Lackey#12, Skirk Prospector#57, Siege-Gang Commander#55, Goblin Warchief#19] hand=[Goblin Matron, Goblin Piledriver, Goblin Chainwhirler, Goblin Chieftain] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30142267 --game-index 142267`
- **goblins** x9 -- T4 m1 `{land=Mountain + cast:Muxus, Goblin Grandee + cast:Goblin King}`  
  engine dropped [cast Goblin King]; the order Goblin King > Muxus, Goblin Grandee pays every action with pay1[Mountain#26:R Mountain#32:R] ; pay2[Mountain#42:R Mountain#39:R Goblin Warchief#19:R(eat) Goblin King#8:R(eat) Skirk Prospector#56:R(eat)]  
  board: board=[Mountain#26, Skirk Prospector#56, Mountain#42, Mountain#39, Goblin Warchief#19] hand=[Krenko, Mob Boss, Muxus, Goblin Grandee, Goblin King, Mountain] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30144873 --game-index 144873`
- **bruna** x9 -- T8 m1 `{no land + cast:Bruna, Light of Alabaster + cast:Troyan, Gutsy Explorer + equip:Lightning Greaves + cast:Arcanum Wings@16}`  
  engine dropped [cast Arcanum Wings]; the order Troyan, Gutsy Explorer > Bruna, Light of Alabaster > Arcanum Wings > equip:Lightning Greaves@36 pays every action with pay1[Seaside Citadel#52:G Somberwald Sage#56:U(creature-only)] ; pay2[(float only)] ; pay3[Somberwald Sage#57:W(creature-only) Troyan, Gutsy Explorer#200005:G(creature-only)] ; pay4[Botanical Sanctum#12:U Avacyn's Pilgrim#3:W]  
  board: board=[Botanical Sanctum#12, Avacyn's Pilgrim#3, Lightning Greaves#36, Seaside Citadel#52, Somberwald Sage#56, Somberwald Sage#57] hand=[Bruna, Light of Alabaster, Eldrazi Conscription, Almost Perfect, Troyan, Gutsy Explorer, Bruna, Light of Alabaster, Arcanum Wings, Mother of Runes] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=8 build/Release/mtg 'decks/Bruna/Bruna.cod' --profile 'decks/Bruna/Bruna.profile.json' --games 1 --seed 30056184 --game-index 56184`
- **bruna** x9 -- T4 m1 `{land=Skycloud Expanse + cast:Glittering Wish + cast:Lightning Greaves + cast:Birds of Paradise + equip:Lightning Greaves}`  
  engine dropped [cast Glittering Wish]; the order Birds of Paradise > Lightning Greaves > Glittering Wish > equip:Lightning Greaves@36 pays every action with pay1[Botanical Sanctum#12:G] ; pay2[Remote Farm#50:W Skycloud Expanse#54:WU keep-floating {W}] ; pay3[(float only)] ; pay4[Birds of Paradise#10:G]  
  board: board=[Remote Farm#50, Botanical Sanctum#12] hand=[Skycloud Expanse, Glittering Wish, Eldrazi Conscription, Lightning Greaves, Colossification, Bruna, Light of Alabaster, Arcanum Wings, Birds of Paradise] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Bruna/Bruna.cod' --profile 'decks/Bruna/Bruna.profile.json' --games 1 --seed 30057313 --game-index 57313`
- ... 120 more signatures in flags.jsonl

## DOMINATED-CREATURE (4053 flags, 1140 signatures)

_the engine's payment taps a creature that could attack, where another payment keeps it untapped and loses nothing._

- **boars** x141 -- T5 m1 `{no land + cast:Zhur-Taa Druid}`  
  keeps Somberwald Sage untapped (attacker) -- by paying pay1[Gruul Turf#22:R]; the engine ended board=[Ignoble Hierarch#32, Gruul Turf#22(T), Stomping Ground#50, Herald of Ilharg#26, Ignoble Hierarch#30, Somberwald Sage#43(T), Zhur-Taa Druid#58(new)] hand=[Ilharg, the Raze-Boar, Herald of Ilharg] float={R} creature-float={R}{R} life=16  
  board: board=[Ignoble Hierarch#32, Gruul Turf#22, Stomping Ground#50, Herald of Ilharg#26, Ignoble Hierarch#30, Somberwald Sage#43] hand=[Ilharg, the Raze-Boar, Herald of Ilharg, Zhur-Taa Druid] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30020151 --game-index 20151`
- **boars** x115 -- T4 m1 `{no land + cast:Decimator of the Provinces}`  
  keeps Birds of Paradise untapped (attacker); keeps Stomping Ground untapped -- by paying pay1[Gruul Turf#21:R Somberwald Sage#43:G(creature-only)]; the engine ended board=[Birds of Paradise#1(T), Stomping Ground#48(T), Somberwald Sage#43(T), Gruul Turf#21(T), Decimator of the Provinces#5(new)] hand=[Herald of Ilharg, Raggadragga, Goreguts Boss, Somberwald Sage, Stomping Ground] float={W} creature-float={W} life=15  
  board: board=[Birds of Paradise#1, Stomping Ground#48, Somberwald Sage#43, Raggadragga, Goreguts Boss#39, Gruul Turf#21] hand=[Herald of Ilharg, Raggadragga, Goreguts Boss, Somberwald Sage, Stomping Ground, Decimator of the Provinces] float=- life=15  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30020626 --game-index 20626`
- **boars** x61 -- T4 m1 `{land=Stomping Ground + cast:Zhur-Taa Druid}`  
  keeps Somberwald Sage untapped (attacker) -- by paying pay1[Gruul Turf#21:R]; the engine ended board=[Ignoble Hierarch#30, Birds of Paradise#1, Gruul Turf#21(T), Stomping Ground#49, Somberwald Sage#43(T), Stomping Ground#47(new), Zhur-Taa Druid#59(new)] hand=[Rootbound Crag, Forest, Decimator of the Provinces] float={R} creature-float={R}{R} life=12  
  board: board=[Ignoble Hierarch#30, Birds of Paradise#1, Gruul Turf#21, Stomping Ground#49, Somberwald Sage#43] hand=[Rootbound Crag, Forest, Stomping Ground, Decimator of the Provinces, Zhur-Taa Druid] float=- life=14  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30020222 --game-index 20222`
- **boars** x59 -- T4 m1 `{no land + cast:Decimator of the Provinces}`  
  keeps Ignoble Hierarch untapped (attacker); keeps Stomping Ground untapped -- by paying pay1[Gruul Turf#22:R Somberwald Sage#44:G(creature-only)]; the engine ended board=[Ignoble Hierarch#30(T), Stomping Ground#50(T), Somberwald Sage#44(T), Gruul Turf#22(T), Decimator of the Provinces#7(new)] hand=[Herald's Horn, Stomping Ground, Raggadragga, Goreguts Boss] float={W} creature-float={W} life=15  
  board: board=[Ignoble Hierarch#30, Stomping Ground#50, Somberwald Sage#44, Raggadragga, Goreguts Boss#41, Gruul Turf#22] hand=[Herald's Horn, Decimator of the Provinces, Stomping Ground, Raggadragga, Goreguts Boss] float=- life=15  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30020732 --game-index 20732`
- **boars** x53 -- T4 m1 `{no land + cast:Decimator of the Provinces}`  
  keeps Ignoble Hierarch untapped (attacker); keeps Stomping Ground untapped -- by paying pay1[Forest#18:G Forest#19:G Somberwald Sage#43:G(creature-only)]; the engine ended board=[Stomping Ground#47(T), Ignoble Hierarch#30(T), Forest#18(T), Somberwald Sage#43(T), Forest#19(T), Decimator of the Provinces#7(new)] hand=[End-Raze Forerunners] float={W} creature-float={W} life=17  
  board: board=[Stomping Ground#47, Ignoble Hierarch#30, Forest#18, Somberwald Sage#43, Forest#19, Raggadragga, Goreguts Boss#40] hand=[End-Raze Forerunners, Decimator of the Provinces] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30021272 --game-index 21272`
- **boars** x48 -- T4 m1 `{no land + cast:Decimator of the Provinces}`  
  keeps Birds of Paradise untapped (attacker); keeps Rootbound Crag untapped -- by paying pay1[Gruul Turf#22:R Somberwald Sage#43:G(creature-only)]; the engine ended board=[Birds of Paradise#1(T), Rootbound Crag#42(T), Somberwald Sage#43(T), Birds of Paradise#2, Gruul Turf#22(T), Decimator of the Provinces#5(new)] hand=[Raggadragga, Goreguts Boss, Stomping Ground, Lightning Greaves] float={W} creature-float={W} life=17  
  board: board=[Birds of Paradise#1, Rootbound Crag#42, Somberwald Sage#43, Birds of Paradise#2, Raggadragga, Goreguts Boss#39, Gruul Turf#22] hand=[Decimator of the Provinces, Raggadragga, Goreguts Boss, Stomping Ground, Lightning Greaves] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30020298 --game-index 20298`
- **boars** x36 -- T4 m1 `{land=Forest + cast:Zhur-Taa Druid}`  
  keeps Somberwald Sage untapped (attacker) -- by paying pay1[Gruul Turf#21:R]; the engine ended board=[Ignoble Hierarch#30, Birds of Paradise#1, Gruul Turf#21(T), Stomping Ground#49, Somberwald Sage#43(T), Forest#19(new), Zhur-Taa Druid#59(new)] hand=[Rootbound Crag, Stomping Ground, Decimator of the Provinces] float={R} creature-float={R}{R} life=14  
  board: board=[Ignoble Hierarch#30, Birds of Paradise#1, Gruul Turf#21, Stomping Ground#49, Somberwald Sage#43] hand=[Rootbound Crag, Forest, Stomping Ground, Decimator of the Provinces, Zhur-Taa Druid] float=- life=14  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30020222 --game-index 20222`
- **boars** x32 -- T5 m1 `{no land + cast:Decimator of the Provinces}`  
  keeps Ignoble Hierarch untapped (attacker); keeps Stomping Ground untapped -- by paying pay1[Forest#17:G Mountain#38:R Somberwald Sage#46:G(creature-only)]; the engine ended board=[Stomping Ground#47(T), Ignoble Hierarch#32(T), Forest#17(T), Somberwald Sage#46(T), Mountain#38(T), Ignoble Hierarch#30, Flinthoof Boar#15, Decimator of the Provinces#8(new)] hand=[] float={W} creature-float={W} life=17  
  board: board=[Stomping Ground#47, Ignoble Hierarch#32, Forest#17, Somberwald Sage#46, Mountain#38, Ignoble Hierarch#30, Raggadragga, Goreguts Boss#39, Flinthoof Boar#15] hand=[Decimator of the Provinces] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30022922 --game-index 22922`
- **boars** x31 -- T4 m1 `{land=Gruul Turf + cast:Birds of Paradise}`  
  keeps Somberwald Sage untapped (attacker) -- by paying pay1[Stomping Ground#50:G]; the engine ended board=[Gruul Turf#21, Somberwald Sage#44(T), Birds of Paradise#3(new), Gruul Turf#22(T)(new)] hand=[Decimator of the Provinces, Herald of Ilharg, Forest, Decimator of the Provinces, Stomping Ground] float={R} creature-float={G}{G} life=15  
  board: board=[Gruul Turf#21, Stomping Ground#50, Somberwald Sage#44] hand=[Decimator of the Provinces, Herald of Ilharg, Forest, Decimator of the Provinces, Birds of Paradise, Gruul Turf] float=- life=15  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30020083 --game-index 20083`
- **boars** x28 -- T4 m1 `{land=Windswept Heath + cast:Zhur-Taa Druid}`  
  keeps Somberwald Sage untapped (attacker) -- by paying pay1[Gruul Turf#23:R]; the engine ended board=[Gruul Turf#23(T), Forest#18, Somberwald Sage#46(T), Stomping Ground#47(new), Zhur-Taa Druid#60(new)] hand=[Decimator of the Provinces, Herald of Ilharg, Forest, Stomping Ground, End-Raze Forerunners] float={R} creature-float={R}{R} life=14  
  board: board=[Gruul Turf#23, Forest#18, Somberwald Sage#46] hand=[Decimator of the Provinces, Herald of Ilharg, Forest, Windswept Heath, Stomping Ground, End-Raze Forerunners, Zhur-Taa Druid] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30020741 --game-index 20741`
- **fungus** x28 -- T3 m1 `{land=Ancient Tomb + cast:Saproling Burst}`  
  keeps 1/1 Saproling Token untapped (attacker) -- by paying pay1[Hickory Woodlot#33:G Ancient Tomb#4:C Ancient Tomb#1:C] ; pay2[(float only)] ; pay3[(float only)]; the engine ended board=[Ancient Tomb#4(T), Brightcap Badger#12, 1/1 Saproling Token#1000(T), Ancient Tomb#1(T)(new), Saproling Burst#38(new), Thallid#52(new), 0/0 Saproling Token#1001(new), 0/0 Saproling Token#1002(new), 0/0 Saproling Token#1003(new)] hand=[Saproling Migration, Brightcap Badger, Forest] float={C} life=14  
  board: board=[Hickory Woodlot#33, Ancient Tomb#4, Brightcap Badger#12, 1/1 Saproling Token#1000] hand=[Saproling Migration, Saproling Burst, Thallid, Ancient Tomb, Brightcap Badger, Forest] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Fungus/Fungus.cod' --profile 'decks/Fungus/Fungus.profile.json' --games 1 --seed 30095437 --game-index 95437`
- **boars** x27 -- T4 m1 `{no land + cast:Decimator of the Provinces}`  
  keeps Birds of Paradise untapped (attacker); keeps Forest untapped -- by paying pay1[Gruul Turf#21:R Somberwald Sage#43:G(creature-only)]; the engine ended board=[Birds of Paradise#1(T), Forest#19(T), Somberwald Sage#43(T), Zhur-Taa Druid#58, Gruul Turf#21(T), Decimator of the Provinces#5(new)] hand=[Raggadragga, Goreguts Boss, Somberwald Sage, Stomping Ground, Decimator of the Provinces] float={W} creature-float={W} life=17  
  board: board=[Birds of Paradise#1, Forest#19, Somberwald Sage#43, Zhur-Taa Druid#58, Raggadragga, Goreguts Boss#39, Gruul Turf#21] hand=[Decimator of the Provinces, Raggadragga, Goreguts Boss, Somberwald Sage, Stomping Ground, Decimator of the Provinces] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30021621 --game-index 21621`
- ... 1128 more signatures in flags.jsonl

## DOMINATED-HASTE (57 flags, 27 signatures)

_another payment of the same plan gives a creature haste (Generator Servant's {C} spent on it)._

- **boars** x4 -- T4 m1 `{land=Gruul Turf + cast:Somberwald Sage + cast:Flinthoof Boar}`  
  haste on Flinthoof Boar -- by paying pay1[Somberwald Sage#43:G(creature-only)] ; pay2[Gruul Turf#21:R Forest#20:G keep-floating {R}] ; pay3[(float only)]; the engine ended board=[Gruul Turf#21(T), Somberwald Sage#43(T), Flinthoof Boar#15(new), Somberwald Sage#44(new), Gruul Turf#22(T)(new)] hand=[Herald of Ilharg, End-Raze Forerunners, Raggadragga, Goreguts Boss, Forest] float={G} life=20  
  board: board=[Gruul Turf#21, Forest#20, Somberwald Sage#43] hand=[Herald of Ilharg, Somberwald Sage, End-Raze Forerunners, Gruul Turf, Raggadragga, Goreguts Boss, Flinthoof Boar] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30020582 --game-index 20582`
- **boars** x4 -- T5 m1 `{land=Forest + cast:Flinthoof Boar}`  
  haste on Flinthoof Boar; keeps Forest untapped -- by paying pay1[Somberwald Sage#45:G(creature-only)] ; pay2[(float only)] ; pay3[Stomping Ground#50:R Ignoble Hierarch#31:G] ; pay4[Birds of Paradise#3:R]; the engine ended board=[Stomping Ground#50(T), Ignoble Hierarch#31(T), Birds of Paradise#3(T), Somberwald Sage#45(T), Raggadragga, Goreguts Boss#39, Zhur-Taa Druid#58, Forest#20(T)(new), Flinthoof Boar#13(new), Birds of Paradise#2(new), Flinthoof Boar#15(new)] hand=[] float=- creature-float={W}{W} life=18  
  board: board=[Stomping Ground#50, Ignoble Hierarch#31, Birds of Paradise#3, Somberwald Sage#45, Raggadragga, Goreguts Boss#39, Zhur-Taa Druid#58] hand=[Flinthoof Boar, Flinthoof Boar, Birds of Paradise, Forest] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30023316 --game-index 23316`
- **boars** x3 -- T4 m1 `{no land + cast:Lightning Greaves + cast:Flinthoof Boar}`  
  haste on Flinthoof Boar -- by paying pay1[Gruul Turf#22:R] ; pay2[Birds of Paradise#2:R Somberwald Sage#44:G(creature-only)] ; pay3[Rootbound Crag#42:R keep-floating {R}] ; pay4[(float only)] ; pay5[(float only)]; the engine ended board=[Birds of Paradise#2(T), Gruul Turf#22(T), Rootbound Crag#42(T), Somberwald Sage#44(T), Lightning Greaves#37(new), Flinthoof Boar#15(new), Flinthoof Boar#14(new)] hand=[Ilharg, the Raze-Boar, Herald of Ilharg] float=- creature-float={G} life=20  
  board: board=[Birds of Paradise#2, Gruul Turf#22, Rootbound Crag#42, Somberwald Sage#44] hand=[Ilharg, the Raze-Boar, Lightning Greaves, Flinthoof Boar, Flinthoof Boar, Herald of Ilharg] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30020332 --game-index 20332`
- **boars** x3 -- T5 m1 `{land=Windswept Heath + cast:Flinthoof Boar}`  
  haste on Flinthoof Boar -- by paying pay1[Stomping Ground#48:G Somberwald Sage#44:W(creature-only)] ; pay2[Ignoble Hierarch#30:B Ignoble Hierarch#31:B Rootbound Crag#42:G Zhur-Taa Druid#58:G Gruul Turf#21:R] ; pay3[Stomping Ground#47:R]; the engine ended board=[Ignoble Hierarch#30(T), Rootbound Crag#42(T), Ignoble Hierarch#31(T), Zhur-Taa Druid#58(T), Raggadragga, Goreguts Boss#39, Gruul Turf#21(T), Stomping Ground#47(T), Herald of Ilharg#24, Somberwald Sage#44, Stomping Ground#48(T)(new), Flinthoof Boar#16(new), End-Raze Forerunners#10(new)] hand=[] float={W} life=12  
  board: board=[Ignoble Hierarch#30, Rootbound Crag#42, Ignoble Hierarch#31, Zhur-Taa Druid#58, Raggadragga, Goreguts Boss#39, Gruul Turf#21, Stomping Ground#47, Herald of Ilharg#24, Somberwald Sage#44] hand=[End-Raze Forerunners, Windswept Heath, Flinthoof Boar] float=- life=15  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30020495 --game-index 20495`
- **boars** x3 -- T5 m1 `{no land + cast:Flinthoof Boar}`  
  haste on Flinthoof Boar -- by paying pay1[Somberwald Sage#44:G(creature-only)] ; pay2[Ignoble Hierarch#30:B Ignoble Hierarch#31:B Rootbound Crag#42:R Zhur-Taa Druid#58:G Gruul Turf#21:R Stomping Ground#48:R] ; pay3[Stomping Ground#47:R]; the engine ended board=[Ignoble Hierarch#30(T), Rootbound Crag#42(T), Ignoble Hierarch#31(T), Zhur-Taa Druid#58(T), Raggadragga, Goreguts Boss#39, Gruul Turf#21(T), Stomping Ground#47(T), Herald of Ilharg#24, Somberwald Sage#44, Flinthoof Boar#16(new), Stomping Ground#48(T)(new), End-Raze Forerunners#10(new)] hand=[] float={W} life=12  
  board: board=[Ignoble Hierarch#30, Rootbound Crag#42, Ignoble Hierarch#31, Zhur-Taa Druid#58, Raggadragga, Goreguts Boss#39, Gruul Turf#21, Stomping Ground#47, Herald of Ilharg#24, Somberwald Sage#44] hand=[End-Raze Forerunners, Windswept Heath, Flinthoof Boar] float=- life=15  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30020495 --game-index 20495`
- **boars** x3 -- T5 m1 `{no land + cast:Flinthoof Boar}`  
  haste on Flinthoof Boar; keeps Stomping Ground untapped -- by paying pay1[Somberwald Sage#46:G(creature-only)] ; pay2[Gruul Turf#22:R Stomping Ground#49:R Somberwald Sage#45:G(creature-only) keep-floating {R}] ; pay3[(float only)]; the engine ended board=[Gruul Turf#22(T), Stomping Ground#49(T), Stomping Ground#50(T), Somberwald Sage#45(T), Raggadragga, Goreguts Boss#40, Flinthoof Boar#14(new), Decimator of the Provinces#8(new)] hand=[Herald of Ilharg, Herald of Ilharg] float={W}{W} life=12  
  board: board=[Gruul Turf#22, Stomping Ground#49, Somberwald Sage#46, Stomping Ground#50, Somberwald Sage#45, Raggadragga, Goreguts Boss#40] hand=[Herald of Ilharg, Decimator of the Provinces, Herald of Ilharg, Flinthoof Boar] float=- life=12  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30021470 --game-index 21470`
- **boars** x3 -- T5 m1 `{no land + cast:Flinthoof Boar}`  
  haste on Flinthoof Boar -- by paying pay1[Somberwald Sage#43:G(creature-only)] ; pay2[Stomping Ground#47:R Stomping Ground#50:R Stomping Ground#49:G Zhur-Taa Druid#58:G] ; pay3[Birds of Paradise#1:R]; the engine ended board=[Stomping Ground#47(T), Stomping Ground#50(T), Zhur-Taa Druid#58(T), Stomping Ground#49(T), Birds of Paradise#1(T), Somberwald Sage#43(T), Flinthoof Boar#13(new), Decimator of the Provinces#5(new)] hand=[Ilharg, the Raze-Boar, Somberwald Sage] float=- creature-float={W} life=11  
  board: board=[Stomping Ground#47, Stomping Ground#50, Zhur-Taa Druid#58, Stomping Ground#49, Raggadragga, Goreguts Boss#41, Birds of Paradise#1, Somberwald Sage#43] hand=[Ilharg, the Raze-Boar, Decimator of the Provinces, Somberwald Sage, Flinthoof Boar] float=- life=11  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30022130 --game-index 22130`
- **boars** x3 -- T5 m1 `{no land + cast:Flinthoof Boar}`  
  haste on Flinthoof Boar; keeps Forest untapped -- by paying pay1[Somberwald Sage#45:G(creature-only)] ; pay2[(float only)] ; pay3[Stomping Ground#50:R Ignoble Hierarch#31:G] ; pay4[Birds of Paradise#3:R]; the engine ended board=[Stomping Ground#50(T), Ignoble Hierarch#31(T), Birds of Paradise#3(T), Somberwald Sage#45(T), Raggadragga, Goreguts Boss#39, Zhur-Taa Druid#58, Flinthoof Boar#13(new), Forest#20(T)(new), Birds of Paradise#2(new), Flinthoof Boar#15(new)] hand=[] float=- creature-float={W}{W} life=18  
  board: board=[Stomping Ground#50, Ignoble Hierarch#31, Birds of Paradise#3, Somberwald Sage#45, Raggadragga, Goreguts Boss#39, Zhur-Taa Druid#58] hand=[Flinthoof Boar, Flinthoof Boar, Birds of Paradise, Forest] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30023316 --game-index 23316`
- **boars** x3 -- T4 m1 `{no land + cast:Flinthoof Boar}`  
  haste on Flinthoof Boar; keeps Stomping Ground untapped -- by paying pay1[Forest#20:G Somberwald Sage#45:W(creature-only)] ; pay2[Stomping Ground#48:R Somberwald Sage#46:G(creature-only)] ; pay3[Birds of Paradise#3:R]; the engine ended board=[Stomping Ground#48(T), Birds of Paradise#3(T), Stomping Ground#47(T), Forest#20(T), Somberwald Sage#46(T), Raggadragga, Goreguts Boss#40, Flinthoof Boar#14(new), Decimator of the Provinces#6(new)] hand=[End-Raze Forerunners] float={W}{W} life=14  
  board: board=[Stomping Ground#48, Birds of Paradise#3, Stomping Ground#47, Somberwald Sage#45, Forest#20, Somberwald Sage#46, Raggadragga, Goreguts Boss#40] hand=[Decimator of the Provinces, End-Raze Forerunners, Flinthoof Boar] float=- life=14  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30024181 --game-index 24181`
- **boars** x2 -- T4 m1 `{no land + cast:Somberwald Sage + cast:Flinthoof Boar}`  
  haste on Flinthoof Boar -- by paying pay1[Somberwald Sage#43:G(creature-only)] ; pay2[Gruul Turf#21:R Forest#20:G keep-floating {R}] ; pay3[(float only)]; the engine ended board=[Gruul Turf#21(T), Somberwald Sage#43(T), Flinthoof Boar#15(new), Somberwald Sage#44(new), Gruul Turf#22(T)(new)] hand=[Herald of Ilharg, End-Raze Forerunners, Raggadragga, Goreguts Boss, Forest] float={G} life=20  
  board: board=[Gruul Turf#21, Forest#20, Somberwald Sage#43] hand=[Herald of Ilharg, Somberwald Sage, End-Raze Forerunners, Gruul Turf, Raggadragga, Goreguts Boss, Flinthoof Boar] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30020582 --game-index 20582`
- **boars** x2 -- T6 m1 `{land=Forest + cast:Flinthoof Boar}`  
  haste on Flinthoof Boar -- by paying pay1[Forest#19:G Somberwald Sage#43:W(creature-only)] ; pay2[Stomping Ground#47:R Gruul Turf#23:R Stomping Ground#49:R] ; pay3[(float only)]; the engine ended board=[Stomping Ground#47(T), Gruul Turf#23(T), Stomping Ground#49(T), Raggadragga, Goreguts Boss#41, Somberwald Sage#43(T), Forest#19(T)(new), Flinthoof Boar#13(new), Ilharg, the Raze-Boar#35(new)] hand=[End-Raze Forerunners, Herald of Ilharg, Ilharg, the Raze-Boar] float={W} life=13  
  board: board=[Stomping Ground#47, Gruul Turf#23, Stomping Ground#49, Raggadragga, Goreguts Boss#41, Somberwald Sage#43] hand=[Ilharg, the Raze-Boar, End-Raze Forerunners, Herald of Ilharg, Flinthoof Boar, Ilharg, the Raze-Boar, Forest] float=- life=13  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30020762 --game-index 20762`
- **boars** x2 -- T4 m1 `{no land + cast:Flinthoof Boar}`  
  haste on Flinthoof Boar; keeps Stomping Ground untapped -- by paying pay1[Forest#17:G] ; pay2[Birds of Paradise#1:W Stomping Ground#47:R Somberwald Sage#45:G(creature-only)] ; pay3[(float only)]; the engine ended board=[Stomping Ground#47(T), Birds of Paradise#1(T), Somberwald Sage#45(T), Stomping Ground#49(T), Herald's Horn#28, Flinthoof Boar#16(new), Gruul Turf#21(T)(new), Decimator of the Provinces#7(new)] hand=[End-Raze Forerunners, Forest] float=- creature-float={W}{W} life=14  
  board: board=[Stomping Ground#47, Birds of Paradise#1, Forest#17, Somberwald Sage#45, Stomping Ground#49, Herald's Horn#28, Raggadragga, Goreguts Boss#39] hand=[Gruul Turf, End-Raze Forerunners, Flinthoof Boar, Decimator of the Provinces] float=- life=14  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30022006 --game-index 22006`
- ... 15 more signatures in flags.jsonl

## ORACLE-GAP (5579 flags, 2832 signatures)

_the oracle could not reproduce the engine's own outcome -- the oracle is incomplete here._

- **anti_lifegain** x48 -- T2 m1 `{land=Grove of the Burnwillows + cast:Tainted Remedy}`  
  1 oracle outcomes, none covers the engine's -- nearest pay1[Overgrown Tomb#32:B Ignoble Hierarch#23:B Grove of the Burnwillows#19:R]: opponent life engine 20 oracle 21; float engine - oracle -; engine ended board=[Overgrown Tomb#32(T), Ignoble Hierarch#23(T), Grove of the Burnwillows#19(T)(new), Tainted Remedy#49(new)] hand=[Reverent Silence, Wooded Foothills, Tainted Remedy] float=- life=17  
  board: board=[Overgrown Tomb#32, Ignoble Hierarch#23] hand=[Reverent Silence, Grove of the Burnwillows, Wooded Foothills, Tainted Remedy, Tainted Remedy] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Anti-Lifegain/Anti-Lifegain.cod' --profile 'decks/Anti-Lifegain/Anti-Lifegain.profile.json' --games 1 --seed 30090338 --game-index 90338`
- **anti_lifegain** x47 -- T2 m1 `{land=Grove of the Burnwillows + cast:Idyllic Tutor}`  
  1 oracle outcomes, none covers the engine's -- nearest pay1[Temple Garden#53:W Ignoble Hierarch#22:B Grove of the Burnwillows#18:R]: opponent life engine 20 oracle 21; float engine - oracle -; engine ended board=[Temple Garden#53(T), Ignoble Hierarch#22(T), Grove of the Burnwillows#18(T)(new)] hand=[Skyshroud Cutter, Enlightened Tutor, Windswept Heath, Bloodstained Mire, Tainted Remedy] float=- life=17  
  board: board=[Temple Garden#53, Ignoble Hierarch#22] hand=[Skyshroud Cutter, Idyllic Tutor, Enlightened Tutor, Windswept Heath, Grove of the Burnwillows, Bloodstained Mire] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Anti-Lifegain/Anti-Lifegain.cod' --profile 'decks/Anti-Lifegain/Anti-Lifegain.profile.json' --games 1 --seed 30090142 --game-index 90142`
- **anti_lifegain** x37 -- T2 m1 `{land=Grove of the Burnwillows + cast:Idyllic Tutor}`  
  1 oracle outcomes, none covers the engine's -- nearest pay1[Temple Garden#53:G Birds of Paradise#5:W Grove of the Burnwillows#18:R]: opponent life engine 20 oracle 21; float engine - oracle -; engine ended board=[Temple Garden#53(T), Birds of Paradise#5(T), Grove of the Burnwillows#18(T)(new)] hand=[Skyshroud Cutter, Stomping Ground, Fiery Justice, Skyshroud Cutter, Tainted Remedy] float=- life=17  
  board: board=[Temple Garden#53, Birds of Paradise#5] hand=[Grove of the Burnwillows, Skyshroud Cutter, Idyllic Tutor, Stomping Ground, Fiery Justice, Skyshroud Cutter] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Anti-Lifegain/Anti-Lifegain.cod' --profile 'decks/Anti-Lifegain/Anti-Lifegain.profile.json' --games 1 --seed 30090016 --game-index 90016`
- **five_colour** x35 -- T4 m2 `{no land + cast:Maelstrom Archangel + cast:Unite the Coalition(x5)}`  
  48 oracle outcomes, none covers the engine's -- nearest pay1[Faeburrow Elder#17:W]: graveyard size differs; float engine - oracle -; engine ended board=[Breeding Pool#9, Deathrite Shaman#15, Blood Crypt#6, Faeburrow Elder#17(T), Maelstrom Archangel#27(T), Stomping Ground#46(T)(new), Birds of Paradise#2(new), Maelstrom Archangel#30(new)] hand=[Bloom Tender] float=- life=12  
  board: board=[Breeding Pool#9, Deathrite Shaman#15, Blood Crypt#6, Faeburrow Elder#17, Maelstrom Archangel#27(T), Stomping Ground#46(T)(new), Birds of Paradise#2(new)] hand=[Maelstrom Archangel, Bloom Tender, Unite the Coalition] float=- life=12  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Five Colour/Five Colour.cod' --profile 'decks/Five Colour/Five Colour.profile.json' --games 1 --seed 30017481 --game-index 17481`
- **anti_lifegain** x35 -- T2 m1 `{land=Grove of the Burnwillows + cast:Tainted Remedy}`  
  1 oracle outcomes, none covers the engine's -- nearest pay1[Overgrown Tomb#32:B Birds of Paradise#5:W Grove of the Burnwillows#18:R]: opponent life engine 20 oracle 21; float engine - oracle -; engine ended board=[Overgrown Tomb#32(T), Birds of Paradise#5(T), Grove of the Burnwillows#18(T)(new), Tainted Remedy#49(new)] hand=[Birds of Paradise, Invigorate, Reverent Silence, Invigorate] float=- life=17  
  board: board=[Overgrown Tomb#32, Birds of Paradise#5] hand=[Tainted Remedy, Birds of Paradise, Grove of the Burnwillows, Invigorate, Reverent Silence, Invigorate] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Anti-Lifegain/Anti-Lifegain.cod' --profile 'decks/Anti-Lifegain/Anti-Lifegain.profile.json' --games 1 --seed 30090172 --game-index 90172`
- **anti_lifegain** x31 -- T2 m1 `{land=Grove of the Burnwillows + cast:Tainted Remedy}`  
  1 oracle outcomes, none covers the engine's -- nearest pay1[Overgrown Tomb#32:B Ignoble Hierarch#22:B Grove of the Burnwillows#19:R]: opponent life engine 15 oracle 16; float engine - oracle -; engine ended board=[Overgrown Tomb#32(T), Ignoble Hierarch#22(T), Grove of the Burnwillows#19(T)(new), Tainted Remedy#50(new), Skyshroud Cutter#43(new)] hand=[Reverent Silence] float=- life=17  
  board: board=[Overgrown Tomb#32, Ignoble Hierarch#22] hand=[Grove of the Burnwillows, Tainted Remedy, Skyshroud Cutter, Reverent Silence] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Anti-Lifegain/Anti-Lifegain.cod' --profile 'decks/Anti-Lifegain/Anti-Lifegain.profile.json' --games 1 --seed 30090094 --game-index 90094`
- **anti_lifegain** x24 -- T2 m1 `{land=Grove of the Burnwillows + cast:Idyllic Tutor}`  
  1 oracle outcomes, none covers the engine's -- nearest pay1[Overgrown Tomb#32:B Birds of Paradise#5:W Grove of the Burnwillows#18:R]: opponent life engine 20 oracle 21; float engine - oracle -; engine ended board=[Overgrown Tomb#32(T), Birds of Paradise#5(T), Grove of the Burnwillows#18(T)(new)] hand=[Marsh Flats, Godless Shrine, Plague Drone, Grove of the Burnwillows, Tainted Remedy] float=- life=18  
  board: board=[Overgrown Tomb#32, Birds of Paradise#5] hand=[Idyllic Tutor, Marsh Flats, Godless Shrine, Grove of the Burnwillows, Plague Drone, Grove of the Burnwillows] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Anti-Lifegain/Anti-Lifegain.cod' --profile 'decks/Anti-Lifegain/Anti-Lifegain.profile.json' --games 1 --seed 30090312 --game-index 90312`
- **anti_lifegain** x23 -- T2 m1 `{land=Grove of the Burnwillows + cast:Tainted Remedy}`  
  1 oracle outcomes, none covers the engine's -- nearest pay1[Temple Garden#53:G Ignoble Hierarch#22:B Grove of the Burnwillows#18:R]: opponent life engine 20 oracle 21; float engine - oracle -; engine ended board=[Temple Garden#53(T), Ignoble Hierarch#22(T), Grove of the Burnwillows#18(T)(new), Tainted Remedy#49(new)] hand=[Aria of Flame, Plague Drone, Invigorate, Idyllic Tutor] float=- life=17  
  board: board=[Temple Garden#53, Ignoble Hierarch#22] hand=[Aria of Flame, Plague Drone, Grove of the Burnwillows, Invigorate, Idyllic Tutor, Tainted Remedy] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Anti-Lifegain/Anti-Lifegain.cod' --profile 'decks/Anti-Lifegain/Anti-Lifegain.profile.json' --games 1 --seed 30090510 --game-index 90510`
- **anti_lifegain** x21 -- T2 m1 `{land=Grove of the Burnwillows + cast:Tainted Remedy}`  
  1 oracle outcomes, none covers the engine's -- nearest pay1[Overgrown Tomb#32:B Birds of Paradise#5:W Grove of the Burnwillows#18:R]: opponent life engine 15 oracle 16; float engine - oracle -; engine ended board=[Overgrown Tomb#32(T), Birds of Paradise#5(T), Grove of the Burnwillows#18(T)(new), Tainted Remedy#49(new), Skyshroud Cutter#41(new)] hand=[Reverent Silence, Birds of Paradise, Tainted Remedy, Reverent Silence] float=- life=17  
  board: board=[Overgrown Tomb#32, Birds of Paradise#5] hand=[Tainted Remedy, Reverent Silence, Grove of the Burnwillows, Birds of Paradise, Tainted Remedy, Skyshroud Cutter, Reverent Silence] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Anti-Lifegain/Anti-Lifegain.cod' --profile 'decks/Anti-Lifegain/Anti-Lifegain.profile.json' --games 1 --seed 30090065 --game-index 90065`
- **anti_lifegain** x21 -- T2 m1 `{land=Windswept Heath + cast:Idyllic Tutor}`  
  1 oracle outcomes, none covers the engine's -- nearest pay1[Grove of the Burnwillows#18:R Ignoble Hierarch#22:B Temple Garden#53:W]: opponent life engine 21 oracle 22; float engine - oracle -; engine ended board=[Grove of the Burnwillows#18(T), Ignoble Hierarch#22(T), Temple Garden#53(T)(new)] hand=[Marsh Flats, Birds of Paradise, Tainted Remedy] float=- life=17  
  board: board=[Grove of the Burnwillows#18, Ignoble Hierarch#22] hand=[Windswept Heath, Idyllic Tutor, Marsh Flats, Birds of Paradise] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Anti-Lifegain/Anti-Lifegain.cod' --profile 'decks/Anti-Lifegain/Anti-Lifegain.profile.json' --games 1 --seed 30090150 --game-index 90150`
- **five_colour** x20 -- T4 m1 `{no land + cast:Faeburrow Elder + cast:Lightning Greaves + cast:Jared Carthalion + cast:Deathrite Shaman + equip:Lightning Greaves + loyalty:Jared Carthalion}`  
  1036 oracle outcomes, none covers the engine's -- nearest pay1[Bloom Tender#7:W] ; pay2[(float only)] ; pay3[Godless Shrine#21:W] ; pay4[(float only)] ; pay5[Faeburrow Elder#16:W]: Stomping Ground#46 tapped by engine only; Zagoth Triome#60 tapped by engine only; graveyard size differs; float engine {B}{R} oracle -; engine ended board=[Stomping Ground#46(T), Deathrite Shaman#12, Zagoth Triome#60(T), Bloom Tender#7(T), Godless Shrine#21(T), Jared Carthalion#23, Kavu Token#1000, Lightning Greaves#26(new), Deathrite Shaman#14(new), Faeburrow Elder#16(T)(new)] hand=[Unite the Coalition] float={B}{R} life=14  
  board: board=[Stomping Ground#46, Deathrite Shaman#12, Zagoth Triome#60, Bloom Tender#7, Godless Shrine#21, Jared Carthalion#23, Kavu Token#1000] hand=[Faeburrow Elder, Unite the Coalition, Lightning Greaves, Jared Carthalion, Deathrite Shaman] float=- life=14  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Five Colour/Five Colour.cod' --profile 'decks/Five Colour/Five Colour.profile.json' --games 1 --seed 30017753 --game-index 17753`
- **five_colour** x20 -- T4 m1 `{no land + cast:Faeburrow Elder + cast:Lightning Greaves + cast:Jared Carthalion + equip:Lightning Greaves + loyalty:Jared Carthalion}`  
  2647 oracle outcomes, none covers the engine's -- nearest pay1[Bloom Tender#7:W] ; pay2[(float only)] ; pay3[(float only)] ; pay4[Faeburrow Elder#16:W]: Stomping Ground#46 tapped by engine only; Godless Shrine#21 tapped by engine only; graveyard size differs; float engine {B}{R} oracle -; engine ended board=[Stomping Ground#46(T), Deathrite Shaman#12, Zagoth Triome#60, Bloom Tender#7(T), Godless Shrine#21(T), Jared Carthalion#23, Kavu Token#1000, Lightning Greaves#26(new), Faeburrow Elder#16(T)(new)] hand=[Unite the Coalition, Deathrite Shaman] float={B}{R} life=14  
  board: board=[Stomping Ground#46, Deathrite Shaman#12, Zagoth Triome#60, Bloom Tender#7, Godless Shrine#21, Jared Carthalion#23, Kavu Token#1000] hand=[Faeburrow Elder, Unite the Coalition, Lightning Greaves, Jared Carthalion, Deathrite Shaman] float=- life=14  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Five Colour/Five Colour.cod' --profile 'decks/Five Colour/Five Colour.profile.json' --games 1 --seed 30017753 --game-index 17753`
- ... 2820 more signatures in flags.jsonl

## UNMODELED (5513 flags, 161 signatures)

_the oracle cannot drive something this plan needs, so it gives no verdict._

- **galadriel** x628 -- T5 m1 `{land=Saprazzan Skerry + cast:Galadriel of Lothlórien}`  
  the engine reached a board the oracle cannot (payment enumeration capped)  
  board: board=[Temple of Mystery#44, Temple of Malady#39, Saprazzan Skerry#16, Galadriel of Lothlórien#8, Temple of Triumph#52, Temple of Deceit#26, Temple of Epiphany#32, Temple of Enlightenment#28, Temple of Plenty#49, Temple of Malice#42, Temple of Malice#40, Temple of Malady#36, Temple of Malady#38, Temple of Mystery#43, Zhalfirin Void#60, Crystal Grotto#6, The Grey Havens#55, Rumble Arena#14, Temple   
  repro: ``
- **galadriel** x549 -- T5 m1 `{no land + cast:Galadriel of Lothlórien}`  
  the engine reached a board the oracle cannot (payment enumeration capped)  
  board: board=[Temple of Mystery#44, Temple of Malady#39, Saprazzan Skerry#16, Galadriel of Lothlórien#8, Temple of Triumph#52, Temple of Deceit#26, Temple of Epiphany#32, Temple of Enlightenment#28, Temple of Plenty#49, Temple of Malice#42, Temple of Malice#40, Temple of Malady#36, Temple of Malady#38, Temple of Mystery#43, Zhalfirin Void#60, Crystal Grotto#6, The Grey Havens#55, Rumble Arena#14, Temple   
  repro: ``
- **galadriel** x486 -- T4 m1 `{land=Temple of Malady + cast:Galadriel of Lothlórien}`  
  the engine reached a board the oracle cannot (payment enumeration capped)  
  board: board=[Temple of Mystery#43, Saprazzan Skerry#18, Galadriel of Lothlórien#8, Temple of Mystery#46, Temple of Malady#36, Temple of Malice#41, Zhalfirin Void#60, Temple of Deceit#25, Temple of Plenty#47, Rumble Arena#13, Temple of Enlightenment#30, Temple of Triumph#54, Temple of Malady#37, Temple of Plenty#50, Zhalfirin Void#57, The Grey Havens#56, Temple of Plenty#48] hand=[Temple of Malice, Templ  
  repro: ``
- **galadriel** x387 -- T4 m1 `{land=Temple of Malice + cast:Galadriel of Lothlórien}`  
  the engine reached a board the oracle cannot (payment enumeration capped)  
  board: board=[Temple of Mystery#43, Saprazzan Skerry#18, Galadriel of Lothlórien#8, Temple of Mystery#46, Temple of Malady#36, Temple of Malice#41, Zhalfirin Void#60, Temple of Deceit#25, Temple of Plenty#47, Rumble Arena#13, Temple of Enlightenment#30, Temple of Triumph#54, Temple of Malady#37, Temple of Plenty#50, Zhalfirin Void#57, The Grey Havens#56, Temple of Plenty#48] hand=[Temple of Malice, Templ  
  repro: ``
- **galadriel** x360 -- T4 m1 `{land=Temple of Plenty + cast:Galadriel of Lothlórien}`  
  the engine reached a board the oracle cannot (payment enumeration capped)  
  board: board=[Temple of Plenty#47, Saprazzan Skerry#15, Galadriel of Lothlórien#7, Rumble Arena#12, Temple of Mystery#43, Temple of Triumph#51, Temple of Epiphany#32, Temple of Deceit#25, Temple of Malady#37, Crystal Grotto#3, Temple of Triumph#52, Rumble Arena#13, Temple of Plenty#49, Temple of Mystery#44, The Grey Havens#55, Temple of Triumph#53, Crystal Grotto#4, Rumble Arena#14, Temple of Deceit#26,   
  repro: ``
- **galadriel** x332 -- T4 m1 `{land=Temple of Triumph + cast:Galadriel of Lothlórien}`  
  the engine reached a board the oracle cannot (payment enumeration capped)  
  board: board=[Temple of Malady#39, Saprazzan Skerry#18, Galadriel of Lothlórien#10, Temple of Deceit#26, Crystal Grotto#6, Zhalfirin Void#60, Temple of Plenty#49, Zhalfirin Void#57, Crystal Grotto#5, Crystal Grotto#3, Temple of Enlightenment#31, Temple of Abandon#22, Rumble Arena#11, The Grey Havens#56, Temple of Malice#42, Temple of Triumph#52, Crystal Grotto#4, Temple of Mystery#46, Rumble Arena#12, Te  
  repro: ``
- **galadriel** x312 -- T4 m1 `{land=The Grey Havens + cast:Galadriel of Lothlórien}`  
  the engine reached a board the oracle cannot (payment enumeration capped)  
  board: board=[Saprazzan Skerry#16, Temple of Abandon#21, Galadriel of Lothlórien#7, Rumble Arena#12, Temple of Epiphany#32, Temple of Malady#38, Temple of Mystery#43, Crystal Grotto#4, Temple of Mystery#44, Rumble Arena#14, Rumble Arena#11, Rumble Arena#13, Temple of Abandon#20, Temple of Abandon#23, Temple of Enlightenment#28, Crystal Grotto#5, Temple of Mystery#45, Temple of Malice#42, Temple of Plenty  
  repro: ``
- **galadriel** x309 -- T4 m1 `{land=Temple of Deceit + cast:Galadriel of Lothlórien}`  
  the engine reached a board the oracle cannot (payment enumeration capped)  
  board: board=[Temple of Malady#37, Saprazzan Skerry#18, Galadriel of Lothlórien#9, Temple of Abandon#21, Temple of Plenty#49, Zhalfirin Void#57, Temple of Triumph#54, Temple of Mystery#45, Temple of Enlightenment#31, Temple of Enlightenment#30, Temple of Epiphany#33, Rumble Arena#12, Temple of Triumph#53, Temple of Abandon#20, Temple of Triumph#52, Temple of Deceit#24] hand=[Rumble Arena, Crystal Grotto,  
  repro: ``
- **galadriel** x290 -- T4 m1 `{land=Rumble Arena + cast:Galadriel of Lothlórien}`  
  the engine reached a board the oracle cannot (payment enumeration capped)  
  board: board=[Temple of Malady#39, Saprazzan Skerry#18, Galadriel of Lothlórien#10, Temple of Deceit#26, Crystal Grotto#6, Zhalfirin Void#60, Temple of Plenty#49, Zhalfirin Void#57, Crystal Grotto#5, Crystal Grotto#3, Temple of Enlightenment#31, Temple of Abandon#22, Rumble Arena#11, The Grey Havens#56, Temple of Malice#42, Temple of Triumph#52, Crystal Grotto#4, Temple of Mystery#46, Rumble Arena#12, Te  
  repro: ``
- **galadriel** x276 -- T5 m1 `{land=Temple of Enlightenment + cast:Galadriel of Lothlórien}`  
  the engine reached a board the oracle cannot (payment enumeration capped)  
  board: board=[Saprazzan Skerry#18, Crystal Grotto#4, Temple of Abandon#22, Galadriel of Lothlórien#8, Temple of Triumph#52, Temple of Enlightenment#28, Temple of Malady#39, Temple of Plenty#47, Temple of Malice#40, Zhalfirin Void#60, Temple of Mystery#46, Temple of Epiphany#35, Temple of Epiphany#32, Rumble Arena#14, Temple of Malady#37, Crystal Grotto#3, Crystal Grotto#6, Zhalfirin Void#59, The Grey Hav  
  repro: ``
- **galadriel** x168 -- T5 m1 `{land=Temple of Epiphany + cast:Galadriel of Lothlórien}`  
  the engine reached a board the oracle cannot (payment enumeration capped)  
  board: board=[Temple of Deceit#24, Temple of Mystery#43, Temple of Deceit#27, Galadriel of Lothlórien#8, Temple of Triumph#54, The Grey Havens#55, Zhalfirin Void#60, Temple of Enlightenment#31, Rumble Arena#11, Rumble Arena#12, Temple of Mystery#44, Temple of Epiphany#35, Zhalfirin Void#57, Crystal Grotto#3, Zhalfirin Void#59, Temple of Plenty#48, Temple of Mystery#45, Temple of Enlightenment#28, Temple   
  repro: ``
- **galadriel** x168 -- T4 m1 `{land=Temple of Mystery + cast:Galadriel of Lothlórien}`  
  the engine reached a board the oracle cannot (payment enumeration capped)  
  board: board=[Temple of Mystery#43, Temple of Epiphany#32, Sol Ring#19, Galadriel of Lothlórien#7, Temple of Triumph#51, Temple of Malady#36, Zhalfirin Void#58, Temple of Abandon#20, Rumble Arena#11, Temple of Deceit#25, Temple of Malice#40, Crystal Grotto#3, Temple of Mystery#45, Temple of Malady#37, The Grey Havens#55] hand=[Zhalfirin Void, Temple of Triumph, Galadriel of Lothlórien, Temple of Mystery,  
  repro: ``
- ... 149 more signatures in flags.jsonl

## CAPPED (1208 flags, 202 signatures)

_the payment search hit MTG_MANA_ORACLE_NODES and then the _RETRY escalation (400000); the complete side is partial._

- **galadriel** x154 -- T4 m1 `{land=Temple of Mystery + cast:Galadriel of Lothlórien}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Saprazzan Skerry#15, Temple of Plenty#47, Galadriel of Lothlórien#7, Temple of Epiphany#32, Temple of Abandon#20, Temple of Abandon#21, Temple of Epiphany#33, Temple of Malady#36, Temple of Triumph#51, Temple of Mystery#44, Temple of Epiphany#34, Rumble Arena#12, Temple of Malady#37, Temple of Enlightenment#28, Zhalfirin Void#58, Temple of Malady#38, Zhalfirin Void#59, Temple of Malady#39,   
  repro: ``
- **galadriel** x130 -- T4 m1 `{land=Temple of Plenty + cast:Galadriel of Lothlórien}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Saprazzan Skerry#15, Temple of Plenty#47, Galadriel of Lothlórien#7, Temple of Epiphany#32, Temple of Abandon#20, Temple of Abandon#21, Temple of Epiphany#33, Temple of Malady#36, Temple of Triumph#51, Temple of Mystery#44, Temple of Epiphany#34, Rumble Arena#12, Temple of Malady#37, Temple of Enlightenment#28, Zhalfirin Void#58, Temple of Malady#38, Zhalfirin Void#59, Temple of Malady#39,   
  repro: ``
- **galadriel** x84 -- T4 m1 `{land=Temple of Deceit + cast:Galadriel of Lothlórien}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Saprazzan Skerry#15, Temple of Plenty#47, Galadriel of Lothlórien#7, Temple of Epiphany#32, Temple of Abandon#20, Temple of Abandon#21, Temple of Epiphany#33, Temple of Malady#36, Temple of Triumph#51, Temple of Mystery#44, Temple of Epiphany#34, Rumble Arena#12, Temple of Malady#37, Temple of Enlightenment#28, Zhalfirin Void#58, Temple of Malady#38, Zhalfirin Void#59, Temple of Malady#39,   
  repro: ``
- **galadriel** x70 -- T4 m1 `{land=Temple of Malice + cast:Galadriel of Lothlórien}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Temple of Abandon#20, Saprazzan Skerry#15, Galadriel of Lothlórien#7, Temple of Triumph#51, Temple of Epiphany#32, Crystal Grotto#3, Temple of Mystery#44, Temple of Abandon#21, Temple of Triumph#52, Temple of Malady#37, Temple of Epiphany#33, Temple of Plenty#47, The Grey Havens#55, Temple of Plenty#48, Temple of Enlightenment#28, Temple of Deceit#24, Temple of Abandon#22, Temple of Deceit#  
  repro: ``
- **galadriel** x70 -- T4 m1 `{land=Temple of Malady + cast:Galadriel of Lothlórien}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Temple of Abandon#20, Saprazzan Skerry#15, Galadriel of Lothlórien#7, Temple of Triumph#51, Temple of Epiphany#32, Crystal Grotto#3, Temple of Mystery#44, Temple of Abandon#21, Temple of Triumph#52, Temple of Malady#37, Temple of Epiphany#33, Temple of Plenty#47, The Grey Havens#55, Temple of Plenty#48, Temple of Enlightenment#28, Temple of Deceit#24, Temple of Abandon#22, Temple of Deceit#  
  repro: ``
- **goblins** x54 -- T3 m1 `{no land + cast:Goblin Matron + tapfortokens:Krenko, Mob Boss}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Mountain#24, Goblin Lackey#9, Mountain#25, Skirk Prospector#56, Aether Vial#1, Muxus, Goblin Grandee#45, Goblin Piledriver#16, Goblin Lackey#10, Krenko, Mob Boss#20, Goblin Piledriver#15] hand=[Goblin Matron, Goblin Lackey] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30142800 --game-index 142800`
- **galadriel** x46 -- T5 m1 `{land=Temple of Enlightenment + cast:Galadriel of Lothlórien}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Temple of Abandon#23, Temple of Deceit#26, Temple of Malady#39, Galadriel of Lothlórien#10, Temple of Deceit#24, Temple of Abandon#22, Temple of Triumph#52, Temple of Triumph#54, Temple of Mystery#44, Zhalfirin Void#58, Temple of Malice#41, Temple of Mystery#46, Temple of Triumph#51, Temple of Mystery#43, Crystal Grotto#4, Temple of Enlightenment#29, The Grey Havens#56, Zhalfirin Void#59, R  
  repro: ``
- **galadriel** x45 -- T5 m1 `{no land + cast:Galadriel of Lothlórien + cast:Galadriel of Lothlórien}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Temple of Mystery#46, Temple of Epiphany#35, Saprazzan Skerry#15, Sol Ring#19, Galadriel of Lothlórien#9, Crystal Grotto#6, Temple of Epiphany#33, The Grey Havens#55, Temple of Plenty#47, Temple of Plenty#49, Temple of Triumph#51, Zhalfirin Void#60, Crystal Grotto#5, Zhalfirin Void#59, Rumble Arena#14, Temple of Abandon#22, Temple of Mystery#43, Temple of Plenty#50, Temple of Malady#37, Tem  
  repro: ``
- **galadriel** x40 -- T4 m1 `{land=Rumble Arena + cast:Galadriel of Lothlórien}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Saprazzan Skerry#15, Temple of Plenty#47, Galadriel of Lothlórien#7, Temple of Epiphany#32, Temple of Abandon#20, Temple of Abandon#21, Temple of Epiphany#33, Temple of Malady#36, Temple of Triumph#51, Temple of Mystery#44, Temple of Epiphany#34, Rumble Arena#12, Temple of Malady#37, Temple of Enlightenment#28, Zhalfirin Void#58, Temple of Malady#38, Zhalfirin Void#59, Temple of Malady#39,   
  repro: ``
- **goblins** x16 -- T3 m1 `{no land + cast:Goblin Matron + cast:Goblin Lackey + tapfortokens:Krenko, Mob Boss}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Mountain#24, Goblin Lackey#9, Mountain#25, Skirk Prospector#56, Aether Vial#1, Muxus, Goblin Grandee#45, Goblin Piledriver#16, Goblin Lackey#10, Krenko, Mob Boss#20, Goblin Piledriver#15] hand=[Goblin Matron, Goblin Lackey] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30142800 --game-index 142800`
- **goblins** x16 -- T3 m1 `{no land + cast:Goblin Matron + vial:Goblin Lackey + tapfortokens:Krenko, Mob Boss}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Mountain#24, Goblin Lackey#9, Mountain#25, Skirk Prospector#56, Aether Vial#1, Muxus, Goblin Grandee#45, Goblin Piledriver#16, Goblin Lackey#10, Krenko, Mob Boss#20, Goblin Piledriver#15] hand=[Goblin Matron, Goblin Lackey] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30142800 --game-index 142800`
- **goblins** x16 -- T2 m2 `{no land + cast:Muxus, Goblin Grandee + cast:Goblin Warchief + sacoutlet:Siege-Gang Commander}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Mountain#33(T), Goblin Lackey#11(T), Mountain#25(new), Goblin Lackey#10(new), Muxus, Goblin Grandee#45(new), Siege-Gang Commander#53(new), 1/1 Goblin Token#1000(new), 1/1 Goblin Token#1001(new), 1/1 Goblin Token#1002(new), Siege-Gang Commander#55(new), 1/1 Goblin Token#1003(new), 1/1 Goblin Token#1004(new), 1/1 Goblin Token#1005(new), Skirk Prospector#57(new)] hand=[Muxus, Goblin Grandee, G  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30141047 --game-index 141047`
- ... 190 more signatures in flags.jsonl

## CAPPED-DECISION (12862 flags, 3083 signatures)

_the decision spent its priced work budget (MTG_MANA_ORACLE_DECISION_S, default 1300 priced s) before this plan's audit finished, so it has no verdict._

- **goblins** x395 -- T3 m1 `{no land + cast:Skirk Prospector + cast:Goblin Matron}`  
  oracle audit backstop (1300 thread-CPU s) spent before this plan was audited  
  board: board=[Mountain#24, Goblin Lackey#9, Mountain#25, Muxus, Goblin Grandee#45, Goblin Warchief#19, Goblin Lackey#10, Goblin Piledriver#15, Goblin Lackey#11, 1/1 Goblin Token#1000, Goblin Piledriver#16, 1/1 Goblin Token#1001(new)] hand=[Lightning Bolt, Skirk Prospector, Twinshot Sniper, Goblin Matron, Mountain] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30142635 --game-index 142635`
- **goblins** x312 -- T3 m1 `{no land + cast:Goblin King + cast:Goblin Matron + cast:Skirk Prospector}`  
  oracle audit backstop (1300 thread-CPU s) spent before this plan was audited  
  board: board=[Mountain#24, Goblin Lackey#9, Mountain#25, Aether Vial#1, Muxus, Goblin Grandee#45, Goblin Piledriver#15, Krenko, Mob Boss#20, Goblin Lackey#10, Goblin King#8] hand=[Goblin King, Siege-Gang Commander, Goblin Matron, Skirk Prospector] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30144986 --game-index 144986`
- **goblins** x296 -- T3 m1 `{no land + cast:Siege-Gang Commander + cast:Goblin Matron + vial:Skirk Prospector + tapfortokens:Krenko, Mob Boss}`  
  oracle audit backstop (1300 thread-CPU s) spent before this plan was audited  
  board: board=[Mountain#24, Goblin Lackey#9, Mountain#25, Aether Vial#1, Muxus, Goblin Grandee#45, Goblin Piledriver#15, Krenko, Mob Boss#20, Goblin Lackey#10, Goblin King#8] hand=[Goblin King, Siege-Gang Commander, Goblin Matron, Skirk Prospector] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30144986 --game-index 144986`
- **goblins** x276 -- T3 m1 `{land=Mountain + cast:Lightning Bolt + cast:Skirk Prospector + channel:Twinshot Sniper + cast:Goblin Matron}`  
  oracle audit backstop (1300 thread-CPU s) spent before this plan was audited  
  board: board=[Mountain#24, Goblin Lackey#9, Mountain#25, Muxus, Goblin Grandee#45, Goblin Warchief#19, Goblin Lackey#10, Goblin Piledriver#15, Goblin Lackey#11, 1/1 Goblin Token#1000, Goblin Piledriver#16, 1/1 Goblin Token#1001(new)] hand=[Lightning Bolt, Skirk Prospector, Twinshot Sniper, Goblin Matron, Mountain] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30142635 --game-index 142635`
- **goblins** x276 -- T3 m1 `{no land + cast:Lightning Bolt + cast:Skirk Prospector + channel:Twinshot Sniper + cast:Goblin Matron}`  
  oracle audit backstop (1300 thread-CPU s) spent before this plan was audited  
  board: board=[Mountain#24, Goblin Lackey#9, Mountain#25, Muxus, Goblin Grandee#45, Goblin Warchief#19, Goblin Lackey#10, Goblin Piledriver#15, Goblin Lackey#11, 1/1 Goblin Token#1000, Goblin Piledriver#16, 1/1 Goblin Token#1001(new)] hand=[Lightning Bolt, Skirk Prospector, Twinshot Sniper, Goblin Matron, Mountain] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30142635 --game-index 142635`
- **goblins** x276 -- T3 m1 `{land=Mountain + cast:Skirk Prospector + cast:Goblin Matron}`  
  oracle audit backstop (1300 thread-CPU s) spent before this plan was audited  
  board: board=[Mountain#24, Goblin Lackey#9, Mountain#25, Muxus, Goblin Grandee#45, Goblin Warchief#19, Goblin Lackey#10, Goblin Piledriver#15, Goblin Lackey#11, 1/1 Goblin Token#1000, Goblin Piledriver#16, 1/1 Goblin Token#1001(new)] hand=[Lightning Bolt, Skirk Prospector, Twinshot Sniper, Goblin Matron, Mountain] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30142635 --game-index 142635`
- **goblins** x270 -- T3 m1 `{land=Mountain + cast:Lightning Bolt + cast:Goblin Matron}`  
  oracle audit backstop (1300 thread-CPU s) spent before this plan was audited  
  board: board=[Mountain#24, Goblin Lackey#9, Mountain#25, Muxus, Goblin Grandee#45, Goblin Warchief#19, Goblin Lackey#10, Goblin Piledriver#15, Goblin Lackey#11, 1/1 Goblin Token#1000, Goblin Piledriver#16, 1/1 Goblin Token#1001(new)] hand=[Lightning Bolt, Skirk Prospector, Twinshot Sniper, Goblin Matron, Mountain] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30142635 --game-index 142635`
- **goblins** x270 -- T3 m1 `{land=Mountain + cast:Goblin Matron}`  
  oracle audit backstop (1300 thread-CPU s) spent before this plan was audited  
  board: board=[Mountain#24, Goblin Lackey#9, Mountain#25, Muxus, Goblin Grandee#45, Goblin Warchief#19, Goblin Lackey#10, Goblin Piledriver#15, Goblin Lackey#11, 1/1 Goblin Token#1000, Goblin Piledriver#16, 1/1 Goblin Token#1001(new)] hand=[Lightning Bolt, Skirk Prospector, Twinshot Sniper, Goblin Matron, Mountain] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30142635 --game-index 142635`
- **goblins** x270 -- T3 m1 `{no land + cast:Goblin Matron}`  
  oracle audit backstop (1300 thread-CPU s) spent before this plan was audited  
  board: board=[Mountain#24, Goblin Lackey#9, Mountain#25, Muxus, Goblin Grandee#45, Goblin Warchief#19, Goblin Lackey#10, Goblin Piledriver#15, Goblin Lackey#11, 1/1 Goblin Token#1000, Goblin Piledriver#16, 1/1 Goblin Token#1001(new)] hand=[Lightning Bolt, Skirk Prospector, Twinshot Sniper, Goblin Matron, Mountain] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30142635 --game-index 142635`
- **goblins** x270 -- T3 m1 `{land=Mountain + cast:Lightning Bolt + cast:Skirk Prospector + cast:Goblin Matron}`  
  oracle audit backstop (1300 thread-CPU s) spent before this plan was audited  
  board: board=[Mountain#24, Goblin Lackey#9, Mountain#25, Muxus, Goblin Grandee#45, Goblin Warchief#19, Goblin Lackey#10, Goblin Piledriver#15, Goblin Lackey#11, 1/1 Goblin Token#1000, Goblin Piledriver#16, 1/1 Goblin Token#1001(new)] hand=[Lightning Bolt, Skirk Prospector, Twinshot Sniper, Goblin Matron, Mountain] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30142635 --game-index 142635`
- **goblins** x270 -- T3 m1 `{no land + cast:Lightning Bolt + cast:Skirk Prospector + cast:Goblin Matron}`  
  oracle audit backstop (1300 thread-CPU s) spent before this plan was audited  
  board: board=[Mountain#24, Goblin Lackey#9, Mountain#25, Muxus, Goblin Grandee#45, Goblin Warchief#19, Goblin Lackey#10, Goblin Piledriver#15, Goblin Lackey#11, 1/1 Goblin Token#1000, Goblin Piledriver#16, 1/1 Goblin Token#1001(new)] hand=[Lightning Bolt, Skirk Prospector, Twinshot Sniper, Goblin Matron, Mountain] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30142635 --game-index 142635`
- **goblins** x270 -- T3 m1 `{land=Mountain + cast:Skirk Prospector + channel:Twinshot Sniper + cast:Goblin Matron}`  
  oracle audit backstop (1300 thread-CPU s) spent before this plan was audited  
  board: board=[Mountain#24, Goblin Lackey#9, Mountain#25, Muxus, Goblin Grandee#45, Goblin Warchief#19, Goblin Lackey#10, Goblin Piledriver#15, Goblin Lackey#11, 1/1 Goblin Token#1000, Goblin Piledriver#16, 1/1 Goblin Token#1001(new)] hand=[Lightning Bolt, Skirk Prospector, Twinshot Sniper, Goblin Matron, Mountain] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30142635 --game-index 142635`
- ... 3071 more signatures in flags.jsonl

