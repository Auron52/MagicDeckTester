# Mana-clean gate `claude-queue-20261129b`

Mana-clean gate run: 8 decks, games (seed 30000000 + game index) elves 0-4999, storage_lands 0-4999, 1_drop_burn 200000-204999, breaching_dragonstorm 235000-239999, knights 325000-329999, shadowborn_apostle 193000-197999, treasure_hunt 382000-386999, fluctuator 230000-234999; src `2227d7595738`, binary `build/PGO/mtg`, `MTG_MANA_ORACLE=2`. ISSUE classes: ENUM-GAP, APPLY-DROP, APPLY-DROP-ORDER, DOMINATED-CREATURE, DOMINATED-ONESHOT, DOMINATED-HASTE, DOMINATED-OTHER, ORACLE-GAP, UNMODELED, CAPPED, CAPPED-DECISION (disclosed, not failed: DOMINATED-LIFE). The sections below the verdict table read only the first 5000 whole flag lines per deck and class; the table's counts are exact.

## Verdict per deck

| deck | games | verdict | issues | ENUM-GAP | APPLY-DROP | APPLY-DROP-ORDER | DOMINATED-CREATURE | DOMINATED-LIFE | ORACLE-GAP | UNMODELED | CAPPED | CAPPED-DECISION | PHANTOM | CONTINUATION-DIFFERS | DROP-COVERED | DOMINATED-LAND | HIDDEN-INFO |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| elves | 5000 | issues | 64386 | 2856 | 1554 | 11344 | 15738 | 0 | 5680 | 5424 | 42 | 21748 | 63673 | 51237 | 73906 | 142675 | 11035 |
| storage_lands | 5000 | issues | 7238 | 6827 | 155 | 0 | 0 | 0 | 0 | 0 | 39 | 217 | 62052 | 22 | 4383 | 22035 | 0 |
| 1_drop_burn | 5000 | issues | 7 | 0 | 0 | 7 | 0 | 0 | 0 | 0 | 0 | 0 | 56581 | 0 | 103 | 0 | 0 |
| breaching_dragonstorm | 5000 | clean | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 411 | 0 |
| knights | 5000 | issues | 17 | 0 | 0 | 0 | 0 | 0 | 17 | 0 | 0 | 0 | 0 | 28 | 0 | 39 | 0 |
| shadowborn_apostle | 5000 | issues | 104 | 0 | 4 | 98 | 0 | 0 | 2 | 0 | 0 | 0 | 17583 | 175 | 728 | 10261 | 12 |
| treasure_hunt | 5000 | issues | 1 | 0 | 1 | 0 | 0 | 309 | 0 | 0 | 0 | 0 | 2790 | 119 | 30573 | 14914 | 3 |
| fluctuator | 5000 | issues | 4 | 0 | 4 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 6955 | 5 | 854 | 31 | 0 |

**MISS = 22275, ORACLE-GAP = 5094.** Play identity with the oracle off: byte-identical.

```
=== MANA ORACLE leftover fold: tables=4773591 folded=1379946 checked=0 mismatch=0 conflicts=0 spills=0 ===
=== MANA ORACLE pay-table memo: lookups=6948824 hits=2175233 kept=557471 budget_full=1372543 checked=0 mismatch=0 ===
=== MANA ORACLE: decisions=2358 plans=72924 skipped=0 applies=64775177 frontiers=45400543 pruned=32179613 options=71525195 engine_drops=10754 gate_rejects=43331(checked 42855, skipped 0) MISS=2164 ORACLE-GAP=579 UNMODELED=541 CAPPED=6 ms=150926732 ===
=== MANA ORACLE classes: ORACLE-GAP=579 ENUM-GAP=121 APPLY-DROP=101 APPLY-DROP-ORDER=671 PHANTOM=5050 DOMINATED-CREATURE=1271 DOMINATED-LAND=10729 CONTINUATION-DIFFERS=3501 DROP-COVERED=4029 UNMODELED=541 CAPPED=6 HIDDEN-INFO=723 CAPPED-DECISION=19009 ===
=== MANA ORACLE enum-gap rejections: noop=1001 hidden=7952 host_blind=0 cont_land=67 provider=0 ===
=== MANA ORACLE hit-only cuts: 1204309 unpayable-payment subtrees not built ===
=== MANA ORACLE order fold: 151780 order variants are an earlier order's apply (trailing activations) ===
=== MANA ORACLE decision budget: 16 decisions spent it, 18992 plans not audited ===
=== MANA ORACLE board memory: 1 searches capped by MTG_MANA_ORACLE_BOARD_MB, 38040561 pruned frontier boards and 0 hit-only outcome boards given back early ===
=== MANA ORACLE shared boards: 3158570 outcome boards held for 19308934 outcomes (16150364 shared); 0 share checks ===
=== MANA ORACLE capped-plan escalation: 3106 retried, 3078 finished ===
=== MANA ORACLE unmodeled: 1 x another order's search was partial ===
=== MANA ORACLE unmodeled: 541 x engine tapped a mana source outside any payment ===
=== MANA ORACLE unmodeled: 111 x floating pool too large to enumerate set-asides ===
=== MANA ORACLE unmodeled: 6538 x gate-rejected loop / combo variant (not driven) ===
=== MANA ORACLE rollback census: lost=893 depth0=0 depth1=7 depth2=44 depth3+=50 inconsistent=0 capped=0 unfaithful=0 no-failed-payment=0 unmodeled=0 reorder=671 off-menu=121 need_in_plan=70 need_later=31 pay_rollback_rescued=0/101 ===
```

## Per deck

| deck | decisions | plans | ENUM-GAP | APPLY-DROP | APPLY-DROP-ORDER | DOMINATED-CREATURE | ORACLE-GAP | UNMODELED | CAPPED | CAPPED-DECISION |
|---|---|---|---|---|---|---|---|---|---|---|
| elves | 37169 | 1102924 | 2856 | 1554 | 5425 | 7171 | 5075 | 5063 | 42 | 7739 |
| storage_lands | 63744 | 688928 | 5000 | 155 | 0 | 0 | 0 | 0 | 39 | 217 |
| 1_drop_burn | 31714 | 493500 | 0 | 0 | 7 | 0 | 0 | 0 | 0 | 0 |
| breaching_dragonstorm | 26033 | 115760 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| knights | 38230 | 177238 | 0 | 0 | 0 | 0 | 17 | 0 | 0 | 0 |
| shadowborn_apostle | 43066 | 383034 | 0 | 4 | 98 | 0 | 2 | 0 | 0 | 0 |
| treasure_hunt | 35285 | 736731 | 0 | 1 | 0 | 0 | 0 | 0 | 0 | 0 |
| fluctuator | 30290 | 970010 | 0 | 4 | 0 | 0 | 0 | 0 | 0 | 0 |

## Rollback census

_Lost lines: APPLY-DROP split by DEPTH -- how many of the engine's mana decisions before the failing payment must be re-made (0 = the failing payment itself had a way; 1 = the payment before it, i.e. a one-step rollback); reorder = only another cast order pays (APPLY-DROP-ORDER); off-menu = a mana gate kept it off the menu (ENUM-GAP). rescued = MTG_PAY_ROLLBACK forced on recovers the APPLY-DROP; need-later = a lost action the plan did not declare; unmodeled = every paying line rests on an engine mana choice the oracle does not drive (no depth)._

| deck | depth1 | depth2 | depth3+ | capped | reorder | off-menu | need-later |
|---|---|---|---|---|---|---|---|
| elves | 402 | 816 | 333 | 3 | 5425 | 2856 | 298 |
| storage_lands | 15 | 76 | 64 | 0 | 0 | 5000 | 6 |
| 1_drop_burn | 0 | 0 | 0 | 0 | 7 | 0 | 0 |
| shadowborn_apostle | 4 | 0 | 0 | 0 | 98 | 0 | 1 |
| treasure_hunt | 1 | 0 | 0 | 0 | 0 | 0 | 1 |
| fluctuator | 3 | 1 | 0 | 0 | 0 | 0 | 4 |

## ENUM-GAP (7856 flags, 5851 signatures)

_a mana gate kept this plan off the menu, yet an order and payment realise it, reaching a board no menu entry reaches._

- **storage_lands** x26 -- T4 m1 `{no land + cast:Drop of Honey + cast:Fall of the Titans(x1)}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Hollow Trees#28:G] ; pay2[Dwarven Hold#10:R]  
  board: board=[Hollow Trees#28, Dwarven Hold#10, Dwarven Hold#11] hand=[Crackle with Power, Maze of Ith, Seething Song, Drop of Honey, Hollow Trees, Fall of the Titans, Crackle with Power] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Storage Lands/Storage Lands.cod' --profile 'decks/Storage Lands/Storage Lands.profile.json' --games 1 --seed 30000144 --game-index 144`
- **storage_lands** x24 -- T4 m1 `{no land + cast:Drop of Honey + cast:Fall of the Titans(x2)}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Hollow Trees#28:G] ; pay2[Sandstone Needle#51:R]  
  board: board=[Hollow Trees#28, Dwarven Hold#10, Sandstone Needle#51] hand=[Seething Song, Rushwood Grove, Drop of Honey, Fall of the Titans, Drop of Honey] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Storage Lands/Storage Lands.cod' --profile 'decks/Storage Lands/Storage Lands.profile.json' --games 1 --seed 30000942 --game-index 942`
- **storage_lands** x15 -- T4 m1 `{no land + cast:Fall of the Titans(x1) + cast:Drop of Honey}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Rushwood Grove#45:G] ; pay2[Mercadian Bazaar#41:R]  
  board: board=[Rushwood Grove#45, Mercadian Bazaar#41, Rushwood Grove#46] hand=[Seething Song, Fall of the Titans, Exploration, Drop of Honey, Dwarven Hold, Sandstone Needle, Crackle with Power] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Storage Lands/Storage Lands.cod' --profile 'decks/Storage Lands/Storage Lands.profile.json' --games 1 --seed 30000571 --game-index 571`
- **storage_lands** x14 -- T4 m1 `{no land + cast:Drop of Honey + cast:Fall of the Titans(x1)}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Hollow Trees#31:G] ; pay2[Mercadian Bazaar#43:R]  
  board: board=[Hollow Trees#31, Mercadian Bazaar#43, Rushwood Grove#46] hand=[Drop of Honey, Seething Song, Drop of Honey, Crackle with Power, Dwarven Hold, Fall of the Titans] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Storage Lands/Storage Lands.cod' --profile 'decks/Storage Lands/Storage Lands.profile.json' --games 1 --seed 30000243 --game-index 243`
- **storage_lands** x12 -- T4 m1 `{no land + cast:Drop of Honey + cast:Fall of the Titans(x1)}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Rushwood Grove#45:G] ; pay2[Mercadian Bazaar#41:R]  
  board: board=[Mercadian Bazaar#41, Rushwood Grove#45, Maze of Ith#37] hand=[Seething Song, Emrakul, the Aeons Torn, Crackle with Power, Drop of Honey, Exploration, Fall of the Titans, Sandstone Needle] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Storage Lands/Storage Lands.cod' --profile 'decks/Storage Lands/Storage Lands.profile.json' --games 1 --seed 30001221 --game-index 1221`
- **storage_lands** x11 -- T4 m1 `{no land + cast:Drop of Honey + cast:Fall of the Titans(x1) + cast:Drop of Honey}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Hollow Trees#29:G] ; pay2[(float only)] ; pay3[Sandstone Needle#50:R]  
  board: board=[Hollow Trees#29, Sandstone Needle#50, Hollow Trees#31] hand=[Drop of Honey, Hickory Woodlot, Crackle with Power, Maze of Ith, Fall of the Titans, Drop of Honey] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Storage Lands/Storage Lands.cod' --profile 'decks/Storage Lands/Storage Lands.profile.json' --games 1 --seed 30002374 --game-index 2374`
- **storage_lands** x10 -- T4 m1 `{no land + cast:Fall of the Titans(x1) + cast:Drop of Honey}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Rushwood Grove#45:G] ; pay2[Dwarven Hold#10:R]  
  board: board=[Rushwood Grove#45, Dwarven Hold#10, Rushwood Grove#46] hand=[Fall of the Titans, Drop of Honey, Seething Song, Crackle with Power, Burgeoning, Tinder Farm, Lotus Bloom] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Storage Lands/Storage Lands.cod' --profile 'decks/Storage Lands/Storage Lands.profile.json' --games 1 --seed 30000321 --game-index 321`
- **storage_lands** x10 -- T4 m1 `{no land + cast:Drop of Honey + cast:Fall of the Titans(x3)}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Hollow Trees#28:G] ; pay2[Dwarven Hold#10:R Sandstone Needle#51:R]  
  board: board=[Hollow Trees#28, Dwarven Hold#10, Sandstone Needle#51] hand=[Seething Song, Rushwood Grove, Drop of Honey, Fall of the Titans, Drop of Honey] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Storage Lands/Storage Lands.cod' --profile 'decks/Storage Lands/Storage Lands.profile.json' --games 1 --seed 30000942 --game-index 942`
- **storage_lands** x10 -- T8 m1 `{no land + cast:Fall of the Titans(x6) + cast:Irencrag Feat + sac:Tinder Farm}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Lotus Bloom#33:R] ; pay2[(float only)]  
  board: board=[Stomping Ground#55, Gemstone Mine#22, Tinder Farm#57, Maze of Ith#37, Lotus Bloom#33, Tinder Farm#58, Dwarven Hold#10, Rushwood Grove#45] hand=[Fall of the Titans, Emrakul, the Aeons Torn, Irencrag Feat, Emrakul, the Aeons Torn, Emrakul, the Aeons Torn] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=8 build/Release/mtg 'decks/Storage Lands/Storage Lands.cod' --profile 'decks/Storage Lands/Storage Lands.profile.json' --games 1 --seed 30000988 --game-index 988`
- **storage_lands** x10 -- T4 m1 `{no land + cast:Fall of the Titans(x1) + cast:Burgeoning}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Rushwood Grove#45:G] ; pay2[Mercadian Bazaar#41:R]  
  board: board=[Mercadian Bazaar#41, Rushwood Grove#45, Dwarven Hold#10] hand=[Fall of the Titans, Crackle with Power, Burgeoning, Drop of Honey, Drop of Honey, Lotus Bloom, Emrakul, the Aeons Torn] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Storage Lands/Storage Lands.cod' --profile 'decks/Storage Lands/Storage Lands.profile.json' --games 1 --seed 30001371 --game-index 1371`
- **storage_lands** x10 -- T5 m1 `{no land + cast:Seething Song + cast:Fall of the Titans(x6)}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Mercadian Bazaar#41:R] ; pay2[Hickory Woodlot#26:G]  
  board: board=[Mercadian Bazaar#41, Hollow Trees#28, Tinder Farm#57, Hickory Woodlot#26] hand=[Irencrag Feat, Dwarven Hold, Seething Song, Hickory Woodlot, Fall of the Titans, Gemstone Mine, Tinder Farm] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Storage Lands/Storage Lands.cod' --profile 'decks/Storage Lands/Storage Lands.profile.json' --games 1 --seed 30002075 --game-index 2075`
- **elves** x9 -- T2 m1 `{land=Forest + cast:Priest of Titania + cast:Concordant Crossroads + cast:Elvish Clancaller}`  
  a mana gate kept this plan off the menu, but casting Concordant Crossroads > Priest of Titania > Elvish Clancaller pays every action with pay1[Forest#21:G] ; pay2[Forest#28:G Llanowar Elves#52:G] ; pay3[Priest of Titania#55:G]  
  board: board=[Forest#28, Llanowar Elves#52] hand=[Priest of Titania, Concordant Crossroads, Galadhrim Brigade, Forest, Elvish Clancaller] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30001593 --game-index 1593`
- ... 5839 more signatures in flags.jsonl

## APPLY-DROP (1718 flags, 647 signatures)

_the menu offers the plan; the engine's payment drops an action that a legal payment pays._

- **storage_lands** x48 -- T6 m1 `{no land + cast:Seething Song + cast:Fall of the Titans(x8) + cast:Seething Song + cast:Exploration}`  
  engine dropped [cast Exploration]; every action pays with pay1[Gemstone Mine#22:G Sandstone Needle#51:R Dwarven Hold#12:R] ; pay2[(float only)] ; pay3[(float only)] ; pay4[(float only)] || ROLLBACK depth2: keep the engine's first 0 mana decisions, re-make the rest (decision #3 is the payment that failed) and every action pays: pay1[Gemstone Mine#22:G Sandstone Needle#51:R Dwarven Hold#12:R] ; pay2[(float only)] ; pay3[(float only)] ; pay4[(float only)]; MTG_PAY_ROLLBACK (forced on) does not recover it  
  board: board=[Dwarven Hold#12, Gemstone Mine#22, Sandstone Needle#51] hand=[Seething Song, Fall of the Titans, Seething Song, Exploration] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Storage Lands/Storage Lands.cod' --profile 'decks/Storage Lands/Storage Lands.profile.json' --games 1 --seed 30000544 --game-index 544`
- **elves** x42 -- T4 m1 `{no land + cast:Galadhrim Brigade + cast:Genesis Wave(x2) + act:Immaculate Magistrate}`  
  engine dropped [cast Genesis Wave]; every action pays with pay1[Forest#25:G Forest#23:G Elvish Mystic#14:G] ; pay2[Marwyn, the Nurturer#54:G] ; pay3[(float only)] || ROLLBACK depth1: keep the engine's first 0 mana decisions, re-make the rest (decision #2 is the payment that failed) and every action pays: pay1[Forest#25:G Forest#23:G Elvish Mystic#14:G] ; pay2[Marwyn, the Nurturer#54:G] ; pay3[(float only)]; MTG_PAY_ROLLBACK (forced on) does not recover it  
  board: board=[Forest#25, Elvish Mystic#14, Forest#23, Marwyn, the Nurturer#54, Taunting Elf#59, Allosaurus Shepherd#2, Immaculate Magistrate#40] hand=[Galadhrim Brigade, Genesis Wave, Immaculate Magistrate] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30000125 --game-index 125`
- **elves** x21 -- T3 m1 `{no land + cast:Galadhrim Brigade + cast:Leaf-Crowned Visionary}`  
  engine dropped [cast Leaf-Crowned Visionary]; every action pays with pay1[Forest#17:G Forest#18:G Elvish Mystic#14:G] ; pay2[Marwyn, the Nurturer#54:G] || ROLLBACK depth1: keep the engine's first 0 mana decisions, re-make the rest (decision #2 is the payment that failed) and every action pays: pay1[Forest#17:G Forest#18:G Elvish Mystic#14:G] ; pay2[Marwyn, the Nurturer#54:G]; MTG_PAY_ROLLBACK (forced on) does not recover it  
  board: board=[Forest#17, Elvish Mystic#14, Forest#18, Marwyn, the Nurturer#54] hand=[Galadhrim Brigade, Galadhrim Brigade, Leaf-Crowned Visionary, Forest, Wirewood Lodge] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30000824 --game-index 824`
- **elves** x18 -- T4 m1 `{no land + cast:Ezuri, Renegade Leader + cast:Genesis Wave(x3) + cast:Joraga Warcaller + act:Immaculate Magistrate}`  
  engine dropped [cast Genesis Wave]; every action pays with pay1[Forest#27:G Forest#23:G Elvish Mystic#15:G] ; pay2[Forest#19:G] ; pay3[Marwyn, the Nurturer#54:G] ; pay4[(float only)] || ROLLBACK depth1: keep the engine's first 1 mana decision, re-make the rest (decision #3 is the payment that failed) and every action pays: pay1[(the engine's own)] ; pay2[Elvish Mystic#15:G] ; pay3[Marwyn, the Nurturer#54:G] ; pay4[(float only)]; MTG_PAY_ROLLBACK (forced on) does not recover it  
  board: board=[Forest#27, Elvish Mystic#15, Forest#23, Marwyn, the Nurturer#54, Forest#19, Leaf-Crowned Visionary#46, Immaculate Magistrate#40] hand=[Ezuri, Renegade Leader, Genesis Wave, Joraga Warcaller] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30002641 --game-index 2641`
- **elves** x14 -- T3 m1 `{no land + cast:Joraga Warcaller + cast:Ezuri, Renegade Leader}`  
  engine dropped [cast Ezuri, Renegade Leader]; every action pays with pay1[Forest#29:G Forest#30:G Llanowar Elves#50:G] ; pay2[Elvish Archdruid#8:G], reaching a board the menu's other order of these actions does not (Llanowar Elves#50 tapped by oracle only; Joraga Warcaller#43 counters engine{} oracle{0:1,}; float engine - oracle -) || ROLLBACK depth1: keep the engine's first 0 mana decisions, re-make the rest (decision #2 is the payment that failed) and every action pays: pay1[Forest#29:G Forest#30:G Llanowar Elves#50:G] ; pay2[Elvish Archdruid#8:G]; MTG_PAY_ROLLBACK (forced on) does not recover it  
  board: board=[Forest#29, Llanowar Elves#50, Forest#30, Elvish Archdruid#8] hand=[Marwyn, the Nurturer, Genesis Wave, Joraga Warcaller, Ezuri, Renegade Leader] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30000552 --game-index 552`
- **elves** x14 -- T4 m1 `{land=Forest + cast:Galadhrim Brigade + cast:Immaculate Magistrate + cast:Llanowar Elves}`  
  engine dropped [cast Llanowar Elves]; every action pays with pay1[Cavern of Souls#3:C Elvish Mystic#15:G Forest#23:G Forest#22:G Forest#29:G] ; pay2[Priest of Titania#57:G] ; pay3[(float only)] ; pay4[(float only)], reaching a board the menu's other order of these actions does not (Elvish Mystic#15 tapped by oracle only; Galadhrim Brigade#1000 only in oracle; hand size differs; library size differs; float engine - oracle -) || ROLLBACK depth2: keep the engine's first 0 mana decisions, re-make the rest (decision #3 is the payment that failed) and every action pays: pay1[Cavern of Souls#3:C Elvish Mystic#15:G Forest#23:G Forest#22:G Forest#29:G] ; pay2[Priest of Titania#57:G] ; pay3[(float onl  
  board: board=[Cavern of Souls#3, Elvish Mystic#15, Forest#23, Leaf-Crowned Visionary#46, Forest#22, Allosaurus Shepherd#2, Priest of Titania#57] hand=[Galadhrim Brigade, Forest, Immaculate Magistrate, Llanowar Elves] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30001349 --game-index 1349`
- **elves** x14 -- T3 m1 `{no land + cast:Joraga Warcaller + cast:Priest of Titania + cast:Allosaurus Shepherd}`  
  engine dropped [cast Allosaurus Shepherd]; every action pays with pay1[Forest#17:G Forest#18:G Elvish Mystic#14:G] ; pay2[Elvish Archdruid#6:G] ; pay3[(float only)], reaching a board the menu's other order of these actions does not (Elvish Mystic#14 tapped by oracle only; Joraga Warcaller#42 counters engine{} oracle{0:1,}; float engine - oracle -) || ROLLBACK depth2: keep the engine's first 0 mana decisions, re-make the rest (decision #3 is the payment that failed) and every action pays: pay1[Forest#17:G Forest#18:G Elvish Mystic#14:G] ; pay2[Elvish Archdruid#6:G] ; pay3[(float only)]; MTG_PAY_ROLLBACK (forced on) does not recover it  
  board: board=[Forest#17, Elvish Mystic#14, Forest#18, Elvish Archdruid#6] hand=[Galadhrim Brigade, Joraga Warcaller, Priest of Titania, Galadhrim Brigade, Allosaurus Shepherd, Elvish Archdruid] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30003059 --game-index 3059`
- **elves** x14 -- T3 m1 `{no land + cast:Joraga Warcaller + cast:Ezuri, Renegade Leader}`  
  engine dropped [cast Ezuri, Renegade Leader]; every action pays with pay1[Forest#26:G Forest#27:G Elvish Mystic#14:G] ; pay2[Elvish Archdruid#9:G], reaching a board the menu's other order of these actions does not (Elvish Mystic#14 tapped by oracle only; Joraga Warcaller#45 counters engine{} oracle{0:1,}; float engine - oracle -) || ROLLBACK depth1: keep the engine's first 0 mana decisions, re-make the rest (decision #2 is the payment that failed) and every action pays: pay1[Forest#26:G Forest#27:G Elvish Mystic#14:G] ; pay2[Elvish Archdruid#9:G]; MTG_PAY_ROLLBACK (forced on) does not recover it  
  board: board=[Forest#26, Elvish Mystic#14, Forest#27, Elvish Archdruid#9] hand=[Genesis Wave, Leaf-Crowned Visionary, Joraga Warcaller, Ezuri, Renegade Leader, Elvish Clancaller] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30003117 --game-index 3117`
- **storage_lands** x14 -- T5 m1 `{land=Tinder Farm + cast:Crackle with Power(x2) + cast:Seething Song + cast:Seething Song + cast:Exploration}`  
  engine dropped [cast Exploration]; every action pays with pay1[Stomping Ground#55:R Hickory Woodlot#26:G Mercadian Bazaar#41:R] ; pay2[(float only)] ; pay3[(float only)] ; pay4[(float only)] || ROLLBACK depth3+: keep the engine's first 0 mana decisions, re-make the rest (decision #4 is the payment that failed) and every action pays: pay1[Stomping Ground#55:R Hickory Woodlot#26:G Mercadian Bazaar#41:R] ; pay2[(float only)] ; pay3[(float only)] ; pay4[(float only)]; MTG_PAY_ROLLBACK (forced on) does not recover it  
  board: board=[Mercadian Bazaar#41, Stomping Ground#55, Hickory Woodlot#26] hand=[Crackle with Power, Seething Song, Tinder Farm, Rushwood Grove, Sandstone Needle, Seething Song, Gemstone Mine, Exploration] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Storage Lands/Storage Lands.cod' --profile 'decks/Storage Lands/Storage Lands.profile.json' --games 1 --seed 30000845 --game-index 845`
- **storage_lands** x14 -- T5 m1 `{land=Rushwood Grove + cast:Crackle with Power(x2) + cast:Seething Song + cast:Seething Song + cast:Exploration}`  
  engine dropped [cast Exploration]; every action pays with pay1[Stomping Ground#55:R Hickory Woodlot#26:G Mercadian Bazaar#41:R] ; pay2[(float only)] ; pay3[(float only)] ; pay4[(float only)] || ROLLBACK depth3+: keep the engine's first 0 mana decisions, re-make the rest (decision #4 is the payment that failed) and every action pays: pay1[Stomping Ground#55:R Hickory Woodlot#26:G Mercadian Bazaar#41:R] ; pay2[(float only)] ; pay3[(float only)] ; pay4[(float only)]; MTG_PAY_ROLLBACK (forced on) does not recover it  
  board: board=[Mercadian Bazaar#41, Stomping Ground#55, Hickory Woodlot#26] hand=[Crackle with Power, Seething Song, Tinder Farm, Rushwood Grove, Sandstone Needle, Seething Song, Gemstone Mine, Exploration] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Storage Lands/Storage Lands.cod' --profile 'decks/Storage Lands/Storage Lands.profile.json' --games 1 --seed 30000845 --game-index 845`
- **storage_lands** x14 -- T5 m1 `{land=Sandstone Needle + cast:Crackle with Power(x2) + cast:Seething Song + cast:Seething Song + cast:Exploration}`  
  engine dropped [cast Exploration]; every action pays with pay1[Stomping Ground#55:R Hickory Woodlot#26:G Mercadian Bazaar#41:R] ; pay2[(float only)] ; pay3[(float only)] ; pay4[(float only)] || ROLLBACK depth3+: keep the engine's first 0 mana decisions, re-make the rest (decision #4 is the payment that failed) and every action pays: pay1[Stomping Ground#55:R Hickory Woodlot#26:G Mercadian Bazaar#41:R] ; pay2[(float only)] ; pay3[(float only)] ; pay4[(float only)]; MTG_PAY_ROLLBACK (forced on) does not recover it  
  board: board=[Mercadian Bazaar#41, Stomping Ground#55, Hickory Woodlot#26] hand=[Crackle with Power, Seething Song, Tinder Farm, Rushwood Grove, Sandstone Needle, Seething Song, Gemstone Mine, Exploration] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Storage Lands/Storage Lands.cod' --profile 'decks/Storage Lands/Storage Lands.profile.json' --games 1 --seed 30000845 --game-index 845`
- **storage_lands** x14 -- T5 m1 `{no land + cast:Crackle with Power(x2) + cast:Seething Song + cast:Seething Song + cast:Exploration}`  
  engine dropped [cast Exploration]; every action pays with pay1[Stomping Ground#55:R Hickory Woodlot#26:G Mercadian Bazaar#41:R] ; pay2[(float only)] ; pay3[(float only)] ; pay4[(float only)] || ROLLBACK depth3+: keep the engine's first 0 mana decisions, re-make the rest (decision #4 is the payment that failed) and every action pays: pay1[Stomping Ground#55:R Hickory Woodlot#26:G Mercadian Bazaar#41:R] ; pay2[(float only)] ; pay3[(float only)] ; pay4[(float only)]; MTG_PAY_ROLLBACK (forced on) does not recover it  
  board: board=[Mercadian Bazaar#41, Stomping Ground#55, Hickory Woodlot#26] hand=[Crackle with Power, Seething Song, Tinder Farm, Rushwood Grove, Sandstone Needle, Seething Song, Gemstone Mine, Exploration] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Storage Lands/Storage Lands.cod' --profile 'decks/Storage Lands/Storage Lands.profile.json' --games 1 --seed 30000845 --game-index 845`
- ... 635 more signatures in flags.jsonl

## APPLY-DROP-ORDER (5530 flags, 951 signatures)

_as APPLY-DROP, but the payable realisation needs a different cast order._

- **elves** x190 -- T3 m1 `{no land + cast:Galadhrim Brigade + cast:Leaf-Crowned Visionary}`  
  engine dropped [cast Leaf-Crowned Visionary]; the order Leaf-Crowned Visionary > Galadhrim Brigade pays every action with pay1[Forest#17:G Forest#18:G] ; pay2[Priest of Titania#55:G]  
  board: board=[Forest#17, Joraga Warcaller#42, Forest#18, Priest of Titania#55] hand=[Elvish Clancaller, Galadhrim Brigade, Leaf-Crowned Visionary, Elvish Archdruid, Forest] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30000104 --game-index 104`
- **elves** x126 -- T3 m1 `{no land + cast:Elvish Archdruid + cast:Leaf-Crowned Visionary}`  
  engine dropped [cast Leaf-Crowned Visionary]; the order Leaf-Crowned Visionary > Elvish Archdruid pays every action with pay1[Forest#22:G Forest#28:G] ; pay2[Priest of Titania#55:G]  
  board: board=[Forest#22, Allosaurus Shepherd#1, Forest#28, Priest of Titania#55] hand=[Elvish Clancaller, Priest of Titania, Elvish Archdruid, Leaf-Crowned Visionary] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30000219 --game-index 219`
- **elves** x56 -- T3 m1 `{no land + cast:Galadhrim Brigade + cast:Leaf-Crowned Visionary}`  
  engine dropped [cast Leaf-Crowned Visionary]; the order Leaf-Crowned Visionary > Galadhrim Brigade pays every action with pay1[Forest#17:G Llanowar Elves#50:G] ; pay2[Priest of Titania#55:G]  
  board: board=[Forest#17, Llanowar Elves#50, Priest of Titania#55] hand=[Galadhrim Brigade, Leaf-Crowned Visionary, Galadhrim Brigade, Llanowar Elves, Forest] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30000470 --game-index 470`
- **elves** x56 -- T4 m1 `{no land + cast:Immaculate Magistrate + cast:Priest of Titania + cast:Elvish Mystic + cast:Allosaurus Shepherd + act:Immaculate Magistrate}`  
  engine dropped [cast Elvish Mystic, cast Allosaurus Shepherd]; the order act:Immaculate Magistrate@40 > Allosaurus Shepherd > Elvish Mystic > Immaculate Magistrate > Priest of Titania pays every action with pay1[Forest#17:G] ; pay2[Forest#18:G] ; pay3[Priest of Titania#55:G] ; pay4[(float only)] ; pay5[(float only)]  
  board: board=[Forest#17, Allosaurus Shepherd#1, Forest#18, Priest of Titania#55, Joraga Warcaller#42, Immaculate Magistrate#40] hand=[Genesis Wave, Immaculate Magistrate, Priest of Titania, Elvish Mystic, Allosaurus Shepherd] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30002153 --game-index 2153`
- **elves** x49 -- T5 m1 `{no land + cast:Galadhrim Brigade + cast:Genesis Wave(x1) + cast:Taunting Elf + cast:Llanowar Elves + cast:Elvish Mystic + act:Immaculate Magistrate}`  
  engine dropped [cast Genesis Wave]; the order act:Immaculate Magistrate@40 > Elvish Mystic > Llanowar Elves > Taunting Elf > Galadhrim Brigade > Genesis Wave pays every action with pay1[Forest#22:G] ; pay2[Elvish Mystic#14:G] ; pay3[Llanowar Elves#52:G] ; pay4[Priest of Titania#58:G] ; pay5[Forest#24:G] ; pay6[(float only)]  
  board: board=[Forest#22, Concordant Crossroads#4, Forest#24, Priest of Titania#58, Galadhrim Brigade#35, Immaculate Magistrate#40] hand=[Galadhrim Brigade, Genesis Wave, Taunting Elf, Llanowar Elves, Elvish Mystic] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30001579 --game-index 1579`
- **elves** x36 -- T3 m1 `{no land + cast:Elvish Archdruid + cast:Leaf-Crowned Visionary}`  
  engine dropped [cast Leaf-Crowned Visionary]; the order Leaf-Crowned Visionary > Elvish Archdruid pays every action with pay1[Forest#17:G Elvish Mystic#14:G] ; pay2[Priest of Titania#55:G]  
  board: board=[Forest#17, Elvish Mystic#14, Priest of Titania#55] hand=[Elvish Archdruid, Joraga Warcaller, Marwyn, the Nurturer, Leaf-Crowned Visionary, Leaf-Crowned Visionary, Forest] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30000034 --game-index 34`
- **elves** x35 -- T3 m1 `{no land + cast:Galadhrim Brigade + cast:Leaf-Crowned Visionary}`  
  engine dropped [cast Leaf-Crowned Visionary]; the order Leaf-Crowned Visionary > Galadhrim Brigade pays every action with pay1[Forest#17:G Elvish Mystic#14:G] ; pay2[Priest of Titania#55:G]  
  board: board=[Forest#17, Elvish Mystic#14, Priest of Titania#55] hand=[Galadhrim Brigade, Leaf-Crowned Visionary, Elvish Clancaller, Leaf-Crowned Visionary, Ezuri, Renegade Leader, Marwyn, the Nurturer] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30000252 --game-index 252`
- **elves** x35 -- T3 m1 `{no land + cast:Leaf-Crowned Visionary + cast:Leaf-Crowned Visionary + cast:Elvish Clancaller + cast:Joraga Warcaller}`  
  engine dropped [cast Joraga Warcaller]; the order Elvish Clancaller > Joraga Warcaller > Leaf-Crowned Visionary > Leaf-Crowned Visionary pays every action with pay1[Llanowar Elves#51:G Forest#25:G] ; pay2[Cavern of Souls#3:G(creature-only)] ; pay3[Priest of Titania#57:G] ; pay4[(float only)]  
  board: board=[Cavern of Souls#3, Llanowar Elves#51, Forest#25, Priest of Titania#57] hand=[Leaf-Crowned Visionary, Leaf-Crowned Visionary, Elvish Clancaller, Elvish Clancaller, Joraga Warcaller] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30001017 --game-index 1017`
- **elves** x28 -- T3 m1 `{no land + cast:Ezuri, Renegade Leader + cast:Elvish Clancaller}`  
  engine dropped [cast Elvish Clancaller]; the order Elvish Clancaller > Ezuri, Renegade Leader pays every action with pay1[Forest#17:G Forest#18:G] ; pay2[Priest of Titania#55:G]  
  board: board=[Forest#17, Joraga Warcaller#42, Forest#18, Priest of Titania#55] hand=[Ezuri, Renegade Leader, Elvish Clancaller, Elvish Clancaller, Llanowar Elves, Joraga Warcaller, Genesis Wave] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30000183 --game-index 183`
- **elves** x28 -- T3 m1 `{no land + cast:Elvish Archdruid + cast:Leaf-Crowned Visionary}`  
  engine dropped [cast Leaf-Crowned Visionary]; the order Leaf-Crowned Visionary > Elvish Archdruid pays every action with pay1[Forest#17:G Cavern of Souls#3:G(creature-only)] ; pay2[Priest of Titania#55:G]  
  board: board=[Forest#17, Allosaurus Shepherd#1, Cavern of Souls#3, Priest of Titania#55] hand=[Elvish Archdruid, Forest, Leaf-Crowned Visionary, Llanowar Elves, Priest of Titania] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30000550 --game-index 550`
- **elves** x28 -- T3 m1 `{no land + cast:Elvish Clancaller + cast:Leaf-Crowned Visionary + cast:Priest of Titania + cast:Joraga Warcaller}`  
  engine dropped [cast Joraga Warcaller]; the order Elvish Clancaller > Joraga Warcaller > Leaf-Crowned Visionary > Priest of Titania pays every action with pay1[Forest#17:G Elvish Mystic#14:G] ; pay2[Forest#18:G] ; pay3[Elvish Archdruid#6:G] ; pay4[(float only)]  
  board: board=[Forest#17, Elvish Mystic#14, Forest#18, Elvish Archdruid#6] hand=[Elvish Clancaller, Galadhrim Brigade, Leaf-Crowned Visionary, Priest of Titania, Llanowar Elves, Joraga Warcaller] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30000791 --game-index 791`
- **elves** x28 -- T3 m1 `{no land + cast:Immaculate Magistrate + cast:Allosaurus Shepherd}`  
  engine dropped [cast Allosaurus Shepherd]; the order Allosaurus Shepherd > Immaculate Magistrate pays every action with pay1[Llanowar Elves#50:G] ; pay2[Forest#17:G Priest of Titania#55:G]  
  board: board=[Forest#17, Llanowar Elves#50, Priest of Titania#55] hand=[Immaculate Magistrate, Marwyn, the Nurturer, Joraga Warcaller, Allosaurus Shepherd, Galadhrim Brigade, Taunting Elf, Leaf-Crowned Visionary] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30001047 --game-index 1047`
- ... 939 more signatures in flags.jsonl

## DOMINATED-CREATURE (7171 flags, 2388 signatures)

_the engine's payment taps a creature that could attack, where another payment keeps it untapped and loses nothing._

- **elves** x180 -- T5 m1 `{no land + cast:Joraga Warcaller + cast:Genesis Wave(x10) + act:Immaculate Magistrate + act:Immaculate Magistrate + untapcreature:Wirewood Lodge}`  
  keeps Llanowar Elves untapped (attacker) -- by paying pay1[Elvish Archdruid#6:G] ; pay2[Priest of Titania#55:G] ; pay3[(float only)] ; pay4[(float only)] ; pay5[(float only)]; the engine ended board=[Forest#17, Llanowar Elves#50(T), Priest of Titania#55, Llanowar Elves#51, Elvish Archdruid#6(T), Wirewood Lodge#60(T), Immaculate Magistrate#40(T), Immaculate Magistrate#41(T), Elvish Clancaller#10, Joraga Warcaller#42(new), Joraga Warcaller#43(new), Joraga Warcaller#44(new), Forest#18(new), Forest#19(new), Ezuri, Renegade Leader#16(new), Galadhrim Brigade#32(new), Forest#20(new), Forest#21(new), Concordant Crossroads#4(new), Priest of Titania#56(new)] hand=[] float={G}{G} life=20  
  board: board=[Forest#17, Llanowar Elves#50, Priest of Titania#55, Llanowar Elves#51, Elvish Archdruid#6, Wirewood Lodge#60, Immaculate Magistrate#40, Immaculate Magistrate#41, Elvish Clancaller#10] hand=[Joraga Warcaller, Genesis Wave] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30003432 --game-index 3432`
- **elves** x108 -- T5 m1 `{no land + cast:Joraga Warcaller + cast:Genesis Wave(x3) + act:Immaculate Magistrate + act:Immaculate Magistrate + act:Elvish Clancaller + untapcreature:Wirewood Lodge}`  
  keeps Forest untapped; keeps Llanowar Elves untapped (attacker) -- by paying pay1[Elvish Archdruid#6:G] ; pay2[(float only)] ; pay3[(float only)] ; pay4[(float only)] ; pay5[Priest of Titania#55:G] ; pay6[(float only)]; the engine ended board=[Forest#17, Llanowar Elves#50, Priest of Titania#55, Llanowar Elves#51(T), Elvish Archdruid#6(T), Wirewood Lodge#60(T), Immaculate Magistrate#40(T), Immaculate Magistrate#41(T), Elvish Clancaller#10(T), Joraga Warcaller#42(new), Joraga Warcaller#43(new), Joraga Warcaller#44(new), Forest#18(T)(new), Elvish Clancaller#11(new)] hand=[] float={G}{G}{G}{G}{G}{G} life=20  
  board: board=[Forest#17, Llanowar Elves#50, Priest of Titania#55, Llanowar Elves#51, Elvish Archdruid#6, Wirewood Lodge#60, Immaculate Magistrate#40, Immaculate Magistrate#41, Elvish Clancaller#10] hand=[Joraga Warcaller, Genesis Wave] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30003432 --game-index 3432`
- **elves** x72 -- T5 m1 `{no land + cast:Joraga Warcaller + cast:Genesis Wave(x5) + act:Immaculate Magistrate + act:Immaculate Magistrate + act:Elvish Clancaller}`  
  keeps Forest untapped x3; keeps Llanowar Elves untapped (attacker); keeps Wirewood Lodge untapped -- by paying pay1[Elvish Archdruid#6:G] ; pay2[Priest of Titania#55:G] ; pay3[(float only)] ; pay4[(float only)] ; pay5[(float only)]; the engine ended board=[Forest#17(T), Llanowar Elves#50, Priest of Titania#55(T), Llanowar Elves#51(T), Elvish Archdruid#6(T), Wirewood Lodge#60(T), Immaculate Magistrate#40(T), Immaculate Magistrate#41(T), Elvish Clancaller#10(T), Joraga Warcaller#42(new), Joraga Warcaller#43(new), Joraga Warcaller#44(new), Forest#18(T)(new), Forest#19(T)(new), Ezuri, Renegade Leader#16(new), Elvish Clancaller#11(new)] hand=[] float={G}{G}{G}{G}{G}{G}{G}{G}{G} life=20  
  board: board=[Forest#17, Llanowar Elves#50, Priest of Titania#55, Llanowar Elves#51, Elvish Archdruid#6, Wirewood Lodge#60, Immaculate Magistrate#40, Immaculate Magistrate#41, Elvish Clancaller#10] hand=[Joraga Warcaller, Genesis Wave] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30003432 --game-index 3432`
- **elves** x64 -- T5 m1 `{land=Forest + cast:Taunting Elf + cast:Leaf-Crowned Visionary + act:Immaculate Magistrate}`  
  keeps Forest untapped; keeps Llanowar Elves untapped (attacker) -- by paying pay1[Priest of Titania#58:G] ; pay2[(float only)] ; pay3[(float only)] ; pay4[(float only)] ; pay5[Forest#25:G]; the engine ended board=[Forest#25(T), Llanowar Elves#53(T), Priest of Titania#58(T), Leaf-Crowned Visionary#46, Galadhrim Brigade#34, Elvish Clancaller#10, Immaculate Magistrate#41(T), Forest#17(T)(new), Taunting Elf#59(new), Leaf-Crowned Visionary#48(new), Elvish Archdruid#7(new)] hand=[] float={G}{G}{G} life=20  
  board: board=[Forest#25, Llanowar Elves#53, Priest of Titania#58, Leaf-Crowned Visionary#46, Galadhrim Brigade#34, Elvish Clancaller#10, Immaculate Magistrate#41] hand=[Taunting Elf, Leaf-Crowned Visionary, Forest] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30001248 --game-index 1248`
- **elves** x60 -- T5 m1 `{no land + cast:Joraga Warcaller + cast:Genesis Wave(x10) + act:Immaculate Magistrate + untapcreature:Wirewood Lodge}`  
  keeps Llanowar Elves untapped (attacker) -- by paying pay1[Elvish Archdruid#6:G] ; pay2[Priest of Titania#55:G] ; pay3[(float only)] ; pay4[(float only)]; the engine ended board=[Forest#17, Llanowar Elves#50(T), Priest of Titania#55, Llanowar Elves#51, Elvish Archdruid#6(T), Wirewood Lodge#60(T), Immaculate Magistrate#40(T), Immaculate Magistrate#41, Elvish Clancaller#10, Joraga Warcaller#42(new), Joraga Warcaller#43(new), Joraga Warcaller#44(new), Forest#18(new), Forest#19(new), Ezuri, Renegade Leader#16(new), Galadhrim Brigade#32(new), Forest#20(new), Forest#21(new), Concordant Crossroads#4(new), Priest of Titania#56(new)] hand=[] float={G}{G} life=20  
  board: board=[Forest#17, Llanowar Elves#50, Priest of Titania#55, Llanowar Elves#51, Elvish Archdruid#6, Wirewood Lodge#60, Immaculate Magistrate#40, Immaculate Magistrate#41, Elvish Clancaller#10] hand=[Joraga Warcaller, Genesis Wave] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30003432 --game-index 3432`
- **elves** x49 -- T4 m1 `{no land + cast:Galadhrim Brigade}`  
  keeps Forest untapped; keeps Llanowar Elves untapped (attacker) -- by paying pay1[Priest of Titania#56:G]; the engine ended board=[Forest#25(T), Llanowar Elves#50(T), Leaf-Crowned Visionary#47, Priest of Titania#56(T), Galadhrim Brigade#34(new)] hand=[Genesis Wave, Llanowar Elves, Genesis Wave, Joraga Warcaller] float={G}{G} life=20  
  board: board=[Forest#25, Llanowar Elves#50, Leaf-Crowned Visionary#47, Priest of Titania#56] hand=[Genesis Wave, Llanowar Elves, Galadhrim Brigade, Genesis Wave, Joraga Warcaller] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30000214 --game-index 214`
- **elves** x42 -- T4 m1 `{land=Forest + cast:Taunting Elf + cast:Priest of Titania + act:Immaculate Magistrate + untapcreature:Wirewood Lodge}`  
  keeps Forest untapped x2; keeps Llanowar Elves untapped (attacker) -- by paying pay1[Marwyn, the Nurturer#54:G] ; pay2[(float only)] ; pay3[(float only)] ; pay4[(float only)]; the engine ended board=[Forest#17, Llanowar Elves#50(T), Forest#18(T), Marwyn, the Nurturer#54, Wirewood Lodge#60(T), Leaf-Crowned Visionary#46, Immaculate Magistrate#40(T), Forest#19(T)(new), Taunting Elf#59(new), Priest of Titania#55(new)] hand=[Forest] float={G}{G}{G}{G}{G} life=20  
  board: board=[Forest#17, Llanowar Elves#50, Forest#18, Marwyn, the Nurturer#54, Wirewood Lodge#60, Leaf-Crowned Visionary#46, Immaculate Magistrate#40] hand=[Forest, Taunting Elf, Forest, Priest of Titania] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30002969 --game-index 2969`
- **elves** x37 -- T4 m1 `{no land + cast:Immaculate Magistrate}`  
  keeps Forest untapped; keeps Llanowar Elves untapped (attacker) -- by paying pay1[Priest of Titania#57:G]; the engine ended board=[Forest#24(T), Llanowar Elves#50(T), Priest of Titania#57(T), Joraga Warcaller#44, Allosaurus Shepherd#1, Elvish Archdruid#7, Joraga Warcaller#43, Immaculate Magistrate#41(new)] hand=[Forest] float={G}{G}{G}{G} life=20  
  board: board=[Forest#24, Llanowar Elves#50, Priest of Titania#57, Joraga Warcaller#44, Allosaurus Shepherd#1, Elvish Archdruid#7, Joraga Warcaller#43] hand=[Immaculate Magistrate, Forest] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30000107 --game-index 107`
- **elves** x36 -- T4 m1 `{no land + cast:Elvish Clancaller + cast:Leaf-Crowned Visionary + act:Elvish Clancaller + act:Immaculate Magistrate + untapcreature:Wirewood Lodge}`  
  keeps Forest untapped; keeps Llanowar Elves untapped (attacker) -- by paying pay1[Elvish Archdruid#8:G] ; pay2[(float only)] ; pay3[Elvish Archdruid#9:G] ; pay4[(float only)] ; pay5[(float only)]; the engine ended board=[Forest#18, Llanowar Elves#53(T), Forest#25(T), Elvish Archdruid#8, Wirewood Lodge#60(T), Elvish Clancaller#13(T), Elvish Archdruid#9(T), Immaculate Magistrate#40(T), Elvish Clancaller#10(new), Leaf-Crowned Visionary#46(new), Elvish Clancaller#11(new)] hand=[] float={G}{G}{G} life=20  
  board: board=[Forest#18, Llanowar Elves#53, Forest#25, Elvish Archdruid#8, Wirewood Lodge#60, Elvish Clancaller#13, Elvish Archdruid#9, Immaculate Magistrate#40] hand=[Elvish Clancaller, Leaf-Crowned Visionary] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30000871 --game-index 871`
- **elves** x36 -- T5 m1 `{no land + cast:Joraga Warcaller + cast:Genesis Wave(x7) + act:Immaculate Magistrate + act:Immaculate Magistrate + act:Elvish Clancaller + untapcreature:Wirewood Lodge}`  
  keeps Forest untapped x3; keeps Llanowar Elves untapped (attacker) -- by paying pay1[Forest#17:G] ; pay2[Priest of Titania#55:G Elvish Archdruid#6:G Wirewood Lodge#60:C keep-floating {G}{G}{G}{G}{G}{G}{C}] ; pay3[(float only)] ; pay4[(float only)] ; pay5[keep-floating {C}]; the engine ended board=[Forest#17(T), Llanowar Elves#50, Priest of Titania#55(T), Llanowar Elves#51(T), Elvish Archdruid#6(T), Wirewood Lodge#60(T), Immaculate Magistrate#40(T), Immaculate Magistrate#41(T), Elvish Clancaller#10(T), Joraga Warcaller#42(new), Joraga Warcaller#43(new), Joraga Warcaller#44(new), Forest#18(T)(new), Forest#19(T)(new), Ezuri, Renegade Leader#16(new), Galadhrim Brigade#32(new), Forest#20(T)(new),  
  board: board=[Forest#17, Llanowar Elves#50, Priest of Titania#55, Llanowar Elves#51, Elvish Archdruid#6, Wirewood Lodge#60, Immaculate Magistrate#40, Immaculate Magistrate#41, Elvish Clancaller#10] hand=[Joraga Warcaller, Genesis Wave] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30003432 --game-index 3432`
- **elves** x36 -- T5 m1 `{no land + cast:Joraga Warcaller + cast:Genesis Wave(x6) + act:Immaculate Magistrate + act:Immaculate Magistrate + act:Elvish Clancaller}`  
  keeps Forest untapped x2; keeps Llanowar Elves untapped (attacker); keeps Wirewood Lodge untapped -- by paying pay1[Forest#17:G] ; pay2[Priest of Titania#55:G Elvish Archdruid#6:G] ; pay3[(float only)] ; pay4[(float only)] ; pay5[(float only)]; the engine ended board=[Forest#17(T), Llanowar Elves#50, Priest of Titania#55(T), Llanowar Elves#51(T), Elvish Archdruid#6(T), Wirewood Lodge#60(T), Immaculate Magistrate#40(T), Immaculate Magistrate#41(T), Elvish Clancaller#10(T), Joraga Warcaller#42(new), Joraga Warcaller#43(new), Joraga Warcaller#44(new), Forest#18(T)(new), Forest#19(T)(new), Ezuri, Renegade Leader#16(new), Galadhrim Brigade#32(new), Elvish Clancaller#11(new)] hand=[] float={G}{G}{  
  board: board=[Forest#17, Llanowar Elves#50, Priest of Titania#55, Llanowar Elves#51, Elvish Archdruid#6, Wirewood Lodge#60, Immaculate Magistrate#40, Immaculate Magistrate#41, Elvish Clancaller#10] hand=[Joraga Warcaller, Genesis Wave] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30003432 --game-index 3432`
- **elves** x36 -- T5 m1 `{no land + cast:Joraga Warcaller + cast:Genesis Wave(x5) + act:Immaculate Magistrate + act:Immaculate Magistrate + act:Elvish Clancaller + untapcreature:Wirewood Lodge}`  
  keeps Forest untapped; keeps Llanowar Elves untapped (attacker) -- by paying pay1[Forest#17:G] ; pay2[Elvish Archdruid#6:G] ; pay3[(float only)] ; pay4[(float only)] ; pay5[Priest of Titania#55:G] ; pay6[(float only)]; the engine ended board=[Forest#17, Llanowar Elves#50, Priest of Titania#55, Llanowar Elves#51(T), Elvish Archdruid#6(T), Wirewood Lodge#60(T), Immaculate Magistrate#40(T), Immaculate Magistrate#41(T), Elvish Clancaller#10(T), Joraga Warcaller#42(new), Joraga Warcaller#43(new), Joraga Warcaller#44(new), Forest#18(T)(new), Forest#19(T)(new), Ezuri, Renegade Leader#16(new), Elvish Clancaller#11(new)] hand=[] float={G}{G}{G}{G}{G}{G} life=20  
  board: board=[Forest#17, Llanowar Elves#50, Priest of Titania#55, Llanowar Elves#51, Elvish Archdruid#6, Wirewood Lodge#60, Immaculate Magistrate#40, Immaculate Magistrate#41, Elvish Clancaller#10] hand=[Joraga Warcaller, Genesis Wave] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30003432 --game-index 3432`
- ... 2376 more signatures in flags.jsonl

## ORACLE-GAP (5094 flags, 2434 signatures)

_the oracle could not reproduce the engine's own outcome -- the oracle is incomplete here._

- **elves** x49 -- T4 m1 `{no land + cast:Leaf-Crowned Visionary + cast:Llanowar Elves + cast:Immaculate Magistrate + act:Immaculate Magistrate}`  
  14 oracle outcomes, none covers the engine's -- nearest pay1[Elvish Mystic#15:G Forest#26:G] ; pay2[Elvish Archdruid#7:G] ; pay3[(float only)] ; pay4[(float only)]: Elvish Mystic#15 tapped by oracle only; Wirewood Lodge#60 tapped by engine only; Forest#26 tapped by oracle only; same core; float engine - oracle -; engine ended board=[Cavern of Souls#3, Elvish Mystic#15, Wirewood Lodge#60(T), Elvish Archdruid#7(T), Forest#26, Immaculate Magistrate#40(T), Joraga Warcaller#42, Leaf-Crowned Visionary#48(new), Llanowar Elves#53(new), Immaculate Magistrate#41(new)] hand=[] float=- life=20  
  board: board=[Cavern of Souls#3, Elvish Mystic#15, Wirewood Lodge#60, Elvish Archdruid#7, Forest#26, Immaculate Magistrate#40, Joraga Warcaller#42] hand=[Leaf-Crowned Visionary, Llanowar Elves, Immaculate Magistrate] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30001189 --game-index 1189`
- **elves** x25 -- T5 m1 `{no land + cast:Joraga Warcaller + cast:Genesis Wave(x16) + act:Immaculate Magistrate + act:Immaculate Magistrate + act:Elvish Clancaller}`  
  194 oracle outcomes, none covers the engine's -- nearest pay1[Llanowar Elves#50:G] ; pay2[Forest#17:G Priest of Titania#55:G Llanowar Elves#51:G Elvish Archdruid#6:G Wirewood Lodge#60:C] ; pay3[(float only)] ; pay4[(float only)] ; pay5[Priest of Titania#56:G]: Llanowar Elves#50 tapped by oracle only; Forest#18 tapped by engine only; Priest of Titania#56 tapped by oracle only; same core; float engine - oracle {G}{G}{G}{G}{G}{G}{G}{G}{G}; engine ended board=[Forest#17(T), Llanowar Elves#50, Priest of Titania#55(T), Llanowar Elves#51(T), Elvish Archdruid#6(T), Wirewood Lodge#60(T), Immaculate Magistrate#40(T), Immaculate Magistrate#41(T), Elvish Clancaller#10(T), Joraga Warcaller#42(new), Jorag  
  board: board=[Forest#17, Llanowar Elves#50, Priest of Titania#55, Llanowar Elves#51, Elvish Archdruid#6, Wirewood Lodge#60, Immaculate Magistrate#40, Immaculate Magistrate#41, Elvish Clancaller#10] hand=[Joraga Warcaller, Genesis Wave] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30003432 --game-index 3432`
- **elves** x25 -- T5 m1 `{no land + cast:Joraga Warcaller + cast:Genesis Wave(x15) + act:Immaculate Magistrate + act:Immaculate Magistrate + act:Elvish Clancaller}`  
  77 oracle outcomes, none covers the engine's -- nearest pay1[Llanowar Elves#50:G] ; pay2[Priest of Titania#55:G Llanowar Elves#51:G Elvish Archdruid#6:G Wirewood Lodge#60:C] ; pay3[(float only)] ; pay4[(float only)] ; pay5[Priest of Titania#56:G]: Forest#17 tapped by engine only; Llanowar Elves#50 tapped by oracle only; Priest of Titania#56 tapped by oracle only; same core; float engine - oracle {G}{G}{G}{G}{G}{G}{G}{G}{G}; engine ended board=[Forest#17(T), Llanowar Elves#50, Priest of Titania#55(T), Llanowar Elves#51(T), Elvish Archdruid#6(T), Wirewood Lodge#60(T), Immaculate Magistrate#40(T), Immaculate Magistrate#41(T), Elvish Clancaller#10(T), Joraga Warcaller#42(new), Joraga Warcaller#4  
  board: board=[Forest#17, Llanowar Elves#50, Priest of Titania#55, Llanowar Elves#51, Elvish Archdruid#6, Wirewood Lodge#60, Immaculate Magistrate#40, Immaculate Magistrate#41, Elvish Clancaller#10] hand=[Joraga Warcaller, Genesis Wave] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30003432 --game-index 3432`
- **elves** x16 -- T5 m1 `{no land + cast:Genesis Wave(x14) + act:Immaculate Magistrate + act:Immaculate Magistrate + act:Elvish Clancaller}`  
  21 oracle outcomes, none covers the engine's -- nearest pay1[Llanowar Elves#50:G Llanowar Elves#51:G Priest of Titania#55:G Elvish Archdruid#6:G Wirewood Lodge#60:C] ; pay2[(float only)] ; pay3[(float only)] ; pay4[Priest of Titania#56:G] ; pay5[Forest#17:G Forest#18:G Forest#19:G Forest#20:G Forest#21:G]: Joraga Warcaller#42 counters engine{0:9,} oracle{0:6,}; float engine - oracle -; engine ended board=[Forest#17(T), Llanowar Elves#50(T), Priest of Titania#55(T), Llanowar Elves#51(T), Elvish Archdruid#6(T), Wirewood Lodge#60(T), Immaculate Magistrate#40(T), Immaculate Magistrate#41(T), Elvish Clancaller#10(T), Joraga Warcaller#43(new), Joraga Warcaller#44(new), Forest#18(T)(new), Forest#19  
  board: board=[Forest#17, Llanowar Elves#50, Priest of Titania#55, Llanowar Elves#51, Elvish Archdruid#6, Wirewood Lodge#60, Immaculate Magistrate#40, Immaculate Magistrate#41, Elvish Clancaller#10] hand=[Joraga Warcaller, Genesis Wave] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30003432 --game-index 3432`
- **elves** x15 -- T3 m1 `{no land + cast:Leaf-Crowned Visionary + cast:Elvish Clancaller + untapcreature:Wirewood Lodge}`  
  6 oracle outcomes, none covers the engine's -- nearest pay1[Elvish Archdruid#6:G Wirewood Lodge#60:C] ; pay2[Forest#17:G Elvish Mystic#14:G]: Elvish Mystic#14 tapped by oracle only; same core; float engine - oracle {C}; engine ended board=[Forest#17(T), Elvish Mystic#14, Wirewood Lodge#60(T), Elvish Archdruid#6(T), Leaf-Crowned Visionary#46(new), Elvish Clancaller#10(new)] hand=[Immaculate Magistrate, Llanowar Elves, Genesis Wave, Elvish Clancaller] float=- life=20  
  board: board=[Forest#17, Elvish Mystic#14, Wirewood Lodge#60, Elvish Archdruid#6] hand=[Leaf-Crowned Visionary, Immaculate Magistrate, Elvish Clancaller, Llanowar Elves, Genesis Wave, Elvish Clancaller] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30000083 --game-index 83`
- **elves** x14 -- T3 m1 `{no land + cast:Elvish Clancaller + cast:Leaf-Crowned Visionary + untapcreature:Wirewood Lodge}`  
  6 oracle outcomes, none covers the engine's -- nearest pay1[Elvish Archdruid#6:G Wirewood Lodge#60:C] ; pay2[Forest#17:G Elvish Mystic#14:G]: Elvish Mystic#14 tapped by oracle only; same core; float engine - oracle {C}; engine ended board=[Forest#17(T), Elvish Mystic#14, Wirewood Lodge#60(T), Elvish Archdruid#6(T), Elvish Clancaller#10(new), Leaf-Crowned Visionary#46(new)] hand=[Llanowar Elves, Forest, Elvish Clancaller] float=- life=20  
  board: board=[Forest#17, Elvish Mystic#14, Wirewood Lodge#60, Elvish Archdruid#6] hand=[Elvish Clancaller, Llanowar Elves, Leaf-Crowned Visionary, Forest, Elvish Clancaller] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30001426 --game-index 1426`
- **elves** x14 -- T3 m1 `{land=Wirewood Lodge + cast:Leaf-Crowned Visionary + cast:Leaf-Crowned Visionary + untapcreature:Wirewood Lodge}`  
  4 oracle outcomes, none covers the engine's -- nearest pay1[Priest of Titania#55:G Wirewood Lodge#60:C] ; pay2[Forest#17:G Forest#18:G]: Forest#17 tapped by oracle only; same core; float engine - oracle {C}; engine ended board=[Forest#17, Joraga Warcaller#42, Forest#18(T), Priest of Titania#55(T), Wirewood Lodge#60(T)(new), Leaf-Crowned Visionary#46(new), Leaf-Crowned Visionary#47(new)] hand=[Marwyn, the Nurturer, Forest] float=- life=20  
  board: board=[Forest#17, Joraga Warcaller#42, Forest#18, Priest of Titania#55] hand=[Leaf-Crowned Visionary, Marwyn, the Nurturer, Wirewood Lodge, Leaf-Crowned Visionary, Forest] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30003162 --game-index 3162`
- **elves** x14 -- T3 m1 `{land=Wirewood Lodge + cast:Leaf-Crowned Visionary + cast:Leaf-Crowned Visionary}`  
  7 oracle outcomes, none covers the engine's -- nearest pay1[Priest of Titania#55:G] ; pay2[Forest#17:G Forest#18:G]: Forest#17 tapped by oracle only; Wirewood Lodge#60 tapped by engine only; same core; float engine - oracle -; engine ended board=[Forest#17, Joraga Warcaller#42, Forest#18(T), Priest of Titania#55(T), Wirewood Lodge#60(T)(new), Leaf-Crowned Visionary#46(new), Leaf-Crowned Visionary#47(new)] hand=[Marwyn, the Nurturer, Forest] float=- life=20  
  board: board=[Forest#17, Joraga Warcaller#42, Forest#18, Priest of Titania#55] hand=[Leaf-Crowned Visionary, Marwyn, the Nurturer, Wirewood Lodge, Leaf-Crowned Visionary, Forest] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30003162 --game-index 3162`
- **elves** x14 -- T3 m1 `{no land + cast:Leaf-Crowned Visionary + cast:Llanowar Elves + untapcreature:Wirewood Lodge}`  
  11 oracle outcomes, none covers the engine's -- nearest pay1[Priest of Titania#55:G] ; pay2[Forest#23:G Wirewood Lodge#60:C Llanowar Elves#51:G]: Wirewood Lodge#60 tapped by oracle only; same core; float engine - oracle {C}; engine ended board=[Forest#23(T), Concordant Crossroads#4, Wirewood Lodge#60, Priest of Titania#55(T), Llanowar Elves#51(T)(new), Leaf-Crowned Visionary#46(new)] hand=[Elvish Archdruid, Elvish Clancaller, Forest] float=- life=20  
  board: board=[Forest#23, Concordant Crossroads#4, Wirewood Lodge#60, Priest of Titania#55] hand=[Elvish Archdruid, Leaf-Crowned Visionary, Elvish Clancaller, Forest, Llanowar Elves] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30001791 --game-index 1791`
- **elves** x14 -- T4 m1 `{no land + cast:Leaf-Crowned Visionary + cast:Elvish Clancaller + cast:Allosaurus Shepherd + untapcreature:Wirewood Lodge}`  
  2 oracle outcomes, none covers the engine's -- nearest pay1[Forest#28:G Llanowar Elves#50:G] ; pay2[Priest of Titania#55:G Wirewood Lodge#60:C] ; pay3[(float only)] ; pay4[(float only)]: Forest#28 tapped by oracle only; same core; float engine - oracle {C}; engine ended board=[Forest#28, Llanowar Elves#50(T), Wirewood Lodge#60(T), Ezuri, Renegade Leader#16, Priest of Titania#55(T), Concordant Crossroads#5, Leaf-Crowned Visionary#46(new), Elvish Clancaller#10(new), Allosaurus Shepherd#1(new), Forest#24(new)] hand=[] float=- life=20  
  board: board=[Forest#28, Llanowar Elves#50, Wirewood Lodge#60, Ezuri, Renegade Leader#16, Priest of Titania#55, Concordant Crossroads#5] hand=[Leaf-Crowned Visionary, Elvish Clancaller, Allosaurus Shepherd] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30004300 --game-index 4300`
- **elves** x11 -- T3 m1 `{no land + cast:Leaf-Crowned Visionary + cast:Llanowar Elves + untapcreature:Wirewood Lodge}`  
  3 oracle outcomes, none covers the engine's -- nearest pay1[Priest of Titania#55:G Wirewood Lodge#60:C] ; pay2[Forest#17:G]: Forest#17 tapped by oracle only; same core; float engine - oracle {C}; engine ended board=[Forest#17, Allosaurus Shepherd#1, Wirewood Lodge#60(T), Priest of Titania#55(T), Leaf-Crowned Visionary#46(new), Llanowar Elves#50(new)] hand=[Genesis Wave, Forest, Galadhrim Brigade] float=- life=20  
  board: board=[Forest#17, Allosaurus Shepherd#1, Wirewood Lodge#60, Priest of Titania#55] hand=[Genesis Wave, Forest, Leaf-Crowned Visionary, Galadhrim Brigade, Llanowar Elves] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30000068 --game-index 68`
- **elves** x11 -- T3 m1 `{no land + cast:Leaf-Crowned Visionary + cast:Llanowar Elves}`  
  4 oracle outcomes, none covers the engine's -- nearest pay1[Priest of Titania#55:G] ; pay2[Forest#17:G]: Forest#17 tapped by oracle only; Wirewood Lodge#60 tapped by engine only; same core; float engine - oracle -; engine ended board=[Forest#17, Allosaurus Shepherd#1, Wirewood Lodge#60(T), Priest of Titania#55(T), Leaf-Crowned Visionary#46(new), Llanowar Elves#50(new)] hand=[Genesis Wave, Forest, Galadhrim Brigade] float=- life=20  
  board: board=[Forest#17, Allosaurus Shepherd#1, Wirewood Lodge#60, Priest of Titania#55] hand=[Genesis Wave, Forest, Leaf-Crowned Visionary, Galadhrim Brigade, Llanowar Elves] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30000068 --game-index 68`
- ... 2422 more signatures in flags.jsonl

## UNMODELED (5063 flags, 462 signatures)

_the oracle cannot drive something this plan needs, so it gives no verdict._

- **elves** x271 -- T3 m1 `{no land + cast:Genesis Wave(x1)}`  
  a mana choice the oracle does not drive: Wirewood Lodge  
  board: board=[Forest#30, Elvish Mystic#14, Wirewood Lodge#60, Priest of Titania#55, Concordant Crossroads#5] hand=[Genesis Wave, Galadhrim Brigade] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30000051 --game-index 51`
- **elves** x116 -- T4 m1 `{land=Forest + cast:Genesis Wave(x3)}`  
  a mana choice the oracle does not drive: Wirewood Lodge  
  board: board=[Forest#30, Elvish Mystic#14, Wirewood Lodge#60, Priest of Titania#55, Concordant Crossroads#5, Galadhrim Brigade#33, Galadhrim Brigade#1000] hand=[Genesis Wave, Forest] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30000051 --game-index 51`
- **elves** x86 -- T4 m1 `{no land + cast:Leaf-Crowned Visionary + cast:Genesis Wave(x6) + cast:Elvish Archdruid}`  
  a mana choice the oracle does not drive: Wirewood Lodge  
  board: board=[Cavern of Souls#3, Forest#17, Elvish Mystic#14, Concordant Crossroads#4, Wirewood Lodge#60, Leaf-Crowned Visionary#46, Priest of Titania#55, Elvish Clancaller#10] hand=[Leaf-Crowned Visionary, Genesis Wave, Elvish Archdruid] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30004187 --game-index 4187`
- **elves** x85 -- T4 m1 `{no land + cast:Taunting Elf + cast:Joraga Warcaller}`  
  a mana choice the oracle does not drive: Wirewood Lodge  
  board: board=[Forest#27, Concordant Crossroads#4, Wirewood Lodge#60, Elvish Mystic#14, Forest#29, Elvish Archdruid#7, Elvish Archdruid#8, Leaf-Crowned Visionary#49] hand=[Taunting Elf, Joraga Warcaller] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30003911 --game-index 3911`
- **elves** x78 -- T4 m1 `{no land + cast:Elvish Clancaller}`  
  a mana choice the oracle does not drive: Wirewood Lodge  
  board: board=[Forest#17, Concordant Crossroads#4, Wirewood Lodge#60, Priest of Titania#55, Forest#18, Galadhrim Brigade#32, Leaf-Crowned Visionary#46] hand=[Elvish Clancaller, Forest, Forest] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30001100 --game-index 1100`
- **elves** x75 -- T4 m1 `{no land + cast:Allosaurus Shepherd}`  
  a mana choice the oracle does not drive: Wirewood Lodge  
  board: board=[Forest#29, Llanowar Elves#51, Forest#18, Elvish Mystic#15, Llanowar Elves#53, Concordant Crossroads#5, Wirewood Lodge#60, Priest of Titania#58] hand=[Taunting Elf, Allosaurus Shepherd] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30000033 --game-index 33`
- **elves** x67 -- T4 m1 `{no land + cast:Galadhrim Brigade}`  
  a mana choice the oracle does not drive: Wirewood Lodge  
  board: board=[Forest#27, Llanowar Elves#53, Wirewood Lodge#60, Elvish Archdruid#7, Cavern of Souls#3, Leaf-Crowned Visionary#46, Elvish Archdruid#6, Elvish Mystic#14] hand=[Galadhrim Brigade, Elvish Clancaller] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30000281 --game-index 281`
- **elves** x60 -- T4 m1 `{no land + cast:Ezuri, Renegade Leader + cast:Joraga Warcaller + act:Immaculate Magistrate}`  
  a mana choice the oracle does not drive: Wirewood Lodge  
  board: board=[Forest#17, Elvish Mystic#14, Wirewood Lodge#60, Elvish Archdruid#6, Forest#18, Llanowar Elves#50, Leaf-Crowned Visionary#46, Galadhrim Brigade#32, Llanowar Elves#51, Immaculate Magistrate#40, Priest of Titania#55] hand=[Ezuri, Renegade Leader, Joraga Warcaller] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30001324 --game-index 1324`
- **elves** x56 -- T4 m1 `{no land + cast:Elvish Archdruid}`  
  a mana choice the oracle does not drive: Wirewood Lodge  
  board: board=[Forest#17, Joraga Warcaller#42, Wirewood Lodge#60, Priest of Titania#55, Leaf-Crowned Visionary#46, Elvish Mystic#14, Forest#18, Taunting Elf#59] hand=[Elvish Archdruid, Priest of Titania, Forest] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30000638 --game-index 638`
- **elves** x56 -- T4 m1 `{land=Forest + cast:Ezuri, Renegade Leader + cast:Genesis Wave(x9)}`  
  a mana choice the oracle does not drive: Wirewood Lodge  
  board: board=[Forest#17, Joraga Warcaller#42, Forest#18, Priest of Titania#55, Wirewood Lodge#60, Elvish Clancaller#10, Llanowar Elves#50, Leaf-Crowned Visionary#46] hand=[Forest, Ezuri, Renegade Leader, Genesis Wave] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30002399 --game-index 2399`
- **elves** x54 -- T4 m1 `{no land + cast:Genesis Wave(x4) + cast:Elvish Clancaller}`  
  a mana choice the oracle does not drive: Wirewood Lodge  
  board: board=[Forest#31, Elvish Mystic#15, Wirewood Lodge#60, Galadhrim Brigade#34, Priest of Titania#57, Concordant Crossroads#5] hand=[Genesis Wave, Elvish Clancaller, Forest] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30000074 --game-index 74`
- **elves** x53 -- T5 m1 `{no land + cast:Priest of Titania}`  
  a mana choice the oracle does not drive: Wirewood Lodge  
  board: board=[Forest#21, Elvish Mystic#14, Forest#29, Galadhrim Brigade#34, Wirewood Lodge#60, Leaf-Crowned Visionary#49, Joraga Warcaller#43, Forest#24, Leaf-Crowned Visionary#48] hand=[Priest of Titania] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30000023 --game-index 23`
- ... 450 more signatures in flags.jsonl

## CAPPED (81 flags, 29 signatures)

_the payment search hit MTG_MANA_ORACLE_NODES and then the _RETRY escalation (400000); the complete side is partial._

- **elves** x12 -- T5 m1 `{no land + cast:Leaf-Crowned Visionary + cast:Ezuri, Renegade Leader + act:Immaculate Magistrate}`  
  payment search hit 400000 applies (MTG_MANA_ORACLE_NODES, then _RETRY); the complete side is partial for this plan  
  board: board=[Forest#18, Llanowar Elves#52, Priest of Titania#55, Llanowar Elves#50, Elvish Archdruid#9, Marwyn, the Nurturer#54, Elvish Archdruid#6, Immaculate Magistrate#40] hand=[Genesis Wave, Leaf-Crowned Visionary, Ezuri, Renegade Leader] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30004099 --game-index 4099`
- **storage_lands** x9 -- T7 m1 `{no land + cast:Fall of the Titans(x10) + cast:Seething Song + sac:Tinder Farm + sac:Tinder Farm}`  
  payment search hit 400000 applies (MTG_MANA_ORACLE_NODES, then _RETRY); the complete side is partial for this plan  
  board: board=[Gemstone Mine#22, Exploration#18, Tinder Farm#57, Hickory Woodlot#26, Sandstone Needle#49, Hickory Woodlot#27, Rushwood Grove#45, Sandstone Needle#50, Tinder Farm#58, Tinder Farm#59, Gemstone Mine#23, Gemstone Mine#24] hand=[Fall of the Titans, Seething Song] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=7 build/Release/mtg 'decks/Storage Lands/Storage Lands.cod' --profile 'decks/Storage Lands/Storage Lands.profile.json' --games 1 --seed 30002583 --game-index 2583`
- **storage_lands** x6 -- T7 m1 `{no land + cast:Fall of the Titans(x9) + cast:Seething Song + sac:Tinder Farm}`  
  payment search hit 400000 applies (MTG_MANA_ORACLE_NODES, then _RETRY); the complete side is partial for this plan  
  board: board=[Gemstone Mine#22, Exploration#18, Tinder Farm#57, Hickory Woodlot#26, Sandstone Needle#49, Hickory Woodlot#27, Rushwood Grove#45, Sandstone Needle#50, Tinder Farm#58, Tinder Farm#59, Gemstone Mine#23, Gemstone Mine#24] hand=[Fall of the Titans, Seething Song] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=7 build/Release/mtg 'decks/Storage Lands/Storage Lands.cod' --profile 'decks/Storage Lands/Storage Lands.profile.json' --games 1 --seed 30002583 --game-index 2583`
- **elves** x5 -- T5 m1 `{no land + cast:Leaf-Crowned Visionary + cast:Ezuri, Renegade Leader + act:Immaculate Magistrate}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Forest#18, Llanowar Elves#52, Priest of Titania#55, Llanowar Elves#50, Elvish Archdruid#9, Marwyn, the Nurturer#54, Elvish Archdruid#6, Immaculate Magistrate#40] hand=[Genesis Wave, Leaf-Crowned Visionary, Ezuri, Renegade Leader] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30004099 --game-index 4099`
- **elves** x3 -- T4 m1 `{no land + cast:Genesis Wave(x17)}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Forest#17, Elvish Mystic#14, Forest#18, Priest of Titania#55, Joraga Warcaller#42, Priest of Titania#56, Priest of Titania#57, Llanowar Elves#50] hand=[Genesis Wave, Elvish Archdruid, Elvish Archdruid] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30002387 --game-index 2387`
- **elves** x3 -- T7 m1 `{no land + cast:Immaculate Magistrate + cast:Marwyn, the Nurturer + cast:Elvish Archdruid}`  
  payment search hit 400000 applies (MTG_MANA_ORACLE_NODES, then _RETRY); the complete side is partial for this plan  
  board: board=[Forest#19, Joraga Warcaller#43, Concordant Crossroads#4, Joraga Warcaller#42, Forest#30, Priest of Titania#55, Elvish Archdruid#8, Elvish Archdruid#9, Leaf-Crowned Visionary#49] hand=[Immaculate Magistrate, Marwyn, the Nurturer, Elvish Archdruid] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=7 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30002739 --game-index 2739`
- **elves** x3 -- T4 m1 `{no land + cast:Genesis Wave(x7)}`  
  payment search hit 400000 applies (MTG_MANA_ORACLE_NODES, then _RETRY); the complete side is partial for this plan  
  board: board=[Forest#17, Joraga Warcaller#42, Forest#18, Priest of Titania#55, Elvish Archdruid#6, Joraga Warcaller#43] hand=[Leaf-Crowned Visionary, Genesis Wave, Priest of Titania, Genesis Wave] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30001860 --game-index 1860`
- **storage_lands** x3 -- T6 m1 `{land=Forest + cast:Fall of the Titans(x9) + cast:Seething Song + cast:Seething Song + cast:Exploration}`  
  payment search hit 400000 applies (MTG_MANA_ORACLE_NODES, then _RETRY); the complete side is partial for this plan  
  board: board=[Stomping Ground#55, Rushwood Grove#45, Rushwood Grove#46, Tinder Farm#57, Lotus Bloom#33, Lotus Bloom#34, Sandstone Needle#49] hand=[Fall of the Titans, Seething Song, Forest, Seething Song, Forest, Exploration] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Storage Lands/Storage Lands.cod' --profile 'decks/Storage Lands/Storage Lands.profile.json' --games 1 --seed 30000017 --game-index 17`
- **storage_lands** x3 -- T6 m1 `{land=Forest + cast:Fall of the Titans(x9) + cast:Seething Song + cast:Seething Song}`  
  payment search hit 400000 applies (MTG_MANA_ORACLE_NODES, then _RETRY); the complete side is partial for this plan  
  board: board=[Stomping Ground#55, Rushwood Grove#45, Rushwood Grove#46, Tinder Farm#57, Lotus Bloom#33, Lotus Bloom#34, Sandstone Needle#49] hand=[Fall of the Titans, Seething Song, Forest, Seething Song, Forest, Exploration] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Storage Lands/Storage Lands.cod' --profile 'decks/Storage Lands/Storage Lands.profile.json' --games 1 --seed 30000017 --game-index 17`
- **storage_lands** x3 -- T7 m1 `{no land + cast:Irencrag Feat + cast:Fall of the Titans(x10) + cast:Seething Song}`  
  payment search hit 400000 applies (MTG_MANA_ORACLE_NODES, then _RETRY); the complete side is partial for this plan  
  board: board=[Gemstone Mine#22, Exploration#18, Gemstone Mine#23, Mercadian Bazaar#41, Hickory Woodlot#26, Dwarven Hold#10, Maze of Ith#37, Lotus Bloom#33, Rushwood Grove#45, Sandstone Needle#49] hand=[Irencrag Feat, Fall of the Titans, Lotus Bloom, Seething Song] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=7 build/Release/mtg 'decks/Storage Lands/Storage Lands.cod' --profile 'decks/Storage Lands/Storage Lands.profile.json' --games 1 --seed 30004085 --game-index 4085`
- **storage_lands** x3 -- T7 m1 `{no land + cast:Irencrag Feat + cast:Fall of the Titans(x10) + cast:Seething Song + suspend:Lotus Bloom}`  
  payment search hit 400000 applies (MTG_MANA_ORACLE_NODES, then _RETRY); the complete side is partial for this plan  
  board: board=[Gemstone Mine#22, Exploration#18, Gemstone Mine#23, Mercadian Bazaar#41, Hickory Woodlot#26, Dwarven Hold#10, Maze of Ith#37, Lotus Bloom#33, Rushwood Grove#45, Sandstone Needle#49] hand=[Irencrag Feat, Fall of the Titans, Lotus Bloom, Seething Song] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=7 build/Release/mtg 'decks/Storage Lands/Storage Lands.cod' --profile 'decks/Storage Lands/Storage Lands.profile.json' --games 1 --seed 30004085 --game-index 4085`
- **storage_lands** x3 -- T6 m1 `{land=Forest + cast:Seething Song + cast:Fall of the Titans(x10) + cast:Seething Song}`  
  payment search hit 400000 applies (MTG_MANA_ORACLE_NODES, then _RETRY); the complete side is partial for this plan  
  board: board=[Stomping Ground#55, Exploration#18, Gemstone Mine#22, Rushwood Grove#45, Dwarven Hold#10, Sandstone Needle#49, Lotus Bloom#33, Lotus Bloom#34, Maze of Ith#37] hand=[Seething Song, Fall of the Titans, Seething Song, Forest] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Storage Lands/Storage Lands.cod' --profile 'decks/Storage Lands/Storage Lands.profile.json' --games 1 --seed 30004865 --game-index 4865`
- ... 17 more signatures in flags.jsonl

## CAPPED-DECISION (7956 flags, 316 signatures)

_the decision spent its priced work budget (MTG_MANA_ORACLE_DECISION_S, default 1300 priced s) before this plan's audit finished, so it has no verdict._

- **elves** x372 -- T5 m1 `{no land + cast:Genesis Wave(x32) + act:Immaculate Magistrate}`  
  decision work budget (MTG_MANA_ORACLE_DECISION_S=1300 priced s) spent before this plan was audited  
  board: board=[Forest#18, Llanowar Elves#51, Priest of Titania#55, Forest#19, Elvish Archdruid#9, Joraga Warcaller#42, Elvish Mystic#15, Elvish Archdruid#7, Cavern of Souls#3, Allosaurus Shepherd#1, Forest#17, Forest#20, Llanowar Elves#50, Elvish Clancaller#13, Immaculate Magistrate#41, Leaf-Crowned Visionary#49] hand=[Genesis Wave] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30004118 --game-index 4118`
- **elves** x366 -- T5 m1 `{no land + cast:Elvish Archdruid + cast:Genesis Wave(x31) + act:Immaculate Magistrate}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Forest#29, Forest#26, Priest of Titania#55, Forest#25, Priest of Titania#57, Joraga Warcaller#44, Taunting Elf#59, Forest#21, Priest of Titania#58, Llanowar Elves#52, Leaf-Crowned Visionary#47, Immaculate Magistrate#40, Joraga Warcaller#45, Galadhrim Brigade#33] hand=[Elvish Archdruid, Genesis Wave] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30001786 --game-index 1786`
- **elves** x288 -- T5 m1 `{no land + cast:Genesis Wave(x32) + act:Allosaurus Shepherd(x1) + act:Immaculate Magistrate}`  
  decision work budget (MTG_MANA_ORACLE_DECISION_S=1300 priced s) spent before this plan was audited  
  board: board=[Forest#18, Llanowar Elves#51, Priest of Titania#55, Forest#19, Elvish Archdruid#9, Joraga Warcaller#42, Elvish Mystic#15, Elvish Archdruid#7, Cavern of Souls#3, Allosaurus Shepherd#1, Forest#17, Forest#20, Llanowar Elves#50, Elvish Clancaller#13, Immaculate Magistrate#41, Leaf-Crowned Visionary#49] hand=[Genesis Wave] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30004118 --game-index 4118`
- **elves** x288 -- T5 m1 `{no land + cast:Genesis Wave(x32) + act:Elvish Clancaller + act:Immaculate Magistrate}`  
  decision work budget (MTG_MANA_ORACLE_DECISION_S=1300 priced s) spent before this plan was audited  
  board: board=[Forest#18, Llanowar Elves#51, Priest of Titania#55, Forest#19, Elvish Archdruid#9, Joraga Warcaller#42, Elvish Mystic#15, Elvish Archdruid#7, Cavern of Souls#3, Allosaurus Shepherd#1, Forest#17, Forest#20, Llanowar Elves#50, Elvish Clancaller#13, Immaculate Magistrate#41, Leaf-Crowned Visionary#49] hand=[Genesis Wave] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30004118 --game-index 4118`
- **elves** x234 -- T5 m1 `{no land + cast:Genesis Wave(x26) + act:Allosaurus Shepherd(x1) + act:Elvish Clancaller + act:Immaculate Magistrate}`  
  decision work budget (MTG_MANA_ORACLE_DECISION_S=1300 priced s) spent before this plan was audited  
  board: board=[Forest#18, Llanowar Elves#51, Priest of Titania#55, Forest#19, Elvish Archdruid#9, Joraga Warcaller#42, Elvish Mystic#15, Elvish Archdruid#7, Cavern of Souls#3, Allosaurus Shepherd#1, Forest#17, Forest#20, Llanowar Elves#50, Elvish Clancaller#13, Immaculate Magistrate#41, Leaf-Crowned Visionary#49] hand=[Genesis Wave] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30004118 --game-index 4118`
- **elves** x158 -- T4 m1 `{no land + cast:Taunting Elf + cast:Marwyn, the Nurturer + cast:Elvish Mystic + cast:Genesis Wave(x8)}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Forest#17, Llanowar Elves#50, Forest#18, Elvish Archdruid#6, Leaf-Crowned Visionary#46, Elvish Clancaller#10, Priest of Titania#55] hand=[Taunting Elf, Marwyn, the Nurturer, Elvish Mystic, Genesis Wave] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30004689 --game-index 4689`
- **elves** x155 -- T6 m1 `{no land + cast:Galadhrim Brigade + act:Allosaurus Shepherd(x1)}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Cavern of Souls#3, Llanowar Elves#53, Priest of Titania#58, Elvish Clancaller#12, Joraga Warcaller#45, Priest of Titania#56, Llanowar Elves#51, Forest#25, Elvish Archdruid#9, Elvish Archdruid#7, Forest#21, Llanowar Elves#52, Leaf-Crowned Visionary#49, Allosaurus Shepherd#2, Joraga Warcaller#42, Marwyn, the Nurturer#54, Forest#24] hand=[Galadhrim Brigade] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30002206 --game-index 2206`
- **elves** x144 -- T4 m1 `{no land + cast:Leaf-Crowned Visionary + cast:Elvish Clancaller + cast:Galadhrim Brigade}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Forest#17, Llanowar Elves#50, Wirewood Lodge#60, Marwyn, the Nurturer#54, Forest#18, Elvish Clancaller#10, Leaf-Crowned Visionary#46, Leaf-Crowned Visionary#47] hand=[Leaf-Crowned Visionary, Elvish Clancaller, Galadhrim Brigade] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30000345 --game-index 345`
- **elves** x135 -- T4 m1 `{land=Forest + cast:Marwyn, the Nurturer + cast:Genesis Wave(x22) + cast:Elvish Mystic + act:Immaculate Magistrate}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Cavern of Souls#3, Llanowar Elves#50, Forest#17, Priest of Titania#55, Joraga Warcaller#42, Wirewood Lodge#60, Elvish Archdruid#6, Leaf-Crowned Visionary#46, Immaculate Magistrate#40, Elvish Archdruid#7, Galadhrim Brigade#32] hand=[Forest, Marwyn, the Nurturer, Genesis Wave, Elvish Mystic] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30001499 --game-index 1499`
- **elves** x135 -- T4 m1 `{no land + cast:Marwyn, the Nurturer + cast:Genesis Wave(x22) + cast:Elvish Mystic + act:Immaculate Magistrate}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Cavern of Souls#3, Llanowar Elves#50, Forest#17, Priest of Titania#55, Joraga Warcaller#42, Wirewood Lodge#60, Elvish Archdruid#6, Leaf-Crowned Visionary#46, Immaculate Magistrate#40, Elvish Archdruid#7, Galadhrim Brigade#32] hand=[Forest, Marwyn, the Nurturer, Genesis Wave, Elvish Mystic] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30001499 --game-index 1499`
- **elves** x128 -- T5 m1 `{no land + cast:Genesis Wave(x31) + cast:Priest of Titania + untapcreature:Wirewood Lodge}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Forest#17, Llanowar Elves#50, Llanowar Elves#51, Joraga Warcaller#42, Forest#18, Elvish Archdruid#6, Wirewood Lodge#60, Leaf-Crowned Visionary#46, Taunting Elf#59, Elvish Archdruid#7, Elvish Archdruid#8, Forest#19, Elvish Mystic#14, Joraga Warcaller#43, Forest#20] hand=[Genesis Wave, Priest of Titania] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30002094 --game-index 2094`
- **elves** x128 -- T4 m1 `{land=Forest + cast:Marwyn, the Nurturer + cast:Genesis Wave(x23) + act:Immaculate Magistrate + untapcreature:Wirewood Lodge}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Cavern of Souls#3, Llanowar Elves#50, Forest#17, Priest of Titania#55, Joraga Warcaller#42, Wirewood Lodge#60, Elvish Archdruid#6, Leaf-Crowned Visionary#46, Immaculate Magistrate#40, Elvish Archdruid#7, Galadhrim Brigade#32] hand=[Forest, Marwyn, the Nurturer, Genesis Wave, Elvish Mystic] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Elves/Elves.cod' --profile 'decks/Elves/Elves.profile.json' --games 1 --seed 30001499 --game-index 1499`
- ... 304 more signatures in flags.jsonl

