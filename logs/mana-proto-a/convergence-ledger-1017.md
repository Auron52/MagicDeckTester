# Prototype A convergence ledger, report §10–§164 (sessions 8/9 onward)

Read-only extraction from `docs/design/mana-proto-a-report.md` (8,192 lines). Branch head `807799aa5`, worktree
`.claude/worktrees/mana-proto-a`, written 2026-12-12. It continues the §1.1 per-fix table, which ends at session 7
with a rework share of 0/8. "§N" is a report section and "l.N" is a report line. Commit hashes come from the report
where it cites them; otherwise they are matched by subject from `git log`.

## 0. Method and what changed after session 7

* **The break measure changed.** §1.1 counted per-record verdict transitions on a fixed shadow corpus
  (`scripts/mana_regress.py`, OK/GAIN → MISS/FALSE-PAY). After session 7 the report never re-runs that tool
  (grep finds no later use). A fix's "breaks" are now game outcomes:
  * §10–§54: the off-identity control (96 games, original payer only) plus the repeated A-arm quality pools on seeds
    950000–950499 (ip500*, 13,500–18,000 games).
  * From about §59: a growing fixed control of prior witnesses with A arms included. It grows 48 jobs/168 games →
    680 games (§97, §100) → 716 → 756 games (§161, §163).

  So the numbers below are **seeds/games**, not record counts, and cannot be compared with §1.1's 3,339 / 3,111.
* **Break.** A previously-correct game result got worse in that fix's own control, quality pool or the next
  population run (a slower win or a lost win), or a correct unit assertion had to change. Not breaks:
  * Work-only or digest-only changes with the same win turn.
  * Census class re-labelling, e.g. §110's APPLY-DROP 0→236 is a truthfulness reclassification.
  * Assertions that encoded an old limitation (§161 l.8022, "obsolete boundary assertion").
  * Whole-lever-vs-original quality deficits that the report does not tie to a specific fix. These are tracked
    separately as `quality:`.
* **Rework column.**
  * **R** = the change altered the behaviour of existing shared logic that other decks' already-correct results flow
    through. This includes A-internal shared logic (bounds, admission gate, keys, ordering integration) and
    original-engine logic.
  * **R-eng** = R, but the shared logic was a pre-existing ORIGINAL-engine defect, fixed for both payers.
  * **A** = additive: a new field, callback, key component or gated branch in shared code, with old behaviour
    unchanged and its control exact.
  * **N** = per-case logic.
* **Unit of a "fix".** Every landed production code change in A's path or in the engine, including the ideal-order
  arm. Excluded:
  * USER-policy levers (AA/EDF holding, Hollow-first, native tail) and default-off CPU levers. These are listed in
    the levers line.
  * Diagnostic, audit, oracle and harness-only changes.

## 1. Production fixes after session 7 (chronological)

| § | commit | mechanism | gain | previously-correct results broken | work-only / neutral | rework |
|---|---|---|---|---|---|---|
| 10 | 134363e35 | A models Gold Rush's guaranteed Treasure, a fixed haste-grant order, and an undecided land drop at the gate; the broad land projection is narrowed to haste candidates | Mirror 10 seeds ENUM-GAP 18→0; Elves 9→2 | 0 landed. 1 caught pre-landing: AA 950158 T4→T5 under the broad projection, restored by narrowing. Ambiguous: Elves APPLY-DROP-ORDER 25→32 "need per-board classification" | ordinary play identical | R (minor): the old enumerator's scalar-bound bail is widened when augment is on |
| 11 | d102defde | R11: carry the selected cast-ETB untap targets in the certificate (`untap-lands` entry) | EDF replays 162/192→186/192 | 0 ("0 in six-deck audit", 0/6,000 held-out, l.861) | CPU +2.6…27% | A: callback in the common land-untap resolver |
| 12a | 474ec4609 | haste {C} take labelled in the certificate | Niv 59/78→74/78 | 0 | off identity exact | N |
| 12b | d0d5166fa | bind newly cast sources through the declared hand; memo key covers same-named copies | Niv 78/78; total rescues 42→43/49 | 0 ("No deck's passing count declines", all 9,000 ip500bind match, l.903) | — | A: shared binding/key (l.906) |
| 14 | 0a039ac95 | whole-apply certificate for draw plans (blanket draw-breakpoint exclusion removed) | turn-2 APPLY-DROP 28→0 | **1**: Mirror 950363 T6→T7 in augpc, "a budget-sensitive regression" (l.1051). Later fixed by §29.2 | Niv 950351 fingerprint only | N ("no earlier mechanic reworked") |
| 15 | 2e2efff2e | ordered extra bills per action (investigate → fused Clue) | EDF certificate failures 6→0 | 0 (10,500 held-out win turns unchanged) | 2 EDF fingerprints | N |
| 16 | ea493ee74 | sacrifice fodder through a live outlet, plus a bounded `outlet-retire` choice | Goblins 30145054 ENUM-GAP 1→0 | 0 (13,500 games, every win turn/fingerprint) | Goblins CPU +7…13% | A: canonical gates reused, new choice site |
| 17 | 41976da64 | ideal A–E mana order applied in the shared cast arrangement to ALL plans (ideal arm) | AA 950039 T5→T4, Mirror 950363 T7→T6 (§19) | **5**, found by the §19 held-out check: AA 950020 4→5, 950145 4→5, 950330 5→7, EDF 950050 3→4, 950311 3→4 | 7 fingerprints | **R**: mutated execution of old admitted plans (the cause) |
| 18 | b7f5d18cb | Aura-grown lands across consecutive ETB untaps; tap-before-untap scheduling; legacy-first class order | fixture proofs; no selected-game gain | 0 landed. Caught pre-landing: "normal augment lost four previous rescues" (l.1310) | EDF15 shadow unaligned | R (partial): A's general witness tap scheduling; legacy-first order kept to preserve old proofs |
| 19.2 | 2f86cb349 | ideal order realised only on marked A-admitted plans | restores AA 950020/145/330 and EDF 950050 | 0 vs augpc. AA 950039's gain disappears | 6 fingerprints | **R**: "contained correction with existing-case rework" (l.1413) |
| 20 | d3d286d37 | one default resource priority before the A–E constraints | all 5 §19 regressions match augpc; Elves 30000005 2/2 certificates; 8 Elves T4→T3 | 0 vs off/augpc. Ambiguous: Mirror 950363 ideal T6→T7 "temporary T6 gain is lost" | 4 fingerprints | N (iterates its own new ideal logic) |
| 22 | c66076b30 | finite self-untap (K≤250) as ordered internal events | 1 engine-payable K=2 line proves | 0 (13,500 match) | 2 AA fingerprints | A: resolver pre-tap callback |
| 23 | cd9458339 | colour choice scoped per pinned tap, not per source | U-then-G Alchemist proves | 0 (13,500 outcomes and fingerprints) | AA work | R (A-internal: colour scope) |
| 24 | a7b008ac5 | yield-window colour priority; canonical one-colour burst test | AA 950077 T6→T5; Sage FALSE-PAY fixed | 0 | — | N |
| 25 | 13cb80019 | A's resource summaries widen the old odometer ceiling; the old exact gate stands aside | 5 games faster (Elves ×3, AA 950435/950455) | **3 seeds / 5 arm-games**: EDF 950110 loses its T8 win (both arms); AA 950213 T4→T5 (both); AA 950251 T5→T6 (ideal), l.1679–1681 | CPU, e.g. Niv +5→+46% | **R**: old enumerator ceiling/gate under A |
| 25.2 | 9938e166b | finite summary for omitted soft extras | Mirror gate asks −23%, CPU −17% | 0 | — | N |
| 26.1 | 039585b0c | declared hand cycling priced by `EffectiveCyclingCostFor` | Ponder/Curator, Fluctuator/Meadow proofs | 0 | — | N |
| 27.3 | 5d82cb8f3 | stronger-Aura-first funding with a complete-line guard | EDF 950086 T5→T4 | 0 final. Caught pre-landing: §27.2's prefix-only variant wrongly refused a Sprawl line | guard 0.1–1.5% CPU | N |
| 29.2 | ce0a17d0c | safe pre-tap calls the existing `PaySacSpendableNow` fresh-Treasure policy | Mirror 950363 T7→T6; 955552 T6→T5 | ambiguous 1: ideal 955701 T4→T5 vs i32, but "already slower in augd" (l.2142). 2 fixtures re-pinned | 4 fingerprints | N |
| 30.2 | 9117075f3 | recording and committed applies must both pass the certificate | Mirror 955118 T5→T4 | **5 seeds / 9 arm-games**: EDF 950025/068/196/336 and Sea 950318 slower; "This intermediate fails per-deck quality" (l.2249) | — | **R**: certificate install route in shared `ApplyPlan` |
| 30.4–30.5 | f47311b17 | ordinary whole apply first; executor tap-ahead serves the certificate step | EDF 950196 → T4 | 0 (audit149 unchanged) | — | **R**: execution payment selection; live executor |
| 30.6 | c256fad0d | executor queries payment against the remaining plan after its land drop | EDF 950068/336, Sea 950318 restored | **3 seeds / 6 arm-games**: AA 950139/237/297 lose 1/2/4 turns (l.2364) | — | **R**: executor payment view |
| 30.7 | 0bb84fed8 | node-capable caller guard uses the hosted-site predicate | the 3 AA seeds back to T4 | 0. Left over vs off at §30.8: EDF 950025 (non-ideal), with AA 950213/251 carried from §25 | — | **R**. Author: "These four corrections rework the new certificate execution integration across its callers" (l.2396) |
| 32.3b | 21f9bdcae | coupled damage-discount bills only | first Midrange witness | 0 (control180 exact) | Midrange CPU +37.6% | N |
| 32.4 | cd100e385 | subset gate uses the provider's compiled order | second witness ENUM-GAP 1→0 | 0 | 8 fingerprints | A (partial): subset gate for this family |
| 35.1 | 543392c78 | admission requires strict + both-SAFE witness for held fresh mints | Mirror payer drops 86→0 | ambiguous: Mirror 955610's earlier A gain lost (l.2873) | — | **R**: A's admission gate and memo semantics, all decks |
| 35.2 | bee5c867b | remove duplicate optimistic walk credit | ideal overhead ~67%→39% | 0 (all 4,000 pairs preserved) | — | **R**: shared scalar walk bound (tightening) |
| 35.3 | 306a362d6 | keep the ordinary payment when the mint certificate fails policy | Nykthos counterexample admits | ambiguous (same 955610; 955701 pre-existing) | — | A: optional checker context |
| 36 | 432be7c13 | `feed_colors` allocation receipt (prerequisite) | contract only | 0 | identity exact | N |
| 37 | 6820a89dc | scaled sources (Nykthos, Three Tree City, Baldur's Gate) via canonical counters; selection-index bypass; board key extended | Beasts ENUM-GAP 2→0; Beasts 955409 T5→T4 | **1 seed / 2 arm-games**: Maze 955612 T5→T6 (control219). Maze deck mean fails. Recovered only under the native-tail lever (§38) | 1 fixture premise changed; 9,475 cache mismatches fixed before landing | **R**: "board key and selection-index condition are shared surfaces" (§37.4, l.3074) |
| 40 | f3a8f7624 | either-subtype (Merfolk-or-Wizard) reducer | Merfolk 975418/975899 T6→T5 | **3 seeds / 6 arm-games**: Treefolk 975479/882/902 T5→T6, "new losses with a neutral aggregate" (l.3466). Recovered only by the native-tail lever (§40.2), which gives back 3 gains | — | N ("contained missing-mechanic port", l.3449) |
| 46 | d5d2e7371 | ordinary nonpermanent flashback, native graveyard cost | 5 Gods wins restored exactly | 0 | identity exact | N |
| 47 | db1617b25 | pending-flashback receipt | 6th Gods win (995183) | 0 | — | N |
| 51 | 3353110d1 | keep the ideal main order with continuation metadata; no normalisation on resume | AA 995915 T8→T5 | 0 | — | **R**: "rework of the shared ordering integration … 0-rework labels must not be extended" (l.3855) |
| 54 | 6d2a4e12d | certified main prefix under an exact recorded land tail | EDF 995334 T6→T5 | 0 (only win-turn change is the target) | — | A (partial): certificate/continuation contract |
| 59 | fdbed9595 | reuse the hard-board UNMODELED fact before building queries | Hydras CPU −29.4% | 0 (40 jobs/160 games exact) | — | N |
| 64 | 6d47250ed | canonical `UntapLandHostsOfUncached` scans bare lands under a live global bonus | dropped Melira cast fixed | 0 (48 jobs/168 games incl. digests) | — | R-eng: ordinary-engine canonical helper |
| 65 | f51b54639 | typed lanes for global land-tap bonuses and timed arrivals | 11 red expectations green | 0 (168 exact) | Hydras 1020858 CPU 3.5→19.6 s (§65.2) | A: optional visitor argument |
| 67 | d24249a4d | cache the compiled enabler bit per board | −4.7% on the target | 0 | — | N |
| 68 | 6c7648925 | drop +1 life slack for land arrivals in the scalar bound | target −66.4% | 0 (168 outcomes exact) | 7 jobs less work | N |
| 78 | 243bd348f | pain faces from effective land definitions | 2 counterexamples | 0 (168 exact) | — | A: board-cache trait |
| 84 | cdbe3dd6a | flashback pricing without cloning `CardDefinition` | Gods 1060480 CPU −29.6% | 0 (176 games exact) | — | A: byte-equivalent refactor of shared pricing |
| 85 | f255733ac | live life-payment certificate refinement | Canyon/Mystic repaired; invalid Payable → Unmodeled | 0 (176 exact) | — | R (partial): "one shared memo-entry bound and post-model wrapper" (l.5423) |
| 86 | 47c0a95db | `rad_mode` land entry in the resource model and step key | EDF 1060398 T6→T5 in all 6 A contexts; FD 0/188 | 0 (176 exact) | target work | A: conditional step-key field |
| 92 | bb2f19781 | board-cache key adds graveyard fuel, equip/haste, counters | 505 live cache mismatches → 0 | 0 | FiveColour work only | A: shared cache key (dependencies added) |
| 96 | fb04d473b | key power-scaled sources by live yield | Marwyn temporary power | 0 (652 exact) | — | A: shared cache key |
| 108/113/115 | d9a80366d | Grove card data gains the C mana mode | 8/8 ORACLE-GAP removed | 0 (2,000 games exact) | 41 games work | N (card data) |
| 110 | 9f0cc88c8 | report an unpaid companion fee as a dropped action | truthfulness: CONTINUATION-DIFFERS 90→4 | 0 (680 exact) | "not universally work-neutral" (l.6478) | A: shared apply-failure reporting |
| 123 | d8215273c | capturable plans retain the SAFE certificate at snapshot sites | EDF 1199239 back to T4, severe FD removed | 0 in its 680 control. See the i91→i106 row below | 4 jobs work only | **R**: "revisits the shared certificate integration guarded in §30.7 … must not be extended" (l.6870) |
| 125 | 5106e083f | FIT reports the actual searched depth of the returned line | EDF 1199992 FD removed, still T7 | 0 | Fluctuator work | R-eng: shared proof/commitment accounting, both payers |
| 127 | da33d93e6 | aspiration state reset per game, not per thread | repeated-worker determinism | 0 | — | R-eng: search lifecycle |
| 128 | 55d7a699c | remove the EchoEdgeFold of crossing-land choices before a constant leaf | Maze 884 d8 T7→T6 (both payers) | 0 (680 exact) | — | R-eng: "count it as existing-engine rework" (l.7020) |
| 129 | 1b05d4c21 | end-step folds restored (Grace, Replenish, Soulstoke) | Soulstoke T3, Grace T4→T3 | 0 (680 exact) | — | R-eng: constant-leaf fold consumers |
| i91→i106 | (§123–§129, unattributed) | — | — | **2 seeds**: EDF 1060207 4→6 and 1060317 4→5 under A. These were T4 in whole651 (§116 EDF 2 earlier / 0 later, l.6662); they appear later in whole798 (§138, l.7316). Not in any fix's 680 control. The report does not name the causing change | — | repaired by §141/§143 (R) |
| 135 | 52fc030e6 | Grove sweep gift × opposing heads | 2HG T3 kill (useful d8 miss) | 0 (4 digests corrected, same turns) | — | N |
| 141/143 | d488513ee | plan-certificate query clears the continuation marker for listed bills; guard keeps nonempty recorded continuations out | EDF 1060207/317 back to T4, FDs gone | 0 landed. Caught pre-landing: Full856's correct recorded-land-tail refusal assertion broke, fixed by the §143 guard | 12 EDF jobs work only | **R**: shared certificate/continuation integration |
| 144 | 25c7d8212 | flush depleted lands at a safe inline-cantrip boundary | Niv 1060001 T6→T5 (both payers); 3 EDF contexts T4 | 0 ("Neither payer loses a game", 680 exact) | Niv work | R-eng: resolution cleanup |
| 153/154 | 27ba2a3fa | verified SAFE script carried through ContPins for A-added no-land children | fixture T6 vs original T7 | 0 (716 exact) | 7 A jobs work | A (partial): ContPins/replay |
| 160 | 205074f8a | explicit payments may tap their own Aura host (mirrors rollout) | EDF 1060992 prefix executes | 0 (716 exact) | — | **R**: shared executor payment step |
| 161 | adb758cff | empty-child prefix certificate plus observed engine suffix, strict + both SAFE | EDF 1060992 6→5 | 0: "All716 prior control982 outcomes … remain exact" (l.8028). The obsolete assertion encoded a limitation | work −2 | **R**: certificate/executor path |

**Levers (not counted as fixes; all default off).**
* Plan certificate `MTG_MANA_PLAN_CERT` (§10).
* Native tail §38, which gives back Beasts 955409. Its common-hook refactor is §45 (R).
* AA early-life hold §50, a USER policy.
* Native forecast at direct solves §55a, which gives back the Gods 995105 gain.
* EDF untapper hold §62.
* Offline life-prefix prototype §72.
* Hollow-first funded §89/§91.
* `MTG_AUGMENT_NONBINDING_BOUND` §100, `NO_PLAN_PRICE` §102 (8 of 13 later games regain their turn) and
  `LAZY_CAND_RESET` §103: each has 0 breaks in its exact control.

**Audit, oracle and harness changes (cannot break play).** §12 harness rc propagation (3bb3ef732), §28 oracle land
provenance (c7882aa16), §55e unpruned audit (2c487ea20), §56.1 oracle counters (35cb882f6), §115 canonical merged-hand
audit (78c8c71d0).

## 2. Experiments tried and rejected or reverted

| § | what | why rejected | broke anything? | shared-logic rework? |
|---|---|---|---|---|
| 10 | subset-dominance cut (session 8) | unsound: chk2 `domx=5` | 5 unsound verdicts | no (deleted, "removed rather than retuned", l.795) |
| 10 | per-cast fallback payer (session 8) | recovered 0 lines | — | no |
| 19 | global ideal order (the §17 shape) | 5 held-out regressions | yes (counted under §17) | yes. Narrowed by §19.2 |
| 26.2 | one-move B fallback in live admission | the example resolved as a strategic exclusion | — | no |
| 27.2 | prefix-only stronger-Aura proof | wrongly refused a Sprawl/OG/Ponder line | caught pre-landing | no |
| 29.1 | `MTG_MW_TREASURE_PAIR_LAST` ordering | still T7, work +25% | — | no |
| 32.3a | broad relaxed spectacle + damage bills | Midrange 950361/950446 one turn slower | 2 seeds / 4 arm-games | no |
| 32.5 | broad spectacle discovery retried | Midrange 950180, 950446 slower | 2 seeds / 4 arm-games | no |
| 37 | projection213 gate integration | the real-menu test still failed | — | no ("no retained shared change") |
| 37.5–37.7 | scaled candidate-model memo and narrowed key (80af11f16, b49950c6b; reverted by d9ae2cf26, dcfd75d88) | about −1/−2% cost, added key complexity | 0 | would have been (keys). Reverted |
| 57.3 | pinned-retap colour mask in the scalar bound | no measured CPU saving | 0 | no |
| 66 | static G/generic exact shortcut | no CPU gain | 0 | no |
| 83 | empty-menu early return | target counts did not move | 0 | no |
| 91 | unconditional Hollow-first cycling | Fluctuator 11504307 T7→T8 at normal settings and d8/b0 | 1 seed | no. Replaced by the funded rule |
| 100 | first NONBINDING guard | rejected in source review | — | no |
| 136 | canonical policy-key placement | no benefit (all exact) | 0 | no |
| 148 | existing main-only Magus screen (an existing lever, not new code) | 1060023 5→8, 1060192 → unwon | (policy evidence) | no |
| 152 | candidate919 production change | removed. The port was rebuilt as §153 | — | no |
| 156 | earlier resource bound in the walk | no effect on Gods/Cyclone | 0 | no |

The report also records failed red builds and test drafts in almost every fix section. These are effort, not churn.

## 3. Running totals

### 3.1 By block

| block | fixes | fixes with a landed break (clear / ambiguous) | breaks (seeds; arm-games) | breaks per fix (seeds) | caught pre-landing | rework R (incl. R-eng) / fixes | rejected experiments |
|---|---|---|---|---|---|---|---|
| §10–§29 | 19 | 3 (§14, §17, §25) / 2 (§20, §29.2) | 9; 11 | 0.47 | 3 (§10, §18, §27.2) | 6/19 = 32% (§10 minor, §17, §18 partial, §19.2, §23, §25) | 6 |
| §30–§54 | 17 | 4 (§30.2, §30.6, §37, §40) / 2 (§35.1, §35.3: one shared loss) | 12; 23 | 0.71 | 0 (9,475 cache mismatches fixed before §37 landed) | 9/17 = 53% (30.2, 30.4–5, 30.6, 30.7, 35.1, 35.2, 37, 51) | 5 |
| §55–§79 | 6 | 0 / 0 | 0 | 0 | 0 | 1/6 (§64, R-eng) | 2 |
| §80–§115 | 7 | 0 / 0 | 0 | 0 | 0 | 1/7 (§85 partial) | 3 |
| §116–§164 | 11 | 1, unattributed (EDF 1060207/317, i91→i106) / 0 | 2; 2 | 0.18 | 1 (§141 assertion) | 9/11 = 82%: 5 R-eng (125, 127, 128, 129, 144) and 4 certificate integration (123, 141/143, 160, 161) | 3 |
| **total** | **60** | **8 / 4** | **23 seeds (≈36 arm-games)** | **0.38** | **4** | **26/60 = 43%** (21/60 = 35% without the original-engine bug fixes) | **19** |

* **Session 7 baseline (§1.1, l.79):** 0/8 rework, measured per record.
* **The two shares are not like-for-like.** The 43% follows this ledger's stricter A/R split. §1.1 did not class
  shared additive keys as rework, and neither does this ledger (they are A). On a §1.1-style reading ("did repairing
  a break mean reworking other decks' logic?"), R counts only where a repair reworked shared code. That gives:
  * §19.2, repairing §17's breaks.
  * §30.4–§30.7, repairing §30.2's breaks.
  * §141/§143, repairing the i91→i106 EDF breaks.

  That is **3 repair chains out of 8 break events**. Two break events were never repaired in A's core:
  * §37 Maze 955612 and §40 Treefolk ×3 recover only under the default-off native-tail lever.
  * §25's EDF 950110 and AA 950213/950251, plus §30.2's EDF 950025, stay slower at §30.8 (l.2429). The 950xxx pool
    is then dropped. EDF 950110's last mention is l.1957.

### 3.2 Trend

* **Breaks per fix: 0.47 → 0.71 → 0 → 0 → 0.18.** Since §55, 24 consecutive fixes kept their own control exact.
  The control is the accumulated witness set: 168 → 680 → 716 → 756 games, A arms included. The one later break
  (EDF 207/317) escaped that control and surfaced only in the population run.
* **Rework share: 32% → 53% → 17% → 0–14% → 82%.** The two high blocks have a common cause: integrating certificates
  into execution, search capture and continuations (§30, §51, §123, §141/§143, §160, §161). In the last block, 5 of
  the 9 Rs are original-engine search defects that A's diagnostics exposed. They improve both payers with exact
  controls (§125, §127, §128, §129, §144).
* **One shared area takes most of the rework.** The certificate/continuation integration absorbed **10 R fixes**
  (§30.2, 30.4–5, 30.6, 30.7, 51, 123, 141/143, 160, 161), plus 2 additive (§54, §153). It accounts for 3 of the 8
  break events (§30.2, §30.6, i91→i106). The author retracts the 0% headline for it twice (l.3855, l.6870). This is
  the clearest **CHURN RISK**. The boundary itself moved four times:
  * §143 keeps recorded continuations out of the port.
  * §153 admits only no-land children.
  * §161 certifies land children and calls the old "unsupported" assertion obsolete.
* **Payment-model mechanic ports are mostly CONTAINED.** These are §11, 15, 16, 22, 23, 24, 26, 36, 37, 40, 46, 47,
  65, 78, 85, 86, 92, 96 and the Grove data fix. Of these 19, 2 broke games (§37, §40) and 3 touched shared logic as
  R (§23, §37, §85 partial). The rest are N or A.
* **Population quality (all on reused seeds 1060000–1060999):**

  | § | worse decks | earlier / later games | CPU |
  |---|---|---|---|
  | §58 | 2 | — | +15.1% |
  | §75 | 5 | 40 / 14 | +12.2% |
  | §90 | 5 | 40 / 13 | +12.8% |
  | §116 | 3 | 43 / 6 | +10.5% |
  | §138 | 3 | 42 / 7 | +10.1% |

  Every remaining worse deck is worse by one game in 1,000. Since §116 the failing set has rotated: Maze left in §128,
  and EDF entered via 207/317 and then left in §141.
* **Coverage census is flat.** ENUM-GAP is 25 (original) / 23 (A) at §41, §60, §87 and §95. Later residuals were
  closed by usefulness reviews showing the retained line already wins at least as early, not by new machinery:
  §33, 39, 42, 88, 93, 106, 109, 114, 118. The rest are open heavy/capped families (§60.1, §163).

### 3.3 Iterating on the same problem

| issue | sections | outcome |
|---|---|---|
| Gods 1060172 | 98, 99, 105, 107, 116, 131, 133, 134, 137, 138, 145, 146, 148, 156 (+136, 147 incidental) = 14–16 | open. No fix. Recovers only at d8/b0, d6/b0 or with the full tail |
| Cyclone 1060419 | 98, 99, 105, 107, 116, 131, 134, 136, 138, 147, 152, 156, 164 = 13 | open. §164 finds redundant duplicates, no fix. Parked in the checkpoint |
| Gods ∪ Cyclone (distinct) | 18 sections | 0 fixes produced |
| Magus timing (Gods) | 131, 137, 148, 162 = 4 | open. The original proposal was clairvoyant (§162). User review |
| certificate/continuation integration | 30 (8 subsections), 51, 54, 123, 139, 140, 141, 143, 153, 154, 157, 160, 161 = 13 | each target closed. The integration surface was reworked 10 times |
| whole-population quality failure | 43, 44, 45, 48, 49, 52, 58, 73, 75, 90, 116, 138 = 12 | open (3 decks × 1 game) |
| AA fuel policy (USER doctrine) | 47–50, 53, 55b, 55e, 57.1, 74 ≈ 9 | lever, user-owned |
| EDF 1060398 / untapper holding | 61, 62, 63, 74, 76, 82, 86, 89.1 = 8 | closed by §86 (a missing rad-entry mechanic, not the policy) |
| Mirror independent deficit (955xxx) | 29.1–29.3, 30.3, 30.8, 34, 35.1–35.4, 38 ≈ 8 | recovered only under the native-tail lever |
| EDF 1199239 / 1199992 | 116, 117, 120, 123, 124, 125, 158 = 7 | 239 closed (§123); 992 still T7 vs T6 |
| Mirror 950363 | 14, 19, 19.2, 20, 29, 29.2 = 6 | closed §29.2 |
| Maze 884 | 116, 117, 126, 127, 128, 129 = 6 | closed §128 |
| Hydras / Gods 1060480 CPU | 59–68 (6) and 81, 83, 84, 97, 100, 103 (6) | closed by perf cuts or levers |
| EDF 950110 | 25, 25.3, 26.4, 27.3 | never closed. Seed pool abandoned |

## 4. Verdict

1. **Not dominated by breakage.** 60 fixes produced 8 break events (23 seeds, 0.38/fix), all at or before §54
   except one unattributed pair (§138). The last 24 fixes (§59–§161) kept the growing witness control exact.
2. **Payment MODEL: converging and CONTAINED.** Mechanic ports are mostly N/A; only §37 and §40 broke games. ENUM-GAP
   has been flat at 25/23 since §41. Residuals close by usefulness review, not machinery (§88, §93, §106, §114, §118).
3. **CHURN RISK: the certificate/continuation integration.** 10 shared reworks (§30.2–30.7, §51, §123, §141/143,
   §160, §161), 3 of the 8 break events, and a boundary that moved three times (§143 → §153 → §161). The author
   retracts the 0% rework headline for it (l.3855, l.6870).
4. **Rework share: 43% after session 7 (0% before).** About a fifth of it (§125–§129, §144) is pre-existing
   original-engine defects fixed for both payers with exact controls, which is not churn in the user's sense.
5. **Six of the 23 broken seeds were never repaired in A's core.** Four (§25/§30.2, still slower at §30.8) went with
   the abandoned 950xxx pool. Two events (§37 Maze 955612, §40 Treefolk ×3) recover only under a default-off lever.
6. **QUALITY/CPU is where the iteration sits.** 18 sections on Gods 1060172 / Cyclone 1060419 produced 0 fixes. 12
   population runs still fail by 1 game/deck. CPU is still +10.1% (§138). All of it is on reused, diagnosed seeds,
   so fresh1017 decides whether the deficit is real. Unattributed: EDF 1060207/317 (§123–§129); Mirror 955610 (l.2873).

**Overall:** converging on regressions-per-fix. Rework is concentrated in one integration layer, and quality
diagnosis keeps returning to single seeds. Watch both; neither has yet forced rewriting other decks' payment logic.
