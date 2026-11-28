# Mana-clean gate `claude-queue-20261128b`

Mana-clean gate run: 22 decks, games (seed 30000000 + game index) auras 318000-322999, breaching_dragonstorm 230000-234999, burn 225000-229999, colossus_hammer 295000-299999, critter_lifegain 420000-424999, fluctuator 225000-229999, giants 289000-293999, kithkin 245000-249999, knights 320000-324999, lifegain_heliod_combo 420000-424999, martyr_lifegain 20000-24999, merfolk 130000-134999, minotaur 297000-301999, modern_rw_burn 235000-239999, pirates 114000-118999, prevent_damage 139000-143999, red_elementals 20000-24999, slivers 230000-234999, soldiers 206000-210999, spirits 55000-59999, vampires 240000-244999, white_knights 320000-324999; src `a45c79657903`, binary `build/PGO/mtg`, `MTG_MANA_ORACLE=2`. ISSUE classes: ENUM-GAP, APPLY-DROP, APPLY-DROP-ORDER, DOMINATED-CREATURE, DOMINATED-ONESHOT, DOMINATED-HASTE, DOMINATED-OTHER, ORACLE-GAP, UNMODELED, CAPPED, CAPPED-DECISION (disclosed, not failed: DOMINATED-LIFE). The sections below the verdict table read only the first 5000 whole flag lines per deck and class; the table's counts are exact.

## Verdict per deck

| deck | games | verdict | issues | DOMINATED-LIFE | ORACLE-GAP | PHANTOM | CONTINUATION-DIFFERS | DROP-COVERED | DOMINATED-LAND |
|---|---|---|---|---|---|---|---|---|---|
| auras | 5000 | clean | 0 | 8208 | 0 | 0 | 0 | 0 | 0 |
| breaching_dragonstorm | 5000 | issues | 7 | 0 | 7 | 49 | 77 | 0 | 431 |
| burn | 5000 | clean | 0 | 0 | 0 | 138 | 0 | 754 | 0 |
| colossus_hammer | 5000 | clean | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| critter_lifegain | 5000 | clean | 0 | 0 | 0 | 0 | 0 | 0 | 466 |
| fluctuator | 5000 | clean | 0 | 0 | 0 | 7209 | 9 | 767 | 70 |
| giants | 5000 | clean | 0 | 0 | 0 | 1053 | 0 | 0 | 237 |
| kithkin | 5000 | clean | 0 | 0 | 0 | 0 | 356 | 2 | 0 |
| knights | 5000 | issues | 543 | 0 | 543 | 0 | 8 | 0 | 16 |
| lifegain_heliod_combo | 5000 | clean | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| martyr_lifegain | 5000 | clean | 0 | 0 | 0 | 0 | 0 | 221 | 1505 |
| merfolk | 5000 | clean | 0 | 55 | 0 | 3452 | 2 | 61 | 112 |
| minotaur | 5000 | clean | 0 | 0 | 0 | 125 | 0 | 10 | 1297 |
| modern_rw_burn | 5000 | clean | 0 | 0 | 0 | 11 | 0 | 0 | 0 |
| pirates | 5000 | clean | 0 | 5 | 0 | 1395 | 4 | 97 | 293 |
| prevent_damage | 5000 | clean | 0 | 32983 | 0 | 57 | 314 | 3 | 11521 |
| red_elementals | 5000 | clean | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| slivers | 5000 | clean | 0 | 0 | 0 | 0 | 0 | 0 | 474 |
| soldiers | 5000 | clean | 0 | 0 | 0 | 58 | 0 | 6 | 2 |
| spirits | 5000 | clean | 0 | 0 | 0 | 1369 | 30 | 191 | 2081 |
| vampires | 5000 | clean | 0 | 2804 | 0 | 156 | 618 | 767 | 136 |
| white_knights | 5000 | clean | 0 | 0 | 0 | 1724 | 0 | 0 | 31 |

**MISS = 0, ORACLE-GAP = 550.** Play identity with the oracle off: byte-identical.

```
=== MANA ORACLE pay-table memo: lookups=83109966 hits=39993789 kept=17407064 budget_full=464317 checked=0 mismatch=0 ===
=== MANA ORACLE: decisions=249150 plans=2285219 skipped=0 applies=113834596 frontiers=98097095 pruned=14692392 options=68538857 engine_drops=8683 gate_rejects=6424290(checked 6323550, skipped 100740) MISS=2937 ORACLE-GAP=0 UNMODELED=0 CAPPED=0 ms=3775955 ===
=== MANA ORACLE classes: PHANTOM=6936 DOMINATED-LIFE=2937 DOMINATED-LAND=3153 CONTINUATION-DIFFERS=654 DROP-COVERED=1095 ===
=== MANA ORACLE enum-gap rejections: noop=142707 hidden=0 host_blind=0 cont_land=0 provider=0 ===
=== MANA ORACLE hit-only cuts: 56431233 unpayable-payment subtrees not built ===
=== MANA ORACLE order fold: 2119 order variants are an earlier order's apply (trailing activations) ===
=== MANA ORACLE hit-only cuts: 14844 frontiers below a dropped action not built ===
=== MANA ORACLE goal fold: 766055 plans, 40421 frontiers not expanded, 0 plans realised again in full, 0 checked ===
=== MANA ORACLE board memory: 0 searches capped by MTG_MANA_ORACLE_BOARD_MB, 14857069 pruned frontier boards and 19449 hit-only outcome boards given back early ===
=== MANA ORACLE shared boards: 7813661 outcome boards held for 14993836 outcomes (7180175 shared); 0 share checks ===
=== MANA ORACLE capped-plan escalation: 332 retried, 332 finished ===
=== MANA ORACLE unmodeled: 1219087 x gate-rejected loop / combo variant (not driven) ===
=== MANA ORACLE rollback census: lost=0 depth0=0 depth1=0 depth2=0 depth3+=0 inconsistent=0 capped=0 unfaithful=0 no-failed-payment=0 unmodeled=0 reorder=0 off-menu=0 need_in_plan=0 need_later=0 pay_rollback_rescued=0/0 ===
```

## Per deck

| deck | decisions | plans | ORACLE-GAP |
|---|---|---|---|
| auras | 35876 | 646388 | 0 |
| breaching_dragonstorm | 26008 | 115280 | 7 |
| burn | 37981 | 159574 | 0 |
| colossus_hammer | 28573 | 164170 | 0 |
| critter_lifegain | 38230 | 184028 | 0 |
| fluctuator | 30230 | 973743 | 0 |
| giants | 51165 | 305470 | 0 |
| kithkin | 40244 | 293237 | 0 |
| knights | 38178 | 175701 | 543 |
| lifegain_heliod_combo | 41170 | 490926 | 0 |
| martyr_lifegain | 46179 | 431771 | 0 |
| merfolk | 36990 | 567347 | 0 |
| minotaur | 43192 | 290819 | 0 |
| modern_rw_burn | 33292 | 434725 | 0 |
| pirates | 38431 | 438488 | 0 |
| prevent_damage | 49604 | 1041232 | 0 |
| red_elementals | 37949 | 329114 | 0 |
| slivers | 37126 | 204618 | 0 |
| soldiers | 37422 | 380991 | 0 |
| spirits | 40285 | 287744 | 0 |
| vampires | 37341 | 387425 | 0 |
| white_knights | 36508 | 128447 | 0 |

## ORACLE-GAP (550 flags, 125 signatures)

_the oracle could not reproduce the engine's own outcome -- the oracle is incomplete here._

- **knights** x16 -- T4 m1 `{land=Plains + cast:Acclaimed Contender + cast:Dauntless Bodyguard}`  
  2 oracle outcomes, none covers the engine's -- nearest pay1[Plains#37:W Plains#33:W Plains#35:W] ; pay2[Unclaimed Territory#50:W(creature-only)]: hand cards differ; library order differs at 47; float engine - oracle -; engine ended board=[Unclaimed Territory#50(T), Venerable Knight#55, Plains#37(T), Marshal of Zhalfir#29, Plains#33(T), Inspiring Veteran#22, Dauntless Bodyguard#15, Plains#35(T)(new), Acclaimed Contender#4(new), Dauntless Bodyguard#14(new)] hand=[Marshal of Zhalfir] float=- life=20  
  board: board=[Unclaimed Territory#50, Venerable Knight#55, Plains#37, Marshal of Zhalfir#29, Plains#33, Inspiring Veteran#22, Dauntless Bodyguard#15] hand=[Acclaimed Contender, Dauntless Bodyguard, Plains] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Knights/Knights.cod' --profile 'decks/Knights/Knights.profile.json' --games 1 --seed 30320293 --game-index 320293`
- **knights** x15 -- T4 m1 `{land=Plains + cast:Acclaimed Contender + cast:Venerable Knight}`  
  3 oracle outcomes, none covers the engine's -- nearest pay1[Unclaimed Territory#50:C Plains#40:W Plains#33:W] ; pay2[Secluded Courtyard#44:W(creature-only)]: hand cards differ; library order differs at 44; float engine - oracle -; engine ended board=[Secluded Courtyard#44(T), Venerable Knight#55, Unclaimed Territory#50(T), Worthy Knight#58, Plains#40(T), 1/1 Human Token#1000, Acclaimed Contender#3, Plains#33(T)(new), 1/1 Human Token#1001(new), Acclaimed Contender#1(new), 1/1 Human Token#1002(new), Venerable Knight#53(new)] hand=[Dauntless Bodyguard, Marshal of Zhalfir, Haytham Kenway] float=- life=20  
  board: board=[Secluded Courtyard#44, Venerable Knight#55, Unclaimed Territory#50, Worthy Knight#58, Plains#40, 1/1 Human Token#1000, Acclaimed Contender#3] hand=[Acclaimed Contender, Plains, Dauntless Bodyguard, Marshal of Zhalfir, Venerable Knight] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Knights/Knights.cod' --profile 'decks/Knights/Knights.profile.json' --games 1 --seed 30321493 --game-index 321493`
- **knights** x13 -- T4 m1 `{land=Plains + cast:Acclaimed Contender + cast:Dauntless Bodyguard}`  
  3 oracle outcomes, none covers the engine's -- nearest pay1[Unclaimed Territory#49:C Plains#33:W Plains#34:W] ; pay2[Secluded Courtyard#41:W(creature-only)]: hand cards differ; library order differs at 44; float engine - oracle -; engine ended board=[Secluded Courtyard#41(T), Venerable Knight#53, Unclaimed Territory#49(T), Inspiring Veteran#21, Plains#33(T), Inspiring Veteran#22, Aether Vial#6, Plains#34(T)(new), Acclaimed Contender#1(new), Dauntless Bodyguard#14(new)] hand=[Marshal of Zhalfir, Marshal of Zhalfir] float=- life=20  
  board: board=[Secluded Courtyard#41, Venerable Knight#53, Unclaimed Territory#49, Inspiring Veteran#21, Plains#33, Inspiring Veteran#22, Aether Vial#6] hand=[Plains, Acclaimed Contender, Marshal of Zhalfir, Dauntless Bodyguard] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Knights/Knights.cod' --profile 'decks/Knights/Knights.profile.json' --games 1 --seed 30320843 --game-index 320843`
- **knights** x10 -- T4 m1 `{land=Plains + cast:Dauntless Bodyguard + cast:Acclaimed Contender}`  
  6 oracle outcomes, none covers the engine's -- nearest pay1[Secluded Courtyard#41:C Unclaimed Territory#49:C Plains#34:W] ; pay2[Tournament Grounds#45:W]: hand cards differ; library order differs at 44; float engine - oracle -; engine ended board=[Tournament Grounds#45(T), Dauntless Bodyguard#15, Secluded Courtyard#41(T), Inspiring Veteran#23, Unclaimed Territory#49(T), Acclaimed Contender#3, Plains#34(T)(new), Acclaimed Contender#2(new), Dauntless Bodyguard#17(new)] hand=[Unclaimed Territory, Benalish Marshal, Haytham Kenway] float=- life=20  
  board: board=[Tournament Grounds#45, Dauntless Bodyguard#15, Secluded Courtyard#41, Inspiring Veteran#23, Unclaimed Territory#49, Acclaimed Contender#3] hand=[Dauntless Bodyguard, Acclaimed Contender, Unclaimed Territory, Benalish Marshal, Plains] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Knights/Knights.cod' --profile 'decks/Knights/Knights.profile.json' --games 1 --seed 30320965 --game-index 320965`
- **knights** x10 -- T4 m1 `{land=Plains + cast:Acclaimed Contender + cast:Venerable Knight}`  
  3 oracle outcomes, none covers the engine's -- nearest pay1[Unclaimed Territory#49:C Plains#33:W Plains#34:W] ; pay2[Secluded Courtyard#41:W(creature-only)]: hand cards differ; library order differs at 45; float engine - oracle -; engine ended board=[Secluded Courtyard#41(T), Dauntless Bodyguard#14, Unclaimed Territory#49(T), Inspiring Veteran#21, Plains#33(T), Benalish Marshal#10, Plains#34(T)(new), Acclaimed Contender#1(new), Venerable Knight#53(new)] hand=[Haytham Kenway, Inspiring Veteran] float=- life=20  
  board: board=[Secluded Courtyard#41, Dauntless Bodyguard#14, Unclaimed Territory#49, Inspiring Veteran#21, Plains#33, Benalish Marshal#10] hand=[Acclaimed Contender, Venerable Knight, Haytham Kenway, Plains] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Knights/Knights.cod' --profile 'decks/Knights/Knights.profile.json' --games 1 --seed 30323852 --game-index 323852`
- **knights** x9 -- T4 m1 `{land=Plains + cast:Aether Vial + cast:Acclaimed Contender}`  
  3 oracle outcomes, none covers the engine's -- nearest pay1[Unclaimed Territory#50:C Plains#39:W Plains#36:W] ; pay2[Secluded Courtyard#44:C]: hand cards differ; library order differs at 46; float engine - oracle -; engine ended board=[Secluded Courtyard#44(T), Venerable Knight#54, Unclaimed Territory#50(T), Dauntless Bodyguard#15, Plains#39(T), Benalish Marshal#10, Plains#36(T)(new), Acclaimed Contender#2(new), Aether Vial#6(new)] hand=[Inspiring Veteran] float=- life=20  
  board: board=[Secluded Courtyard#44, Venerable Knight#54, Unclaimed Territory#50, Dauntless Bodyguard#15, Plains#39, Benalish Marshal#10] hand=[Plains, Aether Vial, Acclaimed Contender] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Knights/Knights.cod' --profile 'decks/Knights/Knights.profile.json' --games 1 --seed 30321414 --game-index 321414`
- **knights** x9 -- T4 m1 `{no land + vial:Acclaimed Contender + cast:Dauntless Bodyguard + cast:Dauntless Bodyguard}`  
  61 oracle outcomes, none covers the engine's -- nearest pay1[Tournament Grounds#45:W] ; pay2[Unclaimed Territory#49:W(creature-only)]: Secluded Courtyard#41 tapped by engine only; Tournament Grounds#45 tapped by oracle only; hand cards differ; library order differs at 44; float engine - oracle -; engine ended board=[Secluded Courtyard#41(T), Aether Vial#6(T), Unclaimed Territory#49(T), Venerable Knight#53, Venerable Knight#54, Tournament Grounds#45, Worthy Knight#57, 1/1 Human Token#1000, Benalish Marshal#10, Acclaimed Contender#1(new), 1/1 Human Token#1001(new), Dauntless Bodyguard#14(new), 1/1 Human Token#1002(new), Dauntless Bodyguard#15(new)] hand=[Haytham Kenway] float=- life=20  
  board: board=[Secluded Courtyard#41, Aether Vial#6, Unclaimed Territory#49, Venerable Knight#53, Venerable Knight#54, Tournament Grounds#45, Worthy Knight#57, 1/1 Human Token#1000, Benalish Marshal#10] hand=[Acclaimed Contender, Dauntless Bodyguard, Dauntless Bodyguard] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Knights/Knights.cod' --profile 'decks/Knights/Knights.profile.json' --games 1 --seed 30322229 --game-index 322229`
- **knights** x9 -- T5 m1 `{land=Plains + cast:Acclaimed Contender + cast:Venerable Knight}`  
  14 oracle outcomes, none covers the engine's -- nearest pay1[Unclaimed Territory#49:C Plains#33:W Plains#34:W] ; pay2[Unclaimed Territory#50:W(creature-only)]: Unclaimed Territory#51 tapped by engine only; Plains#34 tapped by oracle only; hand cards differ; library order differs at 43; float engine - oracle -; engine ended board=[Unclaimed Territory#49(T), Dauntless Bodyguard#14, Plains#33(T), Unclaimed Territory#50(T), Adeline, Resplendent Cathar#5, 1/1 Human Token#1000, Unclaimed Territory#51(T), Haytham Kenway#18, 1/1 Human Token#1001, Plains#34(new), Acclaimed Contender#1(new), Venerable Knight#53(new)] hand=[Knight Exemplar, Plains, Haytham Kenway] float=- life=20  
  board: board=[Unclaimed Territory#49, Dauntless Bodyguard#14, Plains#33, Unclaimed Territory#50, Adeline, Resplendent Cathar#5, 1/1 Human Token#1000, Unclaimed Territory#51, Haytham Kenway#18, 1/1 Human Token#1001] hand=[Plains, Knight Exemplar, Acclaimed Contender, Plains, Venerable Knight] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Knights/Knights.cod' --profile 'decks/Knights/Knights.profile.json' --games 1 --seed 30324985 --game-index 324985`
- **knights** x8 -- T4 m1 `{land=Plains + cast:Dauntless Bodyguard + cast:Acclaimed Contender}`  
  6 oracle outcomes, none covers the engine's -- nearest pay1[Tournament Grounds#45:W Unclaimed Territory#49:C Plains#33:W] ; pay2[Secluded Courtyard#41:W(creature-only)]: hand cards differ; library order differs at 45; float engine - oracle -; engine ended board=[Secluded Courtyard#41(T), Aether Vial#6, Tournament Grounds#45(T), Inspiring Veteran#21, Venerable Knight#53, Unclaimed Territory#49(T), Benalish Marshal#10, Plains#33(T)(new), Acclaimed Contender#1(new), Dauntless Bodyguard#14(new)] hand=[Inspiring Veteran] float=- life=20  
  board: board=[Secluded Courtyard#41, Aether Vial#6, Tournament Grounds#45, Inspiring Veteran#21, Venerable Knight#53, Unclaimed Territory#49, Benalish Marshal#10] hand=[Dauntless Bodyguard, Acclaimed Contender, Plains] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Knights/Knights.cod' --profile 'decks/Knights/Knights.profile.json' --games 1 --seed 30320170 --game-index 320170`
- **knights** x8 -- T4 m1 `{land=Unclaimed Territory + cast:Dauntless Bodyguard + cast:Acclaimed Contender}`  
  5 oracle outcomes, none covers the engine's -- nearest pay1[Secluded Courtyard#43:C Tournament Grounds#46:W Unclaimed Territory#50:C] ; pay2[Secluded Courtyard#42:W(creature-only)]: hand cards differ; library order differs at 46; float engine - oracle -; engine ended board=[Secluded Courtyard#43(T), Dauntless Bodyguard#17, Tournament Grounds#46(T), Worthy Knight#59, Secluded Courtyard#42(T), 1/1 Human Token#1000, Acclaimed Contender#4, Unclaimed Territory#50(T)(new), 1/1 Human Token#1001(new), Acclaimed Contender#3(new), 1/1 Human Token#1002(new), Dauntless Bodyguard#16(new)] hand=[Worthy Knight, Haytham Kenway] float=- life=20  
  board: board=[Secluded Courtyard#43, Dauntless Bodyguard#17, Tournament Grounds#46, Worthy Knight#59, Secluded Courtyard#42, 1/1 Human Token#1000, Acclaimed Contender#4] hand=[Unclaimed Territory, Dauntless Bodyguard, Worthy Knight, Acclaimed Contender] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Knights/Knights.cod' --profile 'decks/Knights/Knights.profile.json' --games 1 --seed 30320314 --game-index 320314`
- **knights** x8 -- T4 m1 `{land=Plains + cast:Acclaimed Contender + cast:Venerable Knight}`  
  3 oracle outcomes, none covers the engine's -- nearest pay1[Tournament Grounds#45:W Plains#33:W Plains#34:W] ; pay2[Unclaimed Territory#49:W(creature-only)]: hand cards differ; library order differs at 47; float engine - oracle -; engine ended board=[Unclaimed Territory#49(T), Venerable Knight#53, Tournament Grounds#45(T), Inspiring Veteran#21, Plains#33(T), Benalish Marshal#10, Plains#34(T)(new), Acclaimed Contender#1(new), Venerable Knight#54(new)] hand=[Plains, Benalish Marshal] float=- life=20  
  board: board=[Unclaimed Territory#49, Venerable Knight#53, Tournament Grounds#45, Inspiring Veteran#21, Plains#33, Benalish Marshal#10] hand=[Acclaimed Contender, Plains, Plains, Venerable Knight] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Knights/Knights.cod' --profile 'decks/Knights/Knights.profile.json' --games 1 --seed 30320846 --game-index 320846`
- **knights** x8 -- T4 m1 `{land=Plains + cast:Acclaimed Contender + cast:Venerable Knight}`  
  3 oracle outcomes, none covers the engine's -- nearest pay1[Tournament Grounds#45:W Plains#33:W Plains#34:W] ; pay2[Unclaimed Territory#49:W(creature-only)]: hand cards differ; library order differs at 46; float engine - oracle -; engine ended board=[Unclaimed Territory#49(T), Venerable Knight#53, Tournament Grounds#45(T), Inspiring Veteran#21, Plains#33(T), Benalish Marshal#10, Plains#34(T)(new), Acclaimed Contender#1(new), Venerable Knight#54(new)] hand=[Plains, Marshal of Zhalfir] float=- life=20  
  board: board=[Unclaimed Territory#49, Venerable Knight#53, Tournament Grounds#45, Inspiring Veteran#21, Plains#33, Benalish Marshal#10] hand=[Acclaimed Contender, Plains, Plains, Venerable Knight] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Knights/Knights.cod' --profile 'decks/Knights/Knights.profile.json' --games 1 --seed 30320846 --game-index 320846`
- ... 113 more signatures in flags.jsonl

