# Mana-oracle census re-run, 2026-12-27 (landed tip edc05f5e1, HEAD:src 66510f31)

Same corpus as the 12-23 one-applier (oa) arm: seed 7310001, --no-identity; 23 light decks x 40 games (old: oa-census-oa restricted to these decks), 28 heavy decks x 20 (old: oa-heavy-oa). Binary sha256 e8b6f072..., MTG_PGO=0. Runs: logs/mana_oracle/census1227-{light,heavy}/. Old -> new class totals and per-deck changes:

## Light (23 decks)
```
  APPLY-DROP                 59 ->     29
  APPLY-DROP-ORDER           23 ->     37
  CAPPED                      0 ->      0
  CAPPED-DECISION             1 ->      1
  CONTINUATION-DIFFERS     1594 ->   1639
  DOMINATED-CREATURE        280 ->    144
  DOMINATED-LAND           5654 ->   4263
  DOMINATED-LIFE            110 ->     92
  DROP-COVERED             2529 ->   2613
  ENUM-GAP                  153 ->    145
  HIDDEN-INFO               121 ->    123
  ORACLE-GAP                 65 ->     72
  PHANTOM                  6158 ->   6041
  UNMODELED                 430 ->    523
decisions 7954 -> 7948
  beasts: APPLY-DROP 0->6, APPLY-DROP-ORDER 0->2, CONTINUATION-DIFFERS 5->24, PHANTOM 654->658
  boars: DOMINATED-CREATURE 45->34
  bruna: PHANTOM 71->38
  creature_giving: DOMINATED-LAND 8->13
  elves: APPLY-DROP 7->0, APPLY-DROP-ORDER 14->17, CONTINUATION-DIFFERS 373->382, DOMINATED-CREATURE 123->37, DOMINATED-LAND 803->369, DROP-COVERED 392->441, ENUM-GAP 16->7, HIDDEN-INFO 23->25, PHANTOM 224->210, UNMODELED 51->85
  keep_mana: DOMINATED-LAND 54->47
  mirrorwing_dragon: DOMINATED-LAND 30->20
  selesnya_lifegain: APPLY-DROP 5->0, APPLY-DROP-ORDER 1->3, CONTINUATION-DIFFERS 28->29, DOMINATED-CREATURE 36->14, DOMINATED-LAND 137->74, DOMINATED-LIFE 68->50, PHANTOM 14->9
  stompy_surprise: APPLY-DROP 35->9, DOMINATED-LAND 441->432, DROP-COVERED 28->24
  storage_lands: DOMINATED-LAND 50->32
  stuffy_doll: DOMINATED-LAND 37->31, DROP-COVERED 1->3, ENUM-GAP 0->1
  treasure_hunt: PHANTOM 9->0
  unpredictable_cyclone: APPLY-DROP 4->6, APPLY-DROP-ORDER 8->15, CONTINUATION-DIFFERS 994->986, DOMINATED-LAND 997->1002, DROP-COVERED 1647->1684, PHANTOM 3027->2967
  wellwisher_elves: CONTINUATION-DIFFERS 149->171, DOMINATED-CREATURE 27->10, DOMINATED-LAND 1303->449, ORACLE-GAP 0->7, UNMODELED 51->110
  worldfire: CONTINUATION-DIFFERS 22->24
```

## Heavy (28 decks)
```
  APPLY-DROP                 19 ->     18
  APPLY-DROP-ORDER           34 ->     34
  CAPPED                    812 ->    824
  CAPPED-DECISION          4958 ->   5281
  CONTINUATION-DIFFERS      106 ->    105
  DOMINATED-CREATURE         35 ->     30
  DOMINATED-HASTE            32 ->     16
  DOMINATED-LAND           3548 ->   3558
  DOMINATED-LIFE          10386 ->  10400
  DOMINATED-OTHER            12 ->     26
  DROP-COVERED             3546 ->   3531
  ENUM-GAP                  149 ->    147
  HIDDEN-INFO                12 ->     12
  ORACLE-GAP                254 ->    254
  PHANTOM                  1087 ->   1066
  UNMODELED                2699 ->   2715
decisions 5171 -> 5172
  accomplished_alchemist: APPLY-DROP 1->0, CAPPED-DECISION 102->115, DOMINATED-CREATURE 11->9, DOMINATED-LAND 222->230, DROP-COVERED 0->4, ENUM-GAP 117->115
  blood_sun: CONTINUATION-DIFFERS 0->2, DOMINATED-LIFE 26->24
  eldrazi_displacer_flicker: APPLY-DROP 1->0, CAPPED 54->68, CAPPED-DECISION 516->826, DOMINATED-LAND 108->110, DOMINATED-LIFE 231->241, DOMINATED-OTHER 12->26, DROP-COVERED 93->84, PHANTOM 161->142, UNMODELED 1352->1369
  five_colour: APPLY-DROP 8->7
  hinata: DOMINATED-LAND 51->53, DROP-COVERED 45->47, PHANTOM 74->75, UNMODELED 192->191
  maze_s_end: DOMINATED-LAND 157->155, DOMINATED-LIFE 8->14
  nivmizzetcombo: APPLY-DROP 5->7, CAPPED 2->0, CONTINUATION-DIFFERS 6->3, DOMINATED-HASTE 32->16, DOMINATED-LAND 235->236, DROP-COVERED 45->33, PHANTOM 51->48
  walls: DOMINATED-CREATURE 5->2, DOMINATED-LAND 174->173
```
