# Non-clairvoyant duels: each side never reads its own library order

Work package `wip/duel-nc` (worktree `.claude/worktrees/duel-nc`), 2026-12-10. Status and measurements: section 6.

## 0. The USER ruling (verbatim)

> "I didn't use the replay viewer as much for goldfishing, but that was because it was clairvoyant and would take
> weird lines. My hope is that the non-clairvoyant 1v1 play will be much closer to human play and hence be easier to
> evaluate."
>
> "Okay, we need to fix that. You can't play fairly vs the opponent unless you hide your library."
>
> Clarification: "Beyond any cards you actually know like those that were revealed by Ponder or other effects and
> those that we put back with Brainstorm etc."

So, in DUELS only and on BOTH sides (EE = side A, the gauntlet opponent = side B): no decision reads the order of the
side's own unseen library. The unseen cards are a multiset; their order is sampled. What the side actually knows stays
known: a Ponder / scry keep on top in the chosen order, a Brainstorm put-back, a revealed top left in place (Galadriel's
nonland, a Herald's Horn miss, a Scrying Sheets whiff, Courser's continuously revealed top), cards put on the bottom in
a known order. A shuffle (a fetch, a tutor, Ponder's shuffle) erases all of it; a draw consumes the known top.
Goldfish and control play are out of scope and stay byte-identical.

This supersedes `duel-references.md` section 4's "the engine DOES see its own library order" for duels.

## 1. The mechanism: one primitive, one per-side switch

* **`nclib::BlindCopy(state, key)`** (`src/core/SpellEffects.h`): re-randomise every library position its owner does
  not know (`Library::BlindUnknownOrder`: the known-top mask, the KNOWN bottom and the placed-bottom block are kept;
  the order of the rest is a function of the card NUMBERS and the key, never of their real order) and re-key both
  shuffle salts, so a shuffle inside the copy (a fetch, a tutor, Ponder's shuffle) does not land on the real post-
  shuffle order (`ShuffleAfterSearch` keys on `game_seed`, the shuffle ordinal and the salt, so without the re-key a
  copy's fetch reproduces the real future exactly). This was the goldfish blind search's `BlindInPlace`; it is now
  shared. `BlindUnknownOrder` gained one fix: the known bottom (`KnownBottom`, scry-bottomed cards) stays fixed rather
  than being permuted with the rest of the placed block.
* **`SideConfig::nc`** (`src/duel/DuelRunner.h`). On a side's OWN threads (its real turns and decisions, its mulligan
  helper) `InstallThreadSettings(c, own_side=true)` sets `gamesetup::t_setup.blind_salt`, which switches on the
  existing known-respecting blind search for every AIEngine decision on that thread (`blindsearch::View` for every
  search root, blinded trial games, no replay of a line past the phase, re-solved breakpoint continuations). Scratch
  threads (forecasts, window scorers, boundary searches) keep the plain mode: their callers already hand them a
  sampled copy (below), and a second blind layer would only cost time.
* **The manifest switch:** duel `"nc": "on" | "off"` (per side `"a_nc"` / `"b_nc"`), default ON. `MTG_DUEL_NC=0` flips
  the default (`EnvOn`); `"nc": "off"` is the clairvoyant A/B arm. The struct default is OFF (control mode, unit tests,
  any non-batch caller). The human duel route (`main.cpp`) takes the same default. The shared-mulligan keys carry
  `|nc=1`, so a blind and a clairvoyant mulligan never share a cache entry.

The determinism contract holds: every key is a function of the game seed, the turn, a site tag and the visible state
(`blindsearch::Key`: hand numbers, library size, the shuffle ordinal, battlefield size) or of the scorer's own seed, so
the same seeds give the same duel at any thread count.

Non-clairvoyance stays SEARCHED. Each decision searches one sampled future (the determinisation is keyed per decision,
so successive decisions see independent samples); nothing is replaced by a heuristic. A decision a real player makes
after a reveal is re-decided at the reveal by searching every option (section 3). "Pass" stays on every root (the
roots are unchanged; only the library they read is sampled). Nothing is gated on the budget, and nothing is
unbudgeted-only.

## 2. The audit: every site that could read its own library, and how it is closed

Paths relative to `src/`. "View" = `blindsearch::View` (a BlindCopy of the real state keyed per decision).

### 2.1 The turn search and its playouts
* `AIEngine::TakeTurn`: `FullSearchLineHybrid`, `SolveWithLookahead` (both mains), the second-main re-solve, the
  `DecideCrossing*` / resolution-fetch / resolution-land / attack-land searches already ran on the View in blind mode.
  The playouts beyond the horizon run inside those searches, on the sampled copy.
* **Fixed here:** the depth-0 runner's three `TurnSolver::Solve` calls (`AIEngine.cpp`, D0Runner sites) read the real
  state (`TreasureHuntProvider::ExtraLethalDamage` counts the real run of lands on top; the lethal check applies the
  plan to a real copy). They now solve on a View.
* **Fixed here:** `TrySecondMainStrandedKill` probed each plan for lethal on a real copy (a cantrip into burn was
  taken only when the real draw made it lethal). The probe is now blinded.

### 2.2 The executor after draws
* Committed lines are not replayed past the phase in blind mode (`blindsearch::NoReplay`), and the guarded breakpoint
  continuations re-solve on a View.
* **Fixed here:** the two unguarded site-9 (post-entry activation) continuations replayed a breakpoint index chosen on
  the sampled library; under NoReplay they re-solve on a View like the guarded sites.
* **Fixed here:** `GameEngine::MainPhase` re-enters `TakeTurn` after an UNKNOWN real draw (the `MTG_NC_REDRAW` loop)
  in blind mode too, so a card drawn mid-phase is new information the side decides with, bounded by the library size.

### 2.3 Response windows, blocks, the race lookahead, the forecast (duel code)
* Blocks (`SearchBlocks`, `PruneObviousNoBlocks`), the Wave (`SearchWaveBlocks`), annihilator, the Vexing Devil
  choice and the race lookahead (`LookaheadOpponentCombat`) read only the board and life: already non-clairvoyant. The
  lookahead runs inside the side's own search, on the View.
* **Fixed here, `FovForecast`** (the Force of Vigor windows, the WP10 generic windows, the counter step): the
  responder's state was copied, the option's pays ran (a cast-draw trick or Remand drew the responder's REAL top), and
  only then was the library fully reshuffled (forgetting what the responder knew). Under nc the copy is blinded BEFORE
  the pays, keeping known positions; the active side's determinised copy gets its salts re-keyed.
* **Fixed here, `SearchPitch`, `SearchBoundary`** (the end-of-turn fetch crack, the gifts, the WP9 sweep window): a
  full `Shuffle` / `ShuffleByKey` (forgets known positions; salts real) becomes the BlindCopy under nc, keyed by the
  scorer's seed so every candidate shares the sample.
* **Fixed here, `PlayForecast`** (the development forecast of the other side): `Determinise` already resamples the
  other side's hand and library; its salts are now re-keyed under nc too, so a fetch in the forecast does not land on
  the other side's real post-fetch order. The forecaster's OWN library is never read there.

### 2.4 Mulligan keep and bottoming
* Keep tables and `KeepHand` read the hand only. The London bottomer's trial games (`RolloutWinTurnFrom`) are played on
  a BlindCopy in blind mode, which now covers the duel's mulligan (the side's mulligan helper thread is an own-side
  thread). The human side's mulligan hints (`ai_pick`, `win_optimal`) come from the same blinded trials.

### 2.5 Cantrip, scry and dig choices (decisions taken after a reveal)
A plan searched on a sampled library pins these as indices; at the real reveal the index names an arbitrary option.
Each is now decided AT THE REVEAL by searching every option (`BlindOutcomeChooser`, section 3):
* Brainstorm's put-back pair, Ponder's order / shuffle (`BlindChooseDrawSpell`, existed). **Fixed here:** its trial
  resolution ran on the real order (the "shuffle" candidate drew the real post-shuffle card); the copy is now blinded
  first, with the cards the player sees (the put-back's draws, Ponder's look) marked known.
* **New:** scry / surveil dispositions (`ChooseTopDisposition`; temples, Galadriel's scry chain with its watcher reveal
  sampled after the disposition, Ocelot Pride-style scries).
* **New:** a looked-at land's battlefield-or-hand (`ResolveOneLookTop`: Risen Reef, Flamekin Harbinger).
* **New:** a look-take dig's pick (`PerformLookTakeDig`: ETB digs, Garruk's Harbinger's combat dig, Recruitment
  Officer).
* **New:** Turntimber Symbiosis's put (`PerformLookTopPutCreature`: the plan named a creature from a sampled top 7).
* Tutor / fetch targets choose from the library CONTENT, which the View holds exactly: valid as is.
* Known gaps (no gauntlet card uses them; listed so they are not forgotten): a miracle's cast decision
  (`scripted_miracle_choice`), Dimir Machinations' look, Expressive Iteration, `stages_cards` draws. They keep the plan's
  pin.

### 2.6 Knowledge bookkeeping
* Marked already: scry / Ponder keeps, put-backs, Long-Term Plans, tutor-to-top, the placed bottom; a draw shifts the
  mask; any shuffle clears it.
* **Fixed here** (marked under the blind search only, so other modes keep their masks): a Herald's Horn miss, a
  Galadriel nonland reveal and a Scrying Sheets / Frost Augur whiff leave the card on top KNOWN.
* Limits: positions below 32 from the top are not tracked as known (never reached in practice); Courser's top is noted
  for the active player only.

### 2.7 The human side's hints in the viewer
* Every duel ask offers `HeuristicDefault(0)`; there is no search hint in duel mode. The mulligan frame's hints use the
  blinded bottoming trials (2.4).

### 2.8 The OTHER side's hidden zones (coordinator addition, 2026-12-10)
The viewer-proc trace (`duel-viewer-proc-handoff.md`, "HANDOFF STATE (sixth agent)") found that in-process duel play
read the opponent's hidden ORDER: `Determinise` (PlayForecast's model of Y, and the FoV probes' determinisation of the
active side, `DuelChannel.cpp`) appended Y's real hand to Y's real library in their real order and applied a seeded
shuffle, so the sample was a fixed function of Y's private card order (unbiased on average, but order dependent). It
also copied Y's private knowledge of a deliberately stacked top (`top_stacked_turn` / `top_stacked_card_number`).
* **Fixed here, under the same nc gate:** `duel::t_nc_canon` (thread-local, set from `SideConfig::nc` by
  `InstallThreadSettings` on every duel thread, scratch included) makes `Determinise` sort the pooled hidden cards by
  card number before the seeded shuffle and clear the stacked-top stamp. The sample then depends only on which cards
  are hidden and the seed. Off (`"nc": "off"`) = cand11's determinisation, byte-identical. With asymmetric
  `a_nc` / `b_nc` the flag follows the thread's own side (a response window runs on the active side's thread).
* Test: "determinising the opponent's hidden zones never reads their real order" (with an off-arm control that does).
* **Fixed here (coordinator, from the same trace):** the development forecast's copy of Y carried Y's PRIVATE plan pins
  on its state -- `scripted_upkeep_tutor` (what Y will search for at its next upkeep) and every other
  `GameState::scripted_*` field (Horn take/leave mask, echo, next-upkeep land search, boundary dredge / Klothys /
  Keranos, end-step face-up, ...). Under nc `PlayForecast` resets them all to their defaults (`ClearPrivatePins`, the
  playout's default rule). Not changed: the FoV window probes continue the ACTIVE side's own turn from its real
  state, pins included (open item: whether the responder's model of X may use X's in-turn plan; default left as is).

### 2.9 Resolution isolation for the blind choosers (defect found by the first smoke)
A blind chooser runs a search from INSIDE a real resolution. The resolution's thread-local in-flight queues were live
there: inside `DrainPendingLookTop` (`g_look_top_draining` set) every drain within the search was a no-op, so the
search's own Elemental ETBs queued look-top triggers that leaked into the real drain's next round and resolved against
the real game. Landfall Elementals e004_g15 (smoke): 24 lands entered in one real turn, the B side ~31x its cand11 CPU.
`blindsearch::ResolutionIsolation` now swaps out every pending queue (look-top, self / ETB bounces, ETB free casts,
saga enters, zero toughness, late entrants, dies LKI, draw pings, Prophet entries) and resets the nesting flags around
each candidate's trial (`BlindChooseOutcome`, `BlindChooseDrawSpell`); the trial's leftovers are dropped.

## 3. The blind outcome chooser

`BlindOutcomeChooser` (`src/core/SpellEffects.h`, pointer in `GameLogger.h` so every `RevealLogPause` nulls it): a
resolution offers `n` options as `apply(i, copy)`, plus an optional `after(copy)` that runs once the unseen order is
sampled (a scry watcher's reveal). `AIEngine::BlindChooseOutcome` puts each option on a copy of the state at the reveal,
blinds it (one key for all options: common random numbers), and values it with the executor's own search
(`BlindValueFrom`: `FullSearchLineHybrid` pre-combat, `SolveWithLookahead` post-combat; win turn, then the graded
tie-break). Ties go to option 0, the provider's order. Installed for the real game only: by `TakeTurn` (its phase) and
by `GameEngine::RunDuelTurn` (`AIEngine::BlindRealTurnScope`, phase read off `state.phase`; an end-step reveal keeps the
resolution's own rule).

## 4. Tests (`test/unit/test_duel_nc.cpp`)
* A BlindCopy depends on the unseen multiset, not its order; salts re-keyed.
* Ponder kept-on-top stays known through the copy, and the draw consumes the known top.
* Brainstorm's put-back stays known on top.
* A shuffle erases knowledge; the known bottom stays on the bottom.
* Decision invariance to permuting the unseen library, per site class: the turn search (`TakeTurn`), a scry
  (`BlindChooseOutcome`), Ponder (`BlindChooseDrawSpell`).
* A non-clairvoyant duel is deterministic.

## 5. Settings (USER-owned)
The NC search spends one search per decision on one sample, at the side's existing depth and budget; the reveal
choosers add one search per option at each reveal. Cost and win-rate numbers are in section 6. Averaging each decision
over K samples is the natural quality lever if one sample proves too noisy; its cost is K times the search, and it is
the USER's call.

**K joint samples (manifest duel `"nc_k"`, INTERIM DEFAULT 4 since 2026-12-13 -- `duel::kDefaultNcK`, every route: batch,
split viewer process, the human-duel viewer's AI side; K = 1 = one sample; `MTG_DUEL_NC_K` sets the default):**
section 7 and 7.7. It replaced the `MTG_BLIND_K` plurality vote (deleted). K and the per-sample budget are the USER's call.

## 6. Status / measurements
Binary under test: `build/scratch/duel/nc/bin5/mtg` (src 989df2116, the sampled-copy shuffle; 6.7-6.8). 6.1-6.6 measured
bin3 (src = a698202c3 before the rebase; the rebased tree adds only the log-only duel replay writer, checked
play-identical in 6.4).

### 6.1 Gates
Units 4648/4648 (bin3). Goldfish/control identity vs cand11 23/23 byte-identical (NC is duel-only).

### 6.2 Smoke (21 duels, cand11's smoke manifest, K=1)
EE win delta vs cand11 -0.048 (se 0.146), flips 4 to EE / 5 to the opponent; total CPU 1.42x.

### 6.3 Where the extra CPU goes (the "~670 s unexplained" Elementals cost, 2026-12-10)
Not unexplained: the `[duel-cost]` field is `dev=<forecasts>/<cpu_ms>/<cards added>` (BatchRunner.cpp), so Elementals'
`dev=8/700483/26632` is **700 s in its 8 development forecasts of Enchanted Evening**, not 26.6 s. The perf profile of
the single duel (bin3) agrees (B 549 s, of which forecasts 543 s; flat profile = ordinary TurnSolver search). A forecast
plays 3 EE turns with a copy of EE's engine at EE's settings (depth 5, 20 ms) plus the lazy counterfactuals, on a
scratch thread that is NOT blind (InstallThreadSettings own_side=false), so NC changes only its inputs (the canonical
determinisation, re-keyed salts, no private pins), not its mechanism. It is the opponent's dominant cost in cand11 too.
Smoke totals (NC vs cand11): B's forecasts of EE 2482 s / 110 (22.6 s each) vs 1492 s / 114 (13.1 s each); EE's own
turns 978 s / 108 (9.1 s) vs 721 s / 114 (6.3 s); EE's forecasts of B 251 s vs 152 s; B's own turns 192 s vs 255 s.
Per duel the per-forecast ratio is heavy-tailed, not systematic: median ~0.95x, with four duels at 3-10x (Dragons
81 vs 10 s/forecast, Elementals 81 vs 14, Galadriel 15 vs 2, Hydras 108 vs 34) where the NC game reached a big EE
board (Elementals: 8 rounds with EE at 2 life and 11-20 permanents, against 4 rounds in cand11). So no NC defect; the
cost is the price of forecasting EE in long games. EE's own turns are 1.44x per turn (expected: under NC every phase
re-searches instead of replaying a committed line, section 2.2). An EE forecast at 60-100 s (20-30 s per notional EE turn
at a 20 ms budget) is an existing EE-forecast performance item, not part of this change.

### 6.4 Rebased binary (bin4) and replays
bin4 = wip/duel-nc rebased onto feature/control-mode 946237abf (adds only the log-only duel replay writer); src tree
14208d175a40. Units 4648/4648; goldfish/control identity vs cand11 23/23; the 8 replayed duels below reproduce bin3's
winner, round and both digests (play == bin3). Old-arm traces come from the cand11-play replay binary
(`build/scratch/duel/replays/bin`), which reproduced all 8 cand11 results.

Moved games (EE won under cand11, lost under NC), first divergence of EE's action log:
* Snow e009_g06 (smoke): the London bottom at 5 (cand11 bottomed Sterling Grove + Idyllic Tutor, NC Idyllic Tutor +
  Opalescence). The trial games that pick the bottom run on a blinded library under NC (2.4); the different library
  then changes every later draw after the first fetch shuffle. Not knowing the library, not a bug.
* Boars e008_g04n: T1 cand11 played Forest and kept its fetch (the known Plains stayed on top); NC cracked Windswept
  Heath and shuffled. Clairvoyant shuffle avoidance, gone under NC as intended.
* Snow e065_g15n: mull to 4; NC bottomed Windswept Heath, keeping one land, and then made NO land drop on T1 with
  Forest in hand. **Dragons e006_g19: the same T1 pattern** (hand Wooded Foothills, 2 Temple Garden, Exploration, Wild
  Growth, Enchanted Evening; NC passed T1 with no land). Executor trace (`MTG_FD_TRACE=1`, repro
  `build/scratch/duel/nc/t1probe2.sh`, digest-identical to the A/B game): the T1 root search stopped at
  searched_depth=1 after 14346 units with the line `<pass>{land=<none>}` (win=8), the executor deferred the land and
  main 2 played nothing. cand11 on its own hand also stopped at depth 1 (59768 units) but its line was Foothills +
  Exploration. So under NC the budget-bound T1 root can return the idle pass over an equal-win-turn line that makes a
  land drop. EE's T1-T3 no-land turns across the A/B rose (T1 203 vs 150 of 1199, T2 238 vs 208, T3 476 vs 412; a
  held uncracked fetch also counts as no land, so this is an upper bound). ANSWERED in 6.7 (the shuffle re-roll) and 6.10
  (the K = 8 tip: strict sample-level differences, EE has no main 2). Was OPEN: root-cause why the NC root spent fewer
  units and preferred the pass on the tie (budget order: pass evaluated first and the budget cut before the land
  lines? or the graded tie-break `tb` missing on the blinded root). Likely a real part of the EE drop below.

### 6.5 Paired A/B vs cand11 (screen set, 20 decks x 60, Breaching excluded; bin3, NC on both sides)
FINAL at 1199 of 1200 duels (the parent stopped the last duel, snow e043_g12, after a 1.5 h single-thread tail; pair with `build/scratch/duel/nc/ab_report.py
ab3/batch.err build/scratch/duel/cand11/ab/batch.err`). EE win %, paired delta in percentage points with se, flips,
CPU ratio. Anchor: EE should win >50% overall and ~60% vs creature decks; the opponents have keep tables and EE has none.
"creature (11)" is the grouping of build/scratch/duel/s13/summary7.py.
```
deck                 n  cand11      NC   d pp    se ->EE ->op   cpu
antilife            60   21.7%   15.0%   -6.7   6.2    5    9  1.23
boars               60   68.3%   50.0%  -18.3   7.3    5   16  0.79
burn                60   10.0%   23.3%  +13.3   5.6   10    2  1.06
creature_giving     60   73.3%   80.0%   +6.7   7.1   11    7  1.05
critter             60   25.0%   23.3%   -1.7   6.1    6    7  0.66
cyclone             60   56.7%   60.0%   +3.3   8.2   13   11  1.54
dragons             60   70.0%   53.3%  -16.7   6.8    4   14  1.36
elementals          60   45.0%   53.3%   +8.3   6.8   11    6  1.94
galadriel           60   16.7%   20.0%   +3.3   4.7    5    3  0.92
giants              60   68.3%   63.3%   -5.0   6.5    6    9  2.00
hydras              60   71.7%   61.7%  -10.0   7.8    8   14  1.01
landfall            60   76.7%   60.0%  -16.7   6.4    3   13  1.64
merfolk             60   38.3%   28.3%  -10.0   5.7    3    9  1.07
merfolkturns        60   55.0%   55.0%   +0.0   7.5   10   10  1.26
modernrwburn        60    1.7%    1.7%   +0.0   0.0    0    0  0.99
onedropburn         60    3.3%    5.0%   +1.7   1.7    1    0  1.29
pd                  60   56.7%   58.3%   +1.7   6.9    9    8  1.05
snow                59   76.3%   54.2%  -22.0   7.3    4   17  1.20
spirits             60   43.3%   35.0%   -8.3   6.0    4    9  0.85
stompy              60   25.0%   25.0%   +0.0   6.3    7    7  1.19
----------------------------------------------------------------------
ALL               1199   45.1%   41.3%   -3.8   1.4  125  171  1.16
non-burn          1019   52.2%   46.8%   -5.4   1.6  114  169  1.16
creature (11)      660   47.6%   45.0%   -2.6   2.0   79   96  1.15
burn (3)           180    5.0%   10.0%   +5.0   2.0   11    2  1.08
```
NC costs EE 3.8 pp overall (se 1.4) and 5.4 pp outside burn; the largest drops are Snow -22.0, Boars -18.3, Dragons
-16.7, Landfall -16.7. EE gains against burn (+5.0 over the three burn decks): those opponents lose their own
clairvoyance too. CPU 1.16x cand11. EE stays below the anchor (41.3% overall, 45.0% vs the creature group).

### 6.6 K=1 vs K=4 (bin3, the 21 smoke duels, `MTG_BLIND_K=4` vs the K=1 smoke)
* 244 main-search decisions: 11.5% (28) played a different plan than sample 0; all four samples agreed on 67% (agree0
  distribution 1:27 2:16 3:38 4:163).
* Total CPU 1.21x the K=1 smoke (EE's own turns 25.6 s vs 9.1 s per turn, 2.8x; the opponent's forecasts of EE fell
  1562 vs 2482 s, game-state noise). Against cand11: 1.73x.
* EE win delta vs K=1 -0.048 (se 0.084): 1 flip to EE, 2 to the opponent. Vs cand11 -0.095 (se 0.118).
* 21 duels cannot resolve a quality difference; K=4 shows no sign of a gain at 2.8x EE turn cost. The default stays
  K=1 until the USER decides.

### 6.7 The T1 land skip: root cause (2026-12-10) and the sampled-copy shuffle
Repro `build/scratch/duel/nc/t1p3.sh` (Dragons e006_g19, bin4, `MTG_FSW_TRACE=1 MTG_FSW_TURN=1`; digest-identical to the
A/B game). EE's real T1 root, hand Enchanted Evening, Wooded Foothills, Exploration, Wild Growth, 2 Temple Garden.
* **Not a tie, not an accounting bug, not an early stop.** The depth-1 pass scored every T1 plan on the one sampled
  library: Foothills + Exploration 10, Temple Garden + Exploration (+ the Exploration land) 9, the land-only and Wild
  Growth plans were cut at the incumbent, and the idle pass (`land=`) rolled out **8**: it won outright, 8 < 9. The
  depth-2 pass was not started (at `budget_ms` 200 the same root returns the same line at depth 1 with the same 14346
  units: the sampled-gate pricing still declines pass 2 there, not traced further; at an unlimited budget every pass
  fits, but an EE game at `budget_ms` 0 did not reach T1 within 14 min of its unbudgeted London bottoming). The unit count is just this sample's tree: the incumbent order 10 -> 9 -> 8 sets
  the cutoffs; the old arm's T1 is a different hand (its London bottom differed, 6.4), and the NOOP arm (blind machinery,
  nothing blinded, same hand as cand11) used 44833 at the same depth with Foothills + Exploration = 7.
* **It is the one sample.** `MTG_BLIND_K=8` at the same root: 7 of the 8 sampled libraries choose a land line (TG +
  Exploration, Foothills + Exploration), only sample 0 passes; the vote plays TG + Exploration. Leaf averaging
  (`MTG_LEAF_BLIND_K=8`, diagnostic) scores the pass 9 and TG + Exploration 8.
* **Why one sample favours the idle pass at all (the defect).** In goldfish a T1 land with the same later plays cannot
  lose a turn; what differs between these lines is WHEN the library is shuffled (a fetch cracked on T1, on T2, later).
  Inside the sampled copy every shuffle re-rolled the imagined future: `ShuffleAfterSearch` keys the new order on the
  shuffle ordinal, so the cards a line draws after its fetch come from a fresh permutation, unrelated to the sample the
  other lines draw from. Each candidate line therefore drew its own lottery ticket, and the search's min over the
  candidates picked the luckiest ticket, whichever line that was (here holding everything). Under clairvoyant play the
  same keyed order IS the real post-shuffle future, so it was information; under NC it is noise the search optimised.
* **Snow e065_g15n, same shape at depth 5** (bin4, `t1p4snow`): hand Enchanted Evening, 2 Opalescence, Forest (mull to
  4). Forest on T1 rolls out 12 at every depth 1-5; the idle pass reaches 10 at depth 5 with a line that holds the Forest
  for FOUR turns and then plays a drawn Wooded Foothills + Utopia Sprawl on T5. Holding the only land cannot be faster in
  a goldfish except through which future the line's fetch shuffle hands it.
* **Fix (`Library::ShuffleKnownIntoUnseen`, `ShuffleAfterSearch`'s sampled-copy branch).** In a re-keyed copy under the
  blind search (never the real game: the real salts are small, and the branch also needs the search's shuffle scope) a
  shuffle keeps the unseen cards in their sampled relative order and sends only the cards the owner KNOWS (known top
  positions: a Ponder keep, a Brainstorm put-back, a continuously revealed top; the placed bottom block) to uniformly
  random positions, then clears the knowledge. The sampled order is already a uniform permutation, and a uniform
  permutation shuffled is uniform: every line's future has the same distribution as before, but every line now draws
  from ONE imagined future (common random numbers), so a shuffle can no longer buy a line a better future. No option is
  removed, the pass stays on every menu, the evaluation is unchanged at every budget except that its noise is paired;
  the real game, goldfish/control and the clairvoyant arm (`"nc": "off"`) are untouched. Test: "a shuffle inside the
  sampled copy keeps the unseen order and disperses only known cards" (with the real-state and blind-off controls).
* **The two repros on bin5** (`t1p5`, `t1p5snow`; `build/scratch/duel/nc/t1p5all.sh`). Dragons e006_g19: same hand, T1
  plays Temple Garden + Exploration (+ Temple Garden off Exploration, Wild Growth); depth-1 values: TG + Exploration 6,
  the Foothills lines 10, the land-only plans and the idle pass cut at the incumbent; the search reached depth 2 (win 7).
  Snow e065_g15n: the London bottom now keeps Windswept Heath (the bottomer's trial games shuffle in sampled copies too),
  and T1 plays the Heath; the pass ties it at 7 at depths 2-4 and the Heath, scanned first, keeps the line.

### 6.8 bin5 (the sampled-copy shuffle): gates and the paired A/B (2026-12-11)
**Gates.** units5 4649/4649 cases pass; identity5 goldfish/control 23/23 identical to cand11; smoke5 21/21 rc=0 (EE 9/21
vs smoke3's 8/21: +1 cyclone, +1 mill, -1 stompy; 2 parity=forced as in smoke3; CPU 0.68x smoke3); Windows CI
48633853808 green.

**A/B ab4** (bin5, NC both sides, the ab3 screen manifest; FINAL at 1195/1199: the parent stopped a 2-worker tail after
>1 h with the box idle, `ab4/STOPPED_BY_PARENT.txt`; the four missing duels are excluded from every arm). Report:
`build/scratch/duel/nc/rep/ab3way.py ab4/batch.err ab3/batch.err cand11/ab/batch.err` (common set of all three arms,
1195 duels). Groups: burn = burn, modernrwburn, onedropburn; creature13 = boars, creature_giving, critter, dragons,
elementals, giants, hydras, landfall, merfolk, merfolkturns, snow, spirits, stompy; creature11 = summary7.py's set.
```
                       vs ab3 (NC bin3)                       vs cand11 (clairvoyant)
group           n     ab3    ab4   d pp   se  ->EE ->op cpu | cand11  ab4   d pp   se  ->EE ->op cpu
ALL          1195   41.3%  41.2%  -0.2  1.1   82   84 1.04 | 45.0%  41.2%  -3.8  1.5  131  177 1.20
non-burn     1015   46.9%  46.9%  +0.0  1.2   78   78 1.05 | 52.1%  46.9%  -5.2  1.7  122  175 1.21
burn (3)      180   10.0%   8.9%  -1.1  1.8    4    6 0.89 |  5.0%   8.9%  +3.9  1.8    9    2 0.96
creature13    775   49.5%  48.3%  -1.3  1.4   53   63 1.05 | 56.5%  48.3%  -8.3  1.9   82  146 1.21
creature11    659   45.1%  44.8%  -0.3  1.5   49   51 1.01 | 47.6%  44.8%  -2.9  2.1   90  109 1.15
```
Per deck (EE win %, cand11 / ab3 / ab4): antilife 21.7/15.0/18.3, boars 68.3/50.0/51.7, burn 10.0/23.3/16.7,
creature_giving 73.3/80.0/75.0, critter 25.4/23.7/28.8, cyclone 56.7/60.0/80.0, dragons 70.0/53.3/45.0, elementals
45.0/53.3/45.0, galadriel 16.7/20.0/13.3, giants 68.3/63.3/61.7, hydras 71.7/61.7/60.0, landfall 76.3/59.3/64.4, merfolk
38.3/28.3/25.0, merfolkturns 54.2/55.9/52.5, modernrwburn 1.7/1.7/5.0, onedropburn 3.3/5.0/5.0, pd 56.7/58.3/58.3, snow
75.9/55.2/63.8, spirits 43.3/35.0/33.3, stompy 25.0/25.0/21.7 (full tables with se, flips and CPU in
`build/scratch/duel/nc/rep/ab4_report.txt`).
* The shuffle fix is quality-neutral in aggregate (-0.2 pp, se 1.1; 82 vs 84 flips); no deck moves beyond ~3 se
  (cyclone +20.0, se 6.6, is the largest). The NC cost vs cand11 is unchanged: -3.8 pp overall, -8.3 pp vs the
  13 creature decks. EE stays below the anchor (41.2% overall, 48.3% vs creature13; goal >50% / ~60%).
* CPU: 1.04x ab3 (per-duel median ratio 1.03), 1.20x cand11.

**Turn-1 land drop (EE, common set).** `lands=` records a fetch only when it is CRACKED, and a fetch played on T1 and
cracked at the opponent's end step is logged as `2:x<code>`; the raw "no T1 entry" count (ab4 176, ab3 201, cand11 150)
is mostly that. Counting the held fetch (`rep/t1land.py`): EE made NO T1 land drop in ab4 14, ab3 27 (+22 that could be
either), cand11 37 duels; T1 fetch held and cracked at the opponent's end step: 161 / 152 / 113. NC bin5 skips T1 less
often than the clairvoyant arm; the residual skips are hands that recur across opponents (e034, e053) and occur in
cand11 too.

**Perf outliers (2026-12-11).** Per duel, ab4/ab3 CPU median 1.03 and total 1.04; bin5 is not generally slower. The
tail is EE's own fresh-turn search on a few boards, already present in bin3: EE ms per fresh-search unit, median 0.10 in
every arm, reaches 10.0 (Giants e003_g02, 6407 s of EE CPU over 7 turns), 4.1 (Elementals e054_g03), 2.7 / 2.3 (Landfall
e058_g13 / e026_g13) in ab4; 6.4 / 5.9 / 4.8 / 4.0 in ab3 (the same duels plus Snow e067_g10); cand11's worst is 2.0. The
seven ab4 duels above 1 ms/unit hold 23% of EE's fresh-search CPU (ab3 20%, cand11 6%). Giants e003_g02 is the same
heavy duel in ab3 (3424 s, 6.4 ms/unit; cand11 21 s on a different trajectory); bin5's 6407 s is that duel on a
different line, not a new cost. Profiles of single-duel repros on bin5 (`build/scratch/duel/nc/perf/`, `perf record`
on the lane; Giants e003_g02 in EE's round-5 turn, Critter e081_g16n in EE's round-6 turn): 85% / 70% of samples
under `EnumeratePlansWithLandUncached` -> `EnumeratePlansCore` (the odometer DFS over castable subsets, with
`SubsetPayableWithFilters` / `TapForCostShared` / `UntappedManaUpperBound` underneath; reached mostly from
`BpEnumEntryFor` / `BpDeriveContinuationList` and `ApplyPlanDirect`), i.e. plan enumeration on EE's mana-aura boards
(Utopia Sprawl, Wild Growth, fetches) that the unit price does not reflect, so the 100 ms turn budget (a unit budget)
does not bound it. `Library::ShuffleKnownIntoUnseen` is 0.01-0.19% of samples: the sampled-copy shuffle is not the cost.
No fix in this change: it is the existing plan-enumeration pricing/enumeration-cost class, deeper under NC because NC
lines reach these boards more often (open item).

### 6.9 K joint samples and public card knowledge: gates and the paired A/B (nck, 2026-12-12)

> **2026-12-13: the default K is now 4 (interim, USER ruling in 7.7).** Every "default K = 1" below describes the
> landing as measured on 2026-12-12; the gates' K = 1 byte-identity proved the K machinery, not a K = 1 default.

**Arms** (one pooled batch, `build/scratch/duel/nck/ab/manifest.json`, binary `nck/bin1` = 2ee0e2a3e on the binland
src; both arms play ab4's 1199 duels; report `nck/rep.py`): **NK** = K = 4 joint samples, `nc_known` off (isolates K;
both sides K = 4); **NA** = K = 1, `nc_known` on (isolates public card knowledge). Baseline ab4 = binland, K = 1,
`nc_known` off (identical determinisation: the K=1 known-off smoke of bin1 is byte-identical to binland, 21/21).

**Paired results** (EE = side A win %; `se` paired; `cpu` = duel CPU ratio new/old; final for NK: 1195 common duels, ab4
lacks 4; NA: final, 1195 common duels -- the 13 EE-seed-e058 duels that were still in the serial tail when this was
first written all landed with no flip; `nck/ab/DONE`, report `build/scratch/duel/nckK/nck_ab_DONE_rep.txt`):

```
group                n     old     new  (se)   d pp    se ->EE ->op   cpu
ALL               1195   41.2%   39.7% (1.4)   -1.5   1.2  100  118  4.38
non-burn          1015   46.9%   45.1% (1.6)   -1.8   1.4   93  111  4.42
burn (3)           180    8.9%    8.9% (2.1)   +0.0   2.1    7    7  3.57
------------------------------------------------------------------------------------
antilife            60   18.3%   16.7% (4.8)   -1.7   4.4    3    4  3.51
boars               60   51.7%   56.7% (6.4)   +5.0   6.9   10    7  4.17
burn                60   16.7%   18.3% (5.0)   +1.7   6.1    7    6  3.71
creature_giving     60   75.0%   76.7% (5.5)   +1.7   5.6    6    5  6.22
critter             59   28.8%   15.3% (4.7)  -13.6   4.5    0    8  3.67
cyclone             60   80.0%   68.3% (6.0)  -11.7   6.3    4   11  7.29
dragons             60   45.0%   50.0% (6.5)   +5.0   6.0    8    5  5.88
elementals          60   45.0%   38.3% (6.3)   -6.7   8.2   10   14  3.42
galadriel           60   13.3%   11.7% (4.1)   -1.7   4.4    3    4  3.70
giants              60   61.7%   71.7% (5.8)  +10.0   5.2    8    2  2.57
hydras              60   60.0%   60.0% (6.3)   +0.0   4.8    4    4  4.30
landfall            59   64.4%   55.9% (6.5)   -8.5   7.4    7   12  5.70
merfolk             60   25.0%   15.0% (4.6)  -10.0   5.2    2    8  3.00
merfolkturns        59   52.5%   52.5% (6.5)   +0.0   5.9    6    6  4.44
modernrwburn        60    5.0%    3.3% (2.3)   -1.7   1.7    0    1  3.75
onedropburn         60    5.0%    5.0% (2.8)   +0.0   0.0    0    0  3.09
pd                  60   58.3%   60.0% (6.3)   +1.7   6.5    8    7  3.19
snow                58   63.8%   70.7% (6.0)   +6.9   5.4    7    3  5.61
spirits             60   33.3%   28.3% (5.8)   -5.0   6.0    5    8  4.93
stompy              60   21.7%   20.0% (5.2)   -1.7   3.8    2    3  4.49
```
```
group                n     old     new  (se)   d pp    se ->EE ->op   cpu
ALL               1195   41.2%   41.7% (1.4)   +0.5   0.5   18   12  1.03
non-burn          1015   46.9%   47.5% (1.6)   +0.6   0.5   18   12  1.03
burn (3)           180    8.9%    8.9% (2.1)   +0.0   0.0    0    0  1.04
------------------------------------------------------------------------------------
antilife            60   18.3%   20.0% (5.2)   +1.7   2.9    2    1  0.82
boars               60   51.7%   53.3% (6.4)   +1.7   1.7    1    0  0.98
burn                60   16.7%   16.7% (4.8)   +0.0   0.0    0    0  1.04
creature_giving     60   75.0%   75.0% (5.6)   +0.0   2.4    1    1  1.12
critter             59   28.8%   28.8% (5.9)   +0.0   0.0    0    0  1.06
cyclone             60   80.0%   81.7% (5.0)   +1.7   2.9    2    1  1.11
dragons             60   45.0%   46.7% (6.4)   +1.7   2.9    2    1  0.94
elementals          60   45.0%   41.7% (6.4)   -3.3   4.1    2    4  1.16
galadriel           60   13.3%   13.3% (4.4)   +0.0   0.0    0    0  1.02
giants              60   61.7%   60.0% (6.3)   -1.7   1.7    0    1  1.14
hydras              60   60.0%   60.0% (6.3)   +0.0   0.0    0    0  1.03
landfall            59   64.4%   66.1% (6.2)   +1.7   3.0    2    1  0.93
merfolk             60   25.0%   25.0% (5.6)   +0.0   0.0    0    0  1.01
merfolkturns        59   52.5%   52.5% (6.5)   +0.0   0.0    0    0  0.96
modernrwburn        60    5.0%    5.0% (2.8)   +0.0   0.0    0    0  1.03
onedropburn         60    5.0%    5.0% (2.8)   +0.0   0.0    0    0  1.04
pd                  60   58.3%   60.0% (6.3)   +1.7   3.8    3    2  1.05
snow                58   63.8%   67.2% (6.2)   +3.4   2.4    2    0  1.08
spirits             60   33.3%   33.3% (6.1)   +0.0   0.0    0    0  1.08
stompy              60   21.7%   23.3% (5.5)   +1.7   1.7    1    0  1.04
```
CPU per EE own turn: NK 56.4 s vs 7.7 s (x7.3), NA 8.0 s vs 7.4 s (x1.08). EE's forecasts of the opponent: NK x4.3,
NA x1.08. Total duel CPU: NK 228.0 vs 52.1 core-h (x4.38), NA 53.8 vs 52.1 (x1.03, final).

**K = 4 (NK): no gain, 4.4x the CPU, and a defect in the measured K.**
* Where the flips come from. EE's own play diverges first in 161 of the 217 flipped duels (102 of them in round 1);
  the opponent's in 47. K = 4 changes EE's turn-1 plan in 31% of duels (377 / 1197; 18% at T2, 14% at T3), the
  opponent's in 11%. Duels whose EE T1 is unchanged flip 13% of the time, net +0.6 pp (56 ->EE / 51 ->opp, 412 / 851
  byte-identical); duels whose EE T1 changed flip 32%, net -6.4 pp (44 / 66). The T1 change is mostly a land-sequence
  change (K = 1: fetch, crack into a shock land, one-mana Aura, life 17; K = 4: hand land, life 18-20). A fetch shuffles
  the library, so every later draw differs: from there the two games are different deals, which is why the flips run
  both ways in every deck (critter e068_g19: K = 4 drew Sterling Grove where K = 1 drew Exploration, Wave a turn later,
  dead R4 to Heliod + Serra Ascendant).
* **The defect (fixed in 79b517020).** `RootKey` named an Aura's target by card number. For "fetch, crack, Utopia
  Sprawl on the fetched land" that is the fetched copy's number, which depends on each sample's library order: the
  trace of critter e068_g19 T1 shows the same plan as three keys (`@44` / `@43` / `@42`), each playable on one sample
  only, so all six fetch-then-Aura candidates were dropped and only "Temple Garden + Sprawl" and the pass survived.
  Across the NK arm 59% of EE's candidate keys were dropped (11,621 / 19,730; smoke4 55%); 801 of EE's 1,088 changed
  decisions had a drop. The fix keys a target that is a card of the side's own library at the root by name (copies are
  one decision) and adds the fetch target and land face to the key. **The NK numbers therefore measure a K = 4 that
  could not choose EE's most common T1/T2 development line**; they are not a valid estimate of K.
  A K = 4 smoke on the fixed binary (`build/scratch/duel/nckland/smoke4`, the 21 cand11 smoke duels, vs `nck/smoke4`
  = the defective K = 4: 55% of EE's candidates dropped) and traced K = 4 replays of the six keys below on the fixed
  binary (`nckland/fx`, `MTG_NCK_TRACE=1`) measure what the fix changes; see 7.7 for their status. **A valid K = 4
  verdict needs the NK arm re-run on the fixed binary** (a big run under BOX.lock: ~228 core-h at the old cost).
* CPU: EE's own-turn CPU per turn 56.3 s vs 7.6 s (x7.4: stage 2 runs every candidate on every sample at a full
  decision budget, so it scales with K x candidates, and the duplicate @-keys inflated the candidate count); the
  opponent's x10.9; total duel CPU 227.4 vs 51.7 core-h (x4.4).

**nc_known (NA): +0.5 pp (se 0.5), 1.03x CPU (final, 1195 pairs).** 30 flips (18 ->EE / 12 ->opp); burn 0 flips. Duels without public
knowledge are byte-identical by construction (unit test; the K=1 known-on smoke differs only in elementals e004_g15).
Traced replays of four NA flips (`build/scratch/duel/nckland/fr2`, bin1, nc_known on vs off, each reproducing its
A/B game): the knowledge comes from tutor reveals (Flamekin Harbinger's revealed top in Elementals, EE's own Sterling
Grove / Idyllic Tutor reveals, Prevent Damage's wishes) and moves a close decision, after which the games are different
deals. Elementals e004_g15 (->opp): EE's play is identical through T4's Parallax Wave; off, EE uses the Wave in main 1;
on, it holds it and dies R5 to a 10-point burst. e068_g04n (->opp): EE's T2 casts Exploration instead of activating
Sterling Grove for the Wave. e057_g05n (->opp): Elementals diverges first (its T3 land: Myriad Landscape vs
Terramorphic Expanse), i.e. the opponent's model of EE's public cards moved the opponent. Prevent Damage e013_g08n
(->EE): with nc_known EE's forecast of PD keeps the Vito that Living Wish revealed (forecast burn 0 vs 1-3 at R3);
EE's visible T3 is the same (Forest, Idyllic Tutor -> Opalescence) but its T4 draw differs, consistent with the tutor
taking the other Opalescence copy before the post-search shuffle (not traced further). Elementals is the one deck below zero
(-3.3 pp, 2 ->EE / 4 ->opp); no shared defect was found in these: they are a better-informed model making a different
close call. nc_known is a sound modelling fix (the information is public), so it stays ON; the A/B is its play-change
validation.

**The six clearest NK flips, traced** (`build/scratch/duel/nckland/fr1`, bin1, K = 1 vs K = 4, nc_known off; each
replay reproduces its A/B game byte for byte): critter e013_g16 and e068_g19, merfolk e063_g06, cyclone e023_g10 (->opp)
and giants e065_g08, snow e018_g17 (->EE). In all six EE diverges first, at its T1 land: K = 1 plays a fetch (5 of 6:
Windswept Heath / Wooded Foothills, cracked into a shock land for Utopia Sprawl in critter e068 and merfolk e063), K = 4
a hand land (Temple Garden, Sunpetal Grove, Forest) or, in cyclone e023_g10, NO land at all (the T1 land skip of 6.7
again: with the fetch + Sprawl keys dropped, the idle pass won the aggregate). The opponent's play only differs after
EE's. So the K = 4 flips are the root-key defect plus the re-deal a changed fetch causes, not a K effect.

**Known flips from earlier changes, at K = 4** (`build/scratch/duel/nckland/asflip`, fixed binary on the
always-sweep + HEX base: arm L1 = K = 1, LA = K = 4 for EE only (`a_nc_k` 4, `b_nc_k` 1), both nc_known on): the 27
always-sweep "->opp" keys (c11fix5 report) and the two HEX Merfolk keys (merfolk e049_g06n, e064_g11; c11fix7 HX vs
LDm). In the NK A/B (binland base, both sides K = 4) merfolk e049_g06n is also ->opp. **Result (binary 79b517020,
i.e. with the root-key fix but before the no-win fix below):** L1 reproduces the loss in 26 of the 29 keys (24 of the 27
always-sweep keys -- boars e002_g11, elementals e072_g01 and pd e038_g19 are EE wins on this base -- and both HEX keys).
LA (EE-only K = 4) turns **15 of those 26 losses into EE wins** (14 of 24 always-sweep: antilife e028_g17, boars
e022_g09n, burn e014_g08n, creature_giving e068_g05n, critter e002_g18n, elementals e000_g15, giants e002_g06n /
e014_g05n, merfolkturns e002_g18n, mill e113_g02, pd e002_g10n / e025_g16, spirits e066_g09, stompy e037_g00; and HEX
merfolk e064_g11) and **newly loses none** (the 3 L1 wins stay wins). 6 of the 29 are byte-identical under K = 4 (boars
e055_g14n, elementals e072_g01, merfolk e049_g06n, merfolkturns e058_g14n, snow e031_g12, stompy e076_g00n), so 15 of
the 21 perturbed losses became wins. CPU: total x3.89, EE's own turn x9.1 (17.8 vs 2.0 s per turn). **Not a K verdict:**
the keys were selected as EE losses, so any perturbation can only flip them toward EE (regression to the matchup's base
rate); it shows K = 4 for EE does not reproduce the always-sweep / HEX losses, and the valid measurement (below) decides.

**A second defect: a playable candidate with no win on a sample was scored "absent" (fixed in 64eca3393).** The fixed-key
runs still dropped many candidates: `nckland/smoke4` (21 smoke duels, K = 4, 79b517020) dropped 38% of EE's candidates
(94 / 247 in multi-candidate decisions; the defective `nck/smoke4` 55%, 171 / 309), and `nckland/fx` 36% (32 / 89). The
`[nc-k] cand ... wt:` lines of `fx` showed the shape: the idle pass (`<pass>`, playable on every sample by construction)
was -1 on some samples, and in several decisions EVERY candidate was -1 on one sample (seed 8200066 T5: sample 1's own
search returned no line, so all four candidates were dropped and sample 0's answer played by default). Cause:
`FSLineWin` keeps a line only for a plan that wins inside the horizon (its best starts at max_turns + 1 with no phases),
so the search restricted to a playable candidate that wins nowhere on that sample returns no line (`<none>`), and the
stage-2 check "the returned key is the candidate" scored it -1 = absent. It is the sweeper-shaped sample the aggregate
exists to count, not a plan that sample cannot play. Fix: the root filter counts the plans it admitted
(`RootFilter::admitted`); `nck::SampleValue`: admitted + no line = NO WIN on that sample (max_turns + 1), not admitted =
absent (-1). Unit test "a playable plan that wins nowhere on a sample scores no-win there, not absent". The trace now prints
no-win as `nw` and a true absence with the key the search returned (`[nc-k]   absent cand ...`); the `[nc-k]` line gains
`nowin=`. **Re-traced (`nckland/fx2`, the six keys at K = 4 on 64eca3393):** EE drops 32 / 89 -> 2 / 75 (3%), the
opponent 13 / 31 -> 0 / 23; the 2 remaining are idle passes with no win on ANY sample (nothing to play, correctly
dropped); **0 true absences** (no `absent cand` line), 52 + 18 no-win sample values. No other sample-specific key part was
found (the coarse parts of the key -- a fetch activation's target, the colour of Utopia Sprawl -- merge decisions, they
never split one).

**T1 at K = 4 on the fixed binary (`fx` / `fx2`, the six keys):** every key plays a T1 land (cyclone e023_g10 now
plays Windswept Heath, cracks it and casts Utopia Sprawl, where the defective K = 4 played no land); the fetch + Aura
plans are scored on every sample (critter e068_g19 T1: fetch + Sprawl 7 6 6 7 vs Temple Garden + Sprawl 7 6 6 6 -- kept,
and outscored by one sample's turn, so K = 4 plays Temple Garden + Sprawl); critter e013_g16 Sunpetal Grove (K = 1:
Forest); merfolk e063_g06 Temple Garden + Sprawl; giants e065_g08 Forest; snow e018_g17 fetch + Wild Growth (= K = 1).
T1 play looks sane: the choices are now real K choices between scored plans.

**Gates of the no-win fix** (64eca3393, binary `nckland/bin2`, built directly at 2 jobs; `nckland/gates2_result.txt`):
units 4678/4678; identity 23/23 vs `nc/landid`; K = 1 smoke byte-identical to the landed binary's, nc_known off 21/21
(`smoke1off`) and on 21/21 (`smoke1on`) -- K = 1 play does not move; split viewer process == in-process 7/7 (`parity2`,
5 at K = 4, 2 at K = 1).

**The valid K measurement (launched 2026-12-12, `build/scratch/duel/nckK/`):** one pooled batch on ab4's 1199 duels,
binary 64eca3393 (`nckK/bin/mtg`, copied from `nckland/bin2`), nc_known on in every arm: **K1** = K = 1 both sides (the
landing default; byte-identical to the landed 79b517020 by the gates above), **K4** = K = 4 both sides, **KE** = K = 4
for Enchanted Evening (side A) only. 3597 jobs, no `same_seed_inflight`, `--threads $(nproc)`, MTG_RSS_CAP_GB 30, under
BOX.lock after the parent's viewer runs (`ee_defence/parent_chain.DONE`). Chain `nckK/chain.sh` (retry loop), markers
`nckK/ab/DONE` / `nckK/ab/STOPPED`, report `python3 nckK/rep.py nckK/ab/batch.err` (K4 and KE each paired against K1).
Estimated ~480 core-h (K4 ~230, KE ~200, K1 ~55), i.e. ~20 h on 24 cores.

**Gates of the landing** (wip/duel-nck-land 79b517020, src tree e4f151aed = origin/feature/control-mode cbdbc50d1 + nck +
the wire hunk + split K + the key fix; binary `build/scratch/duel/nckland/bin`, built with `./build.sh` at 2 jobs):
units 4677/4677; goldfish/control identity 23/23 vs `nc/landid`; K = 1 nc_known off smoke 21/21 byte-identical to the
landing tip's own K = 1 output (`nckland/refHX`: c11fix7/binHX, src-identical to 29f08f679 = cbdbc50d1 src, built in a
cloned build dir); K = 1 nc_known on (the new default) 21/21 identical to it too (no smoke duel carries public knowledge
on this base); split viewer process == in-process 7/7 (`nckland/parity`: K = 4 merfolk e005_g16, pd e005_g03n, burn
e005_g08, galadriel e005_g08, cyclone e007_g12; K = 1 elementals e004_g15, cyclone e007_g12), 0 gaps, 0 failures.

### 6.10 The land-drop "tie" (6.4's OPEN question) on the current tip (wip/duel-landtie, 2026-12-19)
Repros on the feature/control-mode tip (src d64c19290, K = 8), `build/scratch/duel/landtie/` (`probe.sh`, `runs/`);
full write-up `logs/duel/landtie/findings.md`.
* **6.4's Dragons e006_g19 T1 is fixed on the tip** (6.7's sampled-copy shuffle): EE plays Temple Garden + Exploration
  (K = 8 aggregate: TG + Exploration 56, the idle pass 67, summed win turns).
* **Main 2 never plays the deferred land because EE has no main 2.** `play_this_phase` (AIEngine::TakeTurn) opens a
  post-combat main only for a `DeckUsesSecondMain` deck (or the untap / dig / provider live cases); EE is not one, and the
  search runs with `second_main = false` too. So "(defer)" at main 1 IS "no land this turn", in the model and the game
  alike; nothing is lost between them.
* **The three dv_space misplays are not ties, not a budget order, and not the missing `tb`.** The K aggregate picked the
  no-land candidate on a STRICT difference every time (summed win turns over 8 samples, no win = 16): Prevent Damage
  e053 T1 (control) idle pass 86 vs Temple Garden + Wild Growth 87; e036 T3 (tip) idle pass 114 vs Heath / Foothills 115;
  e036 T4 (tip) no land + Enchantress's Presence 112 vs Heath + EP 113; e043 T2 (control) no land + Wild Growth 62 vs
  Heath + Wild Growth 64 (all 8 samples win). Each restricted search reaches the depth its sample's own search reached
  (traced: `reached == want_depth`), every candidate gets a fresh budget, and the idle pass is scored like any other
  candidate, so the evaluation order cannot starve the land lines. The difference is ONE or TWO samples: e.g. e036 T3
  sample 2 (d2) plays nothing on T3 and T4 and wins T8 in its rollout, the Heath line T9; e036 T4 sample 2: Heath + EP no
  win, no land + EP T8. With 2 of 8 samples winning at all (T3/T4), one sample's line decides.
* **Holding lands is a REAL option for this deck, so no land-drop dominance exists.** Enchanted Evening + Opalescence
  makes every land a 0/0 creature (both sides), so lands kept in hand are the mana after the wipe (the real game does it:
  control e036 r8 casts EE + Opalescence and then plays Windswept Heath); Calming Verse destroys our own enchantments
  (every permanent under EE) only if we control an untapped land; and against Prevent Damage each fetch crack is a life in
  a race EE won at 1 life (candidate e036). A per-sample line knows its sample's draws (strategy fusion), so with few
  winning samples it can time the hold perfectly; that is the mechanism, and the remedy is an evaluation question (K, the
  aggregate), not a tie-break. A "land drop dominates the pass" fold would be unsound for EE.
* **Two real defects in the K aggregate, fixed** (both ORDER / completeness, no option removed, the idle pass stays):
  (1) an EXACT tie on (samples won, mean win turn) went to sample 0's candidate order, dropping the root's own land order
  (`EnumeratePlansWithLand`: the deck's LandPlanTieKey, else develop first unless PreferHoldLandDrop); `nck::LandTieKey`
  restores it for exact ties only (`MTG_NCK_LAND_TIE`, default on; `[nc-k] ... landtie=1` when it decided). (2) ONE
  proposal that is not sample 0's answer (sample 0 found no line) skipped the scoring shortcut's assumption: the empty
  sample-0 line was played, i.e. the K = 1 fallback on sample 0 alone, and the other samples' plan was never scored
  against the idle pass; it is now scored (`MTG_NCK_LONE_PROPOSAL`, default on; `lone=1`).
* **Measured:** 737d700ad. Units 4793 / 4793; smoke 0 of 255 configs changed (no K > 1
  duel rows). The three misplay games replay IDENTICALLY to the tip on the fix (e053 and e043 were control-only misplays
  already fixed on the tip; e036 r3's hold remains): across their 59 K decisions `landtie=1` fired 0 times and `lone=1` 4
  times, every one picking what the old path played. The misplays are strict 1-2-sample differences (see above), so
  moving them is an aggregate-design question (K, the few-winners rule) for the USER, not a tie-break. The 60-game fix
  arm and its paired compare: `logs/duel/landtie/findings.md` section 5.

## 7. K joint samples per decision (wip/duel-nc-k, 2026-12-11)

### 7.0 The USER rulings (verbatim)
> "it seems to me that our sampling should align with the sampling we do for the library. So, in other words we sample
> all unknown cards at once a certain number of times in order to make our decisions."
>
> "How does one potential future make sense for our decision making? Doesn't that risk relying fully on one situation?
> So for example, if against a deck with sweepers you might sample a hand with none and assume you can go wide, but the
> real hand has sweepers. Probably the reason this hasn't caused that much trouble yet is because we knew the opponent's
> hand?"
>
> "we shouldn't read the opponent's hand. We should, however, know how many cards they have and do some rollouts under
> uncertainty." / "I mean granted assuming their library could also cause some issues, but assuming the hand is even
> worse." / "We should probably still sample the library somewhat, but if we are already doing hands we could just do the
> library at the same time."

### 7.1 What one joint sample is
A side's own-turn search never holds the other side's hand: `PrepareDuelState` removes it, and the other side enters the
search only through the race lookahead, whose development comes from the **development forecast** (the other side's
next turns played by its own engine on ONE determinisation of its hidden hand + library, `MakeForecast`). So a joint
sample k of everything the deciding side cannot see is the pair
* its own unseen library order: `nclib::BlindCopy` with key k (sample 0 = the existing `blindsearch::View`), and
* the other side's hidden hand + library: the forecast made on determinisation k (`DeterminiseSample`, sample 0 =
  `Determinise`, the existing forecast).
The forecasts are made before the turn, one per sample; `nck::InstallSample(k)` (a hook the duel runner installs on the
side's thread for its real turn) points the lookahead at forecast k and clears the per-game search caches, which were
filled under another forecast (the same reason the runner clears them when a turn's forecast changes).

### 7.2 The decision: expected value over the K samples, not a vote
At the main-phase root (TakeTurn's `FullSearchLineHybrid`; NcK.h, AIEngine.cpp "K JOINT SAMPLES PER DECISION"):
1. **Propose.** The side's own search runs on each sample (each with the side's per-decision budget). Each returns that
   sample's best root plan. The candidates are their distinct root keys (sample 0 first) plus the idle pass.
2. **Score every candidate on every sample** (common random numbers): the same search on sample k with its root
   restricted to the candidate (`nck::RootFilter`, read at FSLineWin's outermost node: the plan loop, the breakpoint
   wave loop after its report, the group-wave tranche and Revelation scorers), at the depth sample k's own search
   reached, with a fresh per-decision budget. A sample's own answer keeps its own value.
3. **Completeness rounds (budget-staged).** While the cross-evaluation has spent less than K decision budgets, every
   sample searches again with every scored candidate EXCLUDED; what it finds is scored on all samples (step 2). The
   rounds stop when no sample finds an unscored root plan. At an unlimited budget they run to exhaustion, so every root
   plan is scored on every sample and any plan is findable; a finite budget only orders the work (proposals first).
4. **Pick the best aggregate** (`nck::Pick`). The root key (`nck::RootKey`) is the land decision (with its fetch target
   and face) and the actions with their X and targets; the breakpoint continuation is not part of it, because under NC a
   continuation after a draw is re-solved when the draw is seen. A target that is a card of the side's own library at
   the root (a land the plan fetches and then enchants) is keyed by its name: which copy a fetch takes depends on the
   sample's library order, so by card number one decision had a different key on every sample and was dropped (the
   defect the A/B found, 6.9; fixed 2026-12-12). A candidate one sample cannot play (its key names a card only another
   sample drew) is not a root decision and is dropped.

**The aggregate, and why.** Per sample the search returns a win turn (no win = max_turns + 1: the plan dies in the race
lookahead or never wins). Order: (1) the number of samples won, (2) then the mean win turn, (3) then the candidate
order (sample 0's answer first, so K = 1 is exactly the single-sample engine and exact ties keep it). The duel result is
win / loss, and the USER's anchor is the win rate, so the estimated win probability comes first; a sample with no win
is precisely the sweeper-shaped failure ("go wide" in a world where the sweeper is in hand). The mean win turn is the
search's own scale and the K = 1 objective, so among equally safe plans the faster one is taken. A plain mean with
no-win = max_turns + 1 would bury a lost sample in turn arithmetic (at max_turns 15 a loss costs 16 turns / K); ordering
by samples won says the same thing explicitly. The graded leaf tie-break is not in the per-sample value (the search's
line carries only the win turn); ties go to sample 0's answer.

**Why not the vote.** `MTG_BLIND_K` played the plan most samples chose. A vote compares answers, not values: a plan
that is second best in every sample (the robust "hold back") never gets a vote, and a plan that wins fast in 3 samples
and loses in the 4th outvotes one that wins a turn later in all 4. Scoring every candidate on every sample is what
makes the decision an expectation.

**Strategy fusion, and how this limits it.** A determinised search plans each sample as if it knew that sample's hidden
cards: its line in sample k "knows" which card it will draw and what the opponent holds, so a value averaged over
per-sample optimal lines overstates what a player without that knowledge can get. Here (a) the thing compared across
samples is ONE root decision (the same land and actions in every sample), committed before any hidden card is known;
(b) a key that only one sample's draw makes playable is dropped; (c) what happens after the root is re-decided in the
real game as information arrives: NC never replays a line past the phase, the breakpoint continuations re-solve after a
draw, and every phase searches afresh. The fusion that remains is inside each sample's continuation (it plans the rest
of the turn and the next turns knowing that sample's future); with K samples that optimism is shared by every
candidate, so it shifts values rather than ranking them, except where one candidate's value depends on a
future-specific follow-up much more than another's.

### 7.3 Sites (scope)
* **The main-phase root search (main 1; TakeTurn's `FullSearchLineHybrid`): K samples.** It decides each turn's land,
  development and the Wave / Opalescence setup: the decision the USER's example is about. (The old vote ran only here
  too: TakeTurn reaches `FullSearchLineHybrid` only at a pre-combat main.)
* **The development forecasts of the other side: one per sample** (that IS the joint sample's opponent part). Inside a
  forecast the modelled side decides with one sample (K is set only on a side's own thread for its real turn): K inside
  the forecast would be K x K forecasts and the forecast is a model, not a decision.
* **Response windows (FoV and the generic windows): `fov_window_k` follows `nc_k`** unless the manifest names it. They
  already score every option on the same K seeds (`FovDetSeed`, common random numbers); the default was 1.
* **One sample, for now:** main 2 and the main-1 fallback (`SolveWithLookahead`, whose root has several unscored
  shortcuts a restricted root would hit), the breakpoint continuation re-solves, the crossing / resolution-fetch / land
  searches and the reveal choosers (`BlindChooseOutcome` already compares options on one shared sample). Each is a
  continuation decision made after the K-sample root has committed the turn's plan, and each gets fresher information
  (a draw, a reveal, combat) than the root had. If K shows a gain, main 2 is the next site (it needs the same root
  filter in `SolveWithLookahead` plus scored single-candidate returns).
* **A human side** samples nothing: K is set only for an engine side.

### 7.4 Variance reduction on the opponent's hand (stratified joint samples)
The coordinator's note, on the USER's "assuming the hand is even worse": with small K, plain random hands can all miss a
card that is likely in hand. `DeterminiseSample(k)` takes sample 0's permutation of the pooled hidden cards and gives
sample k the k-th disjoint hand-sized segment of it (wrapping when K hands exceed the pool); the library is the rest,
shuffled with the sample's own seed (sampled, never fixed). Each sample's hand is marginally a uniformly random hand
(the true hypergeometric odds; unit test checks the frequency), so the estimate is unbiased; the K hands are as
disjoint as the pool allows, so a card is in some sample's hand more often. Pool 46, hand 6, K = 4: a card with one
copy is in none of the 4 hands with probability 0.57 independently vs 0.48 stratified; with two copies 0.32 vs 0.22.
At K = 4 it helps but does not cover the hand: a single copy is still missed half the time.

### 7.5 Known hand cards (USER: "what we see from discard or other things that reveal the opponents hand should be
remembered and not resampled")
See 7.7 for status. Audit (wip/duel-nc-k, from cards.json): EE's Idyllic Tutor reveals into hand; Sterling Grove,
Enlightened Tutor, Worldly Tutor and the Harbingers reveal onto the library top; Karoo lands (Azorius Chancery, Gruul
Turf) return a land to hand; Sink into Stupor / Remand return a spell or permanent to its owner's hand; Herald's Horn,
Frost Augur, Scrying Sheets reveal into hand; Beseech the Queen, Living Wish, Sylvan Scrying, Ranger-Captain of Eos,
Cultivate reveal a tutored card; Ilharg returns to hand; Haven of the Spirit Dragon / Haunted Fengraf regrow; Goblin
Guide reveals the defender's top (into hand if a land); Light Up the Stage / Atsushi / Tectonic Giant stage cards
face-up. `EnterHand` (core/HandEntry.h) is the one choke point and carries the reason (Bounce, Recur, Countered,
Reveal, Stage, Tutor are public; Draw, Dig, Opening are private). Gaps: `Determinise` pooled every hand card (and the
staged ones) and dropped every public top; Silvergill Adept's reveal records no card.

### 7.6 Behavioural inference ("if they had it they would have played it"): DESIGN, likelihood weights
USER: *"The only tricky thing that a real player does that I'm not sure we can fully include is the idea of 'if they
had this they would have played it previously'. That is usually to see with lands when none were played and sometimes
with counterspells or something of that nature."* All of it is a **likelihood weight on each joint sample** (`nck::Pick`
already takes per-sample weights), never a hard exclusion: players sandbag and the engine's model of the opponent can be
wrong. Evidence applies only to the cards held AT THAT TIME (a snapshot of the hand's card numbers when the evidence
arose); cards drawn later are unaffected. A sample's weight is the product of its evidence factors; the stratified
samples are then a self-normalised importance sample (with K = 4 a weight near 0 effectively drops a sample, so the
factors must stay well above 0).
* **Missed land drop (first and strongest).** The player had a land drop available and played no land: a sample whose
  hand still holds a land from the snapshot gets a factor (e.g. 0.1). Bookkeeping: at the end of each turn of the
  player, if `lands_played_this_turn == 0` and a drop was available, store the hand numbers. Cost: one vector per
  missed drop on the player's state; one pass over the sample's hand per forecast. Cheap.
* **Counterspell not cast.** USER: *"if you tapped out for something relevant and they didn't counter and didn't spend
  their mana in some other way they probably couldn't counter it."* Fires only when ALL hold: (a) the spell was
  IMPORTANT by the engine's own valuation (a large swing of the race / win-turn estimate, not a card list); (b) the
  caster tapped out or nearly so, so holding the counter bought the opponent nothing; (c) the opponent had untapped mana
  of the right colours for a specific counter in their deck; (d) that mana went UNUSED (no instant, ability or other
  spend before it emptied). Then hands from the snapshot holding that counter are down-weighted. If they spent the
  mana on something else there is little or no evidence. Needs the importance measure first.
* **Delayed sweeper.** USER: *"holding a sweeper to wait for more creatures to drop is not usually a good idea if you
  have 2. So, if they held back it gives some evidence to the one they cast being the only one they had."* The opponent
  could have swept a real board, WAITED one or more turns while more creatures landed, then swept: down-weight a SECOND
  sweeper among the cards held during the wait. A sweep at the first good opportunity is no evidence. Weaker than the
  counter case.
* **Scale by the cost of the wait, measured as EXPOSURE.** USER: *"Particularly if holding back puts their life total at
  risk by waiting"* and *"If they have to risk lethal lines from your aggressive deck (say though lord pumps) that makes
  it very unlikely they have another."* The factor is strong when, during the wait, our board could plausibly have
  dealt them lethal (attackers plus pumps such as lords, from the hand-size-sampled view they had: the engine's own
  forecast of our maximum damage at that point), weak when the wait exposed them to little. The same principle applies
  to the counter case: the more a holding pattern cost them, the more it says about what they lack.
* **Implementation order:** the land factor first (it needs no importance measure); the counter and sweeper factors
  after an importance / exposure measure exists. Each is a separate A/B arm.

### 7.7 Status (2026-12-12; default K changed 2026-12-13)
* **2026-12-13: INTERIM DEFAULT K = 4, both sides, every route** (`duel::kDefaultNcK` in `src/duel/DuelRunner.h`: the
  batch manifest default -- `MTG_DUEL_NC_K` still overrides and a response window's `fov_window_k` follows K --, the
  `SideConfig` default, the split viewer process's JSON fallback, and the human-duel viewer's AI side, which now also
  sets `fov_k` as the batch does). A human side still decides with one sample. The USER, verbatim: *"I'm not entirely
  sure what samples per decision means here, but if it means the number of unknown card samples we take it has to be
  higher than 1. It's not clear to me whether even 4 is enough, but it would be much closer. We may need something
  higher like 8, but this is something we need to spend time testing and determining based on results and I'll also
  provide my own feedback on once I'm looking at games. I don't want to see a lot of bad decisions caused by not
  sampling enough."* and *"We do need the duel-viewer to act the same as normal play."* **4 vs 8+ stays the USER's
  decision**, on the nckK K8 / K4 / K1 A/B (`build/scratch/duel/nckK/`). Replay set3 (the viewer's default set) is the
  105 set1/set2 seed pairs at this default.
* **Landed on wip/duel-nck-land** (79b517020 + docs; rebased on feature/control-mode cbdbc50d1): K joint samples
  (default K = 1, byte-identical), stratified hands, `nc_known` (default ON: a sound modelling fix, validated as a play
  change by the NA arm, 6.9), `m_public_known` on the duel wire, the public hand cards and revealed top in the split's
  export (`ExportSeat::known_hand` / `known_top`, put back by `ImportScratch` under `t_nc_known`), K > 1 in the split
  viewer process (`Half()`, one export for all K forecasts; human side K = 1), `nc_k` / `nc_known` in the split's side
  JSON, manifest `a_nc_k` / `b_nc_k` (one side's K, for attribution), and the root-key fix (6.9). Gates in 6.9.
* **Second K fix on wip/duel-nck-land: 64eca3393** (a playable candidate with no win on a sample scores no-win, not
  absent; 6.9). K = 1 byte-identical (gated). It must land on feature/control-mode before a K > 1 default can.
* **K > 1 is a USER decision**, not taken here. The A/B (NK) measured a K = 4 with two defects (6.9): no valid verdict
  yet. smoke4 / fx / fx2 / asflip are done (6.9): drops 55% -> 38% (root key) -> 3% (no-win; 0 true absences), T1 sane,
  and EE-only K = 4 turns 15 of 26 reproduced always-sweep / HEX losses into wins with no new loss (selected keys).
* **Running: the valid K measurement** (`build/scratch/duel/nckK/`, K1 / K4 / KE on ab4's 1199 duels, 6.9); markers
  `nckK/ab/DONE` / `STOPPED`. Its numbers go to the USER as the K question (K = 1 vs K = 4; per-sample budget likewise).
* **Not taken from wip/duel-telepathy:** its `HiddenLibrary` change (a library reader's view of the other side's
  library excludes the hand cards that side's model knows). Landed with Telepathy (wip/duel-telepathy-land, 7.8).
* Next for K: the nckK report, then main 2 as the next K site (7.3).

### 7.8 Telepathy: the information test (USER Q6, 2026-12-11)
> "Q6: I assume this is correct, since the two have different information? They cannot fully simulate the same lines as a
> result, though they should match when all information is known. A good test could be for both players start with a
> copy of Telepahthy out. (which makes the opponents hand be visible) In that case, they should have close to the same
> information. (except for topdecks after casting cards like ponder."

**The card.** Telepathy {U}, Enchantment, "Your opponents play with their hands revealed." (Scryfall). A static ability
of a permanent (CR 611.3a): while it is on the battlefield every opponent's hand is public information (CR 400.2). It
changes no game action. cards.json: `opponents_play_with_hands_revealed: true`; the loader notes the name in a side
table (`src/cards/RevealedHands.h`), because the duel's NC model is the only reader and CardParams is in every
precompiled header. `analyze_deck.py` reports the oracle phrase without the param as a gap.

**In the NC model (t_nc_known; the 7.5 mechanism).** `duel::HandRevealed(s, p)`: a permanent another player controls in
`s` (in a side's duel state, the other side's projection) has the static. Then:
* `DeterminiseSample` keeps p's WHOLE hand, in order, in every joint sample; only the library is sampled (its order is
  never read).
* `HiddenLibrary` (the E8 library view of a mill / exile reader) leaves the known hand cards out of the pool, so no
  hand card is drawn into the library view. (The same now holds for publicly known cards without Telepathy.)
* Memory: `MarkRevealedHand` marks every card of a revealed hand `m_public_known` at the owner's turn start (after the
  projection), at every window of its turn (GenericWindow's first lines; RunDuel installs the window hook whenever the
  hand is revealed, and with the responder's window mask empty the window then returns false), and at its turn end, so
  cards seen while revealed stay known after Telepathy leaves (a Force of Vigor / Calming Verse / Wave on it). Draws
  after it leaves are private again. (The first version marked at turn boundaries only, so EE's Calming Verse on the
  other side's Telepathy forgot EE's draw-step card of that turn: d92a9173f.) The split driver (DuelSplit.inc
  `Half()`) takes the same marks on X's real state in X's own process: after the projection, at every window (a
  `TelepathyWindow` wrapper around whatever window hook the peer installed -- direct, emulated, remote or none) and
  after the turn (landing 2026-12-12).
* The static is read off the PROJECTION: in a side's duel state the other side's Telepathy is its Snapshot projection,
  renamed "Telepathy (opp)", so `revealed_hands::Note` records both names. (The never-compiled first version read the
  bare name only: `HandRevealed` was false in every real duel state. a728f8aad; the unit test now builds the projection
  through `duel::Snapshot`.)
* nc_known off (the A/B control arm) ignores it, as it ignores every public card.
* `m_public_known` rides the duel wire (`public_known`; landed with nck, 6c2bfeebd), so the viewer's split processes
  keep it.
* **The split (USER: "We do need the duel-viewer to act the same as normal play").** The public export's
  `known_hand` (nck, 38ab958ba) carries the WHOLE hand, in order, while it is revealed (`HandRevealed` on the
  exporter's state), and `ImportScratch` now sets the imported battlefield before its `Determinise`, so the scratch
  keeps the revealed hand whole exactly as the in-process model of the real state does (unit test in
  test_duel_proc.cpp: every joint sample equal, card for card, including hand cards never marked).
  `HiddenLibrary` runs on the owner's real state in both drivers.

**Test fixture.** Manifest duel `start_perms` (both sides) / `a_start_perms` / `b_start_perms`: card names a side controls
from its first turn, outside its deck (numbers 900+, put onto the battlefield after the mulligan, no cast). Read by both
drivers (the split's side JSON carries `start_perms` to the server process; `SplitBegin` adds them where RunDuel does).

**The agreement metric (log only, `MTG_DUEL_AGREE=1`, needs `--game-trace-dir` for full loggers).** One `[agree]` line
per record, comparing a forecast of the active side's rest of turn (its CAST_SPELL / PLAY_LAND lines) with what it
really did from that point to the end of the turn (`first`: the first action or "none" agrees; `seq`: the whole sequence
agrees). Two kinds of record:
* `window ...` / `fov ...`: every searched response window; the prediction is the window scorer's own forecast
  (FovForecast's first ply) for the candidate the responder chose, at the scorer's price (FovForecastMs) and with the
  scorer's engine (not blind, no race lookahead): what Q6 is about.
* `probe draw-step`: after the active side's draw, the responder's model of it (NcModelOf: hidden zones as the
  responder knows them, plan pins cleared) is played to the end of the turn by a copy of the active side's engine at its
  OWN play settings (depth, PlayBudgetMs, blind search, race lookahead with its own development forecast). One per turn,
  so it has the sample size the windows lack (a few windows per duel); a difference is information, the random draws of
  the blind search, or the blocks (the probe's blocks are the forecast's notional ones, the real ones are the defender's
  search) -- never a budget.
Metric v2 (311f0d55d): the probe also plays X's turn with the same engine on X's REAL state (the ORACLE), so model vs
oracle is the information gap alone and oracle vs real is everything that is not information (the responder's
responses, blocks, the search's warm state). Each record carries what the responder knew: `rev` (X's hand revealed),
`hu` (X's hand cards it does not know), `hm` (the probe model's hand cards that are not X's), `kt` (X's privately known
library top). Lines are "PHASE TYPE card" with the draws as context, cut at the next DRAW phase (an Emrakul extra turn
keeps the turn number). `scripts/duel_agree_report.py LABEL=batch.err@tracedir ... [--dis LABEL]` aggregates them and
puts each probe disagreement in one class (info:hand / info:top / info:draw / info:other when the oracle agrees; resp /
combat / engine:other when it does not).

#### 7.8.1 Measurement (2026-12-12, binary d92a9173f content, `build/scratch/duel/telepathy/runs/agreeT3`)
18 TP duels (both sides start with Telepathy) + their 18 NO twins (no Telepathy): Enchanted Evening (A) against
Unpredictable Cyclone, Boars, Merfolk, Dragons, Giants and Creature Giving, three seeds each (the nck A/B pairs),
nc on, nc_known on, K = 1, budget 20 / turn budget 100. Probe records with a non-empty prediction or real line
("model seq" = the responder's model of the active side played the active side's exact rest of turn):

| opponent | TP: EE active | TP: opp active | TP: hand fully known (rev=1, hm=0) | NO: EE active | NO: opp active | oracle = real, TP / NO |
|---|---|---|---|---|---|---|
| Unpredictable Cyclone | 9/18 (50%) | 12/21 (57%) | 20/29 (69%) | 1/21 (5%) | 1/20 (5%) | 39/39 / 40/41 |
| Boars | 10/16 (62%) | 14/17 (82%) | 23/23 (100%) | 0/17 (0%) | 1/17 (6%) | 33/33 / 34/34 |
| Merfolk | 13/20 (65%) | 17/18 (94%) | 28/29 (97%) | 0/17 (0%) | 0/16 (0%) | 38/38 / 33/33 |
| Dragons | 14/18 (78%) | 17/18 (94%) | 30/32 (94%) | 0/16 (0%) | 1/17 (6%) | 36/36 / 33/33 |
| Giants | 15/21 (71%) | 19/20 (95%) | 33/35 (94%) | 0/22 (0%) | 6/21 (29%) | 41/41 / 43/43 |
| Creature Giving | 10/13 (77%) | 13/14 (93%) | 23/26 (88%) | 1/16 (6%) | 0/16 (0%) | 27/27 / 32/32 |
| **all** | **71/106 (67%)** | **92/108 (85%)** | **157/174 (90%)** | **2/109 (2%)** | **9/107 (8%)** | **214/214 / 215/216** |

First action agrees: TP 190/214 (89%), NO 43/216 (20%). Whole rest of turn: TP 163/214 (76%), NO 11/216 (5%); hand fully
known and no private library top (kt = 0): 154/167 (92%).

**The oracle replays the real turn exactly** (214/214 TP, 215/216 NO; the one NO miss is a turn in which Cyclone's Remand
answered EE's Utopia Sprawl, a response the probe does not model). So the probe machinery is faithful: every model-vs-real
difference is information.

**Every TP disagreement (51) has an information cause; none is unexplained:**
* 34 `info:hand`: the responder did not see the whole hand (rev = 0). The fixture does not keep Telepathy in play: EE
  removes the opponent's Telepathy in 12 of the 18 TP duels (destroyed in 6, e.g. Calming Verse; a pitched Force of Vigor
  in 3; exiled by Parallax Wave in 3), and Giants destroyed EE's in one. After that the cards seen stay known (rev = 1
  always gave hm = 0; one rev = 0 record had a fully remembered hand) and later draws are sampled, as ruled. Under EE's Opalescence each Telepathy is also a 1/1 creature (real
  rules), so it attacks, blocks and is a Force of Vigor target -- the TP arm plays a different game from the NO arm, which
  is why the arms are compared on rates, not per game.
* 10 `info:draw`: a card drawn inside the turn before the divergence (Brainsurge, Brainstorm, Ponder): the model's draw
  is a sample of the library, X's is the real card.
* 4 `info:top`: X knows its library top (kt = 1, after Ponder / Brainstorm) and the responder does not (USER: *"except
  for topdecks after casting cards like ponder"*).
* 3 `info:other`, each root-caused by hand to private library information the classifier does not see:
  Unpredictable Cyclone's "exile until a creature" reveal (Cyclone e007_g06 R5: the model's library sample hit Emrakul,
  the real library Ulamog: a library access like a draw); Silvergill Adept's enters-draw (Merfolk e001_g02 R4: the model
  drew a castable Kumena's Speaker, X drew card 40 -- the draw has NO DRAW log line, see below); a London-mulligan bottom
  (Creature Giving e003_g04n R2: X mulliganed to 5 and knows it put Essence Warden + Reflecting Pool on the bottom, so
  its blind search draws from a pool without them; the responder cannot know which cards they are, CR 103.5).

**Window records** are rare (61 window records, 4 informative per arm). TP: 1 of the 4 agrees; one is a hidden-hand
record (rev = 0); the two Merfolk ones (Wave exiles a Silvergill Adept, the scorer predicts Phantasmal Image / Tide
Shaper afterwards, the Merfolk side cast nothing) have the full hand. The window scorer is a cheaper, different engine
by design (FovForecastMs: here the 20 ms model budget against the 100 ms turn budget; not blind; no race lookahead).
**Diagnostic (100 ms window model, `runs/fcms100`, the two Merfolk TP duels re-run with the window scorer at the 100 ms turn
budget):** still 0/2. The scorer again predicts a cast after the Wave (Tide Shaper in e000_g03n R5, Phantasmal Image in
e001_g02 R4) and the Merfolk side again casts nothing. So the gap is not the 20 ms budget; it is the window scorer's
model (not blind, no race lookahead), and it stays a known limitation of that engine. Same run, full-turn probes: model
seq 19/20 (95%) with the hand fully known, oracle 20/20.

**Found while measuring (not fixed here):** an enters-the-battlefield draw (`etb_self_draw`: Silvergill Adept) logs no
DRAW action, so the game log and the duel replay miss the card (the same class as the Oracle's Restoration rider fixed
in EffectHandler.cpp, whose comment notes that logging it moves the play digest: a GT-moving fix for the decks with
such creatures).

### 7.9 Mulligan-keep conditioning and the reveal audit (wip/duel-nckeep, 2026-12-26)
> USER (verbatim, 2026-12-26): "Another thing I was thinking about is that we should be taking mulligans into account.
> i.e. Your opponent wouldn't keep a terrible hand and hence you shouldn't expect to see one if they don't mulligan way
> down in cards. That actually limits what hand they could have started with, though the library and cards drawn are
> generally variance. In addition we should definitely be keeping track of revealed cards if we aren't already."

#### 7.9.1 Reveal audit (every reveal route that leaves a card in a hidden zone, the 22 decks)
Scope: the small set (Enchanted Evening, Stompy, Merfolk, Unpredictable Cyclone, Midrange Burn) and the 20 screen decks of
6.9, main decks, traced in code. No list holds a card that looks at or discards from the opponent's hand, and none holds
Telepathy (OpponentDiscard.h's hand-seen mark and 7.8 are not exercised by these decks).

Already tracked (unchanged): the to-hand tutors with a reveal (Idyllic Tutor, Beseech the Queen, Sylvan Scrying, Living
Wish, Ranger-Captain of Eos, Cultivate: `Tutor`), Herald's Horn / Frost Augur / Scrying Sheets hits (`Reveal`; a miss stays
private), Karoo bounces, Sink into Stupor, Remand, Ilharg's return (`Bounce` / `Countered`), Haven / Fengraf (`Recur`),
staged cards (Light Up the Stage, Tectonic Giant), Goblin Guide's land (`Reveal`), tutor-to-top WHILE on top. Correctly
private: scry / surveil, Brainstorm / Ponder / Long-Term Plans looks and put-backs, the London mulligan bottoms (the
opening entries use `Opening`, which never marks; a bottomed card is never public), Risen Reef's look of an unseen top.

Gaps found and fixed (all behind `MTG_DUEL_NC_REVEALFIX`, DEFAULT ON, per job: `duelhook::t_reveal_fix` =
`t_track_public` && the flag; =0 is the A/B arm that restores the nc_known tracking as it was):
* **G1, a seen top that is drawn lost its mark** (the commonest case: EE's Sterling Grove, Stompy's Worldly Tutor, the
  Harbingers tutor to the top and draw it next turn). `AttemptOneDrawIntoHand` entered it with `Draw`, which clears
  `m_public_known`. Now (`NcTopSeenByOther`, HandEntry.h) a card drawn from a top the other side saw (marked and known, or
  shown by a `library_top_revealed` permanent) stays known in hand. **This is the set6 Stompy__EE__00 case** (seq 23
  Worldly Tutor puts Craterhoof Behemoth on top, drawn at seq 35; at seq 44 EE's forecast of Stompy ignored it): EE's
  sampled worlds held the Craterhoof only when a uniform draw of Stompy's hidden pool happened to put it in hand
  (about hu / |pool| per sample), because its mark was lost at the draw: cause (a), a tracking bug (unit test "reveal fix:
  a top card the other side saw stays known when drawn"). Not settled here: whether EE's development forecast of Stompy
  would then have cast it within its horizon (Craterhoof costs {5}{G}{G}{G}; seq 44 is Stompy's turn 4).
* **G2, the same loss on the dig route** (a Harbinger's top then Risen Reef's look-top to hand, `ResolveOneLookTop`).
* **G3, Silvergill Adept's reveal-from-hand cost marked nothing** (`CanRevealAdditionalCost` only checked that a Merfolk
  existed). `MarkRevealedForCost` marks one Merfolk in hand public (an already-public one if any, else the first in hand
  order), in the real executor (AIEngine::CastSpell).
* **G4, Goblin Guide's revealed NONLAND stayed on top unmarked** (DuelChannel.cpp's owner-side apply) and **Galadriel's
  revealed nonland** likewise: both are now marked public and known on top.
* **Courser of Kruphix's revealed top** was invisible to the other side's model: the top-known test of DeterminiseSample,
  SampleFaceDownHiddenCards and the split export (`known_top`) now also holds while the owner controls a
  `library_top_revealed` permanent.
* **G5, stale marks in the library**: `Library::Shuffle` / `ShuffleByKey` forgot the known positions but not the cards'
  `m_public_known` (a Beseech-revealed Green Sun's Zenith cast and shuffled back stayed "public"; with G1 a later scry onto
  the top would have made it a known draw). A shuffle now clears the marks of every library card (`ForgetPublicMarks`).
  DeterminiseSample's own pool shuffle therefore also clears them on the sampled hand.
* Left as is (low): Ilharg's dies-trigger "third from the top" (public position, not modelled below the top), Unpredictable
  Cyclone's walked cards to the bottom (a public set at the bottom, nothing models a known bottom), Brainstorm putting a
  PUBLIC hand card back (its mark survives, so the model knows it is on top, where a real opponent only knows "hand or the
  top two").

#### 7.9.2 The evidence and its bookkeeping (all public facts)
For the modelled player p (always player 0 of its own state at every determinisation site):
* **The keep** (`Player::nc_keep_info`): recorded, mulligans taken, on the play. Stamped once by the duel after the
  mulligan (RunDuel's `begin` and the split's, `StampKeptHand`), which also stamps every kept hand card `Card::m_priv_hand`
  (a one-bit field beside `m_public_known`: Card is fully packed, so the two share its last byte; sizeof(Card) = 136 and
  sizeof(Player) = 256 unchanged, measured). A rejected 7 or a bottomed card is never stamped: an `Opening` entry clears it.
* **The private entries since** (`Player::nc_priv_draws`): `EnterHand` counts every draw / dig after the keep and stamps
  the card; a fresh public entry (reveal, tutor, stage) clears the stamp (the card is known, not sampled). A RETURN to the
  hand (countered to hand, bounced, recurred) KEEPS the stamp the card carried (s8fix-wwh, `MTG_NCKEEP_RETURN_STAMP`, default
  on): the stamp is its provenance, and 7.9.3 counts "private-entry cards now known in hand" in m. Clearing it dropped the
  card from M (a phantom put-back) and broke common random numbers between a counter window's pass and Remand leaves.
* **The cards that left the hand publicly** = every card of p in a public zone (battlefield, graveyard, exile, the stack,
  the known hand) carrying `m_priv_hand`: the stamp travels with the card, so no hand-exit hook is needed (there is no
  choke point for leaving the hand). A face-down cast counts as an exit of unknown identity.
* **The missed land drop** (`Player::nc_landmiss`, MTG_DUEL_NC_LANDMISS): at the end of each of p's own turns
  (`GameEngine::RunDuelTurn`) with no land played and cards in hand, 1 + the private-entry count then. Only the latest miss
  matters: a land still hidden in hand now that was in hand at an earlier miss was also in hand at the latest one.
All of it is written only while `duelhook::t_track_keep` (nc && (KEEPCOND || LANDMISS)), so goldfish, control and every
duel arm without the flags write nothing. The three Player bytes sit in padding; the split carries them on the wire
(`ExportSeat::nc_keep_info / nc_priv_draws / nc_landmiss`, omitted when 0; the card's `priv_hand` key) and ImportScratch
restores them, stamps the rebuilt hidden hand (every hidden card of the exporter entered privately, else it would be in
`known_hand`) and sets the public zones before its determinisation; PlayForecast re-samples on the complete import, so the
split's forecast models condition exactly as the in-process ones (USER: *"We do need the duel-viewer to act the same as
normal play"*). The human-duel viewer's AI side runs the same DeterminiseSample on the same evidence (the human side's keep
is stamped as any side's; the model asks the human deck's AI keep policy, which the soft factor covers when the human keeps
differently).

#### 7.9.3 The model: a coherent opening hand, then the draws
The current hidden hand is (kept opening hand) - (cards since played from it) + (private draws still held) - (put-backs).
Accounting: n_open + d = m + f + hu + x, with n_open = 7 - mulligans, d the private entries, m the identified public exits
(plus private-entry cards now known in hand), f the face-down exits, hu the hidden hand, x the put-backs (Brainstorm). A
negative x means the bookkeeping missed something: the model falls back to the uniform sample (as it does with no
recorded keep, a hidden hand card the bookkeeping never saw enter, or player != 0).

Generative model, one complete hidden hand per TRIAL:
1. **The opening 7 S** from the admissible cards: the hidden pool (P cards) plus the m identified exits. A public card
   without the stamp (a fetched land, a milled card) cannot have been in the opening hand and is excluded by construction.
   S is stratified by j = |S intersect M| with the exact keep-free posterior of j:
   q(j) proportional to C(m, j) C(P, 7 - j) C(P - n_open + j, d - m + j),
   the last factor being the probability that the d private draws hold exactly the m - j exits not in the kept hand, the
   rest of them still hidden. (By exchangeability, with no keep information the resulting hidden hand is exactly uniform
   over the pool: the sampler only ever adds information.)
2. **The keep**: p's own keep decision on S at its mulligan count, exactly as HandleMulligan takes it (the provider's keep
   floor, stop_at, then KeepHand: the exhaustive keep table, the keep model or the static path; `AIEngine::KeepHandWith`,
   the profile found through `GameState::m_required_pieces`). The sampling side uses the other side's decklist and policy,
   per the Q-B5-6 ruling. A 7 the policy MULLIGANS gets weight `kKeepEps` = 0.05, never 0 (the model of p may be wrong: a
   human, a different keep table, a provider floor). After a mulligan the earlier rejected 7s were shuffled away and say
   nothing about the current hand; only "this 7 was kept at n mulligans" is evidence.
3. **The bottom** (mulligans only): p's bottoming table's kept sub-composition (`DecideBottom`, members as BottomCards
   takes them), else a uniform kept subset; the weight carries the correction C(P - n_open + j_O, d - m + j_O) /
   C(P - n_open + j_S, d - m + j_S) from S's count to the kept part's. A bottomed card that p has since played (possible
   only after a shuffle) costs `kBottomEps`.
4. **The hidden draws**: d - (m - j_O) cards of the pool outside the kept part, uniformly; the hidden hand is hu of
   (kept part in the pool) + (those draws), the surplus being the put-backs / face-down exits.
5. **LANDMISS** (separate flag): the d draws are put in a random order; a hidden land is OLD when it was in the kept hand
   or drawn before the latest miss; a hand holding an old land gets `kLandMissEps` = 0.1 (7.6's factor).
T = 256 trials (MTG_DUEL_NC_KEEPCOND_TRIALS); sample k of the K joint samples takes the trial at the k-th point of a
golden-ratio sequence over the weight CDF (seeded start), so the K samples are distinct posterior draws for any K. The
trial set does not depend on k: it is cached per thread on (seed, evidence, pool, exits, profile), so every joint sample
of a decision and every window candidate scored on one determinisation seed reuses it. The library is the rest of the
pool, shuffled with the sample's own seed; the known hand and a known top stay where they are, as before.

**Why condition in the sampler and not weight the K samples** (the brief's preference, with numbers). With weights on K = 4
uniform samples, a sampled mulligan hand gets 0.05 and is effectively dropped: against a policy that mulligans a uniform
7 with probability r, each decision rests on 4(1 - r) usable samples on average and on NONE with probability r^4 (the
unit-test deck, r = 0.41: 2.4 samples, 2.8% of decisions with no usable sample; a typical keep table, r ~ 0.15-0.25:
3.0-3.4 samples). The forecasts (one full engine game of the other side per sample, the dominant cost) are spent on worlds
that are then discarded. The sampler spends T cheap keep-table lookups instead and always delivers K posterior worlds;
its effective sample size per trial set is T (r' + (1 - r') e)^2 / (r' + (1 - r') e^2) with r' the keep rate and e = 0.05
(r' = 0.59: 161 of 256; r' = 0.85: 222 of 256). Cost: measured below (7.9.5).

#### 7.9.4 Flags (heurarm slots, per job; coding-conventions.md)
* `MTG_DUEL_NC_KEEPCOND` (DEFAULT OFF until its A/B), `MTG_DUEL_NC_LANDMISS` (DEFAULT OFF, separate arm),
  `MTG_DUEL_NC_REVEALFIX` (DEFAULT ON, a modelling fix; =0 restores the old tracking). All need nc; KEEPCOND / LANDMISS need
  nc_known. Installed per thread by InstallThreadSettings (`nckeep::Install`): the forecast's scratch thread carries the
  MODELLED side's job flags (PrepareForecastThread), so an asymmetric A/B must set the flag on both sides (the bookkeeping
  is written on the owner's thread, the model reads it on the modeller's).
* With KEEPCOND and LANDMISS off, DeterminiseSample is byte-identical (unit test); with REVEALFIX off the tracking is as it
  was.
* Diagnostic: `MTG_DUEL_NC_KEEPCOND_TRACE=1` prints a `[nckeep]` line per conditioned sample (turn, evidence, kept, the
  sampled hidden hand) and a census at exit (fallback reasons, mean ESS, mean keep rate).

#### 7.9.5 Status / measurements
* **Unit tests** (`test/unit/test_duel_nckeep.cpp`, 7 cases, all pass; the full suite 5880 other cases unchanged, so the
  flag-off and goldfish paths are untouched). Measured on the 40-card test deck (10 lands, keep = 2..5 lands):
  * kept 7, drew nothing: the modelled hand is one its policy mulligans in **522 / 1200 (43.5%)** uniform samples and
    **43 / 1200 (3.6%)** conditioned (the soft factor's floor: 0.05 x 0.435 / (0.565 + 0.05 x 0.435) = 3.7%).
  * consistency with public plays (2 lands since played from the kept hand): the 5 hidden cards hold the >= 2 lands a
    keep needs in **276 / 300 (92%)** conditioned vs **96 / 300 (32%)** uniform.
  * LANDMISS: a hand holding a land through a turn with no land played: **261 / 300 (87%)** off, **137 / 300 (46%)** on.
  * flag off, and no recorded keep: byte-identical to the uniform determinisation.
* **Cost:** 125 us per uncached conditioned determinisation (T = 256 trials, static keep path) vs 2.5 us uniform. Every
  duel determinisation site seeds each sample separately (`FovDetSeed(seed, d)`), so in practice each call is a cache
  miss; at the census's per-game decision counts this is seconds per game against games of tens of minutes.
* **Smoke duel (2026-12-27, Stompy vs EE, 5 turns, KC1):** conditioning fires at the duel's determinisation sites (88
  `[nckeep]` lines in ~20 min on one thread, e.g. Stompy after a mulligan to 5: `mulls=2 hu=5`). It also showed **m = 0 on
  every line**: the cast's stack entry, the permanent it makes and the land play rebuild the card from its definition and
  copied only `m_number` / `m_public_known`, so played cards fell out of M and read as put-backs (the keep factor still
  applied; the consistency-with-plays part did not). Fixed in 9ce8ff5bb: the mark rides along at all 51 rebuild sites
  that keep `m_number` (unit test "a card cast from the kept hand keeps its hand mark"). Trace volume: ~4 lines per
  thread-minute, about 15 MB over the whole A/B.
* **A/B:** bigq job `build/scratch/bigq/jobs/4x-nckeep_ab.job` (KC0 off / KC1 on, 200 duels each over the 20 ordered
  small-set pairings, census seeds +400000 / gi +4000; REVEALFIX on in both arms). Queued behind the other bigq jobs on
  2026-12-27; report `build/scratch/duel-nckeep/ab_report.py build/scratch/bigq/nckeep_ab`. Result: pending.
