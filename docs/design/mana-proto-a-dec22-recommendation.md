# Mana prototype A: December 22 convergence recommendation (DRAFT, December 20)

Owner: the mana-redesign Claude session. Running state is in `mana-proto-a-checkpoint-2026-12-18.md`; the full history is
in `mana-proto-a-integration-rethink-2026-12-16.md`. Evidence: `logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/`
(`$E`). Both S10 follow-up runs are done (Pending section below).

## What was measured

S10 is prototype A as it stands after three fixes made this week, in search only (rollouts split, per the USER ruling of
December 18), at play settings (d5 b20). Binary `mtg.inner10`, source `wip/mana-proto-a-payfix-20261219` `d0fa9cb20`
(`HEAD:src 59f53dff`). It was scored per deck, pooled over seven held-out blocks of 69,000 games each (1,000 games per deck
per block), against original play on the same binary (A off). The two blocks whose original arm A had contaminated were
re-run clean first.

## Result against the adoption bar

| Bar | S10 | Status |
|---|---|---|
| Per-deck pooled net ≤ 0 at play settings | 9 decks better, 60 tied, **0 worse**; total −201 turns over 483,000 games | MET (2 more blocks PENDING) |
| Every A-later game recovers at d8 b0 | 3 later games: AA 1541948 (T4 at d8 b0), Bruna 1544959 (T5 at d8 b0, and at every rung from d5 b40), EDF 1545011 (T8 at d5 b160; d8 b0 is intractable on both arms) | MET, EDF by the USER's gradual-budget ruling |
| No A-only forecast divergence | none | MET |
| Keep the 34 fresh A-earlier gains | 33 of 34 (lost BloodSun 1542373, T6 → T7) | ALMOST |
| Same-source CPU / units | **CPU +28.5%, units +10.1%** (same batch, clean A-off arm) | NOT MET (USER: "6% is potentially okay") |
| Defect list and code shrink | three defects found and fixed, all in A's own integration; A is added beside the native payer, so code grew | NOT MET |

The gains are concentrated: Elves −119, AA −46 and EDF −21 are 186 of the 201 turns. They are steady in every block
(Elves −13 to −23 per block), so they are real, but small per game (Elves about −0.017 turns per game).

## How the week went

* **Defects found and fixed, each one introduced by A's integration:**
  1. A cross-job latch in `augview::Split()` leaked A into the original arm of the same batch (`d949dcdaa`). It had
     contaminated two blocks' original arms and made A look better than it was (S's 22 better decks fell to 10 once the
     original was clean).
  2. The executor did not always follow the searched payment certificate: the {X} display flag broke bill matching
     (AA 1544185), and a recorded plan was treated as ordinary-complete without reproducing its records (Niv 1541369)
     (`b8e0c1e0c`). That cleared both A-only forecast divergences.
  3. A's delta walk leaked its work into the base search's priced meter, so the per-decision priced ceiling rolled back
     rollout passes (Hinata 1543458 and 1544019, BloodSun 1545533 lost outright) (`d0fa9cb20`).
* **A-later games:** 38 in S, then 3 in S10, all of which recover.
* **Cost went the wrong way.** A's earlier forms cost about +10.5% CPU at a fixed unit count. The allowance (A's work does
  not spend the search budget), now accounted correctly, costs +28.5%. S's own +13.4% was understated: its original arm was
  contaminated and itself ran +12.6% over the clean arm. Perf on an AA job (identical games, CPU +80%, units +19%) puts about
  7% of A's CPU in A's own payment queries; most of the rest is the base search enumerating and applying the extra plans A
  admits, which the unit meter does not count. So most of the cost is the capability itself, not overhead to trim. On a
  BloodSun job the same comparison is only +8.8%.
* Gods' −13 gain in S was an artefact of defect 3 (the leak rolled passes back); it disappeared once the meter was fixed.

## Pending

* **Two more paired blocks (1552000, 1553000): DONE** (`$E/s10_extra_1552_1553/`). Extra: 9 better, 60 tie, 0 worse,
  −66. **Pooled over 9 blocks (621,000 games per arm): 12 better, 57 tie, 0 worse, −267.** The same-batch cost repeats:
  **CPU +27.0%, units +10.3%**. There is one A-later game, AA 1552515 (T8 → no win). **It recovers at d5 b40: A wins T6, two turns better than the
  original's T8** (same digest `c6420864…` at d5 b40/b80/b160, d6 b40/b80/b160, d7 b40/b80/b160; ladder
  `$E/aa1552515_ladder/`, 21 December; higher rungs stopped once answered). The explicit d5 b20 rung reproduces the no-win
  (digest `097b615e…` vs the batch's `6bf9c2b8…`, the explicit-settings route offset). Its d8 b0 replay is still running. No
  A-only fd.
* **S10P = S10 + `MTG_AUG_ALLOWANCE_PRICED_NS=28300`: DONE** (`$E/s10p_p100_pooled/`, 21:42 UTC December 20; same seven
  blocks as S10). A's walk work is billed to the budget again. **9 better, 60 tie, 0 worse; −183 over 483,000 games
  (S10: −201), so it keeps 91% of S10's gain.** It gives back AA +12, EDF +5, Elves +1 against S10. Same-batch cost on
  1542000: **CPU +19.0%, units +9.7%** (S10 +28.5%). Per deck CPU: AA +39%, EDF +42%, Elves +59%, Bruna +47%, Niv +26%,
  Snow +27%, Hinata +18%, BloodSun +11%. Same 3 later games as S10, no A-only fd; keeps 31 of the 34 fresh gains
  (loses AA 1542196, BloodSun 1542373, EDF 1542264). Original arm byte-identical to the archive.
* **Native at more budget (control): DONE** (`$E/native_budget/`, 23:24 UTC). Native d5 b30 / b40 on the six A-gain decks,
  same seven blocks, net turns vs the original:
  | Deck | nb30 | nb40 | S10 | S10P | CPU nb30 / nb40 |
  |---|---:|---:|---:|---:|---:|
  | AA | −31 | −49 | −46 | −34 | +23% / +40% |
  | EDF | −19 | −29 | −21 | −16 | +13% / +22% |
  | Elves | +2 | 0 | −119 | −118 | −2% / −2% |
  | Bruna | −31 | −47 | −4 | −4 | +29% / +64% |
  | Niv | −155 | −245 | −5 | −5 | +46% / +80% |
  | Beasts | 0 | −20 | −3 | −3 | +35% / +59% |
  Six-deck CPU +28% / +51%. Elves gains nothing from budget (the model gap the native haste prototype fixes). On AA and
  EDF, plain budget buys as much as A per CPU, but on mostly different games (AA: 47 A-earlier, 51 nb40-earlier, 5 in
  both), so A's AA gains are a model gap (L1), and budget and the L1 fix would add up. Bruna, Niv and Beasts gain far more
  from budget than from A; Niv −245 at +80% CPU is a per-deck play-settings question for the USER, not a mana one.
  Caveat: the explicit d5 b20 route differs from the default play policy on 31 of 6,000 games (net +5, Beasts/Bruna).
* **Native same-plan haste prototype, held-out screen: DONE** (`$E/hasteseq/`, 00:35 UTC December 21; binary built from
  `wip/native-haste-seq-20261220` `04ceda0c8`, A off). Every deck on 1542000 plus Elves and Fungus on all seven S10 blocks
  (the prototype was developed on 1552000/1553000, so these are held out). **Elves −145 over 7,000 games (145 earlier,
  0 later) vs A's −119 (S10) / −118 (S10P); Fungus 0 (44 digests moved, no win-turn change); the other 67 decks
  byte-identical to the original.** CPU: Elves +10%, Fungus +11%, all decks −0.1% (against S10P's old arm, a different
  batch on the same saturated box, so approximate). A 144-line native fix beats A on A's largest gain at about zero cost.
* **A-off d8 b0 check:** AA 1544185 with A OFF finishes T7 only after 33.5 h, so the >1-day d8 b0 cost there is native,
  not A's. EDF 1545011 with A OFF ran 39 h and then hit its 14 GB memory cap without finishing; d8 b0 is intractable on both
  arms there (it recovers at d5 b160).
* **Where A's gain comes from: DONE** (`logs/mana-proto-a/a-benefit/report.md`, `123312411`). All 66 A-earlier games
  of blocks 1552000/1553000 replayed (65 reproduce) and classified at the first divergence:
  | Family | Games | Mechanism native misses | Native reaches A's turn at d8 b0? |
  |---|---|---|---|
  | E1 | 27 Elves + 1 Fungus | Concordant Crossroads cast in the same plan hastes the dorks cast after it | no (4 tested) |
  | E2 | 9 Elves | Crossroads on board; Priest / Archdruid count Elves cast earlier in the plan | no (2 tested) |
  | L1 | 14 AA | lifegain cast in the plan grows Accomplished Alchemist before Stroke X | no (3 tested) |
  | S1 | 1 MazesEnd | Baldur's Gate colour filter (2 colourless -> 1 green) | no |
  | R1 | 6 EDF | Drake/Cloud untap refund use | yes (1 tested) |
  | X1/X2 | 8 (Bruna, Merfolk, TreasureHunt, AA, BloodSun) | line choice / unexplained | 2 of 6 yes |
  E1+E2+L1+S1 = 51 of 66 (77%) are native mana-MODEL gaps (ENUM-GAP), not compute. **A small native fix recovers
  them:** prototype `04ceda0c8` on `wip/native-haste-seq-20261220` (+144/−9 in TurnSolver.cpp, `MTG_SAME_PLAN_HASTE_SEQ`)
  recovers 35 of 37 E1/E2 games, none worse than A-off, byte-identical to A-off when off (CPU unmeasured; not yet
  through unit/smoke/regression/A-B). L1 needs a fix of the same shape (~60–100 lines), S1 ~20–40 lines. So about 77% of
  A's gain is reachable natively with contained, per-mechanic fixes; the rest is line choice or compute, where a mana
  rewrite is not the lever.

**`MTG_BP_DEPTH=2` screen, native (A off) at default play settings (December 21, `bp_depth2/`, `check-bp-depth2.py`).**
Proposed as a settings alternative to a native fix for AA's lifegain-grows-Alchemist family. All 69 decks on 1542000 plus
AA on all seven blocks, 75,000 games, against the archived depth-1 originals. Result: worse. AA +14 over 7,000 games
(8 earlier, 22 later, units +9.3%), against S10 −46 / S10P −34 on the same games. Population on 1542000: +66 net,
45 of 69 decks move, worst BloodSun +7, UnpredictableCyclone +8, Landfall / Hinata / PreventDamage +6; best Gods −5;
CPU +1.3% (approx; units up on most decks). A second breakpoint ply spends the d5 b20 budget on deeper continuation
search and loses more lines than it finds. Recommendation: do not adopt; AA's lifegain gap needs the native model fix
(L1, about 60-100 lines). The later games were not d8b0-replayed, since this is a rejected settings probe, not a candidate.

## The test the USER set (December 20)

> "We'll have to make a call on the cost at some point, but we need to get something worthwhile if we are going to pay a
> heavy cost. Whether that worthwhile thing is quality or implementation simplicity is not clear, but we will need some
> notable wins or cut the cost."

The USER then named the deciding bar: development speed, "i.e. The original reason for this new redesign", and "If it
doesn't help that bar vs the original we should just discard it." So the Dec 22 call is this: does A make mana fixes land
faster and converge (regressions per fix; contained per-case logic against churn on shared logic) compared with the
native payer? If not, discard A, whatever the small quality gain.

Where A stands against that test today:

* **Quality:** not notable. −201 turns over 483,000 games (about −0.0004 turns per game overall). Nine decks gain, and
  Elves, AA and EDF hold 186 of the 201 turns.
* **Simplicity** here means time to implement first, and code size only second. The USER, December 20: "Simplicity is less
  about lines of code here and more about time to implement primarily. Certainly lines of code being less might help, but
  it is not as crucial." An earlier USER ruling: "It has to show a signficantly accelerated development effort and that we
  can converge toward a solution." The evidence so far does not show faster development. This week's three defects were in
  A's integration and took the week. Size, the secondary measure, is negative so far. A adds about 12,300 lines of source beside a native payer of about 31,000 lines
  (`ManaPayment.cpp` 20,244, `ManaOracle.cpp` 8,743, plus headers). It also adds about 50 `MTG_*` reads. The coverage
  census classes (ENUM-GAP, APPLY-DROP, ORACLE-GAP, CAPPED) are unchanged by A. A simplicity win needs A to *replace*
  native paths. The December 11 replacement mode (`MTG_MANA_SOLVER_PLAY=1`) lost quality on Jumbo, Elves and AA (missing
  mechanics) and cost +24% to +464% CPU, so Codex moved to the add-beside AUGMENT form. **Being measured:** a
  replacement-gap probe on the current source (`logs/mana-proto-a/replace-gap/`). It measures how much A can answer alone,
  what it still refuses, and how long a fix takes in A compared with native, using the November native fix chain and this month's A fixes as history.
* **Cost:** +28.5% CPU. **PENDING:** S10P (priced form).

## Recommendation (to finalize once the pending runs land)

On quality, A now meets the bar at play settings for the first time: no deck worse, no A-only forecast divergence, and every
later game recovers. It does not meet the cost bar or the "defect list and code shrink" bar. This week's defects were A's
own, not defects on the original list retired by A, and A still runs alongside the native payer rather than replacing it.

**S10P outcome (December 20, 21:42 UTC): the "otherwise" branch.** S10P keeps 0 worse decks and 91% of the gain, but
at +19% CPU, not near +10%. Together with the replace-gap result (A does not beat native on development velocity, the
USER's deciding bar), this points to: stop A's add-on integration, find what A finds (first finding: Concordant
Crossroads lines in Elves that native cannot see at any budget) and give it to native directly, and decide the next
structural step (one applier, then one payer with the line as optional input) with the USER. The a-benefit result
(77% of A's gain = four native model gaps, the largest fixed by a 144-line native prototype) confirms that A's quality
benefit does not require A. The held-out screen confirms it: the native prototype gives Elves −145 against A's −119, no
deck worse, about zero CPU.

* **If S10P keeps 0 worse decks and most of the Elves / AA / EDF gain at a cost near +10% or below:** continue A in its
  priced form. Adoption of the cost is the USER's call (it is above the 6% mentioned), and the next step would be
  replacing native payer paths rather than adding beside them, so that code shrinks.
* **Otherwise: rethink.** The evidence then says A buys about 200 turns in 483,000 games, almost all in three decks, for
  roughly a quarter more CPU. The better route would be to find what A finds in Elves, AA and EDF and give that capability
  to the native payer directly.

**USER direction (December 21): one applier and one payer, with the oracle kept separate.** The USER, verbatim:
*"Making the applier and payer the same seems to make sense from where I'm standing as long as we can be careful to avoid
introducing payment issues of any type while we do so. In that vein, the Oracle should remain separate so it can hopefully
catch any such issues. Minimizing these issues is one of the potential few advantages to having multiple implementations,
but it does seem much less important than avoiding churn and we at least have the Oracle as a backup."* Earlier the same
day: *"Some parts will be incremental obviously, but the idea is to minimize the work involved and especially ensure don't
have to churn a whole lot to complete the incremental work."*

So: the search and the executor use ONE applier (the executor calls the search's `ApplyPlanDirect`, deleting its twin) and
ONE payer; the mana completeness oracle (`docs/design/mana-completeness-oracle.md`) stays an INDEPENDENT implementation
whose only job is to catch payment defects (it must not be folded into the payer or the gate). Payment-issue guard on
every step: oracle verdicts and the FD oracle count before/after, alongside digest identity where the step is meant to
be byte-identical.

* **One applier, work breakdown** (`logs/mana-proto-a/twin-applier-breakdown/report.md`, `88b774554`): the shared path
  already exists (human play, Maelstrom, the second-main kill, Hinata mode 2 call `ApplyPlan` on the real state).
  13-18 working days; step 0 is a 2-day census (`MTG_ONE_APPLY_CENSUS`, default off: apply the chosen plan on a copy
  with the search's applier and compare with what the executor did, per phase) and is the go/no-go. Kill rule: more than
  ~15 rules classes, or under ~80% of phases equal on any deck. Branch `wip/one-applier-20261221` (from
  `origin/phase-1-2-deck-analyzer` `c38d98e1f`).
* **Census result (step 0, December 21, `wip/one-applier-20261221` `06018fc56`):** no play change with it on or off
  (smoke 311/311, 0 play-changed). Searched phases 99.29% equal between the two appliers (>= 94.6% on every deck); 0
  confirmed rules-mismatch classes; the rules-level differences found are the EXECUTOR being wrong (depletion lands,
  dropped payable casts), which one applier fixes. d0 96.93% (two decks under 80%, both from the executor's second
  pass). Revised estimate 14-20 days (+2-4 to port executor-only actions: Cyclone surplus cycling, landcycling,
  Fluctuator draws, suspend).
* **Step 1 result (in-apply logger, December 21, `a88256a38`):** both appliers now write the game log; their streams
  match on 99.88% of searched phases where the end states match (d0 99.77%), with no play change (smoke 311/311 with the
  logger off and on). Estimate unchanged at 14-20 days, lower half more likely.
* **Step 2 result (one-applier lever, December 21, `d92802859`):** with the lever on the executor already runs the
  search's applier on 82% of searched and 75% of d0 phases; every moved game traces to a known census difference; the
  searched moves are win-turn neutral. What remains is mostly porting executor-only behaviour (the d0 second pass,
  Cyclone/Fluctuator/Treefolk cycling) and breakpoint plans (step 3). Estimate still 14-20 days.
* **Step 3 part 1 (December 21, `7bda8b4a3`):** a post-apply mana-oracle check (independent of the payer) finds 0
  applier-introduced payment problems; two applier payment bugs fixed (Invigorate target-after-pay, a missing real-pay
  script install). Committed breakpoint lines now run on the applier: searched moves 146, none slower.
* **Step 3 status (December 21, `7aa079b59`):** with the lever on, the shared applier now runs ~103k of 106k searched
  first entries (no-breakpoint, committed breakpoint lines, recorded continuations, fresh plans); smoke searched moves
  230, none slower, 3 faster, all explained; 0 applier-introduced payment findings. Left: self-return/dig/cycling
  phases, d0 work, executor-only ports, deleting the twin. ~12-17 days left.
* **Step 3 status (December 21 late, `5f98f9bd5`):** every searched phase runs on the shared applier with the lever on
  (smoke: 0 slower, 4 faster, all moves explained, 0 applier payment findings in unmoved games, d0 included). d0 is net
  233 turns better than ground truth. Remaining: the d0 second pass and d0 breakpoint phases (parked after three
  attempts, causes being traced), the rollout/bottoming/human-play scopes, then deleting the executor twin. ~8-12 days.
* **Which payer** is decided after the applier, between native's per-cast payer upgraded to take the line and A's core.
  The partial-line study (`logs/mana-proto-a/a-partial-line-study/report.md`, `08b01ea6b`) finds A's core can express
  level 2 (scenarios above level-1 solves, plus a flow priced by expected future demand) and level 3 (a later-time demand
  slot that exists but is unused), but that A today has NO flexibility objective, so it pays a single cast with no line
  worse than native. A ~3-day experiment (native vs A level 1 vs priced flow vs scenario-best vs a clairvoyant bound, at
  real breakpoints) would settle it; it also measures native's headroom against the clairvoyant bound either way.

## If A is discarded: what made A hard, and what a next design must avoid (WORKING NOTES, December 20)

The USER, December 20: "Discarding A is a valid option, but we would then need to decide what approach we can take that
doesn't run into the same issues. The original mana engine went for 1.5 months so it is obviously had more time to become
full-featured and still has way too many problems. We don't want to just get stuck again, so if we are redesigning again
we need to do it in a way that addresses inherent problems with A that make it difficult to support everything."

And: "As-in we can't keep working on one solution for months and months, but we can't keep switching solutions constantly
either. We need a design that actually addresses the problems we are facing." So the next design comes from the evidence
in a fixed order. First, every defect fixed in native (November) and in A (December 10–19) is tagged with its root
mechanism. Second, the design is chosen to remove the largest classes by construction. Third, its riskiest assumption
is tested cheaply before anything is built on it.

Structural reading so far, from the design doc (`unified-mana-payment-solver.md` §5), the D spike
(`wip/mana-proto-d-20261210`, `docs/design/mana-proto-d-report.md`) and this month's A work. These are hypotheses until
the fix-history classification (replace-gap probe) lands:

1. **Two descriptions of what mana does.** Native has about 15 payability approximations that must agree (§5.1: land
   Auras are encoded at about 14 sites, filters at about 10). A merged those into one model, but the model is still a
   second description beside the engine's own apply. Every mechanic is written twice, and every difference between the
   two copies is a defect: the Elf-count scaler, the AA repeat sentinel, certificates the executor did not replay. The
   design doc named this as A's "main risk".
2. **A was integrated as an add-on, so it recreated the agreement problem at the seams.** A answers only where native
   refuses, and native still pays and executes. So A has to agree with native at the gate, at consider, in the payer,
   in the executor, in the budget meters and in the rollouts. All three of this week's defects were at those seams.
   About 106 `wip/mana-proto-a*` branches in 10 days suggests the same churn.
3. **Payment is decided again after the search.** The applier re-decides payment per cast, separately from the line
   the search chose. That is the source of the APPLY-DROP class in both native and A.
4. **The one design without a second description (D) was correct but too slow.** On the oracle shadow D agreed with
   the engine on 26,575 of 26,575 Sea plans and 99.8% of Jumbo plans. Its cost came from proving lines *unpayable* by
   replay at the walk sites: Sea +235% and Jumbo +9,550% estimated.

**Replace-gap probe result (December 20, `logs/mana-proto-a/replace-gap/report.md`, `06f35c2ec`): A does not beat native
on development speed or convergence.**

| | native (Oct 25 – Dec 10) | A (Dec 10 – 19) |
|---|---|---|
| Regressions per fix | 23 of 40 fixes had one (0.58) | 23 broken seeds over 60 fixes (0.38); counted differently |
| Rework share | 47% | 45% (25% Dec 10–12, **75% Dec 13–19**) |
| Leading root classes | payment re-decided after the search **58%**, two descriptions disagree **32%** | missing mechanic 26%, cost 26%, payment re-decided 19%, integration seams 15% |

* **A's model work is fast and contained:** about 1–2 h per fix. No commit has touched `ResourceSolver.cpp` since
  Dec 13. All the slow, churning work is at the seams and in payment being re-decided after the search.
* **Replacement mode (A answers first) now plays like native:** 180 of 200 paired games are identical and 2 are slower.
  CPU ranges from −18% (EDF) to +94% (Sea) against native. A answers 94–100% of gate asks on 9 of 10 decks. Hinata's
  86% no-verdict is one missing mechanic, Reality Spasm's untap-X, a contained fix.
* **Replacing the gate retires none of the named native defects.** Mirrorwing ENUM-GAP 18/18, Merfolk ORACLE-GAP 52/52
  and Beasts APPLY-DROP 236/236 are unchanged. They live in the payer, the oracle and the hold policy. About 3,000 of
  about 31,000 native lines would become deletable.

**The common root across both systems is payment being decided again after the search, plus two descriptions that must
agree.** That accounts for 90% of native's fix effort and for most of A's integration churn. A next design has to remove
it by construction. Swapping one gate model for another does not do that.

**Class (c) split (`logs/mana-proto-a/replace-gap/class-c-split.md`, `f88aad661`).** The same label covers a different
mechanism in each system:

* **Native:** 11 of 17 rows (about 77 of 107 commits) are **c2, a per-cast payer blind to the rest of the line.** It
  strands a later cast of the line in the search, the rollouts and play alike, so the line can never be found. Line-keep,
  line-spare, excess-release and Worldfire's per-line rules (77 `MTG_WF_*` flags) are all patches for c2. Three rows are
  dominated payments. None of these rows is a search-vs-executor mismatch, but such mismatches exist and are tracked by a
  different checker (fd-diverge / lockstep).
* **A:** 9 of 13 rows (about 23 h) are **coexistence**: the search paid with A's certificate and the executor paid
  another way. Four rows (about 4 h) are translating the certificate into engine actions. None is a model gap. A's
  certificate covers the whole line, so A does not have c2.
* **The structural root under both:** the line is applied by **two implementations kept in step by convention.** The
  search and rollouts use `ApplyPlanDirect` (`TurnSolver.cpp`, about 9,700 lines). The executor uses its own code in
  `AIEngine::TakeTurn` (about 6,700 lines). There are 289 "twin" comments in `AIEngine.cpp` and 1,089 in
  `TurnSolver.cpp`. The payer learns about the line only through thread-local scopes, which each world binds separately.
  Any payment authority installed in one world has to be re-installed identically at every twin point of the other.
  That is exactly where A's certificate churned.

**One-applier scope (`logs/mana-proto-a/replace-gap/one-applier-scope.md`, `667b145b0`, read-only).** One applier is
feasible, and it is partly in place already.

* **What already works:** the executor calls `ApplyPlanDirect` on the real state for human-play commits, the Maelstrom
  free cast, the second-main kill scan and Hinata's mode-2 fixpoint.
* **What the sample found:** all 48 sampled executor twin blocks are duplicated logic. 23% of them record a past
  divergence. Only 5 items are executor-only by necessity: the log and digest, the viewer, fresh-budget re-solves at
  breakpoints, blind search, and bookkeeping. There are 5 accidental divergences today, including the `{X}` bill and
  A's certificate being installed at 1 site in the search and 4 in the executor.
* **A third twin:** spell resolution. The search resolves inline in `apply_one`; the executor uses the stack and
  `EffectHandler`.
* **Plan:**

  | Step | What | Byte-identical? | Effort |
  |---|---|---|---|
  | 0 | Shadow census | yes | 1–2 days |
  | 1 | In-apply logger | yes | 2–4 days |
  | 2 | Cutover for plans with no breakpoint | no (play change) | 1–2 weeks |
  | 3 | Breakpoint plans; delete about 1,300 lines of record/replay | no | 2–3 weeks |
  | 4 | Delete the rest of the executor applier | no | about 1 week |

  About one week to a measured go/no-go, and 5–8 weeks in all.
* **What one applier removes:** the search-vs-execution class, and A's coexistence rows.
* **What it leaves:** native's line-blind payer (c2, about 72% of native class-c commits). That needs a payer that takes
  the line as optional input, inside the one applier (see "One payer with an optional line" below).

Properties a next design must have, to be tested before building on them:

* **One description of mana effects.** Either the engine's own apply is the only authority (D's property), or the
  engine's apply and the solver are generated from one declarative description per mana ability. Then a mechanic is
  added once, and a disagreement cannot exist.
* **Replace, never augment.** Move one caller at a time, and delete the old path at each step, so agreement seams
  never accumulate.
* **One applier.** The executor plays the chosen line by calling the same apply the search used, with no twin. A
  search-vs-executor mismatch then cannot exist, whichever payer is installed.
* **The payment belongs to the line, when there is one.** The search chooses the line and its payment together, and the
  executor replays that payment without re-deciding it. Then APPLY-DROP cannot occur.
* **One payer with an optional line, not a line-only payer (USER, December 20).** The USER: *"One problem for me is that
  a full line payer does not replace smart payment on smaller lines. This is especially true for the non-clairvoyant
  player using the viewer and non-clairvoyant 1v1 play which is currently being started in another branch."* So the
  payer answers "pay this cost now, given what is known about what comes next", at three levels of knowledge:
  1. a known line (the search): the rest of the line is a hard demand;
  2. a short known line that ends at a breakpoint (a draw spell, a reveal) with an unknown continuation: pay the known
     prefix so that what is left stays as flexible as possible for whatever the draw makes castable, plus the hand and
     the board's abilities. The USER: *"We don't usually have one spell at a time, but with draw spells there are
     breakpoints."* This is the common non-clairvoyant case (the viewer, the AI's own breakpoint turns);
  3. 1v1: the same, plus demands on the opponent's turn (mana held for instants, activations, responses).
  Short-line quality (level 2) is the base case and must be good on its own; the line is extra input, not a
  precondition. Native's line-keep / line-spare / Worldfire rules are hand-written level-2/level-1 demands bolted onto
  a per-cast payer; under this shape they become demands fed into one payer. A's model is plan-certificate shaped
  (level 1), so before it is a candidate payer, check how it pays a single cast with no line. Agree the payer interface
  with the 1v1 branch early, so that branch does not grow a third payer.
* **Speed only from sound relaxations.** A fast check may only over-admit lines, never refuse a payable one. A bug in
  it then costs CPU, not correctness, and the existing oracle detects any refusal of a payable line.
* **Kill criteria set up front.** Measure regressions per fix and the share of effort spent on rework every week from
  the start, with a stop rule. Discover non-convergence in a week, not in 1.5 months.
