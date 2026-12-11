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

**`MTG_BLIND_K` (default 1, inert):** at the main turn search (TakeTurn's `FullSearchLineHybrid`, both mains), K > 1
searches K independently sampled libraries, each with a fresh decision budget, and plays the root plan most samples
chose (ties: the lower mean win turn among its samples, then the lower sample; sample 0 is the K=1 sample). A plurality
vote over searched answers, not a cross-evaluation of every plan on every sample (that would cost K x K searches). The
other sites (fallback / breakpoint re-solves, reveal choosers) stay at one sample. `[nc-k]` on stderr reports per
decision how many samples agreed with sample 0. Numbers in section 6.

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
  held uncracked fetch also counts as no land, so this is an upper bound). OPEN: root-cause why the NC root spent fewer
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
