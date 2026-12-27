# duel-landchoice: set6 fix A (land choice), 2026-12-26

Branch `wip/duel-landchoice` (off `origin/wip/ctl-int9` 5ee326efe). Shortlist row A of
`logs/duel/set6-review/SHORTLIST.md`.

## Item 1: basics against burn (USER rule)

USER ruling 2026-12-26, verbatim: *"Yes, against burn we should be using basics whenever possible. (as long as it
doesn't mess up our mana)"*.

### Root causes (base 5ee326efe)

* **Cyclone's Scalding Tarn** (legacy immediate fetch): `CycloneProvider::FetchSearchCandidates` cut the list to the
  doctrine's top pick (Steam Vents, plus Xander's Lounge) BEFORE `DuelFetchTargets`, so no basic ever reached the
  ruled prune. Seq 29's Lounge came from rule (a)/(c) "most colours".
* **EE's end-step crack**: rule (a) (off turn) keeps the most-colours land, Temple Garden.
* **Land drops**: nothing preferred a basic. A no-win plateau tie fell to the plan order: Steam Vents over Mountain,
  Myriad Landscape over Mountain.
* **Shock lands' life**: in a duel, pay vs tapped is already a searched pair (`[rad]` / `[no-rad]` root variants;
  DuelLandTimingFold keeps the paid variant only with lines that use the mana). The duel objective does not price the
  2 life (that is the winprob agent's area), so against burn a paid shock is chosen whenever a tie falls that way.
  Not changed here: reported.

### Fix (provider-side, RESTRICT / ORDER only)

`OpponentProfile::punishes_nonbasics` (`DeriveOpponentProfile`: any mainboard card with
`damage_per_nonbasic_land > 0`, i.e. Price of Progress; card data, never deck names). Live on a duel side's real
decisions (`duelhook::t_land_life`) behind `MTG_DUEL_BASICS_VS_PUNISHER` (heurarm `DUEL_BASICS_VS_PUNISHER`,
DEFAULT ON, USER-agreed rule).

"Doesn't mess up our mana" is `duelprov::LandNeedScore`: 4 x the maximum matching of the hand's nonland coloured
pips (hybrid = either colour) against our mana sources plus the candidate (one pip per source; a battlefield fetch
makes no mana), + 2 x the hand's distinct colour demands some source meets, + 1 for a land Aura's missing host
subtype (Utopia Sprawl's Forest); all of that x 8, + a tie-break (0-7): the most-short colour the candidate makes
(the hand's single-colour pips of that colour minus the sources already in play). A basic is preferred only when its
score is at least the nonbasic's.

Refinement after the first re-run (206d75640): the END-OF-TURN crack scores each target with next turn's land drop
added (`LandNeedScoreNext`: the best single land in hand as one more source; a fetch in hand counts as the basic types
it finds). EE-MBurn game 0's end step: no lands in play, hand Opalescence x2, Sterling Grove, a second Windswept Heath.
On the target alone Temple Garden outscored both basics (10 vs 8/6), so the rule left Temple Garden. With the Heath in
hand as next turn's W-or-G source all three tie, and the basic is kept. On our own turn (the mana is needed now) the
dual still wins that comparison.

* Land drop: `DuelBase::LandPlayOffered` refuses a nonbasic, non-fetch, non-land-search land while a basic in hand
  scores at least as high (`BasicDominatesLandDrop`). `GreedyLandHonoursOffer` is true against a punisher, so the
  playout's greedy drop honours it.
* Fetch targets: `RuledFetchPrune(..., basics_first)` keeps the best-scoring basic first (`KeepBestBasic`, on our
  turn or theirs); `DuelBase::FetchSearchCandidates` adds back the basics a goldfish doctrine cut (Cyclone's Tarn).
  Under COLOUR NEED (`MTG_DUEL_COLOUR_NEED`, default off) the same `KeepBestBasic` runs first.
* Land searches (battlefield fetches, Myriad Landscape): `DuelLandPickOrder` puts such a basic first, and the width
  hook restricts to it when a nonbasic pick exists.

## Item 2: Myriad Landscape fetches Islands when red is needed

Root cause: Cyclone short on red (Blood Crypt the only red source, two Cyclones RR) gives width 2 (Islands, Mountains),
both searched. The no-win plateau tie keeps the front, which is Islands because `CycloneProvider::LandSearchPickOrder`
puts the Islands pair first.

Fix (`MTG_DUEL_LAND_NEED`, heurarm `DUEL_LAND_NEED`, DEFAULT ON, agent heuristic): on a duel side's real decisions a
land search's picks are stable-sorted by `LandNeedScore` after the deck's order. The deck's width is judged on the
deck's own order (kept by the order hook for the width hook) and widened to cover every pick it kept, so need never
narrows the doctrine to a different single pick. Goldfish is untouched (duel thread only).

## Item 3: Myriad Landscape activation missing when Cascade Bluffs is a payer

NOT a missing option. Goldfish scenario dump: `[13] PlayLand:Cascade Bluffs + SacLandSearch:Myriad Landscape
fired=1`. In game CEN__Cyclone__MBurn (game 4) seq 37 shows `win T8 v=1 land=Cascade Bluffs: Myriad Landscape(x1)`,
and at seq 42 Myriad(x1) is the top option (v=1) in all 8 K worlds (2 worlds found a T5 win), yet the committed line
was empty (`chose no cast (no win)`, `[nc-k] ... agree0=2 pick=0 changed=0`). The reviewer saw only the top 8 options.
Cause: the no-win plateau rule ("no win => empty line => nothing executed"), shortlist theme #1, the winprob agent's
area. Evidence handed over; nothing changed here.

## Item 4: EE's fetch takes a Forest over a second white source

Root cause: EE-MBurn seq 27-28. Temple Garden in play, so no colour is MISSING at colour level; rule (b) kept the
first basic (Forest). Fix: under LAND NEED rule (b) picks the basic with the highest `LandNeedScore` among equal
coverage (Plains pays Opalescence's second W), and applies only when that basic scores as high as the best target.

Refinement after the first re-run (baa0b2d79): the tie-break term above. EE-MBurn game 1 r2: Temple Garden + Wild
Growth in play, hand Opalescence, Sterling Grove, Idyllic Tutor, Enchantress's Presence, Wild Growth. Two sources meet
two pips whichever basic is second, so Plains and Forest tied and the basics rule kept the first, Forest. The hand has
four W pips and three G against one source of each, so W is the colour short: Plains.

## Item 5: fetch cracks not offered in response

A completeness gap: a held fetch was cracked only at the end of the opponent's turn (plus the Cosi crack-shuffle
response). Fix: `opresp::FetchResponseMenu` / `FetchResponseWindows` (in `Menu()` / `Windows()` and EE's override):
at the after-cast window of a spell that takes our untapped instant fetch (it targets the fetch's projection, or it is
a creature spell whose enters trigger destroys noncreature permanents or islandizes a land), crack it for each target
the provider's off-turn ruled prune leaves (the land enters tapped, as at the end-of-turn crack). The spell's target is
dropped (CR 608.2b). Stated approximation: an enters trigger chooses its targets as it resolves in this engine, so the
crack is offered in response to the creature spell (legal, one priority earlier) rather than to the trigger.
`MTG_DUEL_FETCH_RESPONSE` default ON (A/B switch only).

## Validation

Unit tests: `test/unit/test_duel_landchoice.cpp` (items 1, 2, 4, 5, the profile and the provider wiring); each burst
build ran the full doctest suite green (5887/5887).

Re-run: the 16 set6 games of the affected pairings (Cyclone/EE/Merfolk vs Midrange Burn both seats, Cyclone-Merfolk,
EE-Stompy; 2 seeds each) through box_lane, base 5ee326efe vs each fix build, same manifest (`build/scratch/landchoice/`,
`ldiff.py` / `detail.py`).

### Round 1 (9a86c9f1e; 6 games before it was superseded) and round 2 (baa0b2d79, all 16)

Changed land decisions, judged:

| game | decision | base | fix | verdict |
|---|---|---|---|---|
| Cyclone-Merfolk 0 (Cyclone) | Myriad Landscape, Cyclone (RR) in hand, Blood Crypt the only red | Island+Island | Mountain+Mountain | BETTER (item 2) |
| Cyclone-MBurn 0 (Cyclone) | T1 land | Steam Vents paid (2 life) | Tarn -> Island (1 life; basic) | BETTER |
| Cyclone-MBurn 1 (Cyclone) | T1 | Tarn -> Steam Vents, no spell | Tarn -> Island + Ponder | BETTER |
|  | T3 | (Blood Crypt; 3 nonbasics by T3) | Tarn -> Mountain (1 nonbasic by T3), life 8 vs 6 | BETTER |
| MBurn-Cyclone 0 (Cyclone) | T2 | Tarn -> Steam Vents | Mountain (from hand) | BETTER |
| MBurn-Cyclone 1 (Cyclone) | T1 | Tarn -> Steam Vents | Tarn -> Island + Ponder | BETTER |
| EE-MBurn 0 (EE) | end-step crack, Forest x2 + 2nd Heath in hand | Temple Garden | Plains (round 2) | BETTER |
|  | T2 Heath (Plains in play; Forests in hand) | Forest | Temple Garden (round 2) | WORSE -> fixed in round 3 |
| MBurn-EE 0 (EE) | end-step crack | Temple Garden | Plains (round 2) | BETTER (same mana; one fewer nonbasic) |
| MBurn-EE 1 (EE) | T2 Wooded Foothills (TG + Wild Growth in play, a 2nd TG in hand) | Forest | Temple Garden (round 2) | WORSE (2 life; EE died a turn earlier) -> fixed in round 3 |
| EE-MBurn 1 (EE) | T2 Heath (TG + Wild Growth in play; W short) | Plains | Forest (round 1) / Plains (round 2) | round 1 WORSE, fixed by the tie-break |
| EE-Stompy 1 (EE) | T1 Heath | held, end-step crack -> Temple Garden, nothing cast T1 | cracked -> Forest, Wild Growth T1, Heath -> Plains + Oblivion Ring T2 (a turn earlier) | BETTER |

Unchanged: Cyclone-Merfolk 1, EE-Stompy 0, Merfolk-MBurn 0/1, MBurn-Merfolk 0/1 (identical).
Outcome changes (win/loss): none; Cyclone-MBurn 0 lost a round earlier (MBurn's burn sequence differed: 9 in round 3),
MBurn-Cyclone 1 lost a round later.

Round 2 defect (WORSE rows): the short-colour tie-break let a dual out-rank a basic that pays as much, so the basics
rule fell through to Temple Garden. Round 3 (a69c182bf) compares a basic with a nonbasic on the score WITHOUT the
tie-break (`LandNeedCoarse`); the tie-break only ranks basics among themselves (unit test: the EE-MBurn 0 T2 board).

Not land choice, seen on the way (for the winprob agent): MBurn-Cyclone 1 round 2 under the fix build, Cyclone at 13
facing lethal, every root option `no win v=0`; the committed line was empty, so Cyclone did not even play its land
(Scalding Tarn was offered: `land=Scalding Tarn: ...`). The no-win plateau rule drops the land drop with the rest of
the line.


### Round 3 (a69c182bf, the branch tip's code; all 16)

vs base: the BETTER rows above all hold (Cyclone-MBurn 0/1, MBurn-Cyclone 0/1, Cyclone-Merfolk 0, EE-MBurn 0 and
MBurn-EE 0 end-step Plains, EE-Stompy 1). Both round-2 WORSE rows are gone: EE-MBurn 0 T2 Heath -> Forest (as base;
life 11 at end of round 2 as base, result B r4 as base), MBurn-EE 1 Foothills -> Forest (identical to base), and
EE-MBurn 1 Heath -> Plains (identical to base). One new difference vs round 2: Cyclone-MBurn 1 round 2 plays Steam
Vents tapped rather than Blood Crypt tapped (both nonbasic, both tapped; Vents makes the deck's U/R) -- NEUTRAL.
Identical to base: Cyclone-Merfolk 1, EE-Stompy 0, EE-MBurn 1, MBurn-EE 1, Merfolk-MBurn 0/1, MBurn-Merfolk 0/1.
Win/loss: unchanged in all 16; Cyclone-MBurn 0 ends a round earlier (MBurn's burn draws), MBurn-Cyclone 1 a round later.

Goldfish invariance: Cyclone and Stompy goldfish, 12 games each at d3 b10, base vs tip binary: identical digests and
`.wins` files (`build/scratch/landchoice/gf/`).

Held-out A/B (queued, not run by this agent): bigq jobs `66-landchoice_off` / `67-landchoice_on`, the tip binary with
the three levers off vs on, the 20 small-set pairings x 6 held-out seeds (probe seeds +400000), 120 jobs per arm.
Report: `python3 build/scratch/bigq/landchoice_on/report.py`.

## Remaining

* Fetch IN HAND vs a nonbasic land drop: the basics rule restricts a nonbasic drop only when a BASIC is in hand. With a
  fetch in hand (which could fetch a basic) the shock/dual drop stays searched (Cyclone-MBurn 1 round 2). Left to search.
* Shock life is not priced by the duel objective (winprob area).
* COLOUR NEED (`MTG_DUEL_COLOUR_NEED`, default off) overlaps LAND NEED; when it is on, LAND NEED defers to it. If it is
  ever adopted the two should be merged.
* The no-win plateau rule (shortlist theme #1) explains item 3 and also drops the land drop with an empty committed line
  (MBurn-Cyclone 1 round 2 under the fix build).
