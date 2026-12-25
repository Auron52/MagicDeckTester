# Line-complete payer: plan and checkpoint (2026-12-24)

Branch `wip/line-payer-20261224` (worktree `.claude/worktrees/line-payer`), based on `802ed630c` (one-applier + native
haste landed). Follows `mana-redesign-claude-checkpoint-2026-12-23.md`.

## USER direction (2026-12-24, verbatim)

"My more than native just means that I was recognizing the lack of convergence under native previously. I'll let you
decide what was causing it and work from there. So essentially I want any compromises on performance to be well-used to
significantly speed up convergence."

## Diagnosis: why native did not converge

From the fix-history classification (`logs/mana-proto-a/replace-gap/report.md`, `class-c-split.md` on the proto-A
branch; summarised in the Dec 20 recommendation's last section):

- **58% of native's fix effort: payment re-decided after the search.** Two mechanisms:
  1. search and executor applied the line with two implementations kept in step by convention. **Removed** by the
     one-applier (`1d53c873c`).
  2. **c2: the per-cast payer is blind to the rest of the line.** It strands a later cast in search, rollouts and play
     alike, so the line is never found. The line-keep rung (`LineReducerKeepHold`), line-spare, excess-release, the
     Worldfire per-line rules and most of the ~15 hold rungs in `TapForCostSharedCore` are patches for c2 (about 77 of
     107 class-c commits). **Still present.**
- **32%: two descriptions of payability disagree.** About 15 enumerator gates, payability walks and order deciders each
  re-encode mechanics (land Auras at ~14 sites, filters at ~10, Utopia Sprawl's colour at ~6). Each fix in one site is a
  new disagreement with the others. **Still present.**

What the census shows today (`logs/one-applier/oracle-census-report.md`, 48 decks, 19 MISS-clean): ENUM-GAP 302 (a gate
refuses a payable line), APPLY-DROP 78 + APPLY-DROP-ORDER 57 (the payer strands a payable line), PHANTOM 7,245 (a gate
admits an unpayable line; CPU only), DOMINATED-CREATURE 315 / -LIFE 10,496 (payer ranking; contained per-case).

The ranking classes are contained, per-case work. The churn risk is in the two structural roots still present, so the
redesign spends its CPU there.

## Direction

1. **Line-complete payment inside the one applier.** When the applier pays a known line, the payer pays each cast with
   native's choice first. When a later cast of the line fails for mana, it backtracks over the earlier casts' alternative
   payments, ranked native-first, using the payer's own complete per-cast enumeration (never the oracle's code). The known
   line is a hard demand. The line stays OPTIONAL input: with no line, or past a breakpoint, native's ranking pays as
   today (USER 2026-12-20: a line-only payer does not replace smart payment on short lines, viewer, NC, 1v1).
   - Extra search fires only when native's first choice strands the line (an extra-search site; listed for USER review).
   - Then delete line-keep, line-spare, excess-release and every hold rung the backtracker subsumes, one at a time,
     each measured. Line-keep is also the payer's only use of oracle code (`MinimalPayments`), so deleting it restores
     oracle independence.
2. **The payer becomes the only payability authority.** Once (1) holds, enumerator gates are turned into sound
   relaxations (they may over-admit, never refuse a payable line), and the walks and the order decider's aggregate-pool
   projection are replaced by the line payer's verdict in the engine's order plus the USER-agreed fallbacks. Deleted one
   site at a time. ENUM-GAP and APPLY-DROP-ORDER disappear by construction; PHANTOM becomes CPU the relaxation's
   tightness controls.

## Performance stance

CPU is spent where it deletes approximations. Common case: native's first choice pays the whole line, zero extra work.
Costs to watch: proving a gate-admitted line unpayable (the D spike's failure mode: +235% Sea, +9,550% Jumbo by replay at
walk sites). Mitigation: a summed rest-of-line flow bound (`TapFlowInfeasible`) before recursing, and memo on the
mana-relevant board. A node cap may only re-price under a finite budget, never refuse at unlimited budget.

## Kill criteria (measured weekly from the start)

- Regressions per fix: re-run the fixed shadow corpus (the census corpus: 48 decks, seed 7310001, `MTG_MANA_ORACLE=2`)
  after each fix; count previously correct verdicts that broke.
- Rework share of effort. A trend where rework dominates is the convergence alarm (USER 2026-12-10).

## Step 0: count-only probe (byte-identical, default off)

Riskiest assumption: a bounded native-first line backtracker realises the stranded lines (APPLY-DROP) and what line-keep
rescues today, at an acceptable cost. Probe in the applier, flag default off, live play unchanged:
- at every applier mana drop, run the line backtracker on a scratch copy: count realised / not, nodes, time;
- at every line-keep firing, run it with line-keep off: does it reach a line-keep-equivalent realisation?
- report per deck on the census corpus decks with APPLY-DROP and line-keep traffic.

## Status

- 2026-12-24: plan written; step 0 delegated (agent brief in this session).
- 2026-12-24: step 0 DONE. Report: `logs/line-payer/step0-probe-report.md` (probe commit `ed33a8a90`). Byte-identity
  PASS on 13 decks x 40 games; probe-on CPU +22.7% (backtracking ~9%, recording ~13%). Real play: 103 drops, 0
  realisable in the given order; search: 42,753 of 745,612 drops realised (73% Niv). Line-keep: the payer alone
  strands 72% of firings; the backtracker reproduces 80.5% (same end board in 99%), the rest need float allocation
  (unspent float, filter-land output, over-tap). Step 1 needs: float-aware per-cast enumeration before deleting
  line-keep, a summed bound that restores sources removed mid-line (Natural Order sac), mana-only snapshots.
- 2026-12-24: step 1a DONE. Report: `logs/line-payer/step1a-report.md`; step-1b inventory:
  `logs/line-payer/step1b-inventory.md`.
  - **What replaced the per-pattern generators.** One GENERIC per-cast enumeration in the payer's own mechanics
    (`EnumerateGeneric`, a best-first state search over pre-taps, hold-outs and set-aside units, with board dedupe and a
    sound dominance prune). It replaced step 0's hold-outs and the float moves 1-6, which are deleted.
  - **Results on 13 decks x 40 games:**
    - hook-B misses 0 of 15,965 (per-pattern: 44);
    - hook A realised 68,727 search drops and 3 real (per-pattern: 69,184 and 2; the gap comes from the caps);
    - byte-identity PASS;
    - CPU +24.1% (per-pattern +25.6%).
  - **Oracle cross-check: no contradictions.** The shades gi13 "mixed" case is a sibling plan with a smaller X.
  - **Step 1b needs:**
    - the backtracker in the walks and continuations as well as the applier;
    - real replay in place of the probe's delta model;
    - a lazy enumeration (realisations cost 47 s of the 84 s hook-A time);
    - an arrival-aware flow bound;
    - then the rung deletions, one at a time, in the inventory's order.
- 2026-12-24: step 1b IN PROGRESS (applier only; the walks are next). `MTG_LINE_PAYER` (default off) makes the line
  backtracker live inside the one applier: an apply whose cast drops for mana while the backtracker realises the line
  RESTARTS from its entry with the realised payments pinned (`linepay::Restart`, `LiveScope`, `PinPay`), so every
  cast is replayed by the same applier in search and in the real game. `MTG_LINE_PAYER_ROLLOUT` adds the
  beyond-horizon rollouts. Lazy enumeration and an arrival-aware bound landed; caps bind only under a finite budget.
  Commit `c0bcbe4de`. Corpus (13 decks x 40): flag off and probe on byte-identical to `mtg.gen5`; live +10.3% CPU,
  live+rollouts +16.3%. Held-out A/B (seed 8100001, 15 decks x 400) and the oracle cross-check: running, scratch
  `build/scratch/line-payer/ab1.*`, `ok1.*`. Report to come: `logs/line-payer/step1b-report.md`.
- 2026-12-24: step 1b APPLIER DONE. Report: `logs/line-payer/step1b-report.md`; handoff:
  `logs/line-payer/step1b-handoff.md`. Search-only arm meets the bar on 12,000 held-out games (no deck net > 0;
  APPLY-DROP 43 -> 15; CPU about +5..+8%); rollouts arm has niv net +2 (all slower games recover at d8 b0), keep it off.
  Next: USER adoption call; the payability walks and `BindContinuationLineSeeds`; then delete rungs one at a time.
- 2026-12-24: step 1c DONE (report `logs/line-payer/step1c-report.md`, branch `wip/line-payer-20261224`).
  - A: the payability walks run the line backtracker (pass 2 only after a repairable native failure). 26,151 walk
    refusals the applier would have realised are gone; oracle classes unchanged. Held-out 6,000: 2 faster, 5 slower,
    every slower game recovers at d8 b0. CPU +7%.
  - Overhead: frames, records and the rewind snapshot are pooled. Held-out flag-on overhead goes from +4.9% to +3.7%,
    byte-identical.
  - B: the known rest of a line is carried across a breakpoint opener (`MTG_LINE_PAYER_DEMAND`). Outcome-neutral on
    6,000 held-out games; NC-safe by construction.
  - NC: restarts past a hidden event are 45% of search restarts and 8 real ones in 6,000 games, so the class is not
    ~0. Guard = rule 1 + native before the event (fixed prefix), with a unit test for library-order independence.
    Rule 2 (K-world up-front choice) and the 1v1 sampler interface are designed in the report but not built.
  - C: seven rungs stand down inside live frames (`MTG_LINE_PAYER_DROP`, adopted set): crit, crit-multi, rock,
    seq-walk, spare-tight, ramp-feed and the whole line-keep rung, each with 0 slower games. PREPAY_FLOAT_POOL stays:
    niv gi104 is unrecovered at d8 b0.
  - `MTG_PAY_ROLLBACK` deleted (byte-identical).
  - Adoption batch: `MTG_LINE_PAYER` default ON (search + real), rollouts off, demand on, the adopted drop set. GT is
    the parent's.
- 2026-12-24: PREPAY_FLOAT_POOL gap closed (branch `wip/line-payer-float-20261224`, report
  `logs/line-payer/float-report.md`). niv gi104's lost turn was a lost Generator Servant haste, not a payment: per cast,
  Tandem Lookout's `{1}` drained the second tagged `{C}` and Servant #13 paid without haste, so the backtracker never
  ran. `MTG_LINE_PAYER_HASTE` (default ON) makes such a haste strand run the backtracker (demand: take a tagged `{C}`,
  then pay the rest) and makes the enumeration's set-aside keep the tag. Held-out 6,000 (223 vs 255): every deck net 0,
  the one slower game (niv gi220) recovers at d8 b0; `kDropAdopted` now includes `kDropFloatPool`. GT is the parent's.
- 2026-12-24 ~16:30Z: ADOPTION (USER: "If we address these issues and it still seems to be working well then let's go
  with it."). NC: resized A/B (5 decks x 60; the other 6 are intractable under NC at play settings even flag off) 1
  faster / 0 slower; guard-lifted arm digest-identical, so rule 2 is not built. Clairvoyant final batch vs flag off
  (6,000): 6/6, net +1 game-turn, niv +1, maze +1, cyclone +2, selesnya -2, five_colour -1; all 6 slower games recover at
  d8 b0; CPU +9.2% (elves +65% is the outlier to cut). Landed on the shared branch with smoke+regression GT.
  Next: elves CPU; rollouts arm re-measure on the landed tree (unlocks deleting line-keep and `MinimalPayments`);
  `MTG_SERVANT_HASTE_KEEP` and `RAMP_FILTER_C_FEED` stand-downs; step 2 (gates as sound relaxations).
- 2026-12-24: hook-A verdict memo (branch `wip/line-payer-perf-20261224`, report `logs/line-payer/memo-report.md`).
  `MTG_LINE_PAYER_MEMO` (default ON; =0 byte-identical): exhausted / capped backtrack verdicts memoised per game on an
  exact key (interned snapshots, GameState::operator==; payer context by digest), looked up only past the root bound;
  plus the dead-board skip. Verify mode: 0 mismatches in 1.41 M hits. Held-out 6,000 (seed 8700001): identical play
  digests in all 15 decks (units moved by a hair in hinata, walls); backtracker time -27%, payer calls -44%, total CPU
  within noise. Elves heavy block: Elves CPU -14%, 39% of the line payer's added CPU removed. GT is the parent's.
- 2026-12-24 ~21:20Z: ROLLOUTS (branch `wip/line-payer-rollouts-20261224`, report `logs/line-payer/rollouts-report.md`).
  `MTG_LINE_PAYER_ROLLOUT` re-measured on the landed tree (12,000 fresh held-out games, seeds 8600001/8700001): 7 faster
  / 4 slower, every deck net <= 0 (niv -2, cyclone -1), all 4 slower games recover at d8 b0; NC A/B 1/0 on 500. CPU
  +8.8%. Commit `81c96500e` makes it DEFAULT ON (USER call on the CPU; GT is the parent's). Line-keep stand-down in the
  rollouts (bit 256) and everywhere outside NC (bit 512, measurement bits): net +1 on niv (gi290, recovers at d8 b0),
  so not adopted. Mechanism: a one-cast plan whose line hold owes a later cantrip; the line payer is ineligible there.
  `MinimalPayments` stays reachable outside NC until a one-cast demand lands (next step), then the rung's non-NC paths
  can go. NC keeps the rung (drop mask inert under the guard).
- 2026-12-25 04:06Z: BATCH 2 LANDED `461e7e8bc` on the shared branch with smoke+regression GT: perf cuts (byte-identical),
  hook-A memo, the cross-game leak fix (`dd553240a`: a line-payer Restart unwinding through the snow-look continuation
  skipped `--s_snow_look_depth`, so every later snow-look continuation on that worker thread was dropped, across games;
  now RAII, likewise `g_gy_damage_hoist_probe`), rollout payer DEFAULT ON, one-cast demand + line-keep rung retired
  outside NC (`MinimalPayments` unreachable from the payer outside NC), and `b016b0b75` (a Restart re-arms
  `pbfan::t_req`). Searched GT: smoke 0/1, regression 6 slower / 8 faster, all 6 recover at d8 b0. Order independence
  checked at 1 vs 4 threads (snow 150, four wide decks 160). LESSON: any state set around an apply must be RAII, because
  a Restart can unwind through it. Next: retire `MTG_SERVANT_HASTE_KEEP` / `RAMP_FILTER_C_FEED` if the payer subsumes
  them; cut the line payer's CPU (rollout re-applies and entry snapshots; Maze's one-cast step); step 2.
- 2026-12-25 ~07Z: CPU round 2 (branch `wip/line-payer-cpu2-20261225`, report `logs/line-payer/cpu2-report.md`).
  `d8b9dfa51` exact bookkeeping cuts in `LinePayProbe.cpp` (per-context stats cache, lookup-first CKey sets, pooled
  GenEnum boards, HookA text only when logged): digests AND units identical on the corpus (520) and held-out 12,000
  (seeds 9400001/9500001), order-independent at 1 vs 4 threads, scenarios 797/797, memo verify 0 mismatches; about
  -2% total CPU (noise band +-3%). Walk verdict memo parked (`wip/line-payer-walkmemo-parked-20261225`: 74% hits but
  ~0.5% CPU, re-pricing). MEASURED on the held-out 12,000, same binary back to back: the line payer costs +14.7% CPU
  over `MTG_LINE_PAYER=0` after the cuts (+17.2% before), at < 1% unit change: niv +44%, maze +24%, elves +23%,
  alchemist +17%. HookA is 42% of that, one-cast 10%, the rest untimed (recording, demand walks, restarts). Next:
  instrument restarts (niv 1.25M per 800 games) and consider resuming at the failing cast instead of re-applying.
- 2026-12-25 ~08:30Z: restart RESUME measured and PARKED (branch `wip/line-payer-resume-20261225`, report
  `logs/line-payer/resume-report.md`, diagnostic patch `logs/line-payer/resume-diag.patch`; no src change). The replay
  prefix a perfect resume could skip (attempt start to the first cast whose payment changed) is 0.9-1.4% of niv's CPU,
  0.1-0.3% of hinata's, < 0.1% elsewhere: ~0.2% of total CPU. The first changed cast is the first recorded cast in 65%
  of niv restarts; ~7/8 of the aborted attempts' time is HookA plus the casts that must be re-run anyway. Not exact as
  a bounded change: casts come from 21 sites of an ~11,200-line body (a general resume = a resumable-state-machine
  rewrite), and the replay's priced work to that cast differs from the aborted attempt's in ~40% of niv restarts, so
  a skip re-prices the search. Next CPU targets stay HookA per drop and the untimed per-apply recording / demand walks.
- 2026-12-25 ~08:30Z: STAND-DOWN (branch `wip/line-payer-standdown-20261225`, report `logs/line-payer/standdown-report.md`).
  Fourteen line-protection rungs inventoried and measured together outside NC (12,000 held-out games, seeds
  9100001/9200001: net <= 0 everywhere, CPU -2.1%), but the full unit target found holes the 15 decks cannot see, so five
  stay: scaled-land route and tap-first (demands outside the line), scarce-colour hold and line-spare generic-first + tight
  (line-payer gaps: a land Aura's host hold; a continuation whose rest ends in a creature Aura). `98b4e13f1` retires the
  other nine outside NC (`RungsRetired()`, was `LineKeepRetired()`; `MTG_LINE_PAYER_DROP` keeps bit 16 only): 0 faster /
  0 slower on 12,000 games, CPU -2.3%, NC identical, unit 5,416/5,416, scenarios 797/797, order independent. GT is the
  parent's. Next: close the two payer gaps, then re-test the scarce hold and line-spare for retirement.

- 2026-12-25 ~12Z: GAPS CLOSED (branch `wip/line-payer-gaps-20261225`, report `logs/line-payer/gaps-report.md`). The
  stand-down's two gaps were not the suspected ones. (1) EDF scarce hold: Cloud of Faeries' ETB-untap tap-ahead made
  every drop unmodeled; it is now captured at its three sites and replayed by the backtracker (`CarryTo`). (2) Auras Kor
  line-spare: a continuation's line sequence was bound in list order but cast in rank order, so it went invalid before
  the one-cast demand could read it; `LineSeqRealisedOrder` now runs for continuations too. (3) Found by the unit
  target: the arrival-aware rest bound paid a moved creature cast's pips as noncreature (a false root-infeasible on
  Spirits). `49ee49f8b` + `8f9342561` retire the scarce-colour hold and line-spare generic-first / tight outside NC
  and delete `MTG_LINE_PAYER_DROP`. Results:
  - held-out 17,100 games (seeds 9900001/9910001): 1 faster / 0 slower, every deck net <= 0, CPU -3.2%;
  - NC 500 games: digest-identical, CPU -0.9%;
  - order independent at 1 vs 4 threads; unit 5,417/5,417; scenarios 797/797.
  Thirteen decks' digests moved, so GT is the parent's. Still live outside NC: scaled-land route and line-float
  tap-first.
