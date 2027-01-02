# Duel idea: Unpredictable Cyclone cost and quality (idea agent "cyclone", 2027-01-02)

Branch `wip/idea-cyclone` (from `wip/ctl-int13ke` 9e201dfc89). Inference only: no build, no games. The
numbers come from set-11 traces (`build/scratch/duel/set11/batch.err` and `trace/`) plus sets 9 and 10.
The s12fix records (`logs/duel/s12fix-budget.md`, `s12fix-fitr.md`, `s12fix-calzero.md`, `s12fix-cyc.md`)
supply the per-pass numbers. Scripts and raw outputs are in `logs/duel/ideas/cyclone/`:
`movecost.py` (writes `movecost-set11.txt`), `conserve_rate.py` (writes `conserve-rate.txt`),
`remand_scan.py` (writes `remand-scan.txt`), `worst_own.py` (writes `worst-own-set11.txt`) and
`mk_census_repro.py` (the section-6 repro manifests).

What is code and what is design:

* **Code (default OFF):** the cycler-conservation tie-break, `MTG_NCK_CYCLER_CONSERVE` (section 3). It
  lives in `src/ai/duel/CyclerConserve.h`, the `kCyclerConserve` bit in `src/ai/duel/HoldHints.h`, and
  two hooks in `src/ai/AIEngine.cpp`. Unit tests are in `test/unit/test_idea_cyclone.cpp`. A lane
  syntax check was run; unit tests were NOT built or run, because the brief allows no builds.
* **Code (default OFF, log only):** the Cyclone root-option census, `MTG_DUEL_CYC_OPT_CENSUS` (section 6).
  It lives in `src/ai/duel/CycOptCensus.h`, with one hook in `src/ai/TurnSolver.cpp` (`FSLineWinBody`).
  Unit tests are in `test/unit/test_idea_cyclone.cpp`.
* **Design only:** everything in section 2, and the self-Remand analysis in section 4.

## 1. Per-move cost breakdown (set 11)

The target (USER 12-31) is a median of ~5 s per move (10 s acceptable) and a max of 60 s.
Figures below are CPU seconds per half-turn, taken from the `[duel-turn] cpu=` lines. "dev" is
the share spent forecasting the opponent (`[duel-dev]`).

Set 11 as a whole: 2,923 half-turns, 461.7 CPU-h. By pairing:

| pairing | CPU-h | share |
|---|---:|---:|
| Cyclone-EE | 223.4 | 48.4% |
| EE-Stompy | 63.8 | 13.8% |
| EE-Merfolk | 59.8 | 12.9% |
| Cyclone-Stompy | 55.2 | 11.9% |
| Merfolk-Stompy | 23.4 | 5.1% |
| EE-MBurn | 17.0 | 3.7% |
| MBurn-Merfolk | 10.8 | 2.3% |
| Cyclone-MBurn | 6.7 | 1.5% |
| Cyclone-Merfolk | 2.3 | 0.5% |
| MBurn-Stompy | 0.8 | 0.2% |

Cyclone pairings total 287.6 CPU-h, **62% of set 11**.

Half-turn CPU, by side (the side that moves is listed first):

| side vs opponent | median s | p90 s | max s | half-turns > 60 s |
|---|---:|---:|---:|---:|
| Cyclone vs EE | 431 | 1,381 | 4,891 | 235 / 295 |
| Cyclone vs Stompy | 243 | 874 | 4,044 | 243 / 289 |
| EE vs Cyclone | 1,160 | 4,569 | 22,231 | 230 / 284 |
| Stompy vs Cyclone | 119 | 617 | 1,476 | |
| Cyclone vs MBurn | 248 | 490 | 831 | 36 / 38 |
| Cyclone vs Merfolk | 321 | 491 | 665 | 12 / 15 |

The split is what matters:

* **Forecasting Cyclone is the largest single cost, ~186 CPU-h (~40% of the whole batch).**
  * EE forecasting Cyclone alone: 165.2 h (35.8% of set 11), with a dev median of 1,055 s per half-turn.
  * EE's *main* forecasts of Cyclone come to only 5.0 h (median 63.6 s, against 0.3-1.5 s when EE
    forecasts Stompy or Merfolk). So **~160 h (97%) is the counterfactual (CF) forecasts.**
  * Stompy forecasting Cyclone: 17.5 h dev (7.7 h main). MBurn: main median 161 s. Merfolk: main median 122 s.
* **Cyclone's own search (cpu minus dev):** median 162 s vs EE (17.7 h in total), 211 s vs Stompy (31.6 h).
  * Per vote: median 124 s vs EE and 195 s vs Stompy; p90 318 / 705 s; max 731 / 2,273 s.
* **Worst single half-turns.** All are EE forecasting Cyclone, and almost all of each is CF:
  * AB__cIW__Cyclone__EE__00 r4: EE 22,231 s (CF 21,877 s).
  * S10r__EE__Cyclone__01 r3: EE 21,989 s.
  * S10r__Cyclone__EE__00 r2 and r3: ~14,200 s each.
* **Why Cyclone's own votes are expensive.**
  * Of 1,281 Cyclone votes, only 22% had all worlds agree (39-49% for the other decks).
  * One vote reached 388 candidates. Root menus reach 1,029-1,138 options per world
    (S11__Cyclone__EE__01 seq 89).
  * The visible top-8 lines repeat with hidden pin variants: free-cast pin x Curator scry pin x pay
    split, per cycler name.
* **Why a Cyclone forecast is expensive (s12fix-budget).**
  * Units split probe P 30%, calibration C 28%, FIT rollout pass F 42%. Of the overrun, 38% is C and 62% is F.
  * Forecast cost against budget: Cyclone 1.02x (max 9.0x), Stompy 0.25x, Merfolk 0.21x, EE 0.16x.
  * Rollouts cost 600-2,000 units per leaf. They play to max_turns with no win, and
    `LookaheadOpponentCombat` runs on every notional turn.
  * s12fix-fitr: round-2 calibration is 35.9% of units, and 7 of 15 calibrations start with 0 budget
    (84% of calibration units). s12fix-calzero: 10.1% (r1) / 7.8% (r2) of the work is removable waste.

**Conclusion.** No Cyclone-involved side meets the target: the best median is 119 s, against 5-10 s.
The biggest lever is the cost of *forecasting* Cyclone, especially EE's CF forecasts. Cyclone's own
vote breadth comes second. Shortening forecasts or cutting counterfactuals is ruled out (USER: *"I don't
think cutting the forecast games or turns is a particularly good idea because it misses too much."*;
*"I would rather not cut the counterfactuals in any significant manner."*). So every idea below is reuse,
a sound fold, or a re-price.

## 2. Ideas, ranked by value for the current 5 decks

### I1. Adopt the built lossless FIT trio: `MTG_FIT_CAL_REUSE`, `MTG_DUEL_FC_R_CARRY`, `MTG_FIT_CAL_ZERO` (rank 1)

* **Mechanism.** The three are already built and default OFF pending verification:
  * `MTG_FIT_CAL_REUSE` (TurnSolver.cpp `FitCalReuseOn`, ~146280) reuses a calibration across the
    rounds of one forecast.
  * `MTG_DUEL_FC_R_CARRY` (DuelLandForecast.cpp:146) carries the measured rollout R from the main
    forecast into its CFs.
  * `MTG_FIT_CAL_ZERO` (~146344) defers a calibration that starts with 0 budget instead of running it
    budget-exempt.

  Each has a `_VERIFY` mode that recomputes the result and asserts identity.
* **Expected effect.**
  * Calibration is 28% of Cyclone forecast units, 38% of the overrun, and 35.9% in round 2.
  * calzero measured 7.8-10.1% as removable waste.
  * CF forecasts of Cyclone are ~160 CPU-h of set 11. Removing even 25-35% of their calibration work is
    about **10-15% of all set-11 CPU**.
  * The saving is concentrated in the EE-vs-Cyclone worst cases (the 14,000-22,000 s half-turns).
* **Soundness class.** Lossless reuse, if the VERIFY modes hold (USER: *"If these give us the same
  decisions with less time then sure."*, *"We can enable any reuse that is truly lossless and not
  redoing playouts we have already done is one of those."*).
* **Files.** `src/ai/TurnSolver.cpp` (`CalibrateSingleR`, `CalibrateSingleRRolloutHalf`, the FIT entry
  ~146902 and the late-calibration path ~147326); `src/duel/DuelLandForecast.cpp`.
* **Validation.** Run the `_VERIFY` mode of each flag on the set-11 Cyclone-EE worst repros
  (AB__cIW__Cyclone__EE__00 to r4; S10r__Cyclone__EE__00 to r3). There must be zero identity failures
  and byte-identical decisions. Then run the same games with the flags ON against OFF and compare the
  digest and the units per forecast.
* **Risk.** Low. FIT_CAL_ZERO changes *when* work is charged, so it is lossless only if the deferred
  calibration is always run before its result is read. Its VERIFY mode must cover the path where
  nothing fits and the pass drops to `dpass=1`.

### I2. Full CTR resume for counterfactual forecasts (`MTG_DUEL_CTR_RESUME`) (rank 2)

* **Mechanism.**
  * A CF forecast of Cyclone re-solves the opponent's turn from the same root as the main forecast,
    with a single change (our candidate line).
  * `MTG_DUEL_CTR_RESUME` (DuelRunner.cpp:4454) resumes from the main forecast's search state.
    `MTG_DUEL_FC_CARRY_LEARNED` is already ON but does nothing until CTR_RESUME is on.
  * What is missing for full identity: snapshot the id hints and the condemnation accumulator at the
    resume point, so a resumed CF sees exactly what a fresh one would.
* **Expected effect.** CF is 97% of EE-forecasting-Cyclone (~160 h, ~35% of set 11). Cyclone's
  forecast probe and calibration (P + C, ~58% of units) repeat per CF. If resume shares P and C across
  the K CFs of one vote, the upper bound is ~50% of CF work: **roughly 15-20% of all set-11 CPU**.
* **Soundness class.** Lossless reuse, once the identity snapshot is complete. It costs memory: one
  snapshot per vote is held through the CF loop.
* **Files.** `src/duel/DuelRunner.cpp` (CTR resume), `src/duel/DuelLandForecast.cpp` (learned-state carry).
* **Validation.** Add a `_VERIFY` mode that runs fresh and resumed CFs side by side and compares the
  forecast result byte for byte, on the same worst repros as I1. Check peak RSS under `MTG_RSS_CAP_GB`.
* **Risk.** Medium. Identity rests on capturing every piece of mutable search state. A missed one
  (a TT entry, a learned bound) is a silent divergence, so the VERIFY mode is mandatory before adoption.

### I3. Defer the free-cast pin and Curator scry pin to a post-reveal breakpoint (rank 3, census first)

* **Mechanism.**
  * Today each cycle seed is enumerated at the root as `fcs x js x pay_splits` per cycler name
    (TurnSolver.cpp ~62660-62760):
    * `ponder_keep` is the free-cast pin (`kCycFc*`).
    * `devour_count` is the Curator scry pin j.
    * `seed_pay_split` is the pay split.
  * The free-cast choice (decline / take / take+Remand / Remand chain) and the scry choice are
    decisions made *after* the reveal, but they are fixed before the card is seen.
  * Move them to a breakpoint re-solve at the reveal, like the existing site 4 cycle re-solve
    (`cycle_chain_step`, ~91894). The root would then branch once per cycler, and the choice would be
    searched with the revealed card known.
  * The executor does not change: the record already carries the realised choice
    (`rec.ponder_keep = fc_real`).
* **Expected effect.** It removes the multiplicative pin fan-out from Cyclone's root menus (1,029-1,138
  options per world at the worst). It also sharpens the vote, since only 22% of Cyclone votes have all
  worlds agree, and hidden pin variants split the same visible line across candidates. I estimate
  3-6x fewer root options on cycle-heavy turns. The section-6 census measures this.
* **Soundness class.** A sound fold at the root, and a quality gain: the choice becomes information-set
  correct. It is NOT byte-identical, because the pin choice becomes a searched decision at the reveal
  instead of a root pin. Validate it as a play change.
* **Files.** `src/ai/TurnSolver.cpp`: the pin enumeration (~62660-62760), `cyclone_replaced_draw`
  (~91655), and the site-4 re-solve (~91894). `nck::RootKey` (`src/ai/NcK.h`) already leaves out the
  free-cast pin, but under the key axes it keeps the scry j (`dev`) and the pay split (`ps`) as tokens.
* **Validation.**
  1. The section-6 census (`MTG_DUEL_CYC_OPT_CENSUS`) on the section-6 repros: `seed`, `visible`, the
     fc and j columns.
  2. A d8 b0 check that every slower game recovers.
  3. A held-out A/B on the Cyclone pairings.
* **Risk.** Medium. Site-4 re-solves add per-node cost, and the breakpoint mask interacts with the DIG
  BYPASS (~34157, ~87210).

### I4. Drop dead free-cast pins when the replacer is only held (rank 4, census first)

* **Mechanism.** When Cyclone is in hand but not cast in the plan, the walk does not replace the draw,
  so every `ponder_keep` value gives the same result. The post-apply dedup already merges the
  identical states, so search *quality* is unaffected. The cost is the applies themselves.
  Emit only `kCycFcDefault` when no replacer is live.
* **Effect.** A small saving in applies, concentrated on turns before Cyclone is cast. The census's
  `full - folded`, `fc_dead` and `j_dead` columns measure it.
* **Soundness class.** Lossless (an identity fold). It could default ON once a unit test proves identity.
* **Files.** TurnSolver.cpp pin enumeration (~62700).
* **Validation.** A digest identity test on smoke-equivalent duel repros, plus a unit test that the
  emitted pins are a subset and the resulting states are equal.
* **Risk.** Low, provided "live" means the same thing it means in `cyclone_replaced_draw`.

### I5. Rollout R: a combat-hook fast path past the forecast horizon (rank 5, design only)

* **Mechanism.** A rollout costs 600-2,000 units per leaf, because it plays to max_turns with no win
  and calls `LookaheadOpponentCombat` (DuelChannel.cpp, also DuelHold.cpp and DuelRunner.cpp) on every
  notional turn. Past the forecast horizon the hook could reuse the previous turn's block plan while
  the board is unchanged. A stronger version is a no-win certificate (stop once no win is reachable
  before max_turns), but proving one is hard.
* **Effect.** F (the FIT rollout pass) is 42% of Cyclone forecast units. This idea could cut
  perhaps 20-40% of F.
* **Soundness class.** The "unchanged board" reuse is lossless. A certificate is lossless only if it
  is proven, and otherwise it is a lossy prune that needs USER OK.
* **Risk.** High design cost. The "unchanged" key must cover everything the hook reads.

**Rejected:** shortening Cyclone forecasts (fewer forecast games or turns) or reducing the number of
counterfactuals. Both are ruled out by the USER rulings quoted in section 1.

## 3. Code: cycler conservation tie-break, option (b) (`MTG_NCK_CYCLER_CONSERVE`, default OFF)

* **USER basis.**
  * Goldfish (10-28): *"I like to keep Street Wraith for Cyclone when that is an option"*; *"No we do need
    a Cyclone"*.
  * Idle: *"There are genuine times where you want to keep cards in hand so ideally we'll fit some of
    those into our hints to the engine"*.
  * Item 12: *"One of the cases where you don't want to hold back is when you think you can win now. Wraith
    should be cycled on our turn if we have a decent chance of hitting Emrakul with Cyclone so the
    opponent doesn't get to go again."*
* **Mechanism.** The flag is read once by `cycconserve::On()` and is default OFF.
  1. **Which cycles qualify.**
     * A cycle in the voted plan is *conservable* when all of the following hold:
       * it is a `DigDraw` cycle seed, not a sacrifice dig;
       * the cycled card is fuel: it has a cycling cost, is nonland, is not a replacer (not Cyclone
         itself), and is not a landcycler;
       * no replacer is live, meaning no Cyclone on our battlefield and none cast earlier in the same plan.
     * It is never conservable when the deck has no draw-replacement flag or the library top is known.
     * Function: `ConservableCycles`.
  2. **The hold twin.** This is the same plan with those cycles removed: every subset of up to 3,
     post-reveal CTT cleared, and the dig choice zeroed. Function: `HoldKeys`.
  3. **The tie-break.** `ConserveRival` runs after `nck::Pick` has chosen the leader. It picks a hold-twin
     candidate only when both of these hold:
     * it wins **exactly as many sampled worlds** as the leader, with no absent cells;
     * the futures do **not** show a consistent direction for cycling (`!nck::IdleConsistent(lead,
       twin)`). That is the USER's "consistent direction from futures" exception, reused from the idle
       yield.

     If several twins qualify, the best by `nck::Better` wins.
  4. **No prune.** The twin is exempt from the sound bound cut (`HoldTwinMask` plus the `cyc_twin`
     exemption in the `decide` lambda) only so that it is evaluated. No candidate is removed, and a
     cycle that wins even one more world still wins.
  5. **Hold hint.** `kCyclerConserve` (bit 6, name `cycler-conserve`) is added to the hold hints, so
     `IdleRival` also counts the twin as a legitimate hold.
* **The win-now case (item 12) is preserved.** If cycling hits Emrakul in more worlds, the cycle wins
  more samples, is not tied, and is kept.
* **Code locations.**
  * `src/ai/duel/CyclerConserve.h` (new, inline header).
  * `src/ai/duel/HoldHints.h`: `For()` is split into `ForBase()` plus the conserve bit.
  * `src/ai/AIEngine.cpp`: the bound exemption before `decide` (~6670), and the conserve yield before
    `yl_pass` (~7885), traced as `[nc-k]   cycler conserve: cand X -> hold twin cand Y` under
    `MTG_NCK_TRACE`.
* **Unit tests** (`test/unit/test_idea_cyclone.cpp`):
  * the flag is default OFF;
  * the qualifying rules: Wraith and Curator qualify; Cyclone's own cycling, a Cyclone on the
    battlefield, a cast-before-cycle order, the deck flag off, a known top and a sacrifice dig do not;
  * the hold keys;
  * `ConserveRival`, using the real S11__Cyclone__EE__01 seq 9 values, plus the non-twin / fewer-wins /
    consistent / absent / keep-excluded / all-no-win cases;
  * `HoldTwinMask`.
* **Expected firing.** An offline replay of the trace's vote cells (`conserve_rate.py`), on
  control-arm and non-AB games only:

  | set | no-Cyclone cycles | would yield to hold | consistent, keeps cycle | no twin / not tied / other |
  |---|---:|---:|---:|---:|
  | 11 | 22 | 7 | 1 | 14 |
  | 10 | 10 | 1 | 0 | 9 |
  | 9 | 28 | 8 | 1 | 19 |

  * Set-11 yields:
    * S11__Cyclone__EE__01 r1 seq 9 -> `<pass>`;
    * S11__EE__Cyclone__01 r3 seq 39 -> Island only;
    * AB__ctl__Cyclone__EE__00 r2 seq 24 and r3 seq 43 -> `<pass>`;
    * AB__ctl__Stompy__Cyclone__01 r4 seq 50 -> Island, and r6 seq 82 -> Myriad;
    * S11__Cyclone__Merfolk__01 r2 seq 17 -> `<pass>`.
  * Some "no twin" cases are an artifact of the offline string matching, which drops plan axes such as
    `#rad0`. In the engine the twin may exist, so the real rate is probably a little higher.
  * The engine exempts twins from the bound, so a twin that the trace shows as bound-cut (absent) can
    become a candidate there.
* **Soundness class.** A tie-break among candidates equal on (1) samples won. It changes which of
  several equal-win-% lines is played, so it is a **play change that needs USER adoption** (a user-owned
  heuristic, default OFF). It is not lossy in the completeness sense, because nothing is unfindable.
  It does reorder ties below key (1), overriding (2) through (3c'), when the futures are not consistent.
* **Validation plan.**
  1. Single-game repros with `MTG_NCK_TRACE=1 MTG_NCK_CYCLER_CONSERVE=1`:
     * S11__Cyclone__EE__01 to r1: expect `cycler conserve` and a hold at seq 9;
     * S11__EE__Cyclone__01 to r3: expect `{Island}` at seq 39.
  2. Flag OFF must be byte-identical to the base (`On()` gates every hook; check smoke-equivalent duel
     digests).
  3. A d8 b0 / DPE check on the games that change.
  4. A held-out A/B on the four Cyclone pairings, scored on win % (USER: *"We should be optimizing for
     win% not win turn."*).
* **Risks.**
  * A held Wraith may later be discarded or stranded. The A/B decides that.
  * "Exactly tied" over K=8 worlds is a coarse equality, and it is where the trade-off lives. Requiring
    no consistent direction is what limits it.
  * The AIEngine hook reads `cline[agg_idx[best]].phases.front().plan`. If `cline` does not line up
    with `cand` at some call site, the twin lookup misses, and the failure is safe (no yield).

## 4. Self-Remand on a surplus free-cast Cyclone: 12-22 vs 12-28

**The conflict.**

* **12-22 (Q10), the USER's words:** *"Remand doesn't make sense to include in the order. We need to cast
  it whenever we can and generally the land drop goes before it. I'm almost tempted to just prune the
  Curator of Mysteries and Street Wraith casts entirely."* The phrase "its target (our own spell to
  rebuy / the opponent's spell) stays searched" in `duel-open-questions-2026-12-22.md` is the
  **agent's gloss, not a USER ruling**.
* **12-28:** *"I don't think we need to target outselves in any of those decks, so we probably should
  prune them."* That ruling was about Liliana of the Veil -2/-6, Liliana Vess +1 and Consuming Vapors
  in the new control decks, not Cyclone.
* **Prune rule (12-22):** *"Prunes can definitely remove lines if the data shows them to be safe and I
  agree with the ruling."*
* **Pattern (12-31):** *"Essentially, we want the search to be better first and then to prune even the
  possibility that this could happen."*

**How often the line occurs** (`remand_scan.py`):

| set | Cyclone games | self-Remands (distinct deal/seq) | on a surplus free-cast Cyclone |
|---|---:|---:|---:|
| 11 | 83 | 4 (7 trace hits) | 1 |
| 10 | 39 | 0 | 0 |
| 9 | 34 | 0 | 0 |

The four set-11 cases:

1. S11__Cyclone__EE__00 r6 seq 93: Remand on a surplus free-cast Cyclone. Cyclone won r7. This is the
   only case the built narrow prune targets.
2. AB__cPB__Cyclone__EE__00 r6 seq 109: Remand rebuying a free-cast Curator. EE won r8.
3. AB__ctl__Cyclone__Stompy__01 seq 118: Remand rebuying Ponder at r8. Cyclone won.
4. AB__cIW__Stompy__Cyclone__01 seq 109: Remand rebuying Brainstorm at r8. Cyclone lost.

**What it costs.**

* **Quality:** 1 occurrence in 156 Cyclone games across three sets, and that game was won. No loss
  is attributable to it.
* **Search:** a take+Remand pin is only emitted when `AdmitRemandOnFreeCast` admits some library hit
  (TurnSolver.cpp ~62722). The surplus prune therefore removes only the Cyclone-hit variant; it rarely
  removes the pin entirely. The search saving is small.
* **The real defect** is Gap A (FIX-QUEUE #21): a held Remand is valued too low, so spending it on
  ourselves can look free. That affects more than this line.

**Options for the USER.**

* (a) Status quo: the line stays searched.
* (b) Enable `MTG_DUEL_CYC_SURPLUS_REMAND_PRUNE` (CycloneDuel.cpp:223, built, default OFF, lossy).
* (c) **Recommended:** fix Gap A first, valuing a held Remand (`MTG_DUEL_CYC_REMAND_RANK`, the
  counter-hold levers), then enable (b) as a guard. This follows the 12-31 pattern.
  * A Cyclone rebuy with a second Cyclone already out (USER item 6: *"I wonder if it is generically
    correct if we say need an extra cyclone to mitigate removal and already have cyclone out?"*) is a
    case where the prune could be wrong. That is another reason to fix the valuation first.

## 5. USER questions

**Q1. Adopt cycler conservation (`MTG_NCK_CYCLER_CONSERVE`)?**

* **What it does:** when cycling Street Wraith or a Curator with no Cyclone able to follow wins exactly
  as many sampled worlds as holding, and the futures do not consistently favour cycling, play the hold.
* **Firing estimate:** ~7 of 22 qualifying votes in set 11, 1/10 in set 10, 8/28 in set 9.
* **Untested:** unit tests are written but not yet built; no games have been run.
* **Default:** OFF until the section-3 validation (two repros, d8 b0, held-out A/B on win %) is in.
  Then adopt if the A/B is net >= 0 on every Cyclone pairing.

**Q2. Self-Remand on a surplus free-cast Cyclone: (a), (b) or (c)?**

* **Data:** 1 occurrence in set 11 (a game that was won), 0 in sets 9 and 10. The other self-Remands are
  Curator, Ponder or Brainstorm rebuys, which the prune does not touch.
* **Recommended default:** (c), fix the held-Remand valuation first, then enable the narrow prune as a
  guard. Until you rule, the status quo (a) stands.

## 6. Root-option census: `MTG_DUEL_CYC_OPT_CENSUS` (default OFF, log only)

Built for the coordinator (it is measurement, not a USER question). It shows how much of Cyclone's root
menu is the cycle seeds' pin fan-out, and how much of that fan-out can never change the line. Its data
decides I3 and I4.

**Where it fires.** One hook, in `FSLineWinBody` (`src/ai/TurnSolver.cpp`), right after the root
`EnumeratePlansWithLand`. It fires only when all of these hold:

* the node is the outermost pass root (`bp_root`);
* it is outside a rollout (`g_rollout_nest == 0`);
* the side to move has a deck that replaces cycle draws (`deck_has_cycle_draw_replacement`).

FIT's passes go through `FSLineWinComplete`, which calls `FSLineWin`, so the FIT probe, calibration and
rollout passes are all covered. It prints one line per pass root:

```
[cyc-census] job=<job> side=<A|B> ctx=<vote|fcast|solve> T<turn> p<player> d<pass depth> plans=... lazy=... pass=...
  seed=... other=... visible=... full=... folded=... fc=D../dec../take../tr../chain../x.. fc_pinned=... fc_dead=...
  j=-../0:../1:../2:../3:../4:../5+:.. j_dead=... pay_split=... finds=... cyc_out=0|1 cyc_held=0|1 watchers_bf=N
  names=<cycler>:<seed plans>,...
```

(It is one line in the log; it is wrapped here.)

**The `ctx` values.**

* `vote`: an NC-K world's own search (`nck::t_root_top` set). These are Cyclone's own turns.
* `fcast`: inside a development forecast game (`bindlog::t_in_forecast`). This is EE, Stompy, MBurn or
  Merfolk forecasting Cyclone.
* `solve`: any other root.

Iterative deepening runs several passes per world, so read the first line per `(job, side, ctx, T)` run,
or compare across `d`.

**What the columns mean.**

* `plans`: the real root plans. `lazy`: put-back clones held lazily; these are not walked.
* `seed`: plans that cycle (carry a cycle seed). `other`: everything else.
* `visible`: distinct `nck::RootKey` among seed plans. `seed / visible` is the number of hidden free-cast
  variants behind each vote-visible cycling line.
* `full`: distinct seed lines with every pin named.
* `folded`: the same count after each dead pin is mapped to its canonical value. `full - folded` is the
  number of root options that are duplicates by construction, which is what I4 can remove.
* `fc_pinned`: free-cast variants, which exist only because Cyclone is out or in hand.
* `fc_dead`: free-cast variants in a plan that has no Cyclone out and casts none. The walk never runs,
  so every fc value gives the same result. "Cast anywhere in the plan" is the loose test, so a plan
  counted dead is dead under any ordering.
* `j_dead`: a Curator scry j above the watchers that can really trigger (ours on the battlefield plus
  any the plan casts).

**No play change.** Every function takes const references. The only side effect is the `fprintf`, and
the hook reads the list before any ordering. It does not join the lazy-list "diagnostic" switch
(`s_fs_lazy_diag_off`), so the put-back list stays lazy exactly as with the flag off.

Unit tests (`test/unit/test_idea_cyclone.cpp`):

* the flag defaults OFF;
* the exact counts on a 9-plan menu (dead fc, dead j, the folds, and a live Cyclone out);
* **identity**: after `Emit`, the plans are unchanged (`Plan::operator==`, every field) and so is the
  state (`GameState::operator==`). Two calls give the same line, and exactly one line is written.

Syntax check: passed through the lane (see the report). Not built or run.

**Repros.** Generate the manifests (this is read-only on set 11's `manifest.full.json`; it copies each
job verbatim and sets only `duel.stop_after_round`):

```
python3 logs/duel/ideas/cyclone/mk_census_repro.py /workspaces/MagicDeckTester/build/scratch/cyc-census
```

| tag | job | stop round | what it shows | set-11 game CPU through the stop round |
|---|---|---:|---|---:|
| A | `S11__EE__Cyclone__01` | 2 | Cyclone's own search vs EE (r2 587 s); EE forecasting Cyclone in r1-r2 | ~3,000 s |
| E | `S11__Stompy__Cyclone__00` | 2 | Cyclone's own search vs Stompy (r2 280 s); Stompy forecasting Cyclone (r2 444 s) | ~1,100 s |
| B | `S11__Cyclone__EE__01` | 4 | Cyclone's own search vs EE (r4 573 s of a 4,891 s half-turn); r1 seq 9 is the conserve case | ~15,300 s |
| C | `S10r__Cyclone__EE__00` | 2 | EE forecasting Cyclone, the worst non-AB half-turn (r2 dev 14,072 s, CF 13,817 s) | ~17,300 s |
| D | `AB__ctl__Stompy__Cyclone__01` | 7 | Cyclone's own search vs Stompy, the worst (r7 3,052 s); the AB control arm runs on the default env | ~11,300 s |

The script writes A and E into `cheap/` and B, C and D into `heavy/`. The CPU column is set 11's
(`worst_own.py`). The int13k-f binary differs from set 11's, so the games may diverge from set 11 after
the first changed decision; the census still reads each root as it arises.

In the commands below, `<TREE>` is the int13k-f checkout and `<BIN>` its `mtg` binary. The cheap set fits
the small-job lane (2 slots, one game per slot):

```
C=/workspaces/MagicDeckTester/build/scratch/cyc-census/cheap
bash scripts/box_lane.sh --slots 2 --cap-gb 6 -- env -C <TREE> env MTG_PGO=0 MTG_DUEL_CYC_OPT_CENSUS=1 MTG_NCK_TRACE=1 \
  <BIN> --batch $C/manifest.json --threads 2 --cards-json /workspaces/MagicDeckTester/build/scratch/duel/set11/cards.json \
  --game-log-dir $C/logs --game-trace-dir $C/trace > $C/batch.out 2> $C/batch.err
```

The heavy set is a big run: one at a time on the box, about 5 h of wall time at one game per thread,
with C the longest.

```
H=/workspaces/MagicDeckTester/build/scratch/cyc-census/heavy
env -C <TREE> env MTG_PGO=0 MTG_DUEL_CYC_OPT_CENSUS=1 MTG_NCK_TRACE=1 \
  <BIN> --batch $H/manifest.json --threads 3 --cards-json /workspaces/MagicDeckTester/build/scratch/duel/set11/cards.json \
  --game-log-dir $H/logs --game-trace-dir $H/trace > $H/batch.out 2> $H/batch.err
```

The env is the set-11 default plus the two trace flags: `MTG_DUEL_CYC_OPT_CENSUS=1` (the census) and
`MTG_NCK_TRACE=1` (the vote lines that pair each census with its decision). Add
`MTG_NCK_CYCLER_CONSERVE=1` only for the section-3 check, never for the census. To read the output:

```
grep '^\[cyc-census\]' $C/batch.err $H/batch.err
```

Aggregate by `ctx`, taking the first `d` per `(job, side, T)`. The figures that decide the design:

* the median and max of `seed / visible` and `(full - folded) / plans` for `ctx=vote`, which gives I3's
  and I4's reach on Cyclone's own turns;
* the same for `ctx=fcast`, which gives the reach on the ~186 CPU-h of forecasting Cyclone.
