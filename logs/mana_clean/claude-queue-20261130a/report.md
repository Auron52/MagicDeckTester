# Mana-clean gate `claude-queue-20261130a`

Mana-clean gate run: 6 decks, games (seed 30000000 + game index) worldfire 61000-65999, gods 45000-49999, goblins 145000-149999, boars 25000-29999, anti_lifegain 95000-99999, five_colour 22000-26999; src `e5e2037e813e`, binary `build/PGO/mtg`, `MTG_MANA_ORACLE=2`. ISSUE classes: ENUM-GAP, APPLY-DROP, APPLY-DROP-ORDER, DOMINATED-CREATURE, DOMINATED-ONESHOT, DOMINATED-HASTE, DOMINATED-OTHER, ORACLE-GAP, UNMODELED, CAPPED, CAPPED-DECISION (disclosed, not failed: DOMINATED-LIFE). The sections below the verdict table read only the first 5000 whole flag lines per deck and class; the table's counts are exact.

## Verdict per deck

| deck | games | verdict | issues | ENUM-GAP | APPLY-DROP | APPLY-DROP-ORDER | DOMINATED-CREATURE | DOMINATED-HASTE | DOMINATED-LIFE | ORACLE-GAP | UNMODELED | CAPPED | CAPPED-DECISION | PHANTOM | CONTINUATION-DIFFERS | DROP-COVERED | DOMINATED-LAND | HIDDEN-INFO |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| worldfire | 5000 | issues | 90 | 0 | 48 | 42 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 142502 | 3614 | 5697 | 8940 | 3 |
| gods | 5000 | issues | 1895 | 1 | 0 | 0 | 0 | 0 | 1032 | 0 | 0 | 3 | 1891 | 266 | 111 | 366 | 1168 | 0 |
| goblins | 5000 | issues | 3846 | 180 | 733 | 102 | 0 | 0 | 0 | 452 | 0 | 376 | 2003 | 2508 | 599 | 5242 | 846 | 3 |
| boars | 5000 | issues | 2649 | 8 | 4 | 3 | 2362 | 93 | 0 | 19 | 0 | 0 | 160 | 1037 | 56 | 1864 | 5491 | 0 |
| anti_lifegain | 5000 | issues | 3807 | 0 | 0 | 0 | 0 | 0 | 0 | 3807 | 0 | 0 | 0 | 0 | 377 | 0 | 2643 | 0 |
| five_colour | 5000 | issues | 10795 | 62 | 1911 | 341 | 1108 | 0 | 0 | 1443 | 346 | 322 | 5262 | 7693 | 255 | 691 | 14636 | 0 |

**MISS = 6998, ORACLE-GAP = 5721.** Play identity with the oracle off: byte-identical.

```
=== MANA ORACLE leftover fold: tables=127806770 folded=2390449397 checked=0 mismatch=0 conflicts=0 spills=0 ===
=== MANA ORACLE pay-table memo: lookups=178948932 hits=53661664 kept=28974781 budget_full=29384963 checked=0 mismatch=0 ===
=== MANA ORACLE: decisions=226881 plans=1692463 skipped=0 applies=1118640935 frontiers=630392630 pruned=317790405 options=1069481519 engine_drops=166237 gate_rejects=3728640(checked 3622221, skipped 104100) MISS=6664 ORACLE-GAP=5101 UNMODELED=302 CAPPED=655 ms=174808628 ===
=== MANA ORACLE classes: ORACLE-GAP=5101 ENUM-GAP=66 APPLY-DROP=1736 APPLY-DROP-ORDER=370 PHANTOM=150265 DOMINATED-CREATURE=3367 DOMINATED-HASTE=93 DOMINATED-LIFE=1032 DOMINATED-LAND=31048 CONTINUATION-DIFFERS=4395 DROP-COVERED=10095 UNMODELED=302 CAPPED=655 HIDDEN-INFO=3 CAPPED-DECISION=9316 ===
=== MANA ORACLE enum-gap rejections: noop=23945 hidden=0 host_blind=0 cont_land=118 provider=0 ===
=== MANA ORACLE hit-only cuts: 74480919 unpayable-payment subtrees not built ===
=== MANA ORACLE order fold: 794275 order variants are an earlier order's apply (trailing activations) ===
=== MANA ORACLE feed colours: 12165901 named feed units tried, 0 paid ===
=== MANA ORACLE order fold: 4 plans past the order bound searched by fold class ===
=== MANA ORACLE hit-only cuts: 2762853 frontiers below a dropped action not built ===
=== MANA ORACLE goal fold: 548557 plans, 2384598 frontiers not expanded, 117 plans realised again in full, 0 checked ===
=== MANA ORACLE decision budget: 32 decisions spent it, 9126 plans not audited ===
=== MANA ORACLE board memory: 443 searches capped by MTG_MANA_ORACLE_BOARD_MB, 421217326 pruned frontier boards and 857574 hit-only outcome boards given back early ===
=== MANA ORACLE shared boards: 80814419 outcome boards held for 427954770 outcomes (347140351 shared); 0 share checks ===
=== MANA ORACLE capped-plan escalation: 33926 retried, 33149 finished ===
=== MANA ORACLE unmodeled: 98 x engine tapped a mana source outside any payment ===
=== MANA ORACLE unmodeled: 126199 x floating pool too large to enumerate set-asides ===
=== MANA ORACLE unmodeled: 264062 x gate-rejected loop / combo variant (not driven) ===
=== MANA ORACLE unmodeled: 1940 x payment enumeration capped ===
=== MANA ORACLE rollback census: lost=2172 depth0=268 depth1=1098 depth2=194 depth3+=70 inconsistent=0 capped=71 unfaithful=31 no-failed-payment=4 unmodeled=0 reorder=370 off-menu=66 need_in_plan=1654 need_later=82 pay_rollback_rescued=2/1736 ===
```

## Per deck

| deck | decisions | plans | ENUM-GAP | APPLY-DROP | APPLY-DROP-ORDER | DOMINATED-CREATURE | DOMINATED-HASTE | ORACLE-GAP | UNMODELED | CAPPED | CAPPED-DECISION |
|---|---|---|---|---|---|---|---|---|---|---|---|
| worldfire | 57424 | 513870 | 0 | 48 | 42 | 0 | 0 | 0 | 0 | 0 | 0 |
| gods | 50630 | 291169 | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 3 | 1891 |
| goblins | 32901 | 549478 | 180 | 733 | 102 | 0 | 0 | 452 | 0 | 376 | 2003 |
| boars | 42537 | 389463 | 8 | 4 | 3 | 2362 | 93 | 19 | 0 | 0 | 160 |
| anti_lifegain | 37247 | 140372 | 0 | 0 | 0 | 0 | 0 | 3807 | 0 | 0 | 0 |
| five_colour | 44795 | 392505 | 62 | 1911 | 341 | 1108 | 0 | 1443 | 346 | 322 | 5000 |

## Rollback census

_Lost lines: APPLY-DROP split by DEPTH -- how many of the engine's mana decisions before the failing payment must be re-made (0 = the failing payment itself had a way; 1 = the payment before it, i.e. a one-step rollback); reorder = only another cast order pays (APPLY-DROP-ORDER); off-menu = a mana gate kept it off the menu (ENUM-GAP). rescued = MTG_PAY_ROLLBACK forced on recovers the APPLY-DROP; need-later = a lost action the plan did not declare; unmodeled = every paying line rests on an engine mana choice the oracle does not drive (no depth)._

| deck | depth0 | depth1 | depth2 | depth3+ | capped | unfaithful | no-failed-payment | reorder | off-menu | rescued | need-later |
|---|---|---|---|---|---|---|---|---|---|---|---|
| worldfire | 0 | 9 | 17 | 18 | 0 | 0 | 4 | 42 | 0 | 0 | 18 |
| gods | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 1 | 0 | 0 |
| goblins | 0 | 732 | 1 | 0 | 0 | 0 | 0 | 102 | 180 | 0 | 11 |
| boars | 0 | 1 | 2 | 1 | 0 | 0 | 0 | 3 | 8 | 0 | 4 |
| five_colour | 268 | 1289 | 192 | 60 | 71 | 31 | 0 | 341 | 62 | 2 | 65 |

## ENUM-GAP (251 flags, 236 signatures)

_a mana gate kept this plan off the menu, yet an order and payment realise it, reaching a board no menu entry reaches._

- **goblins** x5 -- T1 m1 `{land=Mountain + cast:Skirk Prospector + cast:Lightning Bolt}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Mountain#24:R] ; pay2[Skirk Prospector#56:R(eat)]  
  board: board=[] hand=[Mountain, Skirk Prospector, Goblin Lackey, Aether Vial, Goblin Piledriver, Siege-Gang Commander, Lightning Bolt] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=1 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30145604 --game-index 145604`
- **goblins** x3 -- T2 m1 `{land=Mountain + cast:Goblin Piledriver + cast:Goblin Piledriver}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Mountain#26:R Mountain#38:R] ; pay2[Goblin Piledriver#18:R(eat) Skirk Prospector#56:R(eat)]  
  board: board=[Mountain#26, Skirk Prospector#56] hand=[Goblin Piledriver, Mountain, Goblin Piledriver] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30146366 --game-index 146366`
- **goblins** x2 -- T3 m2 `{no land + sacoutlet:Siege-Gang Commander + tapfortokens:Krenko, Mob Boss + sacoutlet:Siege-Gang Commander}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[1/1 Goblin Token#1003:R(eat) 1/1 Goblin Token#1004:R(eat) 1/1 Goblin Token#1005:R(eat) 1/1 Goblin Token#1006:R(eat) 1/1 Goblin Token#1007:R(eat) 1/1 Goblin Token#1008:R(eat)] ; pay2[Krenko, Mob Boss#20:R(eat) Skirk Prospector#56:R(eat)]  
  board: board=[Mountain#24(T), Mountain#25(T), Skirk Prospector#56(T), Siege-Gang Commander#52(T), 1/1 Goblin Token#1001(T), 1/1 Goblin Token#1002(T), Mountain#26(T)(new), Goblin Chieftain#5(T)(new), Goblin Lackey#11(T)(new), Krenko, Mob Boss#20(new)] hand=[] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30145314 --game-index 145314`
- **goblins** x2 -- T2 m1 `{no land + cast:Skirk Prospector + cast:Goblin Lackey + cast:Goblin Piledriver}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Mountain#24:R] ; pay2[Goblin Lackey#9:R(eat)] ; pay3[Goblin Lackey#10:R(eat) Skirk Prospector#56:R(eat)]  
  board: board=[Mountain#24, Goblin Lackey#9] hand=[Skirk Prospector, Lightning Bolt, Siege-Gang Commander, Aether Vial, Goblin Lackey, Goblin Piledriver] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30145710 --game-index 145710`
- **goblins** x2 -- T2 m1 `{no land + cast:Goblin Lackey + cast:Skirk Prospector}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Mountain#24:R] ; pay2[Skirk Prospector#56:R(eat)]  
  board: board=[Mountain#24, Aether Vial#1] hand=[Mountain, Goblin Lackey, Skirk Prospector, Goblin Piledriver, Stingscourger, Goblin King] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30147658 --game-index 147658`
- **goblins** x2 -- T2 m1 `{no land + cast:Goblin Piledriver + cast:Goblin Lackey}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Mountain#44:R] ; pay2[Goblin Lackey#10:R(eat) Skirk Prospector#57:R(eat)]  
  board: board=[Mountain#44, Skirk Prospector#57] hand=[Goblin Piledriver, Goblin Chieftain, Mountain, Mountain, Goblin Chieftain, Goblin Lackey] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30148971 --game-index 148971`
- **goblins** x2 -- T2 m2 `{no land + channel:Twinshot Sniper + sac:Skirk Prospector}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Skirk Prospector#56:R(eat)]  
  board: board=[Mountain#30(T), Skirk Prospector#56(T), Mountain#34(T)(new), Rundvelt Hordemaster#49(new)] hand=[Goblin Chieftain, Siege-Gang Commander, Mountain, Twinshot Sniper] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30149491 --game-index 149491`
- **five_colour** x2 -- T4 m1 `{no land + cast:Faeburrow Elder + cast:Lightning Greaves + garth:Garth One-Eye}`  
  a mana gate kept this plan off the menu, but casting Lightning Greaves > Faeburrow Elder pays every action with pay1[Bloom Tender#8:W] ; pay2[(float only)]  
  board: board=[Breeding Pool#9, Birds of Paradise#5, Jetmir's Garden#25, Bloom Tender#8, Blood Crypt#6, Garth One-Eye#20] hand=[Mana Cannons, Faeburrow Elder, Lightning Greaves] float=- life=14  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Five Colour/Five Colour.cod' --profile 'decks/Five Colour/Five Colour.profile.json' --games 1 --seed 30024130 --game-index 24130`
- **five_colour** x2 -- T4 m1 `{no land + cast:Mana Cannons + cast:Lightning Greaves + garth:Garth One-Eye}`  
  a mana gate kept this plan off the menu, but casting Lightning Greaves > Mana Cannons pays every action with pay1[Bloom Tender#8:W] ; pay2[(float only)]  
  board: board=[Breeding Pool#9, Birds of Paradise#5, Jetmir's Garden#25, Bloom Tender#8, Blood Crypt#6, Garth One-Eye#20] hand=[Mana Cannons, Faeburrow Elder, Lightning Greaves] float=- life=14  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Five Colour/Five Colour.cod' --profile 'decks/Five Colour/Five Colour.profile.json' --games 1 --seed 30024130 --game-index 24130`
- **five_colour** x2 -- T5 m1 `{land=Wooded Foothills + cast:Jared Carthalion + cast:Deathrite Shaman + garth:Garth One-Eye}`  
  a mana gate kept this plan off the menu, but casting Deathrite Shaman > Jared Carthalion pays every action with pay1[Blood Crypt#6:B] ; pay2[Bloom Tender#7:W]  
  board: board=[Breeding Pool#9, Birds of Paradise#2, Stomping Ground#46, Mana Cannons#31, Bloom Tender#7, Blood Crypt#6, Garth One-Eye#20] hand=[Windswept Heath, Wooded Foothills, Jared Carthalion, Deathrite Shaman] float=- life=12  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Five Colour/Five Colour.cod' --profile 'decks/Five Colour/Five Colour.profile.json' --games 1 --seed 30024486 --game-index 24486`
- **five_colour** x2 -- T6 m1 `{no land + cast:Faeburrow Elder + cast:Jared Carthalion + garth:Garth One-Eye}`  
  a mana gate kept this plan off the menu, but casting Jared Carthalion > Faeburrow Elder pays every action with pay1[Bloom Tender#7:W] ; pay2[Deathrite Shaman#15:W Breeding Pool#9:G Jetmir's Garden#25:R]  
  board: board=[Godless Shrine#21, Deathrite Shaman#15, Breeding Pool#9, Bloom Tender#7, Garth One-Eye#20, Two-Headed Hellkite#47, Deathrite Shaman#13, Jetmir's Garden#25] hand=[Faeburrow Elder, Jared Carthalion, Faeburrow Elder, Lightning Greaves, Deathrite Shaman] float=- life=14  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Five Colour/Five Colour.cod' --profile 'decks/Five Colour/Five Colour.profile.json' --games 1 --seed 30025694 --game-index 25694`
- **goblins** x1 -- T2 m2 `{no land + cast:Siege-Gang Commander + cast:Goblin Chieftain + sac:Skirk Prospector}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Muxus, Goblin Grandee#47:R(eat) Goblin Lackey#12:R(eat) Goblin Matron#13:R(eat) Goblin Chieftain#6:R(eat)] ; pay2[1/1 Goblin Token#1000:R(eat) Siege-Gang Commander#53:R(eat) Skirk Prospector#57:R(eat)]  
  board: board=[Mountain#24(T), Goblin Lackey#9(T), Mountain#27(T)(new), Mogg War Marshal#23(new), 1/1 Goblin Token#1000(new), Muxus, Goblin Grandee#47(new), Goblin Lackey#12(new), Skirk Prospector#57(new), Goblin Matron#13(new), Goblin Chieftain#6(new)] hand=[Siege-Gang Commander, Mountain, Goblin Chieftain] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30145070 --game-index 145070`
- ... 224 more signatures in flags.jsonl

## APPLY-DROP (2696 flags, 627 signatures)

_the menu offers the plan; the engine's payment drops an action that a legal payment pays._

- **goblins** x162 -- T3 m1 `{no land + cast:Goblin Matron + cast:Goblin Lackey}`  
  engine dropped [cast Goblin Lackey]; every action pays with pay1[Goblin Piledriver#18:R(eat) Muxus, Goblin Grandee#46:R(eat) Skirk Prospector#57:R(eat)] ; pay2[Mountain#42:R], reaching a board the menu's other order of these actions does not (Mountain#35 tapped by engine only; Goblin Piledriver#18 only in engine; Skirk Prospector#57 only in engine; Goblin King#8 only in engine; Goblin Lackey#10 only in oracle; Goblin Lackey#11 only in oracle; Goblin Matron#14 only in oracle; Goblin Lackey#12 only in oracle; hand size differs; graveyard size differs; library order differs at 23; spells cast differs; float engine - oracle -) || ROLLBACK depth1: keep the engine's first 0 mana decisions, re-make  
  board: board=[Mountain#42, Goblin Lackey#10, Mountain#35, Goblin Piledriver#18, Muxus, Goblin Grandee#46, Skirk Prospector#57, Goblin Lackey#11] hand=[Goblin Matron, Goblin King, Goblin Lackey] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30145150 --game-index 145150`
- **goblins** x36 -- T3 m1 `{no land + cast:Goblin Matron + cast:Goblin Piledriver}`  
  engine dropped [cast Goblin Piledriver]; every action pays with pay1[Goblin Piledriver#17:R(eat) Muxus, Goblin Grandee#45:R(eat) Skirk Prospector#57:R(eat)] ; pay2[Cavern of Souls#3:C Mountain#42:R], reaching a board the menu's other order of these actions does not (Goblin Chieftain#6 only in engine; Goblin Lackey#12 only in oracle; Goblin Matron#14 only in oracle; Goblin Piledriver#16 only in oracle; hand size differs; graveyard size differs; library order differs at 0; spells cast differs; float engine - oracle -) || ROLLBACK depth1: keep the engine's first 0 mana decisions, re-make the rest (decision #2 is the payment that failed) and every action pays: pay1[Goblin Piledriver#17:R(eat) Mu  
  board: board=[Cavern of Souls#3, Goblin Lackey#12, Mountain#42, Goblin Piledriver#17, Muxus, Goblin Grandee#45, Skirk Prospector#57] hand=[Goblin Matron, Goblin Matron, Muxus, Goblin Grandee, Goblin Piledriver] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30147365 --game-index 147365`
- **goblins** x30 -- T3 m1 `{land=Three Tree City + cast:Skirk Prospector + cast:Goblin Chieftain + cast:Goblin Warchief}`  
  engine dropped [cast Skirk Prospector, cast Goblin Chieftain]; every action pays with pay1[Mountain#24:R Mountain#25:R Three Tree City#59:R] ; pay2[(float only)] ; pay3[Skirk Prospector#56:R(eat)] || ROLLBACK depth1: keep the engine's first 0 mana decisions, re-make the rest (decision #2 is the payment that failed) and every action pays: pay1[Mountain#24:R Mountain#25:R Three Tree City#59:R] ; pay2[(float only)] ; pay3[Skirk Prospector#56:R(eat)]; MTG_PAY_ROLLBACK (forced on) does not recover it  
  board: board=[Mountain#24, Goblin Lackey#9, Mountain#25, Goblin Piledriver#15, Muxus, Goblin Grandee#45, Goblin Matron#13, Goblin Piledriver#16] hand=[Goblin King, Skirk Prospector, Three Tree City, Goblin Chieftain, Goblin Warchief] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30148880 --game-index 148880`
- **goblins** x30 -- T3 m1 `{land=Three Tree City + cast:Goblin King + cast:Skirk Prospector + cast:Goblin Warchief}`  
  engine dropped [cast Skirk Prospector, cast Goblin King]; every action pays with pay1[Mountain#24:R Mountain#25:R Three Tree City#59:R] ; pay2[(float only)] ; pay3[Skirk Prospector#56:R(eat)] || ROLLBACK depth1: keep the engine's first 0 mana decisions, re-make the rest (decision #2 is the payment that failed) and every action pays: pay1[Mountain#24:R Mountain#25:R Three Tree City#59:R] ; pay2[(float only)] ; pay3[Skirk Prospector#56:R(eat)]; MTG_PAY_ROLLBACK (forced on) does not recover it  
  board: board=[Mountain#24, Goblin Lackey#9, Mountain#25, Goblin Piledriver#15, Muxus, Goblin Grandee#45, Goblin Matron#13, Goblin Piledriver#16] hand=[Goblin King, Skirk Prospector, Three Tree City, Goblin Chieftain, Goblin Warchief] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30148880 --game-index 148880`
- **goblins** x30 -- T3 m1 `{land=Three Tree City + cast:Goblin King + cast:Skirk Prospector + cast:Goblin Chieftain}`  
  engine dropped [cast Skirk Prospector, cast Goblin Chieftain]; every action pays with pay1[Mountain#24:R Mountain#25:R Three Tree City#59:R] ; pay2[(float only)] ; pay3[Goblin King#7:R(eat) Skirk Prospector#56:R(eat)] || ROLLBACK depth1: keep the engine's first 0 mana decisions, re-make the rest (decision #2 is the payment that failed) and every action pays: pay1[Mountain#24:R Mountain#25:R Three Tree City#59:R] ; pay2[(float only)] ; pay3[Goblin King#7:R(eat) Skirk Prospector#56:R(eat)]; MTG_PAY_ROLLBACK (forced on) does not recover it  
  board: board=[Mountain#24, Goblin Lackey#9, Mountain#25, Goblin Piledriver#15, Muxus, Goblin Grandee#45, Goblin Matron#13, Goblin Piledriver#16] hand=[Goblin King, Skirk Prospector, Three Tree City, Goblin Chieftain, Goblin Warchief] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30148880 --game-index 148880`
- **five_colour** x28 -- T3 m1 `{land=Stomping Ground + cast:Maelstrom Archangel + cast:Oko, Thief of Crowns}`  
  engine dropped [cast Oko, Thief of Crowns]; every action pays with pay1[Deathrite Shaman#15:W Breeding Pool#9:U Stomping Ground#46:G] ; pay2[Blood Crypt#6:R Faeburrow Elder#17:W] || ROLLBACK depth1: keep the engine's first 0 mana decisions, re-make the rest (decision #2 is the payment that failed) and every action pays: pay1[Deathrite Shaman#15:W Breeding Pool#9:U Stomping Ground#46:G] ; pay2[Blood Crypt#6:R Faeburrow Elder#17:W]; MTG_PAY_ROLLBACK (forced on) does not recover it  
  board: board=[Blood Crypt#6, Deathrite Shaman#15, Breeding Pool#9, Faeburrow Elder#17] hand=[Bloom Tender, Stomping Ground, Island, Maelstrom Archangel, Oko, Thief of Crowns] float=- life=14  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Five Colour/Five Colour.cod' --profile 'decks/Five Colour/Five Colour.profile.json' --games 1 --seed 30022281 --game-index 22281`
- **five_colour** x28 -- T3 m1 `{land=Island + cast:Oko, Thief of Crowns + cast:Maelstrom Archangel}`  
  engine dropped [cast Oko, Thief of Crowns]; every action pays with pay1[Overgrown Tomb#40:B Stomping Ground#46:G Island#22:U] ; pay2[Deathrite Shaman#12:R Faeburrow Elder#16:W] || ROLLBACK depth1: keep the engine's first 0 mana decisions, re-make the rest (decision #2 is the payment that failed) and every action pays: pay1[Overgrown Tomb#40:B Stomping Ground#46:G Island#22:U] ; pay2[Deathrite Shaman#12:R Faeburrow Elder#16:W]; MTG_PAY_ROLLBACK (forced on) does not recover it  
  board: board=[Overgrown Tomb#40, Deathrite Shaman#12, Stomping Ground#46, Faeburrow Elder#16] hand=[Oko, Thief of Crowns, Maelstrom Archangel, Faeburrow Elder, Two-Headed Hellkite, Island, Scalding Tarn] float=- life=14  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Five Colour/Five Colour.cod' --profile 'decks/Five Colour/Five Colour.profile.json' --games 1 --seed 30023729 --game-index 23729`
- **goblins** x20 -- T3 m1 `{land=Three Tree City + cast:Goblin King + cast:Skirk Prospector + cast:Goblin Chieftain + cast:Goblin Warchief}`  
  engine dropped [cast Skirk Prospector, cast Goblin King, cast Goblin Chieftain]; every action pays with pay1[Mountain#24:R Mountain#25:R Three Tree City#59:R] ; pay2[(float only)] ; pay3[Goblin Warchief#19:R(eat)] ; pay4[Goblin Matron#13:R(eat) Goblin King#7:R(eat) Skirk Prospector#56:R(eat)] || ROLLBACK depth1: keep the engine's first 0 mana decisions, re-make the rest (decision #2 is the payment that failed) and every action pays: pay1[Mountain#24:R Mountain#25:R Three Tree City#59:R] ; pay2[(float only)] ; pay3[Goblin Warchief#19:R(eat)] ; pay4[Goblin Matron#13:R(eat) Goblin King#7:R(eat) Skirk Prospector#56:R(eat)]; MTG_PAY_ROLLBACK (forced on) does not recover it  
  board: board=[Mountain#24, Goblin Lackey#9, Mountain#25, Goblin Piledriver#15, Muxus, Goblin Grandee#45, Goblin Matron#13, Goblin Piledriver#16] hand=[Goblin King, Skirk Prospector, Three Tree City, Goblin Chieftain, Goblin Warchief] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30148880 --game-index 148880`
- **goblins** x18 -- T3 m1 `{no land + cast:Goblin Matron + cast:Goblin King}`  
  engine dropped [cast Goblin King]; every action pays with pay1[Goblin Piledriver#15:R(eat) Goblin Piledriver#16:R(eat) Muxus, Goblin Grandee#45:R(eat)] ; pay2[Mountain#24:R Goblin Matron#13:R(eat) Skirk Prospector#56:R(eat)], reaching a board the menu's other order of these actions does not (Mountain#25 tapped by engine only; Goblin Chieftain#5 only in engine; Goblin Lackey#9 only in oracle; Goblin King#7 only in oracle; hand size differs; graveyard size differs; library order differs at 14; spells cast differs; float engine - oracle -) || ROLLBACK depth1: keep the engine's first 0 mana decisions, re-make the rest (decision #2 is the payment that failed) and every action pays: pay1[Goblin Pi  
  board: board=[Mountain#24, Goblin Lackey#9, Mountain#25, Goblin Piledriver#15, Muxus, Goblin Grandee#45, Skirk Prospector#56, Goblin Piledriver#16] hand=[Twinshot Sniper, Siege-Gang Commander, Goblin Matron, Goblin King] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30145430 --game-index 145430`
- **goblins** x18 -- T3 m1 `{no land + cast:Goblin Matron + cast:Skirk Prospector + cast:Goblin King}`  
  engine dropped [cast Goblin King]; every action pays with pay1[Mountain#24:R] ; pay2[Goblin Piledriver#16:R(eat) Siege-Gang Commander#55:R(eat) 1/1 Goblin Token#1000:R(eat) 1/1 Goblin Token#1001:R(eat) 1/1 Goblin Token#1002:R(eat)] ; pay3[Mountain#25:R], reaching a board the menu's other order of these actions does not (Goblin Chieftain#6 only in engine; Goblin Lackey#9 only in oracle; Goblin Matron#13 only in oracle; Goblin King#8 only in oracle; hand size differs; graveyard size differs; library order differs at 15; spells cast differs; float engine - oracle -) || ROLLBACK depth1: keep the engine's first 1 mana decision, re-make the rest (decision #3 is the payment that failed) and every a  
  board: board=[Mountain#24, Goblin Lackey#9, Mountain#25, Goblin Piledriver#16, Siege-Gang Commander#55, 1/1 Goblin Token#1000, 1/1 Goblin Token#1001, 1/1 Goblin Token#1002] hand=[Goblin Matron, Goblin Piledriver, Skirk Prospector, Goblin King] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30146385 --game-index 146385`
- **goblins** x18 -- T3 m1 `{no land + cast:Goblin Matron + cast:Skirk Prospector}`  
  engine dropped [cast Skirk Prospector]; every action pays with pay1[Mountain#24:R Krenko, Mob Boss#20:R(eat) Skirk Prospector#56:R(eat)] ; pay2[Mountain#25:R] ; pay3[Mountain#26:R], reaching a board the menu's other order of these actions does not (Skirk Prospector#56 only in engine; Goblin Piledriver#15 only in engine; Skirk Prospector#57 only in oracle; Goblin Warchief#19 only in oracle; hand size differs; graveyard size differs; library order differs at 27; spells cast differs; float engine - oracle -) || ROLLBACK depth1: keep the engine's first 0 mana decisions, re-make the rest (decision #2 is the payment that failed) and every action pays: pay1[Mountain#24:R Krenko, Mob Boss#20:R(eat)   
  board: board=[Mountain#24, Goblin Lackey#9, Mountain#25, Skirk Prospector#56, Krenko, Mob Boss#20] hand=[Goblin Matron, Goblin Warchief, Mountain, Skirk Prospector] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30146796 --game-index 146796`
- **goblins** x18 -- T3 m1 `{no land + cast:Goblin Matron + cast:Goblin Piledriver + cast:Skirk Prospector}`  
  engine dropped [cast Goblin Piledriver]; every action pays with pay1[Mountain#24:R] ; pay2[Siege-Gang Commander#55:R(eat) 1/1 Goblin Token#1000:R(eat) 1/1 Goblin Token#1001:R(eat) 1/1 Goblin Token#1002:R(eat)] ; pay3[Mountain#25:R], reaching a board the menu's other order of these actions does not (Goblin Chieftain#6 only in engine; Goblin Lackey#9 only in oracle; Goblin Piledriver#16 only in oracle; Goblin Matron#13 only in oracle; hand size differs; graveyard size differs; library order differs at 15; spells cast differs; float engine - oracle -) || ROLLBACK depth1: keep the engine's first 1 mana decision, re-make the rest (decision #3 is the payment that failed) and every action pays: pay  
  board: board=[Mountain#24, Goblin Lackey#9, Mountain#25, Goblin Piledriver#16, Siege-Gang Commander#55, 1/1 Goblin Token#1000, 1/1 Goblin Token#1001, 1/1 Goblin Token#1002] hand=[Goblin Matron, Goblin Piledriver, Skirk Prospector, Goblin King] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30146385 --game-index 146385`
- ... 615 more signatures in flags.jsonl

## APPLY-DROP-ORDER (488 flags, 132 signatures)

_as APPLY-DROP, but the payable realisation needs a different cast order._

- **goblins** x60 -- T3 m1 `{no land + cast:Muxus, Goblin Grandee + cast:Goblin King + cast:Skirk Prospector}`  
  engine dropped [cast Goblin King]; the order Skirk Prospector > Goblin King > Muxus, Goblin Grandee pays every action with pay1[Mountain#40:R] ; pay2[Goblin Warchief#19:R(eat) Goblin Chieftain#5:R(eat)] ; pay3[Mountain#30:R Goblin Lackey#10:R(eat) Goblin Piledriver#16:R(eat) Muxus, Goblin Grandee#46:R(eat) Goblin King#8:R(eat) Skirk Prospector#56:R(eat)]  
  board: board=[Mountain#40, Goblin Lackey#10, Mountain#30, Goblin Piledriver#16, Muxus, Goblin Grandee#46, Goblin Warchief#19, Goblin Chieftain#5] hand=[Siege-Gang Commander, Muxus, Goblin Grandee, Goblin King, Skirk Prospector] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30146695 --game-index 146695`
- **goblins** x40 -- T3 m1 `{no land + cast:Siege-Gang Commander + cast:Muxus, Goblin Grandee + cast:Goblin King + cast:Skirk Prospector}`  
  engine dropped [cast Goblin King]; the order Skirk Prospector > Goblin King > Siege-Gang Commander > Muxus, Goblin Grandee pays every action with pay1[Mountain#40:R] ; pay2[Muxus, Goblin Grandee#46:R(eat) Goblin Chieftain#5:R(eat)] ; pay3[Goblin Lackey#10:R(eat) Goblin Piledriver#16:R(eat) Goblin Warchief#19:R(eat) Goblin King#8:R(eat)] ; pay4[Mountain#30:R Siege-Gang Commander#53:R(eat) 1/1 Goblin Token#1000:R(eat) 1/1 Goblin Token#1001:R(eat) 1/1 Goblin Token#1002:R(eat) Skirk Prospector#56:R(eat)]  
  board: board=[Mountain#40, Goblin Lackey#10, Mountain#30, Goblin Piledriver#16, Muxus, Goblin Grandee#46, Goblin Warchief#19, Goblin Chieftain#5] hand=[Siege-Gang Commander, Muxus, Goblin Grandee, Goblin King, Skirk Prospector] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30146695 --game-index 146695`
- **five_colour** x14 -- T5 m1 `{no land + cast:Maelstrom Archangel + cast:Oko, Thief of Crowns + cast:Ancient Cornucopia + equip:Lightning Greaves}`  
  engine dropped [cast Oko, Thief of Crowns]; the order Maelstrom Archangel > Ancient Cornucopia > Oko, Thief of Crowns > equip:Lightning Greaves@26 pays every action with pay1[Stomping Ground#46:R Blood Crypt#6:B Steam Vents#45:U Godless Shrine#21:W Birds of Paradise#4:G] ; pay2[Faeburrow Elder#16:W] ; pay3[Ancient Cornucopia#1:G] ; pay4[(float only)]  
  board: board=[Stomping Ground#46, Blood Crypt#6, Lightning Greaves#26, Steam Vents#45, Godless Shrine#21, Birds of Paradise#4, Faeburrow Elder#16, Mana Cannons#31] hand=[Maelstrom Archangel, Oko, Thief of Crowns, Two-Headed Hellkite, Ancient Cornucopia] float=- life=11  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Five Colour/Five Colour.cod' --profile 'decks/Five Colour/Five Colour.profile.json' --games 1 --seed 30023087 --game-index 23087`
- **five_colour** x14 -- T5 m1 `{no land + cast:Maelstrom Archangel + cast:Oko, Thief of Crowns + cast:Ancient Cornucopia}`  
  engine dropped [cast Oko, Thief of Crowns]; the order Maelstrom Archangel > Ancient Cornucopia > Oko, Thief of Crowns pays every action with pay1[Stomping Ground#46:R Blood Crypt#6:B Steam Vents#45:U Godless Shrine#21:W Birds of Paradise#4:G] ; pay2[Faeburrow Elder#16:W] ; pay3[Ancient Cornucopia#1:G]  
  board: board=[Stomping Ground#46, Blood Crypt#6, Lightning Greaves#26, Steam Vents#45, Godless Shrine#21, Birds of Paradise#4, Faeburrow Elder#16, Mana Cannons#31] hand=[Maelstrom Archangel, Oko, Thief of Crowns, Two-Headed Hellkite, Ancient Cornucopia] float=- life=11  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Five Colour/Five Colour.cod' --profile 'decks/Five Colour/Five Colour.profile.json' --games 1 --seed 30023087 --game-index 23087`
- **five_colour** x14 -- T4 m1 `{no land + cast:Maelstrom Archangel + cast:Mana Cannons + cast:Oko, Thief of Crowns}`  
  engine dropped [cast Maelstrom Archangel, cast Oko, Thief of Crowns]; the order Maelstrom Archangel > Oko, Thief of Crowns > Mana Cannons pays every action with pay1[Breeding Pool#9:U Birds of Paradise#3:R Bloom Tender#7:W] ; pay2[Faeburrow Elder#19:W] ; pay3[Godless Shrine#21:W]  
  board: board=[Breeding Pool#9, Deathrite Shaman#12, Godless Shrine#21, Faeburrow Elder#19, Birds of Paradise#3, Bloom Tender#7] hand=[Maelstrom Archangel, Mana Cannons, Oko, Thief of Crowns, Nicol Bolas, Planeswalker] float=- life=15  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Five Colour/Five Colour.cod' --profile 'decks/Five Colour/Five Colour.profile.json' --games 1 --seed 30026575 --game-index 26575`
- **five_colour** x14 -- T4 m1 `{land=Island + cast:Maelstrom Archangel + cast:Oko, Thief of Crowns + cast:Ancient Cornucopia}`  
  engine dropped [cast Maelstrom Archangel]; the order Maelstrom Archangel > Ancient Cornucopia > Oko, Thief of Crowns pays every action with pay1[Birds of Paradise#4:B Jetmir's Garden#25:R Faeburrow Elder#17:W Island#22:U] ; pay2[Bloom Tender#7:W] ; pay3[Ancient Cornucopia#1:G]  
  board: board=[Overgrown Tomb#40, Birds of Paradise#4, Bloom Tender#7, Jetmir's Garden#25, Faeburrow Elder#17] hand=[Maelstrom Archangel, Oko, Thief of Crowns, Ancient Cornucopia, Island] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Five Colour/Five Colour.cod' --profile 'decks/Five Colour/Five Colour.profile.json' --games 1 --seed 30026715 --game-index 26715`
- **five_colour** x14 -- T4 m1 `{no land + cast:Maelstrom Archangel + cast:Oko, Thief of Crowns + cast:Ancient Cornucopia}`  
  engine dropped [cast Maelstrom Archangel]; the order Maelstrom Archangel > Ancient Cornucopia > Oko, Thief of Crowns pays every action with pay1[Overgrown Tomb#40:B Birds of Paradise#4:U Jetmir's Garden#25:R Faeburrow Elder#17:W] ; pay2[Bloom Tender#7:W] ; pay3[Ancient Cornucopia#1:G]  
  board: board=[Overgrown Tomb#40, Birds of Paradise#4, Bloom Tender#7, Jetmir's Garden#25, Faeburrow Elder#17] hand=[Maelstrom Archangel, Oko, Thief of Crowns, Ancient Cornucopia, Island] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Five Colour/Five Colour.cod' --profile 'decks/Five Colour/Five Colour.profile.json' --games 1 --seed 30026715 --game-index 26715`
- **five_colour** x8 -- T3 m1 `{land=Jetmir's Garden + cast:Deathrite Shaman + cast:Oko, Thief of Crowns + cast:Ancient Cornucopia}`  
  engine dropped [cast Deathrite Shaman]; the order Deathrite Shaman > Ancient Cornucopia > Oko, Thief of Crowns pays every action with pay1[Birds of Paradise#2:B] ; pay2[Faeburrow Elder#16:W] ; pay3[Overgrown Tomb#40:B Island#22:U Ancient Cornucopia#1:G]  
  board: board=[Overgrown Tomb#40, Birds of Paradise#2, Island#22, Faeburrow Elder#16] hand=[Two-Headed Hellkite, Deathrite Shaman, Oko, Thief of Crowns, Ancient Cornucopia, Mana Cannons, Jetmir's Garden] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Five Colour/Five Colour.cod' --profile 'decks/Five Colour/Five Colour.profile.json' --games 1 --seed 30024421 --game-index 24421`
- **five_colour** x8 -- T3 m1 `{no land + cast:Deathrite Shaman + cast:Oko, Thief of Crowns + cast:Ancient Cornucopia}`  
  engine dropped [cast Deathrite Shaman]; the order Deathrite Shaman > Ancient Cornucopia > Oko, Thief of Crowns pays every action with pay1[Birds of Paradise#2:B] ; pay2[Faeburrow Elder#16:W] ; pay3[Overgrown Tomb#40:B Island#22:U Ancient Cornucopia#1:G]  
  board: board=[Overgrown Tomb#40, Birds of Paradise#2, Island#22, Faeburrow Elder#16] hand=[Two-Headed Hellkite, Deathrite Shaman, Oko, Thief of Crowns, Ancient Cornucopia, Mana Cannons, Jetmir's Garden] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Five Colour/Five Colour.cod' --profile 'decks/Five Colour/Five Colour.profile.json' --games 1 --seed 30024421 --game-index 24421`
- **five_colour** x8 -- T3 m1 `{land=Scalding Tarn + cast:Ancient Cornucopia + cast:Jared Carthalion}`  
  engine dropped [cast Jared Carthalion]; the order Jared Carthalion > Ancient Cornucopia pays every action with pay1[Overgrown Tomb#40:B Birds of Paradise#2:W Birds of Paradise#3:G Steam Vents#45:U Blood Crypt#6:R] ; pay2[Bloom Tender#7:W]  
  board: board=[Overgrown Tomb#40, Birds of Paradise#2, Steam Vents#45, Birds of Paradise#3, Bloom Tender#7] hand=[Ancient Cornucopia, Maelstrom Archangel, Jared Carthalion, Scalding Tarn, Zagoth Triome] float=- life=15  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Five Colour/Five Colour.cod' --profile 'decks/Five Colour/Five Colour.profile.json' --games 1 --seed 30026387 --game-index 26387`
- **five_colour** x7 -- T4 m1 `{no land + cast:Jared Carthalion + cast:Bloom Tender + cast:Lightning Greaves + equip:Lightning Greaves}`  
  engine dropped [cast Jared Carthalion]; the order Bloom Tender > Lightning Greaves > Jared Carthalion > equip:Lightning Greaves@26 pays every action with pay1[Faeburrow Elder#16:W] ; pay2[Godless Shrine#21:W] ; pay3[(float only)] ; pay4[Stomping Ground#46:R Ancient Cornucopia#1:U Bloom Tender#7:W]  
  board: board=[Stomping Ground#46, Deathrite Shaman#12, Godless Shrine#21, Ancient Cornucopia#1, Deathrite Shaman#13, Faeburrow Elder#16] hand=[Jared Carthalion, Bloom Tender, Nicol Bolas, Planeswalker, Lightning Greaves] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Five Colour/Five Colour.cod' --profile 'decks/Five Colour/Five Colour.profile.json' --games 1 --seed 30022358 --game-index 22358`
- **five_colour** x7 -- T3 m1 `{land=Island + cast:Faeburrow Elder + cast:Lightning Greaves + cast:Oko, Thief of Crowns}`  
  engine dropped [cast Oko, Thief of Crowns]; the order Faeburrow Elder > Oko, Thief of Crowns > Lightning Greaves pays every action with pay1[Stomping Ground#46:G Deathrite Shaman#13:W Island#22:U] ; pay2[Birds of Paradise#4:U Bloom Tender#7:W] ; pay3[Overgrown Tomb#40:B]  
  board: board=[Overgrown Tomb#40, Birds of Paradise#4, Stomping Ground#46, Deathrite Shaman#13, Bloom Tender#7] hand=[Island, Faeburrow Elder, Lightning Greaves, Oko, Thief of Crowns] float=- life=14  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Five Colour/Five Colour.cod' --profile 'decks/Five Colour/Five Colour.profile.json' --games 1 --seed 30022855 --game-index 22855`
- ... 120 more signatures in flags.jsonl

## DOMINATED-CREATURE (3470 flags, 861 signatures)

_the engine's payment taps a creature that could attack, where another payment keeps it untapped and loses nothing._

- **boars** x218 -- T4 m1 `{no land + cast:Zhur-Taa Druid}`  
  keeps Somberwald Sage untapped (attacker) -- by paying pay1[Gruul Turf#21:R]; the engine ended board=[Gruul Turf#21(T), Stomping Ground#48, Somberwald Sage#46(T), Zhur-Taa Druid#58(new)] hand=[Raggadragga, Goreguts Boss, Herald of Ilharg, Gruul Turf, Herald's Horn, Ilharg, the Raze-Boar] float={R} creature-float={R}{R} life=16  
  board: board=[Gruul Turf#21, Stomping Ground#48, Somberwald Sage#46] hand=[Zhur-Taa Druid, Raggadragga, Goreguts Boss, Herald of Ilharg, Gruul Turf, Herald's Horn, Ilharg, the Raze-Boar] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30025028 --game-index 25028`
- **boars** x148 -- T6 m1 `{no land + cast:Decimator of the Provinces}`  
  keeps Birds of Paradise untapped (attacker); keeps Stomping Ground untapped -- by paying pay1[Gruul Turf#23:R Somberwald Sage#44:G(creature-only)]; the engine ended board=[Birds of Paradise#1(T), Gruul Turf#23(T), Stomping Ground#50(T), Somberwald Sage#44(T), Decimator of the Provinces#6(new)] hand=[End-Raze Forerunners, Herald of Ilharg, Lightning Greaves, Decimator of the Provinces] float={W} creature-float={W} life=15  
  board: board=[Birds of Paradise#1, Gruul Turf#23, Stomping Ground#50, Raggadragga, Goreguts Boss#39, Somberwald Sage#44] hand=[End-Raze Forerunners, Herald of Ilharg, Decimator of the Provinces, Lightning Greaves, Decimator of the Provinces] float=- life=15  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30025248 --game-index 25248`
- **boars** x80 -- T4 m1 `{no land + cast:Decimator of the Provinces}`  
  keeps Ignoble Hierarch untapped (attacker); keeps Stomping Ground untapped -- by paying pay1[Gruul Turf#21:R Somberwald Sage#43:G(creature-only)]; the engine ended board=[Ignoble Hierarch#30(T), Lightning Greaves#37, Gruul Turf#21(T), Stomping Ground#47(T), Somberwald Sage#43(T), Decimator of the Provinces#5(new)] hand=[End-Raze Forerunners, Flinthoof Boar, Decimator of the Provinces] float={W} creature-float={W} life=16  
  board: board=[Ignoble Hierarch#30, Lightning Greaves#37, Gruul Turf#21, Stomping Ground#47, Somberwald Sage#43, Raggadragga, Goreguts Boss#39] hand=[Decimator of the Provinces, End-Raze Forerunners, Flinthoof Boar, Decimator of the Provinces] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30026518 --game-index 26518`
- **boars** x71 -- T5 m1 `{no land + cast:Decimator of the Provinces}`  
  keeps Birds of Paradise untapped (attacker); keeps Forest untapped -- by paying pay1[Gruul Turf#21:R Somberwald Sage#43:G(creature-only)]; the engine ended board=[Birds of Paradise#1(T), Gruul Turf#21(T), Forest#17(T), Somberwald Sage#43(T), Decimator of the Provinces#5(new)] hand=[Somberwald Sage, Lightning Greaves] float={W} creature-float={W} life=20  
  board: board=[Birds of Paradise#1, Gruul Turf#21, Forest#17, Raggadragga, Goreguts Boss#40, Somberwald Sage#43] hand=[Decimator of the Provinces, Somberwald Sage, Lightning Greaves] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30025362 --game-index 25362`
- **boars** x69 -- T5 m1 `{land=Stomping Ground + cast:Zhur-Taa Druid}`  
  keeps Somberwald Sage untapped (attacker) -- by paying pay1[Gruul Turf#21:R]; the engine ended board=[Gruul Turf#21(T), Somberwald Sage#46(T), Ilharg, the Raze-Boar#33, Gruul Turf#23, Stomping Ground#48(new), Zhur-Taa Druid#58(new)] hand=[Raggadragga, Goreguts Boss, Herald of Ilharg, Herald's Horn, Wooded Foothills] float={R} creature-float={R}{R} life=14  
  board: board=[Gruul Turf#21, Somberwald Sage#46, Ilharg, the Raze-Boar#33, Gruul Turf#23] hand=[Zhur-Taa Druid, Raggadragga, Goreguts Boss, Herald of Ilharg, Herald's Horn, Stomping Ground, Wooded Foothills] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30025028 --game-index 25028`
- **boars** x57 -- T4 m1 `{land=Forest + cast:Zhur-Taa Druid}`  
  keeps Somberwald Sage untapped (attacker) -- by paying pay1[Gruul Turf#21:R]; the engine ended board=[Birds of Paradise#1, Flinthoof Boar#13, Gruul Turf#21(T), Stomping Ground#47, Somberwald Sage#43(T), Forest#17(new), Zhur-Taa Druid#58(new)] hand=[Ilharg, the Raze-Boar, Ilharg, the Raze-Boar, Lightning Greaves, Birds of Paradise] float={R} creature-float={R}{R} life=16  
  board: board=[Birds of Paradise#1, Flinthoof Boar#13, Gruul Turf#21, Stomping Ground#47, Somberwald Sage#43] hand=[Zhur-Taa Druid, Ilharg, the Raze-Boar, Forest, Ilharg, the Raze-Boar, Lightning Greaves, Birds of Paradise] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30025061 --game-index 25061`
- **boars** x53 -- T4 m1 `{land=Gruul Turf + cast:Birds of Paradise}`  
  keeps Somberwald Sage untapped (attacker) -- by paying pay1[Stomping Ground#47:G]; the engine ended board=[Birds of Paradise#1, Forest#17, Somberwald Sage#43(T), Rootbound Crag#42, Herald's Horn#28, Ilharg, the Raze-Boar#36, Birds of Paradise#3(new), Gruul Turf#21(T)(new)] hand=[End-Raze Forerunners, Somberwald Sage, Decimator of the Provinces, Stomping Ground] float={R} creature-float={G}{G} life=17  
  board: board=[Stomping Ground#47, Birds of Paradise#1, Forest#17, Somberwald Sage#43, Rootbound Crag#42, Herald's Horn#28, Ilharg, the Raze-Boar#36] hand=[End-Raze Forerunners, Somberwald Sage, Gruul Turf, Decimator of the Provinces, Birds of Paradise] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30025095 --game-index 25095`
- **boars** x46 -- T5 m1 `{no land + cast:Decimator of the Provinces}`  
  keeps Forest untapped; keeps Ignoble Hierarch untapped (attacker) -- by paying pay1[Gruul Turf#23:R Somberwald Sage#46:G(creature-only)]; the engine ended board=[Ignoble Hierarch#31(T), Flinthoof Boar#13, Gruul Turf#23(T), Forest#18(T), Somberwald Sage#46(T), Decimator of the Provinces#6(new)] hand=[Somberwald Sage, Ilharg, the Raze-Boar, Ilharg, the Raze-Boar, Zhur-Taa Druid] float={W} creature-float={W} life=20  
  board: board=[Ignoble Hierarch#31, Flinthoof Boar#13, Gruul Turf#23, Forest#18, Raggadragga, Goreguts Boss#40, Somberwald Sage#46] hand=[Decimator of the Provinces, Somberwald Sage, Ilharg, the Raze-Boar, Ilharg, the Raze-Boar, Zhur-Taa Druid] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30025789 --game-index 25789`
- **boars** x38 -- T4 m1 `{no land + cast:Zhur-Taa Druid + equip:Lightning Greaves}`  
  keeps Somberwald Sage untapped (attacker) -- by paying pay1[Gruul Turf#21:R] ; pay2[(float only)]; the engine ended board=[Birds of Paradise#3, Lightning Greaves#37, Gruul Turf#21(T), Stomping Ground#50, Somberwald Sage#46(T), Herald of Ilharg#26, Zhur-Taa Druid#59(new)] hand=[Raggadragga, Goreguts Boss, Gruul Turf, Ilharg, the Raze-Boar] float={R} creature-float={R}{R} life=15  
  board: board=[Birds of Paradise#3, Lightning Greaves#37, Gruul Turf#21, Stomping Ground#50, Somberwald Sage#46, Herald of Ilharg#26] hand=[Raggadragga, Goreguts Boss, Zhur-Taa Druid, Gruul Turf, Ilharg, the Raze-Boar] float=- life=15  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30025911 --game-index 25911`
- **boars** x29 -- T4 m1 `{land=Gruul Turf + cast:Ignoble Hierarch}`  
  keeps Somberwald Sage untapped (attacker) -- by paying pay1[Stomping Ground#50:G]; the engine ended board=[Mountain#38, Flinthoof Boar#13, Stomping Ground#48, Somberwald Sage#43(T), Ignoble Hierarch#31(new), Gruul Turf#21(T)(new)] hand=[Decimator of the Provinces, Gruul Turf, Stomping Ground] float={R} creature-float={G}{G} life=14  
  board: board=[Mountain#38, Stomping Ground#50, Flinthoof Boar#13, Stomping Ground#48, Somberwald Sage#43] hand=[Decimator of the Provinces, Gruul Turf, Gruul Turf, Ignoble Hierarch] float=- life=14  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30025132 --game-index 25132`
- **boars** x27 -- T4 m1 `{no land + cast:Decimator of the Provinces}`  
  keeps Forest untapped; keeps Ignoble Hierarch untapped (attacker) -- by paying pay1[Stomping Ground#50:R Stomping Ground#48:R Somberwald Sage#46:G(creature-only)]; the engine ended board=[Forest#18(T), Ignoble Hierarch#30(T), Stomping Ground#50(T), Somberwald Sage#46(T), Stomping Ground#48(T), Decimator of the Provinces#6(new)] hand=[Herald of Ilharg, Ignoble Hierarch] float={W} creature-float={W} life=14  
  board: board=[Forest#18, Ignoble Hierarch#30, Stomping Ground#50, Somberwald Sage#46, Stomping Ground#48, Raggadragga, Goreguts Boss#39] hand=[Decimator of the Provinces, Herald of Ilharg, Ignoble Hierarch] float=- life=14  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30025291 --game-index 25291`
- **boars** x23 -- T4 m1 `{land=Forest + cast:Flinthoof Boar + cast:Herald's Horn}`  
  keeps Ignoble Hierarch untapped (attacker) -- by paying pay1[Gruul Turf#23:R Stomping Ground#50:R] ; pay2[Forest#19:G]; the engine ended board=[Ignoble Hierarch#30(T), Zhur-Taa Druid#58, Gruul Turf#23(T), Stomping Ground#50(T), Ilharg, the Raze-Boar#33, Forest#19(T)(new), Herald's Horn#29(new), Flinthoof Boar#14(new)] hand=[Gruul Turf] float={*x1} life=15  
  board: board=[Ignoble Hierarch#30, Zhur-Taa Druid#58, Gruul Turf#23, Stomping Ground#50, Ilharg, the Raze-Boar#33] hand=[Gruul Turf, Forest, Flinthoof Boar, Herald's Horn] float=- life=15  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30025519 --game-index 25519`
- ... 849 more signatures in flags.jsonl

## DOMINATED-HASTE (93 flags, 44 signatures)

_another payment of the same plan gives a creature haste (Generator Servant's {C} spent on it)._

- **boars** x4 -- T5 m1 `{no land + cast:Herald's Horn + cast:Flinthoof Boar}`  
  haste on Flinthoof Boar -- by paying pay1[Stomping Ground#47:R Ignoble Hierarch#30:B Birds of Paradise#1:W] ; pay2[Somberwald Sage#43:G(creature-only)] ; pay3[Stomping Ground#48:R] ; pay4[Birds of Paradise#3:R]; the engine ended board=[Stomping Ground#47(T), Ignoble Hierarch#30(T), Birds of Paradise#1(T), Somberwald Sage#43(T), Birds of Paradise#3(T), Ilharg, the Raze-Boar#35, Herald's Horn#28(new), Flinthoof Boar#15(new), Stomping Ground#48(T)(new), Raggadragga, Goreguts Boss#39(new)] hand=[End-Raze Forerunners] float=- creature-float={R} life=14  
  board: board=[Stomping Ground#47, Ignoble Hierarch#30, Birds of Paradise#1, Somberwald Sage#43, Birds of Paradise#3, Ilharg, the Raze-Boar#35] hand=[Raggadragga, Goreguts Boss, End-Raze Forerunners, Herald's Horn, Flinthoof Boar, Wooded Foothills] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30025736 --game-index 25736`
- **boars** x4 -- T5 m1 `{land=Stomping Ground + cast:Flinthoof Boar + cast:Decimator of the Provinces}`  
  haste on Flinthoof Boar -- by paying pay1[Stomping Ground#47:G] ; pay2[Gruul Turf#22:R Somberwald Sage#43:G(creature-only)] ; pay3[Ignoble Hierarch#30:R Stomping Ground#49:R Stomping Ground#50:R] ; pay4[(float only)]; the engine ended board=[Ignoble Hierarch#30(T), Stomping Ground#49(T), Somberwald Sage#43(T), Stomping Ground#50(T), Herald's Horn#28, Ilharg, the Raze-Boar#33, Herald of Ilharg#24, Gruul Turf#22(T), Stomping Ground#47(T)(new), Flinthoof Boar#15(new), Decimator of the Provinces#8(new), Somberwald Sage#44(new)] hand=[] float=- creature-float={W} life=9  
  board: board=[Ignoble Hierarch#30, Stomping Ground#49, Somberwald Sage#43, Stomping Ground#50, Herald's Horn#28, Ilharg, the Raze-Boar#33, Herald of Ilharg#24, Raggadragga, Goreguts Boss#39, Gruul Turf#22] hand=[Stomping Ground, Somberwald Sage, Flinthoof Boar, Decimator of the Provinces] float=- life=11  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30025753 --game-index 25753`
- **boars** x4 -- T4 m1 `{land=Stomping Ground + cast:Herald's Horn + cast:Flinthoof Boar + cast:Flinthoof Boar}`  
  haste on Flinthoof Boar -- by paying pay1[Gruul Turf#23:R Stomping Ground#48:R] ; pay2[Stomping Ground#50:R Somberwald Sage#45:G(creature-only)] ; pay3[(float only)] ; pay4[(float only)]; the engine ended board=[Gruul Turf#23(T), Stomping Ground#50(T), Somberwald Sage#45(T), Stomping Ground#48(T)(new), Herald's Horn#28(new), Flinthoof Boar#15(new), Flinthoof Boar#13(new)] hand=[End-Raze Forerunners, Raggadragga, Goreguts Boss] float=- creature-float={R}{G} life=13  
  board: board=[Gruul Turf#23, Stomping Ground#50, Somberwald Sage#45] hand=[Herald's Horn, End-Raze Forerunners, Raggadragga, Goreguts Boss, Stomping Ground, Flinthoof Boar, Flinthoof Boar] float=- life=15  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30028422 --game-index 28422`
- **boars** x4 -- T5 m1 `{land=Stomping Ground + cast:Decimator of the Provinces + cast:Flinthoof Boar}`  
  haste on Flinthoof Boar -- by paying pay1[Stomping Ground#47:G] ; pay2[Somberwald Sage#43:G(creature-only)] ; pay3[Gruul Turf#23:R Stomping Ground#48:R] ; pay4[Rootbound Crag#42:R]; the engine ended board=[Gruul Turf#23(T), Stomping Ground#48(T), Somberwald Sage#43(T), Rootbound Crag#42(T), Herald's Horn#29, Stomping Ground#47(T)(new), Flinthoof Boar#14(new), Decimator of the Provinces#5(new), Somberwald Sage#44(new)] hand=[Forest, Wooded Foothills] float=- creature-float={G} life=13  
  board: board=[Gruul Turf#23, Stomping Ground#48, Somberwald Sage#43, Rootbound Crag#42, Herald's Horn#29, Ilharg, the Raze-Boar#34] hand=[Decimator of the Provinces, Forest, Stomping Ground, Wooded Foothills, Flinthoof Boar, Somberwald Sage] float=- life=15  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30028421 --game-index 28421`
- **boars** x4 -- T5 m1 `{land=Forest + cast:Decimator of the Provinces + cast:Flinthoof Boar}`  
  haste on Flinthoof Boar -- by paying pay1[Forest#17:G] ; pay2[Somberwald Sage#43:G(creature-only)] ; pay3[Gruul Turf#23:R Stomping Ground#48:R] ; pay4[Rootbound Crag#42:R]; the engine ended board=[Gruul Turf#23(T), Stomping Ground#48(T), Somberwald Sage#43(T), Rootbound Crag#42(T), Herald's Horn#29, Forest#17(T)(new), Flinthoof Boar#14(new), Decimator of the Provinces#5(new), Somberwald Sage#44(new)] hand=[Stomping Ground, Wooded Foothills] float=- creature-float={G} life=15  
  board: board=[Gruul Turf#23, Stomping Ground#48, Somberwald Sage#43, Rootbound Crag#42, Herald's Horn#29, Ilharg, the Raze-Boar#34] hand=[Decimator of the Provinces, Forest, Stomping Ground, Wooded Foothills, Flinthoof Boar, Somberwald Sage] float=- life=15  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30028421 --game-index 28421`
- **boars** x4 -- T5 m1 `{no land + cast:Decimator of the Provinces + cast:Herald's Horn + cast:Flinthoof Boar}`  
  haste on Flinthoof Boar -- by paying pay1[Gruul Turf#21:R Stomping Ground#47:R] ; pay2[Stomping Ground#48:G] ; pay3[Somberwald Sage#43:G(creature-only)] ; pay4[Ignoble Hierarch#30:R]; the engine ended board=[Gruul Turf#21(T), Stomping Ground#47(T), Somberwald Sage#43(T), Stomping Ground#48(T), Ignoble Hierarch#30(T), Herald's Horn#28(new), Flinthoof Boar#15(new), Decimator of the Provinces#5(new)] hand=[Herald of Ilharg, Herald of Ilharg] float=- creature-float={R} life=13  
  board: board=[Gruul Turf#21, Stomping Ground#47, Somberwald Sage#43, Stomping Ground#48, Ignoble Hierarch#30, Ilharg, the Raze-Boar#33] hand=[Decimator of the Provinces, Herald of Ilharg, Herald's Horn, Herald of Ilharg, Flinthoof Boar] float=- life=13  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30029526 --game-index 29526`
- **boars** x4 -- T5 m1 `{land=Gruul Turf + cast:Flinthoof Boar}`  
  haste on Flinthoof Boar -- by paying pay1[Gruul Turf#23:R] ; pay2[Gruul Turf#22:R Ignoble Hierarch#31:B Somberwald Sage#43:R(creature-only)] ; pay3[(float only)]; the engine ended board=[Ignoble Hierarch#31(T), Raggadragga, Goreguts Boss#39, Somberwald Sage#43(T), Gruul Turf#23(T), Flinthoof Boar#13(new), Ilharg, the Raze-Boar#35(new), Gruul Turf#21(T)(new)] hand=[End-Raze Forerunners, Stomping Ground, Gruul Turf] float={W} life=15  
  board: board=[Ignoble Hierarch#31, Gruul Turf#22, Raggadragga, Goreguts Boss#39, Somberwald Sage#43, Gruul Turf#23] hand=[End-Raze Forerunners, Ilharg, the Raze-Boar, Flinthoof Boar, Stomping Ground, Gruul Turf] float=- life=15  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30029662 --game-index 29662`
- **boars** x3 -- T6 m1 `{land=Forest + cast:Flinthoof Boar}`  
  haste on Flinthoof Boar; keeps Mountain untapped -- by paying pay1[Gruul Turf#22:R] ; pay2[Rootbound Crag#42:R Forest#20:G Somberwald Sage#46:W(creature-only) Somberwald Sage#45:G(creature-only)] ; pay3[Birds of Paradise#2:R]; the engine ended board=[Mountain#38(T), Rootbound Crag#42(T), Somberwald Sage#46, Birds of Paradise#2(T), Raggadragga, Goreguts Boss#40, Herald of Ilharg#26, Somberwald Sage#45(T), Gruul Turf#22(T), Forest#20(T)(new), Flinthoof Boar#14(new), End-Raze Forerunners#12(new)] hand=[] float={W}{W} life=20  
  board: board=[Mountain#38, Rootbound Crag#42, Somberwald Sage#46, Birds of Paradise#2, Raggadragga, Goreguts Boss#40, Herald of Ilharg#26, Somberwald Sage#45, Gruul Turf#22] hand=[End-Raze Forerunners, Forest, Flinthoof Boar] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30026011 --game-index 26011`
- **boars** x3 -- T6 m1 `{no land + cast:Flinthoof Boar}`  
  haste on Flinthoof Boar; keeps Mountain untapped -- by paying pay1[Gruul Turf#22:R] ; pay2[Rootbound Crag#42:R Forest#20:G Somberwald Sage#46:W(creature-only) Somberwald Sage#45:G(creature-only)] ; pay3[Birds of Paradise#2:R]; the engine ended board=[Mountain#38(T), Rootbound Crag#42(T), Somberwald Sage#46, Birds of Paradise#2(T), Raggadragga, Goreguts Boss#40, Herald of Ilharg#26, Somberwald Sage#45(T), Gruul Turf#22(T), Flinthoof Boar#14(new), Forest#20(T)(new), End-Raze Forerunners#12(new)] hand=[] float={W}{W} life=20  
  board: board=[Mountain#38, Rootbound Crag#42, Somberwald Sage#46, Birds of Paradise#2, Raggadragga, Goreguts Boss#40, Herald of Ilharg#26, Somberwald Sage#45, Gruul Turf#22] hand=[End-Raze Forerunners, Forest, Flinthoof Boar] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30026011 --game-index 26011`
- **boars** x2 -- T4 m1 `{land=Stomping Ground + cast:Herald's Horn + cast:Flinthoof Boar}`  
  haste on Flinthoof Boar -- by paying pay1[Gruul Turf#23:R Stomping Ground#48:R] ; pay2[Ignoble Hierarch#30:R Somberwald Sage#43:G(creature-only)] ; pay3[Stomping Ground#47:R keep-floating {R}] ; pay4[(float only)]; the engine ended board=[Ignoble Hierarch#30(T), Stomping Ground#47(T), Flinthoof Boar#13, Somberwald Sage#43(T), Gruul Turf#23(T), Stomping Ground#48(T)(new), Herald's Horn#28(new), Flinthoof Boar#15(new), Zhur-Taa Druid#58(new)] hand=[End-Raze Forerunners] float=- creature-float={R}{R} life=13  
  board: board=[Ignoble Hierarch#30, Stomping Ground#47, Flinthoof Boar#13, Somberwald Sage#43, Gruul Turf#23] hand=[Zhur-Taa Druid, Herald's Horn, Flinthoof Boar, Stomping Ground, End-Raze Forerunners] float=- life=15  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30025114 --game-index 25114`
- **boars** x2 -- T4 m1 `{no land + cast:Herald's Horn + cast:Flinthoof Boar}`  
  haste on Flinthoof Boar -- by paying pay1[Stomping Ground#47:R Gruul Turf#23:R] ; pay2[Ignoble Hierarch#30:R Somberwald Sage#43:G(creature-only)] ; pay3[Stomping Ground#48:R keep-floating {R}] ; pay4[(float only)]; the engine ended board=[Ignoble Hierarch#30(T), Stomping Ground#47(T), Flinthoof Boar#13, Somberwald Sage#43(T), Gruul Turf#23(T), Herald's Horn#28(new), Flinthoof Boar#15(new), Stomping Ground#48(T)(new), Zhur-Taa Druid#58(new)] hand=[End-Raze Forerunners] float=- creature-float={R}{R} life=13  
  board: board=[Ignoble Hierarch#30, Stomping Ground#47, Flinthoof Boar#13, Somberwald Sage#43, Gruul Turf#23] hand=[Zhur-Taa Druid, Herald's Horn, Flinthoof Boar, Stomping Ground, End-Raze Forerunners] float=- life=15  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30025114 --game-index 25114`
- **boars** x2 -- T4 m1 `{no land + cast:Flinthoof Boar}`  
  haste on Flinthoof Boar; keeps Stomping Ground untapped -- by paying pay1[Stomping Ground#47:R Somberwald Sage#43:G(creature-only)] ; pay2[Ignoble Hierarch#30:R keep-floating {R}] ; pay3[(float only)]; the engine ended board=[Stomping Ground#47(T), Ignoble Hierarch#30(T), Stomping Ground#48(T), Somberwald Sage#43(T), Flinthoof Boar#15, Raggadragga, Goreguts Boss#39, Flinthoof Boar#13(new), Zhur-Taa Druid#60(new)] hand=[End-Raze Forerunners, Somberwald Sage, Herald's Horn] float=- creature-float={G}{G} life=14  
  board: board=[Stomping Ground#47, Ignoble Hierarch#30, Stomping Ground#48, Somberwald Sage#43, Flinthoof Boar#15, Raggadragga, Goreguts Boss#39] hand=[End-Raze Forerunners, Somberwald Sage, Herald's Horn, Zhur-Taa Druid, Flinthoof Boar] float=- life=14  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Boars/Boars.cod' --profile 'decks/Boars/Boars.profile.json' --games 1 --seed 30025445 --game-index 25445`
- ... 32 more signatures in flags.jsonl

## ORACLE-GAP (5721 flags, 2843 signatures)

_the oracle could not reproduce the engine's own outcome -- the oracle is incomplete here._

- **goblins** x144 -- T3 m1 `{land=Three Tree City + cast:Goblin Matron + sacoutlet:Pashalik Mons}`  
  1 oracle outcomes, none covers the engine's -- nearest pay1[Mountain#37:R Mountain#40:R Three Tree City#59:R] ; pay2[(float only)]: 1/1 Goblin Token#1000 only in engine; 1/1 Goblin Token#1003 only in oracle; 1/1 Goblin Token#1004 only in oracle; graveyard size differs; opponent life engine 19 oracle 18; float engine - oracle {R}; engine ended board=[Mountain#37(T), Goblin Lackey#9, Mountain#40(T), Goblin Piledriver#15, Muxus, Goblin Grandee#45, Pashalik Mons#48, Siege-Gang Commander#52, 1/1 Goblin Token#1000, 1/1 Goblin Token#1001, 1/1 Goblin Token#1002, Three Tree City#59(T)(new), Goblin Matron#14(new)] hand=[Goblin Chieftain, Siege-Gang Commander, Krenko, Mob Boss] float=- life=20  
  board: board=[Mountain#37, Goblin Lackey#9, Mountain#40, Goblin Piledriver#15, Muxus, Goblin Grandee#45, Pashalik Mons#48, Siege-Gang Commander#52, 1/1 Goblin Token#1000, 1/1 Goblin Token#1001, 1/1 Goblin Token#1002] hand=[Goblin Chieftain, Goblin Matron, Siege-Gang Commander, Three Tree City] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30147567 --game-index 147567`
- **goblins** x108 -- T3 m1 `{land=Mountain + cast:Goblin Matron}`  
  26 oracle outcomes, none covers the engine's -- nearest pay1[Mountain#24:R Mountain#25:R Three Tree City#59:R] ; pay2[Muxus, Goblin Grandee#45:R(eat) Goblin Matron#13:R(eat)] ; pay3[Skirk Prospector#56:R(eat)]: Muxus, Goblin Grandee#45 only in engine; Skirk Prospector#56 only in engine; Goblin Lackey#9 only in oracle; Goblin Lackey#10 only in oracle; Goblin Chainwhirler#4 only in oracle; graveyard size differs; float engine - oracle -; engine ended board=[Mountain#24(T), Three Tree City#59(T), Muxus, Goblin Grandee#45, Skirk Prospector#56, Mountain#25(T)(new), Goblin Lackey#11(new)] hand=[Mountain] float=- life=20  
  board: board=[Mountain#24, Goblin Lackey#9, Three Tree City#59, Muxus, Goblin Grandee#45, Skirk Prospector#56, Goblin Lackey#10] hand=[Goblin Chainwhirler, Goblin Matron, Mountain, Mountain] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30145310 --game-index 145310`
- **anti_lifegain** x43 -- T2 m1 `{land=Grove of the Burnwillows + cast:Tainted Remedy}`  
  1 oracle outcomes, none covers the engine's -- nearest pay1[Overgrown Tomb#32:B Ignoble Hierarch#22:B Grove of the Burnwillows#18:R]: opponent life engine 20 oracle 21; float engine - oracle -; engine ended board=[Overgrown Tomb#32(T), Ignoble Hierarch#22(T), Grove of the Burnwillows#18(T)(new), Tainted Remedy#49(new)] hand=[Reverent Silence, Invigorate, Godless Shrine, Windswept Heath, Swords to Plowshares] float=- life=17  
  board: board=[Overgrown Tomb#32, Ignoble Hierarch#22] hand=[Reverent Silence, Invigorate, Grove of the Burnwillows, Tainted Remedy, Godless Shrine, Windswept Heath, Swords to Plowshares] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Anti-Lifegain/Anti-Lifegain.cod' --profile 'decks/Anti-Lifegain/Anti-Lifegain.profile.json' --games 1 --seed 30095225 --game-index 95225`
- **five_colour** x42 -- T4 m2 `{no land + cast:Garth One-Eye + cast:Unite the Coalition(x5)}`  
  48 oracle outcomes, none covers the engine's -- nearest pay1[Faeburrow Elder#16:W]: graveyard size differs; float engine - oracle -; engine ended board=[Godless Shrine#21, Deathrite Shaman#12, Stomping Ground#46, Faeburrow Elder#16(T), Breeding Pool#9(T), Maelstrom Archangel#27(T), Birds of Paradise#4(new), Garth One-Eye#20(new)] hand=[Faeburrow Elder] float=- life=12  
  board: board=[Godless Shrine#21, Deathrite Shaman#12, Stomping Ground#46, Faeburrow Elder#16, Breeding Pool#9(T), Maelstrom Archangel#27(T), Birds of Paradise#4(new)] hand=[Garth One-Eye, Unite the Coalition, Faeburrow Elder] float=- life=12  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Five Colour/Five Colour.cod' --profile 'decks/Five Colour/Five Colour.profile.json' --games 1 --seed 30024836 --game-index 24836`
- **anti_lifegain** x39 -- T2 m1 `{land=Grove of the Burnwillows + cast:Idyllic Tutor}`  
  1 oracle outcomes, none covers the engine's -- nearest pay1[Temple Garden#53:W Ignoble Hierarch#22:B Grove of the Burnwillows#19:R]: opponent life engine 20 oracle 21; float engine - oracle -; engine ended board=[Temple Garden#53(T), Ignoble Hierarch#22(T), Grove of the Burnwillows#19(T)(new)] hand=[Skyshroud Cutter, Aria of Flame, Tainted Remedy, Aria of Flame, Blood Crypt, Aria of Flame] float=- life=17  
  board: board=[Temple Garden#53, Ignoble Hierarch#22] hand=[Skyshroud Cutter, Idyllic Tutor, Aria of Flame, Tainted Remedy, Aria of Flame, Blood Crypt, Grove of the Burnwillows] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Anti-Lifegain/Anti-Lifegain.cod' --profile 'decks/Anti-Lifegain/Anti-Lifegain.profile.json' --games 1 --seed 30095347 --game-index 95347`
- **anti_lifegain** x38 -- T2 m1 `{land=Grove of the Burnwillows + cast:Tainted Remedy}`  
  1 oracle outcomes, none covers the engine's -- nearest pay1[Overgrown Tomb#32:B Birds of Paradise#8:W Grove of the Burnwillows#18:R]: opponent life engine 20 oracle 21; float engine - oracle -; engine ended board=[Overgrown Tomb#32(T), Birds of Paradise#8(T), Grove of the Burnwillows#18(T)(new), Tainted Remedy#52(new)] hand=[Idyllic Tutor] float=- life=17  
  board: board=[Overgrown Tomb#32, Birds of Paradise#8] hand=[Tainted Remedy, Grove of the Burnwillows, Idyllic Tutor] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Anti-Lifegain/Anti-Lifegain.cod' --profile 'decks/Anti-Lifegain/Anti-Lifegain.profile.json' --games 1 --seed 30095130 --game-index 95130`
- **anti_lifegain** x33 -- T2 m1 `{land=Grove of the Burnwillows + cast:Tainted Remedy}`  
  1 oracle outcomes, none covers the engine's -- nearest pay1[Temple Garden#53:G Ignoble Hierarch#25:B Grove of the Burnwillows#19:R]: opponent life engine 20 oracle 21; float engine - oracle -; engine ended board=[Temple Garden#53(T), Ignoble Hierarch#25(T), Grove of the Burnwillows#19(T)(new), Tainted Remedy#52(new)] hand=[Invigorate, Aria of Flame, Swords to Plowshares, Birds of Paradise] float=- life=18  
  board: board=[Temple Garden#53, Ignoble Hierarch#25] hand=[Tainted Remedy, Invigorate, Grove of the Burnwillows, Aria of Flame, Swords to Plowshares, Birds of Paradise] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Anti-Lifegain/Anti-Lifegain.cod' --profile 'decks/Anti-Lifegain/Anti-Lifegain.profile.json' --games 1 --seed 30095201 --game-index 95201`
- **anti_lifegain** x29 -- T2 m1 `{land=Grove of the Burnwillows + cast:Idyllic Tutor}`  
  1 oracle outcomes, none covers the engine's -- nearest pay1[Overgrown Tomb#32:B Birds of Paradise#8:W Grove of the Burnwillows#18:R]: opponent life engine 20 oracle 21; float engine - oracle -; engine ended board=[Overgrown Tomb#32(T), Birds of Paradise#8(T), Grove of the Burnwillows#18(T)(new)] hand=[Tainted Remedy, Aria of Flame] float=- life=17  
  board: board=[Overgrown Tomb#32, Birds of Paradise#8] hand=[Tainted Remedy, Grove of the Burnwillows, Idyllic Tutor] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Anti-Lifegain/Anti-Lifegain.cod' --profile 'decks/Anti-Lifegain/Anti-Lifegain.profile.json' --games 1 --seed 30095130 --game-index 95130`
- **goblins** x28 -- T3 m1 `{land=Three Tree City + cast:Siege-Gang Commander + cast:Aether Vial}`  
  9 oracle outcomes, none covers the engine's -- nearest pay1[Mountain#32:R Mountain#41:R Three Tree City#59:R] ; pay2[Skirk Prospector#56:R(eat)]: Skirk Prospector#56 only in engine; Goblin Lackey#12 only in oracle; Goblin Lackey#11 only in oracle; Muxus, Goblin Grandee#46 only in oracle; graveyard size differs; float engine - oracle -; engine ended board=[Mountain#32(T), Mountain#41(T), Skirk Prospector#56, Goblin Piledriver#17, Three Tree City#59(T)(new), Siege-Gang Commander#55(new), 1/1 Goblin Token#1000(new), 1/1 Goblin Token#1001(new), 1/1 Goblin Token#1002(new), Aether Vial#1(new)] hand=[] float=- life=20  
  board: board=[Mountain#32, Goblin Lackey#12, Mountain#41, Goblin Lackey#11, Skirk Prospector#56, Muxus, Goblin Grandee#46, Goblin Piledriver#17] hand=[Three Tree City, Siege-Gang Commander, Aether Vial] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30146671 --game-index 146671`
- **goblins** x28 -- T3 m2 `{no land + cast:Pashalik Mons + sacoutlet:Siege-Gang Commander}`  
  1 oracle outcomes, none covers the engine's -- nearest pay1[Mountain#28:R Mountain#41:R Three Tree City#59:R] ; pay2[(float only)]: 1/1 Goblin Token#1000 only in engine; graveyard size differs; opponent life engine 2 oracle -1; float engine - oracle {R}{R}{R}{R}{R}; engine ended board=[Mountain#28(T), Goblin Lackey#10(T), Mountain#41(T), Goblin Piledriver#15(T), Siege-Gang Commander#53(T), 1/1 Goblin Token#1000(T), 1/1 Goblin Token#1001(T), 1/1 Goblin Token#1002(T), Three Tree City#59(T)(new), Siege-Gang Commander#54(new), 1/1 Goblin Token#1003(new), 1/1 Goblin Token#1004(new), 1/1 Goblin Token#1005(new), Pashalik Mons#48(new)] hand=[Mogg War Marshal] float=- life=20  
  board: board=[Mountain#28, Goblin Lackey#10(T), Mountain#41, Goblin Piledriver#15(T), Siege-Gang Commander#53(T), 1/1 Goblin Token#1000(T), 1/1 Goblin Token#1001(T), 1/1 Goblin Token#1002(T), Three Tree City#59(new), Siege-Gang Commander#54(new), 1/1 Goblin Token#1003(new), 1/1 Goblin Token#1004(new), 1/1 Goblin Token#1005(new)] hand=[Pashalik Mons, Mogg War Marshal] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30149225 --game-index 149225`
- **anti_lifegain** x23 -- T2 m1 `{land=Grove of the Burnwillows + cast:Idyllic Tutor}`  
  1 oracle outcomes, none covers the engine's -- nearest pay1[Temple Garden#53:G Birds of Paradise#6:W Grove of the Burnwillows#18:R]: opponent life engine 20 oracle 21; float engine - oracle -; engine ended board=[Temple Garden#53(T), Birds of Paradise#6(T), Grove of the Burnwillows#18(T)(new)] hand=[Blood Crypt, Aria of Flame, Swords to Plowshares, Tainted Remedy] float=- life=17  
  board: board=[Temple Garden#53, Birds of Paradise#6] hand=[Blood Crypt, Idyllic Tutor, Aria of Flame, Grove of the Burnwillows, Swords to Plowshares] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Anti-Lifegain/Anti-Lifegain.cod' --profile 'decks/Anti-Lifegain/Anti-Lifegain.profile.json' --games 1 --seed 30095028 --game-index 95028`
- **anti_lifegain** x23 -- T2 m1 `{land=Windswept Heath + cast:Tainted Remedy}`  
  1 oracle outcomes, none covers the engine's -- nearest pay1[Grove of the Burnwillows#18:R Ignoble Hierarch#22:B Temple Garden#53:G]: opponent life engine 21 oracle 22; float engine - oracle -; engine ended board=[Grove of the Burnwillows#18(T), Ignoble Hierarch#22(T), Temple Garden#53(T)(new), Tainted Remedy#49(new)] hand=[Grove of the Burnwillows, Bloodstained Mire, Wooded Foothills, Birds of Paradise, Plague Drone] float=- life=17  
  board: board=[Grove of the Burnwillows#18, Ignoble Hierarch#22] hand=[Grove of the Burnwillows, Windswept Heath, Tainted Remedy, Bloodstained Mire, Wooded Foothills, Birds of Paradise, Plague Drone] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Anti-Lifegain/Anti-Lifegain.cod' --profile 'decks/Anti-Lifegain/Anti-Lifegain.profile.json' --games 1 --seed 30095269 --game-index 95269`
- ... 2831 more signatures in flags.jsonl

## UNMODELED (346 flags, 108 signatures)

_the oracle cannot drive something this plan needs, so it gives no verdict._

- **five_colour** x24 -- T5 m1 `{no land + cast:Jared Carthalion}`  
  the engine reached a board the oracle cannot (payment enumeration capped)  
  board: board=[Overgrown Tomb#40, Deathrite Shaman#14, Breeding Pool#9, Faeburrow Elder#17, Steam Vents#45, Birds of Paradise#2, Birds of Paradise#4, Faeburrow Elder#16, Bloom Tender#8, Jetmir's Garden#25] hand=[Jared Carthalion] float=- life=11  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Five Colour/Five Colour.cod' --profile 'decks/Five Colour/Five Colour.profile.json' --games 1 --seed 30023251 --game-index 23251`
- **five_colour** x18 -- T5 m1 `{no land + cast:Jared Carthalion}`  
  a mana choice the oracle does not drive: Deathrite Shaman  
  board: board=[Overgrown Tomb#40, Deathrite Shaman#15, Jetmir's Garden#25, Bloom Tender#7, Stomping Ground#46, Breeding Pool#9] hand=[Lightning Greaves, Nicol Bolas, Planeswalker, Jared Carthalion, Progenitus] float=- life=11  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Five Colour/Five Colour.cod' --profile 'decks/Five Colour/Five Colour.profile.json' --games 1 --seed 30022849 --game-index 22849`
- **five_colour** x16 -- T4 m2 `{no land + cast:Unite the Coalition(x5) + cast:Nicol Bolas, Planeswalker}`  
  a mana choice the oracle does not drive: Deathrite Shaman  
  board: board=[Overgrown Tomb#40, Birds of Paradise#2, Godless Shrine#21, Faeburrow Elder#16, Breeding Pool#9, Maelstrom Archangel#29(T), Deathrite Shaman#12, Blood Crypt#6(new)] hand=[Nicol Bolas, Planeswalker, Unite the Coalition, Stomping Ground] float=- life=10  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Five Colour/Five Colour.cod' --profile 'decks/Five Colour/Five Colour.profile.json' --games 1 --seed 30022167 --game-index 22167`
- **five_colour** x16 -- T4 m2 `{no land + cast:Nicol Bolas, Planeswalker + cast:Unite the Coalition(x5)}`  
  a mana choice the oracle does not drive: Deathrite Shaman  
  board: board=[Overgrown Tomb#40, Birds of Paradise#2, Godless Shrine#21, Faeburrow Elder#16, Breeding Pool#9, Maelstrom Archangel#29(T), Deathrite Shaman#12, Blood Crypt#6(new)] hand=[Nicol Bolas, Planeswalker, Unite the Coalition, Stomping Ground] float=- life=10  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Five Colour/Five Colour.cod' --profile 'decks/Five Colour/Five Colour.profile.json' --games 1 --seed 30022167 --game-index 22167`
- **five_colour** x14 -- T5 m1 `{no land + cast:Oko, Thief of Crowns}`  
  the engine reached a board the oracle cannot (payment enumeration capped)  
  board: board=[Breeding Pool#9, Deathrite Shaman#12, Overgrown Tomb#40, Faeburrow Elder#18, Blood Crypt#6, Maelstrom Archangel#28, Birds of Paradise#4, Deathrite Shaman#15, Bloom Tender#7, Faeburrow Elder#16] hand=[Oko, Thief of Crowns] float=- life=11  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Five Colour/Five Colour.cod' --profile 'decks/Five Colour/Five Colour.profile.json' --games 1 --seed 30026075 --game-index 26075`
- **five_colour** x14 -- T5 m2 `{no land + cast:Maelstrom Archangel + cast:Nicol Bolas, Planeswalker}`  
  the engine reached a board the oracle cannot (payment enumeration capped)  
  board: board=[Stomping Ground#46, Birds of Paradise#2, Zagoth Triome#60, Deathrite Shaman#12, Godless Shrine#21, Maelstrom Archangel#27(T), Ancient Cornucopia#1, Two-Headed Hellkite#47(T), Bloom Tender#8, Steam Vents#45(new)] hand=[Maelstrom Archangel, Nicol Bolas, Planeswalker, Mana Cannons, Windswept Heath] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Five Colour/Five Colour.cod' --profile 'decks/Five Colour/Five Colour.profile.json' --games 1 --seed 30026561 --game-index 26561`
- **five_colour** x14 -- T5 m1 `{land=Windswept Heath + cast:Cosmic Spider-Man + cast:Jared Carthalion + cast:Jared Carthalion}`  
  the engine reached a board the oracle cannot (floating pool too large to enumerate set-asides)  
  board: board=[Godless Shrine#21, Deathrite Shaman#13, Stomping Ground#46, Bloom Tender#7, Faeburrow Elder#19, Faeburrow Elder#16, Faeburrow Elder#17] hand=[Cosmic Spider-Man, Jared Carthalion, Jared Carthalion, Windswept Heath] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Five Colour/Five Colour.cod' --profile 'decks/Five Colour/Five Colour.profile.json' --games 1 --seed 30026753 --game-index 26753`
- **five_colour** x10 -- T4 m2 `{no land + cast:Unite the Coalition(x2)}`  
  a mana choice the oracle does not drive: Deathrite Shaman  
  board: board=[Blood Crypt#6, Deathrite Shaman#15, Breeding Pool#9, Bloom Tender#8, Jetmir's Garden#25, Faeburrow Elder#16, Godless Shrine#21(new)] hand=[Zagoth Triome, Unite the Coalition] float=- life=11  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Five Colour/Five Colour.cod' --profile 'decks/Five Colour/Five Colour.profile.json' --games 1 --seed 30022146 --game-index 22146`
- **five_colour** x8 -- T5 m1 `{land=Mountain + cast:Jared Carthalion + garth:Garth One-Eye}`  
  the engine reached a board the oracle cannot (payment enumeration capped)  
  board: board=[Overgrown Tomb#40, Deathrite Shaman#14, Jetmir's Garden#25, Bloom Tender#7, Steam Vents#45, Two-Headed Hellkite#49, Blood Crypt#6, Garth One-Eye#20, Deathrite Shaman#15, Birds of Paradise#2, Birds of Paradise#3] hand=[Zagoth Triome, Jared Carthalion, Mountain] float=- life=10  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Five Colour/Five Colour.cod' --profile 'decks/Five Colour/Five Colour.profile.json' --games 1 --seed 30023853 --game-index 23853`
- **five_colour** x8 -- T5 m1 `{no land + cast:Jared Carthalion + cast:Faeburrow Elder + equip:Lightning Greaves}`  
  a mana choice the oracle does not drive: Deathrite Shaman  
  board: board=[Blood Crypt#6, Deathrite Shaman#12, Zagoth Triome#60, Lightning Greaves#26, Jetmir's Garden#25, Breeding Pool#9, Maelstrom Archangel#27] hand=[Jared Carthalion, Maelstrom Archangel, Faeburrow Elder] float=- life=13  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Five Colour/Five Colour.cod' --profile 'decks/Five Colour/Five Colour.profile.json' --games 1 --seed 30026052 --game-index 26052`
- **five_colour** x7 -- T5 m1 `{land=Misty Rainforest + garth:Garth One-Eye}`  
  the engine reached a board the oracle cannot (payment enumeration capped)  
  board: board=[Overgrown Tomb#40, Birds of Paradise#2, Steam Vents#45, Bloom Tender#7, Deathrite Shaman#15, Jetmir's Garden#25, Garth One-Eye#20, Zagoth Triome#60, Shivan Dragon#1000, Deathrite Shaman#12, Faeburrow Elder#16] hand=[Misty Rainforest] float=- life=14  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Five Colour/Five Colour.cod' --profile 'decks/Five Colour/Five Colour.profile.json' --games 1 --seed 30024700 --game-index 24700`
- **five_colour** x7 -- T5 m1 `{land=Blood Crypt + cast:Unite the Coalition(x5) + garth:Garth One-Eye}`  
  the engine reached a board the oracle cannot (payment enumeration capped)  
  board: board=[Overgrown Tomb#40, Birds of Paradise#2, Jetmir's Garden#25, Deathrite Shaman#12, Birds of Paradise#3, Breeding Pool#9, Two-Headed Hellkite#47, Zagoth Triome#60, Garth One-Eye#20] hand=[Nicol Bolas, Planeswalker, Island, Blood Crypt, Maelstrom Archangel, Ancient Cornucopia, Unite the Coalition] float=- life=12  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Five Colour/Five Colour.cod' --profile 'decks/Five Colour/Five Colour.profile.json' --games 1 --seed 30025536 --game-index 25536`
- ... 96 more signatures in flags.jsonl

## CAPPED (701 flags, 163 signatures)

_the payment search hit MTG_MANA_ORACLE_NODES and then the _RETRY escalation (400000); the complete side is partial._

- **goblins** x38 -- T3 m2 `{no land + cast:Goblin Matron}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Cavern of Souls#3(T), Goblin Lackey#9(T), Three Tree City#59, Goblin Piledriver#17(T), Siege-Gang Commander#52(T), 1/1 Goblin Token#1000(T), 1/1 Goblin Token#1001(T), 1/1 Goblin Token#1002(T), Skirk Prospector#56(new), Siege-Gang Commander#54(new), 1/1 Goblin Token#1003(new), 1/1 Goblin Token#1004(new), 1/1 Goblin Token#1005(new)] hand=[Goblin Matron] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30146799 --game-index 146799`
- **goblins** x26 -- T3 m1 `{land=Mountain + cast:Siege-Gang Commander + cast:Muxus, Goblin Grandee + cast:Goblin Chieftain + vial:Skirk Prospector}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Mountain#24, Goblin Lackey#9, Mountain#25, Aether Vial#1, Muxus, Goblin Grandee#45, Goblin Matron#13, Goblin Lackey#10, Siege-Gang Commander#53, 1/1 Goblin Token#1000, 1/1 Goblin Token#1001, 1/1 Goblin Token#1002] hand=[Siege-Gang Commander, Muxus, Goblin Grandee, Mountain, Goblin Chieftain, Skirk Prospector] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30148068 --game-index 148068`
- **goblins** x24 -- T2 m2 `{no land + cast:Goblin Piledriver + cast:Goblin Piledriver + cast:Goblin Matron + sacoutlet:Siege-Gang Commander}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Mountain#40(T), Goblin Lackey#10(T), Mountain#33(new), Skirk Prospector#56(new), Muxus, Goblin Grandee#46(new), Siege-Gang Commander#55(new), 1/1 Goblin Token#1000(new), 1/1 Goblin Token#1001(new), 1/1 Goblin Token#1002(new), Twinshot Sniper#60(new), Goblin Chieftain#5(new), Siege-Gang Commander#54(new), 1/1 Goblin Token#1003(new), 1/1 Goblin Token#1004(new), 1/1 Goblin Token#1005(new)] han  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30147693 --game-index 147693`
- **goblins** x24 -- T2 m2 `{no land + cast:Goblin Chieftain + cast:Goblin Chainwhirler + cast:Goblin Matron}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Mountain#24, Goblin Lackey#9(T), Three Tree City#59(new), Muxus, Goblin Grandee#45(new), Stingscourger#58(new), Siege-Gang Commander#52(new), 1/1 Goblin Token#1000(new), 1/1 Goblin Token#1001(new), 1/1 Goblin Token#1002(new), Skirk Prospector#56(new), Goblin Piledriver#15(new)] hand=[Goblin Chieftain, Goblin Chainwhirler, Goblin Matron, Mountain] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30145638 --game-index 145638`
- **goblins** x22 -- T2 m2 `{no land + cast:Goblin Piledriver + cast:Goblin Matron + sacoutlet:Siege-Gang Commander}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Mountain#40(T), Goblin Lackey#10(T), Mountain#33(new), Skirk Prospector#56(new), Muxus, Goblin Grandee#46(new), Siege-Gang Commander#55(new), 1/1 Goblin Token#1000(new), 1/1 Goblin Token#1001(new), 1/1 Goblin Token#1002(new), Twinshot Sniper#60(new), Goblin Chieftain#5(new), Siege-Gang Commander#54(new), 1/1 Goblin Token#1003(new), 1/1 Goblin Token#1004(new), 1/1 Goblin Token#1005(new)] han  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30147693 --game-index 147693`
- **goblins** x21 -- T2 m2 `{no land + cast:Goblin Chainwhirler + cast:Goblin Matron}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Mountain#24, Goblin Lackey#9(T), Three Tree City#59(new), Muxus, Goblin Grandee#45(new), Stingscourger#58(new), Siege-Gang Commander#52(new), 1/1 Goblin Token#1000(new), 1/1 Goblin Token#1001(new), 1/1 Goblin Token#1002(new), Skirk Prospector#56(new), Goblin Piledriver#15(new)] hand=[Goblin Chieftain, Goblin Chainwhirler, Goblin Matron, Mountain] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30145638 --game-index 145638`
- **goblins** x21 -- T2 m2 `{no land + cast:Goblin Chieftain + cast:Goblin Matron}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Mountain#24, Goblin Lackey#9(T), Three Tree City#59(new), Muxus, Goblin Grandee#45(new), Stingscourger#58(new), Siege-Gang Commander#52(new), 1/1 Goblin Token#1000(new), 1/1 Goblin Token#1001(new), 1/1 Goblin Token#1002(new), Skirk Prospector#56(new), Goblin Piledriver#15(new)] hand=[Goblin Chieftain, Goblin Chainwhirler, Goblin Matron, Mountain] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30145638 --game-index 145638`
- **goblins** x20 -- T2 m2 `{no land + cast:Goblin Matron + sacoutlet:Siege-Gang Commander}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Mountain#40(T), Goblin Lackey#10(T), Mountain#33(new), Skirk Prospector#56(new), Muxus, Goblin Grandee#46(new), Siege-Gang Commander#55(new), 1/1 Goblin Token#1000(new), 1/1 Goblin Token#1001(new), 1/1 Goblin Token#1002(new), Twinshot Sniper#60(new), Goblin Chieftain#5(new), Siege-Gang Commander#54(new), 1/1 Goblin Token#1003(new), 1/1 Goblin Token#1004(new), 1/1 Goblin Token#1005(new)] han  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30147693 --game-index 147693`
- **goblins** x16 -- T2 m2 `{no land + cast:Goblin Chieftain + cast:Goblin Chainwhirler + cast:Goblin Matron + sacoutlet:Siege-Gang Commander}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Mountain#24, Goblin Lackey#9(T), Three Tree City#59(new), Muxus, Goblin Grandee#45(new), Stingscourger#58(new), Siege-Gang Commander#52(new), 1/1 Goblin Token#1000(new), 1/1 Goblin Token#1001(new), 1/1 Goblin Token#1002(new), Skirk Prospector#56(new), Goblin Piledriver#15(new)] hand=[Goblin Chieftain, Goblin Chainwhirler, Goblin Matron, Mountain] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30145638 --game-index 145638`
- **goblins** x14 -- T3 m2 `{no land + cast:Siege-Gang Commander + cast:Goblin Chieftain + tapfortokens:Krenko, Mob Boss + sacoutlet:Siege-Gang Commander}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Mountain#40(T), Goblin Lackey#10(T), Mountain#43, Goblin Warchief#19(T), Goblin Matron#13(T), Goblin Lackey#12(T)(new), Muxus, Goblin Grandee#47(new), Skirk Prospector#56(new), Goblin Matron#14(new), Krenko, Mob Boss#20(new), Siege-Gang Commander#54(new), 1/1 Goblin Token#1000(new), 1/1 Goblin Token#1001(new), 1/1 Goblin Token#1002(new)] hand=[Siege-Gang Commander, Goblin Chieftain] float=-  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30146144 --game-index 146144`
- **goblins** x14 -- T3 m2 `{no land + cast:Siege-Gang Commander + tapfortokens:Krenko, Mob Boss + sacoutlet:Siege-Gang Commander}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Mountain#40(T), Goblin Lackey#10(T), Mountain#43, Goblin Warchief#19(T), Goblin Matron#13(T), Goblin Lackey#12(T)(new), Muxus, Goblin Grandee#47(new), Skirk Prospector#56(new), Goblin Matron#14(new), Krenko, Mob Boss#20(new), Siege-Gang Commander#54(new), 1/1 Goblin Token#1000(new), 1/1 Goblin Token#1001(new), 1/1 Goblin Token#1002(new)] hand=[Siege-Gang Commander, Goblin Chieftain] float=-  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30146144 --game-index 146144`
- **goblins** x14 -- T3 m2 `{no land + cast:Siege-Gang Commander + cast:Goblin Chieftain + sacoutlet:Siege-Gang Commander}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Mountain#40(T), Goblin Lackey#10(T), Mountain#43, Goblin Warchief#19(T), Goblin Matron#13(T), Goblin Lackey#12(T)(new), Muxus, Goblin Grandee#47(new), Skirk Prospector#56(new), Goblin Matron#14(new), Krenko, Mob Boss#20(new), Siege-Gang Commander#54(new), 1/1 Goblin Token#1000(new), 1/1 Goblin Token#1001(new), 1/1 Goblin Token#1002(new)] hand=[Siege-Gang Commander, Goblin Chieftain] float=-  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30146144 --game-index 146144`
- ... 151 more signatures in flags.jsonl

## CAPPED-DECISION (9054 flags, 3059 signatures)

_the decision spent its priced work budget (MTG_MANA_ORACLE_DECISION_S, default 1300 priced s) before this plan's audit finished, so it has no verdict._

- **goblins** x106 -- T3 m1 `{no land + cast:Muxus, Goblin Grandee + cast:Goblin Chieftain + vial:Skirk Prospector}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Mountain#24, Goblin Lackey#9, Mountain#25, Aether Vial#1, Muxus, Goblin Grandee#45, Goblin Matron#13, Goblin Lackey#10, Siege-Gang Commander#53, 1/1 Goblin Token#1000, 1/1 Goblin Token#1001, 1/1 Goblin Token#1002] hand=[Siege-Gang Commander, Muxus, Goblin Grandee, Mountain, Goblin Chieftain, Skirk Prospector] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30148068 --game-index 148068`
- **goblins** x106 -- T3 m1 `{land=Mountain + cast:Siege-Gang Commander + cast:Muxus, Goblin Grandee + cast:Skirk Prospector}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Mountain#24, Goblin Lackey#9, Mountain#25, Aether Vial#1, Muxus, Goblin Grandee#45, Goblin Matron#13, Goblin Lackey#10, Siege-Gang Commander#53, 1/1 Goblin Token#1000, 1/1 Goblin Token#1001, 1/1 Goblin Token#1002] hand=[Siege-Gang Commander, Muxus, Goblin Grandee, Mountain, Goblin Chieftain, Skirk Prospector] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30148068 --game-index 148068`
- **goblins** x106 -- T3 m1 `{land=Mountain + cast:Siege-Gang Commander + cast:Muxus, Goblin Grandee + vial:Skirk Prospector}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Mountain#24, Goblin Lackey#9, Mountain#25, Aether Vial#1, Muxus, Goblin Grandee#45, Goblin Matron#13, Goblin Lackey#10, Siege-Gang Commander#53, 1/1 Goblin Token#1000, 1/1 Goblin Token#1001, 1/1 Goblin Token#1002] hand=[Siege-Gang Commander, Muxus, Goblin Grandee, Mountain, Goblin Chieftain, Skirk Prospector] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30148068 --game-index 148068`
- **goblins** x106 -- T3 m1 `{no land + cast:Siege-Gang Commander + cast:Muxus, Goblin Grandee + cast:Skirk Prospector}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Mountain#24, Goblin Lackey#9, Mountain#25, Aether Vial#1, Muxus, Goblin Grandee#45, Goblin Matron#13, Goblin Lackey#10, Siege-Gang Commander#53, 1/1 Goblin Token#1000, 1/1 Goblin Token#1001, 1/1 Goblin Token#1002] hand=[Siege-Gang Commander, Muxus, Goblin Grandee, Mountain, Goblin Chieftain, Skirk Prospector] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30148068 --game-index 148068`
- **goblins** x106 -- T3 m1 `{no land + cast:Siege-Gang Commander + cast:Muxus, Goblin Grandee + vial:Skirk Prospector}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Mountain#24, Goblin Lackey#9, Mountain#25, Aether Vial#1, Muxus, Goblin Grandee#45, Goblin Matron#13, Goblin Lackey#10, Siege-Gang Commander#53, 1/1 Goblin Token#1000, 1/1 Goblin Token#1001, 1/1 Goblin Token#1002] hand=[Siege-Gang Commander, Muxus, Goblin Grandee, Mountain, Goblin Chieftain, Skirk Prospector] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30148068 --game-index 148068`
- **goblins** x106 -- T3 m1 `{land=Mountain + cast:Muxus, Goblin Grandee + cast:Skirk Prospector}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Mountain#24, Goblin Lackey#9, Mountain#25, Aether Vial#1, Muxus, Goblin Grandee#45, Goblin Matron#13, Goblin Lackey#10, Siege-Gang Commander#53, 1/1 Goblin Token#1000, 1/1 Goblin Token#1001, 1/1 Goblin Token#1002] hand=[Siege-Gang Commander, Muxus, Goblin Grandee, Mountain, Goblin Chieftain, Skirk Prospector] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30148068 --game-index 148068`
- **goblins** x106 -- T3 m1 `{land=Mountain + cast:Muxus, Goblin Grandee + vial:Skirk Prospector}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Mountain#24, Goblin Lackey#9, Mountain#25, Aether Vial#1, Muxus, Goblin Grandee#45, Goblin Matron#13, Goblin Lackey#10, Siege-Gang Commander#53, 1/1 Goblin Token#1000, 1/1 Goblin Token#1001, 1/1 Goblin Token#1002] hand=[Siege-Gang Commander, Muxus, Goblin Grandee, Mountain, Goblin Chieftain, Skirk Prospector] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30148068 --game-index 148068`
- **goblins** x106 -- T3 m1 `{no land + cast:Muxus, Goblin Grandee + cast:Skirk Prospector}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Mountain#24, Goblin Lackey#9, Mountain#25, Aether Vial#1, Muxus, Goblin Grandee#45, Goblin Matron#13, Goblin Lackey#10, Siege-Gang Commander#53, 1/1 Goblin Token#1000, 1/1 Goblin Token#1001, 1/1 Goblin Token#1002] hand=[Siege-Gang Commander, Muxus, Goblin Grandee, Mountain, Goblin Chieftain, Skirk Prospector] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30148068 --game-index 148068`
- **goblins** x106 -- T3 m1 `{no land + cast:Muxus, Goblin Grandee + vial:Skirk Prospector}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Mountain#24, Goblin Lackey#9, Mountain#25, Aether Vial#1, Muxus, Goblin Grandee#45, Goblin Matron#13, Goblin Lackey#10, Siege-Gang Commander#53, 1/1 Goblin Token#1000, 1/1 Goblin Token#1001, 1/1 Goblin Token#1002] hand=[Siege-Gang Commander, Muxus, Goblin Grandee, Mountain, Goblin Chieftain, Skirk Prospector] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30148068 --game-index 148068`
- **five_colour** x98 -- T5 m1 `{no land + cast:Jared Carthalion + cast:Birds of Paradise + garth:Garth One-Eye}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Breeding Pool#9, Birds of Paradise#4, Blood Crypt#6, Birds of Paradise#5, Bloom Tender#7, Maelstrom Archangel#28, Garth One-Eye#20, Faeburrow Elder#19, Faeburrow Elder#16] hand=[Jared Carthalion, Birds of Paradise] float=- life=14  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Five Colour/Five Colour.cod' --profile 'decks/Five Colour/Five Colour.profile.json' --games 1 --seed 30024751 --game-index 24751`
- **goblins** x72 -- T3 m1 `{no land + cast:Muxus, Goblin Grandee + cast:Goblin Chieftain + cast:Skirk Prospector}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Mountain#24, Goblin Lackey#9, Mountain#25, Aether Vial#1, Muxus, Goblin Grandee#45, Goblin Matron#13, Goblin Lackey#10, Siege-Gang Commander#53, 1/1 Goblin Token#1000, 1/1 Goblin Token#1001, 1/1 Goblin Token#1002] hand=[Siege-Gang Commander, Muxus, Goblin Grandee, Mountain, Goblin Chieftain, Skirk Prospector] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30148068 --game-index 148068`
- **goblins** x66 -- T3 m1 `{land=Mountain + cast:Muxus, Goblin Grandee + cast:Goblin Chieftain + cast:Skirk Prospector}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Mountain#24, Goblin Lackey#9, Mountain#25, Aether Vial#1, Muxus, Goblin Grandee#45, Goblin Matron#13, Goblin Lackey#10, Siege-Gang Commander#53, 1/1 Goblin Token#1000, 1/1 Goblin Token#1001, 1/1 Goblin Token#1002] hand=[Siege-Gang Commander, Muxus, Goblin Grandee, Mountain, Goblin Chieftain, Skirk Prospector] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Goblins/Goblins.cod' --profile 'decks/Goblins/Goblins.profile.json' --games 1 --seed 30148068 --game-index 148068`
- ... 3047 more signatures in flags.jsonl

