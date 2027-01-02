# PASS_BUDGET_STOP generic: the cross-deck held-out A/B (2026-12-28)

## CHECKPOINT 2026-12-31 (Claude): Gods opt-in in validation; 12x ceiling and Prevent Damage not adopted

No source or default has changed. Everything is in `build/scratch/claude/pbs-mult/` (frozen `pbs-fleet/bin`, max 6 threads).

**USER rulings (2026-12-31):** (1) lower the engine-wide overrun ceiling if larger samples show less work for neutral
quality; (2) adopt PBS on Gods if a further 550 pairs, judged ALONE, are not slower; if they are slower, run 1,000 more;
(3) a larger Prevent Damage set, worth it only if very close to neutral.

**Overrun ceiling (`MTG_OVERRUN_MULT`, today 25x), an engine-wide constant.** Fleet, 11,750 pairs, seeds 63000+g:

| ceiling | net turns | slower / faster | real units |
|---|---|---|---|
| 4x | +6 | 8 / 2 | 0.924x |
| 6x | +3 | 5 / 1 | 0.939x |
| 8x | +1 | 3 / 1 | 0.949x |
| 12x | -1 | 1 / 1 | 0.963x |

4x is REJECTED, as are 6x and 8x. The looser ceilings replayed only the games whose work changed at 4x: a ceiling that
never fired at 4x cannot fire higher. 12x is being confirmed fleet-wide on 110000+g.

12x held-out set 1 (seeds 100000+g, 650 pairs on the four heaviest decks): **+3 net turns** (3 slower, 1 faster), 0.897x
units, 0.902x CPU. Coin Flip 200: +3 (2 slower), 0.797x units; Gods 200: 0 (1 / 1), 1.014x; Snow 100: 0, 0.930x; Modern
Auras 150: 0, 0.995x. The ceiling changed work in 21 games. Not enough to adopt; the fleet run decides.

12x fleet confirmation (seeds 110000+g, 12,000 pairs, 81 decks, rc=0): **+4 net turns**, 0.961x units; both turns-changing
games are Coin Flip (y0031 4->6, y0048 5->7). **Both held-out sets, 12,650 pairs: +7 net** (Coin Flip 400 pairs: +7, 4
slower / 0 faster, 0.799x units; every other deck: 0 net, 1 / 1). The saving is real but the quality cost lands on the one
deck that saves most, so 12x does NOT meet the ruling "less work for neutral quality". Recommendation: stay at 25x.

**PBS on Gods** (pbs minus base; negative = faster): 450 pairs -0.0378 (SE 0.0207), 0.649x units, 0.456x CPU. The newest
200 alone: -0.0300 (SE 0.0324). The 550-pair set uses seeds 120000+g; the optional 1,000 use 130000+g.

**Gods 550 (seeds 120000+g, judged alone): -0.0036 turns/game (SE 0.0173; 29 faster / 26 slower), 0.603x units, 0.565x
CPU.** Neutral, so under the USER's rule it moves to adoption and the extra 1,000 pairs are not run. All 1,000 pairs: -19
net turns. The first 450 were partly luck, as the USER suspected: expect neutral quality for ~40% less work, not faster wins.
Adoption is on branch `gods-pbs-20261231` (`.claude/worktrees/gods-pbs`), being re-measured on CURRENT source
(`chain5.sh`: build -> `nG` 550 pairs -> `nR` d8 b0 replays of its slower games; marker `n.DONE`).

Current source (`gods-pbs` branch, commit 9d6410ba14's code): the same 550 pairs -0.0091 (SE 0.0177; 25 slower / 30 faster), 0.599x
units. Its 25 slower games are replaying at d8 b0 (`mkr.txt`, `nR.out`; the first 9 to finish are in). Smoke on the pre-rebase base: 346 pass, 3
fail, all Gods rows (net -3 turns over 40 searched games); both slower d3 games recover by 16x. The branch is now rebased on
`ff56655c5` (653c30573), whose landing moved Gods' own regression GT, so every tier result above is void for acceptance.
**USER 2026-12-31: no regression-tier runs until this session holds the push lease.** Replays: `nR` + `nR2` (the 10
unstarted ones, reverse order); when all 25 are in: `join`, and under the lease rebase, build, tiers, accept Gods GT, `land`.

**Status 2027-01-01 05:00 UTC.** Branch `gods-pbs-20261231` (pushed; not landed). d8 b0 replays: 16 of 25 in, all 16 recovered
(z0112 took about 10 h); 9 running: z0071 z0123 z0219 z0232 z0256 z0318 z0474 z0480 z0494. At 16x budget z0123 recovers, z0112
and z0232 do not (`nL`, still running). Landing order: preferably after `wip/bucket-optin-20270101-claude` (the suite-speed
fixes, another machine), then `join`, rebase, build, tiers under the lease, accept the Gods GT, `land`.
12x ceiling: not adopted; recommendation to the USER is to stay at 25x.
Smoke cost, for the suite-speed work: the pre-rebase smoke (base `70f62f589`) used 62,058 CPU core-s and 391,958,816 units over
349 rows; bottoming 25% of CPU; Flicker, Panglacial and Donate with their 2HG rows 21%.
The run data is in `build/scratch/claude/pbs-mult/` on the 24-thread machine only.

**2027-01-01 08:50 UTC: LANDING ON HOLD on z0232** (seed 120232, game index 232). It does NOT recover at d8 b0 (T6; the stop-off
arm at play settings wins T5). 17 of 25 replays in: 16 recovered, 1 not. Of the 8 running, z0071 z0123 z0219 z0256 z0474 z0494
recover at 4x or 16x; z0318 and z0480 do not. z0232 at play settings: both arms are identical to T3, where the stop-off arm casts
Magus of the Bazaar (T5 Replenish) and the stop-on arm holds it to T4 (T6). The stop is inert at an unlimited budget by
construction, so the stop-off arm should also miss T5 at d8 b0: a suspected separate search gap, NOT yet confirmed. Running `nE`:
d3 / d4 b0 with both arms, d5 / d6 b0 stop off, and stop off at 4x / 16x. Landing with an unrecovered game is the USER's call.

**2027-01-01 12:47 UTC: z0232 budget ladder (`nF`, depth 6, pre-rebase gods-pbs build).** Win turn by budget in ms:

| | 20 (shipped) | 40 | 80 | 160 |
|---|---|---|---|---|
| stop off (today) | 5 | 8 | 8 | 8 |
| stop on | 6 | 6 | 6 | 6 |

Today's search finds turn 5 only at exactly the shipped budget and is two turns slower than the stop-on arm at 40-160 ms. So losing
turn 5 on this game does not need the stop. Why more budget does not keep turn 5 (here, or at d8 b0) is NOT established. 320/1280 ms
are still running. Recommendation to the USER: do not hold Gods for z0232; the strict recovery bar is unmet, so it is the USER's call.
Replays: still 17 of 25 (16 recovered), 8 running.

**2027-01-01, USER: a line that cannot be recovered at depth 5 with a large enough budget is a bug.** z0232 is now treated as one: the
turn-5 line starts on turn 3, the search knows the library order, and d8 b0 still wins on 6. Stop off at 320 ms is also turn 8.
Method: `t3/one.sh` replays picks `0,1,1,0,4,1,-1,-1,1,1,-1,-1,1` (the turn-3 main, identical in both arms) and hands over with
`--choices-then-auto`. SUSPECT, NOT PROVEN: a draw with no recorded dredge answer falls back to an ordinary draw
(`src/core/HandEntry.h`, `AttemptOneDrawIntoHand`) although the Gods rule's one answer there is to dredge; `BoundaryFan` does not fan
dredge inside breakpoint enumeration or narrow rollouts. Seen once: handed over after Magus is cast on turn 3, the engine draws three
cards on turn 4 instead of dredging and misses turn 5 at d3 b0, d5 b0 and d6 b20. That hand-over point may itself cause it.

**2027-01-01 15:45 UTC: z0232 CAUSE FOUND (supersedes the suspect above).** The turn-5 win needs ordinary draws on turn 5 with dredgers in
the graveyard. The Gods rule 4 with `MTG_GODS_RETRIEVAL_DREDGE` (the USER's strict dredge rule, 2026-11-15,
`gods-retrieval-dredge-codex-2026-11-15.md`) allows only dredging there. So under the rule turn 5 is pruned at every budget, by design.
- From the turn-3 main: `MTG_GODS_DREDGE_RULE=1` (dredge or draw, searched) wins turn 5 at d3 b20 in 51 s. Rule 4 with
  `MTG_GODS_RETRIEVAL_DREDGE=0` also wins turn 5 (d3 b0, d5 b20; that run had the prototype below on). Shipped rule: 6 at d6 b20, 8 at d6 b40.
- THE DEFECT is the other direction: a draw with no recorded answer draws normally, against the rule, in search and in play. That leak is
  how stop-off play finds turn 5. Prototype `MTG_DREDGE_UNPINNED_POLICY` (default OFF, `src/core/HandEntry.h`) applies the rule there;
  with it z0232 from turn 3 at d6 b20 wins on turn 8.
- The d8 b0 replays (`nR`, `nR2`) were STOPPED at 17 of 25 (16 recovered): they measure the leaking engine.
- Running: `nS`, 150 unselected games of `nG` plus z0232, both arms, prototype on; compare with `cmpS.py`.
- RESULT `nS` + `nS2` (549 games of `nG`, z0232 left out, unwon = 9; compare with `cmpS.py`). Closing the leak: stop off +0.1840
  (SE 0.0318; 44 slower / 7 faster; 1.06x units), stop on +0.2842 (SE 0.0411; 60 / 8; 1.18x). BUDGET STOP WITH THE LEAK CLOSED IS NOT
  NEUTRAL: +0.0893 (SE 0.0286; 32 / 12; 0.652x units), against -0.0109 (SE 0.0177; 24 / 30; 0.584x) for the same games with the leak.
  z0232: 8 stop off, 6 stop on. This test knows the draw order.
- DONE `b1` (18:47 UTC): 999 fresh pairs (seeds 9300100+), draw order hidden (settings of the 2026-11-15 test: K=4, depth 1, blind
  bottoming), stop off, 8-turn limit. Rule applied to EVERY draw (`MTG_DREDGE_UNPINNED_POLICY=1`, leak closed) minus today's engine:
  **+0.0110 (SE 0.0594), 336 slower / 397 faster, 0.839x units, but unwon by turn 8 goes 179 -> 317.** Won by turn 5: 156 -> 255; by
  turn 7: 687 -> 637; by turn 8: 820 -> 682. Unwon scores 9, so the level average understates the loss. Pair bl|00750 is missing:
  the leak-closed arm was stopped by the agent after 1.5 h on that one game. The early -0.185 at n=216 did not hold.
- **Why:** in 119 pairs today's engine wins by turn 6 and the leak-closed arm never wins. The 40 quickest were replayed with logs
  (`stall/`): none cast Replenish, 33 ended on fewer than four lands, 20 held Replenish, 27 had five or fewer cards left in the library.
  Rule 4 dredges on every draw from two lands up, so a hand short of its fourth land mills its library away. The leaked ordinary
  draws were finding those lands. The November blind gain was measured WITH the leak.
- DONE `b2` screen (400 pairs, the first 400 `b1` seeds, draw order hidden, stop off, leak closed), each against today's engine:
  | dredge rule | turns/game | SE | slower / faster | unwon (today 78) | units |
  |---|---|---|---|---|---|
  | 4 on every draw (from `b1`) | -0.1175 | 0.0883 | 122 / 168 | 119 | 0.829x |
  | 4, draw at 3 Gods (`r4n`) | -0.4275 | 0.0878 | 95 / 198 | 79 | 0.878x |
  | 6 | -0.6575 | 0.0817 | 76 / 210 | 57 | 0.680x |
  | **7** | **-0.7925** | 0.0749 | 60 / 234 | **40** | 0.839x |

  Rule 7 = rule 4, except that with Replenish in hand, no land in hand and 2-3 lands in play it takes Loam (if the graveyard has a
  land), else draws normally. Won by turn 5: 61 -> 159; by turn 8: 322 -> 360. Selected as best of several, so confirmation is needed.
- DONE `b3`: rule 7 (leak closed) against today's engine, fresh seeds 9301100+, draw order hidden: **-0.5509 (SE 0.0630; 110 slower / 278
  faster), unwon 120 -> 82, 1.155x units**, n=599 (pair bl|01308 missing: today's arm was stopped by the agent after 1.5 h on it).
- **USER 2027-01-01, on rule 7:** *"I don't think the normal rule was my rule. I suspect dredging loam was the relevant change and the
  drawing normally might not be? I don't think it is a good idea to draw normally. It would be better to dredge either loam or a big
  dredger in my estimation."* The record agrees: the USER's November clarification was "use Life from the Loam to recover lands when it
  can"; the limit of fewer than three lands for Loam in rule 4 was an agent's. So do not call rule 4 "the USER's rule".
- **USER 2027-01-01, the Loam rule:** *"To be clear, you only dredge 1 Loam, do so when you can keep it in hand to cast and when you need
  lands. It is not great as a dredger on its own."* Trials 8-10 (never run) were dropped for it.
- Found while coding it: `GodsDiscardTier` discards Loam third, after Troll and Imp and before any God, so a Loam dredged during
  Looting / Study / Magus usually goes straight back to the graveyard.
- **USER 2027-01-01, last resort:** *"We use it for dredge only when there is no other option because it is the worst at it. We keep it in
  hand if we want to cast it due to lacking lands etc. and have the means to do so."* **No land in the graveyard:** *"the answer is not to
  draw cards to fix that, dredging loam will usually add one there and if we can afford to wait a turn (particularly if we have a land
  drop this turn) dredging Troll or Imp seems often better because we will pretty much guarantee that when loam dredges there will be at
  least a couple of lands in the graveyard."*
- **USER 2027-01-01, take Loam early:** *"getting loam early is probably the safest since it gives the search the options it needs. As long
  as we continue to dredge I don't think the order matters otherwise, so in that case we are best getting loam when we can and then hold
  it if we don't want to cast this turn."*
- **USER 2027-01-01, what to hold:** *"I would still hold Replenish over a Loam we need, but usually we want to try to cast it before
  anything threatens it (the top threat is multiple Magus) so that we get more cards in hand."* and *"I would keep the loam you need over
  1 extra land. We can just bring it back along with friends with loam."* Given up first to last: draw spells, lands, the needed Loam, one
  Replenish. Casting Loam before Magus is NOT forced: count castable Loams lost to Magus / Looting / Study in the replays first.
- SCREEN (`chain11.sh`, `cmpB4.py`): same 400 games as `b2`, draw order hidden, leak closed; default unchanged (4). "Needs lands" = two or
  more lands in play, fewer than four in play plus hand; "land drop" = a land in hand or already played this turn.
  **`15` = the USER's rule:** needs lands and no Loam in hand: dredge Loam, and keep it from our discards while lands are needed;
  otherwise the biggest dredger (Loam only if alone). `12` = 15 without that protection. `13` = 15 with rule 7's ordinary draw in place
  of Troll / Imp (does drawing add anything?). `11` = 15, but with a land drop and no land in the graveyard, Troll / Imp first. `14` =
  any land drop takes Troll / Imp first. A winner needs fresh seeds (`b3`'s), and a count of how often a kept Loam is cast that turn,
  later, or never (split by land drop).
- RESULT 2027-01-02 00:45 UTC, 399-400 games: rule `15` against today's engine **-0.3885 (SE 0.0867), unwon 78 -> 91**; against rule `7`
  **+0.4085 (SE 0.0756; 162 slower / 85 faster)**. `11` and `14` are level with 15 (-0.0100 SE 0.0256; -0.0401 SE 0.0395, 15 faster),
  so the order of Loam and Troll / Imp does not matter, as the USER said. `12` and `13` were stuck behind one slow game each on one
  thread; restarted as `finish.sh` (bl|00220 left out).
- **WHY 15 loses to 7: we deck ourselves.** 39 games that 15 loses by two or more turns were replayed (`loam/`): 35 end unwon, 33 of them before turn 8, mostly on
  turns 4-6 with Magus of the Bazaar in play and the library nearly empty; 17 had four or more lands, 17 held Replenish. Nothing checks
  the library: `GodsProvider::UpkeepOnlyTapDraw` forces every ready Magus each upkeep, and the dredge rule always takes the biggest.
  bl|00318: five cards left, Replenish and the fourth land ready for next turn, then the forced upkeep Magus loses the game.
  Rule 7's ordinary draws use up fewer cards, which hides the fault.
- Trial `MTG_GODS_DECK_GUARD` (default OFF): a dredge must leave three cards in the library (else a smaller dredger, else an ordinary
  draw), and the automatic upkeep Magus stands down when its draws plus the draw step would empty the library. Off, rule 15 plays 24 of 24
  games identically. **On, the 40 games 15 lost by two or more turns go from 8.80 to 6.15 on average and from 36 unwon to 4** (rule 7 without
  the guard: 5.92, 0 unwon). Selected losses, so not an estimate of the overall effect.
- RUNNING `b4` (`blind5.sh`, `cmpG.py`): rules 15, 7 and 13, all WITH the guard, on the `b2` games less bl|00220. The unguarded `12` and `13`
  reruns were stopped as out of date. Then the winner against today's engine on the `b3` seeds.
- RESULT `b4`, 399 games, guard keeping three cards, against today's engine: **rule `15` -0.9474 (SE 0.0702; 47 slower / 244 faster), unwon
  78 -> 28, 0.919x units**; rule `13` (draws instead of Troll / Imp when Replenish is held and lands are short) -0.9950 (SE 0.0694), unwon 22.
  15 minus 13: +0.0476 (SE 0.0321), not resolved. Rule 7 is still running (276 games: 15 minus 7 is -0.1123, SE 0.0729).
- **USER 2027-01-02, running low:** *"We should be careful when running out of cards in the deck. Usually we should stop when we have 5 or so
  cards left and start drawing normally."* Then: *"True, three might be fine arguably. Let's
  perhaps keep 8-<current turn> so that we can go the distance."* and *"Though I suppose that doesn't allow us to draw + discard."*
  `MTG_GODS_DECK_GUARD_TURNS=1` keeps 8 minus the turn, plus `MTG_GODS_DECK_GUARD_EXTRA`; the automatic Magus must leave 8 minus the turn.
- **USER 2027-01-02, Purphoros:** *"I guess the top question would be whether we have cards in our hand or the deck that we must access. You
  need one of the Purporos cards in particular available to go off."*; *"It's probably possible to win without a purphoros, but I can't see
  it being faster. We need to empty our library or hand a bit more aggressively if neither are in the graveyard."*; *"we should leave extra
  library space if they are in hand to draw + discard and if they are in the deck we should dredge more."* All 36 wins among the 40 replayed
  losses had one on the battlefield (29 both, 6 Forge only, 1 Bronze-Blooded only). Trial `MTG_GODS_PURPHOROS` (default OFF, with the turn
  guard): none in the graveyard or play and one in hand: keep two more cards and discard it first; both in the library: keep at most two.
- **ENGINE BUG, all play: `SolveWithLookahead` returned a plan flagged `wins_this_turn` without trying it.** bl|00385 (seed 9300385) T5:
  Replenish resolves with lethal on board, the executor re-plans the rest of the main phase, and "Magus of the Bazaar, then attack" is
  returned first with one card in the library: we deck ourselves before combat. The opening search had scored Replenish + Magus as a loss.
  bl|00183, 00281 and 00208 end the same way (decked on their own turn). Fix: at the committed decision the flagged plan is applied to a copy, and one
  that loses the game is left to the scored passes. It is a play change for any deck that can deck itself, so it needs its own tests.
- STOPPED, superseded (`cmpG-before-winfix.txt`): every `b4` arm had that bug. Before it: 15 minus 7 with the guard of 3, 341 games, about -0.11.
- RUNNING (`chainW.sh`, `binW`): build, then on the `b4` games, rule 15 keeping 3 (`w15k3`), 8 minus turn (`w15t0`), 8 minus turn + 2
  (`w15t2`), 8 minus turn with the Purphoros rule (`w15p`), and rules 13 and 12 with the Purphoros rule (`w13p`, `w12p`). `cmpW.py`.
- **Win fix, four games replayed (rule 15 keeping 3):** 385/183/281/208 went from unwon to T5/T6/T7/T8. In the first 44 shared `chainW` games
  the fix changes nothing else. Unit test drafted at the end of `test/unit/test_gods_replenish.cpp`, NOT compiled yet.
- **Needed Loams that are not cast (2027-01-02, `loam/green.py`, 64 existing rule-15 guard-3 logs; a BIASED set, picked for losses and
  unwon games, so these are mechanisms, not rates).** Of 65 turns starting with a needed Loam in hand, 34 cast it and 31 did not:
  - **17 of the 31: no green mana.** Typically two Tendo Ice Bridges with their counter used, or a used Bridge plus Cephalid Coliseum, and no
    land in hand. 13 of the 64 games spend 43 turns in that state (2+ lands, no green, no land in hand); 9 of the 13 are unwon.
    `GodsLoamWanted` counts lands and ignores colour, although the USER's rule says "and have the means to do so". Dredging Loam cannot
    fix such a board; only a land drawn normally can. This may be why rule 13 (normal draw) leads rule 15: a guess, to be tested.
  - **11 of the 14 castable ones cast something else** (Looting 5, Magus 4, Careful Study 1, Mystic Retrieval 1): a choice, not yet judged.
  - **3 cast nothing:** 190 T8 (last turn, irrelevant), **208 T4** (City of Brass + used Bridge, graveyard lands) and **464 T3**
    (City + Pool, a land drop made). Check whether the search was offered Loam there; missing = bug.
  - NEXT: a trial where Loam is wanted only if it can be cast (green from lands in play or a land in hand), and a second where a board with no
    green and no land in hand draws normally. The second departs from "don't draw normally", so it is the USER's decision.
- **`chainW` DONE (03:59 UTC 2027-01-02, hidden order, 399 pairs, win fix in; vs today's engine, negative = faster):** 15 keep 3 **-0.9724**
  (SE 0.0683; 44 slower / 246 faster; unwon 78 -> 24; 0.919x units); 15 keep 8-turn -0.8822 (31); 15 keep 8-turn+2 -0.9574 (22);
  15 keep 8-turn + Purphoros -0.9198 (29); 13 the same -0.9499 (22); 12 the same -0.8622 (32). Within pairs: 8-turn minus keep 3 **+0.0902**
  (SE 0.0356); +2 minus 8-turn -0.0752 (SE 0.0403); Purphoros rule -0.0376 (SE 0.0189); no Loam protection +0.0576 (SE 0.0263); natural draw
  (13) -0.0301 (SE 0.0377), level. The win fix alone: -0.0251, 4 faster, 0 slower. So a flat 3 stays and the Loam protection is kept.
- **The two castable Loams passed over with nothing else cast: NOT a bug.** `MTG_NC_TRACE=2` shows Loam offered both times. 464 T3: 7.75 against
  7.00 for passing with 4 sampled orders, but 7.41 against 7.66 with 32, so the skip was sampling noise. 208 T4: passing is better in both (8.34 / 8.81).
- Trials added: **16** = 15 with Loam wanted only if a land in play or in hand makes green; **17** = 16, and with two or more lands, no green and no
  land in hand, draw naturally. `MTG_GODS_PURPHOROS` now also works with the fixed guard.
- RUNNING (`chainX.sh`, `binX`, `cmpX.py`): keep 3 throughout; 16, 17, 13 and 15 + Purphoros on the `b4` games, and 15 on the FRESH `b3` seeds.
- ON HOLD until a rule is chosen: `n7` (`chain7.sh`), budget stop off and on under the new rule.
- OPEN, USER: keep the strict rule (and close the leak), or let the search choose dredge or draw.

**PBS on Prevent Damage: NOT neutral, not adopted.** All 2,700 pairs +0.0141 turns/game (SE 0.0029; 95% interval
[+0.0084, +0.0198]; 50 slower, 12 faster), 0.645x units, 0.586x CPU. The final 1,600 alone (seeds 110000+g): +0.0187
(SE 0.0040; 36 / 6). The first 500 pairs (+0.0020) were a favourable sample. The USER's condition was "very close to
neutral"; this is about three times the 0.005 warning line.

Queue: `chain.sh` -> `chain2.sh` -> `chain3.sh` (Gods 550, split into `hG1` / `hG2` / `hG3`, joined in `hG.out`; `hG1` died on a 4 GB RSS cap at game
z0130 with PBS on, and `hG3` replays everything missing at 12 GB) -> `chain4.sh`; markers `held.DONE`, `big.DONE`, `hG.DONE`, `gods.DONE`.
Reports: `pairs2.py <deck> <outs>`, `m12.py <m12 outs> <base outs>`. Still owed before landing: d8 b0 replays of the slower
games, and a check of Gods with both changes together.

## Current setting and follow-up (2026-12-29)

Keep generic PBS **OFF**. Recursion's existing deck-specific opt-in remains ON.
The initial 11,750-pair fleet screen saved real search work but had a net
two-turn quality loss. A disjoint 5,400-pair noise check showed that most
small apparent losses were consistent with noise, while Landfall Elementals
and Spirits still lost turns. A further independent 1,600 pairs per deck
confirmed both losses: Elementals +0.029375 turns/game (adjusted 97.5% interval
[+0.01785, +0.04090]) and Spirits +0.003750 ([+0.00032, +0.00718]).
Their real search work fell to 0.809x and 0.785x base, and measured CPU to
0.710x and 0.793x, respectively. All 64
slower games in the final follow-up recovered at depth 8 with unlimited
budget, identifying a finite-budget quality tradeoff. Full results and
provenance are below; earlier checkpoint sections retain their historical
in-progress wording. The user then requested a budget-reinvestment test:
whether globally reinterpreting the existing 20 ms setting under PBS can
recover play quality while keeping total CPU cost no higher than the current
20 ms baseline. A 25 ms effective-budget arm used the same 1,600 paired seeds
per deck as the confirmatory follow-up. Both decks completed. This changes only the experiment's effective allowance,
not either deck's profile. No default has changed.
The completed 22 ms checks sharpen the decision. Spirits loses only
**+0.001875 turns/game** over 3,200 pairs (95% upper bound +0.00361), while
using **0.816x search work** and **0.781x CPU**; it is a plausible later
deck-specific tradeoff below the user's 0.005 warning cutoff. Elementals
still loses **+0.023750 turns/game** at 22 ms for 0.845x work and 0.955x
CPU; Keep Mana loses +0.015000 at 22 ms despite 0.841x work. Walls loses
+0.002500 at 22 ms but saves only 0.6% search work. At 25 ms, Elementals
still loses +0.018750 while exceeding base CPU (1.171x), and Spirits uses
essentially all of its CPU saving. These losses must be judged against the
savings on each deck. The evidence does **not** support a common 20 ms
rebaseline; generic PBS stays OFF, with Recursion's specific opt-in ON.
Across the original 81-deck fleet, PBS20 used 0.916x baseline CPU. The decks
configured at 20 ms represented 81% of baseline CPU and used 0.892x baseline
CPU with PBS; higher-budget groups had little net saving. A common rebaseline
of the 20 ms setting is therefore the first candidate, with fleet-wide CPU
and turn quality as its acceptance measures. The user's provisional
0.005-turns/game cutoff is a deck-level warning threshold; compare any loss
against the deck's measured CPU saving, and validate a promising common
allowance on the full fleet and disjoint held-out seeds before enabling it.
The 25 ms pilot tests the populous 20 ms group first. A true engine calibration
would also scale finite budgets on decks configured at 14, 30, 40, 60, 80 and
120 ms; the prepared full-fleet manifest includes all 11,750 PBS-arm games
and rounds fractional effective milliseconds to the nearest integer. The
final source change would leave the stored deck settings untouched and needs
its own parity check against this approximation.

### Elementals 25 ms pilot (2026-12-29, 1,600 independent paired seeds)

The completed Elementals arm in `build/scratch/codex/pbs-budget/pb25.out`
is **+0.018750 turns/game** against base 20 ms (paired SE 0.005057;
47 slower, 16 faster). PBS at 20 ms on these exact seeds is +0.029375
(SE 0.005141). Five extra milliseconds recover 0.010625 turns/game of the
loss, but the remaining loss is above the user's provisional 0.005 warning
cutoff. Measured CPU is **1.171x base** at 25 ms, versus **0.710x base**
at 20 ms; real work units are 0.907x versus 0.809x. Thus this allowance
both exceeds the current CPU allocation on Elementals and retains a clear
quality loss. It does not establish a suitable global rebaseline. This is a same-seed
pilot, not a new held-out validation or a changed default.

### Spirits 25 ms pilot (2026-12-29, 1,600 paired seeds)

The completed Spirits arm in `build/scratch/codex/pbs-budget/pb25.out`
is **+0.001875 turns/game** against base 20 ms (paired SE 0.001397;
four slower, one faster). PBS at 20 ms on the same seeds is +0.003750
(SE 0.001529; six slower, none faster). The extra 5 ms recovers three net
turns across 1,600 games. It also uses **1.004x base CPU** and 0.849x
real work units, versus 0.793x CPU and 0.785x units at 20 ms. Thus the
25 ms arm spends essentially the entire measured CPU saving for a small,
uncertain quality gain. The PBS20 wall-time field in this same batch is
3.098x base despite 0.793x CPU and 0.785x units: game h1097 alone logged
3,311,453 ms wall but only 3,530 ms CPU, a scheduling pause. CPU and work
units are the more reliable cost comparison here.
Neither this Spirits pilot nor the Elementals result supports a universal
25 ms reinterpretation of the stored 20 ms setting. The completed 22 ms
cutoff and savings review is below; generic PBS remains OFF.

### Spirits 22 ms pilot (2026-12-29, same 1,600 paired seeds)

The 22 ms arm completed in `build/scratch/codex/pbs-budget/pb22_spirits.out`
(`pb22_spirits.DONE=rc=0`). It is **+0.002500 turns/game** against base 20 ms
(paired SE 0.001530; five slower, one faster), compared with PBS20's +0.003750
and PBS25's +0.001875 on these exact seeds. Real search work is **0.810x base**,
between PBS20's 0.785x and PBS25's 0.849x. Measured CPU is 0.755x base,
versus 0.793x for PBS20; that reversal relative to work units could reflect
measurement variation under host load, so the unit comparison is the steadier
cost signal. At 22 ms, Spirits still saves about 19% real work and its point
estimate remains below the user's provisional 0.005-turn warning cutoff.
This is a same-seed pilot, not held-out validation; the completed Elementals
result follows. Generic PBS remains OFF.

### Elementals 22 ms pilot (2026-12-29, same 1,600 paired seeds)

The complete 22 ms Elementals arm is in
`build/scratch/codex/pbs-budget/pb22_completed_blocks.out`, assembled from
the original batch's 1,600 Elementals rows and the separately completed
Spirits rows. Every index 0..1599 occurs exactly once per deck. The original
combined wrapper's `pb22.DONE=rc=143` records a deliberate stop after it
started duplicating Spirits work; it does not denote an incomplete pilot.

Elementals at 22 ms is **+0.023750 turns/game** against base 20 ms (paired
SE 0.005121; 52 slower, 13 faster). PBS20 on the identical seeds was
+0.029375 (SE 0.005141). The extra allowance recovers 0.005625 turns/game,
but the remaining loss is still well above the user's 0.005 warning cutoff.
Real search work is **0.845x base**, versus 0.809x at PBS20. Measured CPU is
**0.955x base**, versus 0.710x at PBS20; real wall is 0.962x base. Thus 22 ms
retains about 15% deterministic work saving but only about 4.5% measured CPU
saving on this deck while losing about 2.4 turns per 100 games. The large
CPU change relative to the small work change warrants caution about host-load
effects, but neither measure makes the quality cost attractive. A global
22 ms reinterpretation is not supported by this pilot; the default remains OFF.

### Keep Mana 22 ms pilot (2026-12-29, same 800 paired seeds)

The 22 ms arm completed all 800 Keep Mana candidate games on seeds
85000..85799 (`build/scratch/codex/pbs-budget/threshold22.out`). Against the
existing base rows it is **+0.015000 turns/game** (paired SE 0.006356;
15 slower, five faster), with **0.841x real search work**, **0.738x measured
CPU**, and **0.733x real wall**. PBS20 on those same seeds was +0.020000
(SE 0.006338), with 0.807x work and 0.789x CPU. The extra allowance
recovers 0.005 turns/game, yet Keep Mana remains above the user's warning
cutoff. The CPU ratio improves even as deterministic work rises, another
sign that host timing varies across these pilots. Keep Mana stays OFF.

### Additional 20 ms cutoff check: Keep Mana (2026-12-29)

An independent 800-pair block on seeds 85000-85799 completed for Keep Mana
(`build/scratch/codex/pbs-budget/threshold20.out`). Generic PBS adds
**0.0200 turns/game** (paired SE 0.006338; 17 slower games, three faster).
It uses **0.789x baseline CPU**, **0.807x work units**, and **0.782x real
wall time**. In practical terms, the roughly 21% CPU saving costs two net
turns per 100 games. The loss exceeds the user's provisional 0.005-turn
cutoff, even after allowing for sampling error. Keep Mana should remain OFF.

The exact 17 slower Keep Mana games were replayed with depth 8 and unlimited
budget (`build/scratch/codex/pbs-budget/threshold20_recovery.out`,
`threshold20_recovery.DONE=rc=0`). All 17 recovered to the base turn or
earlier; game 190 improved from base turn 7 to turn 6. This supports a
finite-budget search explanation for the measured loss, without changing
the 800-pair cost and quality comparison above.

### Additional 20 ms cutoff check: Walls (2026-12-29)

The same independent 800-pair block on seeds 85000-85799 completed for Walls
(`threshold20.DONE=rc=0`). Generic PBS adds **0.0050 turns/game** (paired SE
0.002495; four slower games, none faster), exactly the user's provisional
deck-level warning cutoff at the sample mean. It uses **0.910x baseline CPU**,
**0.934x real work units**, and **0.903x real wall time**. The tradeoff is one
net turn per 200 games for about 9% less CPU. The sampling error leaves open
both a negligible effect and one above the cutoff, so the point estimate alone
does not establish quality neutrality. Unlike Keep Mana, Walls is a plausible
selective opt-in if this tradeoff is acceptable to the user; it is not evidence
for a global switch. Generic PBS remains OFF.

The four slower Walls games in the same 800-pair block were also replayed at
depth 8 with unlimited budget. All four recovered the base turn 4. This
supports the same finite-budget explanation; the 0.0050-turn point estimate
and its uncertainty remain the basis for an opt-in decision.

Together with the independent Elementals and Spirits follow-ups, these data
put Elementals (+0.0294 turns/game for 29% less CPU) and Keep Mana (+0.0200
for 21% less CPU) clearly above the provisional loss cutoff. Spirits (+0.00375
for 21% less CPU) is below it, while Walls is exactly on it with a smaller
9% CPU saving. The 25 ms allowance spent the savings on both Elementals and
Spirits, so it has not established a useful common 20 ms rebaseline. The
cutoff is a decision aid rather than proof that the true loss is below 0.005;
any fleet-wide change still needs a held-out quality and CPU check.

## The question

USER ruling (2026-12-28, verbatim): *"2. Let's test it more seriously across decks and turn it on everywhere if it is a
straight improvement. If not, you should bring the results to me for further discussion."*

## Fresh-seed noise check (Codex continuation, 2026-12-28)

The USER asked whether the +0.01 to +0.02 turns/game losses on individual decks shrink with more seeds. Run the same
`pbs-fleet/bin` as the original fleet A/B, with the same base and generic PBS arms and the same shipped play settings.
`scripts/pbs_noise_check.py manifest` produces one interleaved batch on 13 decks: the ten with net-positive original
results plus Gods, Firebreathing, and Creature Giving as negative controls. It uses four times each deck's original
sample (5,400 new pairs), seeds 74000-74799, disjoint from 63000+g and the amendment screen. The manifest is at
`build/scratch/claude/pbs-noise/fresh.manifest.json` in the main checkout. Estimated work from the old per-game timings:
10.6 core-hours. Run only after the inherited batches release cores within the eight-thread container cap; use
`MTG_PGO=0 MTG_RSS_CAP_GB=12` and one pooled `--batch`. The tool's `report` command prints original, fresh, and pooled
paired means and standard errors, plus the fresh slower games. Then `recovery-manifest` makes one pooled d8 b0 batch
for every fresh slower game, and `recovery-report` checks whether each reaches the original base turn.

PBS remains Recursion-only while this measurement is incomplete. The generic flip remains the USER's decision.

### Interim Landfall Elementals result (2026-12-29 00:23 UTC)

The 400 fresh paired Elementals games are complete: generic PBS is **+6 turns** (8 slower,
2 faster), +0.0150 ± 0.0079 turns/game (paired SE). The original 100 pairs were +2;
pooled 500 are **+0.0160 ± 0.0069**. The loss has not shrunk toward zero on this deck.
The other losing decks' fresh games and all d8 b0 recoveries are pending, so this is not
the full fleet verdict.

All eight fresh slower games (f028, f052, f284, f306, f313, f344, f345, f360)
were replayed as single games in both arms with `MTG_TRACE=search MTG_P16_TRACE=1`
at the shipped profile; all reproduce 4→5.
Their first differing `[p16]` decision is a pass stopped by PBS where base finished
it: six at T1 and two at T2. Five T1 cases cut H4, one cuts H3; both T2 cases cut H3.
This is the same finite-budget cutoff family as the original Elementals losses, on
new disjoint seeds. Traces and game logs are in
`build/scratch/claude/pbs-noise/traces/elementals_f*_{base,gen}/`. This establishes
the divergence site. The eight generic-arm d8 b0 replays then all won T4, matching
their respective base T4 (8/8 recovered; one pooled batch,
`build/scratch/claude/pbs-noise/elementals_d8.{manifest.json,out,err,DONE}`). Thus
the losses are finite-budget effects, not missing lines at unlimited budget. The
remaining decks still decide the full fleet evidence.

### Interim Gods recovery (2026-12-29 00:42 UTC)

The 200 fresh Gods pairs contain six slower generic-PBS games: f039 (5→6),
f069 (5→6), f070 (6→7), f080 (7→8), f137 (5→7), and f195 (8→9).
All six generic-arm replays at depth 8 with unlimited budget recovered to or
before the respective base turn: 5, 5, 6, 7, 5, and 7. The pooled recovery
batch used the original fleet binary and shipped profile on core 23; its
manifest, output, and marker are `build/scratch/claude/pbs-noise/gods_d8.*`
in the main checkout. The full fresh-seed table and recoveries for the other
slower decks are still pending. Exclude these six and the eight Elementals
games from the later remaining-game recovery batch.

### Interim Shadowborn result (2026-12-29 00:44 UTC)

All 400 fresh Shadowborn Apostle pairs had identical win turns between base
and generic PBS (24 play digests moved): 0.000 ± 0.000 turns/game. The original 100 pairs
had one slower game (+0.010 ± 0.010); pooled over 500 pairs the mean is
+0.002 ± 0.002. This original one-game loss did not recur in the fresh seeds,
so the current evidence is consistent with a rare event, not a stable 0.01
turn/game mean for Shadowborn. The full 13-deck report is still pending.

### Interim Keep Mana result (2026-12-29 01:23 UTC)

The 400 fresh Keep Mana pairs finished with five slower and three faster games:
generic PBS is +2 turns, **+0.0050 ± 0.0071 turns/game** (paired SE), with real
game units at 0.825x base. The original 100 pairs were +0.0200 ± 0.0141;
the pooled 500 mean is **+0.0080 ± 0.0063**. This deck's point estimate shrank
toward zero and is within one to two standard errors of zero. It remains a
loss on both samples, so the full fleet decision waits for the other decks.
The fresh slower games are f124, f181, f265, f336 (each 5→6), and f395 (7→8);
all five still need depth-8 unlimited-budget recovery. Landfall Elementals
remains the clear fresh-seed counterexample to a straight generic improvement.

### Interim Prevent Damage result (2026-12-29 02:19 UTC)

The 400 fresh Prevent Damage pairs finished with three slower and three faster
games, a net **0 turns**, or **+0.0000 ± 0.0061 turns/game** (paired SE).
The original 100 pairs were +0.0100 ± 0.0100; pooling all 500 gives
**+0.0020 ± 0.0053**, consistent with noise. Real-game units are 0.635x
base on the fresh seeds. The three slower fresh games are f042, f120 and
f300 (each 5→6); they still need d8 b0 recovery. The pooled batch has moved
to Maze's End. The full 13-deck table is pending, and Elementals still shows
a persistent quality loss, so generic PBS remains OFF.

### Interim Maze's End result (2026-12-29 02:53 UTC)

The 400 fresh Maze's End pairs finished with one slower game (f239, 6→7)
and one faster game (f343, 5→4): net **0 turns**, or **+0.0000 ± 0.0035
turns/game** (paired SE). The original 100 pairs were +0.0100 ± 0.0100;
pooling all 500 gives **+0.0020 ± 0.0035**, consistent with noise. Fresh
real-game units are 0.913x base. The slower f239 needs d8 b0 recovery.
The pooled batch has moved to Kitty Equipment; the full table remains pending.

### Interim Kitty Equipment result (2026-12-29 03:03 UTC)

All 400 fresh Kitty Equipment pairs were byte-identical in play and win turn
between base and generic PBS: **+0.0000 ± 0.0000 turns/game**. The original
100 pairs had one slower game (+0.0100 ± 0.0100); pooling all 500 gives
**+0.0020 ± 0.0020**, consistent with noise. Fresh real-game units are
0.987x base. No fresh slower game needs recovery for this deck. The pooled
batch has moved to Creatureless Burn; the full table is still pending.

### Interim Creatureless Burn result (2026-12-29 03:12 UTC)

All 400 fresh Creatureless Burn pairs had identical win turns between base
and generic PBS, although five play digests changed: **+0.0000 ± 0.0000
turns/game**. The original 100 pairs had one slower game (+0.0100 ±
0.0100); pooling all 500 gives **+0.0020 ± 0.0020**, consistent with
noise. Fresh real-game units are 0.951x base. No fresh slower game needs
recovery for this deck. The pooled batch has moved to Walls; the full table
is still pending.

### Interim Walls result (2026-12-29 03:35 UTC)

The 400 fresh Walls pairs have two slower games, f005 and f212 (each 4→5),
and no faster game: **+0.0050 ± 0.0035 turns/game** (paired SE).
The original 100 had one slower game; all 500 pooled pairs are
**+0.0060 ± 0.0035**. The fresh real-game units are 0.930x base.
This is a smaller loss than the original +0.0100 estimate but has not
averaged to zero; the two fresh slower games need d8 b0 recovery.
The pooled batch has moved to Martyr Lifegain. The full table is pending.

## What PBS is

Each searched decision runs a ladder of passes (pass k looks k turns ahead). Before a deeper pass a gate estimates
whether it fits the decision budget; when the estimate is wrong, a pass can overrun to 25x the budget
(`kOverrunBudgetMult`). `MTG_PASS_BUDGET_STOP` (PBS, `TurnSolver.cpp` `PassBudgetStop`) gives every top-level pass
k >= 2 the budget limit as its overrun ceiling: the pass stops where the budget is spent and the decision commits the
last completed pass (the anytime rule keeps a strictly better win the cut pass had already proven). Pass 1 is
untouched. It is a re-pricing: an unlimited budget never reaches it (`Unlimited()` returns at once), so no line becomes
unfindable at `--budget-ms 0`, and a larger budget lets the same pass complete.

Route at `f24541919`: `DecisionProvider::PassBudgetStopOptIn()` (only `RecursionProvider` says yes), read only beside the
decision memo (`MTG_BP_DECISION_MEMO`, default ON for every deck since `41d101b08`). `MTG_PASS_BUDGET_STOP` unset =
opt-in decks, `=1` every deck, `=0` none; a per-job heurarm flag wins over both.

Earlier evidence (Recursion ledger, `docs/design/analysis-Recursion.md`, I14 / I15 / I18): Recursion d5 b20 200 games
memo + PBS vs memo 0.000 net, 0.889x units; the I15 `x2` cross-deck A/B (31 decks, n 16-60, seeds 52000+g) was net
<= 0 everywhere except Prevent Damage gi 42 (+1), which recovers at d8 b0.

## Design

- Binary `binL` = `f24541919` src (Release, byte-identical to the recursion worktree's `build/Release/mtg`), run from
  a worktree at `f24541919` (decks, `cards.json`, `heuristic_defaults.env` read at run time). `MTG_PGO=0`,
  `MTG_RSS_CAP_GB=12`.
- Decks: all 81 deck keys of `test/regression_cases.sh` at `f24541919` (Recursion is not in the suite and is excluded:
  both arms are identical by construction there). Each at its SHIPPED play setting: the deck's depth-5 non-2HG suite
  row budget with no depth key, so the deck's `value_play` block (or the default depth) picks the depth -- the I15 `x2`
  / I18 `v1` convention.
- Arms: `base` = defaults; `gen` = per-job `MTG_PASS_BUDGET_STOP` true (memo default ON on both). Paired: seed =
  63000 + g, game_index = g, in both arms (held-out: no earlier PBS / memo run used 63000+g).
- n by measured CPU per game (v1 / x2 / x1 timings): < 1 s -> 200 games, < 5 s -> 100, else 50. 23,500 jobs.
- ONE pooled `--batch`, 2 threads, arms adjacent per game (interleaved), heaviest decks first.
- Metric: per game win turn (an unwon game counts 9), delta = gen - base (negative = faster). Real units = units -
  bottom_work. Play moved = the game digest differs.
- Every slower game is replayed at `--depth 8 --budget-ms 0` with the gen arm's flags; it recovers if it wins on the
  base arm's turn or better.
- STRAIGHT IMPROVEMENT = every deck net <= 0, every slower game recovers at d8 b0, units not worse fleet-wide.

## Results (`fleet`, one pooled batch, 2 threads, 23,500 jobs, 11:42-17:38 UTC 2026-12-28)

**Fleet: 11,750 paired games, net +2 turns (11 faster / 14 slower), 68 games with play moved, real units 0.932x
(12,202 -> 11,367 per game), CPU 0.916x.** 60 of 81 decks play byte-identically (units 0.798x to 1.016x).

Decks with any moved game (sum = sum of per-game win-turn deltas gen - base; negative = faster):

| deck | n | sum | mean (se) | better / worse | play moved | real units gen / base |
|---|---|---|---|---|---|---|
| Landfall Elementals | 100 | **+2** | +0.020 (0.014) | 0 / 2 | 7 | 0.700x |
| Keep Mana | 100 | **+2** | +0.020 (0.014) | 0 / 2 | 6 | 0.892x |
| Creatureless Burn | 100 | **+1** | +0.010 (0.010) | 0 / 1 | 1 | 0.964x |
| Kitty Equipment | 100 | **+1** | +0.010 (0.010) | 0 / 1 | 1 | 0.971x |
| Martyr Lifegain | 100 | **+1** | +0.010 (0.010) | 0 / 1 | 1 | 0.960x |
| Maze's End | 100 | **+1** | +0.010 (0.010) | 0 / 1 | 1 | 0.976x |
| Prevent Damage | 100 | **+1** | +0.010 (0.010) | 0 / 1 | 5 | 0.610x |
| Shadowborn Apostle | 100 | **+1** | +0.010 (0.010) | 0 / 1 | 5 | 0.889x |
| Spirits | 200 | **+1** | +0.005 (0.005) | 0 / 1 | 1 | 0.752x |
| Walls | 100 | **+1** | +0.010 (0.010) | 0 / 1 | 2 | 0.953x |
| Buyback | 50 | 0 | 0 | 0 / 0 | 7 | 0.920x |
| Donate | 50 | 0 | 0 | 0 / 0 | 1 | 0.961x |
| Eldrazi Displacer Flicker | 50 | 0 | 0 | 0 / 0 | 1 | 0.972x |
| Knights | 200 | 0 | 0 | 0 / 0 | 1 | 1.064x |
| Merfolk Turns | 100 | 0 | 0 | 0 / 0 | 3 | 0.815x |
| Mill | 100 | 0 | 0 | 0 / 0 | 3 | 0.886x |
| Treefolk | 200 | 0 | 0 | 0 / 0 | 1 | 0.950x |
| Worldfire | 100 | 0 | 0 | 0 / 0 | 1 | 0.960x |
| Creature Giving | 100 | -2 | -0.020 (0.014) | 2 / 0 | 4 | 0.980x |
| Firebreathing | 100 | -4 | -0.040 (0.020) | 4 / 0 | 6 | 0.978x |
| Gods | 50 | -4 | -0.080 (0.063) | 5 / 2 | 10 | 0.657x |

Hinata: 50 games, byte-identical, units 1.000x (PBS does not touch its ladder). Units rose on three decks: Knights
1.064x (one moved game), Dragonstorm 1.016x and Dragons 1.003x (play unchanged).

### The 14 slower games at `--depth 8 --budget-ms 0` (gen flags; one pooled 1-thread batch, `d8`)

| game (seed 63000+gi) | base -> gen at play | d8 b0 | recovers |
|---|---|---|---|
| Landfall Elementals gi 34 | 4 -> 5 | 4 | yes |
| Landfall Elementals gi 37 | 4 -> 5 | 4 | yes |
| Keep Mana gi 31 | 5 -> 6 | 5 | yes |
| Keep Mana gi 48 | 5 -> 6 | 5 | yes |
| Prevent Damage gi 71 | 5 -> 6 | 5 | yes |
| Gods gi 13 | 5 -> 6 | 5 | yes |
| Gods gi 17 | 6 -> 7 | 6 | yes |
| Shadowborn Apostle gi 14 | 6 -> 7 | 5 | yes |
| Creatureless Burn gi 51 | 7 -> 8 | 7 | yes |
| Kitty Equipment gi 44 | 4 -> 5 | 4 | yes |
| Maze's End gi 72 | 5 -> 6 | 5 | yes |
| Walls gi 36 | 4 -> 5 | 4 | yes |
| Martyr Lifegain gi 83 | 5 -> 6 | 5 | yes |
| Spirits gi 74 | 4 -> 5 | 4 | yes |

**All 14 recover**, as a re-pricing should: nothing became unfindable.

### Verdict against the bar

| condition | result |
|---|---|
| every deck net <= 0 | **FAILS**: 10 decks net positive (Elementals +2, Keep Mana +2, eight decks +1); fleet net +2 |
| every slower game recovers at d8 b0 | holds (14 / 14) |
| units not worse fleet-wide | holds (0.932x real units, 0.916x CPU) |

**Not a straight improvement: the default was NOT flipped.** PBS stays the Recursion opt-in. Per the USER ruling the
results come to the USER for discussion.

## Root cause: why the slower games are slower

Every slower game was re-run as a single game in both arms with `MTG_TRACE=search MTG_P16_TRACE=1` (1 thread,
`MTG_RSS_CAP_GB=4`); each reproduces the batch's turns. The first divergent decision is always a PBS cut of a pass
that base completed past the budget. In the `[p16]` lines below, `Hk:units/leaf_units/status/_/win`: status 0 =
completed, 1 = cut and rolled back, 2 = cut with an anytime rescue. Leaf units 0 = value-leaf (or leafless) pass;
leaf units > 0 = rollout-leaf pass.

**Mechanism A: the cut demotes a VERIFIED value-leaf win to an unverified estimate, and the escalation then takes a
worse shallow heuristic line (6 games: Elementals 34 / 37, Keep Mana 31 / 48, Prevent Damage 71, Gods 13).** In
`FullSearchLineHybrid` a committed value-leaf line is VERIFIED when its win turn lies inside the committed horizon
(`win_turn <= T + committed - 1`). Otherwise it is an estimate, and the heuristic escalation runs. The escalation's
line is TAKEN when its affordable depth Hd beats `committed - kValueTrustOffset (3)`. Cutting the last pass lowers
`committed` by one, which does two things at once: the win falls outside the horizon, and the take bar drops.
Example, Elementals gi 34 T1:

    base: H1:12/0/0/1/4 H2:247/0/0/1/4 H3:2960/0/0/1/4 H4:23486/0/0/1/4         cd=4  (T4 win verified at d4)
    gen:  ... H3:2960/0/0/1/4 H4:14907/0/1/1/5 H1:2077/2065/0/1/5               cd=1

Passes 1-3 all say T4. Base's pass 4 completes at 1.3x the budget, and its T4 line is verified, so it is kept: T4. PBS
cuts pass 4 and commits depth 3. That line's T4 is now beyond the T3 horizon, so the escalation runs. Its fresh budget
affords one heuristic pass (2,077 units, win 5), and since 1 > 3 - 3 the escalation line is taken: T5. Keep Mana gi 31
is the same shape one level deeper: passes 1-4 say T5; PBS cuts pass 5; d4's T5 is unverified; the escalation reaches
d2 with win 6 and is taken. Prevent Damage gi 71 shows the take bar alone: base also runs the escalation (d4's T5 is
unverified), but there Hd 1 does not beat 4 - 3 = 1 and the value line is kept. After the cut, 1 > 3 - 3 and the T6
heuristic line is taken.

**Mechanism B: the cut pass would have replaced pass k-1's line, whose beyond-horizon estimate did not hold up (6
games: Shadowborn 14, Creatureless Burn 51, Walls 36, Martyr Lifegain 83, Maze's End 72, Gods 17).** The fallback
"commit the last completed pass" assumes the shallower line is as good as its rating. Often it is not:
- Shadowborn gi 14 T2 (rollout leaf): pass 3 rates T5; base's pass 4 (46,935 units, 2.6x the budget) replaces it with a
  different T6 line and wins T6. Gen commits pass 3's "T5" line, and at T3 that plan re-rates to T7: it wins T7.
- Creatureless Burn gi 51 T2: base's pass 2 (29,683 units) finds T7; the cut pass had reached only T8, so the anytime
  rule kept pass 1's T8 line.
- Walls 36, Martyr 83, Maze's End 72: the cut pass and the committed pass rate the SAME win turn, but the deeper
  pass's line realises one turn earlier.
- Gods gi 17 T1: pass 6 would have verified a real T6. Pass 5's T6 is a value estimate that realises T7. No
  escalation ran here.

**Mechanism C: PBS turns a pass that ended by plain budget exhaustion into an overrun rollback (Kitty Equipment gi
44).** Both arms' leafless P4 spends the same 11,614 units and stops at the 12,600 limit. Base counts it as completed
(cd 4). With PBS the overrun ceiling IS the limit, so the same stop reads as an overrun and rolls back to pass 3. The
escalation (a plain ladder under a leafless line) then runs from a different committed state, and play diverges.

**Mechanism D: PBS also cuts the ESCALATION's heuristic ladder (Spirits gi 74).** The probe ladder had already spent
the shared budget (15,483-unit W4). Base's escalation pass 2 (3,829 units) finds T4. With PBS the same pass 2 is cut
after 8 units, and the escalation commits pass 1's T5.

**Reading.** A, C and D are interactions with the value-leaf hybrid's verify / escalation machinery and with the
escalation ladder. Recursion never meets them: it has no value sidecar, and its measured gains came from 25x pass-2
overruns that ended at the same win turn. B is the inherent price of stopping at the budget: the overrun was sometimes
buying a better line. Every slower game recovers at d8 b0, so these are budget-quality effects, not lost
completeness.

Possible amendments, NOT implemented or measured. Each would need its own A/B, and whether to pursue any is the
USER's call:
1. Use the ATTEMPTED depth, not the rolled-back one, for the escalation's verify horizon and take bar after a PBS cut
   (A).
2. Do not apply PBS inside the escalation ladder (D).
3. Leave a pass that stopped by budget exhaustion classified as completed, the base behaviour (C).
4. Apply PBS only to passes whose start gate under-estimated by a margin, rather than to every pass k >= 2.

Mechanism B is what remains after 1-3.

## The three amendments as prototypes (2026-12-28, after the fleet A/B; NOT adopted)

The coordinator proposed amendments 1-3 above while the USER considers the fleet result, and asked for them as
prototypes. Each is its own DEFAULT-OFF flag (env or per-job heurarm lever), each is inert unless a PBS stop was armed
(so inert on every deck PBS does not reach and at `--budget-ms 0`), and with all three off PBS is byte-identical to its
I16 shape (Recursion's opt-in unchanged). Adoption is the USER's call; nothing here flips a default.

| flag | mechanism | what it does |
|---|---|---|
| `MTG_PBS_ATTEMPTED_BAR` | A | after a PBS cut of the probe's pass k, the hybrid's escalation take bar is judged at k, not the rolled-back k-1 |
| `MTG_PBS_NO_ESCALATION` | D | no PBS stop in any ladder the hybrid runs after its probe (the escalation and the other backup searches) |
| `MTG_PBS_EXHAUST_COMPLETES` | C | the stop is a separate pass-stop limit; a pass that never tripped it keeps its pre-PBS verdict |

Code: `src/ai/PassBudgetStop.h` (the budget mechanics and amendment 1's take rule, GameState-free so they are
unit-tested), `SearchBudget::SetPassStopLimit` / `PassStopTripped`, `TurnSolver.cpp` (`PassBudgetStop`,
`PbsPassAborted`, `PbsBackupScope`, the hybrid's take decision). Tests: `test/unit/test_pbs_amendments.cpp` (in
`mtg-test` and the quick `mtg-test-recursion` target).

### Amendment 1: is "treat the earlier pass's win as confirmed at the attempted depth" sound? No.

In `FullSearchLineHybrid` a committed line is VERIFIED when `win_turn <= T + committed - 1`: the win was reached by
real simulation inside the searched horizon, so no leaf could have mis-rated it. After a PBS cut of pass k the held
line is pass k-1's. Its win at turn T + k - 1 lies one turn beyond pass k-1's horizon, so it is a value-leaf ESTIMATE.
Nothing proved it: pass k-1 did not reach that turn, and the cut pass k did not complete. Its partial line is kept
only when the anytime rule finds a strictly better win in it. In every mechanism-A game the cut pass's partial line had
not reached the held win at all: Elementals 34 / 37 rate T5 against a held T4, Keep Mana 31 / 48 T6 against T5, Gods 13
T6 against T5, Prevent Damage 71 T5 = T5 but beyond the d4 horizon. Calling the held line verified at depth k would
promote a leaf estimate to a proof. That is unsound, and it would also skip the escalation the hybrid exists to run
on an unverified line.

**The sound version, as built:** the verification state, the reported committed depth and whether the escalation runs
all stay the last COMPLETED pass's. Only the TAKE BAR moves. The escalation's heuristic line must clear the bar at the
attempted depth k (`Hd > k - 3`, or `take_at[k]` from the deck's table), so a budget stop can never make the shallow
line easier to take than a completed pass would have. The bar is a calibrated comparator between two searched lines
(value-leaf d(c) ~ heuristic d(c - 3)), not a proof, so moving it is a quality question that only measurement answers.
The take is still guarded by the standing rule: an escalation line that PROVES a win strictly earlier than the held
line's (inside its own horizon, or an anytime rescue) is taken even when it misses the raised bar. The amendment can
only keep the held line where the ordinary test would have taken the escalation. It never takes a line the ordinary
test rejects, and it never makes a line unfindable: at an unlimited budget there is no PBS cut, so it never acts.

A sound refinement that was NOT built: an equal-win rescue. When the cut pass's partial line already holds the SAME win
turn INSIDE the attempted horizon, that win is proven by simulation and could be committed at depth k. None of the 14
slower games has that shape, so it would not move them.

### Amendment 2: no PBS in the backup search's ladder

`PbsBackupScope` marks the hybrid's `escalate` block and its single-pass-at-committed block. `PassBudgetStop` does
not arm inside it, so those ladders keep the 25x overrun ceiling, as before PBS. The probe ladder and the probe's
deferred canon-drop pass 2 (`cd_finish`) are outside the scope and are still stopped.

**Spirits gi 74 is not a hybrid escalation.** The first replay (below) showed the scope above leaves Spirits unchanged.
The trace has no `[esk]` line: W1-W4 are the SAMPLED GATE's priced lookahead, and H1 / H2 / H3 are the same
`FullSearchLine`'s FALLBACK ladder (`p18_K = 0`, "the ordinary heuristic ladder from pass 1"). That ladder's start
gate is credited with the lookahead's spend (`p18_credit`), so it admits pass 2 when the budget is already spent. The
stop then cuts the pass at its start + 1 unit (H2: 8 units). So amendment 2 also skips the stop in that fallback
ladder (`p18_credit > 0`), which is the backup ladder of that search shape. A sounder-looking alternative, NOT built:
stop the pass at the limit plus the same credit, so the stop and the gate count the budget the same way.

### Amendment 3: a pass PBS did not actually cut is completed, as before PBS

The unsplit stop tightens the ordinary overrun ceiling to the budget limit. A leafless pass that ends through the
search's own anytime test (`Exhausted() || Overrun()`, which never polls `Overrun()` once `Exhausted()` is true) at
exactly the limit then reads `Overrun() == true` at the post-pass check and is rolled back. Base calls the same pass
completed (Kitty 44). With the flag, the stop is armed as `SearchBudget`'s own pass-stop limit and the ordinary ceiling
is left as armed. `OverrunQuiet()` records a TRIP only when it returns true because of the pass-stop limit alone. A pass
with no trip executed exactly as it would have without PBS: every overrun poll answered as base's would, and every
reader of `OverrunLimit()` saw base's ceiling. So it gets base's verdict, aborted only if the ordinary ceiling fired. A
pass with a trip was really cut and rolls back as before. This is exact, not a tolerance on "used == limit".

### (a) The 14 slower games replayed at the shipped budget

Binary: `3ba383b0e8` src (Release, `MTG_PGO=0`), ONE pooled 1-thread batch of 84 jobs (14 games x 6 arms). Every arm
is PBS generic (`MTG_PASS_BUDGET_STOP` true per job) plus the named amendment, except `base`. `*` = the game is
byte-identical to base (digest). base and gen reproduce the fleet batch's digests in all 14 games, so the refactor
is byte-identical with the amendments off.

| game (seed 63000+gi) | base | gen | +1 | +2 | +3 | +1+2+3 | fleet mechanism |
|---|---|---|---|---|---|---|---|
| Gods gi 13 | 5 | 6 | 6 | 6 | 6 | 6 | A (+ escalation cut) |
| Gods gi 17 | 6 | 7 | 7 | 7 | 7 | 7 | B |
| Landfall Elementals gi 34 | 4 | 5 | 5 | 5 | 5 | 5 | A |
| Landfall Elementals gi 37 | 4 | 5 | 5 | 5 | 5 | 5 | A |
| Shadowborn Apostle gi 14 | 6 | 7 | 7 | 7 | 7 | 7 | B |
| Keep Mana gi 31 | 5 | 6 | 6 | 6 | 6 | 6 | A |
| Keep Mana gi 48 | 5 | 6 | 6 | 6 | 6 | 6 | A |
| Prevent Damage gi 71 | 5 | 6 | 6 | 6 | 6 | 6 | A |
| Maze's End gi 72 | 5 | 6 | 6 | 6 | 6 | 6 | B |
| Kitty Equipment gi 44 | 4 | 5 | **4*** | 5 | **4*** | **4*** | C |
| Creatureless Burn gi 51 | 7 | 8 | 8 | 8 | 8 | 8 | B |
| Walls gi 36 | 4 | 5 | 5 | 5 | 5 | 5 | B |
| Martyr Lifegain gi 83 | 5 | 6 | 6 | 6 | 6 | 6 | B |
| Spirits gi 74 | 4 | 5 | 5 | **4*** | 5 | **4*** | D |

**2 of 14 recover with all three amendments (Kitty 44, Spirits 74), and each recovers to the base game exactly.** The
other 12 stay one turn slower. In 11 of them every amended arm plays the generic-PBS game byte for byte (Elementals 37
under +1 plays a different game that also wins T5).

**What the replay says about mechanism A: it was misdiagnosed. The six "A" games are mechanism B.** The amendment acts
as designed: in Elementals gi 34 T1 the escalation's d1 line (T5) is no longer taken (`[esk] c=3 hcom=1 taken=0`,
take_at[4] = 3). The game is still byte-identical to generic PBS: the pass-3 value line it keeps plays the same T1 as
the escalation line, and T2's search then finds T5 either way. In Keep Mana gi 31 the deck's table makes the bar 1 at
both d4 and d5 (`take_heuristic_at_hdepth` [1,1,1,1,1,4,6,6]), so the bar cannot move. What base had there was a
VERIFIED d5 line, and only a completed pass 5 provides that. In Gods gi 13 generic PBS does not take the escalation at
all (T2: hcom 2 < take_at[3] = 3). Its escalation pass 3 is cut identically with amendment 2 on (8,807 units of the
9,000-unit fresh escalation budget), so PBS did not cut it. So in all six the held pass k-1 line is itself worse than
pass k's. The take decision only chooses between two lines that are equally slow. A sound fix to the take decision
cannot recover these. Only the unsound "treat it as verified" could have, by keeping a line the leaf merely estimated.
Its realised turns are what moved, and the replay shows that a kept d(k-1) value line realises the slower turn too.

Amendment 3 recovers Kitty, the case it was written for. Amendment 1 also recovers it: the leafless probe's d3
line is not `line_constant` there, and take_at[4] rejects the d1 escalation line. With the amendments on, units against
generic PBS are 1.0x in 10 games, 1.69x Kitty, 3.10x Walls, 1.91x Spirits and 0.60x Elementals 37.

### (b) Screen: all three amendments on the 21 moved decks (FAILS the bar)

Setup: ONE pooled 1-thread batch, 19:41-21:5x UTC, binary `3ba383b0e8`. It played 2,200 `all` games (PBS generic +
amendments 1-3) over the 21 decks whose play moved in the fleet A/B, on the SAME seeds (63000+g) and per-deck n. They
are paired with the fleet batch's base arm. To check that pairing, 220 base games (gi % 10 == 0) were re-run: **220/220
digests equal the fleet base.** Delta = all - base win turn (unwon = 9). "gen" = the fleet's generic-PBS sum on the
same games. Table: `logs/pbs-fleet/screen.pairs.txt`.

| deck | n | all sum | gen sum | better / worse | moved | real units all / base | slower games (gi base->all) |
|---|---|---|---|---|---|---|---|
| Landfall Elementals | 100 | **+5** | +2 | 0 / 5 | 8 | 0.766x | 21 4->5, 34 4->5, 37 4->5, 38 5->6, 59 4->5 |
| Keep Mana | 100 | **+5** | +2 | 0 / 5 | 6 | 0.915x | 31 5->6, 32 6->7, 48 5->6, 65 6->7, 82 7->8 |
| Creatureless Burn | 100 | +1 | +1 | 0 / 1 | 1 | 0.964x | 51 |
| Martyr Lifegain | 100 | +1 | +1 | 0 / 1 | 1 | 0.960x | 83 |
| Maze's End | 100 | +1 | +1 | 0 / 1 | 1 | 0.978x | 72 |
| Prevent Damage | 100 | +1 | +1 | 0 / 1 | 2 | 0.667x | 71 |
| Shadowborn Apostle | 100 | +1 | +1 | 0 / 1 | 5 | 0.889x | 14 |
| Walls | 100 | +1 | +1 | 0 / 1 | 2 | 0.953x | 36 |
| Kitty Equipment | 100 | 0 | +1 | 0 / 0 | 0 | 1.000x | |
| Spirits | 200 | 0 | +1 | 0 / 0 | 0 | 1.000x | |
| Buyback, Donate, EDF, Knights, Merfolk Turns, Mill, Treefolk, Worldfire | | 0 | 0 | 0 / 0 | 7/1/1/1/3/3/1/0 | 0.815x-1.064x | |
| Creature Giving | 100 | -1 | -2 | 1 / 0 | 2 | 1.003x | |
| Firebreathing | 100 | -4 | -4 | 4 / 0 | 6 | 0.978x | |
| Gods | 50 | -2 | -4 | 4 / 3 | 11 | 0.825x | 13, 17, 32 7->8 |
| **total** | 2,200 | **+9** | **+2** | 9 / 19 | 62 | 0.903x | |

**The amendments together are WORSE than generic PBS on these games: +9 net vs +2, with 8 decks net positive.**
Kitty and Spirits become byte-identical to base, as the replay showed. But Landfall Elementals (+2 -> +5), Keep Mana
(+2 -> +5) and Gods (-4 -> -2) get worse, with new slower games: Elementals 21 / 38 / 59, Keep Mana 32 / 65 / 82,
Gods 32. Real units stay below base (0.903x over these decks). Stage (c) is NOT run: the screen fails "every deck
net <= 0".

Not yet attributed: which amendment makes the new Elementals / Keep Mana / Gods games slower. Both are value-leaf
decks whose probe is cut by PBS. Amendment 1 (keeping the d(k-1) value line instead of the escalation's heuristic line)
and amendment 2 (a longer, uncut escalation) are the suspects. A per-amendment replay of those 7 games (the `mk.py
replay` pattern) would say which.

## GT that would move

Nothing lands, so no GT moves. Had the generic flip landed, the decks whose play moved here would have moved GT:
Gods, Buyback, Landfall Elementals, Firebreathing, Keep Mana, Prevent Damage, Shadowborn Apostle, Creature Giving,
Merfolk Turns, Mill, Walls, Creatureless Burn, Donate, Eldrazi Displacer Flicker, Kitty Equipment, Knights, Martyr
Lifegain, Maze's End, Spirits, Treefolk, Worldfire (21 decks, on these seeds; other decks could move on other seeds).

## Apparatus

Binary, manifests and logs are in `build/scratch/claude/pbs-fleet/` (build volume): `mkfleet.py`, `fleet.manifest.json`,
`fleet.out`, `pairs.py`, `mkd8.py`, `d8.manifest.json`, `d8.out`, and the single-game traces in `tr/`. Summaries are in
the worktree's `logs/pbs-fleet/` (gitignored): `fleet.pairs.txt`, `d8.out`, `slower_first_divergence.txt`, and
`traces/*.search.txt`. Note: the binary reads `heuristic_defaults.env` from its baked source path (the recursion
worktree); that file is byte-identical to `f24541919`'s.

## Fresh-seed quality noise check (2026-12-29, Codex)

The USER asked whether the small per-deck losses in the fleet A/B were mostly noise. A new, disjoint seed range
(74000 onward) ran generic PBS (amendments OFF) against base on the same frozen fleet binary and shipped settings,
in one pooled 10,800-job/5,400-pair batch. The 10 fleet decks with positive mean and three gainers were preselected;
the original sample's sign is therefore biased upward. `scripts/pbs_noise_check.py report` computes paired turn
differences, standard errors, and real unit ratios. All 10,800 jobs completed `rc=0` after the host reboot using
per-game `--resume`. Results: `build/scratch/claude/pbs-noise/{fresh.out,report.txt}`.

| deck | original n, mean +/- SE | fresh n, mean +/- SE | pooled n, mean +/- SE | fresh real units/base |
|---|---:|---:|---:|---:|
| Landfall Elementals | 100, +.0200 +/- .0141 | 400, +.0150 +/- .0079 | 500, +.0160 +/- .0069 | .731x |
| Keep Mana | 100, +.0200 +/- .0141 | 400, +.0050 +/- .0071 | 500, +.0080 +/- .0063 | .825x |
| Creatureless Burn | 100, +.0100 +/- .0100 | 400, .0000 +/- .0000 | 500, +.0020 +/- .0020 | .951x |
| Kitty Equipment | 100, +.0100 +/- .0100 | 400, .0000 +/- .0000 | 500, +.0020 +/- .0020 | .987x |
| Martyr Lifegain | 100, +.0100 +/- .0100 | 400, .0000 +/- .0000 | 500, +.0020 +/- .0020 | .926x |
| Maze's End | 100, +.0100 +/- .0100 | 400, .0000 +/- .0035 | 500, +.0020 +/- .0035 | .913x |
| Prevent Damage | 100, +.0100 +/- .0100 | 400, .0000 +/- .0061 | 500, +.0020 +/- .0053 | .635x |
| Shadowborn Apostle | 100, +.0100 +/- .0100 | 400, .0000 +/- .0000 | 500, +.0020 +/- .0020 | .892x |
| Spirits | 200, +.0050 +/- .0050 | 800, +.0063 +/- .0028 | 1,000, +.0060 +/- .0024 | .802x |
| Walls | 100, +.0100 +/- .0100 | 400, +.0050 +/- .0035 | 500, +.0060 +/- .0035 | .930x |
| Gods | 50, -.0800 +/- .0629 | 200, -.0350 +/- .0296 | 250, -.0440 +/- .0267 | .631x |
| Firebreathing | 100, -.0400 +/- .0197 | 400, -.0250 +/- .0078 | 500, -.0280 +/- .0074 | .991x |
| Creature Giving | 100, -.0200 +/- .0141 | 400, -.0075 +/- .0043 | 500, -.0100 +/- .0045 | .998x |

Six of the ten originally positive decks have a fresh mean of exactly zero; Keep Mana and Walls shrink toward zero.
Elementals and Spirits keep positive fresh means. Their fresh effects are about 1.9 and 2.2 paired SE from zero,
respectively; with 13 preselected decks tested, this is a signal rather than a definitive claim that either deck's
true mean is positive. The pooled means include the sign-selected original seeds and should not be treated as an
independent confirmatory test. Firebreathing's fresh gain remains clear; Gods is noisy.

All **30** fresh slower games were rerun at `--depth 8 --budget-ms 0` on the same binary, and all 30 recovered to at
least the base turn. The 14 Gods/Elementals cases were run before the reboot; the remaining 16 completed afterward.
The verified combined results are `build/scratch/claude/pbs-noise/{recovery_all.out,recovery_report.txt}`. Recovery
supports a finite-budget search-quality tradeoff, not a missing legal line. It does not erase the shipped-budget
losses.

To resolve the two positive fresh signals, a further **1,600 paired seeds per deck**, 81000..82599, are running for
Elementals and Spirits only (`build/scratch/claude/pbs-noise/{followup.json,followup.out,followup.DONE}`). This range
is disjoint from both earlier samples. Read that result before a final noise verdict. Generic PBS remains OFF;
Recursion's opt-in is unchanged.

### Independent follow-up, Elementals checkpoint (2026-12-29)
The new Elementals 1,600-pair arm has completed: generic PBS is **+0.029375
turns/game**, paired SE **0.005141**, with **58 slower and 11 faster** games;
real play units are **0.809x** base. This is an independent, disjoint sample
and a persistent shipped-budget quality regression, not a plausible chance
fluctuation of the original small positive result. Its 58 slower games are
queued for d8 b0 recovery. The Spirits 1,600-pair follow-up is still in
progress; it was temporarily paused while the Grozoth cost probe uses its
core and is set to resume automatically on that probe's completion. The
generic switch stays OFF pending the complete two-deck report.

The 58 independent Elementals slower games completed d8 b0 recovery
(`elementals_followup_recovery.DONE=rc=0`): **58/58** recover to at least the
base turn. The play regression is therefore a finite-budget search tradeoff,
not a missing unlimited line. The original +0.029375 turn/game effect and
0.809x real work ratio remain the shipped-setting result. Spirits resumed on
core21 after the Grozoth unit build was paused for host memory headroom; its
independent block and slower-game recovery are still open. Generic PBS remains
OFF, with Recursion's existing opt-in unchanged.

### Independent follow-up complete: the two losses persist (2026-12-29)

The predeclared disjoint 1,600-pair follow-up completed for both decks
(`followup.DONE=rc=0`). `followup_report.py report` gives the paired estimates
below. The intervals use a 2.2414 SE cutoff for the two preselected decks
(97.5% individual intervals, Bonferroni family coverage at least 95%).

| deck | independent pairs | generic minus base turns/game | adjusted interval | slower / faster | real units ratio | CPU ratio |
|---|---:|---:|---:|---:|---:|---:|
| Landfall Elementals | 1,600 | +0.029375 | [+0.01785, +0.04090] | 58 / 11 | 0.809x | 0.710x |
| Spirits | 1,600 | +0.003750 | [+0.00032, +0.00718] | 6 / 0 | 0.785x | 0.793x |

The CPU ratios come from the completed per-game `cpu` field, paired on the
same 1,600 seeds. The Spirits wall-clock ratio is distorted by external host
contention and is not used for this budget tradeoff.

The Spirits result is small, but its independent interval remains above zero;
the earlier positive result is not explained by selection noise alone. The
same conclusion is much stronger for Elementals. Both save real search work
while making shipped-budget play slower. All **58/58** Elementals and **6/6**
Spirits slower follow-up games recovered to at least their base turn at d8 b0
(`elementals_followup_recovery.DONE=rc=0`,
`spirits_followup_recovery.DONE=rc=0`). Thus the loss is finite-budget
search quality, not a missing unlimited line. The predeclared follow-up and
recovery artifacts are under `build/scratch/claude/pbs-noise/`.

**Decision:** keep generic PBS OFF. Recursion's existing opt-in is a separate
deck-specific decision and remains unchanged. The fresh Firebreathing gain
does not justify a global switch that harms these two decks.

### 22 ms reinvestment: Walls (2026-12-29)

The same-seed 800-pair Walls check (`build/scratch/codex/pbs-budget/threshold22.DONE=rc=0`)
compares the shipped 20 ms search, generic PBS at 20 ms, and generic PBS at
22 ms on seeds 85000..85799. The 20 ms PBS arm loses **+0.0050 turns/game**
(paired SE 0.002495; four slower games), with **0.9344x real play units** and
**0.9099x CPU**. At 22 ms the loss shrinks to **+0.0025 turns/game**
(SE 0.001767; two slower games), but real units rise to **0.9938x** base.
Measured CPU is 0.8996x and wall is 0.9103x; the CPU gain relative to the
20 ms arm despite more deterministic work shows why these host timings are
not a sound basis for a global rebaseline. The remaining quality loss is below
the proposed 0.005 cutoff, but a 0.6% unit saving leaves little reason to
enable this for Walls. Both slower 22 ms games (indices 106 and 254) are a
subset of the 20 ms arm's slower games and recovered their T4 base turns in
the existing depth-8 unlimited-budget check (`threshold20_recovery.DONE=rc=0`).
Generic PBS remains OFF.

### Independent Spirits 22 ms check (2026-12-29)

The held-out manifest (`build/scratch/codex/pbs-budget/spirits22_heldout.json`)
finished **1,600 new exact pairs** at seeds 90000..91599. Its 3,200 one-game
rows have complete, unique indices (`spirits22_heldout.DONE=rc=0`). PBS at
22 ms is **+0.001250 turns/game** versus the 20 ms base (paired SE 0.000884;
two slower games, none faster), using **0.8219x real play units** and
**0.8112x CPU**. This corroborates the earlier same-seed 1,600-pair 22 ms
pilot (+0.002500, SE 0.001530; 0.8102x units). Pooling the two disjoint
blocks gives **+0.001875 turns/game** (SE 0.000883; 95% interval
[+0.00014, +0.00361]), **0.8160x real units** and **0.7812x CPU** over
3,200 pairs. The upper interval bound is below the USER's proposed 0.005
warning cutoff, while deterministic work falls about 18%. The point
estimate still favors the base on quality, so this is a measurable tradeoff,
not a quality-neutral change. The same-seed 25 ms pilot nearly eliminated
CPU savings, and Elementals at 22 ms still lost +0.023750 turns/game. These
results do not support a common 22 ms rebaseline; generic PBS remains OFF.
Both slower games in the new held-out block (indices 341 and 823, T4 to T5)
recovered to their base T4 at depth 8 with unlimited budget
(`spirits22_heldout_recovery.DONE=rc=0`). The loss is finite-budget search
allocation, consistent with the prior Spirits recovery.
### Fresh-seed check of the user's rule (2027-01-02, complete)

599 fresh pairs (never used while tuning), hidden order, rule 15 + guard 3: **-0.7980 turns vs today (SE 0.0576; 83 slower,
335 faster; unwon 120 -> 55; 1.208x units)**. Against rule 7: -0.2417 (SE 0.0518, n=600, 1.047x units). Confirms the tuning set
(-0.9724). Partial so far vs rule 15: rule 16 +0.0171 (SE 0.0271, n=117), rule 17 +0.0408 (SE 0.0287, n=98), rule 13 0.000
(SE 0.0711, n=98). Drawing normally (17) shows no gain.

## OUTCOME: what to do with the budget stop (2027-01-02)

- **Generic: OFF.** It is not quality-neutral across the fleet (numbers above).
- **Recursion and Gods: ON** (provider opt-in). Gods approved by the USER: 550 held-out pairs -0.0036 / -0.0091 turns at 0.603x
  units. With the dredge rule, the leak fix and the Loam / dredge-pass savings, Gods is 0.283x Hinata (two-headed 0.55x).
- **Prevent Damage and the 12x ceiling: not adopted.**
- No new value-leaf option is needed: a deck opts in through its provider, after its own A/B.
- Library reserve 3 and no Purphoros rule (USER 2027-01-02). An earlier oddity (three Gods games, seeds 720080, 720231, 720365, won sooner at 20 ms than
  at 200 ms) is gone on the final code: 200 ms minus 20 ms is -0.100 turns (SE 0.036; 8 faster, 0 slower) on 100 fresh games
  (740000+i), and 0 on those three plus 720257 and 720387.
