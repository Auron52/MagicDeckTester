# duel-spd-adaptk: scaling futures (an adaptive world count for the NC-K vote)

Branch `wip/spd-adaptk` off `wip/ctl-int13kf` (6fa7ac7463). Speed fan-out agent, 2027-01-02. Inference only: no build, no
game. The offline analysis runs on the set9/10/11 replay traces (`logs/duel/ideas/adaptk/sim.py`, outputs beside it). Code
behind flags, all default OFF. Syntax check: section 8.

USER rulings this rests on (verbatim):
* 2027-01-02: *"Maybe we'll also want to consider the scaling futures idea. So if we test some number of futures (4? 6?)
  and they generally agree maybe we don't need to do more futures. But if they disagree then we scale it up to ensure that
  we aren't led astray by an outlier."*
* 12-30: K >= 8 floor. 12-31 item 14: *"Even if we want to do 16 futures some of the time we could only do that when we
  can't come to a reliable consensus."* 12-31 Ponder: *"Maybe 12 or something? I do want the lookahead to be relatively
  accurate."*
* 12-31 night: *"Actually yeah, do nothing should usually lose out. [...] If the 8 futures are telling us something that
  seems bad we need to either fully prune it when we are sure and, when we are not entirely sure but relatively confident,
  try additional futures to corroborate or refute what the futures are saying."*
* 12-22 / 12-31 / 01-02: prunes may remove lines only with data (held-out A/B + large-budget check) and the USER's
  agreement; never fewer or shorter forecasts as a speed lever except through this scaling-futures rule; CFs not cut.

## 0. Summary

| rank | item | state | soundness class | effect (set9-11, 2,973 NC-K decisions) |
|---|---|---|---|---|
| 1 | **S1: stage-1 early stop at K0 = 4** (`MTG_NCK_EARLY`, idle guard on) | **code, OFF** | lossy (fewer worlds) -- the USER's own proposal; needs A/B + DPE + USER OK | stops **26%** of decisions (38% without the guard); the stopped pick is the K = 8 pick in **93-94%**, and wins the same number of worlds in **~98%**; **split-sample cost -0.04 to -0.26 % world-win rate per stopped decision** (noise-level); saves **~14% of NC-K CPU** (10-16% by proxy) |
| 2 | S1 at K0 = 6 (`MTG_NCK_EARLY_K6`) | code, OFF | same | stops 22%, 98.0% the K = 8 pick, saves ~6% |
| 3 | S2: the prefix VOTE stops early when reliable (`MTG_NCK_EARLY_VOTE`) | code, OFF | same | +4.5 pp more stops, +2 pp CPU; does not discriminate well -- not recommended yet |
| 4 | Escalation 8 -> 12 -> 16 (existing `MTG_NCK_ADAPT_K` / `_PAIRED`, unchanged; now the same loop) | built earlier, OFF | play change | would fire on **20.5%** of decisions (paired 0.20); on the 48 recorded escalations the 12-world pick equalled the 8-world pick 27/29 times, the 2 changes equal on held-out worlds -- **no measurable value** |
| 5 | Shadow census `MTG_NCK_EARLY_CENSUS` (log only) | code, OFF | log only | the live-binary version of S1's numbers, free on any set run |

**The key numbers.** Of the decisions S1 (K0 = 4, guard) stops, the early pick is exactly the K = 8 pick in 92.7%; of the
7.3% that differ, most are win-turn-only or land-variant differences; **18 of 772 stops (2.3%) lose a world on the 8-world
evaluation** (which is biased toward the K = 8 pick). The unbiased split-sample check (section 2.4: pick on the first 4
worlds vs the pick on the first 5/6/7, judged on the worlds neither saw) puts the cost at **-0.06% (vs 6 worlds) to -0.26%
(vs 7 worlds) world-win rate per stopped decision** -- about 2 worlds in 772 decisions, inside the evaluation's own noise
floor (duel-kcensus: two candidates that are the SAME play disagree on win/no-win in 2.5-9% of samples). The escalate
group (the decisions S1 sends on) loses 2-4x more per decision from the missing worlds, so the agreement test does
discriminate. spd-model found the same gate independently (U(4): 33% fire, 98.1% win-equal, ~13.6% CPU).

**The honest limit.** The early stop saves the CHEAP decisions: the agreements are 17% of NC-K CPU and the votes 83%
(section 2.5). So S1 is a ~1.15x lever on CPU, not the 20-40x the move-time target needs. It is worth having (it is the
USER's rule, nearly free in quality, and it sharpens the per-decision census), but the serious cuts stay with the prunes
and reuse work. The vote-side early stop (S2), which would reach the expensive 83%, either barely fires (with the safe
reading of "agree") or starts losing worlds (with the loose reading); see 2.4.

**Recommended rule:** S1 with K0 = 4, strict agreement (every one of the first 4 worlds found a win, all with one plan),
idle guard on, then the floor (8), then the existing paired escalation to 12 only if the USER wants it measured (it shows
no value so far). K0 = 6 as the conservative arm.

## 1. The current machinery (int13k-f), and where a sequential stop can sit

**Worlds.** Joint sample k = (the deciding side's own blind library order, key `Mix(Key(state, tag0), 0x4B53414D50 + k)`)
x (the opponent's hidden hand + library, `DeterminiseSample(s, p, seed, k)`: canonical pool order, then a keep-conditioned
posterior draw at golden-ratio point k, or the k-th disjoint segment on the uniform path; library shuffled by a seed mixed
from k) x (forecast k: `MakeForecast(..., k)`, lazy under S8FIX LAZYFC). **World k depends on k alone** -- not on K, not on
the other worlds -- so worlds 0..3 of a K = 4 decision are worlds 0..3 of the K = 8 decision. The PREFIX PROPERTY holds
already (vote-adaptive.md's escalation relies on it; checked again in `DuelChannel.cpp:3681` and `AIEngine.cpp` stage 1).
Two caveats, both budget-side, not seeding: (i) per-game caches are cleared at each sample install, so a world's search
does not read an earlier world's caches (the adaptive futures already rely on this); (ii) `MTG_NCK_VOTE_POOL` (OFF) gives
each world a pool share that depends on K -- the early stop keeps that share at the floor K during stage 1 so a prefix
world's search is the same search.

**Per-world results.** Stage 1: each world's own full-line search proposes its root plan (`lines[k]`, `own[k]` key, win
turn). Agreement shortcut: all winning worlds propose world 0's plan and no no-win top adds a new key -> play world 0's line
(no stage 2). Else stage 2 (`score(0)`): every proposal + the idle pass + land twins + no-win tops is scored on EVERY world
(`values[c][k]`, a win turn or no-win), the sound bound drops hopeless candidates, completeness rounds look for unproposed
plans, deciding no-win cells are re-scored, and `nck::Pick` + later keys (idle yields, land tie, death rank) choose. The
adaptive futures (`MTG_NCK_ADAPT_K`) already grow K after stage 2, keeping every known cell (lossless: `score(0)` scores only
unknown cells) -- the early stop's vote arm reuses exactly that loop.

**Trace fields.** `[nc-k] seed ... K agree0 proposed cands rounds pick changed ...` (batch.err, per decision) and the replay
traces' `why` blocks: each world's own proposal and win turn, and for a vote the full table `cand c {key} per-world win: T7 nw
...`. **The logs already carry per-world scores for every vote and the per-world proposals for every decision**, so no new
score trace is needed (votes.py parses them; `sim.py` maps each world to the candidate it proposed: 9,383 of 9,388 winning
worlds mapped). Per-world COST is not logged; spd-model added `MTG_DUEL_MODEL_TRACE` (`[mdl-w]` per-world cost lines) for
set 12, so this branch does not duplicate it. It adds the shadow census (section 3.5).

**Reuse and forecasts.** The early stop changes no forecast: each world still gets its full development forecast and the
counterfactual (addition/removal/counter) games its searches read, at full length (USER: do not cut CFs or forecast length).
A stopped decision simply never installs worlds K0..K-1, so their lazy forecasts and CFs are never played. FIT R calibration
and its carry read world 0 (always run); FcSnap / FULL_RESUME reuse operate inside a world and are untouched. A world that
ran is never re-run on escalation (its own search and every cell stay known).

**Where the stop sits.** Two points: (S1) right after stage 1 on the first K0 worlds -- if they agree, the shortcut fires
with K = K0; (S2) right after `score(0)` on K0 worlds -- the adaptive loop's test. Both are on the sequential route; the
parallel-worlds route (`MTG_DUEL_PAR_WORLDS`) sizes its lanes (and the speculative stage 1) to K before the vote, so the
levers are inert there for now (section 3.6).

## 2. Offline simulation (the key numbers)

### 2.1 Data and method
* Set9 (100 games), set10 (111), set11 (345; AB__ lever-screen games excluded): **2,973 K = 8 NC-K decisions** (1,473 votes,
  1,255 agreements, 245 all-no-win). Simplified Pick (worlds won, summed turn, index) reproduces the played candidate in
  1,383 / 1,473 votes (the rest: later keys).
* For each decision the early rule is applied to worlds 0..K0-1 (the prefix), using each world's recorded proposal and, for
  votes, the recorded per-world cells restricted to the prefix (a candidate only worlds >= K0 proposed is excluded).
* CPU: each half-turn's `[duel-turn] cpu_ms` apportioned to its NC-K decisions by search count (307 core-h attributed);
  savings by two proxies -- searches skipped, and worlds skipped (the forecast-dominated view).
* Rules: **S1 strict** (every prefix world found a win, one plan), S1 abstain (no-win prefix worlds abstain), **S2** (prefix
  vote; stop if no rival has paired P >= alpha; a rival winning the same prefix worlds counts as unresolved, `ss=1`, or is
  ignored as the K >= 8 test does, `ss=0`), idle guard (no stop on a pass / land-only agreement).

### 2.2 Agreement with the K = 8 pick (all 2,973 decisions; `sim-set9-11*.txt`)

| rule | stops | same pick as K = 8 | lose 1 world (on 8) | lose >= 2 | turn-only / land variant | NC-K CPU saved (search / world proxy) |
|---|---|---|---|---|---|---|
| **S1 K0=4 strict + idle guard** | **772 (26.0%)** | **92.7%** | 16 | 2 | 38 | **14.1% / 10.1%** |
| S1 K0=4 strict | 1,133 (38.1%) | 94.2% | 16 | 2 | 48 | 16.0% / 11.8% |
| S1 K0=4 abstain | 1,455 (48.9%) | 92.9% | 31 | 3 | 69 | 21.9% / 15.6% |
| S1+S2 K0=4 a=.20 ss=1 | 1,265 (42.5%) | 92.6% | 21 | 7 | 65 | 17.9% / 13.8% |
| S1+S2 K0=4 a=.20 ss=0 | 1,991 (67.0%) | 84.0% | 86 | 12 | 221 | 39.2% / 35.7% |
| **S1 K0=6 strict + idle guard** | **661 (22.2%)** | **98.0%** | 4 | 1 | 8 | **6.2% / 3.6%** |
| S1 K0=6 strict | 947 (31.9%) | 97.8% | 4 | 1 | 16 | 7.2% / 4.4% |

The "lose 1 world" cases have one shape: the early plan loses exactly one of worlds 4-7 (an outlier world the prefix never
saw), e.g. R13__MBurn__EE__02 seq 42 (Price of Progress + Chain Lightning `[4 5 5 4 nw 5 5 4]` vs Mountain only `[4 5 5 4 13
6 5 4]`), S11__Stompy__MBurn__01 seq 46 (Call of the Wild `[5 7 5 7 nw 7 6 5]` vs pass). That is precisely the USER's
"outlier" -- in reverse: the stop did not see the world where its plan fails. Midrange Burn holds 7 of the 18 (burn-at-face
lines that one world punishes), so Burn is the deck to watch.

Per deck (K0 = 4 strict + guard, `perdeck-k4-guard.txt`): stop rate Cyclone 6%, EE 21%, MBurn 19%, Merfolk 46%, Stompy 46%;
NC-K CPU saved Cyclone 4%, EE 16%, MBurn 9%, Merfolk 17%, Stompy 22%. Cyclone's decisions rarely agree early (its worlds
split on the combo line), so it gains least.

### 2.3 Idle guard
361 of the 1,133 S1 stops (32%) agree on the idle pass or a land-only plan. None of them loses a world at K = 8 (10 differ,
all turn-only), so the guard buys no measured quality -- it is there because of the 12-31 ruling (an idle verdict "seems
bad" and should be corroborated by more futures). It costs ~2 pp of the CPU saving (idle agreements are cheap decisions).

### 2.4 The unbiased check: split-sample (`xval-set9-11.txt`, `xval2-*.txt`)
Comparing an early pick to the K = 8 pick on all 8 worlds favours the K = 8 pick (worlds 4-7 chose it). Instead: the pick
on worlds 0..K0-1 (with its stop rule) vs the pick on worlds 0..K1-1 (no stop), both judged only on worlds K1..7, which
neither saw. Net held-out worlds per stopped decision (negative = the early pick wins fewer futures):

| K0 vs K1 (held-out) | S1 strict + guard: STOP group | ... ESCALATE group | S1+S2 ss=0 stop group |
|---|---|---|---|
| 4 vs 5 (worlds 5-7) | 772 dec, -2 worlds = **-0.09%** | 1,939 dec, -9 = -0.15% | 1,991 dec, -9 = -0.15% |
| 4 vs 6 (worlds 6-7) | 772 dec, -1 = **-0.06%** | -8 = -0.21% | -3 = -0.08% |
| 4 vs 7 (world 7) | 772 dec, -2 = **-0.26%** | -7 = -0.36% | -7 = -0.35% |
| 3 vs 5 (worlds 5-7) | 875 dec, -13 = -0.50% | -27 = -0.49% | -34 = -0.53% |
| 2 vs 4 (worlds 4-7), S1 strict no guard | 1,572 dec, -37 = -0.59% | | -124 = -1.33% |

Reading: the value of the worlds the stop skips falls fast with K0 (K0 = 2: -0.6%, 3: -0.4 to -0.5%, 4: -0.06 to -0.26%);
at K0 = 4 the stop group loses less per decision than the escalate group, so the agreement test picks the decisions where
more worlds matter least. With only 1-3 held-out worlds the counts are small (the net is 1-2 worlds over 772 decisions), so
these bound the cost rather than measure it precisely. S2 without the same-set block (ss=0) stops two thirds of decisions
and loses as much per decision as the escalate group (no discrimination): on 4 worlds two plans that win the same worlds --
often none -- carry no evidence (e.g. AB__vADK__Cyclone__Stompy__00 seq 10: pass `[nw nw nw nw]` vs Island + Ponder `[nw nw
nw nw]` on the prefix; Ponder wins worlds 5, 7, 9 later). Hence `EarlyVoteReliable` treats such a rival as unresolved.

**Held-out on recorded K > 8 votes** (`heldout-vADK.txt`): set11's `AB__vADK` arm escalated 48 decisions to 12/16 worlds, so
worlds 8..K-1 are true held-out for them (a biased sample: the close votes). S1 K0 = 4 stops 4 of these 48; 1 of them
(AB__vADK__Stompy__Merfolk__01 seq 14, Forest + 2 Mystic + Worldly Tutor vs the 2-Mystic line, identical on worlds 0-3)
loses 5 of the 8 held-out worlds -- the one clear case where a 4-world agreement was wrong. S1 at K0 = 6 stops none of them.

### 2.5 Where the CPU is (why the saving is ~14%, not more)
NC-K decisions by kind (set9-11, CPU apportioned as 2.1): votes 1,473 = **82.9%** of NC-K CPU (mean 622 s, p50 247 s, p90
1,271 s); agreements 1,248 = 16.7% (mean 148 s, p50 26 s, p90 247 s); all-no-win 245 = 0.5%. An early stop halves an
agreement (8 -> 4 worlds) and skips the whole vote of the rare split-late decision; the expensive votes start with a split
prefix and so never stop under S1. Per move: a stopped agreement goes from ~26 s to ~13 s median (single thread); the p90
move is a vote and is unchanged.

### 2.6 The escalation side at K = 8
The paired test (`MTG_NCK_ADAPT_PAIRED`, alpha 0.20) would escalate **20.5%** of decisions (608 / 2,973; 24.2% at 0.10, 2.5%
at 0.30), matching idea-worlds' 21.1%. Value: on the 29 recorded vADK escalations where the 8-world test fires and 16 worlds
exist, the pick over 12 worlds equals the 8-world pick in 27; the 2 that change are equal on held-out worlds 12-15. With
the KAB A/B (EE 74 / 72 / 76 wins of 191 at K = 8 / 12 / 16), there is still **no measured win from more than 8 worlds**,
at 1.5-2.1x CPU on the escalated (already expensive) decisions. The reviews' game-deciding world errors are mostly forecast
BIAS (all worlds wrong the same way; duel-idea-worlds 2.1), which more worlds cannot fix.

### 2.7 Cross-check with spd-model (independent, `docs/design/duel-spd-model.md` on wip/spd-model d8ee9725c3)
spd-model measured the same gate on a larger pool (6,497 K = 8 decisions: set9, abd1, set10, set11, winprob_int12): "first 4
agree" fires on 33%, is the exact K = 8 pick in 93.1%, the same worlds-won / spells in 98.1%, and saves ~13.6% of decision
CPU (exact per-world cost). Mine on set9-11 (strict, no guard): 38%, 94.2%, ~98.4% win-equal, 16.0% / 11.8% by proxy -- the
same picture; use theirs as the reference numbers (exact cost, larger pool). Their per-deck gate (m = 4 for EE and Cyclone, 5
for Stompy and Merfolk, 6 for MBurn) held out at 94.6% exact / 98.6% same outcome / 12.6% CPU, and they also flag MBurn as the
unsafe deck (91.9% at m = 4), matching my 7 of 18 world-losing stops. Their reading of the disagreements ("mostly a later world
discovering a new better plan") is the same outlier shape as 2.2. So a per-deck K0 is worth an arm: today it can be set per job
with `MTG_NCK_EARLY_K6` on the MBurn side's jobs (K0 = 6) and off elsewhere (K0 = 4); a 5 needs `MTG_NCK_EARLY_K0=5` for a
whole batch. A provider-level per-deck K0 (DecisionProvider hook) is the clean version if the A/B supports it.
Trace reconciliation: spd-model's `MTG_DUEL_MODEL_TRACE` (`src/duel/DuelModelTrace.h` + AIEngine hooks) logs exact per-world
cost and plan hashes; this branch adds no per-world trace. Its `[nc-k]   early-census` line is a decision-level verdict (what
S1 would do, and whether the played plan is the prefix plan) and does not overlap. Both branches touch AIEngine.cpp around
stage 1 of the NC-K vote: merge by hand at integration (my change turns the stage-1 loop body into the lambda `s1_world`;
their per-world hooks inside that body move into the lambda unchanged).

## 3. Design and code (all DEFAULT OFF)

### 3.1 The ladder
`K0 (4, or 6 with MTG_NCK_EARLY_K6) --agree--> stop` / `--split--> floor K (8) --[ADAPT_K: no reliable consensus]--> 12 --> 16`.
* **S1, `MTG_NCK_EARLY`** (heurarm `NCK_EARLY`): stage 1 runs worlds 1..K0-1 after world 0. `nck::EarlyAgree`: each of the
  K0 worlds found a win inside max_turns and all propose the same key -> K = K0, and the existing all-agree shortcut plays
  world 0's line (replay note: "all 4 worlds proposed the same plan ... (scaling futures: stopped at 4 of 8 worlds)").
  Otherwise worlds K0..K-1 run their stage-1 searches now and the decision proceeds exactly as today. A no-win prefix world
  does not abstain (with 4 worlds it is evidence of a split).
* **Idle guard, `MTG_NCK_EARLY_IDLE_GUARD`** (default ON with the lever): an agreement whose plan is the idle pass or a
  land-only plan (`nck::IdleShape != 0`) never stops -> the floor's worlds run and the full vote machinery (idle yields, hold
  hints) decides. This is the "seems bad" trigger at the early point; after the floor, `MTG_NCK_ADAPT_SUSPECT` (built) is
  the same trigger for 8 -> 12 -> 16.
* **S2, `MTG_NCK_EARLY_VOTE`** (heurarm `NCK_EARLY_VOTE`): a prefix with >= 2 distinct proposals votes on K0 worlds; the
  adaptive loop then adds the floor's worlds in ONE step (`nck::EarlyNextK`) unless `nck::EarlyVoteReliable` (paired test at
  `MTG_NCK_ADAPT_ALPHA_PCT`, a same-worlds rival unresolved) holds and no suspect trigger fires. A reliable prefix vote stops
  (completeness rounds, re-scores and the pick run on K0 worlds; the completeness pool is K0 budgets). Any other prefix
  (one proposal with a no-win world, all no-win) runs the floor's stage 1 first.
* **Escalation beyond the floor:** unchanged (`MTG_NCK_ADAPT_K`, `_PAIRED`, `_SUSPECT`, `_KMAX`, `_STEP`, `_COST_PCT`); the
  cost bound's base is re-taken when the floor is reached, so the floor step is never cost-blocked.
* **Super-majority** (`MTG_NCK_SUPERMAJ`) never fires on a prefix (it needs K-1 of the floor's worlds).

### 3.2 Reuse (lossless)
Nothing already searched is redone: S1's extension appends worlds K0..K-1 to the same `views/lines/depths/own` vectors; S2's
escalation is the adaptive loop, which keeps every known cell and scores only unknown ones (new worlds x all candidates,
new candidates x all worlds) and restarts the sound bound. World order is the fixed deterministic sequence, so the extended
decision sees exactly today's K worlds.

### 3.3 Files
* `src/ai/NcK.h`: `EarlyOn`, `EarlyVoteOn`, `EarlyIdleGuardOn`, `EarlyK0`, `EarlyStart`, `EarlyAgree`, `EarlyDistinct`,
  `EarlyVoteReliable`, `EarlyNextK` (after `AdaptStepAffordable`).
* `src/ai/HeuristicArm.h`: slots `NCK_EARLY`, `NCK_EARLY_VOTE`, `NCK_EARLY_K6` (appended; names in `kNames`).
* `src/ai/AIEngine.cpp` (the NC-K vote): stage 1's loop body became the lambda `s1_world`, run on 1..k_s1-1, then the early
  decision block; the super-majority gate (`K >= k_floor`); the adaptive loop's condition (`adapt_more`) and step
  (`EarlyNextK`); the replay note; log lines `[nc-k]   early` (lever on) and `[nc-k]   early-census` (census on).
* `test/unit/test_spd_adaptk.cpp` (+ `CMakeLists.txt`): defaults, clamping, agreement, the prefix property, distinct
  count, reliability (same-worlds rival, both-no-win, 2-0 vs 1-0, three candidates, determinism), the ladder (4 -> 8 ->
  12 -> 16, cap, identity with the lever off: `EarlyNextK(K, 0, cap, s) == min(cap, K + s)` for every K < cap).
* `logs/duel/ideas/adaptk/sim.py` and its outputs (the analysis; re-runnable on set 12 traces in seconds).

### 3.4 Identity with the levers off
`early_on` false -> `k_s1 = K`, the loop runs 1..K-1 as before, the early block is skipped, `early_floor = 0`; the adaptive
loop's condition evaluates the same terms in the same order (`EarlyNextK(K, 0, cap, step) == min(cap, K + step)`, unit
tested) and `suspect()`'s side effects are unchanged; the super-majority gate adds `K >= k_floor`, always true off. Logs:
the two new lines print only with their flags. Byte-identical digests expected (check in the integration smoke).

### 3.5 Shadow census (`MTG_NCK_EARLY_CENSUS`, log only)
With the lever OFF, each K-world decision prints `[nc-k]   early-census ... k0=4 K=8 would=stop|idle|split same=0|1 voted=0|1`:
what S1 would have done and whether the played plan is the prefix plan. Turn it on in set 12 to get section 2.2's S1 rows
from the live binary at no cost; with spd-model's `[mdl-w]` per-world cost lines it gives the exact CPU saving.

### 3.6 Not built (design)
* **Parallel-worlds route (human play).** The lanes and the speculative stage 1 are sized to K before the vote. To apply the
  early stop there: post worlds 1..K0-1 first (wave 1), decide, then post K0..K-1 (wave 2) only on a split. Wall cost: on
  >= 8 lanes an agreeing decision saves CPU but not wall (the 8 worlds run side by side anyway), and a split pays one extra
  world-time of wall; on the USER's 12-thread laptop with the 4-slot human route it saves both. A per-route choice for the
  viewer; not needed for the batch.
* **Budget-staged variant.** If the USER wants the early stop inert at an unlimited budget (the completeness-at-large-budget
  invariant), `EarlyStart` can return K when the decision budget is unlimited -- then it is a budget re-price, not a prune.
  Default taken: it applies at every budget (it is a world-count rule the USER proposed, not a budget cut); Q2.
* **Window decisions** (FoV / Vial / burn responses) score on `fov_window_k` seeds; the same ladder could apply there
  (idea-worlds B2). Out of scope here.

## 4. Validation plan

1. **Integration smoke + units**: levers off -> byte-identical digests; `test_spd_adaptk.cpp`.
2. **Repros** (set9-11 manifests, `stop_after_round` at the decision's round, lever on vs off, compare the replay notes):
   * stops, same play: any `NC-K: all 8 worlds proposed the same plan` decision whose worlds 0-3 win (e.g. set11
     S11__Stompy__Merfolk__01 T1 side A) -> lever on logs `why=agree K=4`, the same play, fewer `fc_read` in `[duel-turn]`.
   * stops, different play (the risk case): R13__MBurn__EE__02 seq 42, S11__Stompy__MBurn__01 seq 46 (set9 / set11) -> lever
     on plays the prefix plan; note it. AB__vADK__Stompy__Merfolk__01 seq 14 (set11) is the held-out loser.
   * idle guard: S11__EE__Merfolk__01 seq 78 shape (4 worlds agree on a land-only plan) -> `why=idle`, K = 8.
   * identity of worlds: on a `why=split` decision, the `[nc-k]   own k=0..3` lines (MTG_NCK_TRACE) equal the lever-off run's.
3. **A/B (one pooled batch, per-job flags, fresh held-out deals, the 20 ordered small-set pairings, both seats)**:
   control (K = 8) | `MTG_NCK_EARLY` (K0 4) | `MTG_NCK_EARLY` + `MTG_NCK_EARLY_K6` | `MTG_NCK_EARLY` + `MTG_NCK_EARLY_VOTE` |
   for the escalation side `MTG_NCK_EARLY` + `MTG_NCK_ADAPT_K` + `MTG_NCK_ADAPT_PAIRED` with `MTG_NCK_ADAPT_KMAX=12` (env, all
   arms) -- the combined ladder 4 -> 8 -> 12. ~200 paired duels per arm. Report win % per deck (paired CI), CPU per move
   (median / p90 / max, `[duel-turn] cpu_ms`), the `[nc-k]   early` why-census and final-K distribution, `fc_read` per turn.
   Add a per-deck arm (spd-model's m: K0 = 6 on MBurn via `MTG_NCK_EARLY_K6` on its jobs, K0 = 4 elsewhere).
   Expected: win % within noise (the split-sample bound is ~0.1-0.3% of a world per stopped decision), NC-K CPU -10 to -16%
   on the K0 = 4 arm, more on Stompy / Merfolk, almost none on Cyclone.
4. **Large-budget (DPE) check**: on the A/B's changed games, the first diverging decision at `--depth 8 --budget-ms 0`
   (or DPE) with the lever on and off: does the K = 8 vote at a large budget play the prefix plan? A loss there that a
   non-clairvoyant player would avoid is a defect to root-cause (12-22 ruling), e.g. an outlier world that reflects a real
   punisher in the opponent's list -> a confounder that disables the stop for that decision.
5. **CPU vs the 5 s / 10 s targets**: report per-move CPU percentiles per arm; S1 moves the median agreement move by ~2x
   and leaves the vote moves (p50 247 s, p90 1,271 s single-threaded) unchanged -- so the target still depends on the
   prune and reuse work.

## 5. Risks
* **An outlier world can be a real threat** (the Burn cases: one world where the opponent stabilises). Four agreeing worlds
  miss a 1-in-8 punisher about half the time. The guard for that is not more worlds but a confounder check (the opponent's
  list holds a card that punishes the plan) -- the same "reopen on confounders" pattern as the prunes; not built.
* The estimates rest on recorded traces from older binaries (set9 especially); the live census (3.5) re-measures.
* Fewer worlds read also changes the `FIT R carry` and cache warm-up of later decisions in the half-turn only through what
  is not played (no state is shared across decisions beyond caches); expect tiny budget-side drift on stopped decisions.
* The parallel-worlds route is unchanged (3.6); the viewer sees no speed-up until wave staging is built.

## 6. Questions for the USER
1. **Is an early stop at 4 agreeing worlds acceptable at this quality bar?** On 2,973 recorded decisions the rule (the first
   4 worlds each find a win with the same play; never on a pass / land-only agreement) fires on 26%, plays the K = 8 play
   93% of the time and a play winning the same number of futures ~98%, and the unbiased check puts its cost at about 0.1-0.3%
   of one future's win chance per stopped decision. It saves ~14% of the vote CPU (Stompy / Merfolk ~20%, Cyclone ~4%),
   because agreements are the cheap decisions. K0 = 6 is safer (98% same play) but saves ~6%. **Default taken: build both,
   A/B K0 = 4 and K0 = 6 against K = 8; nothing adopted until you see the A/B.**
2. **Should the early stop also apply at an unlimited budget?** As built it does (it is a world-count rule, not a budget
   cut), so a large-budget recovery check runs with the lever on. The alternative makes it a pure budget re-price (at an
   unlimited budget every decision uses all 8 worlds). **Default taken: every budget.**
3. **Escalation to 12 / 16 still shows no value** (27 of 29 recorded escalations kept the same play; the 2 changes were
   equal on held-out futures; the K A/B found no win-rate gain), at 1.5-2x CPU on the already-slow decisions. Do you want the
   escalation side in the A/B at all now, or only after the forecast-bias fixes (most game-deciding world errors are all 8
   worlds wrong the same way)? **Default taken: one arm, ladder 4 -> 8 -> 12, paired test, KMAX 12.**
