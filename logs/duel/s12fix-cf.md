# s12fix-cf: Enchanted Evening's counterfactual forecasts of Unpredictable Cyclone (FIX-QUEUE #26; #6 and #14 as context)

Branch `wip/s12fix-cf`, based on `wip/ctl-int13kc` 72048bd8c3 (the int13k-c combined tree; parent's exception to the brief).
Nothing was built: the int13k-c binary did not exist yet (`build/scratch/int13kc/logs/build.DONE` absent), so the two
measurement replays ran on **`build/scratch/int13k/mtg-int13k-a`** (lacks the int13k-b/-c fixes; noted wherever a number
comes from it). Code checked with `-fsyntax-only` through the lane (3 files, 0 errors). Scratch:
`build/scratch/s12fix-cf/` (r1 = default, r1s = `MTG_DUEL_CTR_RESUME=1`, tools/ = the attribution scripts).

USER rulings this work rests on (verbatim, 2026-12-31):
* *"Ideally the median would be closer to 5 seconds, but we can make do with 10 if needed. I also agree that we don't
  want it taking longer than a minute to make its plays."*
* *"I strongly suspect we'll need prunes rather than just budget limitations. I don't want to sacrifice too much quality
  to a budget so we should aim to help the search out with prunes rather than just cutting it short. ... If we do set a
  budget it should be relatively permissive to ensure we only sacrifice on quality in cases that are really difficult.
  (and maybe flag those as potential cases to prune) I don't think cutting the forecast games or turns is a particularly
  good idea because it misses too much."*
* Prune item 1, not ruled: *"I'm not entirely sure how this impacts things, so it is difficult to rule fully. The problem
  is that they might not impact this turn, but would in a future turn?"* (the explanation owed is section 1 below and
  `logs/duel/prunes-ee/E-addcf.md`).
* Sound folds default ON; lossy levers default OFF until an A/B and the USER agree. Determinism; no clock in play.

## 0. The measurement (S10r__Cyclone__EE__00, round 1 = Enchanted Evening's T1 on the play; int13k-a)

`build/scratch/s12fix-cf/r1/`: the set-11 job, `stop_after_round 1`, one lane slot, `MTG_DUEL_CF_TRACE=1 MTG_DUEL_DCOST=1
MTG_DUEL_FC_TRACE=1` (all log only). Its EE turn reproduces set 11's (1,183 s cpu / 1,095 s dev here; 1,090 / 1,012 in set
11; same vote: 17 candidates, 2 completeness rounds, same pick). Stopped by me after EE's turn (Cyclone's r1 not needed).

| what | number | source |
|---|---|---|
| EE turn CPU | 1,183 s; forecasts 1,095 s (93%) | `[duel-turn]` |
| main forecasts (8 worlds) | 102.5 s, 8 games | `[duel-dcost]` fc_main |
| **addition counterfactual games** | **992 s, 81 games, 10.47M units (84% of the turn)** | `[duel-dcost]` fc_add |
| land / removal / hand / counter sets | 0 | fc_set / fc_alt / fc_ctr |
| where the vote's wall went | stage 1 (worlds 1..7's own searches) 1,289 s of 1,427 s; stage 2 24 s; completeness 47 s | `[nc-k-wall]` |
| addition games by latest entry round | at=3: 63 games, 8.22M u (79%); at=2: 9, 1.00M; at=1: 9, 1.24M | `tools/rounds.py` |
| rounds before the latest entry round (identical to the parent's) | **7.42M u = 70.9%** of the addition units | `tools/rounds.py` |
| ...of which the parent game was already made earlier in the same forecast | **5.60M u = 53.5%** | `tools/resume_gain.py` |
| addition games whose output equals the world's main forecast exactly | 60 of 81 | `[duel-cf]` sig |
| units of games repeating an earlier output of the same forecast | 80.3% | sig |
| addition units per world's forecast | 4.3x - 24.1x EE's 90,000-unit decision budget (5.9x - 15.8x its main game) | per `fc=` |
| Cyclone's own forecast decisions (the fs root of each forecast turn) | 207 of 276 forecast turns bound their budget; **used 3.0x the 18,000-unit limit on average, max 9.2x** (11.2M used vs 3.7M limit) | `[budget-bind] fc=1` |

Set 11's worst turns (from `logs/duel/set11-review/Cyclone-EE.md`, same shape, ~14x this turn): S10r__Cyclone__EE__00 EE r2
14,201 s, r3 14,233 s, r4 8,240 s (all 8 worlds agree), r5 5,037 s (all agree); S10r__EE__Cyclone__01 EE r3 21,989 s and
r4 16 h+ unfinished.

## 1. Q1: what the counterfactual games are for, and which decision consumes them

**They are the opponent's development forecast replayed with the permanents OUR line added.** The forecast of Cyclone is
played once per world before EE's turn, against EE's board as it stood (`DuelRunner.cpp` `FillForecast` / `MakeForecast`).
A permanent EE's line casts during the search (Sterling Grove, Opalescence, Parallax Wave, Enchanted Evening, Presence,
Exploration) is on no forecast board, so nothing in Cyclone's forecast could answer it. Gap B (s9fix-cycgap) fixed that:
when an EE lookahead line crosses into Cyclone's notional turn k with such an addition, it reads Cyclone's forecast
**replayed with the addition projected onto Cyclone's board from the round it entered** (`at`).

* Consumer: the race lookahead hook inside EE's own search, `DuelChannel.cpp:5209` `LookaheadOpponentCombatImpl`, line
  5265 `RemovalCounterfactual(s, F, ...)`; it reads that game's round k (`:5332` `ft = &(*src)[k - 1]`) and round k-1's
  end board. What it takes from round k: Cyclone's attackers, the hits on our permanents (Ulamog's exile, annihilator,
  Toxic Deluge on animated enchantments), its burn and whether it killed us -- i.e. the VALUE of every EE line that lives
  through a Cyclone turn.
* Producer: `DuelLandForecast.cpp:681` `RemovalCounterfactual`; the addition scan is `:724-780` (eligible = ours, nontoken,
  nonland, printed noncreature, not an Aura; `at = entered_this_turn ? k : 1` at `:743`); the set key is every removal +
  hand entry + addition; one lazy game per distinct key per world's forecast (`:982` `call_once`).
* Maker: `DuelRunner.cpp:5661` `ra->make_u`: a copy of Cyclone's engine plays the set game with `PlayForecast`
  (`:4651`), Cyclone's own searches at its model depth/budget (`:4681`, d6 / 20 ms here) for `turns` rounds (3), truncated
  to `at` rounds when the latest addition enters at round 2 (`MTG_DUEL_FC_ADD_TRUNC`).
* **Which decision:** every EE search -- the NC-K vote's stage-1 world searches (`AIEngine.cpp:5828` / `:6076`, each on its
  world's forecast via `nck::InstallSample(k)`), its scoring cells and completeness rounds. 90% of the vote's wall is stage 1.

So for the USER's open prune item 1 ("they might not impact this turn, but would in a future turn?"): yes. An addition
entering in EE's turn T+1 of a line (at=2) is read at crossing 2, one entering in T+2 at crossing 3; each is Cyclone's
answer to what EE will have on board in that future turn.

## 2. Q2: why they run when the vote is already unanimous -- no sound skip

In S10r__Cyclone__EE__00 r4 the `[nc-k]` line is `agree0=8 proposed=1 cands=1 rounds=0 extra_units=0`: there was NO vote
(`AIEngine.cpp:6305` `vote_on` false, no stage 2, no completeness round), yet the turn cost 8,240 s. The whole cost is
the eight stage-1 searches themselves, and each of them reads the addition games **inside** its own search to value its
lines. "All 8 agree" is the OUTPUT of eight searches that already consumed the counterfactuals; there is no point before
them at which the agreement is known.

* **Skip: not sound.** A world's proposal is the argmax of line values that include the counterfactual reads. Reading the
  plain forecast instead changes those values (21 of 81 addition games in r1 give an output different from the main game,
  and those are exactly the games where Cyclone answers the addition), so the same world may propose another plan.
* **Defer (search with the plain forecast, then re-check only the agreed plan with the counterfactuals): not sound.** The
  re-check can confirm the agreed plan's own value, but not that a plan ranked lower without the counterfactuals is not
  better with them.
* **Bound (alpha-beta style): not available.** A counterfactual can move a line's value in either direction (Cyclone's
  Ulamog exiling our Grove makes the line worse; our Opalescence + Enchanted Evening killing Cyclone's lands makes
  Cyclone's forecast weaker and the line better), so there is no forecast-independent upper bound to cut against.

Conclusion: the unanimous turns are not a separate case. They are expensive for the same reason as every other EE turn
here: each world's search reaches many distinct addition sets, and each set is a whole Cyclone game.

## 3. Q3: what makes each counterfactual game expensive

1. **It is a full Cyclone game of up to 3 turns with Cyclone's own searches** (12.3 s CPU per addition game on average in
   r1 on a loaded box; ~95 us per game unit).
2. **Most of it replays rounds nobody changed.** 79% of the addition units are sets whose latest addition enters at round
   3 (EE's T+2 in the line); their rounds 1-2 are byte-identical to the game without that addition, and 70.9% of all
   addition units are such prefix rounds. This is the sound cut (section 4).
3. **Cyclone's forecast decisions overrun their own budget 3x on average (max 9.2x).** Each forecast turn is essentially
   one searched main-phase decision (the fs root), limit 18,000 units, used 21,000-165,000 (`[budget-bind] fc=1`, 207 of
   276 forecast turns). The overrun is bounded only by the priced decision ceiling (`MTG_DECISION_PRICED_X`, 100x). This is
   where the "huge Cyclone menus" (memspike: up to 1,384 root options) land: the Ponder / dig turns are the 9x ones.
   Not coded here (a change to the forecast side's search, not to the counterfactuals); see question Q3 below.
4. **Many addition games re-derive an answer the forecast already had** (60 of 81 equal the main game). Prior work
   (`logs/duel/duel-cfcost.md` section 2) showed no sound read-set memo exists (TT keys, plan-cache bytes, index shifts);
   nothing new here changes that. One new narrow observation: the same card in different copies (Enchantress's Presence
   #8, #10, #11 entering at round 3 in world 0) is three keys and three games with identical output. Folding them needs a
   proof that no engine decision depends on a projection's card number; not attempted.

## 4. Fix 1 (SOUND): the addition prefix resume -- `MTG_DUEL_FC_ADD_RESUME`, DEFAULT ON, live only under `MTG_DUEL_CTR_RESUME`

**Mechanism.** An addition entering at round a >= 2 is inserted at the start of round a (`InsertForecastAdditions`, called
at the top of `PlayForecast`'s round loop), and the game is causal, so rounds 1 .. a-1 of the game of set S are those of
the game of S's PARENT = S without its round-a additions (the main game when nothing else is in S). Under
`MTG_DUEL_CTR_RESUME`'s per-turn cache scope every forecast round starts from cleared per-game caches, so the round-a start
state (game state, engine copy, digest logger, unit meter: `FcSnap`) is all the rest of the game depends on. S's game then
RESUMES from the parent's snapshot and plays only rounds a .. end. It plays no fewer games and no shorter ones: every set
still gets exactly its own game, byte for byte. The counter-replay resume (`MTG_DUEL_CTR_RESUME`, slow-cases P2) already
uses the same `PlayForecast` resume path and passed its identity check (int11 2.18: 10/10 `same=1`).

**Code** (commit on this branch):
* `DuelRunner.cpp` `FcSnapStore`: `from` (record only the indices a child can use) and `final_at` (a set game truncated by
  `MTG_DUEL_FC_ADD_TRUNC` also records the state after its last round, exactly as the loop top would: cache scope, then
  snapshot).
* `DuelRunner.cpp` `FcAddResumeReg` + the maker (`ra->make_u`): a per-forecast registry of set games' stores keyed by the
  set key (the main game's `main_snaps` under the empty key). A set with latest entry round a >= 2 resumes when its parent's
  store is filled and holds index a-1 AND the parent's set equals the child without its round-a additions with every
  projection compared as a whole `Permanent` (`FcAddIsParent`; the key itself holds only a 24-bit hash). Otherwise it plays
  from the start, as before. At most `MTG_DUEL_FC_ADD_RESUME_MAX` (64) stores per forecast (memory bound; each holds one or
  two snapshots). Whether a given game resumed can depend on thread timing in the parallel route, but the result cannot:
  resumed and from-start games are identical, units included.
* `MTG_DUEL_FC_ADD_RESUME_VERIFY` (diagnostic, off): a resumable game is also played from the start; the from-start one is
  used, and `[cf-resume] verify ... same=0/1 units=a/b` is printed. `MTG_DUEL_CF_TRACE=1` adds `[cf-resume] ... max_at=
  resume_at= recorded=`. `MTG_DUEL_PRUNE_STATS=1` adds `add_resume=` / `add_resume_rounds=` to `[duel-prune-stats]`.
* Pure helpers (`DuelChannel.h`): `FcSetKey`, `FcAddMaxAt`, `FcAddParentKey`, `FcAddIsParent`.

**Saving on r1:** 53.5% of the addition units with the parents actually made earlier (70.9% if every parent existed).
The saving is not yet measured as CPU (no binary with the lever).

**Default.** `MTG_DUEL_FC_ADD_RESUME` is ON (sound identity fold), but it does nothing until `MTG_DUEL_CTR_RESUME` is on,
and that flag's per-turn cache scope IS a play change (each forecast round searches from cold caches). That flag is the
USER's call; see Q1. The comparison run below measures what the scope changes.

**Per-turn cache scope, measured (r1s = r1 + `MTG_DUEL_CTR_RESUME=1`, int13k-a; section 9):** same EE decision, but the cold per-round caches make every forecast game ~28% more expensive (addition units 10.47M -> 13.38M). Net of that, Fix 1 on top of the scope should land near 13.38M x (1 - 0.535) = ~6.2M addition units, i.e. **~40% below today's default** (estimate; the resume share is measured on the default run's games).

## 5. Fix 2 (LOSSY, default OFF): the permissive flagged allowance -- `MTG_DUEL_CF_ALLOW`

The USER's "permissive budget that flags each case it cuts" shape. Per SEARCH (one decision epoch: a world's stage-1
search, a vote cell, a completeness round; the same scope FCOST R1's once-per-decision charge uses), the addition-set
games it reads are counted in game units, once per set on the search's first read, whether that read played the game or
found it made. While the count is under `MTG_DUEL_CF_ALLOW_MULT` (default 64) x the search's decision budget, every new set
is read as today. Past it, a new set is read WITHOUT its additions -- exactly the read `MTG_DUEL_FC_ADD_CF=0` gives (the
removal / hand set's game, else ForecastAlt / the forecast; the answer that 60 of 81 addition games in r1 reproduce anyway)
-- and the cut is flagged:
* `[cf-allow] cut job=<job> line_turn=<T> cuts=<n> spent=<units> allow=<units> budget=<units> base_units=<main game units>
  set=<num:dest:pos,...>` at the 1st, 2nd, 4th, 8th ... cut of each search (a bounded log; the set names the additions
  that were dropped, i.e. the prune candidates), and `[cf-allow] total cuts=<n> searches=<n>` at process exit.
* Inert at an unlimited budget (no decision budget, nothing cut: every line stays findable at a large budget), and a larger
  budget admits proportionally more. Deterministic (units; one thread per search). The search's own budget is NOT charged,
  so it is never cut short by this lever. Not applied to a prefetch twin's discarded reads.
* Code: `DuelLandForecast.cpp` `CfAllowOn` / `CfAllowAdmits` / the admission in `RemovalCounterfactual` (after the two
  existing admissions, before the build).

**What 64x means, from r1:** the largest world's addition units over the whole vote were 24.1x the 90,000-unit budget, so
at 64x **nothing in r1 is cut** (permissive, as ruled). Set 11's r2/r3 turns are ~14x r1's counterfactual CPU (~200-250x
budget per world if spread evenly), so 64x would cut roughly the last two-thirds of the new addition sets in those
searches; with Fix 1 on, the same allowance buys ~2x the games' worth of CPU (it charges the nominal units of a resumed
game). It does not reach the 60 s target by itself: r1 alone is 992 s of addition CPU (about 125 s of wall on 8 parallel
lanes), well under the allowance. The 60 s target needs the per-game cost down too (Fix 1, and question Q3).

## 6. Unit tests (`test/unit/test_s12fix_cf.cpp`, registered in CMakeLists.txt; syntax-checked, not built)

1. `s12fix-cf: flag defaults` -- `FcAddResumeOn()` true, `CfAllowOn()` false (unless set in the environment).
2. `s12fix-cf: a set's key, its latest entry round and its parent's key` -- `FcSetKey` / `FcAddMaxAt` / `FcAddParentKey`.
3. `s12fix-cf: a parent must equal the child without its latest additions, projections included` -- `FcAddIsParent`,
   including a same-key different-projection (hash collision) case and the empty (main game) parent.
4. `s12fix-cf: the permissive allowance admits while the search's units are under it, and always when unlimited`.
5. `s12fix-cf: an addition set resumed from its parent's snapshot equals the game from the start` -- Enchanted Evening's
   forecast (the existing counter-resume test's fixture), per-turn cache scope forced on: case 0 parent = no addition,
   child adds a projection at round 3 (resume at index 2); case 1 a truncated parent {A@2} recorded with the state after
   its last round, child {A@2, B@3}. The turns' fingerprint and the units of the resumed child equal the child from the
   start (`DuelAddResumeCheckForTest` in DuelRunner.cpp).

## 7. Repros for the int13k-c build (manifests in `logs/duel/s12fix-cf/`; run through the lane, one slot)

```
bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots 1 --cap-gb 6 -- env -C <tree> env MTG_PGO=0 <ENV> <binary> \
  --batch <manifest> --threads 1 --cards-json /workspaces/MagicDeckTester/build/scratch/duel/set11/cards.json \
  --game-log-dir <dir> --game-trace-dir <dir>
```

| # | manifest | ENV | expected |
|---|---|---|---|
| A identity | `cyc_ee00_r1.json` (S10r__Cyclone__EE__00, stop 1) | `MTG_DUEL_CTR_RESUME=1 MTG_DUEL_FC_ADD_RESUME_VERIFY=1 MTG_DUEL_CF_TRACE=1 MTG_DUEL_PRUNE_STATS=1` | every `[cf-resume] verify` line `same=1` (about 56 of EE's 81 addition games resumable); EE's r1 `[nc-k]` line as in B's control arm |
| B saving | same | arm 1 `MTG_DUEL_CTR_RESUME=1 MTG_DUEL_DCOST=1`; arm 2 the same + `MTG_DUEL_FC_ADD_RESUME=0` | same `[duel]` digest and `[nc-k]` lines; `[duel-dcost]` fc_add CPU of EE's T1 about half in arm 1 (units unchanged: a resumed game reports its nominal units) |
| C allowance | `cyc_ee00_r2.json` (stop 2) | `MTG_DUEL_CF_ALLOW=1 MTG_DUEL_DCOST=1` (optionally + `MTG_DUEL_CTR_RESUME=1`) | r1 identical to the default (no `[cf-allow]` line in round 1); `[cf-allow] cut` lines in EE's r2 searches; EE's r2 turn far below set 11's 14,201 s. Compare its r2 decision with set 11's (Heath + Sterling Grove, seq 13-14) |
| D FIX-QUEUE #26 repro | `ee_cyc01_r4.json` (S10r__EE__Cyclone__01, stop 4) | default first (the memspike fix is in int13k-c), then `MTG_DUEL_CTR_RESUME=1`, then + `MTG_DUEL_CF_ALLOW=1` | set 11: EE r2 8,765 s, r3 21,989 s, r4 16 h+ unfinished. Multi-hour per arm: only if the parent wants the long tail measured |

## 8. USER questions (the default taken in each; nothing waits on an answer)

**Q1. Turn `MTG_DUEL_CTR_RESUME` ON (its per-turn cache scope), which makes Fix 1 live?** Default taken: left OFF (it is
yours to rule), Fix 1 built ON behind it so the one decision turns both on.
* What it buys: on EE's T1 of S10r__Cyclone__EE__00, 53.5% of the addition-game units (5.6M of 10.5M) are rounds that
  replay the parent game exactly; Fix 1 skips them. duel-prunes measured the same shape on EE vs Stompy (77% of addition
  units in at=3 sets). It also turns on the counter-replay resume (slow-cases P2, ~30% of Cyclone's counter replays).
  It cuts no forecast game and no turn.
* What it costs: every forecast round searches from cold per-game caches (today rounds 2-3 inherit round 1's warm caches).
  Measured on r1 (section 9): +28% units per forecast game; 2 of 8 main forecasts and 13 of 81 addition games give a
  different output; EE's decision unchanged. Net with Fix 1: ~40% fewer addition units than today (estimate).
* Recommendation: ON, after repro A (identity) and a digest comparison on a few Cyclone-vs-EE and EE-vs-Stompy deals.

**Q2. Adopt the permissive flagged allowance `MTG_DUEL_CF_ALLOW` (default OFF), and at what multiplier?** Default taken:
OFF. At 64x EE's decision budget nothing in a normal EE turn is cut (r1's largest world reads 24x); the really difficult
turns (set 11 r2/r3, ~200x+) are cut and every cut is logged with the additions it dropped. What is lost in a cut: the
line reads Cyclone's forecast without EE's new additions (the pre-Gap-B read), i.e. Cyclone cannot answer them in that
line. Needs repro C and an A/B (EE vs Cyclone, both seats) before it could ship; the cut list is then the prune candidate
list.

**Q3 (information + a design question). Cyclone's forecast decisions use 3x their own budget on average (max 9.2x).**
That is ~2/3 of every forecast game's units (main and counterfactual alike), so it multiplies everything above. It is the
forecast side's ordinary search running past its per-decision budget (passes complete; only the 100x priced ceiling
stops it). Bringing it closer to 1x would be a forecast-search re-price (no game or turn cut, but each forecast decision
searches less), so it is lossy and would need its own A/B; I did not build it. Should a forecast-only decision ceiling
(e.g. 2x the model budget, flagged like Q2) be designed next?

## 9. Per-turn cache scope measurement (r1s)

`build/scratch/s12fix-cf/r1s/`: r1's manifest and env + `MTG_DUEL_CTR_RESUME=1` (int13k-a, which has the per-turn cache
scope and the counter resume but not Fix 1). EE's r1 turn, compared per world with `tools/cmp_scope.py`:

| | default (r1) | per-turn cache scope (r1s) |
|---|---|---|
| EE turn CPU / dev | 1,183 s / 1,095 s | 1,494 s / 1,402 s (+26%) |
| fc_main | 102.5 s | 129.4 s |
| fc_add | 992 s, 81 games, 10.47M u | 1,273 s, 81 games, 13.38M u (+28%) |
| `[nc-k]` line | agree0=6 cands=17 rounds=2 pick=0 extra_units=414216 | identical |
| main forecasts with the same output | | 6 of 8 worlds (worlds 1 and 5 differ) |
| addition games with the same output | | 68 of 81 |

Reading: the scope changes some forecast outputs (it is a play change, as recorded), and on this turn not the decision.
Its cost is real: each forecast round re-warms its own caches, +28% units per game. Fix 1 removes ~53% of the addition
games' rounds, so the pair is a net ~40% addition-unit saving over today, not 53%. Repro B measures it directly.
