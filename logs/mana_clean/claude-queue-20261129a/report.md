# Mana-clean gate `claude-queue-20261129a`

Mana-clean gate run: 15 decks, games (seed 30000000 + game index) angels 335000-339999, dragons 296000-300999, dragonstorm 209000-213999, mill 67000-71999, sea_creatures 73000-77999, stuffy_doll 41000-45999, morph 15000-19999, stompy_surprise 36000-40999, selesnya_lifegain 102000-106999, midrange_burn 105000-109999, creature_giving 138000-142999, mirrorwing_dragon 24000-28999, merfolk_turns 5000-9999, unpredictable_cyclone 10000-14999, beasts 12000-16999; src `968c1e0d7071`, binary `build/PGO/mtg`, `MTG_MANA_ORACLE=2`. ISSUE classes: ENUM-GAP, APPLY-DROP, APPLY-DROP-ORDER, DOMINATED-CREATURE, DOMINATED-ONESHOT, DOMINATED-HASTE, DOMINATED-OTHER, ORACLE-GAP, UNMODELED, CAPPED, CAPPED-DECISION (disclosed, not failed: DOMINATED-LIFE). The sections below the verdict table read only the first 5000 whole flag lines per deck and class; the table's counts are exact.

## Verdict per deck

| deck | games | verdict | issues | ENUM-GAP | APPLY-DROP | APPLY-DROP-ORDER | DOMINATED-CREATURE | DOMINATED-ONESHOT | DOMINATED-LIFE | ORACLE-GAP | UNMODELED | CAPPED | CAPPED-DECISION | PHANTOM | CONTINUATION-DIFFERS | DROP-COVERED | DOMINATED-LAND | HIDDEN-INFO |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| angels | 5000 | issues | 21 | 0 | 19 | 0 | 2 | 0 | 0 | 0 | 0 | 0 | 0 | 981 | 0 | 27 | 2630 | 0 |
| dragons | 5000 | issues | 23 | 0 | 23 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 5088 | 5 | 176 | 8093 | 0 |
| dragonstorm | 5000 | issues | 107 | 2 | 3 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 102 | 13484 | 62 | 2547 | 24438 | 87 |
| mill | 5000 | issues | 82 | 82 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 418 | 307 | 384381 | 31186 | 0 |
| sea_creatures | 5000 | issues | 34 | 3 | 12 | 19 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 1251 | 0 | 0 | 1982 | 4 |
| stuffy_doll | 5000 | issues | 13 | 0 | 6 | 7 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 7071 | 180 | 367 | 4266 | 0 |
| morph | 5000 | issues | 706 | 0 | 137 | 0 | 513 | 0 | 0 | 56 | 0 | 0 | 0 | 0 | 46 | 4 | 2208 | 0 |
| stompy_surprise | 5000 | issues | 2931 | 31 | 1417 | 0 | 1480 | 0 | 0 | 3 | 0 | 0 | 0 | 9417 | 1054 | 2187 | 40491 | 12 |
| selesnya_lifegain | 5000 | issues | 6671 | 5 | 658 | 170 | 4020 | 0 | 6891 | 710 | 578 | 427 | 103 | 1620 | 3225 | 829 | 22004 | 135 |
| midrange_burn | 5000 | issues | 560 | 379 | 39 | 142 | 0 | 0 | 76 | 0 | 0 | 0 | 0 | 1296 | 0 | 4693 | 116 | 47 |
| creature_giving | 5000 | issues | 859 | 39 | 0 | 0 | 798 | 0 | 101 | 22 | 0 | 0 | 0 | 0 | 55 | 6 | 4561 | 1 |
| mirrorwing_dragon | 5000 | issues | 12218 | 9831 | 1253 | 448 | 96 | 116 | 0 | 335 | 0 | 78 | 61 | 245 | 150 | 694 | 2173 | 190 |
| merfolk_turns | 5000 | issues | 2387 | 343 | 339 | 0 | 0 | 0 | 0 | 1705 | 0 | 0 | 0 | 6958 | 5003 | 36336 | 36397 | 0 |
| unpredictable_cyclone | 5000 | issues | 39546 | 555 | 7517 | 2069 | 0 | 0 | 0 | 1908 | 0 | 0 | 27497 | 447289 | 63444 | 252673 | 120451 | 298 |
| beasts | 5000 | issues | 4546 | 191 | 919 | 318 | 0 | 0 | 0 | 3118 | 0 | 0 | 0 | 102440 | 5283 | 5444 | 60602 | 18 |

**MISS = 26821, ORACLE-GAP = 7857.** Play identity with the oracle off: byte-identical.

```
=== MANA ORACLE leftover fold: tables=217641588 folded=261675328 checked=0 mismatch=0 conflicts=0 spills=0 ===
=== MANA ORACLE pay-table memo: lookups=529809084 hits=312167496 kept=65979312 budget_full=46706450 checked=0 mismatch=0 ===
=== MANA ORACLE: decisions=520115 plans=15779590 skipped=0 applies=1832022501 frontiers=1271390403 pruned=688134975 options=1716938106 engine_drops=1359076 gate_rejects=13230737(checked 12962722, skipped 267752) MISS=28049 ORACLE-GAP=7440 UNMODELED=454 CAPPED=470 ms=151769714 ===
=== MANA ORACLE classes: ORACLE-GAP=7440 ENUM-GAP=2003 APPLY-DROP=10981 APPLY-DROP-ORDER=2705 PHANTOM=591058 DOMINATED-CREATURE=6294 DOMINATED-LIFE=6066 DOMINATED-LAND=345764 CONTINUATION-DIFFERS=78145 DROP-COVERED=689414 UNMODELED=454 CAPPED=470 HIDDEN-INFO=586 CAPPED-DECISION=27763 ===
=== MANA ORACLE enum-gap rejections: noop=8664 hidden=2561 host_blind=79 cont_land=144 provider=0 ===
=== MANA ORACLE hit-only cuts: 180697424 unpayable-payment subtrees not built ===
=== MANA ORACLE order fold: 1226476 order variants are an earlier order's apply (trailing activations) ===
=== MANA ORACLE chained feeds: 30 fed-tap reorders tried, 9 paid ===
=== MANA ORACLE feed colours: 43650074 named feed units tried, 0 paid ===
=== MANA ORACLE order fold: 72 plans past the order bound searched by fold class ===
=== MANA ORACLE hit-only cuts: 7198560 frontiers below a dropped action not built ===
=== MANA ORACLE goal fold: 13236882 plans, 6595239 frontiers not expanded, 148737 plans realised again in full, 0 checked ===
=== MANA ORACLE decision budget: 10 decisions spent it, 27753 plans not audited ===
=== MANA ORACLE board memory: 329 searches capped by MTG_MANA_ORACLE_BOARD_MB, 728976429 pruned frontier boards and 3082347 hit-only outcome boards given back early ===
=== MANA ORACLE shared boards: 134174021 outcome boards held for 540101493 outcomes (405927472 shared); 0 share checks ===
=== MANA ORACLE capped-plan escalation: 80407 retried, 79934 finished ===
=== MANA ORACLE unmodeled: 1 x another order's search was partial ===
=== MANA ORACLE unmodeled: 454 x engine tapped a mana source outside any payment ===
=== MANA ORACLE unmodeled: 105407 x floating pool too large to enumerate set-asides ===
=== MANA ORACLE unmodeled: 2345703 x gate-rejected loop / combo variant (not driven) ===
=== MANA ORACLE unmodeled: 573 x payment enumeration capped ===
=== MANA ORACLE rollback census: lost=15689 depth0=0 depth1=6599 depth2=3546 depth3+=799 inconsistent=0 capped=9 unfaithful=0 no-failed-payment=28 unmodeled=0 reorder=2705 off-menu=2003 need_in_plan=4258 need_later=6723 pay_rollback_rescued=115/10981 ===
```

## Per deck

| deck | decisions | plans | ENUM-GAP | APPLY-DROP | APPLY-DROP-ORDER | DOMINATED-CREATURE | DOMINATED-ONESHOT | ORACLE-GAP | UNMODELED | CAPPED | CAPPED-DECISION |
|---|---|---|---|---|---|---|---|---|---|---|---|
| angels | 41210 | 165913 | 0 | 19 | 0 | 2 | 0 | 0 | 0 | 0 | 0 |
| dragons | 50407 | 356063 | 0 | 23 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| dragonstorm | 38440 | 236951 | 2 | 3 | 0 | 0 | 0 | 0 | 0 | 0 | 102 |
| mill | 44965 | 4726974 | 82 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| sea_creatures | 52381 | 156023 | 3 | 12 | 19 | 0 | 0 | 0 | 0 | 0 | 0 |
| stuffy_doll | 41983 | 299652 | 0 | 6 | 7 | 0 | 0 | 0 | 0 | 0 | 0 |
| morph | 34917 | 280444 | 0 | 137 | 0 | 513 | 0 | 56 | 0 | 0 | 0 |
| stompy_surprise | 35494 | 534619 | 31 | 1417 | 0 | 1480 | 0 | 3 | 0 | 0 | 0 |
| selesnya_lifegain | 40556 | 348191 | 5 | 658 | 170 | 4020 | 0 | 710 | 578 | 427 | 103 |
| midrange_burn | 38286 | 478236 | 379 | 39 | 142 | 0 | 0 | 0 | 0 | 0 | 0 |
| creature_giving | 40913 | 328679 | 39 | 0 | 0 | 798 | 0 | 22 | 0 | 0 | 0 |
| mirrorwing_dragon | 36521 | 620008 | 5168 | 1253 | 448 | 96 | 116 | 335 | 0 | 78 | 61 |
| merfolk_turns | 52506 | 900394 | 343 | 339 | 0 | 0 | 0 | 1705 | 0 | 0 | 0 |
| unpredictable_cyclone | 59301 | 6514167 | 555 | 5000 | 2069 | 0 | 0 | 1908 | 0 | 0 | 5000 |
| beasts | 45203 | 1031827 | 191 | 919 | 318 | 0 | 0 | 3118 | 0 | 0 | 0 |

## Rollback census

_Lost lines: APPLY-DROP split by DEPTH -- how many of the engine's mana decisions before the failing payment must be re-made (0 = the failing payment itself had a way; 1 = the payment before it, i.e. a one-step rollback); reorder = only another cast order pays (APPLY-DROP-ORDER); off-menu = a mana gate kept it off the menu (ENUM-GAP). rescued = MTG_PAY_ROLLBACK forced on recovers the APPLY-DROP; need-later = a lost action the plan did not declare; unmodeled = every paying line rests on an engine mana choice the oracle does not drive (no depth)._

| deck | depth0 | depth1 | depth2 | depth3+ | capped | no-failed-payment | reorder | off-menu | rescued | need-later |
|---|---|---|---|---|---|---|---|---|---|---|
| angels | 0 | 2 | 17 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| dragons | 0 | 5 | 18 | 0 | 0 | 0 | 0 | 0 | 0 | 6 |
| dragonstorm | 0 | 0 | 0 | 3 | 0 | 0 | 0 | 2 | 0 | 1 |
| mill | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 82 | 0 | 0 |
| sea_creatures | 0 | 7 | 5 | 0 | 0 | 0 | 19 | 3 | 0 | 0 |
| stuffy_doll | 0 | 0 | 6 | 0 | 0 | 0 | 7 | 0 | 0 | 0 |
| morph | 0 | 95 | 38 | 4 | 0 | 0 | 0 | 0 | 62 | 7 |
| stompy_surprise | 0 | 1207 | 195 | 15 | 0 | 0 | 0 | 31 | 0 | 77 |
| selesnya_lifegain | 0 | 421 | 205 | 27 | 5 | 0 | 170 | 5 | 29 | 30 |
| midrange_burn | 0 | 0 | 4 | 21 | 0 | 14 | 142 | 379 | 0 | 0 |
| creature_giving | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 39 | 0 | 0 |
| mirrorwing_dragon | 59 | 949 | 194 | 51 | 0 | 0 | 448 | 5168 | 472 | 404 |
| merfolk_turns | 0 | 14 | 10 | 315 | 0 | 0 | 0 | 343 | 0 | 0 |
| unpredictable_cyclone | 0 | 3059 | 1654 | 269 | 4 | 14 | 2069 | 555 | 0 | 4271 |
| beasts | 0 | 491 | 317 | 111 | 0 | 0 | 318 | 191 | 4 | 110 |

## ENUM-GAP (6798 flags, 4255 signatures)

_a mana gate kept this plan off the menu, yet an order and payment realise it, reaching a board no menu entry reaches._

- **mirrorwing_dragon** x40 -- T2 m1 `{no land + cast:Gold Rush + cast:Elvish Mystic}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Forest#13:G Ignoble Hierarch#39:B] ; pay2[Treasure Token#1000:G]  
  board: board=[Forest#13, Ignoble Hierarch#39] hand=[Gold Rush, Frontline Heroism, Gruul Turf, Elvish Mystic, Forest, Frontline Heroism] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Mirrorwing Dragon/Mirrorwing Dragon.cod' --profile 'decks/Mirrorwing Dragon/Mirrorwing Dragon.profile.json' --games 1 --seed 30024000 --game-index 24000`
- **unpredictable_cyclone** x39 -- T2 m1 `{no land + cast:Ponder + dig:Curator of Mysteries}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Island#19:U] ; pay2[Steam Vents#45:U]  
  board: board=[Island#19] hand=[Myriad Landscape, Street Wraith, Mountain, Island, Unpredictable Cyclone, Ponder, Curator of Mysteries] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30010101 --game-index 10101`
- **unpredictable_cyclone** x36 -- T2 m1 `{no land + cast:Brainstorm + dig:Curator of Mysteries}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Steam Vents#45:U] ; pay2[Steam Vents#46:U]  
  board: board=[Steam Vents#45] hand=[Unpredictable Cyclone, Street Wraith, Mountain, Brainstorm, Scalding Tarn, Curator of Mysteries, Remand] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30010111 --game-index 10111`
- **mirrorwing_dragon** x34 -- T2 m2 `{no land + cast:Fortifying Draught@5}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Treasure Token#1000:G]  
  board: board=[Game Trail#29(T), Elvish Mystic#5(T), Sandstone Needle#54(T)(new), Treasure Token#1000(new)] hand=[Frontline Heroism, Fortifying Draught, Forest, Mirrorwing Dragon, Forest] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Mirrorwing Dragon/Mirrorwing Dragon.cod' --profile 'decks/Mirrorwing Dragon/Mirrorwing Dragon.profile.json' --games 1 --seed 30024015 --game-index 24015`
- **mirrorwing_dragon** x30 -- T2 m2 `{no land + cast:Fortifying Draught@39}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Treasure Token#1000:G]  
  board: board=[Ignoble Hierarch#39(T), Treasure Token#1000(new), Gruul Turf#37(T)(new)] hand=[Fists of Flame, Mirrorwing Dragon, Mountain, Gruul Turf, Fortifying Draught, Game Trail] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Mirrorwing Dragon/Mirrorwing Dragon.cod' --profile 'decks/Mirrorwing Dragon/Mirrorwing Dragon.profile.json' --games 1 --seed 30024011 --game-index 24011`
- **mirrorwing_dragon** x30 -- T2 m1 `{no land + cast:Gold Rush + cast:Ignoble Hierarch}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Forest#16:G Ignoble Hierarch#40:B] ; pay2[Treasure Token#1000:G]  
  board: board=[Forest#16, Ignoble Hierarch#40] hand=[Gold Rush, Sandstone Needle, Mirrorwing Dragon, Fortifying Draught, Rootbound Crag, Ignoble Hierarch] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Mirrorwing Dragon/Mirrorwing Dragon.cod' --profile 'decks/Mirrorwing Dragon/Mirrorwing Dragon.profile.json' --games 1 --seed 30024253 --game-index 24253`
- **unpredictable_cyclone** x30 -- T2 m1 `{no land + cast:Brainstorm + dig:Curator of Mysteries}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Island#20:U] ; pay2[Steam Vents#45:U]  
  board: board=[Island#20] hand=[Unpredictable Cyclone, Brainstorm, Street Wraith, Scalding Tarn, Curator of Mysteries] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30010236 --game-index 10236`
- **mirrorwing_dragon** x27 -- T2 m1 `{no land + cast:Gold Rush + cast:Ignoble Hierarch}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Forest#13:G Elvish Mystic#5:G] ; pay2[Treasure Token#1000:G]  
  board: board=[Forest#13, Elvish Mystic#5] hand=[Gold Rush, Fortifying Draught, Ignoble Hierarch, Zada, Hedron Grinder, Mountain, Sandstone Needle] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Mirrorwing Dragon/Mirrorwing Dragon.cod' --profile 'decks/Mirrorwing Dragon/Mirrorwing Dragon.profile.json' --games 1 --seed 30024066 --game-index 24066`
- **unpredictable_cyclone** x27 -- T2 m1 `{no land + cast:Ponder + dig:Curator of Mysteries}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Steam Vents#45:U] ; pay2[Steam Vents#46:U]  
  board: board=[Steam Vents#45] hand=[Island, Brainsurge, Scalding Tarn, Island, Ponder, Curator of Mysteries, Toxic Deluge] float=- life=15  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30010004 --game-index 10004`
- **mirrorwing_dragon** x25 -- T2 m2 `{no land + cast:Oracle's Restoration@39}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Treasure Token#1000:G]  
  board: board=[Game Trail#29(T), Ignoble Hierarch#39(T), Sandstone Needle#54(T)(new), Treasure Token#1000(new)] hand=[Frontline Heroism, Oracle's Restoration, Forest, Ancestral Anger] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Mirrorwing Dragon/Mirrorwing Dragon.cod' --profile 'decks/Mirrorwing Dragon/Mirrorwing Dragon.profile.json' --games 1 --seed 30024204 --game-index 24204`
- **mirrorwing_dragon** x24 -- T2 m2 `{no land + cast:Oracle's Restoration@5}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Treasure Token#1000:G]  
  board: board=[Elvish Mystic#5(T), Treasure Token#1000(new), Gruul Turf#37(T)(new)] hand=[Frontline Heroism, Ancestral Anger, Forest, Mirrorwing Dragon, Oracle's Restoration, Forest] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Mirrorwing Dragon/Mirrorwing Dragon.cod' --profile 'decks/Mirrorwing Dragon/Mirrorwing Dragon.profile.json' --games 1 --seed 30024183 --game-index 24183`
- **mirrorwing_dragon** x23 -- T2 m2 `{no land + cast:Fortifying Draught}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Treasure Token#1000:G]  
  board: board=[Forest#13(T), Forest#14(T)(new), Treasure Token#1000(new)] hand=[Gold Rush, Frontline Heroism, Zada, Hedron Grinder, Fortifying Draught] float=- life=22  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Mirrorwing Dragon/Mirrorwing Dragon.cod' --profile 'decks/Mirrorwing Dragon/Mirrorwing Dragon.profile.json' --games 1 --seed 30024142 --game-index 24142`
- ... 4243 more signatures in flags.jsonl

## APPLY-DROP (9825 flags, 2131 signatures)

_the menu offers the plan; the engine's payment drops an action that a legal payment pays._

- **unpredictable_cyclone** x314 -- T5 m1 `{land=Island + cast:Brainsurge + dig:Curator of Mysteries}`  
  engine dropped [cast Curator of Mysteries]; every action pays with pay1[Steam Vents#45:U Steam Vents#46:U Island#19:U] ; pay2[Island#23:U] ; pay3[Island#20:U], reaching a board the menu's other order of these actions does not (Steam Vents#46 tapped by oracle only; hand size differs; graveyard size differs; library size differs; spells cast differs; float engine - oracle -) || ROLLBACK depth1: keep the engine's first 0 mana decisions, re-make the rest (decision #2 is the payment that failed) and every action pays: pay1[Steam Vents#45:U Steam Vents#46:U Island#19:U] ; pay2[Island#23:U] ; pay3[Island#20:U]; a lost action was not declared in the plan; MTG_PAY_ROLLBACK (forced on) does not recove  
  board: board=[Watery Grave#59, Steam Vents#45, Island#23, Island#20, Steam Vents#46, Unpredictable Cyclone#56] hand=[Mountain, Toxic Deluge, Island, Curator of Mysteries, Emrakul, the Aeons Torn, Brainsurge] float=- life=12  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30011572 --game-index 11572`
- **unpredictable_cyclone** x272 -- T4 m1 `{land=Mountain + dig:Curator of Mysteries}`  
  engine dropped [cast Ponder]; every action pays with pay1[Island#19:U] ; pay2[Steam Vents#45:U Watery Grave#59:U Mountain#25:R Cascade Bluffs#10:UU] ; pay3[(float only)], reaching a board the menu's other order of these actions does not (Cascade Bluffs#10 tapped by oracle only; graveyard size differs; library size differs; spells cast differs; float engine - oracle -) || ROLLBACK depth1: keep the engine's first 1 mana decision, re-make the rest (decision #3 is the payment that failed) and every action pays: pay1[(the engine's own)] ; pay2[Steam Vents#45:U Watery Grave#59:U Mountain#25:R Cascade Bluffs#10:UU] ; pay3[(float only)]; a lost action was not declared in the plan; MTG_PAY_ROLLBACK (  
  board: board=[Cascade Bluffs#10, Steam Vents#45, Watery Grave#59, Island#19, Unpredictable Cyclone#55, Emrakul, the Aeons Torn#15] hand=[Brainsurge, Ponder, Mountain, Emrakul, the Aeons Torn, Curator of Mysteries] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30010433 --game-index 10433`
- **unpredictable_cyclone** x272 -- T5 m1 `{land=Myriad Landscape + dig:Curator of Mysteries}`  
  engine dropped [cast Brainstorm]; every action pays with pay1[Island#23:U] ; pay2[Steam Vents#45:U Cascade Bluffs#10:C Watery Grave#59:U] ; pay3[Steam Vents#46:U], reaching a board the menu's other order of these actions does not (Curator of Mysteries#14 only in oracle; hand cards differ; graveyard cards differ (engine vs oracle: +Remand -Brainsurge); library size differs; float engine {U} oracle -) || ROLLBACK depth1: keep the engine's first 1 mana decision, re-make the rest (decision #3 is the payment that failed) and every action pays: pay1[(the engine's own)] ; pay2[Steam Vents#45:U Cascade Bluffs#10:C Watery Grave#59:U] ; pay3[Steam Vents#46:U]; a lost action was not declared in the pla  
  board: board=[Steam Vents#45, Cascade Bluffs#10, Steam Vents#46, Watery Grave#59, Island#23, Unpredictable Cyclone#55, Emrakul, the Aeons Torn#18] hand=[Brainsurge, Myriad Landscape, Curator of Mysteries, Brainstorm, Remand, Myriad Landscape] float=- life=9  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30013253 --game-index 13253`
- **unpredictable_cyclone** x240 -- T5 m1 `{no land + cast:Brainsurge + dig:Curator of Mysteries}`  
  engine dropped [cast Brainstorm, cast Curator of Mysteries]; every action pays with pay1[Steam Vents#46:U Steam Vents#45:U Xander's Lounge#60:U] ; pay2[Watery Grave#59:U] ; pay3[Island#23:U] || ROLLBACK depth2: keep the engine's first 0 mana decisions, re-make the rest (decision #3 is the payment that failed) and every action pays: pay1[Steam Vents#46:U Steam Vents#45:U Xander's Lounge#60:U] ; pay2[Watery Grave#59:U] ; pay3[Island#23:U]; a lost action was not declared in the plan; MTG_PAY_ROLLBACK (forced on) does not recover it  
  board: board=[Steam Vents#46, Island#23, Xander's Lounge#60, Myriad Landscape#30, Steam Vents#45, Unpredictable Cyclone#57, Curator of Mysteries#13, Emrakul, the Aeons Torn#18] hand=[Brainstorm, Scalding Tarn, Curator of Mysteries, Brainsurge] float=- life=10  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30011836 --game-index 11836`
- **unpredictable_cyclone** x228 -- T4 m1 `{land=Island + dig:Curator of Mysteries}`  
  engine dropped [cast Brainstorm]; every action pays with pay1[Island#23:U] ; pay2[Myriad Landscape#29:C Cascade Bluffs#10:C Island#22:U] ; pay3[Steam Vents#46:U] || ROLLBACK depth1: keep the engine's first 1 mana decision, re-make the rest (decision #3 is the payment that failed) and every action pays: pay1[(the engine's own)] ; pay2[Myriad Landscape#29:C Cascade Bluffs#10:C Island#23:U] ; pay3[Steam Vents#46:U]; a lost action was not declared in the plan; MTG_PAY_ROLLBACK (forced on) does not recover it  
  board: board=[Myriad Landscape#29, Steam Vents#46, Cascade Bluffs#10, Island#22, Unpredictable Cyclone#57, Emrakul, the Aeons Torn#17] hand=[Curator of Mysteries, Brainsurge, Island, Brainstorm] float=- life=13  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30013672 --game-index 13672`
- **unpredictable_cyclone** x176 -- T5 m1 `{land=Scalding Tarn + cast:Brainstorm + dig:Curator of Mysteries}`  
  engine dropped [cast Seething Song]; every action pays with pay1[Island#19:U Cascade Bluffs#10:UR] ; pay2[Myriad Landscape#28:C Mountain#25:R] ; pay3[Steam Vents#45:U] ; pay4[(float only)], reaching a board the menu's other order of these actions does not (Plains#100013 only in engine; Cascade Bluffs#10 tapped by oracle only; Steam Vents#46 only in engine; Unclaimed Territory#100044 only in oracle; Xander's Lounge#60 only in oracle; life engine 8 oracle 10; library order differs at 9; float engine {R}{R}{R}{R}{R} oracle {R}{R}{R}{R}{R}) || ROLLBACK depth2: keep the engine's first 0 mana decisions, re-make the rest (decision #3 is the payment that failed) and every action pays: pay1[Island#19  
  board: board=[Steam Vents#45, Cascade Bluffs#10, Island#19, Myriad Landscape#28, Mountain#25, Unpredictable Cyclone#55, Emrakul, the Aeons Torn#15] hand=[Curator of Mysteries, Scalding Tarn, Brainstorm, Unpredictable Cyclone, Seething Song] float=- life=13  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30012544 --game-index 12544`
- **unpredictable_cyclone** x160 -- T5 m1 `{land=Mountain + act:Myriad Landscape(x1) + dig:Curator of Mysteries}`  
  engine dropped [cast Brainstorm]; every action pays with pay1[Steam Vents#46:U Mountain#26:R] ; pay2[Island#19:U] ; pay3[Island#20:U Island#22:U Cascade Bluffs#10:C] ; pay4[Island#23:U] || ROLLBACK depth1: keep the engine's first 2 mana decisions, re-make the rest (decision #4 is the payment that failed) and every action pays: pay1[(the engine's own)] ; pay2[(the engine's own)] ; pay3[Island#23:U Steam Vents#46:U Mountain#26:R Cascade Bluffs#10:UU] ; pay4[(float only)]; a lost action was not declared in the plan; MTG_PAY_ROLLBACK (forced on) does not recover it  
  board: board=[Island#19, Island#20, Cascade Bluffs#10, Island#22, Island#23, Myriad Landscape#30, Unpredictable Cyclone#58, Emrakul, the Aeons Torn#17, Steam Vents#46] hand=[Brainsurge, Mountain, Curator of Mysteries, Curator of Mysteries, Brainstorm] float=- life=13  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30010254 --game-index 10254`
- **unpredictable_cyclone** x158 -- T5 m1 `{land=Mountain + cast:Brainsurge + dig:Street Wraith}`  
  engine dropped [cast Curator of Mysteries]; every action pays with pay1[Myriad Landscape#28:C Mountain#25:R Cascade Bluffs#10:UU] ; pay2[(float only)] ; pay3[Island#23:U] ; pay4[(float only)], reaching a board the menu's other order of these actions does not (Cascade Bluffs#10 tapped by oracle only; Island#22 tapped by engine only; Mountain#25 tapped by oracle only; life engine 16 oracle 14; hand size differs; library size differs; spells cast differs; float engine - oracle -) || ROLLBACK depth1: keep the engine's first 0 mana decisions, re-make the rest (decision #2 is the payment that failed) and every action pays: pay1[Myriad Landscape#28:C Mountain#25:R Cascade Bluffs#10:UU] ; pay2[(floa  
  board: board=[Island#23, Myriad Landscape#28, Cascade Bluffs#10, Island#22, Island#19, Unpredictable Cyclone#58, Emrakul, the Aeons Torn#17] hand=[Brainsurge, Curator of Mysteries, Ulamog, the Infinite Gyre, Street Wraith, Mountain] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30012046 --game-index 12046`
- **unpredictable_cyclone** x138 -- T5 m1 `{land=Island + dig:Curator of Mysteries}`  
  engine dropped [cast Brainstorm, cast Ponder]; every action pays with pay1[Island#23:U] ; pay2[Steam Vents#45:U Mountain#27:R] ; pay3[Island#20:U] ; pay4[Island#22:U], reaching a board the menu's other order of these actions does not (Steam Vents#45 tapped by oracle only; Mountain#27 tapped by oracle only; library order differs at 0; spells cast differs; float engine - oracle -) || ROLLBACK depth2: keep the engine's first 1 mana decision, re-make the rest (decision #4 is the payment that failed) and every action pays: pay1[(the engine's own)] ; pay2[Steam Vents#45:U Mountain#27:R] ; pay3[Island#23:U] ; pay4[Island#22:U]; a lost action was not declared in the plan; MTG_PAY_ROLLBACK (forced on  
  board: board=[Steam Vents#45, Myriad Landscape#28, Island#20, Island#22, Mountain#27, Unpredictable Cyclone#55, Emrakul, the Aeons Torn#16, Curator of Mysteries#12] hand=[Curator of Mysteries, Brainstorm, Ponder, Remand, Island] float=- life=13  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30012792 --game-index 12792`
- **unpredictable_cyclone** x128 -- T5 m1 `{no land + act:Myriad Landscape(x1) + dig:Curator of Mysteries}`  
  engine dropped [cast Brainstorm]; every action pays with pay1[Cascade Bluffs#10:C Steam Vents#46:U] ; pay2[Island#19:U] ; pay3[Island#20:U Island#22:U Mountain#26:R] ; pay4[Island#23:U] || ROLLBACK depth1: keep the engine's first 2 mana decisions, re-make the rest (decision #4 is the payment that failed) and every action pays: pay1[(the engine's own)] ; pay2[(the engine's own)] ; pay3[Island#23:U Steam Vents#46:U Mountain#26:R Cascade Bluffs#10:UU] ; pay4[(float only)]; a lost action was not declared in the plan; MTG_PAY_ROLLBACK (forced on) does not recover it  
  board: board=[Island#19, Island#20, Cascade Bluffs#10, Island#22, Island#23, Myriad Landscape#30, Unpredictable Cyclone#58, Emrakul, the Aeons Torn#17, Steam Vents#46] hand=[Brainsurge, Mountain, Curator of Mysteries, Curator of Mysteries, Brainstorm] float=- life=13  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30010254 --game-index 10254`
- **unpredictable_cyclone** x124 -- T5 m1 `{land=Island + cast:Brainsurge + cast:Brainstorm + dig:Curator of Mysteries}`  
  engine dropped [cast Curator of Mysteries]; every action pays with pay1[Island#20:U Island#22:U Island#21:U] ; pay2[Steam Vents#45:U Steam Vents#46:U] ; pay3[(float only)] ; pay4[(float only)], reaching a board the menu's other order of these actions does not (Watery Grave#59 tapped by engine only; Island#23 tapped by engine only; life engine 5 oracle 3; hand size differs; graveyard size differs; library size differs; spells cast differs; float engine {R}{R}{R}{R}{R} oracle -) || ROLLBACK depth1: keep the engine's first 1 mana decision, re-make the rest (decision #3 is the payment that failed) and every action pays: pay1[(the engine's own)] ; pay2[Steam Vents#45:U Steam Vents#46:U] ; pay3[(f  
  board: board=[Steam Vents#45, Steam Vents#46, Watery Grave#59, Island#20, Island#22, Unpredictable Cyclone#55, Emrakul, the Aeons Torn#18, Curator of Mysteries#14, Island#23] hand=[Island, Curator of Mysteries, Brainsurge, Brainstorm, Unpredictable Cyclone] float=- life=5  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30010121 --game-index 10121`
- **unpredictable_cyclone** x116 -- T4 m1 `{no land + cast:Brainsurge + dig:Curator of Mysteries}`  
  engine dropped [cast Ponder, cast Curator of Mysteries]; every action pays with pay1[Steam Vents#46:U Steam Vents#45:U Island#22:U] ; pay2[Watery Grave#59:U] ; pay3[Island#20:U] ; pay4[(float only)] || ROLLBACK depth2: keep the engine's first 0 mana decisions, re-make the rest (decision #3 is the payment that failed) and every action pays: pay1[Steam Vents#46:U Steam Vents#45:U Island#22:U] ; pay2[Watery Grave#59:U] ; pay3[Island#20:U] ; pay4[(float only)]; a lost action was not declared in the plan; MTG_PAY_ROLLBACK (forced on) does not recover it  
  board: board=[Steam Vents#46, Steam Vents#45, Island#22, Island#20, Island#21, Unpredictable Cyclone#55, Emrakul, the Aeons Torn#18] hand=[Ponder, Curator of Mysteries, Unpredictable Cyclone, Brainsurge] float=- life=11  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30011975 --game-index 11975`
- ... 2119 more signatures in flags.jsonl

## APPLY-DROP-ORDER (3173 flags, 966 signatures)

_as APPLY-DROP, but the payable realisation needs a different cast order._

- **beasts** x40 -- T2 m1 `{land=Forest + cast:Utopia Sprawl(x5)@12 + cast:Wild Growth@2}`  
  engine dropped [cast Wild Growth]; the order Wild Growth > Utopia Sprawl pays every action with pay1[Forest#12:G] ; pay2[Cavern of Souls#2:C]  
  board: board=[Cavern of Souls#2] hand=[Utopia Sprawl, Elder Gargaroth, Forest, Elder Gargaroth, Contested Cliffs, Wild Growth, Wild Growth, Garruk, Primal Hunter] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Beasts/Beasts.cod' --profile 'decks/Beasts/Beasts.profile.json' --games 1 --seed 30012765 --game-index 12765`
- **unpredictable_cyclone** x28 -- T4 m1 `{land=Island + cast:Seething Song + cast:Curator of Mysteries + dig:Unpredictable Cyclone}`  
  engine dropped [cast Seething Song]; the order Seething Song > dig:Unpredictable Cyclone > Curator of Mysteries pays every action with pay1[Steam Vents#46:U Steam Vents#45:R Island#20:U] ; pay2[Cascade Bluffs#10:UU] ; pay3[(float only)]  
  board: board=[Steam Vents#46, Steam Vents#45, Cascade Bluffs#10] hand=[Unpredictable Cyclone, Scalding Tarn, Seething Song, Brainstorm, Curator of Mysteries, Street Wraith, Curator of Mysteries, Island] float=- life=15  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30010041 --game-index 10041`
- **unpredictable_cyclone** x24 -- T5 m1 `{no land + cast:Curator of Mysteries + cast:Seething Song + dig:Unpredictable Cyclone}`  
  engine dropped [cast Seething Song]; the order Seething Song > Curator of Mysteries > dig:Unpredictable Cyclone pays every action with pay1[Steam Vents#45:U Steam Vents#46:R Myriad Landscape#28:C] ; pay2[Cascade Bluffs#10:UU] ; pay3[(float only)] ; pay4[Watery Grave#59:U]  
  board: board=[Steam Vents#45, Myriad Landscape#28, Steam Vents#46, Cascade Bluffs#10] hand=[Unpredictable Cyclone, Scalding Tarn, Brainstorm, Curator of Mysteries, Seething Song, Long-Term Plans, Blood Crypt, Scalding Tarn] float=- life=15  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30010456 --game-index 10456`
- **beasts** x24 -- T6 m1 `{no land + cast:Urza's Incubator + cast:Herald of Ilharg + cast:Migloz, Maze Crusher + cast:Elder Gargaroth}`  
  engine dropped [cast Elder Gargaroth, cast Urza's Incubator]; the order Urza's Incubator > Elder Gargaroth > Herald of Ilharg > Migloz, Maze Crusher pays every action with pay1[Stomping Ground#40:R Forest#12:G Nykthos, Shrine to Nyx#35:G] ; pay2[(float only)] ; pay3[(float only)] ; pay4[Cavern of Souls#2:R(creature-only)]  
  board: board=[Cavern of Souls#2, Stomping Ground#40, Forest#12, Bloated Contaminator#1, Utopia Sprawl#45@40, Garruk's Harbinger#18, Nykthos, Shrine to Nyx#35, Woodland Bellower#60, Krosan Warchief#29] hand=[Urza's Incubator, Herald of Ilharg, Migloz, Maze Crusher, Elder Gargaroth] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Beasts/Beasts.cod' --profile 'decks/Beasts/Beasts.profile.json' --games 1 --seed 30014201 --game-index 14201`
- **unpredictable_cyclone** x22 -- T4 m1 `{land=Cascade Bluffs + cast:Seething Song + cast:Curator of Mysteries + dig:Unpredictable Cyclone}`  
  engine dropped [cast Seething Song]; the order Seething Song > dig:Unpredictable Cyclone > Curator of Mysteries pays every action with pay1[Steam Vents#45:U Steam Vents#46:R Watery Grave#59:U] ; pay2[Cascade Bluffs#10:UU] ; pay3[(float only)]  
  board: board=[Steam Vents#45, Steam Vents#46, Watery Grave#59] hand=[Seething Song, Curator of Mysteries, Curator of Mysteries, Unpredictable Cyclone, Cascade Bluffs, Myriad Landscape] float=- life=12  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30010670 --game-index 10670`
- **unpredictable_cyclone** x22 -- T4 m1 `{no land + cast:Curator of Mysteries + cast:Seething Song + cast:Long-Term Plans + dig:Street Wraith}`  
  engine dropped [cast Seething Song, cast Long-Term Plans]; the order Seething Song > Curator of Mysteries > Long-Term Plans > dig:Street Wraith pays every action with pay1[Island#20:U Blood Crypt#1:R Myriad Landscape#28:C] ; pay2[Cascade Bluffs#10:UU] ; pay3[Xander's Lounge#60:U] ; pay4[(float only)]  
  board: board=[Cascade Bluffs#10, Xander's Lounge#60, Island#20, Blood Crypt#1, Unpredictable Cyclone#55, Emrakul, the Aeons Torn#18, Myriad Landscape#28] hand=[Street Wraith, Curator of Mysteries, Seething Song, Long-Term Plans] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30013144 --game-index 13144`
- **unpredictable_cyclone** x19 -- T4 m1 `{land=Cascade Bluffs + cast:Seething Song + cast:Curator of Mysteries + dig:Unpredictable Cyclone}`  
  engine dropped [cast Seething Song]; the order Seething Song > dig:Unpredictable Cyclone > Curator of Mysteries pays every action with pay1[Steam Vents#45:U Steam Vents#46:R Island#19:U] ; pay2[Cascade Bluffs#10:UU] ; pay3[(float only)]  
  board: board=[Steam Vents#45, Steam Vents#46, Island#19] hand=[Street Wraith, Mountain, Seething Song, Unpredictable Cyclone, Seething Song, Curator of Mysteries, Street Wraith, Cascade Bluffs] float=- life=14  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30011174 --game-index 11174`
- **unpredictable_cyclone** x18 -- T4 m1 `{land=Scalding Tarn + cast:Curator of Mysteries + cast:Seething Song + dig:Unpredictable Cyclone}`  
  engine dropped [cast Seething Song]; the order Seething Song > Curator of Mysteries > dig:Unpredictable Cyclone pays every action with pay1[Steam Vents#45:U Myriad Landscape#28:C Steam Vents#46:R] ; pay2[Cascade Bluffs#10:UU] ; pay3[(float only)]  
  board: board=[Cascade Bluffs#10, Steam Vents#45, Myriad Landscape#28] hand=[Unpredictable Cyclone, Scalding Tarn, Curator of Mysteries, Island, Seething Song, Island, Street Wraith] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30010762 --game-index 10762`
- **unpredictable_cyclone** x18 -- T5 m1 `{land=Steam Vents + cast:Seething Song + cast:Brainstorm + cast:Unpredictable Cyclone + dig:Street Wraith}`  
  engine dropped [cast Seething Song]; the order Brainstorm > Seething Song > Unpredictable Cyclone > dig:Street Wraith pays every action with pay1[Steam Vents#46:U] ; pay2[Mountain#25:R Island#19:U Island#20:U] ; pay3[Island#21:U keep-floating {R}] ; pay4[(float only)] ; pay5[(float only)]  
  board: board=[Mountain#25, Island#19, Island#20, Island#21] hand=[Street Wraith, Seething Song, Unpredictable Cyclone, Brainstorm, Seething Song, Ponder, Brainsurge, Steam Vents] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30012300 --game-index 12300`
- **beasts** x18 -- T2 m1 `{land=Stomping Ground + cast:Utopia Sprawl(x5)@38 + cast:Wild Growth@2}`  
  engine dropped [cast Wild Growth]; the order Wild Growth > Utopia Sprawl pays every action with pay1[Stomping Ground#38:G] ; pay2[Cavern of Souls#2:C]  
  board: board=[Cavern of Souls#2] hand=[Utopia Sprawl, Contested Cliffs, Wooded Foothills, Craterhoof Behemoth, Wild Growth, Cragplate Baloth, Stomping Ground] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Beasts/Beasts.cod' --profile 'decks/Beasts/Beasts.profile.json' --games 1 --seed 30012116 --game-index 12116`
- **unpredictable_cyclone** x15 -- T4 m1 `{land=Scalding Tarn + cast:Seething Song + cast:Curator of Mysteries + dig:Unpredictable Cyclone}`  
  engine dropped [cast Seething Song]; the order Seething Song > dig:Unpredictable Cyclone > Curator of Mysteries pays every action with pay1[Steam Vents#46:U Steam Vents#45:R Watery Grave#59:U] ; pay2[Cascade Bluffs#10:UU] ; pay3[(float only)]  
  board: board=[Steam Vents#46, Steam Vents#45, Cascade Bluffs#10] hand=[Unpredictable Cyclone, Scalding Tarn, Seething Song, Brainstorm, Curator of Mysteries, Street Wraith, Curator of Mysteries, Island] float=- life=15  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30010041 --game-index 10041`
- **unpredictable_cyclone** x15 -- T4 m1 `{land=Island + cast:Curator of Mysteries + cast:Seething Song + dig:Unpredictable Cyclone}`  
  engine dropped [cast Seething Song]; the order Seething Song > Curator of Mysteries > dig:Unpredictable Cyclone pays every action with pay1[Steam Vents#46:U Mountain#25:R Island#22:U] ; pay2[Cascade Bluffs#10:UU] ; pay3[(float only)]  
  board: board=[Steam Vents#46, Cascade Bluffs#10, Mountain#25] hand=[Curator of Mysteries, Island, Seething Song, Island, Unpredictable Cyclone, Street Wraith] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30010369 --game-index 10369`
- ... 954 more signatures in flags.jsonl

## DOMINATED-CREATURE (6909 flags, 3585 signatures)

_the engine's payment taps a creature that could attack, where another payment keeps it untapped and loses nothing._

- **morph** x31 -- T3 m1 `{land=Forest + cast:Might of Old Krosa + cast:Legion Leadership}`  
  keeps Ignoble Hierarch untapped (attacker) -- by paying pay1[Forest#18:G] ; pay2[Gruul Turf#25:R]; the engine ended board=[Ignoble Hierarch#31, Ignoble Hierarch#32(T), Gruul Turf#25(T), Forest#18(T)(new)] hand=[Wild Defiance, Might of Old Krosa, Wooded Foothills, Stomping Ground] float={R} life=20  
  board: board=[Ignoble Hierarch#31, Ignoble Hierarch#32, Gruul Turf#25] hand=[Wild Defiance, Might of Old Krosa, Might of Old Krosa, Legion Leadership, Wooded Foothills, Forest, Stomping Ground] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Morph/Morph.cod' --profile 'decks/Morph/Morph.profile.json' --games 1 --seed 30015047 --game-index 15047`
- **stompy_surprise** x30 -- T4 m1 `{no land [ordered] + cast:Elvish Mystic + cast:Elvish Archdruid + cast:Terastodon + cast:Natural Order}`  
  keeps Fyndhorn Elves untapped (attacker) -- by paying pay1[Llanowar Elves#34:G] ; pay2[Elvish Archdruid#7:G] ; pay3[Priest of Titania#42:G Fyndhorn Elves#28:G] ; pay4[(float only)]; the engine ended board=[Priest of Titania#42(T), Fyndhorn Elves#29(T), Llanowar Elves#34(T), Elvish Archdruid#7(T), Elvish Mystic#11(new), Elvish Archdruid#8(new), Terastodon#47(new), 3/3 Elephant Token#1000(new), Craterhoof Behemoth#4(new)] hand=[] float={G}{G} life=20  
  board: board=[Forest#15, Fyndhorn Elves#28, Priest of Titania#42, Fyndhorn Elves#29, Llanowar Elves#34, Elvish Archdruid#7] hand=[Elvish Archdruid, Natural Order, Terastodon, Elvish Mystic] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Stompy Surprise/Stompy Surprise.cod' --profile 'decks/Stompy Surprise/Stompy Surprise.profile.json' --games 1 --seed 30036080 --game-index 36080`
- **stompy_surprise** x29 -- T4 m1 `{no land [ordered] + cast:Elvish Archdruid + cast:Terastodon + cast:Natural Order}`  
  keeps Elvish Mystic untapped (attacker); keeps Forest untapped -- by paying pay1[Forest#15:G Elvish Mystic#11:G Llanowar Elves#34:G] ; pay2[Priest of Titania#42:G Elvish Archdruid#7:G] ; pay3[(float only)]; the engine ended board=[Forest#15(T), Elvish Mystic#12(T), Llanowar Elves#34(T), Priest of Titania#42(T), Elvish Archdruid#7(T), Elvish Archdruid#8(new), Terastodon#47(new), 3/3 Elephant Token#1000(new), Craterhoof Behemoth#4(new)] hand=[Call of the Wild] float={G}{G} life=20  
  board: board=[Forest#15, Elvish Mystic#11, Elvish Mystic#12, Llanowar Elves#34, Forest#16, Priest of Titania#42, Elvish Archdruid#7] hand=[Elvish Archdruid, Terastodon, Natural Order, Call of the Wild] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Stompy Surprise/Stompy Surprise.cod' --profile 'decks/Stompy Surprise/Stompy Surprise.profile.json' --games 1 --seed 30038161 --game-index 38161`
- **stompy_surprise** x22 -- T4 m1 `{no land + cast:Priest of Titania + cast:Natural Order + cast:Elvish Archdruid}`  
  keeps Elvish Mystic untapped (attacker); keeps Forest untapped -- by paying pay1[Fyndhorn Elves#31:G Llanowar Elves#34:G] ; pay2[Elvish Archdruid#10:G] ; pay3[Llanowar Elves#36:G]; the engine ended board=[Forest#24(T), Elvish Mystic#14(T), Llanowar Elves#34(T), Llanowar Elves#36(T), Elvish Archdruid#10(T), Priest of Titania#44(new), Elvish Archdruid#7(new), Craterhoof Behemoth#5(new)] hand=[Worldspine Wurm] float={G}{G}{G} life=20  
  board: board=[Forest#24, Elvish Mystic#14, Fyndhorn Elves#31, Llanowar Elves#34, Llanowar Elves#36, Elvish Archdruid#10] hand=[Priest of Titania, Natural Order, Worldspine Wurm, Elvish Archdruid] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Stompy Surprise/Stompy Surprise.cod' --profile 'decks/Stompy Surprise/Stompy Surprise.profile.json' --games 1 --seed 30039387 --game-index 39387`
- **stompy_surprise** x22 -- T4 m1 `{no land [ordered] + cast:Llanowar Elves + cast:Priest of Titania + cast:Worldly Tutor + cast:Natural Order}`  
  keeps Forest untapped; keeps Llanowar Elves untapped (attacker) -- by paying pay1[Llanowar Elves#34:G] ; pay2[Elvish Archdruid#7:G] ; pay3[(float only)] ; pay4[Elvish Mystic#11:G]; the engine ended board=[Forest#15(T), Elvish Mystic#11(T), Llanowar Elves#35(T), Fyndhorn Elves#28, Elvish Archdruid#7(T), Llanowar Elves#36(new), Priest of Titania#42(new), Craterhoof Behemoth#4(new)] hand=[Worldspine Wurm] float={G}{G}{G} life=20  
  board: board=[Forest#15, Llanowar Elves#34, Elvish Mystic#11, Llanowar Elves#35, Fyndhorn Elves#28, Elvish Archdruid#7] hand=[Natural Order, Priest of Titania, Worldly Tutor, Llanowar Elves, Worldspine Wurm] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Stompy Surprise/Stompy Surprise.cod' --profile 'decks/Stompy Surprise/Stompy Surprise.profile.json' --games 1 --seed 30039763 --game-index 39763`
- **creature_giving** x22 -- T2 m1 `{land=Windswept Heath + cast:Crop Rotation}`  
  keeps Birds of Paradise untapped (attacker) -- by paying pay1[Forbidden Orchard#26:G] ; pay2[Breeding Pool#6:G Forbidden Orchard#24:W]; the engine ended board=[Birds of Paradise#3(T), Breeding Pool#6(T)(new), Forbidden Orchard#24(T)(new), Suture Priest#45(new)] hand=[Reflecting Pool, Suture Priest] float=- life=17  
  board: board=[Forbidden Orchard#26, Birds of Paradise#3] hand=[Reflecting Pool, Suture Priest, Suture Priest, Crop Rotation, Windswept Heath] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Creature Giving/Creature Giving.cod' --profile 'decks/Creature Giving/Creature Giving.profile.json' --games 1 --seed 30138037 --game-index 138037`
- **morph** x22 -- T3 m1 `{land=Stomping Ground + cast:Might of Old Krosa + cast:Legion Leadership}`  
  keeps Ignoble Hierarch untapped (attacker) -- by paying pay1[Stomping Ground#46:G] ; pay2[Gruul Turf#25:R]; the engine ended board=[Ignoble Hierarch#31, Ignoble Hierarch#32(T), Gruul Turf#25(T), Stomping Ground#46(T)(new)] hand=[Wild Defiance, Might of Old Krosa, Wooded Foothills, Forest] float={R} life=18  
  board: board=[Ignoble Hierarch#31, Ignoble Hierarch#32, Gruul Turf#25] hand=[Wild Defiance, Might of Old Krosa, Might of Old Krosa, Legion Leadership, Wooded Foothills, Forest, Stomping Ground] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Morph/Morph.cod' --profile 'decks/Morph/Morph.profile.json' --games 1 --seed 30015047 --game-index 15047`
- **stompy_surprise** x21 -- T4 m1 `{land=Forest + cast:Priest of Titania + cast:Natural Order + cast:Natural Order}`  
  keeps Forest untapped; keeps Fyndhorn Elves untapped (attacker) -- by paying pay1[Fyndhorn Elves#28:G Elvish Mystic#11:G] ; pay2[Elvish Archdruid#7:G] ; pay3[Forest#15:G Llanowar Elves#34:G]; the engine ended board=[Forest#15(T), Llanowar Elves#34(T), Fyndhorn Elves#29(T), Elvish Archdruid#7(T), Forest#16(T)(new), Priest of Titania#42(new), Craterhoof Behemoth#4(new), Craterhoof Behemoth#5(new)] hand=[Apex Altisaur] float={G} life=20  
  board: board=[Forest#15, Fyndhorn Elves#28, Elvish Mystic#11, Llanowar Elves#34, Fyndhorn Elves#29, Elvish Archdruid#7] hand=[Priest of Titania, Apex Altisaur, Natural Order, Natural Order, Forest] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Stompy Surprise/Stompy Surprise.cod' --profile 'decks/Stompy Surprise/Stompy Surprise.profile.json' --games 1 --seed 30040031 --game-index 40031`
- **stompy_surprise** x20 -- T4 m1 `{no land [ordered] + cast:Priest of Titania + cast:Worldly Tutor + cast:Turntimber Symbiosis + cast:World War Hulk}`  
  keeps Llanowar Elves untapped (attacker); keeps Turntimber, Serpentine Wood untapped -- by paying pay1[Elvish Archdruid#7:G] ; pay2[(float only)] ; pay3[Forest#15:G Elvish Archdruid#8:G] ; pay4[Elvish Archdruid#9:G]; the engine ended board=[Turntimber, Serpentine Wood#49(T), Llanowar Elves#34(T), Forest#15(T), Elvish Archdruid#7(T), Elvish Archdruid#8(T), Elvish Archdruid#9(T), Priest of Titania#42(new), Craterhoof Behemoth#4(new), World War Hulk#54(new)] hand=[Natural Order] float={G}{G}{G} life=17  
  board: board=[Turntimber, Serpentine Wood#49, Llanowar Elves#34, Forest#15, Elvish Archdruid#7, Elvish Archdruid#8, Elvish Archdruid#9] hand=[World War Hulk, Natural Order, Priest of Titania, Worldly Tutor, Turntimber Symbiosis] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Stompy Surprise/Stompy Surprise.cod' --profile 'decks/Stompy Surprise/Stompy Surprise.profile.json' --games 1 --seed 30040875 --game-index 40875`
- **stompy_surprise** x20 -- T4 m1 `{no land [ordered] + cast:Priest of Titania + cast:Worldly Tutor + cast:Turntimber Symbiosis + cast:Natural Order}`  
  keeps Forest untapped; keeps Llanowar Elves untapped (attacker); keeps Turntimber, Serpentine Wood untapped -- by paying pay1[Elvish Archdruid#7:G] ; pay2[(float only)] ; pay3[Elvish Archdruid#8:G Elvish Archdruid#9:G] ; pay4[(float only)]; the engine ended board=[Turntimber, Serpentine Wood#49(T), Llanowar Elves#34(T), Forest#15(T), Elvish Archdruid#8(T), Elvish Archdruid#9(T), Priest of Titania#42(new), Craterhoof Behemoth#4(new), Craterhoof Behemoth#5(new)] hand=[World War Hulk] float={G}{G}{G}{G} life=17  
  board: board=[Turntimber, Serpentine Wood#49, Llanowar Elves#34, Forest#15, Elvish Archdruid#7, Elvish Archdruid#8, Elvish Archdruid#9] hand=[World War Hulk, Natural Order, Priest of Titania, Worldly Tutor, Turntimber Symbiosis] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Stompy Surprise/Stompy Surprise.cod' --profile 'decks/Stompy Surprise/Stompy Surprise.profile.json' --games 1 --seed 30040875 --game-index 40875`
- **morph** x20 -- T3 m1 `{land=Forest + cast:Legion Leadership + cast:Might of Old Krosa}`  
  keeps Ignoble Hierarch untapped (attacker) -- by paying pay1[Forest#18:G] ; pay2[Gruul Turf#25:R]; the engine ended board=[Ignoble Hierarch#31, Ignoble Hierarch#32(T), Gruul Turf#25(T), Forest#18(T)(new)] hand=[Berserk, Stomping Ground, Wild Defiance] float={R} life=18  
  board: board=[Ignoble Hierarch#31, Ignoble Hierarch#32, Gruul Turf#25] hand=[Legion Leadership, Forest, Might of Old Krosa, Berserk, Stomping Ground, Wild Defiance] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Morph/Morph.cod' --profile 'decks/Morph/Morph.profile.json' --games 1 --seed 30015144 --game-index 15144`
- **morph** x18 -- T3 m1 `{land=Stomping Ground + cast:Legion Leadership + cast:Might of Old Krosa}`  
  keeps Ignoble Hierarch untapped (attacker) -- by paying pay1[Stomping Ground#46:G] ; pay2[Gruul Turf#25:R]; the engine ended board=[Ignoble Hierarch#31, Ignoble Hierarch#32(T), Gruul Turf#25(T), Stomping Ground#46(T)(new)] hand=[Forest, Berserk, Wild Defiance] float={R} life=16  
  board: board=[Ignoble Hierarch#31, Ignoble Hierarch#32, Gruul Turf#25] hand=[Legion Leadership, Forest, Might of Old Krosa, Berserk, Stomping Ground, Wild Defiance] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Morph/Morph.cod' --profile 'decks/Morph/Morph.profile.json' --games 1 --seed 30015144 --game-index 15144`
- ... 3573 more signatures in flags.jsonl

## DOMINATED-ONESHOT (116 flags, 39 signatures)

_the engine spends a one-shot source (Treasure, Spawn) where another payment keeps it._

- **mirrorwing_dragon** x14 -- T5 m1 `{land=Mountain + cast:Oracle's Restoration + cast:Frontline Heroism + cast:Fortifying Draught + cast:Gold Rush}`  
  keeps Treasure Token -- by paying pay1[Sandstone Needle#54:R Mountain#47:R] ; pay2[Forest#14:G] ; pay3[Gruul Turf#38:R] ; pay4[Treasure Token#1003:G]; the engine ended board=[Gruul Turf#38(T), Forest#14(T), Sandstone Needle#54(T), Mountain#47(T)(new), Frontline Heroism#26(new), 1/1 Soldier Token#1000(new), 1/1 Soldier Token#1001(new), 1/1 Soldier Token#1004(new)] hand=[Game Trail, Forest, Mountain] float={R} life=24  
  board: board=[Gruul Turf#38, Forest#14, Sandstone Needle#54] hand=[Oracle's Restoration, Frontline Heroism, Fortifying Draught, Mountain, Gold Rush, Game Trail] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Mirrorwing Dragon/Mirrorwing Dragon.cod' --profile 'decks/Mirrorwing Dragon/Mirrorwing Dragon.profile.json' --games 1 --seed 30025454 --game-index 25454`
- **mirrorwing_dragon** x7 -- T4 m1 `{land=Forest + cast:Gold Rush@1000 + cast:Fists of Flame@1000}`  
  keeps Treasure Token -- by paying pay1[Gruul Turf#38:R Forest#17:G] ; pay2[Forest#18:G]; the engine ended board=[Gruul Turf#38(T), Forest#17(T), Frontline Heroism#25, 1/1 Soldier Token#1000, Forest#18(T)(new), 1/1 Soldier Token#1001(new), Treasure Token#1003(new), 1/1 Soldier Token#1004(new)] hand=[Fortifying Draught, Frontline Heroism, Ignoble Hierarch, Zada, Hedron Grinder, Game Trail] float={G} life=20  
  board: board=[Gruul Turf#38, Forest#17, Frontline Heroism#25, 1/1 Soldier Token#1000] hand=[Fortifying Draught, Gold Rush, Frontline Heroism, Forest, Fists of Flame, Ignoble Hierarch] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Mirrorwing Dragon/Mirrorwing Dragon.cod' --profile 'decks/Mirrorwing Dragon/Mirrorwing Dragon.profile.json' --games 1 --seed 30024087 --game-index 24087`
- **mirrorwing_dragon** x7 -- T4 m1 `{land=Forest + cast:Gold Rush + cast:Fists of Flame@1000}`  
  keeps Treasure Token -- by paying pay1[Gruul Turf#38:R Forest#17:G] ; pay2[Forest#18:G]; the engine ended board=[Gruul Turf#38(T), Forest#17(T), Frontline Heroism#25, 1/1 Soldier Token#1000, Forest#18(T)(new), 1/1 Soldier Token#1002(new)] hand=[Fortifying Draught, Frontline Heroism, Ignoble Hierarch, Zada, Hedron Grinder, Game Trail] float={G} life=20  
  board: board=[Gruul Turf#38, Forest#17, Frontline Heroism#25, 1/1 Soldier Token#1000] hand=[Fortifying Draught, Gold Rush, Frontline Heroism, Forest, Fists of Flame, Ignoble Hierarch] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Mirrorwing Dragon/Mirrorwing Dragon.cod' --profile 'decks/Mirrorwing Dragon/Mirrorwing Dragon.profile.json' --games 1 --seed 30024087 --game-index 24087`
- **mirrorwing_dragon** x7 -- T4 m1 `{land=Rootbound Crag + cast:Oracle's Restoration@57 + cast:Fortifying Draught@57}`  
  keeps Treasure Token -- by paying pay1[Gruul Turf#37:R Forest#16:G] ; pay2[(float only)]; the engine ended board=[Elvish Mystic#7, Gruul Turf#37(T), Forest#16(T), Zada, Hedron Grinder#57, Rootbound Crag#52(new)] hand=[Gold Rush, Game Trail, Mountain] float={R}{C} life=26  
  board: board=[Elvish Mystic#7, Treasure Token#1000, Gruul Turf#37, Forest#16, Zada, Hedron Grinder#57] hand=[Oracle's Restoration, Fortifying Draught, Rootbound Crag, Gold Rush] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Mirrorwing Dragon/Mirrorwing Dragon.cod' --profile 'decks/Mirrorwing Dragon/Mirrorwing Dragon.profile.json' --games 1 --seed 30027476 --game-index 27476`
- **mirrorwing_dragon** x6 -- T4 m1 `{land=Rootbound Crag + cast:Ancestral Anger@1000 + cast:Gold Rush}`  
  keeps Treasure Token -- by paying pay1[Sandstone Needle#54:R Forest#13:G] ; pay2[Rootbound Crag#52:G keep-floating {G}] ; pay3[Treasure Token#1003:G keep-floating {G}] ; pay4[Game Trail#29:R]; the engine ended board=[Game Trail#29(T), Forest#13(T), Frontline Heroism#25, 1/1 Soldier Token#1000, 1/1 Soldier Token#1001, Rootbound Crag#52(T)(new), 1/1 Soldier Token#1002(new), 1/1 Soldier Token#1004(new), Treasure Token#1006(new), 1/1 Soldier Token#1007(new)] hand=[Rootbound Crag, Mirrorwing Dragon, Forest, Game Trail, Oracle's Restoration, Elvish Mystic] float={R} life=24  
  board: board=[Sandstone Needle#54, Game Trail#29, Forest#13, Frontline Heroism#25, 1/1 Soldier Token#1000, 1/1 Soldier Token#1001] hand=[Ancestral Anger, Rootbound Crag, Rootbound Crag, Mirrorwing Dragon, Forest, Gold Rush, Game Trail] float=- life=22  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Mirrorwing Dragon/Mirrorwing Dragon.cod' --profile 'decks/Mirrorwing Dragon/Mirrorwing Dragon.profile.json' --games 1 --seed 30025848 --game-index 25848`
- **mirrorwing_dragon** x6 -- T4 m1 `{land=Forest + cast:Ancestral Anger@1000 + cast:Gold Rush}`  
  keeps Treasure Token -- by paying pay1[Sandstone Needle#54:R Forest#13:G] ; pay2[Forest#14:G keep-floating {G}] ; pay3[Treasure Token#1003:G keep-floating {G}] ; pay4[Game Trail#29:R]; the engine ended board=[Game Trail#29(T), Forest#13(T), Frontline Heroism#25, 1/1 Soldier Token#1000, 1/1 Soldier Token#1001, Forest#14(T)(new), 1/1 Soldier Token#1002(new), 1/1 Soldier Token#1004(new), Treasure Token#1006(new), 1/1 Soldier Token#1007(new)] hand=[Rootbound Crag, Rootbound Crag, Mirrorwing Dragon, Game Trail, Oracle's Restoration, Elvish Mystic] float={R} life=24  
  board: board=[Sandstone Needle#54, Game Trail#29, Forest#13, Frontline Heroism#25, 1/1 Soldier Token#1000, 1/1 Soldier Token#1001] hand=[Ancestral Anger, Rootbound Crag, Rootbound Crag, Mirrorwing Dragon, Forest, Gold Rush, Game Trail] float=- life=22  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Mirrorwing Dragon/Mirrorwing Dragon.cod' --profile 'decks/Mirrorwing Dragon/Mirrorwing Dragon.profile.json' --games 1 --seed 30025848 --game-index 25848`
- **mirrorwing_dragon** x6 -- T4 m1 `{land=Game Trail + cast:Ancestral Anger@1000 + cast:Gold Rush}`  
  keeps Treasure Token -- by paying pay1[Sandstone Needle#54:R Game Trail#29:G] ; pay2[Forest#13:G keep-floating {G}] ; pay3[Treasure Token#1003:G keep-floating {G}] ; pay4[Game Trail#30:R]; the engine ended board=[Game Trail#29(T), Forest#13(T), Frontline Heroism#25, 1/1 Soldier Token#1000, 1/1 Soldier Token#1001, Game Trail#30(T)(new), 1/1 Soldier Token#1002(new), 1/1 Soldier Token#1004(new), Treasure Token#1006(new), 1/1 Soldier Token#1007(new)] hand=[Rootbound Crag, Rootbound Crag, Mirrorwing Dragon, Forest, Oracle's Restoration, Elvish Mystic] float={R} life=24  
  board: board=[Sandstone Needle#54, Game Trail#29, Forest#13, Frontline Heroism#25, 1/1 Soldier Token#1000, 1/1 Soldier Token#1001] hand=[Ancestral Anger, Rootbound Crag, Rootbound Crag, Mirrorwing Dragon, Forest, Gold Rush, Game Trail] float=- life=22  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Mirrorwing Dragon/Mirrorwing Dragon.cod' --profile 'decks/Mirrorwing Dragon/Mirrorwing Dragon.profile.json' --games 1 --seed 30025848 --game-index 25848`
- **mirrorwing_dragon** x4 -- T4 m1 `{land=Forest + cast:Fortifying Draught@1001 + cast:Oracle's Restoration@1001}`  
  keeps Treasure Token -- by paying pay1[Gruul Turf#37:R Forest#13:G] ; pay2[(float only)]; the engine ended board=[Ignoble Hierarch#39, Mountain#47, Frontline Heroism#25, 1/1 Soldier Token#1001, Gruul Turf#37(T), Forest#13(T)(new), 1/1 Soldier Token#1002(new), 1/1 Soldier Token#1003(new)] hand=[Mirrorwing Dragon, Gruul Turf, Mountain, Zada, Hedron Grinder] float={R}{C} life=26  
  board: board=[Ignoble Hierarch#39, Mountain#47, Treasure Token#1000, Frontline Heroism#25, 1/1 Soldier Token#1001, Gruul Turf#37] hand=[Fortifying Draught, Mirrorwing Dragon, Gruul Turf, Forest, Oracle's Restoration] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Mirrorwing Dragon/Mirrorwing Dragon.cod' --profile 'decks/Mirrorwing Dragon/Mirrorwing Dragon.profile.json' --games 1 --seed 30024226 --game-index 24226`
- **mirrorwing_dragon** x4 -- T4 m1 `{land=Mountain + cast:Fists of Flame@57}`  
  keeps Treasure Token -- by paying pay1[Sandstone Needle#54:R] ; pay2[Ignoble Hierarch#39:G] ; pay3[Sandstone Needle#55:R Forest#13:G Mountain#47:R] ; pay4[(float only)]; the engine ended board=[Forest#13(T), Zada, Hedron Grinder#57, Ignoble Hierarch#39(T), Mountain#47(T)(new), Treasure Token#1001(new)] hand=[Forest, Forest, Game Trail, Rootbound Crag, Zada, Hedron Grinder, Frontline Heroism, Ignoble Hierarch] float={R} life=22  
  board: board=[Sandstone Needle#54, Sandstone Needle#55, Forest#13, Zada, Hedron Grinder#57, Ignoble Hierarch#39] hand=[Fists of Flame, Gold Rush, Fists of Flame, Forest, Mountain, Forest] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Mirrorwing Dragon/Mirrorwing Dragon.cod' --profile 'decks/Mirrorwing Dragon/Mirrorwing Dragon.profile.json' --games 1 --seed 30025199 --game-index 25199`
- **mirrorwing_dragon** x4 -- T4 m1 `{land=Forest + cast:Fists of Flame@1000 + cast:Gold Rush}`  
  keeps Treasure Token -- by paying pay1[Gruul Turf#37:R Forest#16:G] ; pay2[Forest#15:G]; the engine ended board=[Gruul Turf#37(T), Forest#16(T), Frontline Heroism#25, 1/1 Soldier Token#1000, Forest#15(T)(new), 1/1 Soldier Token#1002(new)] hand=[Zada, Hedron Grinder, Elvish Mystic, Rootbound Crag, Sandstone Needle, Zada, Hedron Grinder, Oracle's Restoration] float={G} life=20  
  board: board=[Gruul Turf#37, Forest#16, Frontline Heroism#25, 1/1 Soldier Token#1000] hand=[Zada, Hedron Grinder, Elvish Mystic, Rootbound Crag, Fists of Flame, Gold Rush, Sandstone Needle, Forest] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Mirrorwing Dragon/Mirrorwing Dragon.cod' --profile 'decks/Mirrorwing Dragon/Mirrorwing Dragon.profile.json' --games 1 --seed 30025745 --game-index 25745`
- **mirrorwing_dragon** x4 -- T4 m1 `{land=Game Trail + cast:Fists of Flame@1000}`  
  keeps Treasure Token -- by paying pay1[Sandstone Needle#54:R] ; pay2[Gruul Turf#37:R] ; pay3[Ignoble Hierarch#39:G] ; pay4[Treasure Token#1003:G]; the engine ended board=[Ignoble Hierarch#39(T), Gruul Turf#37(T), Sandstone Needle#54(T), Frontline Heroism#25, 1/1 Soldier Token#1000, Game Trail#30(T)(new), 1/1 Soldier Token#1001(new), 1/1 Soldier Token#1002(new), Ignoble Hierarch#40(new), 1/1 Soldier Token#1005(new)] hand=[Mirrorwing Dragon, Game Trail, Frontline Heroism, Fists of Flame, Forest] float={R} life=22  
  board: board=[Ignoble Hierarch#39, Gruul Turf#37, Sandstone Needle#54, Frontline Heroism#25, 1/1 Soldier Token#1000] hand=[Gold Rush, Game Trail, Mirrorwing Dragon, Fists of Flame, Game Trail, Oracle's Restoration] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Mirrorwing Dragon/Mirrorwing Dragon.cod' --profile 'decks/Mirrorwing Dragon/Mirrorwing Dragon.profile.json' --games 1 --seed 30026876 --game-index 26876`
- **mirrorwing_dragon** x4 -- T4 m1 `{no land + cast:Fists of Flame@1000}`  
  keeps Treasure Token -- by paying pay1[Sandstone Needle#54:R] ; pay2[Gruul Turf#37:R] ; pay3[Ignoble Hierarch#39:G] ; pay4[Treasure Token#1003:G]; the engine ended board=[Ignoble Hierarch#39(T), Gruul Turf#37(T), Sandstone Needle#54(T), Frontline Heroism#25, 1/1 Soldier Token#1000, 1/1 Soldier Token#1001(new), Game Trail#30(T)(new), 1/1 Soldier Token#1002(new), Ignoble Hierarch#40(new), 1/1 Soldier Token#1005(new)] hand=[Mirrorwing Dragon, Game Trail, Frontline Heroism, Fists of Flame, Forest] float={R} life=22  
  board: board=[Ignoble Hierarch#39, Gruul Turf#37, Sandstone Needle#54, Frontline Heroism#25, 1/1 Soldier Token#1000] hand=[Gold Rush, Game Trail, Mirrorwing Dragon, Fists of Flame, Game Trail, Oracle's Restoration] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Mirrorwing Dragon/Mirrorwing Dragon.cod' --profile 'decks/Mirrorwing Dragon/Mirrorwing Dragon.profile.json' --games 1 --seed 30026876 --game-index 26876`
- ... 27 more signatures in flags.jsonl

## ORACLE-GAP (7857 flags, 1999 signatures)

_the oracle could not reproduce the engine's own outcome -- the oracle is incomplete here._

- **merfolk_turns** x120 -- T6 m1 `{land=Island + cast:Rishadan Dockhand + equip:Lightning Greaves + cast:Wanderwine Prophets}`  
  6 oracle outcomes, none covers the engine's -- nearest pay1[Island#21:U] ; pay2[Island#17:U Island#13:U Island#24:U Island#25:U Three Tree City#51:W] ; pay3[(float only)] ; pay4[(float only)]: 1/1 Merfolk Token#1003 only in oracle; float engine - oracle -; engine ended board=[Three Tree City#51(T), Island#17(T), Island#13(T), Island#24(T), Deeproot Pilgrimage#4, Lightning Greaves#26, 1/1 Merfolk Token#1001, Island#25(T), Wanderwine Prophets#60, 1/1 Merfolk Token#1002, Island#21(T)(new), Rishadan Dockhand#34(new), Wanderwine Prophets#58(new)] hand=[] float=- life=20  
  board: board=[Three Tree City#51, Island#17, Island#13, Emperor Mihail II#9, Island#24, Deeproot Pilgrimage#4, Lightning Greaves#26, 1/1 Merfolk Token#1001, Island#25, Wanderwine Prophets#60, 1/1 Merfolk Token#1002] hand=[Island, Rishadan Dockhand] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Merfolk Turns/Merfolk Turns.cod' --profile 'decks/Merfolk Turns/Merfolk Turns.profile.json' --games 1 --seed 30009517 --game-index 9517`
- **merfolk_turns** x91 -- T5 m1 `{no land + cast:Stonybrook Banneret + cast:Wanderwine Prophets + act:Merfolk Sovereign + act:Merfolk Sovereign}`  
  6 oracle outcomes, none covers the engine's -- nearest pay1[Island#10:U] ; pay2[Island#11:U Rogue's Passage#35:C Three Tree City#51:U] ; pay3[(float only)] ; pay4[(float only)]: Island#10 tapped by oracle only; same core; float engine {U}{U} oracle {U}{U}{U}{U}; engine ended board=[Island#10, Island#11(T), Stonybrook Banneret#46, Rogue's Passage#35(T), Svyelun of Sea and Sky#50, Three Tree City#51(T), Stonybrook Banneret#47, Merfolk Sovereign#27(T), Merfolk Sovereign#28(T), Stonybrook Banneret#48(new), Wanderwine Prophets#57(new)] hand=[Island] float={U}{U} life=20  
  board: board=[Island#10, Tidal Warrior#53, Island#11, Stonybrook Banneret#46, Rogue's Passage#35, Svyelun of Sea and Sky#50, Three Tree City#51, Stonybrook Banneret#47, Merfolk Sovereign#27, Merfolk Sovereign#28] hand=[Stonybrook Banneret, Wanderwine Prophets, Island] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Merfolk Turns/Merfolk Turns.cod' --profile 'decks/Merfolk Turns/Merfolk Turns.profile.json' --games 1 --seed 30006927 --game-index 6927`
- **unpredictable_cyclone** x90 -- T6 m1 `{land=Island + cast:Long-Term Plans + dig:Curator of Mysteries}`  
  9 oracle outcomes, none covers the engine's -- nearest pay1[Mountain#26:R Mountain#27:R Island#21:U] ; pay2[Island#20:U]: Island#23 tapped by engine only; Island#22 tapped by engine only; Mountain#27 tapped by oracle only; Island#21 tapped by oracle only; same core; float engine - oracle -; engine ended board=[Island#20(T), Island#23(T), Island#22(T), Mountain#26(T), Mountain#27, Emrakul, the Aeons Torn#17, Island#21(new), Ulamog, the Ceaseless Hunger#53(new)] hand=[Remand, Toxic Deluge, Emrakul, the Aeons Torn, Remand] float=- life=18  
  board: board=[Island#20, Island#23, Island#22, Mountain#26, Mountain#27, Unpredictable Cyclone#56, Emrakul, the Aeons Torn#17] hand=[Remand, Toxic Deluge, Curator of Mysteries, Emrakul, the Aeons Torn, Long-Term Plans, Remand, Island] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30014842 --game-index 14842`
- **merfolk_turns** x82 -- T5 m1 `{no land + cast:Stonybrook Banneret + cast:Wanderwine Prophets + act:Tidal Warrior + act:Merfolk Sovereign + act:Merfolk Sovereign}`  
  6 oracle outcomes, none covers the engine's -- nearest pay1[Island#10:U] ; pay2[Island#11:U Rogue's Passage#35:C Three Tree City#51:U] ; pay3[(float only)] ; pay4[(float only)] ; pay5[(float only)]: Island#10 tapped by oracle only; same core; float engine {U}{U} oracle {U}{U}{U}{U}; engine ended board=[Island#10, Tidal Warrior#53(T), Island#11(T), Rogue's Passage#35(T), Svyelun of Sea and Sky#50, Three Tree City#51(T), Stonybrook Banneret#47, Merfolk Sovereign#27(T), Merfolk Sovereign#28(T), Stonybrook Banneret#48(new), Wanderwine Prophets#57(new)] hand=[Island] float={U}{U} life=20  
  board: board=[Island#10, Tidal Warrior#53, Island#11, Stonybrook Banneret#46, Rogue's Passage#35, Svyelun of Sea and Sky#50, Three Tree City#51, Stonybrook Banneret#47, Merfolk Sovereign#27, Merfolk Sovereign#28] hand=[Stonybrook Banneret, Wanderwine Prophets, Island] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Merfolk Turns/Merfolk Turns.cod' --profile 'decks/Merfolk Turns/Merfolk Turns.profile.json' --games 1 --seed 30006927 --game-index 6927`
- **beasts** x74 -- T4 m1 `{no land + companion:Kaheera, the Orphanguard + pump:Migloz, Maze Crusher(x1)}`  
  5 oracle outcomes, none covers the engine's -- nearest pay1[Stomping Ground#38:R Nykthos, Shrine to Nyx#35:C Forest#12:G] ; pay2[(no payment exists)]: Forest#12 tapped by oracle only; same core; float engine - oracle {R}; engine ended board=[Stomping Ground#38(T), Wild Growth#49@38, Forest#12, Migloz, Maze Crusher#32, Nykthos, Shrine to Nyx#35(T), Questing Beast#36] hand=[Herald of Ilharg, Gruul Turf, Thragtusk, Urza's Incubator, Krosan Warchief, Kaheera, the Orphanguard] float=- life=17  
  board: board=[Stomping Ground#38, Wild Growth#49@38, Forest#12, Migloz, Maze Crusher#32, Nykthos, Shrine to Nyx#35, Questing Beast#36] hand=[Herald of Ilharg, Gruul Turf, Thragtusk, Urza's Incubator, Krosan Warchief] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Beasts/Beasts.cod' --profile 'decks/Beasts/Beasts.profile.json' --games 1 --seed 30013493 --game-index 13493`
- **merfolk_turns** x60 -- T6 m1 `{land=Island + cast:Rishadan Dockhand + cast:Wanderwine Prophets}`  
  8 oracle outcomes, none covers the engine's -- nearest pay1[Island#21:U] ; pay2[Island#17:U Island#13:U Island#24:U Island#25:U Three Tree City#51:W] ; pay3[(float only)]: 1/1 Merfolk Token#1003 only in oracle; float engine - oracle -; engine ended board=[Three Tree City#51(T), Island#17(T), Island#13(T), Island#24(T), Deeproot Pilgrimage#4, Lightning Greaves#26, 1/1 Merfolk Token#1001, Island#25(T), Wanderwine Prophets#60, 1/1 Merfolk Token#1002, Island#21(T)(new), Rishadan Dockhand#34(new), Wanderwine Prophets#58(new)] hand=[] float=- life=20  
  board: board=[Three Tree City#51, Island#17, Island#13, Emperor Mihail II#9, Island#24, Deeproot Pilgrimage#4, Lightning Greaves#26, 1/1 Merfolk Token#1001, Island#25, Wanderwine Prophets#60, 1/1 Merfolk Token#1002] hand=[Island, Rishadan Dockhand] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Merfolk Turns/Merfolk Turns.cod' --profile 'decks/Merfolk Turns/Merfolk Turns.profile.json' --games 1 --seed 30009517 --game-index 9517`
- **merfolk_turns** x57 -- T5 m1 `{no land + cast:Stonybrook Banneret + cast:Wanderwine Prophets + act:Merfolk Sovereign}`  
  6 oracle outcomes, none covers the engine's -- nearest pay1[Island#10:U] ; pay2[Island#11:U Rogue's Passage#35:C Three Tree City#51:U] ; pay3[(float only)]: Island#10 tapped by oracle only; same core; float engine {U}{U} oracle {U}{U}{U}{U}; engine ended board=[Island#10, Island#11(T), Stonybrook Banneret#46, Rogue's Passage#35(T), Svyelun of Sea and Sky#50, Three Tree City#51(T), Stonybrook Banneret#47, Merfolk Sovereign#27(T), Merfolk Sovereign#28, Stonybrook Banneret#48(new), Wanderwine Prophets#57(new)] hand=[Island] float={U}{U} life=20  
  board: board=[Island#10, Tidal Warrior#53, Island#11, Stonybrook Banneret#46, Rogue's Passage#35, Svyelun of Sea and Sky#50, Three Tree City#51, Stonybrook Banneret#47, Merfolk Sovereign#27, Merfolk Sovereign#28] hand=[Stonybrook Banneret, Wanderwine Prophets, Island] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Merfolk Turns/Merfolk Turns.cod' --profile 'decks/Merfolk Turns/Merfolk Turns.profile.json' --games 1 --seed 30006927 --game-index 6927`
- **merfolk_turns** x51 -- T5 m1 `{no land + cast:Stonybrook Banneret + cast:Wanderwine Prophets + act:Tidal Warrior + act:Merfolk Sovereign}`  
  6 oracle outcomes, none covers the engine's -- nearest pay1[Island#10:U] ; pay2[Island#11:U Rogue's Passage#35:C Three Tree City#51:U] ; pay3[(float only)] ; pay4[(float only)]: Island#10 tapped by oracle only; same core; float engine {U}{U} oracle {U}{U}{U}{U}; engine ended board=[Island#10, Tidal Warrior#53(T), Island#11(T), Rogue's Passage#35(T), Svyelun of Sea and Sky#50, Three Tree City#51(T), Stonybrook Banneret#47, Merfolk Sovereign#27(T), Merfolk Sovereign#28, Stonybrook Banneret#48(new), Wanderwine Prophets#57(new)] hand=[Island] float={U}{U} life=20  
  board: board=[Island#10, Tidal Warrior#53, Island#11, Stonybrook Banneret#46, Rogue's Passage#35, Svyelun of Sea and Sky#50, Three Tree City#51, Stonybrook Banneret#47, Merfolk Sovereign#27, Merfolk Sovereign#28] hand=[Stonybrook Banneret, Wanderwine Prophets, Island] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Merfolk Turns/Merfolk Turns.cod' --profile 'decks/Merfolk Turns/Merfolk Turns.profile.json' --games 1 --seed 30006927 --game-index 6927`
- **merfolk_turns** x49 -- T5 m1 `{no land + cast:Stonybrook Banneret + cast:Wanderwine Prophets + act:Tidal Warrior + act:Merfolk Sovereign + act:Merfolk Sovereign}`  
  6 oracle outcomes, none covers the engine's -- nearest pay1[Island#10:U] ; pay2[Island#11:U Rogue's Passage#35:C Three Tree City#51:U] ; pay3[(float only)] ; pay4[(float only)]: Island#10 tapped by oracle only; same core; float engine {U}{U} oracle {U}{U}{U}{U}; engine ended board=[Island#10, Island#11(T), Stonybrook Banneret#46, Rogue's Passage#35(T), Svyelun of Sea and Sky#50, Three Tree City#51(T), Stonybrook Banneret#47, Merfolk Sovereign#27(T), Merfolk Sovereign#28(T), Stonybrook Banneret#48(new), Wanderwine Prophets#57(new)] hand=[Island] float={U}{U} life=20  
  board: board=[Island#10, Tidal Warrior#53, Island#11, Stonybrook Banneret#46, Rogue's Passage#35, Svyelun of Sea and Sky#50, Three Tree City#51, Stonybrook Banneret#47, Merfolk Sovereign#27, Merfolk Sovereign#28] hand=[Stonybrook Banneret, Wanderwine Prophets, Island] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Merfolk Turns/Merfolk Turns.cod' --profile 'decks/Merfolk Turns/Merfolk Turns.profile.json' --games 1 --seed 30006927 --game-index 6927`
- **merfolk_turns** x46 -- T5 m1 `{no land + cast:Stonybrook Banneret + cast:Wanderwine Prophets + act:Merfolk Sovereign + act:Merfolk Sovereign}`  
  6 oracle outcomes, none covers the engine's -- nearest pay1[Island#10:U] ; pay2[Island#11:U Rogue's Passage#35:C Three Tree City#51:U] ; pay3[(float only)]: Island#10 tapped by oracle only; same core; float engine {U}{U} oracle {U}{U}{U}{U}; engine ended board=[Island#10, Island#11(T), Stonybrook Banneret#46, Rogue's Passage#35(T), Svyelun of Sea and Sky#50, Three Tree City#51(T), Stonybrook Banneret#47, Merfolk Sovereign#27(T), Merfolk Sovereign#28, Stonybrook Banneret#48(new), Wanderwine Prophets#57(new)] hand=[Island] float={U}{U} life=20  
  board: board=[Island#10, Tidal Warrior#53, Island#11, Stonybrook Banneret#46, Rogue's Passage#35, Svyelun of Sea and Sky#50, Three Tree City#51, Stonybrook Banneret#47, Merfolk Sovereign#27, Merfolk Sovereign#28] hand=[Stonybrook Banneret, Wanderwine Prophets, Island] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Merfolk Turns/Merfolk Turns.cod' --profile 'decks/Merfolk Turns/Merfolk Turns.profile.json' --games 1 --seed 30006927 --game-index 6927`
- **beasts** x40 -- T5 m1 `{land=Forest + cast:Garruk's Packleader + cast:Thragtusk + act:Contested Cliffs@500000}`  
  8 oracle outcomes, none covers the engine's -- nearest pay1[Stomping Ground#38:R Stomping Ground#39:G Forest#13:G Nykthos, Shrine to Nyx#35:G] ; pay2[(float only)] ; pay3[(float only)] ; pay4[(float only)] ; pay5[(float only)]: Forest#13 tapped by oracle only; same core; float engine - oracle {G}; engine ended board=[Stomping Ground#38(T), Wild Growth#49@38, Stomping Ground#39(T), Contested Cliffs#4(T), Wild Growth#50@38, Questing Beast#36, Nykthos, Shrine to Nyx#35(T), Kaheera, the Orphanguard#300000, Woodland Bellower#60, Krosan Warchief#28, Forest#13(new), Garruk's Packleader#19(new), Thragtusk#41(new), Utopia Sprawl#45(new)@38] hand=[] float=- life=21  
  board: board=[Stomping Ground#38, Wild Growth#49@38, Stomping Ground#39, Contested Cliffs#4, Wild Growth#50@38, Questing Beast#36, Nykthos, Shrine to Nyx#35, Kaheera, the Orphanguard#300000, Woodland Bellower#60, Krosan Warchief#28] hand=[Garruk's Packleader, Thragtusk, Forest] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Beasts/Beasts.cod' --profile 'decks/Beasts/Beasts.profile.json' --games 1 --seed 30014326 --game-index 14326`
- **merfolk_turns** x40 -- T6 m1 `{land=Island + cast:Rishadan Dockhand + equip:Lightning Greaves + cast:Wanderwine Prophets}`  
  6 oracle outcomes, none covers the engine's -- nearest pay1[Island#21:U] ; pay2[Island#17:U Island#13:U Island#24:U Island#25:U Three Tree City#51:W] ; pay3[(float only)] ; pay4[(float only)]: Lightning Greaves#26 on #1002 by engine, #34 by oracle; Rishadan Dockhand#34 only in oracle; float engine - oracle -; engine ended board=[Three Tree City#51(T), Island#17(T), Island#13(T), Emperor Mihail II#9, Island#24(T), Deeproot Pilgrimage#4, Lightning Greaves#26, 1/1 Merfolk Token#1001, Island#25(T), Wanderwine Prophets#60, 1/1 Merfolk Token#1002, Island#21(T)(new), Wanderwine Prophets#58(new)] hand=[] float=- life=20  
  board: board=[Three Tree City#51, Island#17, Island#13, Emperor Mihail II#9, Island#24, Deeproot Pilgrimage#4, Lightning Greaves#26, 1/1 Merfolk Token#1001, Island#25, Wanderwine Prophets#60, 1/1 Merfolk Token#1002] hand=[Island, Rishadan Dockhand] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Merfolk Turns/Merfolk Turns.cod' --profile 'decks/Merfolk Turns/Merfolk Turns.profile.json' --games 1 --seed 30009517 --game-index 9517`
- ... 1987 more signatures in flags.jsonl

## UNMODELED (578 flags, 57 signatures)

_the oracle cannot drive something this plan needs, so it gives no verdict._

- **selesnya_lifegain** x130 -- T4 m1 `{no land}`  
  a mana choice the oracle does not drive: Wirewood Lodge  
  board: board=[Razorverge Thicket#56, Fyndhorn Elves#36, Wirewood Lodge#60, Elvish Archdruid#22, Horizon Canopy#42, Elvish Mystic#26, Blossoming Bogbeast#9] hand=[Forest, Forest, Razorverge Thicket] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 30102110 --game-index 102110`
- **selesnya_lifegain** x52 -- T4 m1 `{land=Branchloft Pathway}`  
  a mana choice the oracle does not drive: Wirewood Lodge  
  board: board=[Horizon Canopy#42, Elvish Mystic#29, Wirewood Lodge#60, Brushland#19, Llanowar Elves#46] hand=[Blossoming Bogbeast, Branchloft Pathway, Branchloft Pathway] float=- life=22  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 30102626 --game-index 102626`
- **selesnya_lifegain** x48 -- T3 m1 `{land=Horizon Canopy}`  
  a mana choice the oracle does not drive: Wirewood Lodge  
  board: board=[Brushland#17, Elvish Mystic#26, Wirewood Lodge#60, Priest of Titania#52] hand=[Blossoming Bogbeast, Branchloft Pathway, Nykthos Paragon, Horizon Canopy, Nykthos Paragon] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 30102624 --game-index 102624`
- **selesnya_lifegain** x36 -- T4 m1 `{land=Blighted Steppe}`  
  a mana choice the oracle does not drive: Wirewood Lodge  
  board: board=[Horizon Canopy#42, Fyndhorn Elves#36, Branchloft Pathway#13, Llanowar Elves#44, Priest of Titania#52, Wirewood Lodge#60, Ageless Entity#1] hand=[Blighted Steppe, Razorverge Thicket, Blighted Steppe] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 30102392 --game-index 102392`
- **selesnya_lifegain** x28 -- T4 m1 `{land=Forest}`  
  a mana choice the oracle does not drive: Wirewood Lodge  
  board: board=[Razorverge Thicket#56, Fyndhorn Elves#36, Wirewood Lodge#60, Elvish Archdruid#22, Horizon Canopy#42, Elvish Mystic#26, Blossoming Bogbeast#9] hand=[Forest, Forest, Razorverge Thicket] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 30102110 --game-index 102110`
- **selesnya_lifegain** x22 -- T4 m1 `{land=Razorverge Thicket}`  
  a mana choice the oracle does not drive: Wirewood Lodge  
  board: board=[Razorverge Thicket#56, Fyndhorn Elves#36, Wirewood Lodge#60, Elvish Archdruid#22, Horizon Canopy#42, Elvish Mystic#26, Blossoming Bogbeast#9] hand=[Forest, Forest, Razorverge Thicket] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 30102110 --game-index 102110`
- **selesnya_lifegain** x18 -- T3 m1 `{land=Blighted Steppe + cast:Genesis Wave(x3) + cast:Elvish Mystic}`  
  a mana choice the oracle does not drive: Wirewood Lodge  
  board: board=[Brushland#17, Llanowar Elves#44, Wirewood Lodge#60, Priest of Titania#52] hand=[Blighted Steppe, Nykthos Paragon, Genesis Wave, Horizon Canopy, Elvish Mystic] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 30102126 --game-index 102126`
- **selesnya_lifegain** x16 -- T4 m1 `{no land + cast:Blossoming Bogbeast}`  
  a mana choice the oracle does not drive: Wirewood Lodge  
  board: board=[Horizon Canopy#42, Fyndhorn Elves#36, Horizon Canopy#43, Elvish Archdruid#22, Wirewood Lodge#60, Elvish Mystic#26, Ageless Entity#1] hand=[Branchloft Pathway, Blossoming Bogbeast, Craterhoof Behemoth, Brushland] float=- life=15  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 30102835 --game-index 102835`
- **selesnya_lifegain** x14 -- T5 m1 `{land=Horizon Canopy + cast:Feed the Clan}`  
  a mana choice the oracle does not drive: Wirewood Lodge  
  board: board=[Razorverge Thicket#59, Brushland#17, Priest of Titania#55, Wirewood Lodge#60, Elvish Archdruid#23, Horizon Canopy#42, Blossoming Bogbeast#11] hand=[Feed the Clan, Horizon Canopy, Razorverge Thicket] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 30104751 --game-index 104751`
- **selesnya_lifegain** x12 -- T4 m1 `{land=Blighted Steppe + cast:Genesis Wave(x16)}`  
  a mana choice the oracle does not drive: Wirewood Lodge  
  board: board=[Razorverge Thicket#56, Llanowar Elves#44, Razorverge Thicket#57, Elvish Archdruid#22, Wirewood Lodge#60, Priest of Titania#52, Priest of Titania#53] hand=[Genesis Wave, Nykthos Paragon, Feed the Clan, Blighted Steppe] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 30102183 --game-index 102183`
- **selesnya_lifegain** x12 -- T5 m1 `{land=Blighted Steppe + act:Blighted Steppe(x1)}`  
  a mana choice the oracle does not drive: Wirewood Lodge  
  board: board=[Razorverge Thicket#57, Elvish Mystic#26, Horizon Canopy#42, Elvish Archdruid#24, Wirewood Lodge#60, Elvish Mystic#27, Priest of Titania#55, Ageless Entity#3] hand=[Blighted Steppe] float=- life=34  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 30102765 --game-index 102765`
- **selesnya_lifegain** x12 -- T5 m1 `{land=Brushland}`  
  a mana choice the oracle does not drive: Wirewood Lodge  
  board: board=[Razorverge Thicket#59, Horizon Canopy#43, Priest of Titania#52, Wirewood Lodge#60, Elvish Archdruid#23, Priest of Titania#54, Craterhoof Behemoth#21, Ageless Entity#2] hand=[Blossoming Bogbeast, Ageless Entity, Brushland] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 30102921 --game-index 102921`
- ... 45 more signatures in flags.jsonl

## CAPPED (505 flags, 167 signatures)

_the payment search hit MTG_MANA_ORACLE_NODES and then the _RETRY escalation (400000); the complete side is partial._

- **selesnya_lifegain** x23 -- T6 m1 `{no land + act:Blighted Steppe(x1) + act:Blighted Steppe(x1)}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Branchloft Pathway#14, Blighted Steppe#6, Priest of Titania#52, Blighted Steppe#5, Elvish Archdruid#25, Elvish Archdruid#24, Elvish Archdruid#23, Fyndhorn Elves#37, Nykthos Paragon#49, Forest#34, Branchloft Pathway#13, Llanowar Elves#44, Fyndhorn Elves#36, Nykthos Paragon#48, Nykthos Paragon#51, Razorverge Thicket#58, Branchloft Pathway#15, Razorverge Thicket#56, Blighted Steppe#8, Branchlo  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 30103392 --game-index 103392`
- **selesnya_lifegain** x13 -- T6 m1 `{no land + act:Blighted Steppe(x1)}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Branchloft Pathway#14, Blighted Steppe#6, Priest of Titania#52, Blighted Steppe#5, Elvish Archdruid#25, Elvish Archdruid#24, Elvish Archdruid#23, Fyndhorn Elves#37, Nykthos Paragon#49, Forest#34, Branchloft Pathway#13, Llanowar Elves#44, Fyndhorn Elves#36, Nykthos Paragon#48, Nykthos Paragon#51, Razorverge Thicket#58, Branchloft Pathway#15, Razorverge Thicket#56, Blighted Steppe#8, Branchlo  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 30103392 --game-index 103392`
- **selesnya_lifegain** x12 -- T5 m1 `{land=Brushland + act:Blighted Steppe(x1) + act:Blighted Steppe(x1)}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Brushland#17, Elvish Mystic#27, Branchloft Pathway#15, Elvish Archdruid#24, Priest of Titania#53, Llanowar Elves#46, Fyndhorn Elves#37, Blighted Steppe#5, Priest of Titania#55, Blighted Steppe#8, Llanowar Elves#47, Blossoming Bogbeast#11, Wirewood Lodge#60, Blighted Steppe#6, Forest#34, Blighted Steppe#7, Branchloft Pathway#13] hand=[Nykthos Paragon, Brushland] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 30103302 --game-index 103302`
- **selesnya_lifegain** x10 -- T5 m1 `{land=Branchloft Pathway + cast:Nykthos Paragon + act:Blighted Steppe(x1) + untapcreature:Wirewood Lodge}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Brushland#17, Llanowar Elves#44, Blighted Steppe#5, Elvish Archdruid#22, Blighted Steppe#6, Priest of Titania#52, Priest of Titania#53, Brushland#18, Elvish Mystic#26, Wirewood Lodge#60, Elvish Mystic#27, Brushland#19, Elvish Mystic#28, Blossoming Bogbeast#9, Ageless Entity#1, Priest of Titania#54, Nykthos Paragon#48, Priest of Titania#55] hand=[Branchloft Pathway, Nykthos Paragon] float=-   
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 30102010 --game-index 102010`
- **selesnya_lifegain** x10 -- T5 m1 `{land=Branchloft Pathway + cast:Nykthos Paragon + act:Blighted Steppe(x1)}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Brushland#20, Llanowar Elves#46, Blighted Steppe#5, Elvish Archdruid#22, Wirewood Lodge#60, Elvish Mystic#29, Elvish Archdruid#24, Llanowar Elves#45, Branchloft Pathway#15, Priest of Titania#53, Blossoming Bogbeast#10, Razorverge Thicket#58, Fyndhorn Elves#36, Blighted Steppe#7, Elvish Mystic#28, Razorverge Thicket#59, Forest#34, Brushland#17, Horizon Canopy#42, Ageless Entity#3] hand=[Nykt  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 30102057 --game-index 102057`
- **selesnya_lifegain** x10 -- T5 m1 `{no land + cast:Nykthos Paragon + act:Blighted Steppe(x1)}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Brushland#20, Llanowar Elves#46, Blighted Steppe#5, Elvish Archdruid#22, Wirewood Lodge#60, Elvish Mystic#29, Elvish Archdruid#24, Llanowar Elves#45, Branchloft Pathway#15, Priest of Titania#53, Blossoming Bogbeast#10, Razorverge Thicket#58, Fyndhorn Elves#36, Blighted Steppe#7, Elvish Mystic#28, Razorverge Thicket#59, Forest#34, Brushland#17, Horizon Canopy#42, Ageless Entity#3] hand=[Nykt  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 30102057 --game-index 102057`
- **selesnya_lifegain** x10 -- T5 m1 `{land=Brushland + act:Blighted Steppe(x1)}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Brushland#17, Elvish Mystic#27, Branchloft Pathway#15, Elvish Archdruid#24, Priest of Titania#53, Llanowar Elves#46, Fyndhorn Elves#37, Blighted Steppe#5, Priest of Titania#55, Blighted Steppe#8, Llanowar Elves#47, Blossoming Bogbeast#11, Wirewood Lodge#60, Blighted Steppe#6, Forest#34, Blighted Steppe#7, Branchloft Pathway#13] hand=[Nykthos Paragon, Brushland] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 30103302 --game-index 103302`
- **selesnya_lifegain** x8 -- T5 m1 `{land=Branchloft Pathway + act:Blighted Steppe(x1) + untapcreature:Wirewood Lodge}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Brushland#20, Llanowar Elves#46, Blighted Steppe#5, Elvish Archdruid#22, Wirewood Lodge#60, Elvish Mystic#29, Elvish Archdruid#24, Llanowar Elves#45, Branchloft Pathway#15, Priest of Titania#53, Blossoming Bogbeast#10, Razorverge Thicket#58, Fyndhorn Elves#36, Blighted Steppe#7, Elvish Mystic#28, Razorverge Thicket#59, Forest#34, Brushland#17, Horizon Canopy#42, Ageless Entity#3] hand=[Nykt  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 30102057 --game-index 102057`
- **selesnya_lifegain** x8 -- T5 m1 `{land=Branchloft Pathway + act:Blighted Steppe(x1)}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Brushland#20, Llanowar Elves#46, Blighted Steppe#5, Elvish Archdruid#22, Wirewood Lodge#60, Elvish Mystic#29, Elvish Archdruid#24, Llanowar Elves#45, Branchloft Pathway#15, Priest of Titania#53, Blossoming Bogbeast#10, Razorverge Thicket#58, Fyndhorn Elves#36, Blighted Steppe#7, Elvish Mystic#28, Razorverge Thicket#59, Forest#34, Brushland#17, Horizon Canopy#42, Ageless Entity#3] hand=[Nykt  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 30102057 --game-index 102057`
- **mirrorwing_dragon** x7 -- T4 m1 `{land=Forest + cast:Elvish Mystic + cast:Ancestral Anger@43 + cast:Gold Rush@43 + cast:Ancestral Anger@43 + cast:Fists of Flame@43}`  
  payment search hit 400000 applies (MTG_MANA_ORACLE_NODES, then _RETRY); the complete side is partial for this plan  
  board: board=[Forest#13, Elvish Mystic#5, Forest#14, Ignoble Hierarch#39, Ignoble Hierarch#40, Ignoble Hierarch#41, Game Trail#29, Mirrorwing Dragon#43] hand=[Frontline Heroism, Elvish Mystic, Ancestral Anger, Gold Rush, Ancestral Anger, Forest, Fists of Flame] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Mirrorwing Dragon/Mirrorwing Dragon.cod' --profile 'decks/Mirrorwing Dragon/Mirrorwing Dragon.profile.json' --games 1 --seed 30028325 --game-index 28325`
- **selesnya_lifegain** x7 -- T6 m1 `{no land + cast:Elvish Mystic + act:Blighted Steppe(x1)}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Branchloft Pathway#14, Blighted Steppe#6, Priest of Titania#52, Blighted Steppe#5, Elvish Archdruid#25, Elvish Archdruid#24, Elvish Archdruid#23, Fyndhorn Elves#37, Nykthos Paragon#49, Forest#34, Branchloft Pathway#13, Llanowar Elves#44, Fyndhorn Elves#36, Nykthos Paragon#48, Nykthos Paragon#51, Razorverge Thicket#58, Branchloft Pathway#15, Razorverge Thicket#56, Blighted Steppe#8, Branchlo  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Selesnya Lifegain/Selesnya Lifegain.cod' --profile 'decks/Selesnya Lifegain/Selesnya Lifegain.profile.json' --games 1 --seed 30103392 --game-index 103392`
- **mirrorwing_dragon** x6 -- T4 m1 `{no land + cast:Frontline Heroism + cast:Ancestral Anger@43}`  
  payment search hit 400000 applies (MTG_MANA_ORACLE_NODES, then _RETRY); the complete side is partial for this plan  
  board: board=[Game Trail#29, Ignoble Hierarch#39, Sandstone Needle#54, Ignoble Hierarch#40, Forest#13, Mirrorwing Dragon#43] hand=[Frontline Heroism, Gold Rush, Ancestral Anger] float=- life=22  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Mirrorwing Dragon/Mirrorwing Dragon.cod' --profile 'decks/Mirrorwing Dragon/Mirrorwing Dragon.profile.json' --games 1 --seed 30024644 --game-index 24644`
- ... 155 more signatures in flags.jsonl

## CAPPED-DECISION (5266 flags, 178 signatures)

_the decision spent its priced work budget (MTG_MANA_ORACLE_DECISION_S, default 1300 priced s) before this plan's audit finished, so it has no verdict._

- **unpredictable_cyclone** x342 -- T6 m1 `{land=Mountain + cast:Ponder + act:Myriad Landscape(x1) + dig:Curator of Mysteries}`  
  oracle audit backstop (1300 thread-CPU s) spent before this plan was audited  
  board: board=[Steam Vents#45, Steam Vents#46, Xander's Lounge#60, Myriad Landscape#28, Watery Grave#59, Mountain#27, Unpredictable Cyclone#58, Emrakul, the Aeons Torn#15, Island#22] hand=[Long-Term Plans, Ponder, Remand, Ponder, Mountain, Curator of Mysteries, Island, Remand] float=- life=10  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30011211 --game-index 11211`
- **unpredictable_cyclone** x342 -- T6 m1 `{land=Island + cast:Ponder + act:Myriad Landscape(x1) + dig:Curator of Mysteries}`  
  oracle audit backstop (1300 thread-CPU s) spent before this plan was audited  
  board: board=[Steam Vents#45, Steam Vents#46, Xander's Lounge#60, Myriad Landscape#28, Watery Grave#59, Mountain#27, Unpredictable Cyclone#58, Emrakul, the Aeons Torn#15, Island#22] hand=[Long-Term Plans, Ponder, Remand, Ponder, Mountain, Curator of Mysteries, Island, Remand] float=- life=10  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30011211 --game-index 11211`
- **unpredictable_cyclone** x282 -- T6 m1 `{land=Island + cast:Ponder + cast:Long-Term Plans + dig:Curator of Mysteries}`  
  oracle audit backstop (1300 thread-CPU s) spent before this plan was audited  
  board: board=[Steam Vents#45, Steam Vents#46, Xander's Lounge#60, Myriad Landscape#28, Watery Grave#59, Mountain#27, Unpredictable Cyclone#58, Emrakul, the Aeons Torn#15, Island#22] hand=[Long-Term Plans, Ponder, Remand, Ponder, Mountain, Curator of Mysteries, Island, Remand] float=- life=10  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30011211 --game-index 11211`
- **unpredictable_cyclone** x282 -- T6 m1 `{land=Island + cast:Ponder + cast:Ponder + dig:Curator of Mysteries}`  
  oracle audit backstop (1300 thread-CPU s) spent before this plan was audited  
  board: board=[Steam Vents#45, Steam Vents#46, Xander's Lounge#60, Myriad Landscape#28, Watery Grave#59, Mountain#27, Unpredictable Cyclone#58, Emrakul, the Aeons Torn#15, Island#22] hand=[Long-Term Plans, Ponder, Remand, Ponder, Mountain, Curator of Mysteries, Island, Remand] float=- life=10  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30011211 --game-index 11211`
- **unpredictable_cyclone** x282 -- T6 m1 `{no land + cast:Ponder + act:Myriad Landscape(x1) + dig:Curator of Mysteries}`  
  oracle audit backstop (1300 thread-CPU s) spent before this plan was audited  
  board: board=[Steam Vents#45, Steam Vents#46, Xander's Lounge#60, Myriad Landscape#28, Watery Grave#59, Mountain#27, Unpredictable Cyclone#58, Emrakul, the Aeons Torn#15, Island#22] hand=[Long-Term Plans, Ponder, Remand, Ponder, Mountain, Curator of Mysteries, Island, Remand] float=- life=10  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30011211 --game-index 11211`
- **unpredictable_cyclone** x276 -- T6 m1 `{land=Mountain + cast:Ponder + dig:Curator of Mysteries}`  
  oracle audit backstop (1300 thread-CPU s) spent before this plan was audited  
  board: board=[Steam Vents#45, Steam Vents#46, Xander's Lounge#60, Myriad Landscape#28, Watery Grave#59, Mountain#27, Unpredictable Cyclone#58, Emrakul, the Aeons Torn#15, Island#22] hand=[Long-Term Plans, Ponder, Remand, Ponder, Mountain, Curator of Mysteries, Island, Remand] float=- life=10  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30011211 --game-index 11211`
- **unpredictable_cyclone** x276 -- T6 m1 `{land=Island + cast:Ponder + dig:Curator of Mysteries}`  
  oracle audit backstop (1300 thread-CPU s) spent before this plan was audited  
  board: board=[Steam Vents#45, Steam Vents#46, Xander's Lounge#60, Myriad Landscape#28, Watery Grave#59, Mountain#27, Unpredictable Cyclone#58, Emrakul, the Aeons Torn#15, Island#22] hand=[Long-Term Plans, Ponder, Remand, Ponder, Mountain, Curator of Mysteries, Island, Remand] float=- life=10  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30011211 --game-index 11211`
- **unpredictable_cyclone** x228 -- T6 m1 `{no land + cast:Ponder + cast:Long-Term Plans + dig:Curator of Mysteries}`  
  oracle audit backstop (1300 thread-CPU s) spent before this plan was audited  
  board: board=[Steam Vents#45, Steam Vents#46, Xander's Lounge#60, Myriad Landscape#28, Watery Grave#59, Mountain#27, Unpredictable Cyclone#58, Emrakul, the Aeons Torn#15, Island#22] hand=[Long-Term Plans, Ponder, Remand, Ponder, Mountain, Curator of Mysteries, Island, Remand] float=- life=10  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30011211 --game-index 11211`
- **unpredictable_cyclone** x227 -- T6 m1 `{no land + cast:Ponder + cast:Ponder + dig:Curator of Mysteries}`  
  oracle audit backstop (1300 thread-CPU s) spent before this plan was audited  
  board: board=[Steam Vents#45, Steam Vents#46, Xander's Lounge#60, Myriad Landscape#28, Watery Grave#59, Mountain#27, Unpredictable Cyclone#58, Emrakul, the Aeons Torn#15, Island#22] hand=[Long-Term Plans, Ponder, Remand, Ponder, Mountain, Curator of Mysteries, Island, Remand] float=- life=10  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30011211 --game-index 11211`
- **unpredictable_cyclone** x222 -- T6 m1 `{no land + cast:Ponder + dig:Curator of Mysteries}`  
  oracle audit backstop (1300 thread-CPU s) spent before this plan was audited  
  board: board=[Steam Vents#45, Steam Vents#46, Xander's Lounge#60, Myriad Landscape#28, Watery Grave#59, Mountain#27, Unpredictable Cyclone#58, Emrakul, the Aeons Torn#15, Island#22] hand=[Long-Term Plans, Ponder, Remand, Ponder, Mountain, Curator of Mysteries, Island, Remand] float=- life=10  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30011211 --game-index 11211`
- **unpredictable_cyclone** x171 -- T6 m1 `{land=Mountain + cast:Long-Term Plans + act:Myriad Landscape(x1) + dig:Curator of Mysteries}`  
  oracle audit backstop (1300 thread-CPU s) spent before this plan was audited  
  board: board=[Steam Vents#45, Steam Vents#46, Xander's Lounge#60, Myriad Landscape#28, Watery Grave#59, Mountain#27, Unpredictable Cyclone#58, Emrakul, the Aeons Torn#15, Island#22] hand=[Long-Term Plans, Ponder, Remand, Ponder, Mountain, Curator of Mysteries, Island, Remand] float=- life=10  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30011211 --game-index 11211`
- **unpredictable_cyclone** x171 -- T6 m1 `{land=Island + cast:Long-Term Plans + act:Myriad Landscape(x1) + dig:Curator of Mysteries}`  
  oracle audit backstop (1300 thread-CPU s) spent before this plan was audited  
  board: board=[Steam Vents#45, Steam Vents#46, Xander's Lounge#60, Myriad Landscape#28, Watery Grave#59, Mountain#27, Unpredictable Cyclone#58, Emrakul, the Aeons Torn#15, Island#22] hand=[Long-Term Plans, Ponder, Remand, Ponder, Mountain, Curator of Mysteries, Island, Remand] float=- life=10  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' --profile 'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json' --games 1 --seed 30011211 --game-index 11211`
- ... 166 more signatures in flags.jsonl

