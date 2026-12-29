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
* **Unpredictable Cyclone's remaining ~900 flags**: root-caused in section 7 (oracle hindsight across a mid-line
  draw); the reveal-point rule removes them.
* **Blood Sun's City of Brass flags** are life ranking, which belongs to the payer-life agent
  (wip/payer-life-20261227).
* Adoption: fix 1 is a sound fold that changes no game outcome on 2,640 held-out games and costs about +0.3% units on
  the two decks it reaches. Fix 2 is checker-only. Both are DEFAULT ON on this branch. Fix 1 is a play change, so
  landing it needs accepted smoke/regression GT for Jumbo Cactuar / Green Stompy (if they are in the suite).

## 7. Unpredictable Cyclone root cause and the reveal-point rule (2026-12-28, second agent)

**Verdict: an oracle false positive of the second NC shape, not a payer over-tap.** Step-by-step comparison of the
engine's traced payments (`MTG_PAYRANK_TRACE=1`, `t6/err`, `t7/err`) with the oracle's `pay1..payN`:

* seed 7310040 gi39 T4 `{no land + cast:Ponder + dig:Curator}` (358 of Cyclone's ~931 light lines). Engine: Ponder off
  Island#20; Ponder draws Brainstorm; the continuation casts Brainstorm off Island#19; Curator's cycle `{U}` off
  Steam Vents fed into Cascade Bluffs (`{U}{U}`, one `{U}` floating). Oracle: Ponder off Island#19 fed into Bluffs
  (`{U}{U}`), the spare `{U}` floated THROUGH Ponder's draw and spent on Brainstorm, the cycle off Steam Vents, so
  Island#20 stays up. That trade (an Island and Bluffs for one floating `{U}`) is good only because the draw was a
  one-mana blue spell: hindsight about the revealed card. The honest alternative (the cycle off Steam Vents alone,
  Bluffs kept) was already set aside by fix 2, since Bluffs cannot re-make the `{U}`.
* seed 7310007 gi6 T4 `{land=Myriad Landscape + dig:Unpredictable Cyclone}`: engine cycles off Island + Island, draws
  Ponder, pays Ponder off Steam Vents + Bluffs; oracle cycles off Bluffs:C + Island and pays Ponder off the other
  Island. Before the cycle's draw neither board covers the other ({Steam Vents, Bluffs} vs {Island, Steam Vents});
  the drawn Ponder decides it.
* seed 7310004 gi3 T5 (Ponder + Ponder + dig), seed 7310008 gi7 T5 (Brainstorm then Landscape + Curator), seed 7310007
  gi6 T5 (Long-Term Plans): the same shape, a Bluffs feed made before a draw and spent on what the draw revealed.
* The engine's own floats (a `{U}` left by a Bluffs feed before a cycle or a cantrip) are a tie, not a defect: the
  float can pay a revealed one-drop or a Curator cycle that the kept Bluffs (`{C}` only) cannot, and the Bluffs keeps
  its `{C}` for later phases. Neither dominates under NC.

**Fix: MTG_ORACLE_DOM_REVEAL_POINT** (oracle, checker-only, DEFAULT ON; =0 the verdict as before). A payment made before
a mid-line draw or reveal is judged at the first board the revealed cards can influence:

* `RevealTrack` (ManaOracle.h): armed on one apply's board. The payer's outermost payment entry
  (`TapForCostSharedCore`, before the oracle hook dispatch) and the two tap-ahead sites report each payment request on
  that board (`NoteRevealPay`, a null-pointer test elsewhere: play is unchanged). A request made after the line drew
  (`cards_drawn_this_turn` rose) or took cards off the top (`TopTakenSet`, which ignores searches) since the previous
  request records the board as it stands. Nothing is recorded before the first payment.
* `EngineApply` records the engine line's reveal points (`EngineReal::reveal_pts`). A candidate that strictly
  dominates at the end is replayed with the same tracker (`ReplayScriptRevealPoints`). It DOMINATES only if it meets
  the same number of reveal points and, at each one, stands on the same battlefield (same order, same library size
  and draw count) and covers the engine's board there, floating pools included, by tapping what it kept up
  (`ReachesByTapping`, the refine's float test). Otherwise it still COVERS (no gap); it is no strictly better payment.
  The candidate's later payments then differ only in what the revealed cards let both sides see.
* The oracle reads no payer code: the tracker is a board snapshot at each payment request, and the comparison is the
  oracle's own cover test. Fix 2 (end-of-line float) is unchanged and runs first.
* Unit test: `test_mana_oracle.cpp` "reveal points record the first payment board after a draw, not after a search".
  Its first version modelled a search as a bare middle-card erase without the shuffle; TopTakenSet's wrap test (by
  design) reads an unshuffled library that lost a card as top-taken, so Windows CI (run 52213970178) failed the last
  CHECK. The test now shuffles after the search, as every search does. Linux, 4a5ed4198 build: `mtg-test -tc="*reveal point*,*oracle*,*refine*"` 77 test cases passed, 0 failed (111,363 assertions).

## 8. The next DOMINATED-LAND decks after fixes 1+2 (classification, light/heavy census 12-28 `pr-new-*`)

Samples are the top distinct decisions per deck (`build/scratch/payer-rank/sample.py`), traced where noted
(`t8`, `t9`, `t10`: `MTG_PAYRANK_TRACE=1 MTG_TAPDBG=1`). No clean single-payment payer fix was found among them, so no
payer change was made in this round.

| deck | lines / distinct | mechanism | kind |
|---|---|---|---|
| melira_pod | 568 / 67 | Birthing Pod / Chord of Calling victims: the oracle taps Ignoble Hierarch / Birds for mana before the Pod or Chord sacrifices or convokes them later in the line | line-doomed victims (open item 1) |
| beasts | 511 / 134 | Stomping Ground under two or three Utopia Sprawls (3-4 mana per tap). Single payment, traced (s7310022 T3/T4, companion fee `{3}`): the greedy taps Forest#12, then Stomping Ground for `{R}`, and floats `{R}`; Stomping Ground alone pays exactly. The refine finds it and refuses: the released Forest cannot re-make the `{R}`, and nothing in the rest of the line spends red. Most other lines are cross-cast (Kaheera cast off three Forests, then the fee off Stomping Ground's burst with `{G}` floating). | (a) payer, but line-informed: see below |
| stompy_surprise | 432 / 51 | Natural Order's later victims | line-doomed victims (open item 1) |
| wellwisher_elves / elves | 413 / 153, 249 / 84 | scaled producers tapped late | scaled-producer timing (open item 2) |
| jumbo_cactuar | 376 / 57 | after fix 1: Arbor Elf / producers fetched mid-line by Green Sun's Zenith or Tooth and Nail, used by later casts | cross-cast ordering (line-level) |
| accomplished_alchemist | 206 / 81 | Seedcradle Witch (paid untapper) + Alchemist's burst across casts | line-level; the paid-untapper cover already handles the per-source case |
| five_colour | 139 / 34 | Ancient Cornucopia + Mana Cannons + Garth: keep-floating across three casts | cross-cast ordering |
| coin_flip | 122 / 66 | traced (s7310005 T3 Gamble): Gamble is paid with one Mountain (correct); the continuation then taps Forbidden Orchard (a deliberate tap, `{R}` floating unused). The oracle pays Gamble with the Orchard and keeps the Mountain. | line-level / continuation-chosen (c) |
| blood_sun | 266 / 116 | City of Brass where the Lotus sources sufficed | life ranking, payer-life agent |

**The Beasts single-payment case is a real over-tap whose fix needs the line.** Mid-phase, `{R}` floating plus an
untapped Forest is not dominated by two untapped Forests: Contested Cliffs (`{R}{G}`, `{T}`) needs the red. The
oracle calls it dominated only because the END board drops the float. So the refine is right to refuse without line
knowledge. A sound fix is "at the line's LAST payment (nothing left in the line's bill, no activation still to pay,
no unseen opener), a float the line can no longer spend is worth nothing", which lets the refine release the Forest.
It is not built: `g_line_unpaid_cost` holds activations only under a joint prepay (`ManaPayment.h`), so "the hold is
empty" does not prove the line is done (a later `act:Contested Cliffs` would lose its red: APPLY-DROP). It needs an
explicit "final payment of the line" signal from both apply worlds (TurnSolver's apply_one and the executor, in
lockstep), which is a line-level change with lockstep risk. Recorded as open item 3 below.

### Measurements (binary `mtg.rp` = 1062d5c18)

* **Play is unchanged** (the rule is checker-only): Jumbo Cactuar, Unpredictable Cyclone, Green Stompy x 20 (seed
  8700001, max_turns 8), `mtg.rb` (1f2e7722a) vs `mtg.rp`: digests and units IDENTICAL on all three
  (`build/scratch/payer-rank/rp/id.{old,new}.out`).
* **Cyclone census** (light corpus args: 40 games, seed 7310001, `--no-identity`, `rp/` lane run at 2 threads):
  DOMINATED-LAND **931 -> 80** (80 distinct plans -> 10). Every other class identical (APPLY-DROP-ORDER 8,
  CONTINUATION-DIFFERS 994, DROP-COVERED 1637, ENUM-GAP 8, HIDDEN-INFO 5, ORACLE-GAP 40, PHANTOM 3025). The reveal-point
  rule set aside 4,565 candidates; fix 2 set aside 3,874. No new class. The rule-OFF arm on the same binary
  (`pr-rp0-cyc`) has DOMINATED-LAND 931 and every other class equal to the ON arm, so the drop is the rule alone.
* The 80 left (10 decisions) all hold `act:Myriad Landscape` between a cantrip's draw and Cyclone's cycle: the candidate
  differs from the engine only after the first reveal and covers it at each reveal point, so they are judged as
  dominances made with the same knowledge. Not examined further (they may be a real Bluffs-feed ranking question on the
  Landscape's `{2}`).
