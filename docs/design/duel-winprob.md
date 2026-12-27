# Duel objective: win probability, not win turn (wip/duel-winprob, 2026-12-26)

USER, 2026-12-26, verbatim: *"Yes, what we are optimizing for here is not the same as goldfishing. We should be
optimizing for win% not win turn."* Earlier rulings (12-22) and the option list: `duel-horizon-and-win-probability.md`
(this is its option 4, with a survival leaf as the first number source).

## 1. What changes (lever `MTG_DUEL_WINPROB`, heurarm `DUEL_WINPROB`, DEFAULT OFF until the USER adopts)

* **Per sample, a line's value is its estimated win probability.** A win the search finds (inside its depth or in the
  horizon rollout) = 1, earlier win first. A line with no win carries a *survival leaf key* published by the rollout
  (`TurnSolver.cpp` leafeval, `WinProbOn`): a death on the opponent's notional turn ranks by the turn it happens (later
  ranks higher); a line that reaches the game's turn cap without a win ranks above every death (then own life higher,
  their life lower). So per sample: win (earlier first) > survive > die later > die sooner. Inside one sample's
  `SolveWithLookahead` this key breaks every equal-win-turn tie AHEAD of `plan.value` (the old plateau tie-break was
  spells cast, board value, fetch cracks). Nested per-turn solves inside the rollouts read the same key, so the search
  window also prefers the surviving lines; the playout beyond the horizon stays the permitted greedy policy.
* **The no-win plateau is decided over every NC-K sample.** When no joint sample's full-line search finds a win, the
  engine used to fall back to `SolveWithLookahead` on sample 0 ALONE. Under the lever the fallback runs on every sample
  k (its forecast and blind view installed), each recording its committed pass's scored root plans
  (`nck::t_wp_sink`), and the root key with the best MEAN value over the samples is played (`nck::WpPick`; win turn
  breaks an equal mean only; sample 0's own answer keeps an exact tie; a key must be playable on sample 0 and measured
  on at least half the samples). Nothing is removed: every root plan stays scored, the idle pass included.
* **The no-win scale.** A sample with no win is worth at most `kWpNoWinScale` = 0.05 (a line that survives to the cap;
  a death scales linearly with how long it survives). Calibration: of the main-phase K decisions at which no sample saw
  a win, the side went on to win 3 of 102 (set6 probe_ctlint5 + the m2alap / dr duel A/Bs; 2 of 64 games). It stays
  below 1/K at K = 8, so one more sample won always outranks any survival difference.
* **Duel only.** The leaf key is published only on a duel side's own search (`GameState::duel_hex_search` with the
  lookahead's opponent hook armed), and the plateau fallback only at K > 1; goldfish and control play are byte-identical.

## 2. Why this leaf, not the fitted evaluator or a two-sided playout (first cut)

* The duel search already plays every no-win line out to the game's turn cap (the horizon rollout faces the forecast,
  then the opponent's board), so "undecided at the horizon" is rare: almost every no-win line either dies or stalls to
  the cap inside the rollout. The cheapest sound number is therefore the rollout's own outcome, graded by survival.
* The census logistic probe (AUC 0.75) has unstable signs (own life carries a negative linear weight; the opponent's
  clock on us a positive one) and is weak in rounds 1-4 (AUC 0.64-0.69), where most plateau decisions are; ranking moves
  with it would inject its confounds into the search.
* A two-sided playout leaf costs ~0.25-1 CPU-s per leaf at 25-100 playouts (horizon cost probe) -- root-level only. It
  is the natural next number source if the survival key proves too coarse.

## 3. Forecast gap (deliverable 1)

Lane replays of set6 games on the set6 binary (`build/scratch/duel-winprob/fc1`, digests match set6, e.g.
`CEN__Cyclone__Stompy__00` a_digest a168763ed2f90178) with `MTG_DUEL_FC_TRACE` / `MTG_NCK_TRACE`; per-sample forecast
reads with `logs/duel/winprob/fcread.py`.

* **The reviews' "the forecast predicts 1-5 damage a turn" is a misread.** `[duel-dev] atk=N` is the number of
  attackers the forecast sent, not damage. Read per sample, the forecast is not a wholesale under-statement: at the
  losing side's LAST decision, sample 0's forecast already killed it within 3 turns in 38 of 40 set6 losses.
* **Most set6 losses are an all-lose plateau, not a forecast that missed the kill.** `Cyclone__Stompy__00` round 3: all 8
  samples have Cyclone dead at forecast turn 1 (correct). `Cyclone__Stompy__01` rounds 3-4: almost every sample and
  candidate kills Cyclone within 1-2 forecast turns (round 4: s2 at turn 0; s1, s7 at turn 1; s0, s6 at turn 1 for most
  candidates). Consistent with the horizon branch's interim: 18 of 22 sampled losses were lost in every arm, a
  clairvoyant depth-8 forecast included. Losses are mostly deal-decided, so the objective change can only move the
  margin (expect small A/B effects).
* **Kill-timing spread across samples, not a missing kill.** `Stompy__EE__00` round 4 (EE at 14): samples 2, 4, 6 kill at
  forecast turn 1 (the real timing), 0, 1, 5, 7 at turn 2, and sample 3 never kills. EE still played the Opalescence line
  ("win T8") that won 5 of 8 worlds, because the worlds where Stompy is a turn slower are worlds where it wins. That pick
  already maximises samples won, i.e. it IS the win% pick on these 8 worlds; the 3 losing worlds happen to include the
  real one. Sample 3's no-kill may be a known card (Craterhoof) not pinned in that sample: the new
  `[fc-trace] y_hand=[... *]` line marks known cards to check this (nckeep agent's scope; reported there, not fixed here).
* **Hidden tutor chains.** `Cyclone__Stompy__01` round 4: sample 0 killed at forecast turn 2, the real kill came at turn
  1 via Natural Order -> Ghalta -> two Craterhoofs (Natural Order hidden in hand, Ghalta in library). No sample can see
  that without the hidden card; it is a clairvoyant gap, not a defect.
* **Trample is baked into the projections** (`DuelChannel.cpp` ~679); forecast attacks are not under-counted for it.

So the gap the reviews saw is mostly (a) a misread trace field and (b) plateaus where every line loses; where it is
real, it is the spread of kill timing over the samples. The NC-K mixed path already ranks by samples won (a win%
estimate), so the objective change does not move those picks; what it changes is the plateau, where the old engine
decided on sample 0 alone by `plan.value` (spells cast, board value) and now decides on the mean survival-graded value
over all K samples. Sharper kill timing needs better samples (nckeep) or more samples, not a different objective.

## 4. Other levers in this branch

* Manifest `a_develop_turns` / `b_develop_turns` (-1 = `develop_turns`): one side's own forecast length, for the
  symmetric-depth arm (USER 12-22: *"5-6 turns ahead for ourselves is pretty reasonable, but forecasting the opponent 3
  turns is almost certainly an issue."*).
* `MTG_DUEL_FC_TRACE` also prints the forecast's determinised hand (`*` = a card the other side knows) and each forecast
  turn's board, hand and damage dealt.

## 5. Measurements

* Unit: full suite 5884/5884 test cases pass (burst wp1, build=0 test=0), incl. `test_duel_winprob` (15 assertions).
* Plateau calibration: 3/102 main-phase K decisions with no sample win went on to win (2/64 games) -> scale 0.05.
* Set6 replay (lane): `build/scratch/duel-winprob/rp1` (6 jobs, BASE/WP x Stompy__EE__00, Cyclone__Stompy__00,
  MBurn__Merfolk__01), marker `rp1/DONE`, binary wp1 (8169f29eb):
  * Stompy__EE__00 (WP on EE): byte-identical to BASE (no plateau decision fired); units +2.5% (b_cpu +1.6%), the
    in-window survival key re-ordering rollout work without changing a pick.
  * Cyclone__Stompy__00 (WP on Cyclone): byte-identical. One plateau decision (T3): all 11 root candidates 0.0036 on all
    8 samples (every line dies the same turn in every world) -> sample 0's own pick kept; +2,160 units.
  * **MBurn__Merfolk__01 (WP on Burn): changed, and the coordinator's T1 land skip is FIXED.** BASE holds the Mountain on
    T1 (plays Mountain + Swiftspear on T2); WP plays Mountain + Swiftspear on T1 and attacks T1 and T2. The change comes
    from the survival key inside the per-sample searches (T1 main 1 is not a plateau decision: samples proposed wins),
    not from the plateau aggregate. Game still lost (round 5, Merfolk at 14 vs 15). Units -16% (2.82M vs 3.37M).
  * **Defect found, fixed in wp2:** MBurn T2 plateau: suspend Rift Bolt won 4 of 6 measured samples (wins T5-T9) vs the
    pass's 4 of 8, but was UNMEASURED on sample 0 -- the win-turn branch-and-bound cut its rollout behind the pass's T12
    win -- so the "measured on sample 0" rule dropped it and the pass was kept. Under a win% objective a later win is
    worth the same, so the K fallback's root pass (wp_on) now runs every candidate uncut (`TurnSolver.cpp`
    cand_cutoff). WP-off play is untouched (wp_on is false outside the lever's K fallback).
* rp2 (wp2 = f29bb5df1, MBurn__Merfolk__01 WP): T2's plateau decision now measures suspend Rift Bolt on every sample
  (4 wins, equal to the pass's 4; survival 0.017 vs 0.013 on sample 2) and plays it (pick changed from sample 0's pass;
  +280,632 units for samples 1-7 at that decision). T4 main 1: pass (0.0110) over land + Swiftspear (0.0106), Swiftspear
  then cast in main 2. Game: still lost, but a round later (round 6, Merfolk at 9; wp1 round 5 at 14; BASE round 5 at
  15). Units 3.07M (BASE 3.37M, wp1 2.82M). Side note: the per-side game trace JSON does not log the suspend as an
  action (Rift Bolt just leaves the hand) -- a trace-logging gap, not a play defect.
* Paired A/B (bigq `jobs/201-winprob_ab.job`, binary wp2 = f29bb5df1, copy in `logs/duel/winprob/`; 600 jobs, BASE / WP / WPF x 200),
  markers `jobs/201-winprob_ab.DONE` / `.runlog`; report
  `python3 build/scratch/duel-winprob/ab/report.py build/scratch/bigq/winprob_ab`. (pending)
* MBurn__Merfolk__01 T1 land skip: NOT a plateau decision (proposed=2: pass wins 7/8 samples vs 4-5/8 for the land
  lines -- per-sample restricted-search noise), so this lever leaves it unchanged by construction. Remedies (the
  fidelity fix `MTG_NCK_COMMON_FIDELITY`, bigq 26-dr_fid, or a provider land-drop prune) are USER-facing; none added.

## 6. Land-choice agent's no-win cases (coordinator, 2026-12-27; duel-landchoice.md item 3 / "Remaining")

* **MBurn-Cyclone game 1, round 2 (Cyclone plays no land with Scalding Tarn in hand, landchoice fix build).** Replayed on
  a merged build (landchoice tip 23f1094d0 + this branch's code; scratch branch `wip/duel-winprob-lc`,
  `build/scratch/duel-winprob/lc1`): WP off and WP on (Cyclone) are byte-identical, so **wp2 does not change it**. It is
  a plateau decision (`[nc-k] proposed=0`), and WP scored it on all 8 samples: every Tarn line (crack to Steam Vents,
  Xander's Lounge, Mountain or Island, with or without suspending Cyclone) is worth 0.003 on samples 0, 4 and 6 where the
  pass is worth 0.007 -- at 13 life against Burn, the fetch's life (1 for a basic, 3 for a shock) gets Cyclone killed a
  turn SOONER in 3 of 8 worlds; equal elsewhere. So the empty line is not the "no-win rule throwing development away":
  the survival grade prices the fetch's life and the pass survives longer. What is missing is the option that keeps both:
  **play the fetch and hold the crack** (every Tarn candidate cracks it at once). An uncracked fetch costs no life now
  and leaves the crack for when the mana or the thinning is needed; it weakly dominates the pass except for landfall
  timing. Fix: offer "land = fetch, crack deferred" as a searched land-drop variant (the crack then decided at the next
  window that needs the mana, which the landchoice agent's item 5 work on instant-speed cracks would supply).
* **Cyclone-MBurn game 4, seq 42 (Myriad Landscape top option in all 8 worlds, empty line committed).** From the
  reported `[nc-k] agree0=2 pick=0 changed=0` with 2 worlds finding a T5 win: this is the MIXED path, not the plateau
  (a plateau decision has every sample `<none>`, so agree0 = 8, proposed = 0). Sample 0's own answer is a win line shared
  with one other sample, and with a single proposal equal to sample 0's answer the engine plays that line WITHOUT scoring
  anything else (`AIEngine.cpp` NC-K block: scoring runs only when `n_prop > 1 || lone`). The 6 no-win worlds propose
  nothing (a no-win line is `<none>`), so their preference (Myriad now, v = 1) never becomes a candidate; blind mode keeps
  only this phase of the win line, whose main 1 is empty. **wp2 does not touch this path** (it changes only proposed = 0
  decisions, plus the survival key inside each sample's search). What would fix it: extend the win% aggregate to the
  mixed path -- when the proposals do not cover every sample, add sample 0's plateau candidates (the K fallback's root
  plans) to the candidate set and score all of them on every sample with `nck::WpValue` (win = 1, no win = survival
  grade). The Myriad line would then be kept if it wins the same 2 worlds and survives at least as long in the other 6.
  Cost: one extra K scoring round on such decisions (the existing n_prop > 1 rounds cost 0.2-2M units each in set6).
  Not built yet: it changes every mixed decision with agree0 < K, so it needs its own A/B after 201-winprob_ab.
* **Shock-land / fetch life.** The survival key prices life only through the rollout's death turn (and own life at the
  turn cap); among lines dying the same turn the provider's own-life tie-break (higher life first) decides. The Tarn case
  above shows it binding: 1-3 life moved the death turn in 3 of 8 worlds.
