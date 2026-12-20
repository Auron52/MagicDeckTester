# Splitting class (c), "payment re-decided after the search" (2026-12-20)

This is read-only research. No source, default or run changed. Inputs: `fix-history-native.md` and
`fix-history-protoA.md` in this directory, the `docs/design/` files named in their headers, the commits on
`origin/phase-1-2-deck-analyzer` and `wip/mana-proto-a-*`, and the source in this worktree (HEAD `daa31c960`). Two
Opus research agents extracted the per-row evidence, one per system. I re-checked the code facts and the key commit
messages directly: 015bb79d9, 8a24bb500, c2d7d3ff5, 56f21c37a, 8521da210, the payfix doc and §30.1.

## 0. The code question: do the search's apply and the executor use the same payer?

**They share the per-cast payer, but they are two separate apply implementations.**

* **The payer is shared.** Every payment ends in `TapForCostShared` (`src/ai/ManaPayment.cpp`, declared at
  `ManaPayment.h:608`).
  * The executor reaches it through `AIEngine::TapForCost` (`AIEngine.cpp:11108`).
  * The search's apply reaches it through `TapForCostDirect` (`TurnSolver.cpp` ~72716).
  * The two call shapes differ only in an accounting pool pointer and the `honor_legacy_cco` measurement hatch
    (`MTG_LEGACY_CCO_PAY`). The header says this function was "formerly a twin ... kept in lockstep by comment
    discipline".
* **The applies are two.**
  * The search, the rollout and horizon playouts apply a plan with `ApplyPlanDirect` / `ApplyPlanDirectBody`
    (`TurnSolver.cpp` 80536 / 80612-90298, about 9,700 lines). Its cast step is the `apply_one` lambda (82679).
  * The executor plays the chosen plan in its own code: `AIEngine::TakeTurn` (`AIEngine.cpp` 3711-10417, about
    6,700 lines), its `cast_by_name` lambda (5866), and `AIEngine::CastSpellFromHand` (11151). It has its own
    breakpoint-continuation appliers (`resolve_draw_breakpoint` 6863, the pod chain, site 9) and its own
    `replay_recorded` for committed records (6431).
  * `TurnSolver::ApplyPlan` (= `ApplyPlanDirect`) is called from `TakeTurn` only on side routes: combo-off, free
    casts, probes and trial copies.
  * Lockstep is a convention: 289 "twin" comments in `AIEngine.cpp` and 1,089 in `TurnSolver.cpp`.
* **The payer learns about the line only through thread-local scopes.** Examples are `LineUnpaidCostScope` /
  `g_line_unpaid_cost`, `LineSeqScope`, `LineReducerCreditScope` and `LineOpensUnseenScope`. `ApplyPlanDirect` binds
  them. The executor binds them separately, through `ExecBindContinuationLine` (`AIEngine.cpp` 553) and record fields
  such as `rec_line_hold`.

So both sub-mechanisms are possible in native:

* **c1** happens whenever the two applies hand the shared payer a different bill, board or scope.
* **c2** shows up in both worlds by construction, because both call the same line-blind payer. A stranding payment
  therefore strands in the search too, and the line is "unfindable at any budget" (015bb79d9).

## 1. Native class-(c) rows split into c1 / c2 / c3

Tag key: APPLY-DROP means "the engine's payment drops one of its actions, although a legal order + payment realises
all of them; the search scores the smaller plan believing it scored this one" (`docs/design/mana-completeness-oracle.md:33`).
That is a description of a lockstep failure (c2/c3), not of c1.

| # | fix | sub | commits | evidence | conf |
|---|---|---|---|---|---|
| 3 | EDF {C} conserve (not adopted) | c3 | 1 | FU §2: autonomous EDF paid generic with {C} first and "starved its pool of the {C} the deck-out kill spends". A source-rank question, not a strand within one line | med |
| 5 | Lake crack victim pin | other: single-bill payer incompleteness | 1 | 5359ac24f: "a {4}{B}{R} Sire of Insanity was unpayable although Crypt {R} + {B}{B}{B}{B} + a floating {B} pays it". One cast, no later cast involved | high |
| 9 | Jumbo 5m/5n | other: menu widening (5m) + g (5n order rule) | 1 | CP:191: the rise is "a payment-path defect that the new menu exposes"; #10 fixes that defect | high |
| 10 | 5o HASTE_HOST_DRAIN | c2 (in an applier step, not the per-cast payer) | 1 | CP:200: `ApplyManaUnlockEquips` moved Greaves off the untapped Elf, so "its re-tap ... was stranded; Tooth and Nail dropped" | med |
| 13 | 5d excess-release | c3 | 2 | CP:522: give back "MANA over the bill" (DOMINATED-CREATURE/LAND); TERA_DRAIN: "Terastodon ... ate it untapped" | high |
| 16 | INT-14 PLAN_JOINT_PAY (dropped) | c2 | 2 | ca99d3d1c: "when an AI plan ... comes up short ... the whole bill pays in one solve, pay it jointly"; analysis-Morph.md:1009 "both worlds drop it in lockstep" | high |
| 17 | LINE_SPARE_DEPLETION | c2 | 2 | 015bb79d9: "Hunt 1's {U} tapped the Skerry ... Hunt 2 was unpayable -- in executor, rollout and walks alike, so the line was unfindable at any budget" | high |
| 18 | LINE_SPARE_FILTER_FEED | c2 | 2 | b8e714377: the line-spare SHORT test, so that the "{U} floats for Hunt" | high |
| 20 | PAY_SAC_LINE_RESERVE + OPS_FIXED_REVEAL | c2 (+a) | 1 | e0b9de5f7: a "Treasure that is the line's last source of a colour the rest of the line owes taps after every other land"; OPS_FIXED_REVEAL is an order-walk pricing fix (a) | med |
| 21 | Fungus DOMINATED-CREATURE series | c3 (3 commits) + other:a bill error (1) | 4 | 5a191a14f: paid with "a lasting 1/1 Saproling ... while five Burst tokens the plan's own activation kills stood untapped"; 4bf18e485 "billed Fungus Frolic at Brightcap Badger's {3}{G}" | high |
| 24 | Prevent Damage BATCH_BARBS / HARM_LINE_REPAIR / FLOAT_FLUSH | mixed: c2 1, c3 1, d 1 | 3 | 0b9562f5e: "both ... strand a later cast of the line" (c2). 85d707f24: declines a whole-turn batch prepay that is dominated (payment timing, c3). c628093e1: "a payment's pain was ONE batch checked by the SBA before any Tamanoa gain", a CR 605.3a modelling fix (d) | high |
| 25 | LINE_REDUCER_KEEP | c2 | 1 | b99071691: "stranded the Dragon's {R}{R} ... Both apply worlds and the payer walks now bind the line's reducer credit" | high |
| 26 | LINE_KEEP_ALL | c2 | 1 | d076e70a5: "Land's Edge took Thundering Falls, the only {U}" | high |
| 27 | LINE_KEEP_ROCK | c2 | 6 | a475e52a4: "line-keep rung on rock lines, rest judged with the rock on board" | high |
| 28 | LINE_KEEP_CRIT | c2 | 2 | b9b461ee6: "the greedy pays a pip with the last source of a colour the rest of the line owes" | high |
| 34 | Dragonstorm APPLY-DROP rounds 1-5 | c2 | 12 | dragonstorm-apply-drop-2026-11-26: "executor, rollout and the payability walks move together"; round 5: "every turn-loser fails at the payment of the OPENER, which reads no later demand" | high |
| 37 | Worldfire per-line rules | c2 ~46, other:order ~15, other ~4 | 65 | worldfire-apply-drop-2026-11-25.md:33: "each is a payment the greedy makes that provably drops a cast of the line the search chose, while another payment of the same sources casts it. It is not a modelling gap either." See the breakdown below | med |

**#37 breakdown.** The commit bodies are empty, so this classifies about 99 Worldfire commit subjects from 11-24 to
12-10 and the `MTG_WF_*` flags on origin. There are 77 flags, not the table's 32.

* **c2, about 46 commits.** These are colour holds, reserves and banks (28 flags), payer trials and searched
  payment-mode siblings (22 flags, carried on the plan as `tapmode_choice`), and prepay skips. Many protect a cast
  that a cantrip breakpoint makes visible in hand rather than one the line declares. wf-handoff2 places the residual
  misses at "need-later casts after a cantrip breakpoint".
* **other:order, about 15 commits.** These are `_ORDER` flags that keep alternative cast orders on the menu against
  APPLY-DROP-ORDER. That is class a/g, not c.
* **other, about 4 commits:** oracle-only commits, the Irencrag cast cap, and a fetchland hint.

**The c part of rows tagged "a (+c)":**

* #31 Merfolk: c2 (`SCALED_LAND_ROUTE`: Sol Ring's {1} took City's {C} and "Prophets DROPPED") and c3
  (`PAY_REFINE_SCALED`, a strict-subset refine).
* #35 Beasts: c2 (`DEVOTION_FED_OVERPAY`, "when the scaled-land route proves the cheap payment strands the rest of
  the line").
* #36 Worldfire line levers: c2 (CONT_LINE_KEEP/SEQ, SEQ_WALK, KEEP_MAKER: "shared payer, both apply worlds, every
  budget; each replaces only a payment that strands the rest").

### c1 in native: none in the tabled rows, but it exists under another instrument

The mana chain was driven by the mana-clean gate (APPLY-DROP, DOMINATED, ENUM-GAP). Search-versus-executor
disagreements are caught by a different instrument, the FD oracle (`fd-diverge`, "lockstep" fixes). That is why
those disagreements are absent from the table, not proof that they are rare. Cases found in the same period:

* **56f21c37a (10-27, Cyclone).** `AIEngine::PerformDigFull` refused a cycle on a `ManaPool::CanPay` pre-probe that
  books a filter land only by its own taps. The rollout paid the same cycle through `TapForCostDirect`. Result: "a
  proven turn-7 kill was realised as no win".
* **Cyclone FD107008 (10-31), cyclone-completion-checkpoint.md.** The rollout's Remand ran with "traits=null, mid=0"
  while the executor had "live mid=1", so the scarce-colour rank paid Steam Vents+Mountain in one world and Steam
  Vents+Watery Grave in the other. The cause is a scope that closes in one world only.
* **8521da210 (11-13, Boars).** The rollout's continuation record lacked `Action::emerge`, so the executor's
  `replay_recorded` hard-cast Decimator at {10}.
* **The has_x bill (payfix-1544185.md:86, native, still open).** The executor's `CastSpellFromHand` clears
  `has_x` and the search's apply keeps it. `ExactLineFloatAfter` runs only when `has_x` is set and
  `ScaledFedFloatAfter` only when it is not, so "for X spells the two worlds can take different native fix-up
  paths even with A off".
* **A deliberate seam.** `MTG_LKR_PLAYOUT_OFF` (#29) skips the line-keep rung in horizon playouts while the executor
  runs it. The crit-mode interaction surfaced at landing (f7d442ebb) and was exempted.
* **Two runs of an executor-side probe that left state behind** (realpay-safe-status.md):
  * Breaching gi21: a negative mana-cache entry stored by the probe made the executor's payment fail.
  * Alchemist gi818: an `aaroute` memo verdict stored by the probe was reused by the executor.

## 2. Prototype A's class-(c) rows split into (i) / (ii) / (iii)

| row | § / commits | root | evidence | conf |
|---|---|---|---|---|
| 6 | §10, 134363e35 | i (+ii, minor iii) | §10: the certificate is a second payer for "A-marked plans", installed by "The search's `ApplyPlanDirect` and the committed executor". (ii) "converts each derived entry's `step N` label to its pinned mana bill". (iii) "impossible final-plan land projection" | med |
| 7 | §11, §12a, §12b; d102defde, 474ec4609, d0d5166fa | ii | §11 "picks an untap set but did not carry that choice to the engine"; §12a labels a Generator Servant cast `{1}{R}` "but the engine has already taken its haste-tagged {C}"; §12b `HandNumber` read `hand_index` on the initial query hand | high |
| 8 | §14, 0a039ac95 | ii (+i) | Draw plans: "An explicit continuation remains Unmodeled; any extra payment exhausts the strict script and rejects it" | med |
| 17 | §29.2, ce0a17d0c | ii (+i) | The certificate must "respect its plan's spending context" by calling native `PaySacSpendableNow` (fresh Treasure); "a correction to certificate validation, with no resource-flow or source-effect rewrite" | med |
| 18 | §30.2-30.7; 9117075f3, f47311b17, c256fad0d, 0bb84fed8 | i (+ii in §30.6) | §30.1 "ApplyPlanDirect skipped the plan-level certificate whenever a recording sink was present ... AIEngine installed the certificate"; §30.5 "CastSpellFromHand ran heuristic tap-ahead without serving the certificate"; §30.7 "selected a plan using the state of a different payment" | high |
| 20 | §35.1-35.3; 543392c78, bee5c867b, 306a362d6 | i (+iii, +ii; bee5c867b is e) | §35.1 a legal memo was "bypassing" the autonomous hold policy; §35.3 "A omits that source [Nykthos's free C face]"; the fix "retains the ordinary no-drop path in both apply contexts" | med |
| 24 | §51, §54; 3353110d1, 6d2a4e12d | ii (+i) | §51 "RealiseAddedManaOrder then refused bp_choice children and nonempty recorded continuations"; §54 "SAFE recording must reproduce the exact land actions" | med |
| 31 | §123, d8215273c | i (+ii) | "The scoring path excluded capturable plans from certificate repair, although complete execution repaired them"; it "revisits ... §30.7" | high |
| 34 | §140-143, d488513ee | i (+ii) | A child "receives Unmodeled('breakpoint continuation'), so complete replay loses the prefix repair ... The base and child then execute different cast prefixes" | med |
| 36 | §153, §160, §161; 27ba2a3fa, 205074f8a, adb758cff | i (+ii) | §160 "executor Wild Growth temporarily marks Hub5 tapped while its SAFE script explicitly requests that same host"; §161 certifies a prefix and "observes only the engine's existing suffix payments" (a mixed line) | med-high |
| 37 | 8a24bb500, 1bb6d5635 | i (+ii) | 8a24bb500: "the search's ApplyPlanDirect realised it before the land was played ... the search scored one order and the executor played another"; 1bb6d5635: the site-9 `bp_at` shift | high |
| 40 | c2d7d3ff5 | i (+ii) | "On that recorded plan AddedPlanPaymentScript could not certify ... The executor paid with the old payer, tapped Kitchen for {G}, Cloud of Faeries and Emiel dropped" | high |
| 52 | b8e0c1e0c | i / ii, split 1:1 (i by title) | AA: the SAFE hook matches `opt.what == cost_in.ToString()`; the certificate label is `{X}{4}{U}` but "the executor's `CastSpell` clears `has_x`", so it is abandoned at Stroke (ii). Niv: the probe "re-solves its breakpoint ... the executor skipped the certificate the search paid with" (i). Verdict line: "the search and the executor disagree. The model does not over-count." | med |

No row is primarily (iii). Model gaps show up only as secondaries: Nykthos's free {C} face (§35.3), the
virtual-Forest projection and permissive untap select (§10), and EDF's Clue crack (§11, carried as class d).

**Mapped onto the native split:** A's (i) rows are A's own c1, where the search and the executor take different
payers. They have the same shape as native's FD/lockstep defects, but every A-off/A-on boundary and every SAFE-context
check adds another of them. The certificate is line-aware by construction, so it does not have native's c2. Its
(ii) rows are certificate-to-engine translation, a cost native does not pay.

## 3. Facts

### 3.1 Counts

**Native, the 17 rows tagged c (107 commits):**

| sub-mechanism | rows (primary) | commits | commits excl. #37 |
|---|---|---|---|
| c1 search vs execution disagree | 0 | 0 | 0 |
| c2 payer blind to the rest of the line | 11 (#10, 16, 17, 18, 20, 25, 26, 27, 28, 34, 37) | ~77 (72%) | 31 of 42 |
| c3 dominated / worse valid payment | 3 (#3, 13, 21) | 7 | 7 |
| other: a / order (g), single-bill incompleteness, menu widening, d | 2 (#5, 9) | ~23 (#37 order ~15, #37 misc ~4, #5, #9, #21 a, #24 d) | 4 |
| mixed | 1 (#24: c2 1 / c3 1 / d 1) | (counted above) | |

The c parts of the a(+c) rows #31, #35 and #36 are c2 (plus one c3 lever in #31). c1 cases exist outside the
table (§1, last subsection). They are filed as fd-diverge/lockstep and are not counted here.

**Prototype A, the 13 rows tagged c (24 commits):**

| root | rows | commits (effort column) | hours | by commit, re-split |
|---|---|---|---|---|
| (i) coexistence | 9 (6, 18, 20, 31, 34, 36, 37, 40, 52) | 17 | ~23.4 | ~15 |
| (ii) translation | 4 (7, 8, 17, 24) | 7 | ~3.9 | ~8 |
| (iii) model gap | 0 | 0 | 0 | 0 (secondaries only) |
| (e, misfiled) | - | - | - | 1 (bee5c867b) |

### 3.2 Is there a route today that executes a fixed tap script for a whole line?

Partly. There are three mechanisms, and all of them script only the outermost payments.

1. **Viewer pre-taps.** `plan.human_pre_taps`, applied through `ApplyHumanPreTap` (`ManaPayment.h:1457`).
   * Coverage: human play only (`HumanPreTapEnabled() && HumanPlayActive()`, `AIEngine.cpp:255`). Taps are placed at
     positions in the human's sequence, and the payer then pays each cast from the float and taps the rest itself.
   * It is a partial script, not float-only. `ApplyHumanPreTap` is also the per-source tap route the other two use.
2. **The oracle's strict hook.** `manaoracle::Hook` and `ScriptedPay` (`ManaPayment.cpp` ~17733).
   * The engine's own apply (`TurnSolver::ApplyPlan`) runs on a copy. Every outermost payment (`t_pay_nest == 1` on
     `t_hook->target`) is served from the script through `PerformPayTaps`, then paid FLOAT-ONLY, so the payer adds
     no taps of its own.
   * Past the end of the script is the frontier. The oracle enumerates minimal payments there and re-applies the plan
     once per payment.
   * Use: analysis and diagnosis (the mana-clean gate and FD). Cost: exponential, held in check by node and decision
     budgets (`MTG_REAL_PAY_NODES` 600; five budget re-tunes over 22 days in native row #40) and by CAPPED verdicts.
3. **The SAFE hook.** `manaoracle::RealPayScope` (`ManaOracle.h` ~456) on the real board. An entry is used only while
   its bill label matches (`opt.what == cost_in.ToString()`) and its taps succeed. Otherwise the board is restored
   and native pays this payment and every later one (`abandoned`). Two users, both default OFF:
   * **`MTG_REAL_PAY_SCRIPT`** (`EngineFlags.h:1285`; executor only, `AIEngine.cpp` ~5668).
     * The oracle's dominating realisation of the plan replaces the search's own apply.
     * It never covers a DROP, a line that draws, reveals or casts a card the plan did not name, a combo route, or
       an armed damage board.
   * **A's `MTG_MANA_PLAN_CERT`** (`manasolve/Play.cpp:41`). Installed in BOTH `ApplyPlanDirect` (~80553) and the
     executor, but only for A-added plans whose ordinary whole apply fails ("preserve a complete ordinary payment;
     repair a failed whole apply"). Continuations get it through `BpPrefixSnap::safe_payment` and the ContPins
     `payment_script` (§153).

**What it does not cover:**

* **Mana decisions that are not payments stay with the engine.** These include untap targets (A §11), host
  reservations (A §160), heuristic tap-ahead (A §30.5, which needed `ScriptedTapAhead`), sacrifice victims and
  storage amounts.
* **Combat stays with the engine.** The combat heuristic reads the board the script left (gi287: Deathrite was held
  home because the script left Breeding Pool untapped; the fix was `MTG_REAL_PAY_ATTACK_PIN`).
* **Anything the line has not named yet.** Breakpoint continuations, draws and records need their own certificate.
  Recorded plans and selected children were the source of A rows 24, 34, 36 and 40.

**Its known failure modes:**

* **A label mismatch silently falls back to native.** Examples: the `{X}` display flag (b8e0c1e0c), the haste-{C}
  label (§12a) and the `step N` labels (§10).
* **One world installs the script and the other does not.** Examples: the recording sink (§30.1), capture (§30.7,
  §123) and the recorded child (c2d7d3ff5).
* **The script is installed on the wrong board or plan.** Examples: the pre-drop plan (§30.6), the ideal order on a
  pre-land board (8a24bb500) and the site-9 `bp_at` shift (1bb6d5635).
* **The executor-side probe leaves state behind.** The mana-cache negative (Breaching gi21) was fixed by
  `MTG_MC_FEED_ALT`. The `aaroute` memo (Alchemist gi818) is still open.
* **Paying a DROP plays an unevaluated line.** The first `REAL_PAY_SCRIPT` form was 17 slower / 0 faster
  (seed 1130001, 20,910 paired). The dominating-only form was 0 / 0 on 19,658 paired, wall +1.1%.
* **One hook per thread.** `t_hook` is a single pointer, and `PlanCertificateScript` refuses when a hook is live, so
  a scripted apply cannot nest a scripted probe.

### 3.3 Could the search's apply use such a script?

**Mechanically, yes, and it already does.** `ApplyPlanDirect` installs `RealPayScope` for A-added plans, keyed to the
state it is applying, which works on search copies. The constraints recorded in the code and docs:

* **Something must produce a script for each plan at each node.** In native the only line-level producer is the
  oracle, which is too expensive per node. In A it is the certificate, at the cost of a probe of the ordinary apply
  plus a certify step for each final plan.
* **The executor is a second apply world.** It must install the identical script at every matching point: the main
  loop, `resolve_draw_breakpoint`, the pod chain, site 9 and `replay_recorded`. A's (i) rows are exactly the points
  where it did not.
* **Horizon playouts (`GreedyPermit`) keep the per-cast payer.** `MTG_LKR_PLAYOUT_OFF` already makes them pay
  differently from the executor on purpose.
* **Continuations past a draw cannot be scripted before the draw.** A carries SAFE context into children instead
  (§140, §153).
