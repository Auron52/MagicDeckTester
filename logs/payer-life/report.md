# Payer life-cost ranking (DOMINATED-LIFE), 2026-12-27

Branch `wip/payer-life-20261227` (base `2c4e0f781`, `HEAD:src` 66510f31 = the census1227 binary's source).
Lever: `MTG_LINE_PAYER_LIFE` (default ON, per-job heurarm slot `LINE_PAYER_LIFE`); beyond-horizon rollouts
`MTG_LINE_PAYER_LIFE_ROLLOUT` (default OFF, mirroring the attack release's 2026-12-26 ruling). Diagnostics:
`MTG_LINE_PAYER_LIFE_STATS=1`, `MTG_LINE_PAYER_LIFE_TRACE=1`, `MTG_LINE_PAYER_LIFE_ALWAYS=1`.

## 1. Classification of the 12-27 census DOMINATED-LIFE flags

10,492 flags, 67 distinct decisions (seed x gi x turn x phase x plan).

| deck | decisions | flags | mechanism | side |
|---|---:|---:|---|---|
| Melira Pod | 17 | 10,064 | Caves of Koilos / Llanowar Wastes coloured mode taken over a painless mana creature (Birds / Hierarch) or the land's own painless {C}; per-cast and cross-cast. One (gi2 T3) is a sac-victim case: Hierarch sacrificed to Carrion Feeder untapped | payer |
| Eldrazi Displacer Flicker | 18 | 241 | Brushland / Adarkar Wastes / Yavimaya Coast coloured mode while the {C} mode plus the land Aura's mana (Wild Growth, Fertile Ground, Trace of Abundance, Utopia Sprawl/Overgrowth) pays; some Aether Hub energy | payer |
| Selesnya Lifegain | 16 | 50 | Brushland / Horizon Canopy over elf dorks; multi-cast lines paid by the joint prepay (see 2.3) | payer |
| Landfall Elementals | 2 | 56 | Fiery Islet over Smokebraider | payer |
| Maze's End | 2 | 14 | Thran Portal | payer |
| Gods | 1 | 3 | City of Brass | payer |
| Coin Flip | 1 | 1 | Shivan Reef | payer |
| Treasure Hunt | 1 | 3 | Fiery Islet | payer |
| Creature Giving | 5 | 30 | NOT pain: Forbidden Orchard tapped after Soul/Essence Warden is out gains life from the opponent's Spirit token; the "more life" line taps the Orchard before the Warden. Payment ORDER vs a lifegain trigger, not a life cost | payer (not addressed: the release triggers on pain) |
| Blood Sun | 3 | 24 | Blood Sun removes City of Brass's ping; the life difference comes from Grim Tutor (3 life) / Fastbond land-play pings, i.e. from land plays, not payment | oracle-side attribution (suspected) |
| Keep Mana | 1 | 6 | No painful source in the deck; the +2 is a Breeding Pool shock replay via Simic Growth Chamber bounce | oracle-side (non-payment life) |

Payer-side, pain: 58 decisions / 10,432 flags. Payer-side, lifegain order: 5 / 30. Oracle-side: 4 / 30.

## 2. The fix (one place: the life release around the line payer)

### 2.1 Shape

`ApplyPlanDirectLifePay` (TurnSolver.cpp, "THE LIFE RELEASE") wraps the line payer's restart loop
(`ApplyPlanDirectLinePay`) the way the attack release does, and ApplyPlanDirect calls it for the payer's own line
and for the attack release's held re-apply alike. After the payer's own line:

1. If no life was paid for mana (`lifepay::t_pain` did not move), or no pick had a cheaper alternative
   (`lifepay::t_alt` did not move), it is done. Otherwise, unless a hidden event happened during the apply
   (`linepay::NcRechoiceAllowed`: *"make the tricky payment decision before we reveal the new cards"*) or the line
   stopped at a breakpoint, it re-applies the SAME plan from entry under `lifepay`'s hold.
2. Under the hold, payment ranks life first among the candidates it already has; nothing else changes:
   * the per-pip greedy (`TapForCostDirect`, ManaPayment.cpp) compares the candidate's life cost before its rank
     (Ancient Tomb on a generic pip, a painland's coloured mode, a filter fed by a painful source);
   * the joint solve (`TapForCostBacktrack`, SpellEffects.cpp), which pays a multi-cast line's prepay, widens its
     existing painless-first pass into a MINIMUM-PAIN solve: when the painless pass fails, the painful sources are
     allowed back in allow-sets of ascending total pain (at most 8 sources, 255 sets), so the first payable set is
     the least life any assignment pays; colourless-only pain (the Tomb) is withheld too under the hold;
   * a second held pass, only when the first bought no life and the plan pays two or more casts, declines the joint
     prepay so the casts pay one at a time in the plan's order (a mana creature the line casts, or a scaled dork it
     grows, then pays a later cast). Same plan, same order: no cast-order enumeration.
3. The held line replaces the payer's own only when it realises the plan IDENTICALLY (everything equal except our
   tapped/flex state, a vanishing float and our life) at STRICTLY more life, and either
   * it leaves untapped everything the payer's line left untapped (dominance), or
   * goldfish only (never under `triad_rules_observable`: in 1v1 an untapped source is an instant-speed option the
     goldfish model cannot price), the trade costs nothing the rest of the turn uses: pre-combat, combat
     (`SimulateCombat` on both boards: same damage, same won state), the end-step ping sweep, and main 2 (an
     untapped superset after combat, or no land drop open with a land in hand and the main-2 plan menu a superset).
   Otherwise the payer's own line is restored (output channels included).

Rules kept: life is a tie-break after feasibility (the payer's own line is computed first and a held line that drops
or changes anything is refused, so no cast is ever lost for life); the mana system adds no search branch (the hold
re-pays one plan the search already chose); no cast-order enumeration; nothing runs inside the search window except
the payer's own deterministic payment; armed boards (Prevent Damage's `dmgev` policy) and the mana oracle's own
applies are untouched; beyond-horizon rollouts are OFF by default (`MTG_LINE_PAYER_LIFE_ROLLOUT`).

Byte identity: with `MTG_LINE_PAYER_LIFE=0` the new binary's digests equal the base binary's (5 decks, 28 games,
seed 9790001: Fungus, Selesnya, Melira Pod, CMC Burn, Vampires, all identical). Every new path is under the hold,
and the counters it reads are never read by a payment.

### 2.2 Unit tests (`test/unit/test_line_payer_life.cpp`, 7 cases)

* Fungus 1065 T4: Saproling Migration paid with Forests, the Tomb stays up (life 20); off arm: Tomb pays (18).
* Fungus 1035 T4: Beastmaster Ascension paid with three Forests.
* The Tomb MUST pay: Tomb + 2 Forests, {Migration, Llanowar Elves}: both arms tap everything at life 18 (the later
  green pip needs the Forest; nothing is dropped).
* Melira Pod 7310003 gi2 T2: Carrion Feeder's {B} from Birds of Paradise instead of Llanowar Wastes (life 19, a
  trade the turn does not miss); with Ignoble Hierarch the trade costs exalted damage and the payer's line stands.
* Melira Pod: Feeder + Melira in one plan pay painlessly in both arms.
* A lone painful source still pays.
* A two-cast joint solve (Tomb first in battlefield order, three Forests) pays with Forests and leaves the Tomb up.

### 2.3 Bugs found on the way

* The joint prepay ignored the greedy hold entirely (multi-cast lines never improved): fixed by the minimum-pain
  solve and the no-batch pass above.
* The identity test compared the float's prepay booking record (`prepay_wild_true`) even when the float vanishes:
  a line that over-produced (the Tomb's second {C}) never matched the held line. Masked with the float.

## 3. Census (census1227 corpus, seed 7310001; light 40 games at 32 threads, heavy 20 games at 20 threads)

Binary `mtg.new5` = commit `2f494c158` (the pain-floor commit `553afc5e9` only removes re-applies whose joint solve is
provably minimal, so it cannot close fewer flags by construction except through pass 1; its own census
`payerlife3-*` was still queued on the bigrun lock at handoff -- see logs/payer-life/handoff.md). Base =
census1227 (same `HEAD:src` 66510f31). Comparisons: `data/census5-{light,heavy}-cmp.txt`.
Heavy ran at 20 threads because 32 threads aborted on the per-process RSS cap with the oracle on (memory exception,
same setting as the base census).

| deck | DOMINATED-LIFE flags base -> new | decisions base -> new |
|---|---:|---:|
| Melira Pod | 10,064 -> 1,782 | 17 -> 13 |
| Landfall Elementals | 56 -> 2 | 2 -> 1 |
| Selesnya Lifegain | 50 -> 31 | 16 -> 10 |
| Eldrazi Displacer Flicker | 241 -> 228 | 18 -> 17 |
| Blood Sun / Maze / Coin Flip / Gods / Treasure Hunt / Creature Giving / Keep Mana | unchanged | unchanged |
| **total** | **10,492 -> 2,124 (-80%)** | **67 -> 55** |

**Previously-correct verdicts broken: 0.** No flag of any class opened on a plan that was clean in the base. The
new DOMINATED-LAND flags (Melira 556 -> 683) are all on plans that were already LAND-flagged (1,634) or were
LIFE-flagged in the base (162): the life is now right and the plan's residual land dominance shows. Fungus
DOMINATED-LAND 4 -> 2, LFE 398 -> 372.

What is left, by mechanism:
* **Selesnya (10 decisions):** scaled dorks (Elvish Archdruid, Priest of Titania) tapped AFTER the line's elves
  resolve; the oracle realises the casts in a different order than the plan lists them (e.g. 7310009 gi8: Archdruid
  first, then Heroes' Reunion off the grown Archdruid). That is a cast-order choice, out of bounds ("no cast-order
  enumeration"). One (7310035 gi34 T4/T5, {Feed the Clan, Elvish Archdruid}) taps the same sources with Brushland's
  coloured mode where {C} would do -- not yet root-caused (the joint solve with a scaled Priest; open).
* **EDF (17):** painland {C} + a land Aura's mana (Wild Growth / Fertile Ground / Trace / Utopia Sprawl) -- barely
  moved; mechanism in the joint solve's painless pass with an enchanted painland host is the suspect (open).
* **Melira (13 decisions, 1,782 flags):** not classified further in this pass.
* Creature Giving (Orchard lifegain order), Blood Sun and Keep Mana (oracle-side) as in section 1.

### 3.1 Census on the final binaries (2026-12-27 evening)

* `mtg.new6` (pain floor, `553afc5e9`; run6, `logs/mana_oracle/payerlife3-{light,heavy}`): identical to `mtg.new5` but
  for one Selesnya flag. Heavy DOMINATED-LIFE 10,361 -> 2,012 (EDF 241 -> 228, LFE 56 -> 2, Melira 10,064 -> 1,782,
  same as payerlife2); light (Selesnya) 50 -> 32 (payerlife2: 31). Decisions 37 -> 31 heavy, 16 -> 10 light, **0
  opened**. Melira DOMINATED-LAND 556 -> 693 (payerlife2 683): every opened LAND flag sits on a plan that was LIFE- or
  LAND-flagged in the base. The pain floor closes nothing more and nothing less, as designed.
* `mtg.memo2` (`854f7fbcb`: memo + realised-pain trigger + the third held pass, section 8; run7,
  `logs/mana_oracle/payerlife4-{light,heavy}`), against run6: Selesnya 32 -> 27 (decisions 10 -> 7: 7310035 gi34 T4/T5
  and 7310009 gi8 T3 closed), Melira 1,782 -> 1,375 (decisions 13 -> 11), EDF / Fungus / LFE unchanged; **0
  DOMINATED-LIFE opened**. The one LAND flag opened (Melira 7310014 gi13 T5, Ranger + sac outlet) is on a plan whose
  two LIFE flags fell to one: its life is now right and its land dominance shows. EDF UNMODELED +-1 is run-to-run
  jitter (run6 vs payerlife2 moved it too with no EDF-relevant change).
* **Cumulative on these decks: 10,411 -> 1,632 DOMINATED-LIFE (-84%); all decks 10,492 -> 1,713 (the other decks unchanged).**

## 4. Play A/B (held-out seed 9740001, each deck's shipped play settings, Release, `MTG_PGO=0`, one pooled batch,
both arms interleaved per job via the heurarm slot)

`mtg.new5`, 23 pain decks, 300 games (7 movers) / 200 (rest), 32 threads, 5,300 games per arm
(`data/ab5-compare.txt`): **1 faster (Melira Pod), 0 slower, net -1 turn; every deck net <= 0.** Digests moved
only in CMC Burn, Fungus, Melira Pod and Selesnya. Work units +0.74%, CPU +1.22% overall, but per deck:
Selesnya +20.1%, CMC Burn +18.3%, Fungus +15.4%, Melira +5.7%, EDF +4.3%, others within +-3%.

`mtg.new6` (pain floor, `553afc5e9`), the 8 decks that move, 2,200 games per arm, 16 threads, run OUTSIDE the
bigrun lock while another agent's census was in its long tail (load 15/32, 17 GB free -- exception recorded)
(`data/ab6-compare.txt`): identical win turns (1 faster, 0 slower, net -1); CPU Selesnya +28.8%, CMC Burn +18.6%,
Fungus +12.3%, EDF +8.0%, Melira +5.9%, LFE +4.5% (16-thread contended run; the floor did not visibly cut CPU:
the Tomb decks have floor 0 by construction, and Selesnya's armed releases are mostly greedy-pip triggers).

Slower games: none in either A/B, so the `--depth 8 --budget-ms 0` recovery check had nothing to run.

Verdict on the bar: play bar met (no slower game, every deck net <= 0), byte-identical with the lever off. Default
left ON. **The CPU cost (+12..29% on Selesnya / CMC Burn / Fungus) is the open item** (section 5).

## 7. CPU: the verdict cache (built, measured exact, measured dead, deleted)

Parent decision 2026-12-27: memoise the release verdict so the search's repeated boards do not re-pay; exact only.

**Built** (`854f7fbcb`, ACCEPT storage widened in the `mtg.memo3` build): an armed release keyed on the entry board,
the plan (breakpoint / scheduling tags normalised, as the attack release's memo), the payer's end board and the context
(pre/post combat, rollout, output channels, work mute, put-back request, an enclosing attack hold and its order,
PayContextDigest) took the recorded verdict: STAND (the payer's line, already in `state`) or ACCEPT (the held end board,
outputs as at entry plus the dropped-cast delta), replaying the held passes' counted work; nothing stored when the passes
read the budget; per-thread ring of 512, cleared per game.

**Exact:** `MTG_LINE_PAYER_LIFE_MEMO_VERIFY` (every hit recomputed) v_bad = 0 on 20 games each of Selesnya, Fungus, CMC
Burn, Melira, EDF (21,047 verified hits with ACCEPT storage on Melira / Selesnya / CMC); side by side, play digests
identical in 120/120 chunks (`mtg.memo2`) and 75/75 (`mtg.memo3`), 1,200 + 750 games per arm.

**Hit rate** (armed releases answered from the cache, 20-game stats): Selesnya 14%, Fungus 12%, CMC Burn 30-31%,
Melira 11% (STAND only) / 19% (with ACCEPT), EDF 5%. The search rarely revisits the same (board, plan, payer's line)
with a pained payment.

**Side-by-side CPU** (one pooled batch per binary, the arms interleaved per 10-game chunk on identical games, 2 threads in
the small-job lane; held-out seed 9740001+chunk; `data/sbs-compare.txt`, `data/sbs2-compare.txt`). The box was heavily
loaded (load 30-38) throughout, so absolute seconds differ between the two runs; arms inside one run share the load.
Noise floor: the `memo` and `both` arms play identical games with near-identical work and differ by up to 5% CPU.

| deck (games/arm) | off | release as committed | + memo | + memo + realised-pain trigger | final (+ third pass) |
|---|---:|---:|---:|---:|---:|
| Selesnya (300) | 74.2 s | +28.8% | +32.6% | +35.3% | +42.3% |
| CMC Burn (300) | 42.1 s | +31.5% | +42.6% | +47.3% | +43.6% |
| Fungus (300) | 42.2 s | +27.0% | +27.3% | +25.0% | +20.0% |
| Melira Pod (150) | 277.0 s | +9.8% | +3.3% | +9.0% | +15.6% |
| EDF (150) | 84.1 s | +5.2% | +5.4% | +4.4% | +3.5% |

ACCEPT storage (`mtg.memo3`, memo vs uncached, 300/300/150 games): Selesnya +1.6%, CMC Burn +2.6%, Melira -0.2%.

**Verdict:** the cache is exact and saves nothing measurable: at a 5-31% hit rate its own cost (two board hashes, the
context digest, two board copies per stored verdict) matches what the hits save. Deleted (`9b8328d0c`; an agent's own
dead lever). The realised-pain trigger (a greedy attempt it rolls back takes its `t_pain` / `t_alt` bumps back) is
play-identical and kept unconditional; it removes the arms that a rolled-back trial tap caused (EDF -4.5% armed, the
other decks 0) -- that is all the "trial taps" hypothesis was worth. The pain floor (`553afc5e9`) did not cut CPU for
the reason recorded in section 4: the Tomb decks have floor 0 by construction and Selesnya's armed releases come from
greedy-pip signals, which the floor does not gate.

**Final binary** (`9b8328d0c`: no cache, realised-pain trigger unconditional, third pass ON): play digests identical to
`mtg.memo2`'s default config on the 20-game sets of all five decks, with identical accepts and life saved (Melira
30,264 accepts, 1,470 from the third pass).

**Where the release's CPU goes**, so the next cut is aimed right: per armed release one extra full apply (two when the
no-batch pass runs, three with the third pass) plus, on a trade, two SimulateCombat runs and two main-2 plan menus.
Armed share of scans is the lever: Selesnya 20,615 armed / 29,772 pained in 20 games; ~57% of armed re-make the
payer's line ("same"). An exact predictor of "same" would be the next cut; I have none yet.

## 8. The third held pass (`MTG_LINE_PAYER_LIFE_PASS2`, default ON, `854f7fbcb`)

Root causes (traced with `MTG_TAPDBG=1` + the release trace; repro outputs `build/scratch/mana_oracle/plinv-*`):

* **Selesnya 7310035 gi34 T4/T5, {Feed the Clan, Elvish Archdruid}** on Brushland, Blighted Steppe, Priest of Titania
  (2 Elves) and Llanowar Elves (exactly 5 mana). The whole-turn prepay's joint solve pays it painlessly, but
  BatchPrepayMainCasts declines it (`PP_SCALER_GROWN`: a flat body and the fed Priest both tapped, the board without
  the Priest short) in the payer's line AND in both held passes. Per cast the line realises Archdruid first, and
  whichever way the greedy pays it, Feed the Clan's {G} is left to Brushland's painful mode (life 27 in both lines).
* **Melira Pod 7310014 gi13 T5 (1,122 flags) and 9 more decisions**: Chord of Calling's {X} declines the joint prepay
  (`PP_XSPELL`) and Pod pays per activation, so every cast goes through the per-pip greedy. Under the hold every
  generic-pip candidate has lp 0, and the rank puts Branchloft's {G} ahead of a painland's free {C}; a later coloured
  pip then has only Llanowar Wastes' painful {G}. The oracle's payment follows the engine's own realised cast order
  (Ranger <- LW {C}, LW {C}, Birds {W}, Caves {C}; Chord <- Branchloft {G}, Hierarch, Branchloft {G}): an allocation, not
  an order.

The pass: only when passes 0 and 1 bought no life (re-made the line or no more life) and the hold met a place where it
acts (`lifepay::t_p2sig`: a scaler-grown decline under the hold, or a generic pip paid by a painless coloured source
while an lp-0 painland {C} or {C}-only source could pay it), the plan is re-paid once more with the decline skipped
(`lifepay::Pass2`) and, on generic pips, a painland's {C} or a {C}-only direct source ranked right after lp. Same plan,
same order, an order never a filter; LifeRelBetter decides, so nothing a pass 0 accepted can be lost (pass 2 runs only
after a non-accept). Census: Selesnya 32 -> 27, Melira 1,782 -> 1,375, 0 opened (section 3.1). Stats (20 games):
Melira accepts +4% (29,054 -> 30,264; `accepted_pass2` 1,470), play digests unchanged in every deck measured (20-game
stats sets and the 1,200-game side-by-side's `final` arm: avg win turns identical on all five decks).

## 9. What is left (classified 2026-12-27 from traces of `mtg.new6`; repro outputs `build/scratch/mana_oracle/plinv-*`)

| deck | decisions | mechanism | side / proposal |
|---|---:|---|---|
| EDF | 6 | **Aura pip (A)**: a painland enchanted by a land Aura taps its coloured mode although {C} + the Aura's mana pays. `PainlessAuraPipColor` (ManaPayment.cpp) is too strict: it counts an any-colour Aura unit (Trace of Abundance) as a spare that would float, `k` ignores any-colour units, and with no generic pip it refuses because {C} would float. The greedy then has no lp-0 candidate, so the release logs `no_alt` and never arms | payer, exact: count only fixed-colour units as floating spares, let wild units cover the pip; under the hold return {C} even when it floats (the vanishing-float identity test decides) and bump `t_alt` at that pick |
| EDF | 11 | **Tap-ahead (T)**: Cloud of Faeries / Peregrine Drake untap lines. `EtbUntapTapAheadIntoFloat` banks the wrong colour because `ReservedColorsStillCovered` (SpellEffects.h) counts a painland's painful colour as cover, so Cloud's {U} later costs life; `no_alt` again | payer, exact: a painland twin of `MTG_TAPAHEAD_ENERGY_COVER` (a damaging colour is not free cover; its Aura bonus still is) -- default-on like the energy precedent, or hold-only with a `t_alt` bump |
| Melira | ~8 | generic-pip allocation (G) not yet closed by pass 2 (e.g. lines where the {C} candidate is a creature-band source, or the pass-2 signal never fired because pass 0 already changed the line) | payer; next step: trace the remaining 7310014 gi13 / 7310005 gi4 lines on `mtg.memo2` |
| Melira | 2 | **sac victim (S)**: Birds / Hierarch sacrificed (Carrion Feeder, Birthing Pod) untapped while a painland paid; one also pays Pod's {G/P} with 2 life, which `lifepay::t_pain` does not count | payer, no exact fix designed yet (credit the plan's sac / pod victims as free sources) |
| Selesnya | 7 | scaled dorks tapped after the line's Elves resolve in a realised order different from the plan's (cast order) | out of bounds: no cast-order enumeration |
| Creature Giving / Blood Sun / Keep Mana | as section 1 | Orchard lifegain order; Grim Tutor / Fastbond and Breeding Pool shock attributed to the payment | as section 1 (oracle-side for the last two) |

Nothing here needs a different cast order or convoke choice except Selesnya's scaled-dork lines. The EDF fixes change
default (non-hold) payment, so each is a play change for a held-out A/B; not landed here.

## 10. Session 3 (2026-12-27/28): rebase onto batch 9, the 1v1-only arm, the EDF payer fixes

### 10.1 Rebase and identity

Rebased onto `origin/phase-1-2-deck-analyzer` `4df8cc9d7` (batch 9, payer strands; clean, no conflicts). On the 20-game
stats sets (seed 9750001; Selesnya, Fungus, CMC Burn, Melira Pod, EDF), the rebased binary with every lever of this
branch off (`MTG_LINE_PAYER_LIFE=0 MTG_PAINLESS_AURA_WILD_SPARE=0 MTG_TAPAHEAD_PAIN_COVER=0`) against batch 9's own
validation build (`7dfdbe76b`, `HEAD:src` 70bb64cd): **identical digests and identical work units on all five decks**.

### 10.2 The 1v1-only arm (`MTG_LINE_PAYER_LIFE_1V1_ONLY`, `c80ecf682`, DEFAULT OFF)

A ready default flip for the USER's pending decision (section 5.1). `=1` runs the release, and with it every held pass,
only under `triad_rules_observable` -- the 1v1 signal the release's own trade test and the attack release already read
(the control-mode signal replaces it when 1v1 lands); goldfish then pays the payer's own line. Default OFF keeps today's
behaviour (the release everywhere). Heurarm slot, so an A/B pools both arms.

* Goldfish, arm on vs release off: **identical digests and identical units** on the five stats sets (one pooled batch,
  `build/scratch/payer-life3/gate.out`).
* Unit tests (`test/unit/test_line_payer_life.cpp`): goldfish with the arm on pays the payer's line (the Fungus 1065
  board: the Tomb pays, life 18); under 1v1 rules the release still runs and takes a dominating line (Blood Scrivener
  {1}{B} off Llanowar Wastes + Birds of Paradise: the {B} from Birds and the {1} from the Wastes' {C}, life 20; 19 with
  the release off), with the arm on and off.

### 10.3 The EDF payer fixes (section 9's A and T)

**A -- `MTG_PAINLESS_AURA_WILD_SPARE` (DEFAULT ON; `0d403719b`, `eeaef45bc`).** Three parts, one slot:
1. *Default payment, exact:* PainlessAuraPipColor's spare test no longer counts an any-colour Aura unit (Trace of
   Abundance, Fertile Ground). A `wild` unit never pays a pip inside the payment (ConsumeFloating / ConsumeFloatingAny
   take typed mana only), so it floats whichever mode the painland taps: both realisations end identical. EDF 7310019
   gi18 T4 (Living Wish off Brushland + Wild Growth + Trace) read spare 2 against one generic pip and tapped {G}.
2. *Under the hold only:* the {C} is taken even when a unit of the tap floats (Wild Growth on a {G}-only cost), and an
   any-colour Aura unit may cover the pip -- the payer commits it to the needed colour after the {C} tap (CR 106.1b).
   The release's identity test judges these (float masked only when it vanishes); outside the hold they are not exact
   swaps and are not taken. The handoff's proposal to let wild units cover the pip in DEFAULT payment was not
   taken for that reason: there it would leave a source untapped against a floating wild, a play change, not a fold.
3. *Signal:* the candidate reads lp 0 when its Aura pays the pip (under the hold), and outside the hold a painful pick
   the hold would make painless bumps `t_alt`, so the release arms (before, these logged `no_alt`).

**T -- `MTG_TAPAHEAD_PAIN_COVER` (DEFAULT ON; `0d403719b`).** ReservedColorsStillCovered no longer counts a painful
colour as cover (MTG_TAPAHEAD_ENERGY_COVER's twin, life in place of the {E}). A painland's land-Aura bonus still counts
(it rides the free {C} tap) -- which is why T alone did not close 7310005 gi4 T3: there Adarkar Wastes' Fertile Ground
"covers" Cloud's {U}, and only A's hold wild cover makes that cover real at payment.

**Unit tests:** 12 life-release / painless-Aura-pip cases (`test_line_payer_life.cpp`) and the EDF tap-ahead suite
(`test_edf_tapahead_pending_pip.cpp`: the "covered elsewhere" case now uses an Island, plus a new Yavimaya Coast case for
T). Full `mtg-test` on the rebased tree (before the wild-cover commit): 5,464 cases, one failure -- the tap-ahead test
whose premise T changes (a painland as cover), updated. EDF + life + Aura suites 88/88. Final tree: full `mtg-test` 5,466/5,466.

**Round 1 measurement (`mtg.edf1` = `0d403719b`, parts 1, 2a, 3 and T; one pooled batch, 32 threads, `MTG_PGO=0`, play
settings, max_turns 8; `build/scratch/payer-life3/ab.{out,err}`, `ab.cmp.txt`):**
* EDF A/B, held-out seed 8700001, 600 games per arm (base = both off, aura = A only, cover = T only, new = both):
  **0 faster, 0 slower in every arm**; work units aura -0.02%, cover -0.06%, new -0.08%; CPU -2..-4% (noise level).
  The digest moves with T (outcomes identical, a different game record), not with A.
* Screen, the other 50 suite decks x 40 games (seed 8600001), base vs new: **0 moved games of 2,000, digests identical on
  every deck**; units identical except Maze's End -0.04% and Wellwisher Elves -0.01%.
* No slower game, so no `--depth 8 --budget-ms 0` check was needed.
* EDF census (20 games, seed 7310001, the run7 corpus; before = both fixes off on the same binary, which equals run7's
  EDF exactly): **DOMINATED-LIFE 228 -> 183 (-20%), decisions 17 -> 13, 0 opened**; DOMINATED-LAND 110 -> 114 and
  DOMINATED-OTHER 26 -> 25, every opened flag on a decision already audited in the base (`data/edffix-census-cmp.txt`).
  Closed: 7310005 gi4 T2 (15), 7310006 gi5 T2/T3 (4), 7310001 gi0 T3 (1); 7310019 gi18 T4 16 -> 1 and 7310011 gi10 T2
  10 -> 1. Left: 7310005 gi4 T3 (86, the wild-cover case -- round 2), 7310015 gi14 T3 (26), 7310018 gi17 T4 (19),
  7310013 gi12 T4 (17), and seven smaller.

**Round 2 (`mtg.edf2` = `eeaef45bc`, adds part 2b: the hold's wild cover).** Root cause of 7310005 gi4 T3 staying at 86:
T's cover test reads Adarkar Wastes' Fertile Ground any-colour unit as cover for Cloud of Faeries' {U}
(LandAuraColorMask), but the greedy payer never spends a `wild` unit on a pip, so the cover was only nominal; the
hold now commits floating wild units to the pip colour after the {C} tap.
* EDF A/B, seed 8700001, 600 games per arm, same four arms (`build/scratch/payer-life3/ab2.*`,
  `data/edffix-ab2-compare.txt`): **0 faster, 0 slower in every arm**; units aura -1.16%, cover -0.06%, new -1.23%.
  CPU read +11.7% / +6.0% / -0.3% -- noise: the run overlapped another session's big run (below), so the CPU column
  is not usable from it.
* CPU side by side in the 2-slot lane instead (EDF 200 games, 10-game chunks, both arms interleaved,
  `sbs.{json,out,err}`): final vs fixes-off **+3.1% CPU, units +0.43%**; release-off vs fixes-off +6.1% -- the release
  off cannot really cost CPU, so the noise floor here is ~6% and the fixes' CPU is within it. One chunk's digest
  differs (T's record change).
* EDF census, before = fixes off (`edffix-before`), after = `edffix-after2` (`data/edffix-census-cmp2.txt`):
  **DOMINATED-LIFE 228 -> 98 (-57%), decisions 17 -> 11, 0 opened.** Per decision: 7310005 gi4 T3 86 -> 20, gi4 T2
  15 -> 0, 7310015 gi14 T3 26 -> 16 (T5 2 -> 0), 7310019 gi18 T4 16 -> 1, 7310011 gi10 T2 10 -> 1, 7310002 gi1 T4
  8 -> 0, 7310006 gi5 T2/T3 4 -> 0, 7310001 gi0 T3 1 -> 0. DOMINATED-LAND 110 -> 127: +13 at gi4 T3 and +4 at gi18 T4,
  both decisions already audited in the base -- the plans that stopped paying life now differ from the oracle's best
  only in which land is tapped, the class the payer-rank work classified as oracle reveal (the oracle picks the land
  knowing the draw). DOMINATED-OTHER 26 -> 23; nothing opened at a decision not flagged before.
  **T's share** (census `edffix-after2-noT`: `mtg.edf2` with `MTG_TAPAHEAD_PAIN_COVER=0`;
  `data/edffix-census-cmp2-noT.txt`, `data/edffix-census-noT-vs-after2.txt`): A alone takes DOMINATED-LIFE 228 -> 113;
  T then closes one decision, 7310005 gi4 T2 (15 -> 0), for the final 98. Nothing else differs between the two
  (one UNMODELED flag). The census exits 1 on any MISS (138 here, 123 in after2) -- its normal result, not a failure.
* Collateral screen for the wild-cover commit, 50 decks x 40 (seed 8600001), base vs new on `mtg.edf2`:
  **0 moved games of 2,000 (0 faster, 0 slower), digests identical on every deck**; work units identical except
  Maze's End -0.02% and Wellwisher Elves -0.01%; CPU +0.06% overall (per-deck -11.5..+9.8%, noise).
  `build/scratch/payer-life3/screen2.*`, `data/edffix-screen2-compare.txt`. No slower game, so no d8 b0 check.
* Still flagged DOMINATED-LIFE (11 decisions, 98 flags): 7310005 gi4 T3 (20), 7310018 gi17 T4 (19), 7310013 gi12 T4
  (17), 7310015 gi14 T3 (16), and seven of 1-9. Not traced this session.

**Process exception (recorded as required).** The round-2 A/B (`ab2`) and the census after2 ran OUTSIDE the big-run
lock: the holder (another session's step2-walks chain) sat idle waiting on its unit build (load ~4, 36 GB free), so I
ran them with `MTG_RSS_CAP_GB=16`. When a big run took the lock again (load ~66) I killed my chain wrapper and queued
the remaining census under `flock`. The census after2 ran under contention (per-game wall ~1.5-2x); its flags do not
depend on wall time, and the ab2 CPU column is discarded for the same reason.

**Melira (the other DOMINATED-LIFE deck).** Census `payerlife5-melira` (`mtg.edf1`, 20 games, seed 7310001) vs
`payerlife4` (`data/melira-p4-vs-p5.txt`): DOMINATED-LIFE 1,375 -> 1,375 over the same 11 decisions (A and T do not
touch Melira's boards); ORACLE-GAP 251 -> 0 and CONTINUATION-DIFFERS 34 -> 6 are batch 9's, not this branch's. The
residuals were not tractable this session: the flagged plans are oracle-audited candidates whose replay has to be
traced through the census itself, and a single-game trace of gi12 executed a different line from the flagged plan.

### 10.4 Rebase onto batch 10 (`1c03cf1c4`), and the Melira residuals

**Rebase.** Onto `1c03cf1c4` (batch 10: payer rank, `MTG_PAY_REFINE_ATWILL`; Cantrips). One conflict, both sides
appending heurarm slots in `src/ai/HeuristicArm.h` (enum and kNames): kept both, upstream's first.
Rebuilt (Release, `MTG_PGO=0`, src `1fa039c55`). Identity with every lever of this branch off (`MTG_LINE_PAYER_LIFE=0
MTG_PAINLESS_AURA_WILD_SPARE=0 MTG_TAPAHEAD_PAIN_COVER=0`) against the batch-10 validation binary (`attack-pay-cut`
worktree, src `199bcaaf1` = `1c03cf1c4:src`), 5 stats sets x 20 games, seed 9750001, 2-slot lane: **digests AND work
units identical on all five** (CMC Burn ff0f8c63 / 26,984; Selesnya 3ea61ab5 / 118,155; Melira b751b837 / 1,842,518;
EDF 52dff1c9 / 124,257; Fungus b9124735 / 102,034 -- the same values as against batch 9, so batch 10 does not move
these sets). EDF + life + Aura + 1v1 unit suites 89/89 on the rebased tree.

**Melira allocation residuals: no single-payment fix found; left alone.** The 11 decisions (1,375 flags; 984 at
7310014 gi13 T5, 186 at 7310007 gi6 T5, 130 at 7310005 gi4 T4) are all Birthing Pod / Chord of Calling turns: Pod's
{1}{G/P}, Chord's convoke, Kitchen Finks' persist lifegain, and Celes, Rune Knight's discard-and-draw ETB inside the
same line. The census line prints the oracle's payments and the engine's END state, not the engine's payments, so
the life gap (+1 or +2) cannot be pinned to one payment from the flags alone. Several flagged plans pay AFTER a
Celes draw with a card that was not on the board at the decision (gi6 T5: the oracle's pay2 taps Darkbore Pathway,
not on the battlefield or in hand at the root). That is the reveal shape batch 10's `MTG_ORACLE_DOM_REVEAL_FLOAT`
handles for DOMINATED-LAND (an NC false positive: a payment chosen knowing the draw), and it may be the same here.
Next step for whoever takes it: extend the reveal rule to DOMINATED-LIFE in the oracle (paying after a draw or
reveal that the payer could not have seen), re-census Melira, and only then trace what remains through
`MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=<t>` single-game repros. The oracle is not mine to change, so I did not.

## 11. Where the release's goldfish CPU goes (2026-12-28; USER: *"I'm okay with making it 1v1 specific potentially but I think we first evaluate if we can make it faster."*)

**Instrument** (uncommitted -> committed with this section; all DIAGNOSTIC, default off, one bool test when off):
`MTG_LINE_PAYER_LIFE_STATS=1` now also prints `[life-release-cost]` (time and count per stage: the release's entry copy,
the payer's own apply, each held pass with how many reproduced the payer's own board, LifeRelBetter, the reject's
re-apply), `[life-release-real]` (pain counted on the applied board itself), `[life-release-spare]` (a spare-source
classification, below) and `[life-release-p1]`; `MTG_LIFE_ALT_TRACE=1` prints the first 400 `t_alt` pips and 150
"same" releases. Play-identical: digests and work units equal to the uninstrumented binary on every job of the
three decks (both arms). Runs: `build/scratch/payer-life3/cost/` (`c1` uninstrumented CPU, `c4` split; Release,
`MTG_PGO=0` both arms, off/on interleaved in 10-game chunks, seed 9740001, 2-slot lane).

**CPU, release on vs off** (c1, uninstrumented, contended lane -- noise several %; outcomes identical, 0 win-turn change):
Selesnya +16.8%, CMC Burn +18.0%, Fungus +20.3%, EDF +8.3%, Melira Pod +4.2%, Elves (no pain source) -1.8%.

**Split** (c4; seconds of thread CPU in 60 games; off-arm total in brackets):

| deck | armed / scans | held passes (same/diff) | pass time | LifeRelBetter | "same" passes | 
|---|---|---|---|---|---|
| Selesnya [14.7 s] | 38,573 / 133,635 | p0 24,826/13,747; p1 4,955/6,228; p2 1,443/1,835 | 3.06 s | 0.13 s | ~1.75 s (~12%) |
| CMC Burn [3.6 s] | 19,027 / 27,132 | p0 11,742/7,285 | 0.55 s | 0.13 s | ~0.34 s (~9%) |
| Fungus [10.8 s] | 33,934 / 52,779 | p0 23,893/10,041; p1 2,101/1,607 | 1.76 s | 0.26 s | ~1.2 s (~11%) |

The entry copy is negligible (0.01-0.02 s: ~0.8 us per warm copy) and the reject's re-apply is ~0. **The cost is the
held re-applies, and 62-70% of pass 0 reproduces the payer's own board exactly ("same").** Each held pass costs about
one own apply (CMC 45 us vs 49 us). The rest is the passes that differ (rejected or accepted) and LifeRelBetter.

**Why "same" is so frequent** (`MTG_LIFE_ALT_TRACE`, CMC Burn): the trigger `t_alt` fires at the greedy's per-pip
pick (Ancient Tomb taken while a painless Sacred Foundry was a candidate), but the FINAL payment is decided later in
the payer (the refine to the fewest taps), and under the hold it lands on the same tap: Myriad Landscape / Krosan
Verge's {2} with Ancient Tomb + Sacred Foundry untapped is paid by the Tomb alone in both (the Foundry's single {W}
cannot replace the Tomb's {C}{C}). The pain is real (`[life-release-real]`: every CMC/Fungus "same" has pain on the
applied board), just unavoidable. So the trigger is a pip-level signal for a payment-level question.

**Cheap exits examined -- none adopted, because none is provably sound in its cheap form:**
1. *Skip pass 1 when pass 0 never reached the joint prepay* (`NoBatch` is read nowhere else): sound, but it never
   fires -- pass 0 entered the prepay in every armed case on all three decks (`[life-release-p1]` n=0). Dead.
2. *Skip the passes when the payer's own line paid no pain on the applied board*: unsound -- Selesnya accepted 64
   releases whose pain was paid on another object (the joint solve's copy), so "real pain on the board" undercounts.
3. *Spare-source bound* (no untapped mana source of ours left, no float, every pain source pain-in-every-mode =>
   no held line can save life): on the data it would skip 6,803 CMC and 13,378 Fungus "same" passes with 0 accepted
   among them, BUT Fungus also shows 1,414 REJECTED (i.e. different) held lines in that class, which proves the
   "no spare source" predicate misses sources the payer can tap (grant-made sources such as Brightcap Badger's,
   untappers, sources whose yield depends on when they tap). Making it sound means re-implementing the payer's source
   set and yield rules in a predicate -- exactly the kind of duplicate model that drifts. Not shipped.
4. "Stop at the first life-free payment": already the shape (passes break at the first win; the hold is an order).
5. The verdict cache ("reuse work"): measured dead earlier (section 7), not repeated.

**What would get the "same" ~60% out exactly** (not built; a design step, proposal for the next agent): move the
trigger from the greedy pip to the PAYMENT. At a pained payment where `t_alt` moved, re-run that one payment under
the hold on a warm scratch copy of the pre-payment board (~1 us copy + one payment, vs a whole-plan re-apply of
~45 us), compare the resulting board, and withdraw the `t_alt` bump when it is identical. If every pained payment of
the line pays identically under the hold, pass 0 is the payer's own line by induction and is skipped. Exactness
needs (a) every hold-read site to sit inside the payment call being shadowed (the joint prepay, `BatchPrepayMainCasts`,
and its LifeSignal stay unshadowed and keep their bump -- conservative), (b) the shadow to save and restore the
payer's thread-local line trackers it writes, and (c) `t_p2sig` bumps from the shadow kept so pass 2's gate sees what
pass 0 would have produced. Verify by digest identity, fold on vs off, on a pooled sample of the release decks.
Expected: the release's cost roughly halves (to ~8-10% on the three decks); the passes that differ, and
LifeRelBetter, remain. Roughly neutral looks out of reach without dropping work the release needs, so the 1v1-only
arm stays the fallback for the USER's decision.

## 12. Can the release be made faster? (2026-12-28, session 5; USER: *"I'm okay with making it 1v1 specific potentially but I think we first evaluate if we can make it faster."*)

**Answer: not with an exact change. Both exact folds of the first held pass were built, verified decision-exact, measured,
and deleted (`a4306eb20`); a perf profile finds no non-essential hot spot; the release's cost is the held re-applies
themselves.** Branch head `a4306eb20` (src `cb2c0b2b`) is the release exactly as before the shadow work (identity below).

### 12.1 The two exits of pass 0 (measured, deleted)

Pass 0 re-makes the payer's own line in 56% of armed lines (v2: 65,249 of 117,287), so folding those exactly was the
obvious lever (section 11's proposal).
* **The payment-level shadow** (`MTG_LINE_PAYER_LIFE_SHADOW`): each outermost payment that moved `t_alt` paid again under
  the hold from a pre-payment copy; pass 0 skipped when all came out equal. VERIFY (120 games): BAD=0, P2DIFF=0. Live
  (`v2`, 120 games x 2 arms): digests identical on 12/12 jobs; folded 22,738 of 69,274 armed lines (not folded: 32,432
  an unequal held payment, 8,798 the line read the budget, 5,306 a `t_alt` move outside an outermost payment). Its cost:
  448K pre-payment copies (274 ms) + 72K held payments (647 ms) + compares (98 ms), against ~1.0 s of pass 0 saved:
  **CPU noshadow -> shadow -1.4..+4.2% per deck, i.e. neutral** (`data/shadow-v2-stats.txt`).
* **The checkpoint kind** (`..._SHADOW_KIND=ckpt`): no pre-copy; the own line records each `t_alt` payment's result, pass 0
  runs and is stopped after the last matching checkpoint. VERIFY (`v3v`): BAD=0 over 24,702 predictions. Live (`v3`):
  digests identical 12/12; 22,880 folds, but each skips only the remainder of pass 0 after its last checkpoint (the
  pained payment is usually the line's last), and 18,094 lines were refused for budget reads. By the counters that is
  a few tenths of a percent of CPU; the measured column (`data/shadow-v3-compare.txt`) is lane noise (Melira +20.5%,
  Fungus -19.1%: the process ran ~1.7x slower than during v2).
* **Both moved work units on the same 5 of 12 jobs** (the fold arm always lower: CMC c000 27,786 -> 27,426, Melira c000
  645,449 -> 644,543, ...). The handoff's suspect, the priced decision ceiling, is NOT the cause: `v2px` (both arms
  `MTG_DECISION_PRICED_X=0`) shows the identical drift (`data/shadow-v2px-compare.txt`). The replayed work estimate
  (taken from the cold own line) is not what the warm real pass 0 counts (VERIFY: WDIFF 6,799 / 24,357), so neither fold
  is work-exact. Moot now: neither saved CPU, so the (i)/(ii) work-pricing question does not arise.
* **Deleted** (dead levers): `MTG_LINE_PAYER_LIFE_SHADOW`, `_SHADOW_VERIFY`, `_SHADOW_KIND`, the heurarm slot,
  `lifepay::t_shadow/t_shadow_depth/t_p2would/t_folds/ShadowPay`, the `t_p2would` sites in ManaPayment.cpp and
  BatchPrepayMainCasts, and the shadow unit case (whose `folds_total > 0` assertion was the only failure of Windows CI
  run 52303183683 on `e9969d9b0`). The oracle's `MTG_ORACLE_DOM_REVEAL_LIFE` (task 4) stays. **Identity of the deletion:**
  the s1 batch's `on` chunks c000/c010 equal the pre-deletion binary's `noshadow` arm (v2) on all 12 jobs, digests AND
  units.

### 12.2 Where the CPU goes (perf, Profile build of `a4306eb20`)

`perf record -e cycles:u` on CMC Burn, Fungus, Selesnya, 120 games each, release off vs on on the same games, 2 threads
in the lane (`build/scratch/payer-life4/perf/`, per-symbol diff in `data/perf-diff-top200.txt`): 75,785 -> 100,851
samples. The extra 25,066 by family: ordinary apply bodies (`ApplyPlanDirectBody`, plays, casts, triggers) 8.8%, GameState
copies and allocation 18.9%, payment (greedy, joint prepay, refine trigger) 13.2%, sim / breakpoint / mana-cache keys
7.1% (partly the payment refine's memo keys, `MidTurnStateKeyOfPayment`), plan enumeration 6.4% (the apply's own
activation snapshots, and presumably LifeRelBetter's main-2 menus; the truncated stacks do not say), the refine's oracle enumeration 3.5%, combat 1.2%, and a long tail (41%) of the same machinery.
The release's own code (`ApplyPlanDirectLifePay` self) is 1.2%. **There is no hot spot to cut: the extra CPU IS the held
re-applies (pass 0, 1, 2) doing an ordinary apply's work**, which matches the instrumented split (section 11: one held
pass costs about one own apply). A DWARF call-graph run was taken too, but its 16 KB stacks truncate before the
release's frame, so it only confirms the leaf families.

### 12.3 Cheaper exact formulations considered (none adoptable)

* *Skip lines whose payments touch no life-costing source*: already the shape (no pain -> no pass; `no_alt` exit).
* *Cheaper per-pass setup*: the entry copy and the reject's re-apply are ~0 (section 11); the pass IS the apply.
* *Avoid whole-plan re-runs*: the shadow (re-pay one payment) and the checkpoints (stop pass 0 early) are exactly this,
  and both are neutral (12.1). Resuming pass 0 at the first differing payment would need the apply to resume mid-cast,
  which the apply cannot do; resuming at an action boundary saves only the prefix, and for multi-cast lines the joint
  prepay pays every cast at the top.
* *A tighter gate for pass 1* (Selesnya: 11,183 runs for 113 acceptances, ~30% of its pass time): pass 1 can only win when
  a per-cast payment sees mana the joint prepay could not (a rock cast earlier, a hasty dork, a scaler a cast grows).
  Writing that test is re-modelling the payer's source set, the duplicate-model shape section 11's spare-source bound
  failed with (1,414 Fungus lines it called hopeless differed). Not shipped.
* *A cheaper pip trigger*: `t_alt` is pip-level and the payment-level answer needs the payment run (that is the shadow).
* *Budget-reading lines*: folding them would let a held pass's budget read come out differently than assumed. Not exact.

### 12.4 The CPU table (s1: one pooled batch, `mtg.final` = `a4306eb20`, Release, `MTG_PGO=0`, 32 threads under the big-run lock, arms interleaved in 10-game chunks, seed 9740001, 300 games per deck per arm; `data/s1-cpu.txt`)

| deck | release off (s) | on (s) | release cost | units | avg win turn off / on | outcome |
|---|---:|---:|---:|---:|---|---|
| Selesnya Lifegain | 123.1 | 153.1 | **+24.4%** | +1.44% | 4.590 / 4.590 | identical |
| CMC Burn | 54.8 | 65.8 | **+20.1%** | +2.09% | 4.407 / 4.407 | identical |
| Fungus | 103.4 | 122.6 | **+18.6%** | -0.27% | 4.513 / 4.513 | identical |
| Melira Pod | 1,518.2 | 1,634.1 | +7.6% | +1.13% | 4.667 / 4.663 | 1 game a turn faster |
| Eldrazi Displacer Flicker | 583.1 | 610.3 | +4.7% | +0.47% | 4.010 / 4.010 | identical |
| Elves (no pain source: noise floor) | 48.4 | 47.6 | -1.6% | 0.00% | 4.173 / 4.173 | identical |

Before / after this session's speed work: the same (nothing adopted; the shipped tree is identity-verified against the
pre-shadow release). This is the cleanest measurement so far (pooled, 300 games, both arms side by side in one process);
it replaces section 11's lane numbers (+16.8 / +18.0 / +20.3%).

### 12.5 Census

`mtg.final` (`a4306eb20`), the census1227 corpus (seed 7310001; light = Selesnya 40 games at 32 threads, heavy = EDF,
Fungus, Landfall Elementals, Melira Pod 20 games at 20 threads), under the big-run lock 18:12-18:50 UTC;
`logs/mana_oracle/plfinal-{light,heavy,melira-nolife}`, comparisons `data/plfinal-{light,heavy}-cmp.txt` and
`data/plfinal-melira-reveal-cmp.txt` (exit 1 = MISS lines, the census's normal result).

| deck | DOMINATED-LIFE census1227 -> now | decisions |
|---|---:|---:|
| Melira Pod | 10,064 -> 1,373 | 17 -> 11 |
| Eldrazi Displacer Flicker | 241 -> 100 | 18 -> 11 |
| Landfall Elementals | 56 -> 0 | 2 -> 0 |
| Selesnya Lifegain | 50 -> 27 | 16 -> 7 |
| Fungus | 0 -> 0 | - |
| **total** | **10,411 -> 1,500 (-85.6%)** (section 3.1's final: 1,632, -84%; the EDF fixes of 10.3 add the rest) | **53 -> 29, 0 opened** |

No flag of any class opened at a decision that was clean in the base. Opened flags at decisions already flagged in the
base: DOMINATED-LAND 12, CAPPED 4, UNMODELED 4, DOMINATED-OTHER 1 (EDF and Melira; the LAND ones are the "life now right,
land dominance shows" shape of section 3). ORACLE-GAP 251 -> 0 and CONTINUATION-DIFFERS 34 -> 6 on Melira are batch 9's.

**The oracle's life reveal rule (`MTG_ORACLE_DOM_REVEAL_LIFE`, default ON, task 4): Melira 1,375 (rule off) -> 1,373
(rule on), 0 decisions closed.** It works as written (a DOMINATED-LIFE candidate that taps a card taken off the top does not
dominate), but section 10.4's hypothesis that the Melira residuals are mostly that reveal shape is refuted: only 2 flags
are. The 11 Melira decisions (Birthing Pod / Chord of Calling turns with Kitchen Finks and Celes) remain open and
untraced; the next step stays a single-game trace (`MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=<t>`) of 7310014 gi13 T5
(the largest).

### 12.6 Unit tests

`mtg-test` built on `a4306eb20` (Release, lane); `-tc='*life*,*Aura*,*aura*,*1v1*'`: **409 / 409 cases, 29,714
assertions, 0 failures** (the life release, painless-Aura-pip, EDF tap-ahead and 1v1-arm suites; the deleted shadow case is
gone). `build/scratch/payer-life4/utest.log`.

### 12.7 For the USER (the coordinator puts this to the USER; not decided here)

ON everywhere vs 1v1-only (`MTG_LINE_PAYER_LIFE_1V1_ONLY=1`, byte-identical to the release off in goldfish, section
10.2). In goldfish the release costs +19..24% CPU on the three Tomb / painland-heavy decks and +5..8% on EDF / Melira, buys
one game a turn faster in 1,800 (Melira), and closes the oracle's DOMINATED-LIFE class (section 12.5). No exact way to
make it materially cheaper was found (12.1-12.3).

## 5. For the USER

1. **CPU -- your decision, now that the cache numbers are in (section 7).** The cache was built, verified exact and
   deleted: it saved nothing (5-31% hit rate). Post-cache, the shipped release (final binary: realised-pain trigger +
   third pass) costs, side by side against the release off: **Selesnya +42%, CMC Burn +44%, Fungus +20%, Melira Pod
   +16%, EDF +3.5%** (2-thread lane on a loaded box, noise ~5%; the earlier uncontended 32-thread A/B of the committed
   lever read +20% / +18% / +15% / +6% / +4%). Goldfish win turns do not move: 1 faster / 0 slower in 5,300 games, and
   identical average win turns on all five decks in the 1,200-game side-by-side. Options: (a) keep ON everywhere;
   (b) ON only under `triad_rules_observable` (1v1), OFF in goldfish -- your words on the Tomb, *"not something urgent
   for goldfishing, but will be relevant when we get to 1v1"*; the oracle's DOMINATED-LIFE class would then be known
   and expected in goldfish; (c) ON only for the executed line (the real board), not inside the search -- almost no
   CPU, but the search would price pained lines the real game no longer pays, a search/executor divergence (life
   only). **My recommendation: (b).** The goldfish metric gains nothing measurable for a 15-45% CPU cost on three
   decks, and the 3x rule's headroom is not a licence for CPU. Until you answer, the default stays ON as committed.
   **Option (b) is now ready-made** (section 10.2): `MTG_LINE_PAYER_LIFE_1V1_ONLY=1` (heurarm slot
   `LINE_PAYER_LIFE_1V1_ONLY`, `c80ecf682`) -- verified byte-identical to the release off in goldfish (digests and work
   units, five decks), and the 1v1 unit case confirms the release still fires under `triad_rules_observable`. It is
   DEFAULT OFF, i.e. the release stays ON everywhere until you choose; flipping it is a one-line default change.
2. **Rollouts OFF** (`MTG_LINE_PAYER_LIFE_ROLLOUT=0`), mirroring your 2026-12-26 attack-release ruling.
3. **1v1:** a TRADE (a source the payer's line kept up spent instead of life) is refused under
   `triad_rules_observable`; only strict dominance is taken there. Pricing an untapped source against life in 1v1
   is a judgement the goldfish model cannot make.
4. **Not fixed, by design or out of scope:** Creature Giving's Forbidden Orchard / Warden lifegain order (a payment
   ORDER vs a lifegain trigger, not a pain cost); Selesnya's cast-order-dependent scaled-dork lines.
5. **Oracle-side (for the mana oracle owner):** Blood Sun (3 decisions; life from Grim Tutor / Fastbond land-play
   pings attributed to the payment) and Keep Mana (1; Breeding Pool shock replay via Simic Growth Chamber).

## 6. Commits (branch `wip/payer-life-20261227`, pushed)

Rebased 2026-12-27 onto `03ff521b6` (native rungs deleted, the line payer unconditional):
* `d88575b74` the life release; `2bc1efeb4` joint-solve signal, no-batch pass; `07cfe17c4` pain floor
* `854f7fbcb` verdict memo, realised-pain trigger, third held pass (+ `linepay::LiveOn` / `LiveForce` dropped after the rebase)
* `9b8328d0c` memo deleted (measured dead), realised-pain trigger unconditional
* artifacts: `logs/payer-life/{report.md,data/,*.py}`, `logs/mana_oracle/payerlife{2,3,4}-{light,heavy}/`, `plinv-*`, `pl-sel34`

Session 3, rebased onto `4df8cc9d7` (batch 9, "Payer strands"):
* `c80ecf682` the 1v1-only arm (`MTG_LINE_PAYER_LIFE_1V1_ONLY`, DEFAULT OFF); `c09b068b6` its 1v1 unit case
* `5df83a5c0` final-binary identity check (section 7)
* `0d403719b` EDF fixes A (`MTG_PAINLESS_AURA_WILD_SPARE`) and T (`MTG_TAPAHEAD_PAIN_COVER`), both DEFAULT ON;
  `89f0ed8ce` tap-ahead tests; `eeaef45bc` the hold's wild cover (A part 2b)
* `f45dab5d6` manifest generator; `e2956d2f5` and later: this report and `logs/payer-life/data/`

`mtg-test` was built and run after the rebase (section 10.3): full binary 5,463/5,464 before the tap-ahead premise
fix, then the EDF + life + Aura suites 89/89 and the **full binary on the final tree (`mtg-test.edf4`): 5,466 / 5,466
cases, 3,917,745 assertions, 0 failed**.

Session 5 (2026-12-28): `f593f3356`/`e9969d9b0` the shadow + checkpoint kind (measured, section 12.1); `a4306eb20` both
deleted (no CPU saved), the oracle life reveal rule kept; section 12 + `make_cpu_manifest.py` / `cpu_compare.py`.

## 13. USER default decision, 2026-12-29

The USER chose **1v1-only** twice and added: "I don't want to leave something
super slow just for 1v1" and "It can't be overly expensive." The goldfish CPU table in section 12.4
and the unsuccessful exact speed work in sections 12.1-12.3 support taking the
release out of goldfish. The branch now defaults
`MTG_LINE_PAYER_LIFE_1V1_ONLY=1`; `=0` remains the release-everywhere
comparison arm. The release's full work remains enabled under 1v1 observable
rules, and the 1v1 trade guard still allows only strict dominance.

**Landing gate still open:** measure paired CPU on representative 1v1 games
after the 1v1 control-mode signal is integrated. The current
`triad_rules_observable` test establishes routing and correctness for a
focused 1v1-style board, not the runtime cost of full 1v1 play. Keep the
USER's cost limit visible in that result; revise the held-pass work if it is
too expensive before treating this default as validated for 1v1.
