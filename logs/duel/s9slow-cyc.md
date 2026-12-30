# s9slow-cyc: why S9__Cyclone__EE__01 took 25,488 CPU-s, and what removes it (2026-12-30)

Branch `wip/s9slow-cyc` (off `wip/ctl-int13` bcd172d3d0). Inference first: no builds, no unit-test runs here; every
changed file passed `g++ -fsyntax-only`. One single-game replay (of three allowed) on the set9 binary (cc9aa4b3f),
through the small lane, with `MTG_DUEL_FC_TRACE=1 MTG_NCK_TRACE=1 MTG_DUEL_STOP_AFTER_ROUND=9`:
`build/scratch/s9slow-cyc/r1/` (manifest = the set9 job; seed 10410022, game_index 9821, duel seed 10400022). It is
faithful: every `[nc-k]` line so far equals set9's (r1 `extra_units=1149665`, r4 `extra_units=5137107`); it runs ~1.35x
set9's CPU (a shared box). Tools: `build/scratch/s9slow-cyc/fcgames.py` / `strikes.py` / `detail.py` segment the
`[fc-trace]` output into forecast games per real half-turn and classify each against the same sample's main game.

## 0. Summary

* **Where the 25,488 s went (set9 logs).** Cyclone (A) 21,074 s: own searches (incl. the K=8 vote) 5,242 s (20.6% of
  the game), **its forecasts of Enchanted Evening 14,694 s (57.7%)**, response windows 1,046 s (4.1%). EE (B) 4,414 s
  (forecasts of Cyclone 3,018 s). The 80 main forecasts per side are cheap (A ~600 s, B ~641 s): the **counterfactual
  forecast games are ~14,094 s for A (55.3% of the game) and ~2,377 s for B (9.3%)**, 64.6% together.
* **What the counterfactual games are (replay, r1-r4 A, in game units).** Per Cyclone turn: the 8 main games, the
  counter replays (a Remand struck at one of EE's casts: the whole forecast game replayed), and the land/removal
  counterfactuals (W3-LDF: the forecast replayed without the EE lands a lookahead line removed: Ulamog's cast trigger,
  Emrakul's annihilator). See the table in section 2. In r4 A the land counterfactuals are **86% of the turn's forecast
  units**, and **36% of all its forecast units are exact duplicate games**.
* **Item 1 (SOUND FOLD, default ON, `MTG_DUEL_CF_ZONE_FOLD`): the duplicates are zone twins.** The land counterfactual
  is keyed by where each removed card went, so a line that destroyed/sacrificed a land (Ulamog IG, Emrakul) and one that
  exiled it (Ulamog CH) play the same forecast twice; with two lands removed, up to four times. EE reads no graveyard,
  so the games are identical (same casts, boards, hands, life and units, turn by turn). The fold keys exile as the
  graveyard when the forecast side's deck reads no graveyard (`deck_gy_readers == 0`, the premise BuildSimKey already
  rests on) and the other side reads none of its graveyard. Removes the duplicate games: r2 A 6 of 29 games, r4 A 19 of
  82 games = 3.93M of 10.98M forecast units (~36% of the turn's forecast work). Commits 82f9e73b45 + e936a06083.
* **Item 2 (RE-PRICE, default OFF, `MTG_FCAST_CPU_PRICE`, heurarm `FCAST_CPU_PRICE`).** P1 / R1 charge a forecast game
  at its game units, but a forecast unit costs ~14-20x a Cyclone search unit, so the budget sees ~1/16 of what it spends.
  The lever charges `units x MTG_FCAST_CPU_PRICE_MULT` (16). Inert at an unlimited budget. Commit f371f756c4.
* **Recommendation (existing lever, no new code): P2 `MTG_DUEL_CTR_RESUME`.** Half of every counter replay is an exact
  replay of the main game's prefix (r1-r4 A: 1,023k of 2,553k replay units, 40%). See section 4.

PENDING (replay still running): r5-r9 numbers; the inside view of r9.

## 1. Cost breakdown from the set9 logs

(pending final table)

## 2. The replay: forecast games per Cyclone turn

Units are the forecast games' own search units (`[fc-trace] turn k done ... units=`, cumulative per game). Wall is not
used (the box is shared). "dup" = a game identical turn by turn (casts, board, hand, life, units) to an earlier game of
the same sample in the same half-turn. "prefix" = the units of a counter replay's turns before its struck turn, which
are the main game's own turns.

| half-turn | all units | main | counter replays (n; prefix) | land/removal cf (n) | exact dups (n) |
|---|---|---|---|---|---|
| r1 A | 401k | 292k | 109k (5; 67k) | 0 | 0 |
| r2 A | 1,245k | 399k | 432k (9; 235k) | 413k (12) | 199k (6) |
| r3 A | 3,086k | 596k | 1,076k (18; 560k) | 1,413k (30) | 267k (3) |
| r4 A | 10,984k | 640k | 936k (18; 161k) | 9,407k (56) | 3,933k (19) |

EE's forecasts of Cyclone (B) are main games only through r3 (EE never reads a counterfactual of Cyclone there).

## 3. Mechanisms (code references are to the wip/ctl-int13 tree)

**M1. The land counterfactual is keyed by destination, and Cyclone's Eldrazi lines remove EE's lands both ways.**
`RemovalCounterfactual` (src/duel/DuelLandForecast.cpp) keys `ForecastRemovalAlt::cache` by the sorted
`(num, dest, pos)` of every removed starting permanent once any starting land (or mana creature) is gone; `dest` is read
off the line's state: 0 graveyard (also "nowhere"), 1 hand, 2 exile, 3 library. In Cyclone's lookahead lines EE loses
lands to Ulamog, the Infinite Gyre's cast trigger (destroy: graveyard), Emrakul's annihilator (sacrifice: graveyard;
`DefenderSacClasses` offers lands first) and Ulamog, the Ceaseless Hunger's cast trigger (exile two target permanents:
exile). The same removed set reached by a destroy line and an exile line is two keys and two forecast games; with two
lands removed, up to four. EE's deck reads no graveyard and no other trait moves a card out of one, so the games are
identical: in the replay every such group matches turn by turn on casts, board, hand, life AND units (r4 A sample 2: 20
games, 9 of them copies, three groups of three). `ForecastAlt` (the removal alternative, `FillForecast`) already plays
every removal to the graveyard whatever the line did.

**M2. Counter replays replay the whole forecast.** A Remand held in the lookahead strikes one of EE's forecast casts;
the replay (`ForecastCounterAlts`, `CounterAltsFor`) plays the forecast game again from its start with the strike, so the
turns before the struck one are recomputed although they equal the main game's. P2 (`MTG_DUEL_CTR_RESUME`, OFF) resumes
from the main game's turn-start snapshot; it cannot help a strike in forecast turn 0 (no snapshot), and r5 A's strikes
are nearly all turn-0 strikes (Cyclone holds Remand during EE's next turn).

**M3. The budget cannot see the forecast games.** P1 charges a counter replay at its game units, R1 (OFF) a land/removal
counterfactual; a forecast game unit costs ~340-490 us here against ~25 us for a Cyclone search unit, so a charged game
weighs ~1/16 of its CPU, and an uncharged one (R1 off) nothing. The hold-now reaction waves stop only on a hard ceiling,
and the K = 8 vote's cells each read their world's games: the vote lines' `extra_units` (5.1M in r4, 12.1M + 12.1M in
r5, 19.4M + 13.1M in r7, 23.8M + 10.5M in r9) are mostly these charges, not search.

**Not the cause.** r9's searches are not d6 deepening: every pass of the ladder is d1 (no-leaf twice, rollout twice) and
the budget is spent at d1. `dalt` in `[duel-cost]` (3,513,325 for A) is a COUNT of lookahead turns that read a
counterfactual, not seconds. The S8 lazy main forecast (`MTG_FCAST_LAZY`) does not apply: every turn reads all 8 mains
(`fc_read=8 fc_made=8`); unread counterfactuals are already free (lazy).

## 4. Items

### Item 1: zone fold of the land/removal counterfactual key (SOUND FOLD, default ON)

* Flag `MTG_DUEL_CF_ZONE_FOLD` (DEFAULT ON; `=0` = the identity check's control arm). Code:
  `ForecastRemovalAlt::zone_blind` (src/duel/DuelChannel.h), set in `FillForecast` (src/duel/DuelRunner.cpp) from
  `ForecastZoneBlind(st0)`; `FoldRemovalZones` applied in `RemovalCounterfactual` before the key is built
  (src/duel/DuelLandForecast.cpp). Exile (2) becomes graveyard (0), a hidden card exiled (5) becomes discarded (4); the
  game played is the graveyard one. Hand (1) and library (3) keep their own keys.
* Premise (`ForecastZoneBlind`, on the forecast side's frozen state, player 0): `deck_gy_readers == 0` (the
  SOUNDNESS-CRITICAL stamp BuildSimKey's graveyard projection rests on: with it clear no key holds player 0's graveyard,
  and no key holds a plain exiled card); no `kZoneGraveyard` stamp (the other side's list reads none of its graveyard);
  and no graveyard-moving deck trait: `deck_has_gy_shuffle` (Emrakul / Ulamog IG put a graveyard land back into the
  library: NOT covered by any GyReader bit, so Cyclone's own forecasts never fold), dredge, self graveyard cast,
  madness, the three reanimation triggers, graveyard land play. Fails closed on an unstamped state.
* Classification: sound identity fold. Unit test: test/unit/test_w3_ldf.cpp "S9SLOW-CYC zone fold ...".
* What it removes in this game: every duplicate land counterfactual of Cyclone's forecasts of EE. Measured (replay):
  r2 A 199k of 1,245k forecast units; r3 A 267k of 3,086k; r4 A 3,933k of 10,984k (36%). (r5+ pending.)
* Set9 games it changes: none in outcome (identity); it removes forecast games in every game where a lookahead line
  removes a land of a no-graveyard-reader side two ways (Cyclone vs EE and EE vs Cyclone's forecasts of EE; Ulamog CH /
  IG / Emrakul / any destroy-and-exile pair in other decks).
* Repro for the combined build (must give the SAME duel digest with the flag on and `=0`, and fewer forecast games):
  `S9__Cyclone__EE__01` (manifest `build/scratch/s9slow-cyc/r1/manifest.json`, i.e. `--seed 10410022 --game-index
  9821`, duel seed 10400022), `MTG_DUEL_FC_TRACE=1 MTG_DUEL_STOP_AFTER_ROUND=4`: the count of `[fc-trace] ... start`
  lines before the r4 A `[duel-turn]` line drops by the duplicates (r2 A 29 -> 23, r4 A 82 -> 63) and every `[nc-k]` /
  `[duel-turn]` line except cpu/dev ms is unchanged.

### Item 2: CPU price of a charged forecast game (RE-PRICE, default OFF)

* Flag `MTG_FCAST_CPU_PRICE` (DEFAULT OFF; heurarm slot `FCAST_CPU_PRICE`), multiplier `MTG_FCAST_CPU_PRICE_MULT`
  (value-carrying, default 16, >= 1). Code: `FcastPriceUnits` (src/duel/DuelLandForecast.cpp), applied in P1
  `hold::ChargeCtrReplay` (src/duel/DuelHold.cpp) and R1 `ChargeForecastCf`. Both return before reading the units when
  `TurnSolver::DecisionBudget()` is null, so it is inert at an unlimited budget; deterministic.
* Why 16: forecast game units here cost ~340-490 us of CPU (r2 A: main 135 s / 399k units, counter replays 286 s /
  587k... wall on a shared box, so an estimate), Cyclone's own search ~25 us per unit (5,242 s / 211M units, an upper
  bound since the 211M include the charged units).
* A play change at every finite budget: a binding budget stops the hold-now reaction fan (and, with R1 on, the lines that
  open land counterfactuals) sooner. Adoption = held-out A/B on the pairs with forecast-heavy sides (Cyclone vs EE both
  seats, EE vs Stompy/Merfolk) + DPE / d8 b0 on any slower game, then the USER's call. Unit test: "S9SLOW-CYC forecast
  CPU price ...".

### Recommendation: adopt-test P2 (`MTG_DUEL_CTR_RESUME`, existing, OFF)

Counter replays in r1-r4 A: 2,553k units, of which 1,023k (40%) are the exact prefix (turns before the struck one) that
P2 would resume past. In r5 A almost every strike is in forecast turn 0, so P2 saves little there (section 2). P2 needs
its per-turn cache scope (a small forecast play change) and `MTG_DUEL_CTR_RESUME_VERIFY` for the identity check.

## 5. Designs (not implemented; heuristic or larger)

* **D1 (sound with P2, larger): turn-start decision memo for counter replays.** Under P2's per-turn cache scope the
  first executor decision of forecast turn f is a pure function of the turn-start snapshot, which a strike at f shares
  with the main game. Memoising that decision's result per snapshot would let a strike replay skip the struck turn's
  first search too -- the part P2 cannot reach, and the whole cost of a turn-0 strike's first decision (r5 A). Needs the
  snapshot at turn 0 (after the determinisation) and an identity check (VERIFY mode as P2's).
* **D2 (heuristic prune, USER): one land counterfactual per removed COUNT of identical lands.** After the zone fold the
  land counterfactuals are still ~2/3 of r4 A's forecast work: Ulamog CH's two targets give one game per pair of EE
  permanents. Lands with the same name, state and no attachments are interchangeable up to renumbering; folding them
  needs the forecast output renumbered (the end views carry projection numbers), so it is a larger change, and a
  coarser fold (by land count only) is lossy (colours). Data needed: which removed sets the lookahead reaches per vote.
* **D3 (= slow-cases P3 / forecast-cost L2, USER question already open): restrict which forecast casts Remand may
  strike.** Unchanged; r5 A's turn-0 strikes are where it would bite.
