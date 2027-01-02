# Duel speed: confounder-gated prunes for Unpredictable Cyclone and Enchanted Evening (agent spd-prunecyc, 2027-01-02)

Branch `wip/spd-prunecyc` (from `wip/ctl-int13kf` 6fa7ac7463). Inference only: no build, no games. Numbers come from the
set-11 traces (`build/scratch/duel/set11/batch.err`, `trace/*_duel.json`, read while the batch is still running) and from
set 10. The analysis scripts and their outputs are in `logs/duel/ideas/spd-prunecyc/`.

USER basis (2027-01-02, verbatim): *"an obvious item would be adding as many prunes as we can to simplify our choices and
only open them up when there are confounding factors in library, hand or battlefield."* And, 12:55Z: *"Some of the
prunes could be like "the order of these decisions don't matter so order them" type of thing."*

What is code and what is design:

* **Code, all DEFAULT OFF** (lossy provider prunes, each with its own `EnvOn` lever, a heurarm per-job slot for one
  pooled A/B, and census logging):
  * **P1** `MTG_DUEL_CYC_ULAMOG_OPP` (+ `MTG_DUEL_CYC_ULAMOG_TOPK=<k>`, `MTG_DUEL_CYC_ULAMOG_TOPK_FCAST=<k>`): Ulamog's
    searched cast-trigger targets.
  * **P2** `MTG_DUEL_CYC_TAKE_FREE`: Cyclone's free cast is taken (no decline pin).
  * **P3** `MTG_EE_FCAST_WAVE_WINDOWS`: the prunes-ee Wave-windows rule, applied inside forecast games only (EE as the
    opponent model).
  * The census: `MTG_DUEL_PRUNE_CENSUS=1` (log only). It prints one `[spd-prune-census]` line at process exit.
  * Unit tests: `test/unit/test_spd_prunecyc.cpp` (registered in CMakeLists.txt). Written, not built or run.
  * Syntax check (lane, 1 slot, `logs/duel/ideas/spd-prunecyc/syntax.sh`, ctl-int13kf flags): CycloneDuel.cpp,
    EnchantedEveningDuel.cpp, test_spd_prunecyc.cpp, DecisionProviders.cpp and TurnSolver.cpp all rc=0 (one
    pre-existing -Wdeprecated-enum-enum-conversion warning in DecisionProviders.cpp:60669, not ours). Every new
    definition is a class member or an inline in `spdprune::` (no anonymous-namespace definitions).
* **Design only:** D1-D6 in section 4.

## 1. Where Cyclone and EE burn work (set 11)

### 1.1 By side and role

Set 11 so far is 531 CPU-h (`[duel-turn] cpu_ms`, deduplicated per job/round/side). The split between a side's own search
(`cpu_ms - dev_ms`) and its forecasts of the opponent (`dev_ms`):

| role | CPU-h | share of set 11 |
|---|---:|---:|
| **forecasting Cyclone** (EE 165.2, Stompy 17.5, MBurn 12.1, Merfolk 11.1) | **205.9** | **38.8%** |
| **forecasting EE** (Cyclone 33.3, Merfolk 18.5, Stompy 11.9, MBurn 6.7) | 70.4 | 13.3% |
| Cyclone's own search (vs Stompy 31.6, EE 17.7, MBurn 9.7, Merfolk 8.6) | 67.6 | 12.7% |
| EE's own search (vs Stompy 14.9, Cyclone 7.2, Merfolk 6.2, MBurn 5.2) | 33.5 | 6.3% |

So the largest lever on EE's CPU is not EE's own menu. EE's heaviest line (EE vs Cyclone, 172 h) is 96% forecasts of
Cyclone. **A prune in the Cyclone provider cuts both Cyclone's own votes and every forecast game in which another deck
plays Cyclone's turns with that provider.** The same holds for EE as the forecast opponent (70 h).

Response windows are small by comparison. The opponent-turn CPU (`opp_cpu_ms`), Force of Vigor pitch windows
(`[duel-fov]`, 0.6 h in total) and Grove / Wave windows (`[duel-gw]`) add up to under 30 h for all sides together.

### 1.2 Cyclone's root menus: the Ulamog cast-trigger-target axis

`logs/duel/ideas/spd-prunecyc/opts_scan.py` reads the `why` blocks (root options per world and pass):

| deck | decisions | root options p50 | p90 | p99 | max |
|---|---:|---:|---:|---:|---:|
| Cyclone | 3,155 | 1 | 68 | 1,243 | 6,656 |
| EE | 1,900 | 0 | 23 | 157 | 1,554 |
| Stompy / Merfolk / MBurn | ~2,000 each | 0 | 9-28 | 26-142 | 156-580 |

The largest Cyclone menus are late turns holding an Ulamog, or a Cyclone plus a creature cycler. Examples:

* AB__CH__Stompy__Cyclone__01 seq 131, T8: 6,656 options.
* AB__*__Stompy__Cyclone__01 seq 133: 5,866 options, in every arm.
* AB__*__Cyclone__Stompy__01 seq 89: 3,558 options.

In each of these the top-8 lines repeat the same visible line (`Scalding Tarn(x1) + Ponder + Ulamog, the Ceaseless
Hunger` several times over). The hidden difference is `Plan::cast_trigger_target_choice`, the SEARCHED CAST-TRIGGER
TARGETS axis (TurnSolver.cpp ~115357):

* Its width is the count of 2-target multisets over every identity class of **both** sides, with each permanent the plan
  adds counted as a new singleton.
* Phase 3 gives the same axis to every **cycle seed** whose Cyclone walk can hit an Ulamog (`CycleSeedCastTriggerTargets`).
  This applies with a Cyclone out OR held, whenever an Ulamog is still unseen.

On a T8 board with ten own land classes and two opposing permanents, that is 69 ranks per plan. A player would consider
1 to 3 of them. s11fix-cyc already saw the same fan at the vote (`#ctt1`..`#ctt18` as separate candidates). It fixed the
vote key (`MTG_NCK_CTT_REVEAL_FOLD`), but every world still enumerates and searches the ranks.

`ctt_scan.py` estimates, per Cyclone decision, whether the axis is live and what each rule would leave. Classes are
approximated as (controller, name, tapped).

| Cyclone vs | axis-live decisions | share of all Cyclone root options | width cut, opponent-only | width cut, top-4 opposing |
|---|---:|---:|---:|---:|
| Stompy | 432 | 71.4% | 91.5% | 91.9% |
| EE | 279 | 5.8% | 62.7% | 78.1% |
| MBurn | 214 | 4.9% | 84.4% | 84.4% |
| Merfolk | 96 | 0.5% | 61.6% | 79.3% |

(The `S11__`-only jobs, without the AB arms that replay the same deals, give the same picture: 40% of the options are
axis-live vs EE, with a 66% / 79% cut.)

The "width cut" applies only to the plans that carry the axis: Ulamog casts, and cycle seeds under a replacer. The census
(section 3) measures what share of the menu that is.

In CPU terms, from `ctt_cpu.py` (set 11), with set 10 in brackets:

* **Cyclone's own search:** 41.7 of 67.5 CPU-h (**61.7%**) [set 10: 44.0%] falls in half-turns where the axis is live.
* **Forecasting Cyclone:** 123.7 of 206.0 CPU-h (**60.1%**) [set 10: 29.8%] falls in rounds whose next real Cyclone turn
  has the axis live. This is a floor: forecast worlds sample Cyclone's hidden hand, so Ulamog or Cyclone plus a cycler
  appear there more often than in the real hand.

### 1.3 The free-cast decline pin

Each creature cycle seed under a live or held Cyclone carries `ponder_keep` pins (TurnSolver.cpp ~62700):

* take;
* **decline**, whenever any library hit is not proven take-dominated;
* take-and-Remand, when the provider admits it.

`CycloneProvider::FreeCastTakeDominated` proves domination only for vanilla creatures and the replacer. Emrakul, both
Ulamogs, Curator and Street Wraith are all in the library, so the decline pin is emitted on essentially every such seed.
That doubles the seed plans, and each seed also carries the section-1.2 rank fan.

Reach (`pin_cpu.py`, with a Cyclone on the battlefield or in hand and a creature cycler in hand):

* **Cyclone's own search:** 14.2 h (21.1%) [set 10: 36.4%].
* **Forecasting Cyclone:** 100.6 h (48.8%) [set 10: 29.6%].

### 1.4 EE as the forecast opponent: Parallax Wave on its own turns

EE's own heavy menus are Wave activations. Examples: S10r__Stompy__EE__01 seq 84, 1,449-1,554 options, with the same
line `Windswept Heath(x1) + Parallax Wave` repeated under different hidden targets; S10r__EE__Stompy__01 seq 121.

Reach (`eewave_cpu.py`, a Wave on EE's battlefield at its turn):

* **Forecasting EE:** 20.4 of 70.4 h (**29.0%**) [set 10: 15.7%].
* **EE's own search:** 3.1 of 33.5 h (9.3%).

## 2. The prunes, their confounders, and the USER rulings they sit beside

### 2.0 Status of the USER's 12-31 items in the int13kf tree (checked in code)

| ruling | lever | state |
|---|---|---|
| Remand the top threat of each forecast turn, "even better if it costs a lot" | `MTG_DUEL_RETURN_COUNTER_TOP` (prunes-cyc 1) | built, OFF |
| First Remand keeps a duel rank vs MV 4+ / lock lists | `MTG_DUEL_CYC_REMAND_RANK` (s10fix-counterhold) | built, OFF |
| Never cycle the last Cyclone while none is in play | `MTG_CYCLONE_KEEP_LAST_CYCLONE` (prunes-cyc 3) | built, OFF |
| Wraith on our turn only with a decent chance of Emrakul (instant windows) | `MTG_DUEL_INSTANT_WINDOWS` (prunes-cyc 4) | built, OFF |
| Put-back / discard buckets in 1v1, Deluge by board | `MTG_DUEL_CYC_PB_BUCKETS`, `MTG_DUEL_DELUGE_PRESSURE` | built, OFF; `MTG_DUEL_DELUGE_RANKS` ON |
| Wave windows, with the ETB / cost-reduction exception | `MTG_EE_WAVE_WINDOWS` (prunes-ee B) | built, OFF |
| Full EE cast order, Presence first | the USER's 12-22 draft is ON (full list); `MTG_EE_CAST_V2` (Presence 2nd, Tutor 3rd) | V2 built, OFF (prunes-ee Q-C open) |
| Vial windows by purpose | `MTG_DUEL_VIAL_WINDOWS` (prunes-deck 7) | built, OFF. **Merfolk's Vial, not EE's**: EE runs no Aether Vial. The brief's "Vial counters/windows" for EE is read here as Merfolk's Vial in EE-Merfolk, plus the Wave's fade counters (P3). |
| Terastodon vs a combo deck (lands vs Cyclone) | `MTG_DUEL_PERM_RANK`, `MTG_DUEL_STOMPY_TUTOR_SHORTLIST` (prunes-deck 8-9) | built, OFF |
| EE attacks with an animated Wave every turn (12-24) | the standing attack exemption, plus `MTG_EE_WAVE_ATTACK_BACK` (ON) | in force |
| Self-Remand of a surplus free-cast Cyclone | `MTG_DUEL_CYC_SURPLUS_REMAND_PRUNE` | built, OFF (idea-cyclone Q2) |
| Keep Wraith for Cyclone (tie-break) | `MTG_NCK_CYCLER_CONSERVE` (idea-cyclone) | built, OFF |
| EE tutor / Grove targets | `MTG_EE_USER_PRUNE` | ON |

The three new prunes below do not duplicate any of these. None of them touches cast order, Remand, cycling choice, the
idle pass or the land drop. Land-drop and land-order canonicalisation belong to spd-prunefw's generic categories.

### 2.1 P1: Ulamog's cast-trigger targets are the opponent's (`MTG_DUEL_CYC_ULAMOG_OPP`, top-k levers)

* **Rule.** `CycloneDuel::CastTriggerTargetRestrict` keeps only the OPPONENT's classes.
  * The kept classes stay in the owner-declared threat order that `DuelBase::CastTriggerTargetOrder` already applies
    (E1a).
  * `MTG_DUEL_CYC_ULAMOG_TOPK=<k>` (EnvInt, 0 = off) also keeps only the first max(k, 2) opposing classes, and implies
    the opponent-only rule.
  * `MTG_DUEL_CYC_ULAMOG_TOPK_FCAST=<k>` does the same inside forecast games only, and takes precedence there. This is
    the opponent-model variant: it simplifies the Cyclone that EE forecasts without narrowing real Cyclone play.
* **Confounders** (any one reopens the full menu, `spdprune::UlamogReopen`):
  * **K1, battlefield:** fewer than 2 targetable opposing permanents (counted from the classes themselves, so shroud,
    hexproof, and Sterling Grove plus Enchanted Evening are honoured). The trigger then has to take ours, and WHICH of
    ours is a real choice.
  * **K2, battlefield:** we control a graveyard-shuffle Eldrazi (`put_into_graveyard_shuffles_graveyard`: Emrakul, Ulamog
    the Infinite Gyre). The engine's contract names destroying our own Emrakul as a refuel line.
* **Soundness class.** A lossy prune (near-dominance). The engine contract at `DecisionProvider::CastTriggerTargetOrder`
  says explicitly that opponent-first is not a proven dominance. In this list no own permanent profits from being
  exiled or destroyed except through K1 and K2. The usual exceptions (an opposing O-Ring or Wave holding our card) are
  OPPOSING permanents, so they stay offered. Top-k is lossier, because it trusts the threat order.
* **Engine hooks** (restrict-only, default no-op for every other provider):
  * `DecisionProvider::CastTriggerTargetRestrict` and `CastTriggerOwnTargetsPruned` (DecisionProvider.h).
  * They are called in `CastTriggerTargetClasses` (SpellEffects.h). The search width and the shared resolver read the
    same restricted list, so a rank decodes over the list it was sized on. It is never called for a human chooser
    (`g_play_loyalty_chooser`) or for the untap-pump list.
  * A drop-only guard rejects any provider output that adds classes or reorders them.
  * At the width site (TurnSolver.cpp ~115496), the plan's own additions stop counting as new singletons when own
    targets are pruned. Without that, the width would overshoot into clamped duplicates.
* **Known edge.** The K1/K2 verdict at the root sizes the width; the verdict at resolution picks the list. If a plan
  changes the opposing board before its Ulamog (Toxic Deluge first, say), the two can disagree:
  * Root restricted, resolution full: ranks reach only the front of the full order, which is opponent-first.
  * The reverse: ranks clamp onto duplicates.

  Neither case is unsafe.
* **Human play, the unpruned gate, and "do nothing more"** are untouched.

### 2.2 P2: take the free cast (`MTG_DUEL_CYC_TAKE_FREE`)

* **Rule.** `CycloneDuel::FreeCastTakeDominated` also returns true for every creature or replacer hit. In this list
  those are the only hit types: Emrakul, both Ulamogs, Curator and Street Wraith for a creature cycle, and a Cyclone for
  a spare Cyclone's cycle. So the seed emission drops the DECLINE pin, and a decline pin at resolution takes. Declining
  sends the hit to the bottom with the walked cards, so taking is at least as good unless the permanent itself hurts us.
* **Confounders** (the hit keeps its decline pin, `spdprune::TakeReopen`):
  * **C1, battlefield:** an Ulamog whose trigger needs more targetable opposing permanents than exist (it would take
    ours).
  * **C2, battlefield:** a legendary hit whose name we already control (the legend rule). This is the base rule's own
    exception, kept conservatively even though an Emrakul cast still triggers the extra turn.
  * **C3, battlefield (added by spd-remand after the USER's answer to Q2):** a control-exchange watcher on either side
    (`enters_exchange_control_shared_type`: Confusion in the Ranks). Census tag `fc_reopen_exchange`.
* **Soundness class.** A lossy prune (near-dominance; the contract calls it "a dominance RESTRICTION owned by the deck").
  The take-and-Remand pin is untouched: that is the idea-cyclone Q2 question.
* **Interaction with P1.** P1 and P2 compound. A seed that loses its decline twin also loses that twin's rank fan.

### 2.3 P3: EE's Wave windows in the forecast model only (`MTG_EE_FCAST_WAVE_WINDOWS`)

* **Rule.** Inside a forecast game (`bindlog::t_in_forecast > 0`), EE's own-main Parallax Wave targets follow the
  prunes-ee rule `WaveOwnTurnTargetAdmitted`.
* **Confounders** are the rule's own exceptions, which reopen a target:
  * the creature benefits other creatures: a lord, a cost reducer, team mana, or an others-ETB watcher (from the duel
    card roles table, or a lord copy);
  * it is a mana creature;
  * in main 1, it could block an attacker of ours;
  * it is unclassified (fail safe).

  Our own targets, the loop sweep, and every opponent-turn window stay.
* **Why forecast-only.** The USER has not ruled on `MTG_EE_WAVE_WINDOWS` for real play (prunes-ee Q-B1/B2). P3 lets the
  opponent model be simplified independently; only the forecasting side's fidelity is at stake.
* **A new play input.** `bindlog::t_in_forecast` was a diagnostic thread-local ("nothing in play reads these"). P3 and
  P1's `_TOPK_FCAST` read it. PlayForecast's own scope sets it, on the thread that plays the forecast game.
* **Soundness class.** A lossy prune of the forecast model.

### 2.4 Census (`MTG_DUEL_PRUNE_CENSUS=1`)

This uses the same env name that spd-prunefw plans for its census mode. With a prune OFF and the census on, each site
computes what the prune WOULD remove and counts it, without changing anything. With the prune ON, it counts what it
removed. One line is printed at process exit:

```
[spd-prune-census] ula_calls= ula_reopen_k1= ula_reopen_k2= ula_classes=<in>-><out> ula_width=<in>-><out>
  fc_calls= fc_new_dominated= fc_reopen= eew_calls= eew_targets=<in>-><out>
```

(It is one line in the log; it is wrapped here.) `ula_width` counts options over 2-target multisets, the engine's count.
The calls include resolution-time reads (executor, rollouts), so read the ratios rather than the absolute counts.
`fc_calls` counts per library hit per seed, so it is inflated. Its ratio `fc_new_dominated / fc_calls` is the useful
figure.

### 2.5 Framework interface (for the merge with spd-prunefw)

spd-prunefw's branch has no commits visible yet (`git log wip/spd-prunefw` = the base). So every site calls a thin local
helper in `src/ai/duel/SpdPrunes.h`:

* `spdprune::Gate(prune_on, reopened) -> {apply, count}`;
* `spdprune::CensusOn()`;
* `spdprune::Stats()` counters.

The confounder predicates are pure functions over small facts structs (`UlamogFacts`, `TakeFacts`) built by the provider
(`CycloneDuel::UlamogFactsOf` / `TakeFactsOf`). At merge time:

* `Gate` maps onto PruneGate's per-site verdict;
* the facts builders map onto Confounders' library / hand / battlefield readers, where those exist;
* the census counters fold into its census record.

No call site needs to change shape.

## 3. Expected CPU removed (estimates; the census replaces them)

The assumption: root-menu width drives a search's cost roughly linearly (the FIT probe, calibration and rollout passes
each walk the root options). The fraction of options the axis carries in axis-live decisions is not in the traces. I take
30-60% for P1 and 40-70% of seed-bearing plans for P2.

| prune | reach (set 11) | options removed in reach | CPU removed (set 11) | share of set 11 (531 h) |
|---|---|---|---|---:|
| P1 opponent-only | own 41.7 h + forecasting 123.7 h | 20-55% own; 12-35% forecast | ~8-23 h + ~15-45 h | **~4-13%** |
| P1 + top-k=3 in forecasts | the same | slightly more (62-79% cut vs EE becomes ~78-90%) | + a few h | +~1% |
| P2 take-free | own 14.2 h + forecasting 100.6 h | 15-35% own; 10-25% forecast | ~2-5 h + ~10-25 h | **~2-6%** |
| P3 EE forecast Wave | forecasting EE 20.4 h | 10-30% | ~2-6 h | ~0.4-1% |

Combined that is roughly **8-19% of set 11**, or 12-30% of the Cyclone pairings' 335 h. It is concentrated in the
worst half-turns (EE forecasting Cyclone; Cyclone's T7-T8 Ulamog turns vs Stompy). The forecast-side figure depends on
how much of a counterfactual forecast game's cost is Cyclone's root menu, as against the rollouts.

What P1 does NOT cut: removal counterfactual games keyed on which opposing permanents Ulamog takes. Opponent-only keeps
every opposing pair; top-k reduces those too.

## 4. Designs not built (ranked)

* **D1. Fetch-crack order canonicalisation** (Cyclone's Scalding Tarn; EE's Windswept Heath and Wooded Foothills).
  * Evidence: AB__*__Stompy__Cyclone__01 seq 133 shows `Seething Song + Ulamog + Scalding Tarn(x1)` and `Scalding
    Tarn(x1) + Seething Song + Ulamog` as separate top lines with the same value.
  * Rule: a crack goes immediately before the first action that reads the library or needs the fetched land's mana, else
    first.
  * Confounders:
    * a known library top (a Ponder / Brainstorm keep, `Library::KnownAt(0)`): the crack's shuffle is then a decision;
    * a Brainstorm in hand (crack after it, to shuffle away the put-backs);
    * a shuffle punisher on the opposing battlefield (duel roles `punishes: library_shuffle`, Cosi's Trickster).
  * Soundness: a fold by information-set equivalence. The two library orders differ only in hidden order, so only
    clairvoyant lines are lost.
  * This is a GENERIC category (every fetch deck), so it belongs in spd-prunefw's land-order work. It is handed over here.
* **D2. Opt Cyclone into `PrunesRitualWithoutSpend`** (sound dominance). A plan casting Seething Song with nothing else
  costing mana is dominated, because nothing in the list rewards casting a sorcery (no storm, prowess or graveyard
  count). The premise check is the Shadowborn one. It is small: only pure-Song subsets.
* **D3. Dig before ritual.** A plan casting Seething Song before a Ponder, Brainstorm or Brainsurge whose cost the Song
  does not pay is weakly dominated by the dig-first order, because the breakpoint after the dig re-solves with the card
  seen. Confounder: the dig's cost needs the Song's red (Brainsurge's generic).
* **D4. EE Wave-activation order canonicalisation.**
  * Two own-turn Wave exiles of opposing creatures commute (the same final state), but they are searched in both orders
    through the breakpoint tree.
  * The rule needs an engine record of "exiled by this Wave THIS turn" (a per-link turn stamp on `FadeExilePermanent`'s
    link), which the state does not hold today. With it: keep ascending card-number order among this turn's opposing
    exiles.
  * Confounder: an exiled creature with a leave-the-battlefield or dies value (duel roles `dies`).
* **D5. EE land-Aura host canonicalisation.**
  * Keep the first untapped and the first tapped host per Forest and non-Forest group, in `LandAuraHostOrder`'s spread
    order.
  * Reopen against a land-hate list: duel roles `punishes: forest_host_aura` (Spreading Seas, Tide Shaper), or a
    land-destroy interaction (Terastodon).
  * The hook exists (`LandAuraHostCandidates`). The value is small: 2-4 host classes per Aura.
* **D6. Cyclone walk order among creature cyclers** (Wraith before Curator). These are real trade-offs (2 life vs {U}
  vs a castable 4/4), already ordered by the conserve tie-break. Not a prune.

## 5. Validation plan

1. **Census first, with no play change.** Run `MTG_DUEL_PRUNE_CENSUS=1` on idea-cyclone's census repros (manifests from
   `logs/duel/ideas/cyclone/mk_census_repro.py`):
   * A S11__EE__Cyclone__01 to r2;
   * E S11__Stompy__Cyclone__00 to r2;
   * B S11__Cyclone__EE__01 to r4;
   * C S10r__Cyclone__EE__00 to r2;
   * D AB__ctl__Stompy__Cyclone__01 to r7.

   For P3, add S10r__Stompy__EE__01 to r5 (Wave out; Stompy forecasting EE).
   * One process per repro, in the small-job lane, so each census line is attributed.
   * Also run the `MTG_DUEL_CYC_OPT_CENSUS` line alongside, for the seed and visible shape.
   * Read `ula_width`, `fc_new_dominated/fc_calls` and `eew_targets`.
2. **Flag-off identity.** The same two cheap repros (A, E) with the census on and off must give an identical digest and
   identical traces: the census path returns the input list untouched. The levers are read once (static) and gated
   before any edit. Each default-OFF path returns before changing anything, as the unit tests' "levers off" cases show.
3. **Play repros with each lever on:**
   * P1 on D (seq 131-133, T8): expect root options per world to fall from ~5,000 to a few hundred, and the chosen line
     to be the same or better;
   * P2 on B (S11__Cyclone__EE__01 seq 89: held Cyclone, 2 Song, Curator, Wraith);
   * P3 on S10r__Stompy__EE__01 r5.
4. **A/B.** One pooled `mtg --batch` with heurarm per-job arms:
   * arms: {ctl, P1, P1+TOPK_FCAST=3, P2, P1+P2} on Cyclone's four pairings, both seats;
   * {ctl, P3} on EE's four pairings;
   * held-out seeds, scored on win % (USER: optimise win %), with per-move CPU from `scripts/duel_move_cost.py`;
   * `MTG_PGO=0` on every arm for wall-clock.
5. **Large-budget check.** Every game an arm loses or slows gets a DPE / d8 b0 replay, to check that the removed lines
   did not hold its best line. Clairvoyant losses are not regressions. Per the 12-22 cautions, confirm any real loss on a
   separate seed set, and check the opponent's side (its forecast model or responses) as well as ours.
6. **Then the USER's agreement** (section 6). Until then every lever stays OFF.

Risks:

* P1's top-k trusts the owner threat order.
* P2 could miss a decline that was right for a reason nobody has named.
* P3 reduces forecast fidelity exactly where EE's Wave changes the opponent's combat.
* The `bindlog::t_in_forecast` read turns a diagnostic into a play input, as noted in 2.3.

## 6. Questions for the USER

**Q1. Ulamog's cast-trigger targets: prune to the opponent's permanents (P1)?**

* Today every Ulamog cast, and every cycle seed whose Cyclone walk could hit an Ulamog, searches 2-target combinations
  over BOTH boards. Our own lands are one class each, so late turns reach 30-69 combinations per plan. The AB Stompy games
  reached 4,771-6,656 root options in one world, where a player would consider 1-3 combinations.
* The rule keeps the opponent's permanents only, in the threat order the owner declared. It reopens the full menu when:
  * fewer than 2 opposing permanents can be targeted, so the trigger must take ours; or
  * we control Emrakul or Ulamog, the Infinite Gyre (the destroy-our-own refuel line).
* Estimated saving: ~4-13% of set-11 CPU, mostly in the worst Cyclone and forecasting-Cyclone half-turns.
* A stronger variant keeps only the top k opposing permanents (k = 3 recommended), either everywhere or only inside
  forecasts, where it simplifies the Cyclone that EE forecasts.
* **Recommended default:** OFF until the census and A/B are in. Then adopt opponent-only everywhere, and top-3 inside
  forecasts only.

**Q2. Cyclone's free cast: always take it (P2)?**

* When the walk hits Emrakul, an Ulamog, Curator of Mysteries, Street Wraith or a spare Cyclone, the search also tries
  declining it (the card goes to the bottom). That doubles every cycle line.
* The rule always takes, except:
  * an Ulamog whose trigger would have to exile our own permanents; or
  * a second copy of a legend we already control.
* Is there any other case where you would decline a free Eldrazi, Curator or Wraith?
* Estimated saving: ~2-6% of set-11 CPU.
* **Recommended default:** OFF until the A/B. Then adopt if it is net >= 0 on win % for every Cyclone pairing.
* **ANSWERED (USER 2027-01-02 ~14:05Z, verbatim):** *"I can't think of any reason to decline honestly. Maybe there would
  be one in the future, but at the moment nothing occurs to me. Maybe an example could be something weird with Confusion
  in the Ranks, but even then I would usually rather cast my creature (especially the Eldrazi that come with on-cast
  abilities and try to keep them for a turn cycle."* So: no known reason to decline; Confusion in the Ranks on either
  side is confounder C3 (built on wip/spd-remand). Adoption is still gated on the census + A/B (+ DPE on any loss).
* **USER, ~14:10Z (verbatim):** *"The other reason you would typically prune that is that you always have the option to
  not cycle in the first place, so it would need to be either that you found something you didn't want (which already
  requires exceptional circumstances) but you would have taken something else or that something changed in the meantime.
  (which is very rare because most things that impact this would be permanents and most of those do not have flash)
  Note that there are cases we cannot cast the spell because of board state such as both Teferi cards we have, but in
  those situations we have no choice to make."*
* **Checked: P2 never removes the only remaining outcome when the cast is illegal.** `ResolveCycleFreeCastChoice`
  (SpellEffects.h ~84565) returns `kCycFcDecline` when `castable` is false, before it reads any pin or the dominance rule.
  `castable` is `CycleHitCastable`: nonland, a cast left under a restrictor, and `FreeCastHasLegalTargets`. So an
  uncastable hit resolves as "not cast" with P2 on or off. Caveat: Teferi, Mage of Zhalfir's lock ("each opponent can
  cast spells only any time they could cast a sorcery") is itself NOT modelled yet (its cards.json note defers it to the
  cast-lock package, P11's `CastLocked`). When that lands, it must feed `CycleHitCastable`, and then P2 is still safe by
  the same early return.

**Q3. Narrow EE's Parallax Wave only in the forecast model (P3)?**

* The windows rule for EE's own-turn Wave activations (`MTG_EE_WAVE_WINDOWS`, prunes-ee) is still awaiting your ruling
  for real play (Q-B1: mana creatures; Q-B2: "via ETB").
* P3 applies the same rule only when another deck forecasts EE. It saves ~2-6 h of set 11 and leaves real EE play
  untouched.
* If you adopt the windows rule for real play, P3 is redundant.
* **Recommended default:** OFF. Decide together with `MTG_EE_WAVE_WINDOWS`, and use P3 only if you want the real EE
  unrestricted while its forecast model is simplified.

Information, not a question: D1 (fetch-crack order) is the USER's "order doesn't matter" class in its clearest Cyclone
instance. It is generic, so it has been handed to spd-prunefw.
