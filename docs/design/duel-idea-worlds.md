# duel-idea-worlds: the quality of the hidden-information model (idea fan-out, 2027-01-02)

Branch `wip/idea-worlds` off `wip/ctl-int13ke` (9e201dfc89). Inference only: no build, no game, no batch. Syntax checked
through the small-job lane (section 8). Tools and numbers: `logs/duel/ideas/worlds/` (`holdrate.py`, `implausible.py`,
`closeness.py`), run on the set10 + set11 replay traces (`build/scratch/duel/set1{0,1}/trace/*_duel.json`, non-AB games:
1,726 NC-K decisions, 852 votes, 604 opponent turn ends with unspent mana).

USER rulings this rests on (verbatim): K >= 8 floor (12-30). Item 14 (12-31): *"Even if we want to do 16 futures some of
the time we could only do that when we can't come to a reliable consensus."* Ponder (12-31): *"this also makes me think we
might need more than 8 futures. Maybe 12 or something? I do want the lookahead to be relatively accurate."* Idle vs play
(12-31 night): *"If the 8 futures are telling us something that seems bad we need to either fully prune it when we are sure
and, when we are not entirely sure but relatively confident, try additional futures to corroborate or refute what the
futures are saying."* duel-nc.md 7.6: *"The only tricky thing that a real player does that I'm not sure we can fully include
is the idea of 'if they had this they would have played it previously'. That is usually to see with lands when none were
played and sometimes with counterspells or something of that nature."* (12-28) *"Mulligans must be taken into account when
modelling the opponent's hand; revealed cards must be tracked."* Speed (12-31): *"Ideally the median would be closer to 5
seconds, but we can make do with 10 if needed. I also agree that we don't want it taking longer than a minute to make its
plays."* Determinism (12-31): *"It does need to maintain determinism."* (01-02) *"Never fewer or shorter forecasts as a
speed lever."*

## 0. Summary and ranking (value for the current 5 decks)

| rank | idea | state | soundness class | expected effect |
|---|---|---|---|---|
| 1 | **A1 unspent-mana evidence** in the keep-conditioned sampler | **code, default OFF** (`MTG_DUEL_NC_UNSPENT`) | a modelling change (play change, no line removed); A/B to adopt | at opponent turn ends with mana unspent, 33-62% of today's sampled hands hold a card the opponent's own policy would have cast; real hands: 3-45% (table 2.2). Biggest shift vs Midrange Burn, Stompy, EE |
| 2 | **B1 paired closeness test + cost bound** for the adaptive futures | **code, default OFF** (`MTG_NCK_ADAPT_PAIRED`, `MTG_NCK_ADAPT_COST_PCT`) | B1 test: play change (when to add worlds); cost bound: budget re-price | same trigger rate at K = 8 (21% of decisions); a scale-aware stop at 12/16; escalation cost bounded in units |
| 3 | **A2 run the LANDMISS A/B** (built 2026-12-26, never measured) | built, OFF | modelling change | the USER's own first example of 7.6; cheap (one more trial factor) |
| 4 | B2 adaptive seeds in the response windows (FoV / Vial / burn) | design | play change | the FoV-on-a-0-counter-Vial casts (FIX-QUEUE #8 / #18) were one-world sums |
| 5 | A3 Vial-at-N evidence (Merfolk) | design | modelling change | Merfolk's hands vs a Vial that did not fire at the end of our turn |
| 6 | B3 escalate the all-no-win decisions on survival | design | play change | 7% of decisions (124 / 1,726) have no world win; the win-count tests are silent there |
| 7 | C paired-consistent win-turn tie-break | design, USER question | order only | 40% of votes (342 / 852) have two 8/8 candidates; the summed turn picks noise (reviews list ~25 such picks) |
| 8 | A4 counter-not-cast / delayed-sweeper factors, A5 exact policy likelihood | design | modelling change | needs an importance measure (A4) / too expensive for now (A5) |

**The main caveat, from the reviews (section 2.1): most game-deciding "world" errors are BIAS, not variance.** The
forecast of the opponent under-plays its hidden hand (it casts nothing from hand, misses Natural Order, Vial-flash, the
Opalescence sweep, Burn's reach), so all 8 worlds agree on something wrong (S11__Merfolk__Stompy__01 seq 39: 0 of 8 worlds
show a lethal the reviewer puts at ~39% per world, p ~ 0.02). Neither more worlds (B) nor better-weighted worlds (A) fixes
a forecast that drops the cards it samples. A helps only where the WHICH-cards belief is wrong; B helps only the genuinely
close votes. The forecast-fidelity work (other agents) is the bigger lever; these two are the next layer.

## 1. How worlds are built today (facts, int13ke)

* A joint sample k = (the deciding side's own blind library order keyed by k, `blindsearch::BlindInPlace`) x (the
  opponent's hidden hand + library, `DeterminiseSample(s, p, seed, k)`, src/duel/DuelChannel.h:1675). K = 8
  (`duel::kDefaultNcK`, DuelRunner.h:26). One development forecast per world (`MakeForecast` on determinisation k; lazy,
  S8FIX LAZYFC), plus the counterfactual forecasts read by that world's lookahead.
* The hidden pool is put in CANONICAL order first (`t_nc_canon`, duel-nc.md 2.8): the sample depends on which cards are
  hidden and the seed, never on their real order. Publicly known cards (`m_public_known`: reveals, tutors, Remand
  returns, a seen top) stay fixed (`t_nc_known`, 7.5; reveal fixes G1-G5 `MTG_DUEL_NC_REVEALFIX` ON, 7.9.1).
* The hand part is drawn from a POSTERIOR by `nckeep::ConditionedHand` (src/duel/NcKeepCond.cpp; duel-nc.md 7.9):
  T = 256 trials of (opening 7 -> the opponent's own keep policy on it, soft `kKeepEps` 0.05 -> London bottom by its own
  bottoming table -> hidden draws), and sample k takes the trial at golden-ratio point k of the weight CDF.
  `MTG_DUEL_NC_KEEPCOND` is **ON** (USER 12-28). `MTG_DUEL_NC_LANDMISS` (a hand holding a land through a turn with no land
  played gets 0.1) is **built and OFF, never A/B'd** (its 4x-nckeep A/B covered KEEPCOND only).
* The K worlds are stratified (sample k's hand is the k-th disjoint segment of sample 0's permutation on the uniform path;
  distinct posterior draws on the conditioned path). `nck::Aggregate` already accepts per-sample weights (unused).
* **Clairvoyance guards:** the sampler sees the hidden POOL (hand unknowns + library, canonical order) and the public
  evidence (keep info, draw counts, public exits, known cards); the real hand order and the real split of the pool into
  hand vs library are never an input. Every evidence byte is a public fact written on the owner's real state
  (`duelhook::t_track_keep`) and carried on the duel wire (`ExportSeat`), so the split viewer models identically.
* **Adaptive futures** (`MTG_NCK_ADAPT_K`, OFF; logs/duel/vote-adaptive.md): after stage 2, while a rival is within
  `MTG_NCK_ADAPT_MARGIN` (1) worlds won of the leader with a different won set (`nck::HasContender`), add
  `MTG_NCK_ADAPT_STEP` (4) worlds up to `MTG_NCK_ADAPT_KMAX` (16). World k depends on k alone (determinism), worlds 0..7
  are today's. `MTG_NCK_ADAPT_SUSPECT` (OFF) adds the idle-leader trigger. No cost bound.

## 2. What the set10 / set11 reviews show

### 2.1 Three kinds of "world" error (two Opus readers over all 21 review files; examples, the reviews' own numbers)

1. **Forecast bias (dominant, game-deciding several times; NOT this doc's lever).** All worlds miss what the opponent's
   hidden hand does: S11__Merfolk__Stompy__01 seq 39 (0/8 worlds show Merfolk's lethal, ~39% per world); S11__Stompy__MBurn__00
   seq 36 (no world forecasts Stompy's Natural Order, 5 cards in hand, 4 NO in the list); S11__EE__Merfolk__01 seq 40-47 and 76
   (no Vial-flashed Image or Seas in the forecast; EE dies in a turn all 8 worlds call a win); S11__MBurn__EE__00 seq 31-34
   (forecast Burn damage 0 / 2 / 4 vs actual 7 / 12 / 10); R14__EE__Merfolk__02 seq 40-44 (6/8 survival where a real Merfolk
   hand allows ~20%; the forecast casts nothing from hand). More worlds cannot fix these.
2. **Wrong WHICH-cards belief (this doc's A).** S10__EE__MBurn__01 seq 61: *"[Burn] had held 3 cards unused for two turns
   with Mountains up, which points to Fireblasts"* -- the worlds ignored it (Wave 7/8 over Enchanted Evening 3/8, possibly
   decided). S11__Stompy__Cyclone__01 seq 27-33 and the Remand / counter cases are the counter side of 7.6 (A4).
   S10r__Merfolk__EE__00 seq 46: *"Either no world's EE hand held Opalescence ... or Merfolk's forecast does not run the
   sweep"* (unresolved which).
3. **Close votes on 8 worlds (this doc's B and C).** One-world margins and summed-win-turn picks are everywhere (the
   readers list ~60): e.g. S11__EE__Merfolk__01 seq 40-47 hold 3/8 `nw T10 T8 T8 nw nw nw nw` vs attack 4/8
   `nw nw T6 T7 nw nw T9 T7` (discordant 2-1: P = 0.31, escalates under both tests); S11__MBurn__Cyclone__00 seq 37/42 one
   Chain 7/8 vs two 6/8 (1-0: P = 0.25); S10r__Stompy__EE__01 seq 32 land + Archdruid 8/8 vs pass 8/8, pass won on the
   summed turn (same won set: no escalation; C's case); FIX-QUEUE #18 Force of Vigor on a 0-counter Vial "decided by
   summing the 8 worlds; one better world tipped a 2-for-1" (a WINDOW decision: B2).

### 2.2 The unspent-mana evidence, measured (`implausible.py`, `holdrate.py`)

At each END_TURN of a side with u >= 1 mana its untapped sources could still produce (lands + non-summoning-sick mana elves
+ Sol Ring + land auras; colours ignored), "implausible" = the hand holds a nonland, sorcery-speed card (no instant, no
flash) with mana value <= u. Uniform = 400 hands of the real hand size from the side's unseen pool (deck minus its public
zones), i.e. roughly what today's worlds hold (KEEPCOND shifts the opening 7, not this).

| deck (as the modelled side) | turn ends, u >= 1 | uniform hands implausible | REAL hands | factor f = p_r(1-p_u) / (p_u(1-p_r)) | per-card hold rate r_hold |
|---|---|---|---|---|---|
| Midrange Burn | 73 | 0.44 | **0.03** | **0.04** (floored to 0.05) | 2/119 = 0.02 |
| Stompy | 66 | 0.62 | 0.21 | **0.16** | 15/379 = 0.04 |
| Enchanted Evening | 103 | 0.55 | 0.25 | **0.27** | 32/662 = 0.05 |
| Cyclone | 113 | 0.33 | 0.23 | 0.61 | 25/136 = 0.18 (cantrips held) |
| Merfolk | 49 | 0.54 | 0.45 | 0.70 | 28/462 = 0.06 (Vial holds creatures) |

Read: when Midrange Burn ends a turn with a Mountain up, its real hand almost never (3%) holds a castable sorcery-speed
card, but 44% of the hands we sample for it do -- and those worlds' forecasts then play a Burn that holds Chandra /
Swiftspear / Skewer instead of the instants (Bolt, Fireblast, Magma Jet) that explain the pass. Same for Stompy (62% vs 21%)
and EE (55% vs 25%). For Merfolk the evidence is weak (it holds creatures for Vial), for Cyclone moderate. `r_hold` is
the per-card view: a castable sorcery-speed card is still in hand at a turn end with the mana for it unspent only 2-6% of
the time (Cyclone 18%: Ponder / Brainsurge / Seething Song held for the combo turn).

### 2.3 Votes and closeness (`closeness.py` on the final per-world cells of the 852 recorded votes)

* Margin-1 test (built): fires on **364 votes = 21.1% of decisions** (42.7% of votes). Paired test at alpha 0.20: **the
  same count** (364); alpha 0.10: 423 (24.5%); 0.30: 32 (1.9%; the 2-1 and 1-0 splits stop escalating). Per deck (paired
  0.20, share of that deck's votes): Cyclone 37%, EE 48%, MBurn 53%, Merfolk 35%, Stompy 31%.
* **124 of 1,726 decisions (7%) have no world whose own search wins** (survival decides; both win-count tests are silent).
* **342 of 852 votes (40%) have two or more 8/8 candidates** (the summed win turn decides; both tests are silent by design:
  more worlds do not turn a win-turn difference into a win-probability difference).
* Cost evidence (vote-adaptive.md, K A/B `build/scratch/duel/int/kab`, 191 paired deals, EE at K = 8/12/16): EE CPU per
  decision x1.52 at K = 12, x2.07 at 16; **EE won 74 / 72 / 76 of 191 -- no detectable win-rate gain** from 12 or 16
  worlds at those budgets. The escalated votes hold ~51% of vote units.
* The expensive turns are 70-99% FORECAST CPU (both readers; cost-ledger section 0: counterfactual 24% + main forecasts 11%
  of set9 CPU, unbudgeted). A world added reads its main forecast and its counterfactuals, so an added world costs about
  what an existing one did, forecasts included.

## 3. Idea A1: the unspent-mana factor (CODE, default OFF)

**Mechanism.** The evidence is one public fact per own turn end of the modelled player p: the mana its untapped sources
could still produce (`AvailableManaPool(state).Total()` in `GameEngine::RunDuelTurn`, right after the LANDMISS note) and
p's private-entry count then, packed into `Player::nc_unspent` (0 = none; `(1 + draws) << 3 | min(u, 7)`; only the latest
turn end). In `nckeep::ConditionedHand`, each trial's hidden draws get ONE random draw order (the same one LANDMISS uses),
which says which hidden cards were already in hand at that turn end ("old"); a trial whose hidden hand holds an old card
that p could have cast then (`UnspentImplausible`: nonland, not instant / flash, mana value <= u) is weighted by
`UnspentFactorFor(p's DuelName())` -- the per-deck calibration of 2.2, floored at 0.05, default 0.30 for other decks,
`MTG_DUEL_NC_UNSPENT_EPS_PCT` overrides the strength for every deck (the strength A/B). Once per hand, because the
calibration is per hand. Soft, never 0 (p holds castables sometimes; a human side; the model may be wrong).

**Why in the sampler and not as vote weights:** the 7.9.3 argument holds unchanged -- a weight on 8 uniform worlds of
0.05 effectively drops a world (and its forecasts, the dominant cost); the sampler spends T = 256 cheap trials and always
delivers K posterior worlds.

**Soundness class.** A modelling change of the opponent's hand distribution: it removes no line and no candidate, the
vote and every search are unchanged; only which hands the worlds hold moves. It is therefore a **play change**, default
OFF until its A/B. Non-clairvoyant: inputs are the board at p's turn end (public), p's public draw count, and a
self-play statistic of p's deck (a model of p, like the keep table the keep factor already uses); the real hidden hand is
never read.

**Files (built).** `src/core/Player.h` (`nc_unspent`, in the pad byte after `pending_death_scry`; PROBED, section 8),
`src/core/DuelHooks.h` (`duelhook::t_track_unspent`), `src/core/HandEntry.h` (`NoteTurnEndUnspent`, reset in
`StampKeptHand`), `src/core/GameEngine.cpp` (`RunDuelTurn` call), `src/duel/NcKeepCond.{h,cpp}` (`UnspentFlag`,
`UnspentFactorFor`, `UnspentImplausible`, `Pack/UnpackUnspent`, `Install`, the trial factor, the cache key),
`src/duel/DuelWire.{h,cpp}` + `src/duel/DuelProc.cpp` (the split's `ExportSeat::nc_unspent`, JSON key `nc_unspent`,
omitted when 0), `src/duel/FcDiagMembers.inc`, `src/ai/HeuristicArm.h` (slot `DUEL_NC_UNSPENT`),
`test/unit/test_idea_worlds.cpp` (+ CMakeLists.txt).

**Identity.** Flag off: `t_track_unspent` is false, nothing is written (`nc_unspent` stays 0), `un_dt = -1`, the trial loop
consumes exactly the rng calls it did (the draw-order shuffle runs only when an evidence threshold exists; LANDMISS alone
takes the same path as before), the cache key is unchanged. Byte-identical digests on any set11 game (check in the
integration smoke). With the flag on, `duelhook::t_track_keep` also turns on (the draw counts it needs).

**Validation plan.**
1. Unit tests (built): the factor table, the card test, the packing; flag default OFF. To add at integration (needs the
   link): a ConditionedHand fixture -- a 40-card deck, p kept 7, drew 2, ended its turn with 2 unspent: with the flag on,
   the share of sampled hands holding an old castable 2-drop falls from the uniform rate to about f times its odds.
2. **Belief calibration metric (cheap, no win-rate power needed):** one short batch of set11 deals with
   `MTG_DUEL_NC_KEEPCOND_TRACE=1` on both arms; join each `[nckeep]` line's sampled hand with the real hand in the replay JSON
   at the same seq; report per deck the share of worlds holding an "implausible" card vs the real hands' share (2.2's
   columns). Pass = the conditioned worlds' share moves to within ~0.1 of the real share without over-shooting. This is
   the measure the factor was fitted on, so also report the held-out set (set12) before trusting it.
3. A/B (per job, **set on both sides**, the 7.9.4 rule: the modelled side's job flags ride the forecast thread): UN0 vs
   UN1, the 20 ordered small-set pairings, fresh deals, ~200 paired duels per arm; win % per deck; CPU unchanged expected
   (one more pass over hu cards per trial; trials are cached).
4. Repro: S10__EE__MBurn__01 seq 61 (EE's worlds of a Burn that held 3 cards with Mountains up: expect more Fireblast /
   Bolt worlds and a defensive vote) and S11__MBurn__EE__00 seq 31-34 (forecast Burn damage).

**Risks.** (i) The calibration is the engine's own self-play policy; a human opponent holds cards for other reasons (the
floor and the per-deck strength keep it soft; a human side could use the default). (ii) Only the latest turn end is kept
(one byte): a card held through two unspent turn ends counts once. (iii) Colours are not checked: an EE hand with W
cards and only G sources left up is penalised wrongly (EE's factor 0.27 was measured with the same colour-blind test, so
the calibration absorbs part of it). (iv) `AvailableManaPool` counts what the active player's sources could produce; a
fetch land is not a source, so "held a fetch uncracked" reads as no unspent mana (conservative).

## 4. Idea B1: adaptive futures -- assessment, the closeness test, the schedule, cost bounds (CODE, default OFF)

### 4.1 Assessment of `MTG_NCK_ADAPT_K` against the ruling

* **Meets:** never fewer than K (the floor); escalates only when the vote is close ("no reliable consensus"); deterministic
  world indexing (world k depends on k alone, so worlds 0..7 are today's); forecasts prepared lazily up to the ceiling.
* **Gaps.** (1) The test is a fixed margin in worlds won, not scale-aware: after 8 -> 12 a lead of 2 on 10 discordant
  worlds (6-4) stops, though the evidence is as weak as a 1-0 split at K = 8 (P = 0.27 vs 0.25). (2) It is silent where
  the reviews' close calls often are: 7% of decisions have no world win (survival decides) and 40% of votes tie two 8/8
  candidates (the summed turn decides). (3) No cost bound: an escalated vote costs x1.5 (to 12) / x2.1 (to 16) in search
  units plus the new worlds' forecasts, on top of decisions that are already far over 60 s. (4) Response windows never
  escalate (FoV / Vial / burn responses: FIX-QUEUE #18). (5) The only measurement (K = 8/12/16 A/B) found no win-rate gain;
  the value of more worlds is unproven at today's forecast fidelity (2.1 kind 1 is bias).

### 4.2 The closeness test (built: `nck::RivalPosterior`, `HasContenderPaired`, `NoReliableConsensus`)

The worlds are paired (every candidate is scored on the same worlds), so the evidence between leader L and rival R is only
in the discordant worlds: b = L wins and R does not, c = R wins and L does not. Uniform prior on theta = P(a discordant
world favours R): posterior Beta(c + 1, b + 1), and P(theta >= 1/2) = P(Binom(b + c + 1, 1/2) <= c) -- exact integer
arithmetic, deterministic. **No reliable consensus = some kept rival with P >= alpha** (`MTG_NCK_ADAPT_ALPHA_PCT`, 20).

| split b-c | 1-0 | 2-0 | 1-1 | 2-1 | 3-1 | 3-2 | 4-2 | 5-2 | 6-4 | 8-0 |
|---|---|---|---|---|---|---|---|---|---|---|
| P(R >= L) | 0.25 | 0.125 | 0.5 | 0.31 | 0.19 | 0.34 | 0.23 | 0.145 | 0.27 | 0.002 |
| paired 0.20 | go | stop | go | go | stop | go | go | stop | go | stop |
| margin 1 | go | stop | go | go | stop | go | stop | stop | stop | stop |

Why it is the right reading of "reliable consensus": it is the probability, from the worlds themselves, that the
runner-up is actually at least as good; a win-turn-only difference (b = c = 0) is never a contender (as today). Why not
a CI overlap on the two win rates: the two rates are computed on the SAME worlds, so independent CIs overstate the
uncertainty badly (7/8 vs 6/8 on nested won sets is one discordant world, not two noisy rates).

**Trigger rate:** identical to the built test at K = 8 on the recorded votes (364 / 852). The difference is the stop rule
after an escalation, which is where "16 futures some of the time" is decided.

**alpha** is a USER-facing knob (section 9, Q2): 0.20 ~ "stop once the runner-up has < 1 in 5 odds of being as good";
0.10 escalates 24.5% of decisions instead of 21.1%, 0.30 only 1.9%.

### 4.3 The extra-K schedule

Keep the built one: 8 -> 12 -> 16 (`MTG_NCK_ADAPT_STEP` 4, `MTG_NCK_ADAPT_KMAX` 16), re-testing after each step with every
cell kept; the completeness rounds, re-scores, death rank and pick run once over all worlds. Step 4 (not 8) because the
test is sequential: a split that resolves at 12 saves the last 4 worlds. The USER's Ponder note ("Maybe 12 or something")
makes KMAX 12 the conservative first A/B arm (Q1).

### 4.4 Cost bounds (built: `nck::AdaptStepAffordable`, `MTG_NCK_ADAPT_COST_PCT`, default 0 = unbounded as today)

A budget re-price, deterministic (units, no clock): a step is admitted only while the escalation's units so far plus the
step's projection stay within COST_PCT % of the vote's base cost at the start of the escalation (K0 own searches at one
decision budget + the stage-2 units). One world projects to base / K0. Unlimited budget: always admitted (every world to
the ceiling stays reachable; a larger budget reaches proportionally more). 100 % admits 8 -> 16 when the new worlds cost
what the old did; 50 % admits 8 -> 12; a step that ran over (new candidates scored everywhere) blocks the next.

**Against the 60 s target.** Per-decision CPU is already far over target on the expensive pairings (set10 own-search CPU
per half-turn median 86 s, p90 649 s single-threaded; the 14,000 s Cyclone-EE turns are 92-99% counterfactual forecasts).
Escalation multiplies the triggered decisions by up to (1 + COST_PCT/100) in search units and roughly the same in forecast
CPU (the forecasts are unbudgeted but scale with the worlds read). So:
* **Adopt B only after the forecast / counterfactual cost is brought under the target** (the reuse / CF agents' work);
  until then set `MTG_NCK_ADAPT_COST_PCT=50` (12 worlds at most) in any A/B arm.
* On the human route the parallel-worlds lanes (duel-parworlds.md) run the 4 new worlds side by side: with >= 12 lanes the
  wall cost of a step is about one world's wall, not four. The wall guard for the viewer should be a per-move UNIT budget
  calibrated per deck (us per unit from the `[duel-cost]` lines), never a clock read (determinism).
* Overall CPU (vote-adaptive.md's bracket, escalation share of CPU w in 0.19-0.51): x1.10-1.27 with KMAX 12, x1.20-1.55
  with 16; COST_PCT caps the tail of that.

### 4.5 Files, identity, validation, risks

Files: `src/ai/NcK.h` (the helpers and lever readers, after `HasContender`), `src/ai/AIEngine.cpp` (the escalation loop:
`NoReliableConsensus` replaces the direct `HasContender` call; `AdaptStepAffordable` joins the loop condition with the base
fixed before the first step), `src/ai/HeuristicArm.h` (slot `NCK_ADAPT_PAIRED`; `MTG_NCK_ADAPT_ALPHA_PCT` /
`MTG_NCK_ADAPT_COST_PCT` are value-carrying env reads, like `_KMAX` / `_STEP`), `test/unit/test_idea_worlds.cpp`.
Identity: with `MTG_NCK_ADAPT_PAIRED` off, `NoReliableConsensus` IS `HasContender(..., AdaptMargin())`; with COST_PCT 0
every step is affordable -- byte-identical (and `MTG_NCK_ADAPT_K` itself is still OFF).
Validation: (1) unit tests (built); (2) A/B arms on side A, per job, one pooled batch: control / ADAPT_K (margin) /
ADAPT_K + PAIRED / ADAPT_K + PAIRED + COST_PCT 50, the small set, both seats, ~200 paired deals per arm; report win %,
escalation rate and final K (`[nc-k] adapt` lines), CPU per decision median / p90 / max; (3) repros: S11__EE__Merfolk__01
seq 40-47 (2-1 split: must log K = 12+ and keep worlds 0-7's `own k=` lines identical to the lever-off run),
S11__MBurn__Cyclone__00 seq 37/42 (1-0), S11__Merfolk__MBurn__00 seq 75-82 (3-0: must NOT escalate).
Risks: cost (4.4); the escalation chases noise when every world is biased the same way (2.1 kind 1) -- that is why the
forecast work comes first; a paired test with alpha too high escalates every 7/8-vs-8/8 vote (1-0 is 0.25).

## 5. Design-only ideas

**A2 -- the LANDMISS A/B.** Built 2026-12-26, OFF, never measured: the USER's first example in 7.6. Arms LM0 / LM1 (both
sides), same shape as A1's; it shares A1's draw-order machinery, so an arm with both is the natural third.

**A3 -- Vial at N did not fire (Merfolk).** The duel's Vial policy (USER 12-31 item 7) puts an N-drop in at the end of our
turn unless it has an ETB / combat reason. Evidence: Merfolk's untapped Vial at N through our end step with no
activation -> old N-mana-value creatures without an ETB or flash-combat role are unlikely. Bookkeeping: one byte per
opponent turn end (Vial count, draws then). Calibrate as 2.2 from the traces (the replay boards carry no Vial counters
today: add them to the replay writer first). Value: EE's and Stompy's worlds of Merfolk's next turn (FIX-QUEUE #9).

**A4 -- counter not cast, delayed sweeper (7.6).** As designed there; needs an "important spell" measure (the vote's own
value swing of the spell is a candidate: the cast's worlds-won delta vs the idle pass) and an exposure measure. For the
current set: Cyclone's Remand (4), Merfolk's Hexcatcher / Sink into Stupor, EE's Force of Vigor. Evidence strength would
come from the same self-play calibration (a counter held and not used when the trigger condition held).

**A5 -- the exact policy likelihood.** Replay the opponent's own decision at the evidence state on each trial hand and
weight by "would it have done what it did". Exact, but a search per trial (256 x per evidence event); even a d0 provider
playout per trial is ~ms, i.e. seconds per determinisation. Not before the cheap factors show value.

**B2 -- adaptive seeds in response windows.** The FoV / burn / Vial windows score each option on `fov_window_k` = K seeds
and sum. Apply the same paired test to cast-vs-pass: while P(the runner-up >= the pick) >= alpha, add 4 seeds (up to 16).
Directly answers FIX-QUEUE #18's "one better world tipped a 2-for-1" without changing the window's objective (the
"at least as good in most worlds" option there is a different, USER-owned rule).

**B3 -- escalation for the all-no-win decisions.** Survival is measured after the escalation point, only for tied
candidates. To escalate there, measure the survival turn of the top candidates in stage 2 and apply the paired test to
"alive after the forecast turn" per world. 7% of decisions; these are the stabilising decisions the 12-31 no-win ruling
cares about. Costs the survival searches up front.

**C -- a paired-consistent win-turn tie-break.** Among candidates that win the same worlds, today's summed win turn lets
one world's turn (often a fetch-shuffle or a d1-vs-d2 depth artifact) decide. Proposal: the sum decides only when the
per-world comparison is consistent (the faster candidate is faster in >= 2 worlds and slower in none, `IdleConsistent`'s
shape); otherwise fall through to the existing later keys (alive, survival, own life, cost keys, proposal order). Order
only; every candidate stays scored. Reviews: S10r__Stompy__EE__01 seq 32 (pass beat land + Archdruid on the sum), the
Tarn-vs-Island 3-life lines (S11__EE__Cyclone__01 seq 10-12, R14__EE__Merfolk__02 seq 9-11). USER question Q3 because it
reorders after the win-% key, which the USER has ruled on.

## 6. What this does not do

No prune, no candidate removed, no change to "do nothing more" (the idle pass stays scored on every world), no change to
the number of forecasts per world, never fewer than K worlds, no clock read. A1 changes the opponent model's hand
distribution; B1 changes when worlds are added.

## 7. Cost of the ideas themselves

A1: one extra pass over the trial's hu hidden cards (a card-database lookup each) inside trials that are cached per
determinisation seed (7.9.5: 125 us per uncached conditioned determinisation; +~10%). B1's test: O(candidates x K) integer
work per escalation check. The cost of B is the extra worlds (4.4).

## 8. Syntax / layout checks (small-job lane, 1 slot)

`build/scratch/idea-worlds/syn.sh` (g++ -fsyntax-only, -std=gnu++20, int13k's generated / _deps include paths). The Player
pad byte was probed with an offsetof static_assert (`build/scratch/idea-worlds/probe.cpp`); result and the per-file
syntax results are in `logs/duel/ideas/worlds/syntax.txt`. No anonymous-namespace trap: every new function is `inline` in
a header or defined in namespace `nckeep` (NcKeepCond.cpp), never inside its anonymous namespace (`UnspentCard` is a
file-local helper there and is called only from that file).

## 9. Questions for the USER

1. **Adaptive futures ceiling: 12 or 16?** The built lever goes to 16 in steps of 4. Your Ponder note said "Maybe 12 or
   something"; item 14 said "16 futures some of the time". The only K A/B found no win-rate difference (EE 74 / 72 / 76 of
   191 at K = 8 / 12 / 16) at x1.5 / x2.1 CPU per escalated decision, and the expensive turns are already far over the 60 s
   target (forecast-dominated). **Default taken: the A/B arms run KMAX 12 (COST_PCT 50) and 16 (COST_PCT 100) side by side;
   nothing adopted until the forecast cost is down.** Which ceiling do you want measured first?
2. **What counts as "no reliable consensus"?** Proposed: the runner-up still has at least a 1 in 5 chance of being as good,
   judged only from the worlds where exactly one of the two wins (alpha 0.20). At 8 worlds this escalates a 7-vs-6 or 4-vs-3
   split, not 8-vs-6; after escalation it keeps going while the split stays that ambiguous (e.g. 6-4). It triggers on 21% of
   decisions. 0.10 would trigger on 25%, 0.30 on 2%. **Default taken: 0.20.**
3. **Win-turn ties (idea C).** 40% of votes have two candidates that win every world; today the summed win turn picks
   between them, and in the reviews that sum is often one world's turn (e.g. pass beat land + Archdruid, both 8/8). Should
   the summed turn decide only when it is consistent across worlds (faster in 2+ worlds, slower in none), falling through
   to survival / life / cost keys otherwise? **Default taken: not built (design only); it would be an ordering change after
   your win-% key.**
