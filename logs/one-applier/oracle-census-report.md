# Mana-oracle census: one-applier vs the old executor (2026-12-23)

Paired census at `MTG_MANA_ORACLE=2` (`scripts/mana_oracle.py`, seed 7310001, `--no-identity`).

- **Base arm:** the census-base build. It is the one-applier's merge-base `c38d98e1f` plus the oracle commits, in worktree `oa-base`.
- **oa arm:** the one-applier build. Its source is identical to the landed `f5d834e63` minus the rebase.
- **Games:** the light decks play 40 games per deck, the heavy decks 20.
- **Decks:** 48 in total, in three sets:
  - 23 light decks;
  - 11 heavy decks, where the base arm's first heavy run finished;
  - 17 heavy decks, rerun at 14 threads after the 30 GB cap stopped the first base run.
- **Where the results are:** comparisons in `build/scratch/oa-census/cmp/{cmp23,cmp-heavy11,cmp-heavy17,residuals-all}.txt`.

## Result: the one-applier adds no oracle finding in any deck or class

Every class total is equal or lower on the oa arm. The changes are all reductions in dominated or covered findings:

| set | changed classes (base -> oa) |
|---|---|
| 23 light | Worldfire DOMINATED-LAND 42 -> 37 |
| 11 heavy | Dragonstorm DOMINATED-LAND 117 -> 96; Hinata DROP-COVERED 44 -> 45, PHANTOM 75 -> 74, UNMODELED 196 -> 192 |
| 17 heavy | EDF DOMINATED-LAND 112 -> 108; Morph DOMINATED-CREATURE 8 -> 7; Niv DOMINATED-LAND 252 -> 235, DROP-COVERED 63 -> 45; Shadowborn DOMINATED-LAND 4 -> 0; Walls DOMINATED-LAND 184 -> 174 |

Hinata's single DROP-COVERED +1 is a moved game, not a new finding class.

## Residuals on the oa arm (48 decks, deduplicated)

These classes are what the next redesign step works from.

| class | count | top decks |
|---|---:|---|
| DOMINATED-LIFE | 10,496 | Melira Pod 10,064; EDF 231; Selesnya Lifegain 68 |
| DOMINATED-LAND | 9,202 | Wellwisher Elves 1,303; Cyclone 997; Jumbo Cactuar 939; Elves 803 |
| PHANTOM | 7,245 | Cyclone 3,027; Worldfire 1,066; Beasts 654; 1-Drop Burn 392 |
| DROP-COVERED | 6,075 | Cyclone 1,647; Mill 1,638; Merfolk Turns 1,086 |
| CAPPED-DECISION | 4,959 | Blood Sun 3,600; Snow 717; EDF 516 |
| UNMODELED | 3,129 | EDF 1,352; Galadriel 881; Creature Giving 315 |
| CONTINUATION-DIFFERS | 1,700 | Cyclone 994; Elves 373; Wellwisher Elves 149 |
| CAPPED | 812 | Blood Sun 463; Coin Flip 216 |
| ORACLE-GAP | 319 | Melira Pod 251; Cyclone 40 |
| DOMINATED-CREATURE | 315 | Elves 123; Boars 45; Stompy Surprise 40; Selesnya 36 |
| ENUM-GAP | 302 | Accomplished Alchemist 117; Mirrorwing 61; Storage Lands 46; Coin Flip 18 |
| HIDDEN-INFO | 133 | Wellwisher Elves 92; Elves 23 |
| APPLY-DROP | 78 | Stompy Surprise 35; Bruna 8; Five Colour 8; Elves 7 |
| APPLY-DROP-ORDER | 57 | Shades 18; Elves 14; Walls 14 |
| DOMINATED-HASTE | 32 | Niv-Mizzet Combo 32 |
| DOMINATED-OTHER | 12 | EDF 12 |

## What this means for the redesign

- **Payability classes.** PHANTOM, ENUM-GAP, APPLY-DROP and APPLY-DROP-ORDER are the classes where the enumerator's payability gates and the payer disagree. That is the target of the proposed single payability description (the enumerator asks the payer).
- **DOMINATED-CREATURE.** These findings are concentrated in the creature-mana decks. That is the target of the proposed expected-use rank inside native.
- **DOMINATED-LIFE.** It is almost entirely Melira Pod (persist and lifegain loops), and is a separate question.
- **Capped classes.** CAPPED and CAPPED-DECISION are oracle-side limits (Blood Sun, Snow), not engine findings.
