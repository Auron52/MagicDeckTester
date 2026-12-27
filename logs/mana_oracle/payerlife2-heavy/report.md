# Mana oracle run `payerlife2-heavy`

8 decks x 20 games, seed 7310001, binary `../../../build/scratch/payer-life/mtg.new5`. Engine: `MTG_MANA_ORACLE=2`.

**MISS = 2108, ORACLE-GAP = 251.** Play identity with the oracle off: not checked.

```
=== MANA ORACLE leftover fold: tables=7383652 folded=2378051954 checked=0 mismatch=0 conflicts=0 spills=0 ===
=== MANA ORACLE pay-table memo: lookups=10039530 hits=2656495 kept=423992 budget_full=3076829 checked=0 mismatch=0 ===
=== MANA ORACLE: decisions=1414 plans=58386 skipped=0 applies=170400763 frontiers=116673657 pruned=46536988 options=290436901 engine_drops=793 gate_rejects=43207(checked 36511, skipped 6256) MISS=2108 ORACLE-GAP=251 UNMODELED=1601 CAPPED=798 ms=57537042 ===
=== MANA ORACLE classes: ORACLE-GAP=251 ENUM-GAP=27 APPLY-DROP=4 PHANTOM=222 DOMINATED-LIFE=2051 DOMINATED-OTHER=26 DOMINATED-LAND=1796 CONTINUATION-DIFFERS=91 DROP-COVERED=307 UNMODELED=1601 CAPPED=798 CAPPED-DECISION=4449 ===
=== MANA ORACLE enum-gap rejections: noop=84 hidden=0 host_blind=5 cont_land=0 provider=0 ===
=== MANA ORACLE hit-only cuts: 1157342 unpayable-payment subtrees not built ===
=== MANA ORACLE order fold: 1077 order variants are an earlier order's apply (trailing activations) ===
=== MANA ORACLE chained feeds: 70380612 fed-tap reorders tried, 5301882 paid ===
=== MANA ORACLE feed colours: 1237489587 named feed units tried, 44472071 paid ===
=== MANA ORACLE hit-only cuts: 31272 frontiers below a dropped action not built ===
=== MANA ORACLE goal fold: 55182 plans, 21053 frontiers not expanded, 17 plans realised again in full, 0 checked ===
=== MANA ORACLE decision budget: 18 decisions spent it, 4424 plans not audited ===
=== MANA ORACLE board memory: 635 searches capped by MTG_MANA_ORACLE_BOARD_MB, 85788221 pruned frontier boards and 102499 hit-only outcome boards given back early ===
=== MANA ORACLE shared boards: 10263387 outcome boards held for 49155195 outcomes (38891808 shared); 0 share checks ===
=== MANA ORACLE capped-plan escalation: 3686 retried, 2870 finished ===
=== MANA ORACLE unmodeled: 61 x combo-route macro ===
=== MANA ORACLE unmodeled: 1138 x engine tapped a mana source outside any payment ===
=== MANA ORACLE unmodeled: 115513 x floating pool too large to enumerate set-asides ===
=== MANA ORACLE unmodeled: 7734 x gate-rejected loop / combo variant (not driven) ===
=== MANA ORACLE unmodeled: 13 x more than two any-colour land Auras on Yavimaya Coast ===
=== MANA ORACLE unmodeled: 15129 x payment enumeration capped ===
=== MANA ORACLE unmodeled: 6 x tap-ahead enumeration capped ===
=== MANA ORACLE unmodeled: 344 x untap effect chose among different lands ===
=== MANA ORACLE rollback census: lost=31 depth0=0 depth1=3 depth2=1 depth3+=0 inconsistent=0 capped=0 unfaithful=0 no-failed-payment=0 unmodeled=0 reorder=0 off-menu=27 need_in_plan=2 need_later=2 ===
```

## Per deck

| deck | decisions | plans | ENUM-GAP | APPLY-DROP | DOMINATED-LIFE | DOMINATED-OTHER | ORACLE-GAP | UNMODELED | CAPPED | CAPPED-DECISION | PHANTOM | CONTINUATION-DIFFERS | DROP-COVERED | DOMINATED-LAND |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| blood_sun | 293 | 8441 | 0 | 0 | 24 | 0 | 0 | 80 | 463 | 3600 | 0 | 2 | 88 | 352 |
| coin_flip | 178 | 1941 | 18 | 0 | 1 | 0 | 0 | 151 | 216 | 0 | 0 | 1 | 5 | 122 |
| eldrazi_displacer_flicker | 142 | 3427 | 2 | 0 | 228 | 26 | 0 | 1368 | 68 | 826 | 142 | 0 | 84 | 110 |
| fungus | 154 | 928 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 5 | 0 | 6 | 2 |
| landfall_elementals | 148 | 4891 | 0 | 0 | 2 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 67 | 372 |
| maze_s_end | 194 | 2835 | 7 | 4 | 14 | 0 | 0 | 2 | 51 | 23 | 75 | 54 | 48 | 155 |
| melira_pod | 154 | 38225 | 0 | 0 | 1782 | 0 | 251 | 0 | 0 | 0 | 0 | 34 | 9 | 683 |
| midrange_burn | 151 | 1682 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |

## Rollback census

_Lost lines: APPLY-DROP split by DEPTH -- how many of the engine's mana decisions before the failing payment must be re-made (0 = the failing payment itself had a way; 1 = the payment before it, i.e. a one-step rollback); reorder = only another cast order pays (APPLY-DROP-ORDER); off-menu = a mana gate kept it off the menu (ENUM-GAP); need-later = a lost action the plan did not declare; unmodeled = every paying line rests on an engine mana choice the oracle does not drive (no depth)._

| deck | depth1 | depth2 | off-menu | need-later |
|---|---|---|---|---|
| coin_flip | 0 | 0 | 18 | 0 |
| eldrazi_displacer_flicker | 0 | 0 | 2 | 0 |
| maze_s_end | 3 | 1 | 7 | 2 |

## ENUM-GAP (27 flags, 27 signatures)

_a mana gate kept this plan off the menu, yet an order and payment realise it, reaching a board no menu entry reaches._

- **coin_flip** x1 -- T3 m1 `{land=Sulfur Falls + cast:Tavern Scoundrel + cast:Stitch in Time + banktap:Forbidden Orchard}`  
  a mana gate kept this plan off the menu, but casting Stitch in Time > Tavern Scoundrel pays every action with pay1[Steam Vents#44:U Sulfur Falls#54:U] ; pay2[Treasure Token#1003:W Treasure Token#1004:R]  
  board: board=[Forbidden Orchard#14, Steam Vents#44, Tavern Scoundrel#57] hand=[Mountain, Mountain, Sulfur Falls, Tavern Scoundrel, Stitch in Time, Frenetic Efreet] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Coin Flip/Coin Flip.cod' --profile 'decks/Coin Flip/Coin Flip.profile.json' --games 1 --seed 7310001 --game-index 0`
- **coin_flip** x1 -- T3 m1 `{land=Mountain + cast:Tavern Scoundrel + cast:Stitch in Time + banktap:Forbidden Orchard}`  
  a mana gate kept this plan off the menu, but casting Stitch in Time > Tavern Scoundrel pays every action with pay1[Steam Vents#44:U Mountain#34:R] ; pay2[Treasure Token#1003:W Treasure Token#1004:R]  
  board: board=[Forbidden Orchard#14, Steam Vents#44, Tavern Scoundrel#57] hand=[Mountain, Mountain, Sulfur Falls, Tavern Scoundrel, Stitch in Time, Frenetic Efreet] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Coin Flip/Coin Flip.cod' --profile 'decks/Coin Flip/Coin Flip.profile.json' --games 1 --seed 7310001 --game-index 0`
- **coin_flip** x1 -- T3 m1 `{land=Sulfur Falls + cast:Tavern Scoundrel + cast:Stitch in Time}`  
  a mana gate kept this plan off the menu, but casting Stitch in Time > Tavern Scoundrel pays every action with pay1[Forbidden Orchard#14:W Steam Vents#44:U Sulfur Falls#54:R] ; pay2[Treasure Token#1003:W Treasure Token#1004:R]  
  board: board=[Forbidden Orchard#14, Steam Vents#44, Tavern Scoundrel#57] hand=[Mountain, Mountain, Sulfur Falls, Tavern Scoundrel, Stitch in Time, Frenetic Efreet] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Coin Flip/Coin Flip.cod' --profile 'decks/Coin Flip/Coin Flip.profile.json' --games 1 --seed 7310001 --game-index 0`
- **coin_flip** x1 -- T3 m1 `{land=Mountain + cast:Tavern Scoundrel + cast:Stitch in Time}`  
  a mana gate kept this plan off the menu, but casting Stitch in Time > Tavern Scoundrel pays every action with pay1[Forbidden Orchard#14:W Steam Vents#44:U Mountain#34:R] ; pay2[Treasure Token#1003:W Treasure Token#1004:R]  
  board: board=[Forbidden Orchard#14, Steam Vents#44, Tavern Scoundrel#57] hand=[Mountain, Mountain, Sulfur Falls, Tavern Scoundrel, Stitch in Time, Frenetic Efreet] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Coin Flip/Coin Flip.cod' --profile 'decks/Coin Flip/Coin Flip.profile.json' --games 1 --seed 7310001 --game-index 0`
- **coin_flip** x1 -- T4 m1 `{land=Island + cast:Tavern Scoundrel + cast:Stitch in Time}`  
  a mana gate kept this plan off the menu, but casting Stitch in Time > Tavern Scoundrel pays every action with pay1[Steam Vents#44:U Mountain#31:R Island#24:U] ; pay2[Treasure Token#1000:W Treasure Token#1001:R]  
  board: board=[Steam Vents#44, Steam Vents#45, Krark's Thumb#26, Mountain#31, Tavern Scoundrel#58] hand=[Braingeyser, Muddle the Mixture, Island, Braingeyser, Tavern Scoundrel, Stitch in Time, Muddle the Mixture, Mountain] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Coin Flip/Coin Flip.cod' --profile 'decks/Coin Flip/Coin Flip.profile.json' --games 1 --seed 7310009 --game-index 8`
- **coin_flip** x1 -- T4 m1 `{land=Mountain + cast:Tavern Scoundrel + cast:Stitch in Time}`  
  a mana gate kept this plan off the menu, but casting Stitch in Time > Tavern Scoundrel pays every action with pay1[Steam Vents#44:U Mountain#31:R Mountain#32:R] ; pay2[Treasure Token#1000:W Treasure Token#1001:R]  
  board: board=[Steam Vents#44, Steam Vents#45, Krark's Thumb#26, Mountain#31, Tavern Scoundrel#58] hand=[Braingeyser, Muddle the Mixture, Island, Braingeyser, Tavern Scoundrel, Stitch in Time, Muddle the Mixture, Mountain] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Coin Flip/Coin Flip.cod' --profile 'decks/Coin Flip/Coin Flip.profile.json' --games 1 --seed 7310009 --game-index 8`
- **coin_flip** x1 -- T4 m1 `{no land + cast:Tavern Scoundrel + cast:Stitch in Time}`  
  a mana gate kept this plan off the menu, but casting Stitch in Time > Tavern Scoundrel pays every action with pay1[Steam Vents#44:U Steam Vents#45:U Mountain#31:R] ; pay2[Treasure Token#1000:W Treasure Token#1001:R]  
  board: board=[Steam Vents#44, Steam Vents#45, Krark's Thumb#26, Mountain#31, Tavern Scoundrel#58] hand=[Braingeyser, Muddle the Mixture, Island, Braingeyser, Tavern Scoundrel, Stitch in Time, Muddle the Mixture, Mountain] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Coin Flip/Coin Flip.cod' --profile 'decks/Coin Flip/Coin Flip.profile.json' --games 1 --seed 7310009 --game-index 8`
- **coin_flip** x1 -- T4 m1 `{land=Island + cast:Stitch in Time + channel:Muddle the Mixture}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Steam Vents#44:U Mountain#31:R Island#24:U] ; pay2[Steam Vents#45:U Treasure Token#1000:W Treasure Token#1001:U]  
  board: board=[Steam Vents#44, Steam Vents#45, Krark's Thumb#26, Mountain#31, Tavern Scoundrel#58] hand=[Braingeyser, Muddle the Mixture, Island, Braingeyser, Tavern Scoundrel, Stitch in Time, Muddle the Mixture, Mountain] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Coin Flip/Coin Flip.cod' --profile 'decks/Coin Flip/Coin Flip.profile.json' --games 1 --seed 7310009 --game-index 8`
- **coin_flip** x1 -- T4 m1 `{land=Mountain + cast:Stitch in Time + channel:Muddle the Mixture}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Steam Vents#44:U Mountain#31:R Mountain#32:R] ; pay2[Steam Vents#45:U Treasure Token#1000:W Treasure Token#1001:U]  
  board: board=[Steam Vents#44, Steam Vents#45, Krark's Thumb#26, Mountain#31, Tavern Scoundrel#58] hand=[Braingeyser, Muddle the Mixture, Island, Braingeyser, Tavern Scoundrel, Stitch in Time, Muddle the Mixture, Mountain] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Coin Flip/Coin Flip.cod' --profile 'decks/Coin Flip/Coin Flip.profile.json' --games 1 --seed 7310009 --game-index 8`
- **coin_flip** x1 -- T4 m2 `{no land + cast:Braingeyser(x2) + cast:Stitch in Time}`  
  a mana gate kept this plan off the menu, but casting Stitch in Time > Braingeyser pays every action with pay1[Treasure Token#1000:W Treasure Token#1001:U Treasure Token#1002:R] ; pay2[Treasure Token#1003:W Treasure Token#1004:W Treasure Token#1005:U Treasure Token#1006:U]  
  board: board=[Steam Vents#44(T), Steam Vents#45(T), Krark's Thumb#26, Tavern Scoundrel#58(T), Island#24(T)(new), Tavern Scoundrel#59(new), Treasure Token#1000(new), Treasure Token#1001(new), Treasure Token#1002(new), Treasure Token#1003(new)] hand=[Braingeyser, Muddle the Mixture, Braingeyser, Stitch in Time, Muddle the Mixture, Mountain] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Coin Flip/Coin Flip.cod' --profile 'decks/Coin Flip/Coin Flip.profile.json' --games 1 --seed 7310009 --game-index 8`
- **coin_flip** x1 -- T4 m2 `{no land + cast:Stitch in Time + channel:Muddle the Mixture}`  
  a mana gate kept this plan off the menu, but it pays every action with pay1[Treasure Token#1000:W Treasure Token#1001:U Treasure Token#1002:R] ; pay2[Treasure Token#1003:W Treasure Token#1004:W Treasure Token#1005:W Treasure Token#1006:U Treasure Token#1007:U]  
  board: board=[Steam Vents#44(T), Steam Vents#45(T), Krark's Thumb#26, Tavern Scoundrel#58(T), Island#24(T)(new), Tavern Scoundrel#59(new), Treasure Token#1000(new), Treasure Token#1001(new), Treasure Token#1002(new), Treasure Token#1003(new)] hand=[Braingeyser, Muddle the Mixture, Braingeyser, Stitch in Time, Muddle the Mixture, Mountain] float=- life=16  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Coin Flip/Coin Flip.cod' --profile 'decks/Coin Flip/Coin Flip.profile.json' --games 1 --seed 7310009 --game-index 8`
- **coin_flip** x1 -- T6 m1 `{land=Steam Vents + cast:Stitch in Time + cast:Tavern Scoundrel + cast:Imperial Recruiter}`  
  a mana gate kept this plan off the menu, but casting Imperial Recruiter > Stitch in Time > Tavern Scoundrel pays every action with pay1[Sulfur Falls#52:U Sulfur Falls#53:U Steam Vents#45:R] ; pay2[Shivan Reef#42:C Steam Vents#44:U Cascade Bluffs#5:UR] ; pay3[Treasure Token#1000:W Treasure Token#1001:R]  
  board: board=[Cascade Bluffs#5, Shivan Reef#42, Krark's Thumb#26, Steam Vents#44, Sulfur Falls#52, Sulfur Falls#53, Tavern Scoundrel#57] hand=[Island, Braingeyser, Steam Vents, Stitch in Time, Tavern Scoundrel, Imperial Recruiter] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Coin Flip/Coin Flip.cod' --profile 'decks/Coin Flip/Coin Flip.profile.json' --games 1 --seed 7310019 --game-index 18`
- ... 15 more signatures in flags.jsonl

## APPLY-DROP (4 flags, 4 signatures)

_the menu offers the plan; the engine's payment drops an action that a legal payment pays._

- **maze_s_end** x1 -- T3 m1 `{land=Gond Gate + cast:Sylvan Scrying}`  
  engine dropped [cast Burgeoning]; every action pays with pay1[Maze's End#43:C Gond Gate#28:G] ; pay2[Simic Guildgate#53:G Dimir Guildgate#18:U Baldur's Gate#7:G] ; pay3[(float only)], reaching a board the menu's other order of these actions does not (Rakdos Guildgate#49 only in engine; Baldur's Gate#7 only in oracle; Burgeoning#11 only in oracle; hand size differs; spells cast differs; float engine - oracle -) || ROLLBACK depth1: keep the engine's first 1 mana decision, re-make the rest (decision #3 is the payment that failed) and every action pays: pay1[(the engine's own)] ; pay2[Dimir Guildgate#18:U Gond Gate#28:W Baldur's Gate#7:G] ; pay3[(float only)]; a lost action was not declared in t  
  board: board=[Simic Guildgate#53, Dimir Guildgate#18, Exploration#19, Maze's End#43] hand=[Rakdos Guildgate, Sylvan Scrying, Sylvan Scrying, Burgeoning, Gond Gate] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Maze's End/Maze's End.cod' --profile 'decks/Maze's End/Maze's End.profile.json' --games 1 --seed 7310004 --game-index 3`
- **maze_s_end** x1 -- T3 m1 `{land=Rakdos Guildgate + act:Maze's End}`  
  engine dropped [cast Archdruid's Charm]; every action pays with pay1[Thran Portal#60:G Sea Gate#50:U Planar Nexus#48:C] ; pay2[Cliffgate#16:R Sea Gate#51:U Baldur's Gate#7:G] ; pay3[(float only)] ; pay4[(float only)] || ROLLBACK depth2: keep the engine's first 0 mana decisions, re-make the rest (decision #3 is the payment that failed) and every action pays: pay1[Thran Portal#60:G Sea Gate#50:U Planar Nexus#48:C] ; pay2[Cliffgate#16:R Sea Gate#51:U Baldur's Gate#7:G] ; pay3[(float only)] ; pay4[(float only)]; a lost action was not declared in the plan  
  board: board=[Thran Portal#60, Manabond#39, Cliffgate#16, Sea Gate#50, Maze's End#43, Sea Gate#51, Guild Summit#33, Planar Nexus#48] hand=[Exploration, Archdruid's Charm, Rakdos Guildgate] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Maze's End/Maze's End.cod' --profile 'decks/Maze's End/Maze's End.profile.json' --games 1 --seed 7310007 --game-index 6`
- **maze_s_end** x1 -- T6 m1 `{land=Gond Gate + cast:Guild Summit + act:Maze's End(x5)}`  
  engine dropped [cast Guild Summit]; every action pays with pay1[Manor Gate#41:G Gateway Plaza#26:W Gond Gate#29:U] ; pay2[Simic Guildgate#53:G Izzet Guildgate#38:U Baldur's Gate#7:U] ; pay3[Golgari Guildgate#27:B] ; pay4[Black Dragon Gate#9:G] || ROLLBACK depth1: keep the engine's first 1 mana decision, re-make the rest (decision #3 is the payment that failed) and every action pays: pay1[(the engine's own)] ; pay2[Gateway Plaza#26:W Gond Gate#29:W Baldur's Gate#7:U] ; pay3[Golgari Guildgate#27:B] ; pay4[Black Dragon Gate#9:G]  
  board: board=[Simic Guildgate#53, Izzet Guildgate#38, Burgeoning#11, Manor Gate#41, Exploration#19, Guild Summit#33, Burgeoning#12, Baldur's Gate#7, Maze's End#43, Amulet of Vigor#1, Gateway Plaza#26] hand=[Gates Ablaze, Guild Summit, Guild Summit, Gates Ablaze, Gond Gate] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Maze's End/Maze's End.cod' --profile 'decks/Maze's End/Maze's End.profile.json' --games 1 --seed 7310009 --game-index 8`
- **maze_s_end** x1 -- T6 m1 `{land=Gond Gate + cast:Guild Summit(x1) + act:Maze's End(x5)}`  
  engine dropped [cast Guild Summit]; every action pays with pay1[Gateway Plaza#26:W Gond Gate#29:W Baldur's Gate#7:U] ; pay2[Manor Gate#41:G] ; pay3[Izzet Guildgate#38:U Black Dragon Gate#9:B Golgari Guildgate#27:B] ; pay4[Simic Guildgate#53:G] || ROLLBACK depth1: keep the engine's first 1 mana decision, re-make the rest (decision #3 is the payment that failed) and every action pays: pay1[(the engine's own)] ; pay2[Gateway Plaza#26:W Gond Gate#29:W Baldur's Gate#7:U] ; pay3[Golgari Guildgate#27:B] ; pay4[Black Dragon Gate#9:G]  
  board: board=[Simic Guildgate#53, Izzet Guildgate#38, Burgeoning#11, Manor Gate#41, Exploration#19, Guild Summit#33, Burgeoning#12, Baldur's Gate#7, Maze's End#43, Amulet of Vigor#1, Gateway Plaza#26] hand=[Gates Ablaze, Guild Summit, Guild Summit, Gates Ablaze, Gond Gate] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Maze's End/Maze's End.cod' --profile 'decks/Maze's End/Maze's End.profile.json' --games 1 --seed 7310009 --game-index 8`

## DOMINATED-LIFE (2051 flags, 228 signatures)

_another payment of the same plan costs less life (painlands, Ancient Tomb)._

- **melira_pod** x226 -- T5 m1 `{land=Branchloft Pathway + cast:Chord of Calling(x2) + cast:Ranger of Eos + pod:Birthing Pod}`  
  +1 life -- by paying pay1[Llanowar Wastes#38:C Llanowar Wastes#39:C Birds of Paradise#1:W Caves of Koilos#20:C] ; pay2[Branchloft Pathway#12:G Ignoble Hierarch#32:R Branchloft Pathway#15:G] ; pay3[(float only)]; the engine ended board=[Llanowar Wastes#38(T), Birds of Paradise#1(T), Llanowar Wastes#39(T), Caves of Koilos#20(T), Birthing Pod#3(T), Branchloft Pathway#12(T), Ignoble Hierarch#32(T), Celes, Rune Knight#22(T), Carrion Feeder#19(T), Branchloft Pathway#15(T)(new), Ranger of Eos#48(new), Voice of Resurgence#60(new), Murderous Redcap#45(new)] hand=[Carrion Feeder, Birds of Paradise] float=- life=14  
  board: board=[Llanowar Wastes#38, Birds of Paradise#1, Llanowar Wastes#39, Caves of Koilos#20, Birthing Pod#3, Branchloft Pathway#12, Ignoble Hierarch#32, Kitchen Finks#34, Celes, Rune Knight#22, Carrion Feeder#19] hand=[Chord of Calling, Ranger of Eos, Branchloft Pathway] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310014 --game-index 13`
- **melira_pod** x226 -- T5 m1 `{land=Branchloft Pathway + cast:Chord of Calling(x2) + cast:Ranger of Eos + pod:Birthing Pod + sacoutlet:Carrion Feeder}`  
  +1 life -- by paying pay1[Llanowar Wastes#38:C Birds of Paradise#1:W Caves of Koilos#20:C Branchloft Pathway#15:G] ; pay2[Branchloft Pathway#12:G Ignoble Hierarch#32:G] ; pay3[Llanowar Wastes#39:C] ; pay4[(float only)]; the engine ended board=[Llanowar Wastes#38(T), Llanowar Wastes#39(T), Caves of Koilos#20(T), Birthing Pod#3(T), Branchloft Pathway#12(T), Ignoble Hierarch#32(T), Celes, Rune Knight#22(T), Carrion Feeder#19(T), Branchloft Pathway#15(T)(new), Ranger of Eos#48(new), Voice of Resurgence#60(new), Murderous Redcap#45(new)] hand=[Carrion Feeder, Birds of Paradise] float=- life=14  
  board: board=[Llanowar Wastes#38, Birds of Paradise#1, Llanowar Wastes#39, Caves of Koilos#20, Birthing Pod#3, Branchloft Pathway#12, Ignoble Hierarch#32, Kitchen Finks#34, Celes, Rune Knight#22, Carrion Feeder#19] hand=[Chord of Calling, Ranger of Eos, Branchloft Pathway] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310014 --game-index 13`
- **melira_pod** x152 -- T5 m1 `{land=Llanowar Wastes + cast:Chord of Calling(x1) + pod:Birthing Pod}`  
  +1 life -- by paying pay1[Razorverge Thicket#53:G Llanowar Wastes#38:C] ; pay2[Blooming Marsh#11:G Llanowar Wastes#41:C]; the engine ended board=[Razorverge Thicket#53(T), Blooming Marsh#11(T), Melira, Sylvok Outcast#42(T), Llanowar Wastes#41(T), Birthing Pod#3(T), Llanowar Wastes#38(T)(new), Carrion Feeder#19(new), Kitchen Finks#36(new), Celes, Rune Knight#22(new)] hand=[Murderous Redcap, Reclamation Sage, Blooming Marsh] float=- life=21  
  board: board=[Razorverge Thicket#53, Blooming Marsh#11, Melira, Sylvok Outcast#42, Llanowar Wastes#41, Birthing Pod#3, Kitchen Finks#36] hand=[Murderous Redcap, Chord of Calling, Reclamation Sage, Llanowar Wastes] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310007 --game-index 6`
- **melira_pod** x117 -- T4 m1 `{land=Darkbore Pathway + cast:Chord of Calling(x1) + pod:Birthing Pod}`  
  +1 life -- by paying pay1[Ignoble Hierarch#32:G Llanowar Wastes#41:G] ; pay2[Razorverge Thicket#50:G Caves of Koilos#20:C] ; pay3[Darkbore Pathway#26:B]; the engine ended board=[Razorverge Thicket#50(T), Ignoble Hierarch#32(T), Caves of Koilos#20(T), Llanowar Wastes#41(T), Birthing Pod#6(T), Ranger of Eos#48(T), Darkbore Pathway#26(T)(new), Carrion Feeder#16(new), Celes, Rune Knight#22(new), Carrion Feeder#18(new)] hand=[Branchloft Pathway, Birds of Paradise, Branchloft Pathway] float=- life=18  
  board: board=[Razorverge Thicket#50, Ignoble Hierarch#32, Caves of Koilos#20, Llanowar Wastes#41, Birthing Pod#6, Kitchen Finks#34, Ranger of Eos#48] hand=[Branchloft Pathway, Darkbore Pathway, Carrion Feeder, Birds of Paradise, Chord of Calling] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310005 --game-index 4`
- **melira_pod** x78 -- T5 m1 `{land=Branchloft Pathway + cast:Chord of Calling(x2) + pod:Birthing Pod + sacoutlet:Carrion Feeder}`  
  +1 life; keeps Llanowar Wastes untapped -- by paying pay1[Birds of Paradise#1:G Branchloft Pathway#12:G] ; pay2[Llanowar Wastes#38:G Boulderloft Pathway#15:W] ; pay3[(float only)]; the engine ended board=[Llanowar Wastes#38(T), Llanowar Wastes#39(T), Caves of Koilos#20, Birthing Pod#3(T), Branchloft Pathway#12(T), Ignoble Hierarch#32, Celes, Rune Knight#22(T), Carrion Feeder#19(T), Boulderloft Pathway#15(T)(new), Voice of Resurgence#60(new), Murderous Redcap#46(new)] hand=[Ranger of Eos] float=- life=15  
  board: board=[Llanowar Wastes#38, Birds of Paradise#1, Llanowar Wastes#39, Caves of Koilos#20, Birthing Pod#3, Branchloft Pathway#12, Ignoble Hierarch#32, Kitchen Finks#34, Celes, Rune Knight#22, Carrion Feeder#19] hand=[Chord of Calling, Ranger of Eos, Branchloft Pathway] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310014 --game-index 13`
- **melira_pod** x78 -- T5 m1 `{no land + cast:Chord of Calling(x2) + pod:Birthing Pod + sacoutlet:Carrion Feeder}`  
  +1 life; keeps Llanowar Wastes untapped -- by paying pay1[Birds of Paradise#1:G Branchloft Pathway#12:G] ; pay2[Llanowar Wastes#38:G Caves of Koilos#20:C] ; pay3[(float only)]; the engine ended board=[Llanowar Wastes#38(T), Llanowar Wastes#39(T), Caves of Koilos#20(T), Birthing Pod#3(T), Branchloft Pathway#12(T), Ignoble Hierarch#32, Celes, Rune Knight#22(T), Carrion Feeder#19(T), Voice of Resurgence#60(new), Murderous Redcap#46(new), Branchloft Pathway#15(new)] hand=[Ranger of Eos] float=- life=15  
  board: board=[Llanowar Wastes#38, Birds of Paradise#1, Llanowar Wastes#39, Caves of Koilos#20, Birthing Pod#3, Branchloft Pathway#12, Ignoble Hierarch#32, Kitchen Finks#34, Celes, Rune Knight#22, Carrion Feeder#19] hand=[Chord of Calling, Ranger of Eos, Branchloft Pathway] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310014 --game-index 13`
- **melira_pod** x65 -- T4 m1 `{land=Branchloft Pathway + cast:Chord of Calling(x1) + pod:Birthing Pod}`  
  +1 life -- by paying pay1[Razorverge Thicket#50:G Ignoble Hierarch#32:G] ; pay2[Caves of Koilos#20:C Llanowar Wastes#41:C Branchloft Pathway#14:G]; the engine ended board=[Razorverge Thicket#50(T), Caves of Koilos#20(T), Llanowar Wastes#41(T), Birthing Pod#6(T), Kitchen Finks#34(T), Ranger of Eos#48(T), Branchloft Pathway#14(T)(new), Carrion Feeder#16(new), Voice of Resurgence#60(new)] hand=[Darkbore Pathway, Carrion Feeder, Birds of Paradise] float=- life=19  
  board: board=[Razorverge Thicket#50, Ignoble Hierarch#32, Caves of Koilos#20, Llanowar Wastes#41, Birthing Pod#6, Kitchen Finks#34, Ranger of Eos#48] hand=[Branchloft Pathway, Darkbore Pathway, Carrion Feeder, Birds of Paradise, Chord of Calling] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310005 --game-index 4`
- **melira_pod** x65 -- T4 m1 `{land=Darkbore Pathway + cast:Chord of Calling(x1) + pod:Birthing Pod}`  
  +1 life -- by paying pay1[Razorverge Thicket#50:G Ignoble Hierarch#32:G] ; pay2[Caves of Koilos#20:C Llanowar Wastes#41:C Slitherbore Pathway#26:G]; the engine ended board=[Razorverge Thicket#50(T), Caves of Koilos#20(T), Llanowar Wastes#41(T), Birthing Pod#6(T), Kitchen Finks#34(T), Ranger of Eos#48(T), Slitherbore Pathway#26(T)(new), Carrion Feeder#16(new), Voice of Resurgence#60(new)] hand=[Branchloft Pathway, Carrion Feeder, Birds of Paradise] float=- life=19  
  board: board=[Razorverge Thicket#50, Ignoble Hierarch#32, Caves of Koilos#20, Llanowar Wastes#41, Birthing Pod#6, Kitchen Finks#34, Ranger of Eos#48] hand=[Branchloft Pathway, Darkbore Pathway, Carrion Feeder, Birds of Paradise, Chord of Calling] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310005 --game-index 4`
- **melira_pod** x60 -- T5 m1 `{land=Branchloft Pathway + cast:Chord of Calling(x3) + pod:Birthing Pod + sacoutlet:Carrion Feeder}`  
  +1 life; keeps Llanowar Wastes untapped -- by paying pay1[Birds of Paradise#1:G Branchloft Pathway#12:G Boulderloft Pathway#15:W] ; pay2[Llanowar Wastes#38:G Caves of Koilos#20:C] ; pay3[(float only)]; the engine ended board=[Llanowar Wastes#38(T), Llanowar Wastes#39(T), Caves of Koilos#20(T), Birthing Pod#3(T), Branchloft Pathway#12(T), Ignoble Hierarch#32, Celes, Rune Knight#22(T), Carrion Feeder#19(T), Boulderloft Pathway#15(T)(new), Kitchen Finks#37(new), Murderous Redcap#46(new)] hand=[Ranger of Eos] float=- life=17  
  board: board=[Llanowar Wastes#38, Birds of Paradise#1, Llanowar Wastes#39, Caves of Koilos#20, Birthing Pod#3, Branchloft Pathway#12, Ignoble Hierarch#32, Kitchen Finks#34, Celes, Rune Knight#22, Carrion Feeder#19] hand=[Chord of Calling, Ranger of Eos, Branchloft Pathway] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310014 --game-index 13`
- **melira_pod** x52 -- T4 m1 `{land=Darkbore Pathway + cast:Birds of Paradise + cast:Chord of Calling(x2)}`  
  +1 life -- by paying pay1[Llanowar Wastes#41:G Razorverge Thicket#50:G Darkbore Pathway#26:B] ; pay2[Ignoble Hierarch#32:G Caves of Koilos#20:C keep-floating {B}] ; pay3[(float only)]; the engine ended board=[Razorverge Thicket#50(T), Ignoble Hierarch#32(T), Caves of Koilos#20(T), Llanowar Wastes#41(T), Birthing Pod#6, Kitchen Finks#34(T), Ranger of Eos#48(T), Darkbore Pathway#26(T)(new), Birds of Paradise#1(new), Voice of Resurgence#60(new), Carrion Feeder#18(new)] hand=[Branchloft Pathway] float=- life=18  
  board: board=[Razorverge Thicket#50, Ignoble Hierarch#32, Caves of Koilos#20, Llanowar Wastes#41, Birthing Pod#6, Kitchen Finks#34, Ranger of Eos#48] hand=[Branchloft Pathway, Darkbore Pathway, Carrion Feeder, Birds of Paradise, Chord of Calling] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310005 --game-index 4`
- **melira_pod** x52 -- T4 m1 `{land=Darkbore Pathway + cast:Chord of Calling(x2)}`  
  +1 life -- by paying pay1[Razorverge Thicket#50:G Ignoble Hierarch#32:G Caves of Koilos#20:C] ; pay2[Darkbore Pathway#26:B] ; pay3[Llanowar Wastes#41:G]; the engine ended board=[Razorverge Thicket#50(T), Ignoble Hierarch#32(T), Caves of Koilos#20(T), Llanowar Wastes#41(T), Birthing Pod#6, Kitchen Finks#34(T), Ranger of Eos#48(T), Darkbore Pathway#26(T)(new), Voice of Resurgence#60(new), Carrion Feeder#18(new), Birds of Paradise#1(new)] hand=[Branchloft Pathway] float=- life=18  
  board: board=[Razorverge Thicket#50, Ignoble Hierarch#32, Caves of Koilos#20, Llanowar Wastes#41, Birthing Pod#6, Kitchen Finks#34, Ranger of Eos#48] hand=[Branchloft Pathway, Darkbore Pathway, Carrion Feeder, Birds of Paradise, Chord of Calling] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310005 --game-index 4`
- **melira_pod** x36 -- T5 m1 `{land=Branchloft Pathway + cast:Chord of Calling(x2) + pod:Birthing Pod}`  
  +1 life; keeps Llanowar Wastes untapped -- by paying pay1[Llanowar Wastes#38:G Birds of Paradise#1:G] ; pay2[Branchloft Pathway#12:G Boulderloft Pathway#15:W]; the engine ended board=[Llanowar Wastes#38(T), Llanowar Wastes#39(T), Caves of Koilos#20, Birthing Pod#3(T), Branchloft Pathway#12(T), Ignoble Hierarch#32, Kitchen Finks#34(T), Celes, Rune Knight#22(T), Carrion Feeder#19(T), Boulderloft Pathway#15(T)(new), Voice of Resurgence#60(new), Bloodthrone Vampire#7(new)] hand=[Ranger of Eos] float=- life=15  
  board: board=[Llanowar Wastes#38, Birds of Paradise#1, Llanowar Wastes#39, Caves of Koilos#20, Birthing Pod#3, Branchloft Pathway#12, Ignoble Hierarch#32, Kitchen Finks#34, Celes, Rune Knight#22, Carrion Feeder#19] hand=[Chord of Calling, Ranger of Eos, Branchloft Pathway] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310014 --game-index 13`
- ... 216 more signatures in flags.jsonl

## DOMINATED-OTHER (26 flags, 14 signatures)

_another payment keeps a resource the engine's spends (energy, counters)._

- **eldrazi_displacer_flicker** x7 -- T4 m1 `{land=Mariposa Military Base + cast:Training Grounds + cast:Trace of Abundance@3 + cast:Eldrazi Displacer + cast:Living Wish}`  
  +1 energy -- by paying pay1[Brushland#6:W] ; pay2[Aether Hub#3:C+W+U] ; pay3[Mariposa Military Base#35:C Mariposa Military Base#36:C keep-floating {G}{C}] ; pay4[(float only)]; the engine ended board=[Aether Hub#3(T), Brushland#6(T), Fertile Ground#25@3, Mariposa Military Base#35(T), Overgrowth#38@6, Mariposa Military Base#36(T)(new), Trace of Abundance#47(new)@3, Training Grounds#51(new), Eldrazi Displacer#200003(new)] hand=[Cloud of Faeries] float=- life=18  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3, Mariposa Military Base#35, Overgrowth#38@6] hand=[Mariposa Military Base, Training Grounds, Trace of Abundance, Eldrazi Displacer, Living Wish] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x3 -- T3 m1 `{land=Mariposa Military Base + cast:Training Grounds}`  
  +1 energy -- by paying pay1[Aether Hub#3:C+U]; the engine ended board=[Aether Hub#3(T), Brushland#6, Fertile Ground#25@3, Mariposa Military Base#35(new), Training Grounds#51(new)] hand=[Mariposa Military Base, Overgrowth, Living Wish, Trace of Abundance] float={*x1} life=19  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3] hand=[Mariposa Military Base, Mariposa Military Base, Overgrowth, Living Wish, Training Grounds, Trace of Abundance] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x2 -- T3 m1 `{land=Mariposa Military Base + cast:Trace of Abundance@3}`  
  +1 energy -- by paying pay1[Aether Hub#3:C+W Brushland#6:G]; the engine ended board=[Aether Hub#3(T), Brushland#6(T), Fertile Ground#25@3, Mariposa Military Base#35(new), Trace of Abundance#47(new)@3] hand=[Mariposa Military Base, Overgrowth, Living Wish, Training Grounds] float={*x1} life=18  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3] hand=[Mariposa Military Base, Mariposa Military Base, Overgrowth, Living Wish, Training Grounds, Trace of Abundance] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x2 -- T3 m1 `{no land + cast:Training Grounds}`  
  +1 energy -- by paying pay1[Aether Hub#3:C+U]; the engine ended board=[Aether Hub#3(T), Brushland#6, Fertile Ground#25@3, Training Grounds#51(new)] hand=[Mariposa Military Base, Mariposa Military Base, Overgrowth, Living Wish, Trace of Abundance] float={*x1} life=19  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3] hand=[Mariposa Military Base, Mariposa Military Base, Overgrowth, Living Wish, Training Grounds, Trace of Abundance] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x2 -- T4 m1 `{land=Mariposa Military Base + cast:Training Grounds + act:Mariposa Military Base(x1)}`  
  +1 energy -- by paying pay1[Aether Hub#3:C+U Mariposa Military Base#36:C] ; pay2[Brushland#6:C]; the engine ended board=[Aether Hub#3(T), Brushland#6(T), Fertile Ground#25@3, Mariposa Military Base#35(T), Overgrowth#38@6, Mariposa Military Base#36(T)(new), Training Grounds#51(new)] hand=[Trace of Abundance, Eldrazi Displacer, Living Wish, Cloud of Faeries] float=- life=19  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3, Mariposa Military Base#35, Overgrowth#38@6] hand=[Mariposa Military Base, Training Grounds, Trace of Abundance, Eldrazi Displacer, Living Wish] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x2 -- T4 m1 `{no land + cast:Cloud of Faeries + cast:Cloud of Faeries + cast:Fertile Ground@5}`  
  +1 energy; keeps Mariposa Military Base untapped -- by paying pay1[Conservatory#16:G Mariposa Military Base#37:C] ; pay2[(float only)] ; pay3[Aether Hub#5:C+U] ; pay4[Aether Hub#5:C+U] ; pay5[(float only)]; the engine ended board=[Conservatory#16, Mariposa Military Base#37(T), Aether Hub#5, Eldrazi Displacer#18, Fertile Ground#26(new)@5, Cloud of Faeries#12(new), Cloud of Faeries#10(new)] hand=[Trace of Abundance, Conservatory] float={*x1} life=20  
  board: board=[Conservatory#16, Mariposa Military Base#37, Aether Hub#5, Eldrazi Displacer#18] hand=[Cloud of Faeries, Cloud of Faeries, Trace of Abundance, Conservatory, Fertile Ground] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310010 --game-index 9`
- **eldrazi_displacer_flicker** x1 -- T3 m1 `{no land + cast:Trace of Abundance@3}`  
  +1 energy -- by paying pay1[Aether Hub#3:C+W Brushland#6:G]; the engine ended board=[Aether Hub#3(T), Brushland#6(T), Fertile Ground#25@3, Trace of Abundance#47(new)@3] hand=[Mariposa Military Base, Mariposa Military Base, Overgrowth, Living Wish, Training Grounds] float={*x1} life=18  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3] hand=[Mariposa Military Base, Mariposa Military Base, Overgrowth, Living Wish, Training Grounds, Trace of Abundance] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x1 -- T4 m1 `{land=Mariposa Military Base + cast:Trace of Abundance@6 + cast:Eldrazi Displacer}`  
  +1 energy -- by paying pay1[Brushland#6:W Aether Hub#3:C+W] ; pay2[(float only)]; the engine ended board=[Aether Hub#3(T), Brushland#6(T), Fertile Ground#25@3, Mariposa Military Base#35, Overgrowth#38@6, Mariposa Military Base#36(new), Trace of Abundance#47(new)@6, Eldrazi Displacer#200003(new)] hand=[Training Grounds, Living Wish] float={*x1} life=18  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3, Mariposa Military Base#35, Overgrowth#38@6] hand=[Mariposa Military Base, Training Grounds, Trace of Abundance, Eldrazi Displacer, Living Wish] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x1 -- T4 m1 `{no land + cast:Trace of Abundance@6 + cast:Eldrazi Displacer}`  
  +1 energy -- by paying pay1[Brushland#6:W Aether Hub#3:C+W] ; pay2[(float only)]; the engine ended board=[Aether Hub#3(T), Brushland#6(T), Fertile Ground#25@3, Mariposa Military Base#35, Overgrowth#38@6, Trace of Abundance#47(new)@6, Eldrazi Displacer#200003(new)] hand=[Mariposa Military Base, Training Grounds, Living Wish] float={*x1} life=18  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3, Mariposa Military Base#35, Overgrowth#38@6] hand=[Mariposa Military Base, Training Grounds, Trace of Abundance, Eldrazi Displacer, Living Wish] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x1 -- T4 m1 `{no land + cast:Trace of Abundance@6 + cast:Living Wish}`  
  +1 energy -- by paying pay1[Brushland#6:W Aether Hub#3:C+U] ; pay2[(float only)]; the engine ended board=[Aether Hub#3(T), Brushland#6(T), Fertile Ground#25@3, Mariposa Military Base#35, Overgrowth#38@6, Trace of Abundance#47(new)@6, Mariposa Military Base#36(new)] hand=[Training Grounds, Eldrazi Displacer, Cloud of Faeries] float={G}{*x1} life=18  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3, Mariposa Military Base#35, Overgrowth#38@6] hand=[Mariposa Military Base, Training Grounds, Trace of Abundance, Eldrazi Displacer, Living Wish] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **eldrazi_displacer_flicker** x1 -- T4 m1 `{land=Brushland + cast:Trace of Abundance@4 + cast:Overgrowth@4 + cast:Trace of Abundance@4}`  
  +1 energy -- by paying pay1[Kitchen#29:G Mariposa Military Base#37:C Brushland#6:C] ; pay2[Aether Hub#4:C+W] ; pay3[(no payment exists)]; the engine ended board=[Kitchen#29(T), Aether Hub#4(T), Mariposa Military Base#37(T), Fertile Ground#26@4, Cloud of Faeries#200002, Eldrazi Displacer#18, Brushland#6(T)(new), Overgrowth#39(new)@4, Trace of Abundance#49(new)@4] hand=[Trace of Abundance] float={G}{*x1} life=20  
  board: board=[Kitchen#29, Aether Hub#4, Mariposa Military Base#37, Fertile Ground#26@4, Cloud of Faeries#200002, Eldrazi Displacer#18] hand=[Trace of Abundance, Overgrowth, Trace of Abundance, Brushland] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310009 --game-index 8`
- **eldrazi_displacer_flicker** x1 -- T4 m1 `{land=Brushland + cast:Trace of Abundance@4 + cast:Overgrowth@4}`  
  +1 energy -- by paying pay1[Kitchen#29:G Mariposa Military Base#37:C Brushland#6:C] ; pay2[Aether Hub#4:C+W] ; pay3[(no payment exists)]; the engine ended board=[Kitchen#29(T), Aether Hub#4(T), Mariposa Military Base#37(T), Fertile Ground#26@4, Cloud of Faeries#200002, Eldrazi Displacer#18, Brushland#6(T)(new), Overgrowth#39(new)@4, Trace of Abundance#49(new)@4] hand=[Trace of Abundance] float={G}{*x1} life=20  
  board: board=[Kitchen#29, Aether Hub#4, Mariposa Military Base#37, Fertile Ground#26@4, Cloud of Faeries#200002, Eldrazi Displacer#18] hand=[Trace of Abundance, Overgrowth, Trace of Abundance, Brushland] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310009 --game-index 8`
- ... 2 more signatures in flags.jsonl

## ORACLE-GAP (251 flags, 10 signatures)

_the oracle could not reproduce the engine's own outcome -- the oracle is incomplete here._

- **melira_pod** x108 -- T5 m1 `{land=Darkbore Pathway + cast:Chord of Calling(x2) + pod:Birthing Pod + pod:Birthing Pod}`  
  4 oracle outcomes, none covers the engine's -- nearest pay1[Razorverge Thicket#50:G Branchloft Pathway#12:G Ignoble Hierarch#31:G] ; pay2[Darkbore Pathway#27:B] ; pay3[Razorverge Thicket#51:G]: Birthing Pod#4 tapped by oracle only; life engine 10 oracle 8; same core; float engine - oracle -; engine ended board=[Razorverge Thicket#50(T), Razorverge Thicket#51(T), Carrion Feeder#16(T), Branchloft Pathway#12(T), Birthing Pod#3(T), Birthing Pod#4, Recruiter of the Guard#55(T), Darkbore Pathway#27(T)(new), Bloodthrone Vampire#7(new)] hand=[Ravenous Chupacabra, Birthing Pod, Melira, Sylvok Outcast] float=- life=10  
  board: board=[Razorverge Thicket#50, Razorverge Thicket#51, Carrion Feeder#16, Branchloft Pathway#12, Ignoble Hierarch#31, Birthing Pod#3, Birthing Pod#4, Recruiter of the Guard#55] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod, Melira, Sylvok Outcast, Darkbore Pathway] float=- life=12  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310009 --game-index 8`
- **melira_pod** x108 -- T5 m1 `{land=Darkbore Pathway + cast:Chord of Calling(x2) + pod:Birthing Pod + pod:Birthing Pod}`  
  7 oracle outcomes, none covers the engine's -- nearest pay1[Branchloft Pathway#12:G Ignoble Hierarch#31:G Slitherbore Pathway#27:G] ; pay2[Razorverge Thicket#50:G] ; pay3[Razorverge Thicket#51:G]: Birthing Pod#4 tapped by oracle only; life engine 10 oracle 8; same core; float engine - oracle -; engine ended board=[Razorverge Thicket#50(T), Razorverge Thicket#51(T), Carrion Feeder#16(T), Branchloft Pathway#12(T), Birthing Pod#3(T), Birthing Pod#4, Recruiter of the Guard#55(T), Slitherbore Pathway#27(T)(new), Bloodthrone Vampire#7(new)] hand=[Ravenous Chupacabra, Birthing Pod, Melira, Sylvok Outcast] float=- life=10  
  board: board=[Razorverge Thicket#50, Razorverge Thicket#51, Carrion Feeder#16, Branchloft Pathway#12, Ignoble Hierarch#31, Birthing Pod#3, Birthing Pod#4, Recruiter of the Guard#55] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod, Melira, Sylvok Outcast, Darkbore Pathway] float=- life=12  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310009 --game-index 8`
- **melira_pod** x8 -- T5 m1 `{land=Darkbore Pathway + cast:Melira, Sylvok Outcast + pod:Birthing Pod + pod:Birthing Pod}`  
  8 oracle outcomes, none covers the engine's -- nearest pay1[Ignoble Hierarch#31:G Darkbore Pathway#27:B] ; pay2[Branchloft Pathway#12:G] ; pay3[Razorverge Thicket#50:G Razorverge Thicket#51:G]: Razorverge Thicket#51 tapped by oracle only; Birthing Pod#4 tapped by oracle only; same core; float engine - oracle -; engine ended board=[Razorverge Thicket#50(T), Razorverge Thicket#51, Carrion Feeder#16, Branchloft Pathway#12(T), Birthing Pod#3(T), Birthing Pod#4, Recruiter of the Guard#55, Darkbore Pathway#27(T)(new), Melira, Sylvok Outcast#43(new)] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod] float=- life=10  
  board: board=[Razorverge Thicket#50, Razorverge Thicket#51, Carrion Feeder#16, Branchloft Pathway#12, Ignoble Hierarch#31, Birthing Pod#3, Birthing Pod#4, Recruiter of the Guard#55] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod, Melira, Sylvok Outcast, Darkbore Pathway] float=- life=12  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310009 --game-index 8`
- **melira_pod** x8 -- T5 m1 `{land=Darkbore Pathway + cast:Melira, Sylvok Outcast + pod:Birthing Pod + pod:Birthing Pod}`  
  14 oracle outcomes, none covers the engine's -- nearest pay1[Ignoble Hierarch#31:B Slitherbore Pathway#27:G] ; pay2[Branchloft Pathway#12:G] ; pay3[Razorverge Thicket#50:G Razorverge Thicket#51:G]: Razorverge Thicket#51 tapped by oracle only; Birthing Pod#4 tapped by oracle only; same core; float engine - oracle -; engine ended board=[Razorverge Thicket#50(T), Razorverge Thicket#51, Carrion Feeder#16, Branchloft Pathway#12(T), Birthing Pod#3(T), Birthing Pod#4, Recruiter of the Guard#55, Slitherbore Pathway#27(T)(new), Melira, Sylvok Outcast#43(new)] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod] float=- life=10  
  board: board=[Razorverge Thicket#50, Razorverge Thicket#51, Carrion Feeder#16, Branchloft Pathway#12, Ignoble Hierarch#31, Birthing Pod#3, Birthing Pod#4, Recruiter of the Guard#55] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod, Melira, Sylvok Outcast, Darkbore Pathway] float=- life=12  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310009 --game-index 8`
- **melira_pod** x6 -- T5 m1 `{no land + cast:Melira, Sylvok Outcast + pod:Birthing Pod + pod:Birthing Pod}`  
  4 oracle outcomes, none covers the engine's -- nearest pay1[Branchloft Pathway#12:G Ignoble Hierarch#31:B] ; pay2[Razorverge Thicket#50:G] ; pay3[Razorverge Thicket#51:G]: Birthing Pod#4 tapped by oracle only; life engine 10 oracle 8; same core; float engine - oracle -; engine ended board=[Razorverge Thicket#50(T), Razorverge Thicket#51(T), Carrion Feeder#16, Branchloft Pathway#12(T), Birthing Pod#3(T), Birthing Pod#4, Recruiter of the Guard#55, Melira, Sylvok Outcast#43(new)] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod, Darkbore Pathway] float=- life=10  
  board: board=[Razorverge Thicket#50, Razorverge Thicket#51, Carrion Feeder#16, Branchloft Pathway#12, Ignoble Hierarch#31, Birthing Pod#3, Birthing Pod#4, Recruiter of the Guard#55] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod, Melira, Sylvok Outcast, Darkbore Pathway] float=- life=12  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310009 --game-index 8`
- **melira_pod** x3 -- T5 m1 `{land=Darkbore Pathway + cast:Birthing Pod + pod:Birthing Pod + pod:Birthing Pod}`  
  5 oracle outcomes, none covers the engine's -- nearest pay1[Branchloft Pathway#12:G Ignoble Hierarch#31:B Darkbore Pathway#27:B] ; pay2[Razorverge Thicket#50:G] ; pay3[Razorverge Thicket#51:G]: Birthing Pod#4 tapped by oracle only; life engine 8 oracle 6; same core; float engine - oracle -; engine ended board=[Razorverge Thicket#50(T), Razorverge Thicket#51(T), Carrion Feeder#16, Branchloft Pathway#12(T), Birthing Pod#3(T), Birthing Pod#4, Recruiter of the Guard#55, Darkbore Pathway#27(T)(new), Birthing Pod#5(new)] hand=[Chord of Calling, Ravenous Chupacabra, Melira, Sylvok Outcast] float=- life=8  
  board: board=[Razorverge Thicket#50, Razorverge Thicket#51, Carrion Feeder#16, Branchloft Pathway#12, Ignoble Hierarch#31, Birthing Pod#3, Birthing Pod#4, Recruiter of the Guard#55] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod, Melira, Sylvok Outcast, Darkbore Pathway] float=- life=12  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310009 --game-index 8`
- **melira_pod** x3 -- T5 m1 `{land=Darkbore Pathway + cast:Birthing Pod + pod:Birthing Pod + pod:Birthing Pod}`  
  5 oracle outcomes, none covers the engine's -- nearest pay1[Branchloft Pathway#12:G Ignoble Hierarch#31:B Slitherbore Pathway#27:G] ; pay2[Razorverge Thicket#50:G] ; pay3[Razorverge Thicket#51:G]: Birthing Pod#4 tapped by oracle only; life engine 8 oracle 6; same core; float engine - oracle -; engine ended board=[Razorverge Thicket#50(T), Razorverge Thicket#51(T), Carrion Feeder#16, Branchloft Pathway#12(T), Birthing Pod#3(T), Birthing Pod#4, Recruiter of the Guard#55, Slitherbore Pathway#27(T)(new), Birthing Pod#5(new)] hand=[Chord of Calling, Ravenous Chupacabra, Melira, Sylvok Outcast] float=- life=8  
  board: board=[Razorverge Thicket#50, Razorverge Thicket#51, Carrion Feeder#16, Branchloft Pathway#12, Ignoble Hierarch#31, Birthing Pod#3, Birthing Pod#4, Recruiter of the Guard#55] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod, Melira, Sylvok Outcast, Darkbore Pathway] float=- life=12  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310009 --game-index 8`
- **melira_pod** x3 -- T5 m1 `{no land + pod:Birthing Pod + pod:Birthing Pod}`  
  3 oracle outcomes, none covers the engine's -- nearest pay1[Branchloft Pathway#12:G Ignoble Hierarch#31:B] ; pay2[Razorverge Thicket#50:G Razorverge Thicket#51:G]: Razorverge Thicket#51 tapped by oracle only; Birthing Pod#4 tapped by oracle only; same core; float engine - oracle -; engine ended board=[Razorverge Thicket#50(T), Razorverge Thicket#51, Carrion Feeder#16, Branchloft Pathway#12(T), Birthing Pod#3(T), Birthing Pod#4, Recruiter of the Guard#55] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod, Melira, Sylvok Outcast, Darkbore Pathway] float=- life=12  
  board: board=[Razorverge Thicket#50, Razorverge Thicket#51, Carrion Feeder#16, Branchloft Pathway#12, Ignoble Hierarch#31, Birthing Pod#3, Birthing Pod#4, Recruiter of the Guard#55] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod, Melira, Sylvok Outcast, Darkbore Pathway] float=- life=12  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310009 --game-index 8`
- **melira_pod** x2 -- T5 m1 `{land=Darkbore Pathway + cast:Melira, Sylvok Outcast + pod:Birthing Pod + pod:Birthing Pod}`  
  8 oracle outcomes, none covers the engine's -- nearest pay1[Ignoble Hierarch#31:G Darkbore Pathway#27:B] ; pay2[Branchloft Pathway#12:G] ; pay3[Razorverge Thicket#50:G Razorverge Thicket#51:G]: Razorverge Thicket#51 tapped by oracle only; Carrion Feeder#16 only in engine; Birthing Pod#4 tapped by oracle only; graveyard size differs; float engine - oracle -; engine ended board=[Razorverge Thicket#50(T), Razorverge Thicket#51, Carrion Feeder#16, Branchloft Pathway#12(T), Birthing Pod#3(T), Birthing Pod#4, Recruiter of the Guard#55, Darkbore Pathway#27(T)(new), Melira, Sylvok Outcast#43(new)] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod] float=- life=10  
  board: board=[Razorverge Thicket#50, Razorverge Thicket#51, Carrion Feeder#16, Branchloft Pathway#12, Ignoble Hierarch#31, Birthing Pod#3, Birthing Pod#4, Recruiter of the Guard#55] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod, Melira, Sylvok Outcast, Darkbore Pathway] float=- life=12  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310009 --game-index 8`
- **melira_pod** x2 -- T5 m1 `{land=Darkbore Pathway + cast:Melira, Sylvok Outcast + pod:Birthing Pod + pod:Birthing Pod}`  
  14 oracle outcomes, none covers the engine's -- nearest pay1[Ignoble Hierarch#31:B Slitherbore Pathway#27:G] ; pay2[Branchloft Pathway#12:G] ; pay3[Razorverge Thicket#50:G Razorverge Thicket#51:G]: Razorverge Thicket#51 tapped by oracle only; Carrion Feeder#16 only in engine; Birthing Pod#4 tapped by oracle only; graveyard size differs; float engine - oracle -; engine ended board=[Razorverge Thicket#50(T), Razorverge Thicket#51, Carrion Feeder#16, Branchloft Pathway#12(T), Birthing Pod#3(T), Birthing Pod#4, Recruiter of the Guard#55, Slitherbore Pathway#27(T)(new), Melira, Sylvok Outcast#43(new)] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod] float=- life=10  
  board: board=[Razorverge Thicket#50, Razorverge Thicket#51, Carrion Feeder#16, Branchloft Pathway#12, Ignoble Hierarch#31, Birthing Pod#3, Birthing Pod#4, Recruiter of the Guard#55] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod, Melira, Sylvok Outcast, Darkbore Pathway] float=- life=12  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310009 --game-index 8`

## UNMODELED (1601 flags, 386 signatures)

_the oracle cannot drive something this plan needs, so it gives no verdict._

- **eldrazi_displacer_flicker** x43 -- T3 m1 `{no land + cast:Living Wish}`  
  a mana choice the oracle does not drive: (an engine tap-ahead before an untap effect)  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3] hand=[Mariposa Military Base, Mariposa Military Base, Overgrowth, Living Wish, Training Grounds, Trace of Abundance] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **coin_flip** x30 -- T3 m1 `{no land + cast:Gamble}`  
  a mana choice the oracle does not drive: Forbidden Orchard  
  board: board=[Forbidden Orchard#13, Mountain#31, Krark, the Thumbless#30] hand=[Muddle the Mixture, Stitch in Time, Braingeyser, Mountain, Sulfur Falls, Stitch in Time, Gamble] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Coin Flip/Coin Flip.cod' --profile 'decks/Coin Flip/Coin Flip.profile.json' --games 1 --seed 7310005 --game-index 4`
- **eldrazi_displacer_flicker** x30 -- T2 m1 `{land=Brushland + cast:Living Wish}`  
  a mana choice the oracle does not drive: (an engine tap-ahead before an untap effect)  
  board: board=[Aether Hub#3] hand=[Mariposa Military Base, Mariposa Military Base, Fertile Ground, Overgrowth, Living Wish, Brushland, Training Grounds] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **coin_flip** x28 -- T3 m1 `{land=Mountain + cast:Gamble}`  
  a mana choice the oracle does not drive: Forbidden Orchard  
  board: board=[Forbidden Orchard#13, Mountain#31, Krark, the Thumbless#30] hand=[Muddle the Mixture, Stitch in Time, Braingeyser, Mountain, Sulfur Falls, Stitch in Time, Gamble] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Coin Flip/Coin Flip.cod' --profile 'decks/Coin Flip/Coin Flip.profile.json' --games 1 --seed 7310005 --game-index 4`
- **eldrazi_displacer_flicker** x24 -- T2 m1 `{land=Mariposa Military Base + cast:Cloud of Faeries + cast:Living Wish + cast:Fertile Ground@35 + cast:Emiel the Blessed + cast:Cloud of Faeries}`  
  a mana choice the oracle does not drive: (an engine tap-ahead before an untap effect)  
  board: board=[Brushland#6, Wild Growth#53@6] hand=[Cloud of Faeries, Living Wish, Fertile Ground, Emiel the Blessed, Mariposa Military Base, Cloud of Faeries, Training Grounds] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310011 --game-index 10`
- **eldrazi_displacer_flicker** x20 -- T3 m1 `{land=Mariposa Military Base + cast:Eldrazi Displacer + cast:Cloud of Faeries}`  
  a mana choice the oracle does not drive: (an untap effect's choice of lands)  
  board: board=[Conservatory#13, Yavimaya Coast#57, Cloud of Faeries#10] hand=[Mariposa Military Base, Eldrazi Displacer, Mariposa Military Base, Peregrine Drake, Mariposa Military Base, Yavimaya Coast, Cloud of Faeries] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310007 --game-index 6`
- **eldrazi_displacer_flicker** x19 -- T3 m1 `{land=Mariposa Military Base + cast:Living Wish}`  
  a mana choice the oracle does not drive: (an engine tap-ahead before an untap effect)  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3] hand=[Mariposa Military Base, Mariposa Military Base, Overgrowth, Living Wish, Training Grounds, Trace of Abundance] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **coin_flip** x18 -- T3 m1 `{land=Sulfur Falls + cast:Gamble}`  
  a mana choice the oracle does not drive: Forbidden Orchard  
  board: board=[Forbidden Orchard#13, Mountain#31, Krark, the Thumbless#30] hand=[Muddle the Mixture, Stitch in Time, Braingeyser, Mountain, Sulfur Falls, Stitch in Time, Gamble] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Coin Flip/Coin Flip.cod' --profile 'decks/Coin Flip/Coin Flip.profile.json' --games 1 --seed 7310005 --game-index 4`
- **eldrazi_displacer_flicker** x18 -- T2 m1 `{land=Mariposa Military Base + cast:Cloud of Faeries + cast:Living Wish + cast:Fertile Ground@35 + cast:Cloud of Faeries + cast:Training Grounds}`  
  a mana choice the oracle does not drive: (an engine tap-ahead before an untap effect)  
  board: board=[Brushland#6, Wild Growth#53@6] hand=[Cloud of Faeries, Living Wish, Fertile Ground, Emiel the Blessed, Mariposa Military Base, Cloud of Faeries, Training Grounds] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310011 --game-index 10`
- **eldrazi_displacer_flicker** x18 -- T2 m1 `{land=Mariposa Military Base + cast:Cloud of Faeries + cast:Living Wish + cast:Fertile Ground@35 + cast:Cloud of Faeries}`  
  a mana choice the oracle does not drive: (an engine tap-ahead before an untap effect)  
  board: board=[Brushland#6, Wild Growth#53@6] hand=[Cloud of Faeries, Living Wish, Fertile Ground, Emiel the Blessed, Mariposa Military Base, Cloud of Faeries, Training Grounds] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310011 --game-index 10`
- **eldrazi_displacer_flicker** x18 -- T2 m1 `{land=Mariposa Military Base + cast:Cloud of Faeries + cast:Living Wish + cast:Fertile Ground@35 + cast:Training Grounds}`  
  a mana choice the oracle does not drive: (an engine tap-ahead before an untap effect)  
  board: board=[Brushland#6, Wild Growth#53@6] hand=[Cloud of Faeries, Living Wish, Fertile Ground, Emiel the Blessed, Mariposa Military Base, Cloud of Faeries, Training Grounds] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310011 --game-index 10`
- **eldrazi_displacer_flicker** x18 -- T2 m1 `{land=Mariposa Military Base + cast:Cloud of Faeries + cast:Living Wish + cast:Fertile Ground@35}`  
  a mana choice the oracle does not drive: (an engine tap-ahead before an untap effect)  
  board: board=[Brushland#6, Wild Growth#53@6] hand=[Cloud of Faeries, Living Wish, Fertile Ground, Emiel the Blessed, Mariposa Military Base, Cloud of Faeries, Training Grounds] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310011 --game-index 10`
- ... 374 more signatures in flags.jsonl

## CAPPED (798 flags, 216 signatures)

_the payment search hit MTG_MANA_ORACLE_NODES and then the _RETRY escalation (400000); the complete side is partial._

- **blood_sun** x84 -- T4 m2 `{no land + cast:Diabolic Revelation(x2) + cast:Diabolic Revelation(x4)}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Burgeoning#9, Golgari Rot Farm#32, Copperline Gorge#15, Blood Sun#1, Rakdos Carnarium#50, Burgeoning#10, Exploration#27, Lotus Vale#45, Scorched Ruins#54(T), Lotus Field#44, Lotus Field#43, Exploration#29, Lotus Field#42, Fastbond#31, Lotus Vale#47, Rakdos Carnarium#51, City of Brass#11, City of Brass#12, Lotus Vale#46, Lotus Vale#48, Scorched Ruins#55(T), Scorched Ruins#57(T), Emrakul, the  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Blood Sun/Blood Sun.cod' --profile 'decks/Blood Sun/Blood Sun.profile.json' --games 1 --seed 7310007 --game-index 6`
- **blood_sun** x61 -- T8 m1 `{no land + cast:Diabolic Revelation(x6)}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Burgeoning#10, City of Brass#13, Golgari Rot Farm#32, Copperline Gorge#16, Blooming Marsh#8, Rakdos Carnarium#53, Golgari Rot Farm#34, Overgrown Tomb#49, Blood Sun#4, Lotus Field#42, Blood Sun#3, Blood Sun#2, Blooming Marsh#6, Lotus Vale#46, Lotus Field#43, Fastbond#31, Lotus Field#44, City of Brass#14, Scorched Ruins#55, Scorched Ruins#56, Scorched Ruins#54, Scorched Ruins#57] hand=[Diabol  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=8 build/Release/mtg 'decks/Blood Sun/Blood Sun.cod' --profile 'decks/Blood Sun/Blood Sun.profile.json' --games 1 --seed 7310018 --game-index 17`
- **blood_sun** x30 -- T5 m1 `{land=Golgari Rot Farm + cast:Diabolic Revelation(x4)}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Exploration#27, Lotus Field#42, Blood Sun#1, Rakdos Carnarium#50, Lotus Vale#45, Lotus Field#43, Golgari Rot Farm#32, Lotus Field#44, Exploration#28, Blooming Marsh#8, Lotus Vale#48, Burgeoning#10, Lotus Vale#46, Fastbond#31, Lotus Vale#47, Scorched Ruins#54, Scorched Ruins#55, Ulamog, the Ceaseless Hunger#60, Scorched Ruins#57, Scorched Ruins#56, Emrakul, the Aeons Torn#25, Blood Sun#2, Ex  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Blood Sun/Blood Sun.cod' --profile 'decks/Blood Sun/Blood Sun.profile.json' --games 1 --seed 7310012 --game-index 11`
- **blood_sun** x18 -- T4 m1 `{no land + cast:Diabolic Revelation(x6)}`  
  payment search hit 400000 applies (MTG_MANA_ORACLE_NODES, then _RETRY); the complete side is partial for this plan  
  board: board=[Burgeoning#9, Lotus Field#42, Blooming Marsh#7, Blood Sun#1, Golgari Rot Farm#35, Rakdos Carnarium#53, Scorched Ruins#54, Fastbond#31, Blooming Marsh#6, Lotus Field#44, Scorched Ruins#57] hand=[Diabolic Revelation, Blood Sun] float=- life=12  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Blood Sun/Blood Sun.cod' --profile 'decks/Blood Sun/Blood Sun.profile.json' --games 1 --seed 7310002 --game-index 1`
- **blood_sun** x18 -- T4 m1 `{no land + cast:Diabolic Revelation(x4) + cast:Diabolic Revelation(x4) + cast:Grim Tutor}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Burgeoning#9, Golgari Rot Farm#32, Copperline Gorge#15, Blood Sun#1, Rakdos Carnarium#50, Burgeoning#10, Exploration#27, Lotus Vale#45, Scorched Ruins#54, Lotus Field#44, Lotus Field#43, Exploration#29, Lotus Field#42, Fastbond#31, Lotus Vale#47, Rakdos Carnarium#51, City of Brass#11, City of Brass#12, Lotus Vale#46, Lotus Vale#48, Scorched Ruins#55, Scorched Ruins#57, Emrakul, the Aeons To  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Blood Sun/Blood Sun.cod' --profile 'decks/Blood Sun/Blood Sun.profile.json' --games 1 --seed 7310007 --game-index 6`
- **blood_sun** x17 -- T7 m1 `{no land + cast:Ulamog, the Ceaseless Hunger + cast:Diabolic Revelation(x1)}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Fastbond#31, Exploration#27, Exploration#28, Blooming Marsh#5, Lotus Field#42, Blood Sun#1, Scorched Ruins#54, Lotus Field#43, Rakdos Carnarium#53, Lotus Vale#45, Lotus Field#44, Lotus Vale#46, Lotus Vale#47, Blood Sun#3, Golgari Rot Farm#35, Lotus Vale#48, Scorched Ruins#56, Scorched Ruins#55, Scorched Ruins#57] hand=[Ulamog, the Ceaseless Hunger, Diabolic Revelation, Emrakul, the Aeons To  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=7 build/Release/mtg 'decks/Blood Sun/Blood Sun.cod' --profile 'decks/Blood Sun/Blood Sun.profile.json' --games 1 --seed 7310013 --game-index 12`
- **blood_sun** x14 -- T5 m1 `{no land + cast:Emrakul, the Aeons Torn + cast:Emrakul, the Aeons Torn + cast:Blood Sun}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Exploration#27, Lotus Field#42, Blood Sun#1, Rakdos Carnarium#50, Lotus Vale#45, Lotus Field#43, Golgari Rot Farm#32, Lotus Field#44, Exploration#28, Blooming Marsh#8, Lotus Vale#48, Burgeoning#10, Lotus Vale#46, Fastbond#31, Lotus Vale#47, Scorched Ruins#54, Scorched Ruins#55, Ulamog, the Ceaseless Hunger#60, Scorched Ruins#57, Scorched Ruins#56] hand=[Diabolic Revelation, Emrakul, the Aeo  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Blood Sun/Blood Sun.cod' --profile 'decks/Blood Sun/Blood Sun.profile.json' --games 1 --seed 7310012 --game-index 11`
- **blood_sun** x14 -- T5 m1 `{no land + cast:Blood Sun}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Exploration#27, Lotus Field#42, Blood Sun#1, Rakdos Carnarium#50, Lotus Vale#45, Lotus Field#43, Golgari Rot Farm#32, Lotus Field#44, Exploration#28, Blooming Marsh#8, Lotus Vale#48, Burgeoning#10, Lotus Vale#46, Fastbond#31, Lotus Vale#47, Scorched Ruins#54, Scorched Ruins#55, Ulamog, the Ceaseless Hunger#60, Scorched Ruins#57, Scorched Ruins#56] hand=[Diabolic Revelation, Emrakul, the Aeo  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Blood Sun/Blood Sun.cod' --profile 'decks/Blood Sun/Blood Sun.profile.json' --games 1 --seed 7310012 --game-index 11`
- **blood_sun** x13 -- T7 m1 `{no land + cast:Ulamog, the Ceaseless Hunger + cast:Blood Sun}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Fastbond#31, Exploration#27, Exploration#28, Blooming Marsh#5, Lotus Field#42, Blood Sun#1, Scorched Ruins#54, Lotus Field#43, Rakdos Carnarium#53, Lotus Vale#45, Lotus Field#44, Lotus Vale#46, Lotus Vale#47, Blood Sun#3, Golgari Rot Farm#35, Lotus Vale#48, Scorched Ruins#56, Scorched Ruins#55, Scorched Ruins#57, Rakdos Carnarium#51, Emrakul, the Aeons Torn#26] hand=[Ulamog, the Ceaseless H  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=7 build/Release/mtg 'decks/Blood Sun/Blood Sun.cod' --profile 'decks/Blood Sun/Blood Sun.profile.json' --games 1 --seed 7310013 --game-index 12`
- **blood_sun** x12 -- T8 m1 `{land=Blooming Marsh + cast:Emrakul, the Aeons Torn + cast:Emrakul, the Aeons Torn}`  
  payment search hit 400000 applies (MTG_MANA_ORACLE_NODES, then _RETRY); the complete side is partial for this plan  
  board: board=[Burgeoning#9, Golgari Rot Farm#32, City of Brass#12, Exploration#28, Exploration#30, Copperline Gorge#15, Copperline Gorge#16, Blood Sun#1, Golgari Rot Farm#33, Scorched Ruins#54, Scorched Ruins#55, Rakdos Carnarium#50, Lotus Field#44, Fastbond#31, Lotus Field#42, Lotus Field#43, Scorched Ruins#56, Lotus Vale#48, Scorched Ruins#57] hand=[Lotus Vale, Lotus Vale, Lotus Vale, Emrakul, the Aeon  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=8 build/Release/mtg 'decks/Blood Sun/Blood Sun.cod' --profile 'decks/Blood Sun/Blood Sun.profile.json' --games 1 --seed 7310011 --game-index 10`
- **blood_sun** x12 -- T8 m1 `{land=Lotus Vale + cast:Emrakul, the Aeons Torn + cast:Emrakul, the Aeons Torn}`  
  payment search hit 400000 applies (MTG_MANA_ORACLE_NODES, then _RETRY); the complete side is partial for this plan  
  board: board=[Burgeoning#9, Golgari Rot Farm#32, City of Brass#12, Exploration#28, Exploration#30, Copperline Gorge#15, Copperline Gorge#16, Blood Sun#1, Golgari Rot Farm#33, Scorched Ruins#54, Scorched Ruins#55, Rakdos Carnarium#50, Lotus Field#44, Fastbond#31, Lotus Field#42, Lotus Field#43, Scorched Ruins#56, Lotus Vale#48, Scorched Ruins#57] hand=[Lotus Vale, Lotus Vale, Lotus Vale, Emrakul, the Aeon  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=8 build/Release/mtg 'decks/Blood Sun/Blood Sun.cod' --profile 'decks/Blood Sun/Blood Sun.profile.json' --games 1 --seed 7310011 --game-index 10`
- **maze_s_end** x12 -- T5 m1 `{land=Sea Gate + act:Maze's End(x2)}`  
  payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=768); the complete side is partial for this plan  
  board: board=[Black Dragon Gate#9, Izzet Guildgate#38, Exploration#19, Simic Guildgate#53, Exploration#20, Cliffgate#16, Maze's End#44, Heap Gate#37, Guild Summit#36, Baldur's Gate#7, Gond Gate#28, Manabond#39, Sea Gate#51, Maze's End#43, Azorius Guildgate#6] hand=[Sea Gate, The Black Gate] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Maze's End/Maze's End.cod' --profile 'decks/Maze's End/Maze's End.profile.json' --games 1 --seed 7310003 --game-index 2`
- ... 204 more signatures in flags.jsonl

## CAPPED-DECISION (4449 flags, 433 signatures)

_the decision spent its priced work budget (MTG_MANA_ORACLE_DECISION_S, default 1300 priced s) before this plan's audit finished, so it has no verdict._

- **blood_sun** x350 -- T7 m1 `{land=Lotus Vale + cast:Ulamog, the Ceaseless Hunger + cast:Diabolic Revelation(x6) + cast:Blood Sun}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Fastbond#31, Exploration#27, Exploration#28, Blooming Marsh#5, Lotus Field#42, Blood Sun#1, Scorched Ruins#54, Lotus Field#43, Rakdos Carnarium#53, Lotus Vale#45, Lotus Field#44, Lotus Vale#46] hand=[Ulamog, the Ceaseless Hunger, Diabolic Revelation, Lotus Vale, Lotus Vale, Time Warp, Blood Sun] float=- life=11  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=7 build/Release/mtg 'decks/Blood Sun/Blood Sun.cod' --profile 'decks/Blood Sun/Blood Sun.profile.json' --games 1 --seed 7310013 --game-index 12`
- **blood_sun** x244 -- T7 m1 `{land=Lotus Vale + cast:Ulamog, the Ceaseless Hunger + cast:Diabolic Revelation(x5) + cast:Time Warp}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Fastbond#31, Exploration#27, Exploration#28, Blooming Marsh#5, Lotus Field#42, Blood Sun#1, Scorched Ruins#54, Lotus Field#43, Rakdos Carnarium#53, Lotus Vale#45, Lotus Field#44, Lotus Vale#46] hand=[Ulamog, the Ceaseless Hunger, Diabolic Revelation, Lotus Vale, Lotus Vale, Time Warp, Blood Sun] float=- life=11  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=7 build/Release/mtg 'decks/Blood Sun/Blood Sun.cod' --profile 'decks/Blood Sun/Blood Sun.profile.json' --games 1 --seed 7310013 --game-index 12`
- **blood_sun** x200 -- T5 m1 `{land=Lotus Vale + cast:Ulamog, the Ceaseless Hunger + cast:Diabolic Revelation(x2)}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Exploration#27, Lotus Field#42, Blood Sun#1, Rakdos Carnarium#50, Lotus Vale#45, Lotus Field#43, Golgari Rot Farm#32, Lotus Field#44, Exploration#28, Blooming Marsh#8] hand=[Ulamog, the Ceaseless Hunger, Scorched Ruins, Scorched Ruins, Diabolic Revelation, Lotus Vale, Burgeoning] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Blood Sun/Blood Sun.cod' --profile 'decks/Blood Sun/Blood Sun.profile.json' --games 1 --seed 7310012 --game-index 11`
- **blood_sun** x168 -- T7 m1 `{land=Lotus Vale + cast:Ulamog, the Ceaseless Hunger + cast:Diabolic Revelation(x2) + cast:Time Warp + cast:Blood Sun}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Fastbond#31, Exploration#27, Exploration#28, Blooming Marsh#5, Lotus Field#42, Blood Sun#1, Scorched Ruins#54, Lotus Field#43, Rakdos Carnarium#53, Lotus Vale#45, Lotus Field#44, Lotus Vale#46] hand=[Ulamog, the Ceaseless Hunger, Diabolic Revelation, Lotus Vale, Lotus Vale, Time Warp, Blood Sun] float=- life=11  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=7 build/Release/mtg 'decks/Blood Sun/Blood Sun.cod' --profile 'decks/Blood Sun/Blood Sun.profile.json' --games 1 --seed 7310013 --game-index 12`
- **blood_sun** x161 -- T5 m1 `{no land + cast:Ulamog, the Ceaseless Hunger + cast:Diabolic Revelation(x2)}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Exploration#27, Lotus Field#42, Blood Sun#1, Rakdos Carnarium#50, Lotus Vale#45, Lotus Field#43, Golgari Rot Farm#32, Lotus Field#44, Exploration#28, Blooming Marsh#8] hand=[Ulamog, the Ceaseless Hunger, Scorched Ruins, Scorched Ruins, Diabolic Revelation, Lotus Vale, Burgeoning] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Blood Sun/Blood Sun.cod' --profile 'decks/Blood Sun/Blood Sun.profile.json' --games 1 --seed 7310012 --game-index 11`
- **blood_sun** x153 -- T7 m1 `{land=Lotus Vale + cast:Diabolic Revelation(x5) + cast:Time Warp + cast:Blood Sun}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Fastbond#31, Exploration#27, Exploration#28, Blooming Marsh#5, Lotus Field#42, Blood Sun#1, Scorched Ruins#54, Lotus Field#43, Rakdos Carnarium#53, Lotus Vale#45, Lotus Field#44, Lotus Vale#46] hand=[Ulamog, the Ceaseless Hunger, Diabolic Revelation, Lotus Vale, Lotus Vale, Time Warp, Blood Sun] float=- life=11  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=7 build/Release/mtg 'decks/Blood Sun/Blood Sun.cod' --profile 'decks/Blood Sun/Blood Sun.profile.json' --games 1 --seed 7310013 --game-index 12`
- **blood_sun** x147 -- T4 m1 `{no land + cast:Diabolic Revelation(x2) + cast:Diabolic Revelation(x1) + cast:Grim Tutor}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Burgeoning#9, Golgari Rot Farm#32, Copperline Gorge#15, Blood Sun#1, Rakdos Carnarium#50, Burgeoning#10, Exploration#27, Lotus Vale#45, Scorched Ruins#54, Lotus Field#44, Lotus Field#43, Exploration#29, Lotus Field#42, Fastbond#31, Lotus Vale#47, Rakdos Carnarium#51, City of Brass#11, City of Brass#12, Lotus Vale#46, Lotus Vale#48, Scorched Ruins#55, Scorched Ruins#57, Emrakul, the Aeons To  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Blood Sun/Blood Sun.cod' --profile 'decks/Blood Sun/Blood Sun.profile.json' --games 1 --seed 7310007 --game-index 6`
- **blood_sun** x132 -- T4 m1 `{no land + cast:Diabolic Revelation(x2)}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Burgeoning#9, Golgari Rot Farm#32, Copperline Gorge#15, Blood Sun#1, Rakdos Carnarium#50, Burgeoning#10, Exploration#27, Lotus Vale#45, Scorched Ruins#54, Lotus Field#44] hand=[City of Brass, City of Brass, Diabolic Revelation, Exploration, Lotus Field, Rakdos Carnarium] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Blood Sun/Blood Sun.cod' --profile 'decks/Blood Sun/Blood Sun.profile.json' --games 1 --seed 7310007 --game-index 6`
- **blood_sun** x124 -- T4 m1 `{land=Rakdos Carnarium + cast:Diabolic Revelation(x2)}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Burgeoning#9, Golgari Rot Farm#32, Copperline Gorge#15, Blood Sun#1, Rakdos Carnarium#50, Burgeoning#10, Exploration#27, Lotus Vale#45, Scorched Ruins#54, Lotus Field#44] hand=[City of Brass, City of Brass, Diabolic Revelation, Exploration, Lotus Field, Rakdos Carnarium] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Blood Sun/Blood Sun.cod' --profile 'decks/Blood Sun/Blood Sun.profile.json' --games 1 --seed 7310007 --game-index 6`
- **blood_sun** x121 -- T4 m1 `{no land + cast:Diabolic Revelation(x3) + cast:Blood Sun}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Burgeoning#9, Lotus Field#42, Blooming Marsh#7, Blood Sun#1, Golgari Rot Farm#35, Rakdos Carnarium#53, Scorched Ruins#54, Fastbond#31, Blooming Marsh#6, Lotus Field#44, Scorched Ruins#57] hand=[Diabolic Revelation, Blood Sun] float=- life=12  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Blood Sun/Blood Sun.cod' --profile 'decks/Blood Sun/Blood Sun.profile.json' --games 1 --seed 7310002 --game-index 1`
- **blood_sun** x100 -- T4 m1 `{land=Rakdos Carnarium + cast:Diabolic Revelation(x1) + cast:Exploration}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Burgeoning#9, Golgari Rot Farm#32, Copperline Gorge#15, Blood Sun#1, Rakdos Carnarium#50, Burgeoning#10, Exploration#27, Lotus Vale#45, Scorched Ruins#54, Lotus Field#44] hand=[City of Brass, City of Brass, Diabolic Revelation, Exploration, Lotus Field, Rakdos Carnarium] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Blood Sun/Blood Sun.cod' --profile 'decks/Blood Sun/Blood Sun.profile.json' --games 1 --seed 7310007 --game-index 6`
- **blood_sun** x98 -- T7 m1 `{no land + cast:Ulamog, the Ceaseless Hunger + cast:Diabolic Revelation(x4) + cast:Blood Sun}`  
  oracle audit backstop (1300 s of priced + oracle-side work) spent before this plan was audited  
  board: board=[Fastbond#31, Exploration#27, Exploration#28, Blooming Marsh#5, Lotus Field#42, Blood Sun#1, Scorched Ruins#54, Lotus Field#43, Rakdos Carnarium#53, Lotus Vale#45, Lotus Field#44, Lotus Vale#46] hand=[Ulamog, the Ceaseless Hunger, Diabolic Revelation, Lotus Vale, Lotus Vale, Time Warp, Blood Sun] float=- life=11  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=7 build/Release/mtg 'decks/Blood Sun/Blood Sun.cod' --profile 'decks/Blood Sun/Blood Sun.profile.json' --games 1 --seed 7310013 --game-index 12`
- ... 421 more signatures in flags.jsonl

## PHANTOM (222 flags, 78 signatures)

_the menu offers a plan no order or payment realises (search noise, not a miss)._

- **eldrazi_displacer_flicker** x16 -- T2 m1 `{land=Mariposa Military Base + cast:Living Wish}`  
  engine dropped [cast Living Wish]; no order or payment realises it  
  board: board=[Adarkar Wastes#1] hand=[Peregrine Drake, Shivan Gorge, Living Wish, Fertile Ground, Aether Hub, Mariposa Military Base, Fertile Ground] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310013 --game-index 12`
- **maze_s_end** x14 -- T4 m1 `{land=Heap Gate + cast:Guild Summit(x6) + act:Maze's End}`  
  engine dropped [cast Maze's End (activation)]; no order or payment realises it  
  board: board=[Black Dragon Gate#9, Izzet Guildgate#38, Exploration#19, Simic Guildgate#53, Maze's End#43, Exploration#20, Cliffgate#16, Maze's End#44] hand=[Heap Gate, Gond Gate, Guild Summit] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Maze's End/Maze's End.cod' --profile 'decks/Maze's End/Maze's End.profile.json' --games 1 --seed 7310003 --game-index 2`
- **eldrazi_displacer_flicker** x12 -- T2 m1 `{land=Mariposa Military Base + cast:Cloud of Faeries}`  
  engine dropped [cast Cloud of Faeries]; no order or payment realises it  
  board: board=[Conservatory#16] hand=[Cloud of Faeries, Cloud of Faeries, Mariposa Military Base, Trace of Abundance, Eldrazi Displacer, Aether Hub] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310010 --game-index 9`
- **eldrazi_displacer_flicker** x10 -- T2 m1 `{land=Mariposa Military Base + cast:Living Wish + cast:Training Grounds}`  
  engine dropped [cast Training Grounds]; no order or payment realises it  
  board: board=[Brushland#6, Wild Growth#53@6] hand=[Cloud of Faeries, Living Wish, Fertile Ground, Emiel the Blessed, Mariposa Military Base, Cloud of Faeries, Training Grounds] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310011 --game-index 10`
- **maze_s_end** x10 -- T3 m1 `{land=Rakdos Guildgate + cast:Archdruid's Charm + act:Maze's End}`  
  engine dropped [cast Maze's End (activation)]; no order or payment realises it  
  board: board=[Thran Portal#60, Manabond#39, Cliffgate#16, Sea Gate#50, Maze's End#43, Sea Gate#51, Guild Summit#33, Planar Nexus#48] hand=[Exploration, Archdruid's Charm, Rakdos Guildgate] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Maze's End/Maze's End.cod' --profile 'decks/Maze's End/Maze's End.profile.json' --games 1 --seed 7310007 --game-index 6`
- **maze_s_end** x9 -- T3 m1 `{no land + cast:Archdruid's Charm + act:Maze's End}`  
  engine dropped [cast Maze's End (activation)]; no order or payment realises it  
  board: board=[Thran Portal#60, Manabond#39, Cliffgate#16, Sea Gate#50, Maze's End#43, Sea Gate#51, Guild Summit#33, Planar Nexus#48] hand=[Exploration, Archdruid's Charm, Rakdos Guildgate] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Maze's End/Maze's End.cod' --profile 'decks/Maze's End/Maze's End.profile.json' --games 1 --seed 7310007 --game-index 6`
- **eldrazi_displacer_flicker** x8 -- T2 m1 `{land=Mariposa Military Base + cast:Eldrazi Displacer}`  
  engine dropped [cast Eldrazi Displacer]; no order or payment realises it  
  board: board=[Yavimaya Coast#60, Wild Growth#54@60] hand=[Peregrine Drake, Eldrazi Displacer, Mariposa Military Base, Trace of Abundance, Adarkar Wastes] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310006 --game-index 5`
- **eldrazi_displacer_flicker** x8 -- T2 m2 `{no land + cast:Cloud of Faeries}`  
  engine dropped [cast Cloud of Faeries]; no order or payment realises it  
  board: board=[Conservatory#16, Mariposa Military Base#37(new)] hand=[Cloud of Faeries, Cloud of Faeries, Trace of Abundance, Eldrazi Displacer, Aether Hub] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310010 --game-index 9`
- **eldrazi_displacer_flicker** x8 -- T2 m1 `{land=Shivan Gorge + cast:Living Wish}`  
  engine dropped [cast Living Wish]; no order or payment realises it  
  board: board=[Adarkar Wastes#1] hand=[Peregrine Drake, Shivan Gorge, Living Wish, Fertile Ground, Aether Hub, Mariposa Military Base, Fertile Ground] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310013 --game-index 12`
- **eldrazi_displacer_flicker** x8 -- T3 m1 `{land=Yavimaya Coast + cast:Emiel the Blessed}`  
  engine dropped [cast Emiel the Blessed]; no order or payment realises it  
  board: board=[Aether Hub#4, Wild Growth#54@4, Fertile Ground#26@4] hand=[Emiel the Blessed, Cloud of Faeries, Fertile Ground, Fertile Ground, Trace of Abundance, Yavimaya Coast] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310015 --game-index 14`
- **eldrazi_displacer_flicker** x4 -- T3 m1 `{no land + cast:Training Grounds}`  
  engine dropped [cast Training Grounds]; no order or payment realises it  
  board: board=[Mariposa Military Base#35, Conservatory#13] hand=[Eldrazi Displacer, Emiel the Blessed, Trace of Abundance, Wild Growth, Training Grounds, Wild Growth, Fertile Ground, Brushland] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310001 --game-index 0`
- **eldrazi_displacer_flicker** x4 -- T3 m1 `{no land + cast:Cloud of Faeries + act:Kitchen(x1)}`  
  engine dropped [cast Kitchen (activation)]; no order or payment realises it  
  board: board=[Kitchen#29, Conservatory#13, Wild Growth#53@29] hand=[Overgrowth, Cloud of Faeries, Eldrazi Displacer, Trace of Abundance, Fertile Ground, Conservatory, Cloud of Faeries] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310003 --game-index 2`
- ... 66 more signatures in flags.jsonl

## CONTINUATION-DIFFERS (91 flags, 37 signatures)

_the engine dropped a continuation cast; the oracle's payable lines continued differently._

- **melira_pod** x28 -- T5 m1 `{land=Darkbore Pathway + cast:Melira, Sylvok Outcast + pod:Birthing Pod + pod:Birthing Pod}`  
  the realisations on the engine's line do not cover it, and one at least as healthy continued with different cards (the engine's continuation solver saw a different board)  
  board: board=[Razorverge Thicket#50, Razorverge Thicket#51, Carrion Feeder#16, Branchloft Pathway#12, Ignoble Hierarch#31, Birthing Pod#3, Birthing Pod#4, Recruiter of the Guard#55] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod, Melira, Sylvok Outcast, Darkbore Pathway] float=- life=12  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310009 --game-index 8`
- **maze_s_end** x9 -- T6 m1 `{land=Gond Gate + cast:Guild Summit(x7) + act:Maze's End}`  
  engine dropped [cast Maze's End (activation)]; the oracle's full realisations continued with different cards  
  board: board=[Rakdos Guildgate#49, Sea Gate#50, Maze's End#43, Heap Gate#37, Talon Gates of Madara#58, Simic Guildgate#53, Guild Summit#34] hand=[Gond Gate, Citadel Gate, Gruul Guildgate, Planar Nexus, Dimir Guildgate, Amulet of Vigor, Guild Summit, The Black Gate] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Maze's End/Maze's End.cod' --profile 'decks/Maze's End/Maze's End.profile.json' --games 1 --seed 7310001 --game-index 0`
- **maze_s_end** x7 -- T4 m1 `{land=Maze's End + cast:Guild Summit(x7) + act:Maze's End(x2)}`  
  engine dropped [cast Maze's End (activation)]; the oracle's full realisations continued with different cards  
  board: board=[Gond Gate#28, Heap Gate#37, Exploration#19, Amulet of Vigor#1, Dimir Guildgate#18, Orzhov Guildgate#47, Baldur's Gate#7, Citadel Gate#15] hand=[Golgari Guildgate, Maze's End, Guild Summit] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Maze's End/Maze's End.cod' --profile 'decks/Maze's End/Maze's End.profile.json' --games 1 --seed 7310015 --game-index 14`
- **melira_pod** x6 -- T5 m1 `{land=Branchloft Pathway + cast:Chord of Calling(x3) + pod:Birthing Pod + sacoutlet:Carrion Feeder}`  
  the realisations on the engine's line do not cover it, and one at least as healthy continued with different cards (the engine's continuation solver saw a different board)  
  board: board=[Llanowar Wastes#38, Birds of Paradise#1, Llanowar Wastes#39, Caves of Koilos#20, Birthing Pod#3, Branchloft Pathway#12, Ignoble Hierarch#32, Kitchen Finks#34, Celes, Rune Knight#22, Carrion Feeder#19] hand=[Chord of Calling, Ranger of Eos, Branchloft Pathway] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310014 --game-index 13`
- **blood_sun** x2 -- T5 m1 `{land=Scorched Ruins + cast:Diabolic Revelation(x10)}`  
  engine dropped [cast Fastbond]; the oracle's full realisations continued with different cards  
  board: board=[Exploration#27, Lotus Field#42, Blood Sun#1, Rakdos Carnarium#50, Lotus Vale#45, Lotus Field#43, Golgari Rot Farm#32, Lotus Field#44, Exploration#28, Blooming Marsh#8] hand=[Ulamog, the Ceaseless Hunger, Scorched Ruins, Scorched Ruins, Diabolic Revelation, Lotus Vale, Burgeoning] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Blood Sun/Blood Sun.cod' --profile 'decks/Blood Sun/Blood Sun.profile.json' --games 1 --seed 7310012 --game-index 11`
- **maze_s_end** x2 -- T6 m1 `{land=Citadel Gate + cast:Guild Summit(x6) + cast:Guild Summit(x1)}`  
  every oracle realisation continued with different cards (the engine's continuation solver saw a different board)  
  board: board=[Rakdos Guildgate#49, Sea Gate#50, Maze's End#43, Heap Gate#37, Talon Gates of Madara#58, Simic Guildgate#53, Guild Summit#34] hand=[Gond Gate, Citadel Gate, Gruul Guildgate, Planar Nexus, Dimir Guildgate, Amulet of Vigor, Guild Summit, The Black Gate] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Maze's End/Maze's End.cod' --profile 'decks/Maze's End/Maze's End.profile.json' --games 1 --seed 7310001 --game-index 0`
- **maze_s_end** x2 -- T6 m1 `{land=Gruul Guildgate + cast:Guild Summit(x6) + cast:Guild Summit(x1)}`  
  every oracle realisation continued with different cards (the engine's continuation solver saw a different board)  
  board: board=[Rakdos Guildgate#49, Sea Gate#50, Maze's End#43, Heap Gate#37, Talon Gates of Madara#58, Simic Guildgate#53, Guild Summit#34] hand=[Gond Gate, Citadel Gate, Gruul Guildgate, Planar Nexus, Dimir Guildgate, Amulet of Vigor, Guild Summit, The Black Gate] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Maze's End/Maze's End.cod' --profile 'decks/Maze's End/Maze's End.profile.json' --games 1 --seed 7310001 --game-index 0`
- **maze_s_end** x2 -- T6 m1 `{land=Dimir Guildgate + cast:Guild Summit(x6) + cast:Guild Summit(x1)}`  
  every oracle realisation continued with different cards (the engine's continuation solver saw a different board)  
  board: board=[Rakdos Guildgate#49, Sea Gate#50, Maze's End#43, Heap Gate#37, Talon Gates of Madara#58, Simic Guildgate#53, Guild Summit#34] hand=[Gond Gate, Citadel Gate, Gruul Guildgate, Planar Nexus, Dimir Guildgate, Amulet of Vigor, Guild Summit, The Black Gate] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Maze's End/Maze's End.cod' --profile 'decks/Maze's End/Maze's End.profile.json' --games 1 --seed 7310001 --game-index 0`
- **maze_s_end** x2 -- T6 m1 `{land=Planar Nexus + cast:Guild Summit(x7) + cast:Guild Summit(x1)}`  
  every oracle realisation continued with MORE cards than the engine's (the engine's continuation solver saw a different board)  
  board: board=[Rakdos Guildgate#49, Sea Gate#50, Maze's End#43, Heap Gate#37, Talon Gates of Madara#58, Simic Guildgate#53, Guild Summit#34] hand=[Gond Gate, Citadel Gate, Gruul Guildgate, Planar Nexus, Dimir Guildgate, Amulet of Vigor, Guild Summit, The Black Gate] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Maze's End/Maze's End.cod' --profile 'decks/Maze's End/Maze's End.profile.json' --games 1 --seed 7310001 --game-index 0`
- **maze_s_end** x2 -- T6 m1 `{land=Gond Gate + cast:Guild Summit(x7) + cast:Guild Summit(x1)}`  
  every oracle realisation continued with MORE cards than the engine's (the engine's continuation solver saw a different board)  
  board: board=[Rakdos Guildgate#49, Sea Gate#50, Maze's End#43, Heap Gate#37, Talon Gates of Madara#58, Simic Guildgate#53, Guild Summit#34] hand=[Gond Gate, Citadel Gate, Gruul Guildgate, Planar Nexus, Dimir Guildgate, Amulet of Vigor, Guild Summit, The Black Gate] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Maze's End/Maze's End.cod' --profile 'decks/Maze's End/Maze's End.profile.json' --games 1 --seed 7310001 --game-index 0`
- **maze_s_end** x2 -- T6 m1 `{land=The Black Gate + cast:Guild Summit(x7) + cast:Guild Summit(x1)}`  
  every oracle realisation continued with different cards (the engine's continuation solver saw a different board)  
  board: board=[Rakdos Guildgate#49, Sea Gate#50, Maze's End#43, Heap Gate#37, Talon Gates of Madara#58, Simic Guildgate#53, Guild Summit#34] hand=[Gond Gate, Citadel Gate, Gruul Guildgate, Planar Nexus, Dimir Guildgate, Amulet of Vigor, Guild Summit, The Black Gate] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=6 build/Release/mtg 'decks/Maze's End/Maze's End.cod' --profile 'decks/Maze's End/Maze's End.profile.json' --games 1 --seed 7310001 --game-index 0`
- **maze_s_end** x2 -- T4 m1 `{no land + cast:Guild Summit(x5) + cast:Exploration}`  
  every oracle realisation continued with different cards (the engine's continuation solver saw a different board)  
  board: board=[Cliffgate#16, Orzhov Guildgate#47, Exploration#19, Azorius Guildgate#6, Selesnya Guildgate#52, Amulet of Vigor#1, Maze's End#43] hand=[Gates Ablaze, Guild Summit, Exploration, Manabond] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Maze's End/Maze's End.cod' --profile 'decks/Maze's End/Maze's End.profile.json' --games 1 --seed 7310005 --game-index 4`
- ... 25 more signatures in flags.jsonl

## DROP-COVERED (307 flags, 61 signatures)

_the engine drops an action of this entry, but another entry with the same actions realises them all (no option lost)._

- **landfall_elementals** x24 -- T4 m1 `{land=Gruul Turf + vial:Incandescent Soulstoke + cast:Akoum Hellhound + act:Terramorphic Expanse(x1) + act:Myriad Landscape(x1)}`  
  engine dropped [cast Myriad Landscape (activation)]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Fiery Islet#12, Aether Vial#1, Mountain#35, Smokebraider#48, Risen Reef#43, Brushfire Elemental#8, Terramorphic Expanse#55, Myriad Landscape#38] hand=[Gruul Turf, Incandescent Soulstoke, Akoum Hellhound] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 7310017 --game-index 16`
- **eldrazi_displacer_flicker** x24 -- T2 m1 `{land=Mariposa Military Base + cast:Living Wish}`  
  engine dropped [cast Living Wish]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Aether Hub#3] hand=[Mariposa Military Base, Mariposa Military Base, Fertile Ground, Overgrowth, Living Wish, Brushland, Training Grounds] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- **blood_sun** x21 -- T2 m1 `{land=Graven Cairns + cast:Blood Sun}`  
  engine dropped [cast Blood Sun]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Blooming Marsh#5, Exploration#27, Copperline Gorge#15] hand=[Graven Cairns, Diabolic Revelation, Scorched Ruins, Blood Sun, Grim Tutor, Copperline Gorge] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Blood Sun/Blood Sun.cod' --profile 'decks/Blood Sun/Blood Sun.profile.json' --games 1 --seed 7310003 --game-index 2`
- **blood_sun** x14 -- T2 m1 `{land=Lotus Vale + cast:Blood Sun}`  
  engine dropped [cast Blood Sun]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Blooming Marsh#5, Burgeoning#9, Copperline Gorge#15] hand=[Blood Sun, Lotus Vale, Exploration, Lotus Field, Emrakul, the Aeons Torn, Grim Tutor] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Blood Sun/Blood Sun.cod' --profile 'decks/Blood Sun/Blood Sun.profile.json' --games 1 --seed 7310001 --game-index 0`
- **blood_sun** x14 -- T2 m1 `{land=Copperline Gorge + cast:Blood Sun}`  
  engine dropped [cast Blood Sun]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Blooming Marsh#5, Exploration#27, Copperline Gorge#15] hand=[Graven Cairns, Diabolic Revelation, Scorched Ruins, Blood Sun, Grim Tutor, Copperline Gorge] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Blood Sun/Blood Sun.cod' --profile 'decks/Blood Sun/Blood Sun.profile.json' --games 1 --seed 7310003 --game-index 2`
- **blood_sun** x14 -- T3 m1 `{land=Golgari Rot Farm + cast:Blood Sun}`  
  engine dropped [cast Blood Sun]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Exploration#27, Lotus Field#42] hand=[Diabolic Revelation, Blood Sun, Ulamog, the Ceaseless Hunger, Rakdos Carnarium, Golgari Rot Farm] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Blood Sun/Blood Sun.cod' --profile 'decks/Blood Sun/Blood Sun.profile.json' --games 1 --seed 7310012 --game-index 11`
- **blood_sun** x14 -- T2 m1 `{land=City of Brass + cast:Blood Sun}`  
  engine dropped [cast Blood Sun]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Burgeoning#9, Golgari Rot Farm#32] hand=[Graven Cairns, Graven Cairns, Grim Tutor, Golgari Rot Farm, Blood Sun, City of Brass, Lotus Field] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Blood Sun/Blood Sun.cod' --profile 'decks/Blood Sun/Blood Sun.profile.json' --games 1 --seed 7310019 --game-index 18`
- **landfall_elementals** x12 -- T4 m1 `{land=Gruul Turf + vial:Incandescent Soulstoke + cast:Akoum Hellhound + act:Myriad Landscape(x1)}`  
  engine dropped [cast Myriad Landscape (activation)]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Fiery Islet#12, Aether Vial#1, Mountain#35, Smokebraider#48, Risen Reef#43, Brushfire Elemental#8, Terramorphic Expanse#55, Myriad Landscape#38] hand=[Gruul Turf, Incandescent Soulstoke, Akoum Hellhound] float=- life=18  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 7310017 --game-index 16`
- **eldrazi_displacer_flicker** x9 -- T2 m1 `{land=Mariposa Military Base + cast:Living Wish + cast:Fertile Ground@35}`  
  engine dropped [cast Living Wish]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Brushland#6, Wild Growth#53@6] hand=[Cloud of Faeries, Living Wish, Fertile Ground, Emiel the Blessed, Mariposa Military Base, Cloud of Faeries, Training Grounds] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310011 --game-index 10`
- **eldrazi_displacer_flicker** x9 -- T2 m1 `{land=Mariposa Military Base + cast:Fertile Ground@35 + cast:Living Wish}`  
  engine dropped [cast Living Wish]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Brushland#9, Wild Growth#56@9] hand=[Mariposa Military Base, Fertile Ground, Conservatory, Living Wish, Cloud of Faeries] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=2 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310014 --game-index 13`
- **maze_s_end** x9 -- T3 m1 `{land=Rakdos Guildgate + cast:Archdruid's Charm + act:Maze's End}`  
  engine dropped [cast Maze's End (activation)]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Thran Portal#60, Manabond#39, Cliffgate#16, Sea Gate#50, Maze's End#43, Sea Gate#51, Guild Summit#33, Planar Nexus#48] hand=[Exploration, Archdruid's Charm, Rakdos Guildgate] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Maze's End/Maze's End.cod' --profile 'decks/Maze's End/Maze's End.profile.json' --games 1 --seed 7310007 --game-index 6`
- **eldrazi_displacer_flicker** x8 -- T3 m1 `{land=Mariposa Military Base + cast:Overgrowth@6 + cast:Living Wish}`  
  engine dropped [cast Living Wish]; no payment of this order realises them all, and another menu entry with the same actions does  
  board: board=[Aether Hub#3, Brushland#6, Fertile Ground#25@3] hand=[Mariposa Military Base, Mariposa Military Base, Overgrowth, Living Wish, Training Grounds, Trace of Abundance] float=- life=19  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=3 build/Release/mtg 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod' --profile 'decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json' --games 1 --seed 7310002 --game-index 1`
- ... 49 more signatures in flags.jsonl

## DOMINATED-LAND (1796 flags, 569 signatures)

_another payment leaves a land untapped -- matters only if something could use it (Stage 3)._

- **melira_pod** x54 -- T5 m1 `{land=Branchloft Pathway + cast:Chord of Calling(x2) + pod:Birthing Pod}`  
  keeps Llanowar Wastes untapped -- by paying pay1[Birds of Paradise#1:G Ignoble Hierarch#32:G] ; pay2[Branchloft Pathway#12:G Branchloft Pathway#15:G]; the engine ended board=[Llanowar Wastes#38(T), Birds of Paradise#1(T), Llanowar Wastes#39, Caves of Koilos#20, Birthing Pod#3(T), Branchloft Pathway#12(T), Kitchen Finks#34(T), Celes, Rune Knight#22(T), Carrion Feeder#19(T), Branchloft Pathway#15(T)(new), Voice of Resurgence#60(new), Bloodthrone Vampire#7(new)] hand=[Ranger of Eos] float=- life=17  
  board: board=[Llanowar Wastes#38, Birds of Paradise#1, Llanowar Wastes#39, Caves of Koilos#20, Birthing Pod#3, Branchloft Pathway#12, Ignoble Hierarch#32, Kitchen Finks#34, Celes, Rune Knight#22, Carrion Feeder#19] hand=[Chord of Calling, Ranger of Eos, Branchloft Pathway] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310014 --game-index 13`
- **melira_pod** x54 -- T5 m1 `{land=Branchloft Pathway + cast:Chord of Calling(x2) + pod:Birthing Pod + sacoutlet:Carrion Feeder}`  
  keeps Llanowar Wastes untapped -- by paying pay1[Ignoble Hierarch#32:G Branchloft Pathway#15:G] ; pay2[Birds of Paradise#1:W Branchloft Pathway#12:G] ; pay3[(float only)]; the engine ended board=[Llanowar Wastes#38(T), Llanowar Wastes#39, Caves of Koilos#20, Birthing Pod#3(T), Branchloft Pathway#12(T), Kitchen Finks#34(T), Celes, Rune Knight#22(T), Carrion Feeder#19(T), Branchloft Pathway#15(T)(new), Voice of Resurgence#60(new), Bloodthrone Vampire#7(new)] hand=[Ranger of Eos] float=- life=17  
  board: board=[Llanowar Wastes#38, Birds of Paradise#1, Llanowar Wastes#39, Caves of Koilos#20, Birthing Pod#3, Branchloft Pathway#12, Ignoble Hierarch#32, Kitchen Finks#34, Celes, Rune Knight#22, Carrion Feeder#19] hand=[Chord of Calling, Ranger of Eos, Branchloft Pathway] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310014 --game-index 13`
- **melira_pod** x32 -- T5 m1 `{land=Darkbore Pathway + cast:Melira, Sylvok Outcast + pod:Birthing Pod + pod:Birthing Pod}`  
  keeps Birthing Pod untapped; keeps Darkbore Pathway untapped -- by paying pay1[Branchloft Pathway#12:G Ignoble Hierarch#31:B] ; pay2[Razorverge Thicket#50:W Razorverge Thicket#51:W] ; pay3[(no payment exists)]; the engine ended board=[Razorverge Thicket#50(T), Razorverge Thicket#51(T), Carrion Feeder#16, Branchloft Pathway#12(T), Ignoble Hierarch#31(T), Birthing Pod#3(T), Birthing Pod#4(T), Darkbore Pathway#27(T)(new), Melira, Sylvok Outcast#43(new)] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod] float=- life=10  
  board: board=[Razorverge Thicket#50, Razorverge Thicket#51, Carrion Feeder#16, Branchloft Pathway#12, Ignoble Hierarch#31, Birthing Pod#3, Birthing Pod#4, Recruiter of the Guard#55] hand=[Chord of Calling, Ravenous Chupacabra, Birthing Pod, Melira, Sylvok Outcast, Darkbore Pathway] float=- life=12  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310009 --game-index 8`
- **landfall_elementals** x31 -- T4 m1 `{land=Terramorphic Expanse + vial:Risen Reef + cast:Flamekin Harbinger + cast:Brushfire Elemental + act:Terramorphic Expanse(x1)}`  
  keeps Forest untapped -- by paying pay1[Smokebraider#48:*(Elemental-only)] ; pay2[Mountain#32:R] ; pay3[(float only)]; the engine ended board=[Forest#17(T), Aether Vial#1(T), Flamekin Harbinger#13, Mountain#32(T), Myriad Landscape#36, Akoum Hellhound#4, Smokebraider#48(T), Brushfire Elemental#10(new), Risen Reef#40(new), Forest#18(T)(new), Flamekin Harbinger#14(new), Mountain#33(T)(new)] hand=[Mossborn Hydra] float=- life=20  
  board: board=[Forest#17, Aether Vial#1, Flamekin Harbinger#13, Mountain#32, Myriad Landscape#36, Akoum Hellhound#4, Smokebraider#48] hand=[Risen Reef, Flamekin Harbinger, Terramorphic Expanse, Brushfire Elemental] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 7310003 --game-index 2`
- **landfall_elementals** x31 -- T4 m1 `{land=Terramorphic Expanse + vial:Risen Reef + cast:Flamekin Harbinger + cast:Brushfire Elemental}`  
  keeps Forest untapped -- by paying pay1[Mountain#32:R Smokebraider#48:*(Elemental-only)] ; pay2[(float only)]; the engine ended board=[Forest#17(T), Aether Vial#1(T), Flamekin Harbinger#13, Mountain#32(T), Myriad Landscape#36, Akoum Hellhound#4, Smokebraider#48(T), Brushfire Elemental#10(new), Terramorphic Expanse#53(new), Risen Reef#40(new), Forest#18(T)(new), Flamekin Harbinger#14(new)] hand=[Mossborn Hydra] float=- life=20  
  board: board=[Forest#17, Aether Vial#1, Flamekin Harbinger#13, Mountain#32, Myriad Landscape#36, Akoum Hellhound#4, Smokebraider#48] hand=[Risen Reef, Flamekin Harbinger, Terramorphic Expanse, Brushfire Elemental] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 7310003 --game-index 2`
- **melira_pod** x27 -- T5 m1 `{land=Branchloft Pathway + cast:Chord of Calling(x3) + pod:Birthing Pod}`  
  keeps Llanowar Wastes untapped -- by paying pay1[Llanowar Wastes#38:C Birds of Paradise#1:G Ignoble Hierarch#32:G] ; pay2[Branchloft Pathway#12:G Branchloft Pathway#15:G]; the engine ended board=[Llanowar Wastes#38(T), Birds of Paradise#1(T), Llanowar Wastes#39(T), Caves of Koilos#20, Birthing Pod#3(T), Branchloft Pathway#12(T), Kitchen Finks#34(T), Celes, Rune Knight#22(T), Carrion Feeder#19(T), Branchloft Pathway#15(T)(new), Kitchen Finks#37(new), Voice of Resurgence#60(new)] hand=[Ranger of Eos] float=- life=19  
  board: board=[Llanowar Wastes#38, Birds of Paradise#1, Llanowar Wastes#39, Caves of Koilos#20, Birthing Pod#3, Branchloft Pathway#12, Ignoble Hierarch#32, Kitchen Finks#34, Celes, Rune Knight#22, Carrion Feeder#19] hand=[Chord of Calling, Ranger of Eos, Branchloft Pathway] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310014 --game-index 13`
- **melira_pod** x27 -- T5 m1 `{land=Branchloft Pathway + cast:Chord of Calling(x3) + pod:Birthing Pod + sacoutlet:Carrion Feeder}`  
  keeps Llanowar Wastes untapped -- by paying pay1[Branchloft Pathway#12:G Ignoble Hierarch#32:B Branchloft Pathway#15:G] ; pay2[Llanowar Wastes#38:C Birds of Paradise#1:G] ; pay3[(float only)]; the engine ended board=[Llanowar Wastes#38(T), Llanowar Wastes#39(T), Caves of Koilos#20, Birthing Pod#3(T), Branchloft Pathway#12(T), Kitchen Finks#34(T), Celes, Rune Knight#22(T), Carrion Feeder#19(T), Branchloft Pathway#15(T)(new), Kitchen Finks#37(new), Voice of Resurgence#60(new)] hand=[Ranger of Eos] float=- life=19  
  board: board=[Llanowar Wastes#38, Birds of Paradise#1, Llanowar Wastes#39, Caves of Koilos#20, Birthing Pod#3, Branchloft Pathway#12, Ignoble Hierarch#32, Kitchen Finks#34, Celes, Rune Knight#22, Carrion Feeder#19] hand=[Chord of Calling, Ranger of Eos, Branchloft Pathway] float=- life=17  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=5 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310014 --game-index 13`
- **melira_pod** x26 -- T4 m1 `{no land + cast:Chord of Calling(x3) + sacoutlet:Carrion Feeder}`  
  keeps Blooming Marsh untapped -- by paying pay1[Birds of Paradise#1:W Slitherbore Pathway#26:G Branchloft Pathway#12:G] ; pay2[(float only)]; the engine ended board=[Blooming Marsh#8(T), Slitherbore Pathway#26(T), Carrion Feeder#16(T), Bloodthrone Vampire#7(T), Branchloft Pathway#12(T), Melira, Sylvok Outcast#42(T), Kitchen Finks#37(new)] hand=[Ravenous Chupacabra, Kitchen Finks] float=- life=22  
  board: board=[Blooming Marsh#8, Birds of Paradise#1, Slitherbore Pathway#26, Carrion Feeder#16, Bloodthrone Vampire#7, Branchloft Pathway#12, Melira, Sylvok Outcast#42] hand=[Ravenous Chupacabra, Chord of Calling, Kitchen Finks] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310002 --game-index 1`
- **melira_pod** x26 -- T4 m1 `{no land + cast:Chord of Calling(x3) + sacoutlet:Bloodthrone Vampire}`  
  keeps Blooming Marsh untapped -- by paying pay1[Birds of Paradise#1:W Slitherbore Pathway#26:G Branchloft Pathway#12:G] ; pay2[(float only)]; the engine ended board=[Blooming Marsh#8(T), Slitherbore Pathway#26(T), Carrion Feeder#16(T), Bloodthrone Vampire#7(T), Branchloft Pathway#12(T), Melira, Sylvok Outcast#42(T), Kitchen Finks#37(new)] hand=[Ravenous Chupacabra, Kitchen Finks] float=- life=22  
  board: board=[Blooming Marsh#8, Birds of Paradise#1, Slitherbore Pathway#26, Carrion Feeder#16, Bloodthrone Vampire#7, Branchloft Pathway#12, Melira, Sylvok Outcast#42] hand=[Ravenous Chupacabra, Chord of Calling, Kitchen Finks] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310002 --game-index 1`
- **melira_pod** x26 -- T4 m1 `{no land + cast:Chord of Calling(x3) + sacoutlet:Carrion Feeder + sacoutlet:Bloodthrone Vampire}`  
  keeps Blooming Marsh untapped -- by paying pay1[Birds of Paradise#1:W Slitherbore Pathway#26:G Branchloft Pathway#12:G] ; pay2[(float only)] ; pay3[(float only)]; the engine ended board=[Blooming Marsh#8(T), Slitherbore Pathway#26(T), Carrion Feeder#16(T), Bloodthrone Vampire#7(T), Branchloft Pathway#12(T), Melira, Sylvok Outcast#42(T), Kitchen Finks#37(new)] hand=[Ravenous Chupacabra, Kitchen Finks] float=- life=22  
  board: board=[Blooming Marsh#8, Birds of Paradise#1, Slitherbore Pathway#26, Carrion Feeder#16, Bloodthrone Vampire#7, Branchloft Pathway#12, Melira, Sylvok Outcast#42] hand=[Ravenous Chupacabra, Chord of Calling, Kitchen Finks] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Melira Pod/Melira Pod.cod' --profile 'decks/Melira Pod/Melira Pod.profile.json' --games 1 --seed 7310002 --game-index 1`
- **landfall_elementals** x26 -- T4 m1 `{land=Terramorphic Expanse + vial:Risen Reef + cast:Flamekin Harbinger + cast:Brushfire Elemental + act:Terramorphic Expanse(x1)}`  
  keeps Forest untapped -- by paying pay1[Mountain#32:R Smokebraider#48:*(Elemental-only)] ; pay2[(float only)] ; pay3[(float only)]; the engine ended board=[Forest#17(T), Aether Vial#1(T), Flamekin Harbinger#13, Mountain#32(T), Myriad Landscape#36, Akoum Hellhound#4, Smokebraider#48(T), Brushfire Elemental#10(new), Mountain#33(T)(new), Risen Reef#40(new), Myriad Landscape#39(T)(new), Flamekin Harbinger#14(new)] hand=[Mossborn Hydra] float=- life=20  
  board: board=[Forest#17, Aether Vial#1, Flamekin Harbinger#13, Mountain#32, Myriad Landscape#36, Akoum Hellhound#4, Smokebraider#48] hand=[Risen Reef, Flamekin Harbinger, Terramorphic Expanse, Brushfire Elemental] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 7310003 --game-index 2`
- **landfall_elementals** x26 -- T4 m1 `{land=Terramorphic Expanse + vial:Risen Reef + cast:Flamekin Harbinger + cast:Brushfire Elemental + act:Terramorphic Expanse(x1)}`  
  keeps Forest untapped -- by paying pay1[Mountain#32:R Smokebraider#48:*(Elemental-only)] ; pay2[(float only)]; the engine ended board=[Forest#17(T), Aether Vial#1(T), Flamekin Harbinger#13, Mountain#32(T), Myriad Landscape#36, Akoum Hellhound#4, Smokebraider#48(T), Brushfire Elemental#10(new), Terramorphic Expanse#53(new), Risen Reef#40(new), Forest#18(T)(new), Flamekin Harbinger#14(new)] hand=[Mossborn Hydra] float=- life=20  
  board: board=[Forest#17, Aether Vial#1, Flamekin Harbinger#13, Mountain#32, Myriad Landscape#36, Akoum Hellhound#4, Smokebraider#48] hand=[Risen Reef, Flamekin Harbinger, Terramorphic Expanse, Brushfire Elemental] float=- life=20  
  repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 build/Release/mtg 'decks/Landfall Elementals/Landfall Elementals.cod' --profile 'decks/Landfall Elementals/Landfall Elementals.profile.json' --games 1 --seed 7310003 --game-index 2`
- ... 557 more signatures in flags.jsonl

