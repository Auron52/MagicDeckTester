# Mana oracle run `ph-dragon-on2`

1 decks x 20 games, seed 7310001, binary `build/Release/mtg`. Engine: `MTG_MANA_ORACLE=2`.

**MISS = 0, ORACLE-GAP = 0.** Play identity with the oracle off: not checked.

```
=== MANA ORACLE leftover fold: tables=59454 folded=2011 checked=0 mismatch=0 conflicts=0 spills=0 ===
=== MANA ORACLE pay-table memo: lookups=108759 hits=49305 kept=20593 budget_full=0 checked=0 mismatch=0 ===
=== MANA ORACLE: decisions=148 plans=932 skipped=0 applies=214858 frontiers=203985 pruned=95226 options=186128 engine_drops=14 gate_rejects=1962(checked 1962, skipped 0) MISS=0 ORACLE-GAP=0 UNMODELED=0 CAPPED=0 ms=4728 ===
=== MANA ORACLE classes: PHANTOM=8 DOMINATED-LAND=96 DROP-COVERED=6 HIDDEN-INFO=1 ===
=== MANA ORACLE enum-gap rejections: noop=0 hidden=3 host_blind=0 cont_land=0 provider=0 ===
=== MANA ORACLE hit-only cuts: 53007 unpayable-payment subtrees not built ===
=== MANA ORACLE board memory: 0 searches capped by MTG_MANA_ORACLE_BOARD_MB, 95226 pruned frontier boards and 16 hit-only outcome boards given back early ===
=== MANA ORACLE shared boards: 3603 outcome boards held for 10827 outcomes (7224 shared); 0 share checks ===
=== MANA ORACLE rollback census: lost=0 depth0=0 depth1=0 depth2=0 depth3+=0 inconsistent=0 capped=0 unfaithful=0 no-failed-payment=0 unmodeled=0 reorder=0 off-menu=0 need_in_plan=0 need_later=0 ===
```

## Per deck

| deck | decisions | plans | PHANTOM | DROP-COVERED | DOMINATED-LAND | HIDDEN-INFO |
|---|---|---|---|---|---|---|
| dragonstorm | 148 | 932 | 8 | 6 | 96 | 1 |

## PHANTOM (8 flags, 2 signatures)

_the menu offers a plan no order or payment realises (search noise, not a miss)._

- **dragonstorm** x7 -- T1 m1 `{land=Mountain [ordered] + cast:Pyretic Ritual + cast:Seething Song + cast:Seething Song + cast:Irencrag Feat + cast:Dragonstorm}`  
  engine dropped [cast Pyretic Ritual, cast Seething Song, cast Seething Song, cast Irencrag Feat, cast Dragonstorm]; no order or payment realises it  
  board: board=[] hand=[Seething Song, Mountain, Dwarven Hold, Pyretic Ritual, Sandstone Needle, Seething Song, Irencrag Feat, Dragonstorm] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=1 build/Release/mtg 'decks/Dragonstorm/Dragonstorm.cod' --profile 'decks/Dragonstorm/Dragonstorm.profile.json' --games 1 --seed 7310019 --game-index 18`
- **dragonstorm** x1 -- T2 m1 `{no land [ordered] + cast:Desperate Ritual + cast:Seething Song + cast:Ruby Medallion + cast:Scourge of Valkas}`  
  engine dropped [cast Scourge of Valkas]; no order or payment realises it  
  board: board=[Sandstone Needle#46] hand=[Seething Song, Mountain, Apex of Power, Dragonstorm, Desperate Ritual, Ruby Medallion, Scourge of Valkas] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Dragonstorm/Dragonstorm.cod' --profile 'decks/Dragonstorm/Dragonstorm.profile.json' --games 1 --seed 7310018 --game-index 17`

## DROP-COVERED (6 flags, 6 signatures)

_the engine drops an action of this entry, but another entry with the same actions realises them all (no option lost)._

- **dragonstorm** x1 -- T4 m1 `{no land [ordered] + cast:Rite of Flame + cast:Desperate Ritual + cast:Desperate Ritual + cast:Apex of Power + cast:Apex of Power + cast:Apex of Power + cast:Utvara Hellkite}`  
  engine dropped [cast Apex of Power, cast Utvara Hellkite]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Mercadian Bazaar#22, Mercadian Bazaar#23, Mountain#26, Lotus Bloom#18(new)] hand=[Rite of Flame, Apex of Power, Utvara Hellkite, Desperate Ritual, Desperate Ritual, Apex of Power, Apex of Power] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Dragonstorm/Dragonstorm.cod' --profile 'decks/Dragonstorm/Dragonstorm.profile.json' --games 1 --seed 7310009 --game-index 8`
- **dragonstorm** x1 -- T4 m1 `{no land [ordered] + cast:Rite of Flame + cast:Desperate Ritual + cast:Desperate Ritual + cast:Apex of Power + cast:Apex of Power + cast:Utvara Hellkite}`  
  engine dropped [cast Apex of Power, cast Utvara Hellkite]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Mercadian Bazaar#22, Mercadian Bazaar#23, Mountain#26, Lotus Bloom#18(new)] hand=[Rite of Flame, Apex of Power, Utvara Hellkite, Desperate Ritual, Desperate Ritual, Apex of Power, Apex of Power] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Dragonstorm/Dragonstorm.cod' --profile 'decks/Dragonstorm/Dragonstorm.profile.json' --games 1 --seed 7310009 --game-index 8`
- **dragonstorm** x1 -- T4 m1 `{no land [ordered] + cast:Rite of Flame + cast:Desperate Ritual + cast:Apex of Power + cast:Apex of Power + cast:Apex of Power + cast:Utvara Hellkite}`  
  engine dropped [cast Apex of Power, cast Utvara Hellkite]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Mercadian Bazaar#22, Mercadian Bazaar#23, Mountain#26, Lotus Bloom#18(new)] hand=[Rite of Flame, Apex of Power, Utvara Hellkite, Desperate Ritual, Desperate Ritual, Apex of Power, Apex of Power] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Dragonstorm/Dragonstorm.cod' --profile 'decks/Dragonstorm/Dragonstorm.profile.json' --games 1 --seed 7310009 --game-index 8`
- **dragonstorm** x1 -- T4 m1 `{no land [ordered] + cast:Rite of Flame + cast:Desperate Ritual + cast:Desperate Ritual + cast:Apex of Power + cast:Utvara Hellkite}`  
  engine dropped [cast Apex of Power, cast Utvara Hellkite]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Mercadian Bazaar#22, Mercadian Bazaar#23, Mountain#26, Lotus Bloom#18(new)] hand=[Rite of Flame, Apex of Power, Utvara Hellkite, Desperate Ritual, Desperate Ritual, Apex of Power, Apex of Power] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Dragonstorm/Dragonstorm.cod' --profile 'decks/Dragonstorm/Dragonstorm.profile.json' --games 1 --seed 7310009 --game-index 8`
- **dragonstorm** x1 -- T4 m1 `{no land [ordered] + cast:Rite of Flame + cast:Desperate Ritual + cast:Apex of Power + cast:Apex of Power + cast:Utvara Hellkite}`  
  engine dropped [cast Apex of Power, cast Utvara Hellkite]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Mercadian Bazaar#22, Mercadian Bazaar#23, Mountain#26, Lotus Bloom#18(new)] hand=[Rite of Flame, Apex of Power, Utvara Hellkite, Desperate Ritual, Desperate Ritual, Apex of Power, Apex of Power] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Dragonstorm/Dragonstorm.cod' --profile 'decks/Dragonstorm/Dragonstorm.profile.json' --games 1 --seed 7310009 --game-index 8`
- **dragonstorm** x1 -- T4 m1 `{no land [ordered] + cast:Rite of Flame + cast:Desperate Ritual + cast:Apex of Power + cast:Utvara Hellkite}`  
  engine dropped [cast Apex of Power, cast Utvara Hellkite]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Mercadian Bazaar#22, Mercadian Bazaar#23, Mountain#26, Lotus Bloom#18(new)] hand=[Rite of Flame, Apex of Power, Utvara Hellkite, Desperate Ritual, Desperate Ritual, Apex of Power, Apex of Power] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Dragonstorm/Dragonstorm.cod' --profile 'decks/Dragonstorm/Dragonstorm.profile.json' --games 1 --seed 7310009 --game-index 8`

## DOMINATED-LAND (96 flags, 27 signatures)

_another payment leaves a land untapped -- matters only if something could use it (Stage 3)._

- **dragonstorm** x8 -- T8 m1 `{no land [ordered] + cast:Desperate Ritual + cast:Dragonstorm}`  
  keeps Unclaimed Territory untapped -- by paying pay1[Mercadian Bazaar#22:R Mountain#26:R] ; pay2[(float only)]; the engine ended board=[Mercadian Bazaar#22(T), Sandstone Needle#46, Unclaimed Territory#57(T), Ruby Medallion#43, Ruby Medallion#44, Mountain#26(T), Scourge of Valkas#50, Lathliss, Dragon Queen#17(new), Karrthus, Tyrant of Jund#16(new), 5/5 Dragon Token#1000(new)] hand=[Lotus Bloom] float={R} life=20 [lib-2]  
  board: board=[Mercadian Bazaar#22, Sandstone Needle#46, Unclaimed Territory#57, Ruby Medallion#43, Ruby Medallion#44, Mountain#26, Scourge of Valkas#50] hand=[Lotus Bloom, Lotus Bloom, Desperate Ritual, Dragonstorm] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=8 build/Release/mtg 'decks/Dragonstorm/Dragonstorm.cod' --profile 'decks/Dragonstorm/Dragonstorm.profile.json' --games 1 --seed 7310017 --game-index 16`
- **dragonstorm** x8 -- T8 m1 `{no land [ordered] + cast:Desperate Ritual + cast:Dragonstorm + suspend:Lotus Bloom}`  
  keeps Unclaimed Territory untapped -- by paying pay1[Mercadian Bazaar#22:R Mountain#26:R] ; pay2[(float only)]; the engine ended board=[Mercadian Bazaar#22(T), Sandstone Needle#46, Unclaimed Territory#57(T), Ruby Medallion#43, Ruby Medallion#44, Mountain#26(T), Scourge of Valkas#50, Lathliss, Dragon Queen#17(new), Karrthus, Tyrant of Jund#16(new), 5/5 Dragon Token#1000(new)] hand=[] float={R} life=20 [lib-2]  
  board: board=[Mercadian Bazaar#22, Sandstone Needle#46, Unclaimed Territory#57, Ruby Medallion#43, Ruby Medallion#44, Mountain#26, Scourge of Valkas#50] hand=[Lotus Bloom, Lotus Bloom, Desperate Ritual, Dragonstorm] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=8 build/Release/mtg 'decks/Dragonstorm/Dragonstorm.cod' --profile 'decks/Dragonstorm/Dragonstorm.profile.json' --games 1 --seed 7310017 --game-index 16`
- **dragonstorm** x8 -- T8 m1 `{no land [ordered] + cast:Desperate Ritual + cast:Dragonstorm + suspend:Lotus Bloom + suspend:Lotus Bloom}`  
  keeps Unclaimed Territory untapped -- by paying pay1[Mercadian Bazaar#22:R Mountain#26:R] ; pay2[(float only)]; the engine ended board=[Mercadian Bazaar#22(T), Sandstone Needle#46, Unclaimed Territory#57(T), Ruby Medallion#43, Ruby Medallion#44, Mountain#26(T), Scourge of Valkas#50, Lathliss, Dragon Queen#17(new), Karrthus, Tyrant of Jund#16(new), 5/5 Dragon Token#1000(new)] hand=[] float={R} life=20 [lib-2]  
  board: board=[Mercadian Bazaar#22, Sandstone Needle#46, Unclaimed Territory#57, Ruby Medallion#43, Ruby Medallion#44, Mountain#26, Scourge of Valkas#50] hand=[Lotus Bloom, Lotus Bloom, Desperate Ritual, Dragonstorm] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=8 build/Release/mtg 'decks/Dragonstorm/Dragonstorm.cod' --profile 'decks/Dragonstorm/Dragonstorm.profile.json' --games 1 --seed 7310017 --game-index 16`
- **dragonstorm** x7 -- T4 m1 `{no land [ordered] + cast:Rite of Flame + cast:Seething Song + cast:Dragonstorm}`  
  keeps Unclaimed Territory untapped -- by paying pay1[Sandstone Needle#49:R Lotus Bloom#19:G] ; pay2[keep-floating {G}{G}{G}] ; pay3[Mountain#31:R]; the engine ended board=[Sandstone Needle#49(T), Unclaimed Territory#57(T), Mountain#31(T), Lathliss, Dragon Queen#17(new), Scourge of Valkas#52(new), 5/5 Dragon Token#1000(new), Scourge of Valkas#50(new), 5/5 Dragon Token#1001(new), Karrthus, Tyrant of Jund#16(new), 5/5 Dragon Token#1002(new)] hand=[Apex of Power, Dragonstorm] float={R} life=20 [lib-4]  
  board: board=[Sandstone Needle#49, Unclaimed Territory#57, Mountain#31, Lotus Bloom#19(new)] hand=[Seething Song, Dragonstorm, Apex of Power, Dragonstorm, Rite of Flame] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Dragonstorm/Dragonstorm.cod' --profile 'decks/Dragonstorm/Dragonstorm.profile.json' --games 1 --seed 7310008 --game-index 7`
- **dragonstorm** x7 -- T4 m1 `{no land [ordered] + cast:Rite of Flame + cast:Dragonstorm}`  
  keeps Mountain untapped -- by paying pay1[Sandstone Needle#46:R Lotus Bloom#18:G] ; pay2[Sandstone Needle#47:R]; the engine ended board=[Mountain#26(T), Ruby Medallion#43, Sandstone Needle#47(T), Lathliss, Dragon Queen#17(new), Scourge of Valkas#50(new), 5/5 Dragon Token#1000(new), Karrthus, Tyrant of Jund#16(new), 5/5 Dragon Token#1001(new)] hand=[Utvara Hellkite, Dragonlord Kolaghan] float={R} life=20 [lib-3]  
  board: board=[Sandstone Needle#46, Mountain#26, Ruby Medallion#43, Sandstone Needle#47, Lotus Bloom#18(new)] hand=[Dragonstorm, Rite of Flame, Utvara Hellkite, Lotus Bloom, Dragonlord Kolaghan] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Dragonstorm/Dragonstorm.cod' --profile 'decks/Dragonstorm/Dragonstorm.profile.json' --games 1 --seed 7310006 --game-index 5`
- **dragonstorm** x7 -- T4 m1 `{no land [ordered] + cast:Rite of Flame + cast:Dragonstorm + suspend:Lotus Bloom}`  
  keeps Mountain untapped -- by paying pay1[Sandstone Needle#46:R Lotus Bloom#18:G] ; pay2[Sandstone Needle#47:R]; the engine ended board=[Mountain#26(T), Ruby Medallion#43, Sandstone Needle#47(T), Lathliss, Dragon Queen#17(new), Scourge of Valkas#50(new), 5/5 Dragon Token#1000(new), Karrthus, Tyrant of Jund#16(new), 5/5 Dragon Token#1001(new)] hand=[Utvara Hellkite, Dragonlord Kolaghan] float={R} life=20 [lib-3]  
  board: board=[Sandstone Needle#46, Mountain#26, Ruby Medallion#43, Sandstone Needle#47, Lotus Bloom#18(new)] hand=[Dragonstorm, Rite of Flame, Utvara Hellkite, Lotus Bloom, Dragonlord Kolaghan] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Dragonstorm/Dragonstorm.cod' --profile 'decks/Dragonstorm/Dragonstorm.profile.json' --games 1 --seed 7310006 --game-index 5`
- **dragonstorm** x7 -- T4 m1 `{no land [ordered] + cast:Rite of Flame + cast:Rite of Flame + cast:Lathliss, Dragon Queen}`  
  keeps Mountain untapped -- by paying pay1[Lotus Bloom#20:R] ; pay2[(float only)] ; pay3[(float only)]; the engine ended board=[Mountain#27(T), Mountain#29, Lathliss, Dragon Queen#17(new)] hand=[Seething Song, Dragonstorm, Apex of Power, Apex of Power] float={R} life=20  
  board: board=[Mountain#27, Mountain#29, Lotus Bloom#20(new)] hand=[Seething Song, Rite of Flame, Dragonstorm, Rite of Flame, Apex of Power, Lathliss, Dragon Queen, Apex of Power] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Dragonstorm/Dragonstorm.cod' --profile 'decks/Dragonstorm/Dragonstorm.profile.json' --games 1 --seed 7310005 --game-index 4`
- **dragonstorm** x7 -- T2 m1 `{land=Mountain [ordered] + cast:Pyretic Ritual + cast:Seething Song + cast:Seething Song + cast:Irencrag Feat + cast:Dragonstorm}`  
  keeps Mountain untapped -- by paying pay1[Sandstone Needle#46:R] ; pay2[(float only)] ; pay3[(float only)] ; pay4[(float only)] ; pay5[(float only)]; the engine ended board=[Sandstone Needle#46(T), Mountain#26(T)(new), Lathliss, Dragon Queen#17(new), Scourge of Valkas#50(new), 5/5 Dragon Token#1000(new), Scourge of Valkas#51(new), 5/5 Dragon Token#1001(new), Scourge of Valkas#52(new), 5/5 Dragon Token#1002(new), Karrthus, Tyrant of Jund#16(new), 5/5 Dragon Token#1003(new)] hand=[Dwarven Hold] float={R}{R} life=20 [lib-5]  
  board: board=[Sandstone Needle#46] hand=[Seething Song, Mountain, Dwarven Hold, Pyretic Ritual, Seething Song, Irencrag Feat, Dragonstorm, Lotus Bloom] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Dragonstorm/Dragonstorm.cod' --profile 'decks/Dragonstorm/Dragonstorm.profile.json' --games 1 --seed 7310019 --game-index 18`
- **dragonstorm** x7 -- T2 m1 `{land=Mountain [ordered] + cast:Pyretic Ritual + cast:Seething Song + cast:Seething Song + cast:Irencrag Feat + cast:Dragonstorm + suspend:Lotus Bloom}`  
  keeps Mountain untapped -- by paying pay1[Sandstone Needle#46:R] ; pay2[(float only)] ; pay3[(float only)] ; pay4[(float only)] ; pay5[(float only)]; the engine ended board=[Sandstone Needle#46(T), Mountain#26(T)(new), Lathliss, Dragon Queen#17(new), Scourge of Valkas#50(new), 5/5 Dragon Token#1000(new), Scourge of Valkas#51(new), 5/5 Dragon Token#1001(new), Scourge of Valkas#52(new), 5/5 Dragon Token#1002(new), Karrthus, Tyrant of Jund#16(new), 5/5 Dragon Token#1003(new)] hand=[Dwarven Hold] float={R}{R} life=20 [lib-5]  
  board: board=[Sandstone Needle#46] hand=[Seething Song, Mountain, Dwarven Hold, Pyretic Ritual, Seething Song, Irencrag Feat, Dragonstorm, Lotus Bloom] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Dragonstorm/Dragonstorm.cod' --profile 'decks/Dragonstorm/Dragonstorm.profile.json' --games 1 --seed 7310019 --game-index 18`
- **dragonstorm** x7 -- T6 m1 `{no land [ordered] + cast:Rite of Flame + cast:Desperate Ritual + cast:Seething Song + cast:Dragonstorm}`  
  keeps Mountain untapped -- by paying pay1[Dwarven Hold#14:R] ; pay2[(float only)] ; pay3[(float only)] ; pay4[Mountain#26:R]; the engine ended board=[Dwarven Hold#14(T), Mountain#26(T), Mountain#33(T), Lathliss, Dragon Queen#17(new), Scourge of Valkas#51(new), 5/5 Dragon Token#1000(new), Scourge of Valkas#50(new), 5/5 Dragon Token#1001(new), Karrthus, Tyrant of Jund#16(new), 5/5 Dragon Token#1002(new)] hand=[Apex of Power, Dragonstorm] float={R} life=20 [lib-4]  
  board: board=[Dwarven Hold#14, Mountain#26, Mountain#33] hand=[Rite of Flame, Desperate Ritual, Dragonstorm, Apex of Power, Dragonstorm, Lotus Bloom, Seething Song] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Dragonstorm/Dragonstorm.cod' --profile 'decks/Dragonstorm/Dragonstorm.profile.json' --games 1 --seed 7310020 --game-index 19`
- **dragonstorm** x7 -- T6 m1 `{no land [ordered] + cast:Rite of Flame + cast:Desperate Ritual + cast:Seething Song + cast:Dragonstorm + suspend:Lotus Bloom}`  
  keeps Mountain untapped -- by paying pay1[Dwarven Hold#14:R] ; pay2[(float only)] ; pay3[(float only)] ; pay4[Mountain#26:R]; the engine ended board=[Dwarven Hold#14(T), Mountain#26(T), Mountain#33(T), Lathliss, Dragon Queen#17(new), Scourge of Valkas#51(new), 5/5 Dragon Token#1000(new), Scourge of Valkas#50(new), 5/5 Dragon Token#1001(new), Karrthus, Tyrant of Jund#16(new), 5/5 Dragon Token#1002(new)] hand=[Apex of Power, Dragonstorm] float={R} life=20 [lib-4]  
  board: board=[Dwarven Hold#14, Mountain#26, Mountain#33] hand=[Rite of Flame, Desperate Ritual, Dragonstorm, Apex of Power, Dragonstorm, Lotus Bloom, Seething Song] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Dragonstorm/Dragonstorm.cod' --profile 'decks/Dragonstorm/Dragonstorm.profile.json' --games 1 --seed 7310020 --game-index 19`
- **dragonstorm** x1 -- T4 m1 `{land=Unclaimed Territory [ordered] + cast:Rite of Flame + cast:Scourge of Valkas}`  
  keeps Mountain untapped -- by paying pay1[Mercadian Bazaar#24:R Unclaimed Territory#58:C] ; pay2[Mountain#28:R]; the engine ended board=[Mercadian Bazaar#24(T), Mountain#28(T), Mountain#32(T), Lotus Bloom#20(new), Unclaimed Territory#58(T)(new), Scourge of Valkas#50(new)] hand=[Dragonstorm] float={R} life=20  
  board: board=[Mercadian Bazaar#24, Mountain#28, Mountain#32, Lotus Bloom#20(new)] hand=[Dragonstorm, Scourge of Valkas, Rite of Flame, Unclaimed Territory] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Dragonstorm/Dragonstorm.cod' --profile 'decks/Dragonstorm/Dragonstorm.profile.json' --games 1 --seed 7310004 --game-index 3`
- ... 15 more signatures in flags.jsonl

## HIDDEN-INFO (1 flags, 1 signatures)

_a mana gate kept this plan off the menu, and the only payments found tap a card the plan took off the top of the library (Genesis Wave, a draw) -- clairvoyant, so no gate could know (not a miss)._

- **dragonstorm** x1 -- T4 m1 `{no land [ordered] + cast:Rite of Flame + cast:Rite of Flame + cast:Seething Song + cast:Apex of Power + cast:Apex of Power}`  
  the only payments found use Pyretic Ritual#37 (a ritual cast off the top), a card the plan took off the top of the library (hidden information, not a gate's to know): a mana gate kept this plan off the menu, but it pays every action with pay1[Lotus Bloom#20:R] ; pay2[(float only)] ; pay3[(float only)] ; pay4[Mountain#27:R Mountain#29:R] ; pay5[(float only)] ; pay6[(float only)] ; pay7[(float only)] ; pay8[(float only)] ; pay9[(float only)] ; pay10[(float only)] ; pay11[(float only)] ; pay12[(float only)] ; pay13[(float only)]  
  board: board=[Mountain#27, Mountain#29, Lotus Bloom#20(new)] hand=[Seething Song, Rite of Flame, Dragonstorm, Rite of Flame, Apex of Power, Lathliss, Dragon Queen, Apex of Power] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Dragonstorm/Dragonstorm.cod' --profile 'decks/Dragonstorm/Dragonstorm.profile.json' --games 1 --seed 7310005 --game-index 4`

