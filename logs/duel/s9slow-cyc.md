# s9slow-cyc: why S9__Cyclone__EE__01 took 25,488 CPU-s, and what removes it (2026-12-30)

Branch `wip/s9slow-cyc` (off `wip/ctl-int13` bcd172d3d0). Inference first: no builds, no unit-test runs; every changed
file passed `g++ -fsyntax-only`. One single-game replay (of three allowed) of the set9 binary (cc9aa4b3f) through the
small lane, `MTG_DUEL_FC_TRACE=1 MTG_NCK_TRACE=1 MTG_DUEL_STOP_AFTER_ROUND=9`, output `build/scratch/s9slow-cyc/r1/`
(manifest = the set9 job: seed 10410022, game_index 9821, duel seed 10400022). It is faithful: its `[nc-k]` lines equal
set9's (r1 `extra_units=1149665`, r4 `extra_units=5137107`, r5 12104421 / 12138276). It ran ~1.35-1.6x set9's CPU on a
shared box, so it reached r9 A after 7.8 h; I took r9 A's first ~50 minutes (~20% of that half-turn, 121 counterfactual
games) and stopped it there (my own experiment). Tools: `build/scratch/s9slow-cyc/fcgames.py`, `strikes.py`,
`detail.py` split the `[fc-trace]` output into forecast games per real half-turn and classify each game against the
main game of the same sample.

## 0. Summary

* **Where the 25,488 s went (set9 logs).** Cyclone (A) 21,074 s: own searches (the K=8 vote included) 5,242 s (20.6%),
  **its forecasts of Enchanted Evening 14,694 s (57.7%)**, response windows 1,046 s (4.1%). EE (B) 4,414 s, of which
  forecasts of Cyclone 3,018 s. The 80 main forecasts per side are cheap (A ~600 s, B ~641 s). **The counterfactual
  forecast games cost ~14,094 s for A (55.3% of the game) and ~2,377 s for B (9.3%)**: 64.6% together.
* **What those games are (replay, A's forecasts of EE, r1-r8, in forecast game units).** 44.6M units: the 8 main games
  per turn 7.3%; **land/removal counterfactuals 65.7%** (W3-LDF: the forecast replayed without the EE permanents a
  lookahead line removed; 776 games in the whole replay, 207 in r8 A alone); counter replays 26.3% (a Remand struck at
  one of EE's casts; 145 of 196 strikes are in forecast turn 0). **15.8% of all of A's forecast units are exact
  duplicate games** (r4 A: 36%), plus ~4% near-duplicates.
* **Item 1, SOUND FOLD (default ON, `MTG_DUEL_CF_ZONE_FOLD`): the duplicates are zone twins.** The land counterfactual
  is keyed by where each removed card went, so a line that destroyed or sacrificed a land (Ulamog IG, Emrakul's
  annihilator) and one that exiled it (Ulamog CH) play the same forecast twice; with two lands, up to four times. EE
  reads no graveyard, so the copies match turn by turn on casts, board, hand, life and units. The fold keys exile as the
  graveyard when the forecast side cannot tell them apart. Estimated saving: ~1,370 s in r1-r8 plus ~570 s in r9, about
  **1,900 s = ~7.5% of the game** (unit share of each turn's forecast CPU). Commits 82f9e73b45, e936a06083.
* **Item 2, RE-PRICE (default OFF, `MTG_FCAST_CPU_PRICE`, heurarm `FCAST_CPU_PRICE`).** P1 and R1 charge a forecast
  game at its game units, but a forecast unit costs ~14-20x a Cyclone search unit: the budget sees ~1/16 of what the
  forecast games cost. The lever charges `units x MTG_FCAST_CPU_PRICE_MULT` (16). Inert at an unlimited budget. With R1
  on, this is what lets a finite budget bound the 65.7% (land counterfactuals). Commit f371f756c4.
* **Item 3, LOG ONLY (default OFF, `MTG_DUEL_CF_TRACE`):** one `[duel-cf] made set=...` line per counterfactual game
  played, so the remaining distinct counterfactuals can be traced to the removal pattern that opens them (D4 below
  needs it). Commit 95ee3d9d4f.
* **P2 (`MTG_DUEL_CTR_RESUME`, existing, OFF) is worth little here:** the prefix it skips is 1,764k units, 4.0% of A's
  forecast units (~1.4% of the game), because most strikes are in forecast turn 0. D1 below is the shape that reaches
  them.

## 1. Cost breakdown (set9 logs, `[duel-turn]` / `[duel-cost]`)

| round | A cpu s | A dev s | B cpu s | B dev s | notes |
|---|---|---|---|---|---|
| 1 | 208 | 48 | 106 | 58 | |
| 2 | 432 | 204 | 360 | 80 | |
| 3 | 618 | 442 | 17 | 10 | |
| 4 | 1,953 | 1,840 | 219 | 48 | |
| 5 | 2,786 | 2,127 | 687 | 355 | two votes, extra_units 12.1M + 12.1M |
| 6 | 738 | 621 | 225 | 155 | |
| 7 | 2,454 | 2,134 | 554 | 415 | |
| 8 | 1,549 | 1,261 | 1,902 | 1,742 | A's two Remand windows in B's turn: 900 s |
| 9 | 8,958 | 5,960 | 213 | 155 | three votes, 10 / 5 / 2 candidates, extra_units 23.8M + 10.5M + 0.9M |
| 10 | 331 | 56 | 0 | 0 | |

`dalt` in `[duel-cost]` (3,513,325 for A) is a COUNT of lookahead turns that read a counterfactual, not seconds. r9's
searches are not d6 deepening: every ladder pass is d1 (no-leaf twice, rollout twice) and the budget is spent at d1.
The vote lines' `extra_units` are mostly P1's replay charges (each cell pays once for the replays it reads), not search.
The S8 lazy main forecast does not apply (`fc_read=8 fc_made=8` every turn); unread counterfactuals are already free.

## 2. The replay: forecast games per half-turn (game units)

"dup" = identical turn by turn (casts, board, hand, life, units) to an earlier game of the same sample in the same
half-turn. "prefix" = a counter replay's turns before its struck turn (what P2 skips). B's rows are EE's forecasts of
Cyclone; B's counterfactuals are removal alternatives (Force of Vigor / O-Ring lines), and Cyclone's forecasts are not
folded (graveyard-shuffle trait, item 1).

| half-turn | all | main | counter replays (n; prefix) | land/removal cf (n) | exact dups (n) |
|---|---|---|---|---|---|
| r1 A | 401k | 292k | 109k (5; 67k) | 0 | 0 |
| r2 A | 1,245k | 399k | 432k (9; 235k) | 413k (12) | 199k (6) |
| r3 A | 3,086k | 596k | 1,076k (18; 560k) | 1,413k (30) | 267k (3) |
| r4 A | 10,984k | 640k | 936k (18; 161k) | 9,407k (56) | 3,933k (19) |
| r5 A | 8,976k | 508k | 3,256k (37; 479k) | 5,001k (76) | 23k (1) |
| r6 A | 4,118k | 223k | 1,858k (35; 75k) | 1,974k (51) | 44k (6) |
| r7 A | 9,443k | 463k | 3,485k (28; 181k) | 5,493k (109) | 1,557k (28) |
| r8 A | 6,360k | 135k | 591k (31; 6k) | 5,632k (207) | 1,033k (39) |
| r9 A, first ~20% | 4,812k | 115k | 527k (15; 0) | 4,168k (121) | 428k (12) |
| B r1-r8 | 24.8M | 4.6M | 0 | 20.2M (117) | 255k (5) |

A r1-r8: 44.6M units = main 3.26M (7.3%), counter replays 11.74M (26.3%; prefix 1.76M), land/removal cf 29.3M (65.7%),
exact dups 7.06M (15.8%). Near-duplicates (same casts and units within ~2k, not byte-equal: e.g. Sunpetal Grove vs
Temple Garden removed, two lands that make the same colours) add ~2M (~4.5%).

## 3. Mechanisms (code references: the wip/ctl-int13 tree)

**M1. The land counterfactual is keyed by destination, and Cyclone's Eldrazi lines remove EE's lands both ways.**
`RemovalCounterfactual` (src/duel/DuelLandForecast.cpp) keys `ForecastRemovalAlt::cache` by the sorted
`(num, dest, pos)` of every removed starting permanent once any starting land or mana creature is gone; `dest` is read
off the line's state: 0 graveyard (or nowhere), 1 hand, 2 exile, 3 library. EE loses lands in Cyclone's lines to
Ulamog, the Infinite Gyre's cast trigger (destroy), Emrakul's annihilator (sacrifice; `DefenderSacClasses` offers
lands first) and Ulamog, the Ceaseless Hunger's cast trigger (exile two target permanents). The same set reached by a
destroy line and an exile line is two keys and two games; with two lands, up to four (r4 A sample 2: 20 games, 9 of
them copies, three groups of three). `ForecastAlt` already plays every removal to the graveyard.

**M2. Many distinct removal sets.** After the fold the land counterfactuals are still ~50% of A's forecast work: r8 A
played 207 of them (168 distinct). Every scored line that removes a different set of EE permanents opens a new game:
Ulamog CH's target pair, Ulamog IG's target, each annihilator sacrifice candidate `SearchAnnihilator` scores, Toxic
Deluge under Opalescence (EE's enchantments are creatures). Which of these dominates is not visible in the trace (item
3 makes it visible). Each game is computed once per forecast and shared by every vote cell of that world, so the cost is
the COUNT of distinct sets the turn's searches reach.

**M3. Counter replays replay the whole forecast, and most strikes are in its first turn.** `ForecastCounterAlts`
(`CounterAltsFor`) plays the game again from the start with the strike. 145 of the 196 strikes in the replay are in
forecast turn 0 (Cyclone holding Remand during EE's next turn), where P2's resume has nothing to skip.

**M4. The budget cannot see the forecast games.** P1 charges a counter replay at its game units and R1 (OFF) a
land/removal counterfactual; a forecast unit costs ~340-490 us here (r2 A: 8 main games 135 s / 399k units; wall on a
shared box, so an estimate) against ~25 us per Cyclone search unit (5,242 s / 211M units, an upper bound since the 211M
include the charged units). So a charged game weighs ~1/16 of its CPU and an uncharged one nothing; the hold-now reaction
waves stop only on a hard ceiling.

## 4. Items

### Item 1: zone fold of the land/removal counterfactual key (SOUND FOLD, default ON)

* Flag `MTG_DUEL_CF_ZONE_FOLD` (DEFAULT ON; `=0` = the identity check's control arm). Code: `ForecastRemovalAlt::
  zone_blind` (src/duel/DuelChannel.h), set in `FillForecast` (src/duel/DuelRunner.cpp) from `ForecastZoneBlind(st0)`;
  `FoldRemovalZones` runs in `RemovalCounterfactual` before the key is built (src/duel/DuelLandForecast.cpp): exile (2)
  becomes graveyard (0), a hidden card exiled (5) becomes discarded (4), and the game played is the graveyard one. Hand
  (1) and library (3) keep their own keys.
* Premise, on the forecast side's frozen state (player 0): `deck_gy_readers == 0` (the SOUNDNESS-CRITICAL stamp that
  BuildSimKey's graveyard projection rests on: with it clear no key holds player 0's graveyard, and no key holds a plain
  exiled card, so the engine already treats the two start states as one position); no `kZoneGraveyard` stamp (the other
  side reads none of its graveyard); and no graveyard-moving deck trait: `deck_has_gy_shuffle` (Emrakul / Ulamog IG put
  a graveyard land back into the library; no GyReader bit covers it, so Cyclone's own forecasts never fold), dredge, self
  graveyard cast, madness, the three reanimation triggers, graveyard land play. Fails closed on an unstamped state.
* Unit test: test/unit/test_w3_ldf.cpp "S9SLOW-CYC zone fold ..." (premise cases, an exiled then a destroyed land read
  one game when blind and two when not, a bounce never folds).
* Removes: the exact duplicates of section 2 for EE (7.06M of A's 44.6M units in r1-r8; 428k of 4.8M in r9's first 20%).
* Set9 seqs it changes: none in outcome (identity). It removes forecast games wherever a lookahead line removes a land of
  a no-graveyard-reader side both ways (here Cyclone's forecasts of EE in r2-r9).
* **Repro the combined build must confirm** (same duel digest with the flag on and `=0`, fewer forecast games):
  `S9__Cyclone__EE__01` (`build/scratch/s9slow-cyc/r1/manifest.json`; `--seed 10410022 --game-index 9821`, duel seed
  10400022) with `MTG_DUEL_FC_TRACE=1 MTG_DUEL_STOP_AFTER_ROUND=4`: the `[fc-trace] ... start` lines of r2 A drop 29 ->
  23 and of r4 A 82 -> 63, and every `[nc-k]` / `[duel-turn]` field except cpu_ms / dev_ms is unchanged. If the counts do
  not drop, EE's state is not stamped zone-blind (check `deck_gy_readers` and the trait bools on EE's state).

### Item 2: CPU price of a charged forecast game (RE-PRICE, default OFF)

* Flag `MTG_FCAST_CPU_PRICE` (DEFAULT OFF; heurarm slot `FCAST_CPU_PRICE`), multiplier `MTG_FCAST_CPU_PRICE_MULT`
  (value-carrying, default 16, at least 1). Code: `FcastPriceUnits` (src/duel/DuelLandForecast.cpp), applied in P1
  `hold::ChargeCtrReplay` (src/duel/DuelHold.cpp) and R1 `ChargeForecastCf`, each after its own null-budget return, so
  it is inert at an unlimited budget; deterministic. Unit test "S9SLOW-CYC forecast CPU price ...".
* A play change at every finite budget: a binding budget stops the hold-now reaction fan sooner, and with R1 on it also
  stops lines from opening new land counterfactuals once they have paid for them. Adoption: held-out A/B on the
  forecast-heavy pairs (Cyclone vs EE both seats, EE vs Stompy / Merfolk), arms {R1 off, R1 on, R1 on + price}, then DPE /
  d8 b0 on any slower game, then the USER's call.

### Item 3: `[duel-cf]` trace (LOG ONLY, default OFF)

`MTG_DUEL_CF_TRACE=1` prints `[duel-cf] made set=<owner num>:<dest>:<pos>,... line_turn=<t> units=<u>` once per land /
removal counterfactual game played. Changes no game.

## 5. Designs (not implemented)

* **D1 (sound with P2's cache scope, larger): turn-start decision memo for counter replays.** With P2's per-turn cache
  scope the first executor decision of forecast turn f is a pure function of the turn-start snapshot, and a strike at f
  shares that snapshot with the main game. Memoise that decision's result per snapshot (and snapshot turn 0 too, after
  the determinisation) and a strike replay skips its struck turn's first search, which is the part P2 cannot reach and
  the bulk of a turn-0 strike's first turn. Target: the 26.3% counter-replay share. Needs P2's VERIFY-style identity check.
* **D2 (sound, larger): functional-twin land fold.** Two removed lands with the same mana abilities and state and no
  attachments (Sunpetal Grove and Temple Garden on the battlefield) give games equal up to renumbering (~4.5%). Needs the
  forecast output renumbered (the end views carry projection numbers) and a per-card equivalence predicate.
* **D3 (heuristic prune, USER; = slow-cases P3 / forecast-cost L2, question already open): restrict which forecast
  casts Remand may strike.** Turn-0 strikes are 145 of 196 here.
* **D4 (heuristic prune, USER, after item 3's data): fewer removal sets per lookahead.** If `[duel-cf]` shows that
  annihilator sacrifice candidates or Ulamog CH target pairs open most of the distinct sets, a provider order/restriction
  of those choices in the OTHER side's lookahead (for example the defender's sacrifice classes capped at the leaf's best
  few, or CH's targets restricted to EE's lock pieces first) bounds M2. Lossy; needs the held-out A/B and the USER's ruling.

## 6. Other findings

* **Latent TT soundness gap (not fixed here, flagged):** `deck_has_gy_shuffle` (Emrakul, Ulamog IG) reads the graveyard
  (its contents shuffle into the library) but sets no GyReader bit, so for Unpredictable Cyclone (player 0, `deck_gy_
  readers` 0) BuildSimKey merges states that differ only in the graveyard although an Emrakul-to-graveyard event later
  gives them different libraries. Rare in play (Emrakul must reach the graveyard), but it is the kind of reader the
  GyReader contract says must have a bit (`GyR_SelfSize`-like or `GyR_AllNames` for gy-shuffle decks).
* The fc-trace wall per game exceeds the half-turn's CPU on a shared box; units are the comparable measure.
