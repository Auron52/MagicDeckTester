# Payer rank: the oracle's DOMINATED-LAND class (2026-12-27/28)

Branch `wip/payer-rank-20261227`, based on batch 9 ("Payer strands", local `batch9-20261227` = 7dfdbe76b; batch 9 had not
landed on origin/phase-1-2-deck-analyzer by the time this was written, so no rebase was done). Scratch:
`/workspaces/MagicDeckTester/build/scratch/payer-rank/`.

## 1. What DOMINATED-LAND is

`ManaOracle.cpp` AuditPlan's DOMINATED verdict: the engine fully realised a menu plan, and an oracle realisation of the
same line with the same CoreKey ends with resources that strictly cover the engine's (END boards, floating pools
dropped, since the plan is the whole main phase). When the extra resource is an untapped non-creature permanent, the class
is DOMINATED-LAND. It is a quiet class: counted and printed at level 2, never a MISS. In practice it means the engine
paid a line with more lands than an equivalent payment needed. It only matters for play if the land that could have
stayed up would have paid for something later in the turn.

The census flags repeat heavily: 12-27's 7,821 flags were 1,961 distinct (deck, seed, turn, phase, plan, board).

## 2. Classification

First pass: a heuristic bucketer (`logs/payer-rank/classify.py`, rows from `flags.jsonl`) over the 12-27 census.
Second pass: the mechanisms, read from payment traces (`MTG_PAYRANK_TRACE=1` with `MTG_MANA_ORACLE=2`, 16 games picked
across the top decks, `build/scratch/payer-rank/t2/err`). Each trace prints every outermost payment of the oracle's
engine apply: bill, taps, float before and after.

| bucket (heuristic) | 12-27 flags | mechanism found in the traces | kind |
|---|---|---|---|
| D float-overpay | 3,357 | Jumbo Cactuar (931): the greedy over-taps around an Arbor Elf, e.g. `{5}{G}{G}` paid with Forest x4 + Elf, `{G}{G}` floating. The refine found the cheaper subset and then refused it under the untapper no-trade rule. | **(a) payer defect, FIXED** |
| | | Wellwisher / Elves (about 280 + 226): a scaled producer (Elvish Archdruid, Priest) is tapped late in a cast-by-cast payment, after Forests already paid the early casts. Its burst then floats `{G}{G}{G}` away. A cross-cast ordering, not a single-payment refine. | (a) payer ranking, open |
| | | Beasts (432), Blood Sun (302), five_colour (139): Nykthos / Lotus Field shapes. Blood Sun's are mostly City of Brass paying where the Lotus sources sufficed, which is LIFE ranking and belongs to the payer-life agent. | (a)/(life), not touched |
| B float-across-draw | 1,070 | Unpredictable Cyclone (972): Cascade Bluffs fed for `{U}{U}` to cycle Curator, with a `{U}` floated for the card it draws (DIG_FLOAT_HAND_DEMAND). The oracle judges that float with the drawn card in hand. | **(b) oracle FP under NC, FIXED where the oracle cannot re-make the float** |
| C oracle taps a leaving permanent | 1,320 | Stompy Surprise (337): Natural Order's victims for a LATER cast in the line are not tapped for mana first (the current cast's victim already ranks -1000). Melira Pod (495): Chord / Birthing Pod victims picked by the continuation. Mill (176): Oboro self-bounce. | (a) payer ranking (line-doomed victims), open; Melira's victims are (c) continuation-chosen |
| E no-float other | 1,181 | Landfall Elementals (398): Smokebraider's Elemental-only pair kept up while lands pay Risen Reef, then spent on a card Reef's trigger revealed. Hindsight about the revealed card, plus an attack hold that turns out moot. | (b) NC hindsight + (c), mostly removed by the draw extension of the reveal rule |
| A pretap for skipped cast | 881 | The batch prepay pays for a cast the line later skips (the Rancor target exiled by Path, Surgical with no target). Mostly noise plans. | (c) |

So the large real payer defect was Jumbo's refused refine. The largest oracle false positive was Cyclone's and Landfall
Elementals' hindsight about drawn or revealed cards. The rest are line-level orderings (scaled producers, line-doomed
victims) that a per-payment refine cannot fix. Section 6 covers those.

## 3. Fixes (commits 01d5dd1f8 and 5509ac375)

1. **MTG_PAY_REFINE_ATWILL** (payer, DEFAULT ON). The refine's no-trade rule ("keep the engine's float where a
   same-phase untapper lives") protects an untap a line can make after the payment. Arbor Elf and Voyaging Satyr are
   priced as a mana face: "untap target Forest" is the Forest's yield, tapped inside the same payment. Such an untap
   never happens on its own, so where they are the deck's only untappers the rule protects nothing. They are now stamped
   as bit 15 of `deck_untap_cover` (`src/core/UntapCover.h`), and `RefineNoTrade` lifts the rule. Triple Triad's owned
   untapper model (`triad_rules_observable`) keeps the rule. `RefineUntapCover` masks the bit, so the paid-untapper
   cover reads exactly as before.
   * An earlier draft also lifted the rule for the separately activated untappers (Wirewood Lodge, Staff, Galvanic
     Alchemist, Crab Umbra). It was withdrawn before any measurement. Under Lodge, a line can over-tap an Archdruid and
     then untap it for `{G}`, which leaves the Archdruid up plus `{G}{G}`. That case is
     `test_pay_refine.cpp` "a released source whose float exceeds the untap's cost keeps the untapper rule", and the
     12-25 paid-untapper cover already handles it per source.
2. **MTG_ORACLE_DOM_REVEAL_FLOAT** (oracle, checker-only, DEFAULT ON). If the engine's line drew a card (the active
   player's `cards_drawn_this_turn` rose) or took cards off the top (`TopTakenSet`, factored out of `TapsHiddenCard`),
   and ended with mana floating, then an oracle candidate DOMINATES only if it has the same battlefield order, re-makes
   the engine's float from the sources it kept (`ReachesByTapping`), and does not tap a card the line took off the top
   (`TapsHiddenCard`). A candidate that fails still COVERS, so there is no gap. The draw-counter test catches cycling
   after Myriad Landscape's shuffling search, where the library order says nothing.
3. **MTG_PAYRANK_TRACE** (diagnostic, default off): the trace used in section 2.
4. Census tags on every DOMINATED detail: `[lib-N]` (library shrink over the line) and `[hidden-tap <card>]`.

Unit tests (`test/unit/test_pay_refine.cpp`): the stamp test now checks the face bit (Arbor Elf alone, Arbor + Satyr,
Arbor + Cloud of Faeries, Satyr + Seedcradle Witch). The EDF no-trade test now checks that the face bit trades and that
the Triad flag keeps the rule. See section 5 for the run.

## 4. Measurements

### Play A/B (held-out seed 8700001, play settings, max_turns 8, MTG_PGO=0, one binary, base arm `MTG_PAY_REFINE_ATWILL=0`)

Screen, 51 decks x 40 games: **every deck identical in outcome** (2,040 games: faster 0, slower 0, net +0). Units are
identical on 50 decks. jumbo_cactuar is +0.48%, the one deck whose play moved. Total units +0.001%.

Movers at 300 (the decks the face bit reaches: Jumbo Cactuar, Green Stompy):

| deck | games | faster | slower | net | units |
|---|---|---|---|---|---|
| green_stompy | 300 | 0 | 0 | +0 | +0.24% |
| jumbo_cactuar | 300 | 0 | 0 | +0 | +0.33% |

No game is slower, so no d8 b0 recovery checks were owed. The CPU columns in `ab/scr.cmp` vary from -10% to +18% on
decks whose play and units are identical, so they are box noise. The deterministic units are the work measure. The
other untapper decks do not move by construction: Accomplished Alchemist holds paid and coupled untappers, and Triple
Triad keeps the rule.

### Census (same corpus and args as census1227: light 23 x 40, heavy 28 x 20, seed 7310001, `--no-identity`; base arm = same binary with both fixes off)

Flag lines. The new arm is the final binary (fix 1 + 2 + hidden-tap). Light decisions are 7,948 in both arms.

| class | light base | light new | heavy base | heavy new |
|---|---|---|---|---|
| **DOMINATED-LAND** | 4,260 | **3,371** | 2,008 | **1,591** |
| DOMINATED-CREATURE | 143 | 147 | 21 | 22 |
| DOMINATED-LIFE | 92 | 89 | 10,172 | 10,116 |
| APPLY-DROP / -ORDER | 6 / 30 | 6 / 30 | 0 / 2 | 0 / 2 |
| ENUM-GAP | 145 | 145 | 134 | 134 |
| ORACLE-GAP | 62 | 62 | 0 | 0 |
| HIDDEN-INFO | 123 | 123 | 12 | 12 |
| UNMODELED | 523 | 523 | 879 | 875 |
| PHANTOM / CONTINUATION-DIFFERS / DROP-COVERED | unchanged | | 291 -> 291 DROP-COVERED | |

DOMINATED-LAND 6,268 -> 4,962 (-1,306, -21%). Per deck: jumbo_cactuar 939 -> 376 (fix 1), landfall_elementals
398 -> 121, hinata 53 -> 21, treasure_hunt 87 -> 14, blood_sun 349 -> 266, elves 370 -> 249, wellwisher_elves
449 -> 413, unpredictable_cyclone 997 -> 931, accomplished_alchemist 229 -> 206, dragons 62 -> 50, mirrorwing_dragon
20 -> 4 (fix 2). The reveal rule set aside 2,945 candidates on the light corpus.

**No new flag class.** The one per-deck appearance is mirrorwing_dragon DOMINATED-CREATURE 0 -> 8 (two plans). The reveal rule
removed the land candidate, and the candidate left keeps an Ignoble Hierarch (an exalted attacker) up and can re-make
the engine's `{R}` float. That is a legitimate dominance, earlier reported under the land candidate. It is the one
extra MISS on light (416 -> 417). An intermediate run had 16 of these. 8 tapped a Forest that Oracle's Restoration took
off the top, and the hidden-tap test now rejects those.

The reveal rule sits in the shared DOMINATED verdict, so it also thins DOMINATED-LIFE (landfall_elementals 56 -> 10, blood_sun
24 -> 15; checker only, no payer life-ranking code touched). The heavy CAPPED / CAPPED-DECISION differences (blood_sun
CAPPED 109 vs 65, and 76 on a repeat of the new arm) are the oracle's board-memory budget, which varies run to run, as
batch 9 also reported.

Outputs: `logs/mana_oracle/pr-{base,new}-{light,heavy}/` (worktree, gitignored), comparison
`build/scratch/payer-rank/cen/cmp.txt`.

## 5. Unit tests

`mtg-test -tc="*refine*,*untap*,*Untap*,*cover*"` on the 01d5dd1f8 build: 261 test cases passed, 0 failed (73,288 assertions). The full
unit suite was not run; that is the overnight tier's job.

## 6. Open items (for the parent / USER)

* **Line-level payer ranking, not done.** The USER rule is "the mana system NEVER adds branches", so both of these
  would be ranking changes informed by the line, never searched alternatives.
  1. Line-doomed victims: a creature that a LATER cast in the same line sacrifices (Natural Order's second copy,
     Carrion Feeder, Birthing Pod) should pay first, like the current cast's victim does. The victim is chosen when that
     later cast happens, so the prepay would need the line to declare it (a demand), or a scope beside
     PlanSourceReserveScope / CastSectionUnlock. Both carry lockstep risk. Stompy Surprise's 337 flags are this. The
     play consequence is small: the land kept up usually has nothing left to pay for.
  2. Scaled-producer timing across casts (Wellwisher, Elves): tap the Archdruid or Priest first and pay later casts
     from its burst, rather than spending Forests on the early casts.
* **Unpredictable Cyclone's remaining ~900 flags** keep the engine's float AND an extra land, so they pass the reveal
  rule. They look like a Cascade Bluffs (filter land) over-tap in the continuation, but are not root-caused.
* **Blood Sun's City of Brass flags** are life ranking, which belongs to the payer-life agent
  (wip/payer-life-20261227).
* Adoption: fix 1 is a sound fold that changes no game outcome on 2,640 held-out games and costs about +0.3% units on
  the two decks it reaches. Fix 2 is checker-only. Both are DEFAULT ON on this branch. Fix 1 is a play change, so
  landing it needs accepted smoke/regression GT for Jumbo Cactuar / Green Stompy (if they are in the suite).
