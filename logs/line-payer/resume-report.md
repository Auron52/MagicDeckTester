# Line payer restart resume: measured and PARKED (2026-12-25)

Branch `wip/line-payer-resume-20261225`, from `47ab1b7a0` (src identical to `d8b9dfa51`, the cpu2 final binary).
**No src change is proposed or committed.** The idea was measured first; it cannot be exact without rewriting the applier
into a resumable state machine, and the most a perfect resume could save is ~1-2% of Niv's CPU and ~0.2% of total CPU.
Per the brief ("if the idea cannot be exact and the saving is small, stop and report"), it is parked here.

USER stance: *"I want any compromises on performance to be well-used to significantly speed up convergence."*

## 1. What a resume could save: measured, not estimated

A temporary diagnostic (`MTG_LP_RESUME_DIAG=1`, patch in `logs/line-payer/resume-diag.patch`, only
`LinePayProbe.cpp`; not committed to src) instruments every restart of an apply (LiveScope kind 0):
- at the backtracker's realisation it finds the **first changed cast** c: the first line cast whose realised payment
  (pre or post mana snapshot, `Key`) differs from what the aborted attempt recorded;
- in the replay it measures the time and the priced work (`workctr::t_priced`) from the attempt's start (after the
  rewind) to `CastPre` of cast c. **That is exactly what a resume could skip**: everything before c replays
  unchanged, and everything from c on must be re-run because a payment changed;
- it also sums each aborted attempt's whole time (the cpu2 report's "restart waste" upper bound, which includes the
  backtracker run that decided the restart) and compares the replay's priced delta to c with the aborted one's.

Play is unchanged with the diagnostic: on prof.json (6 decks, seed 9600001, 96 games) digests and units are identical
to the base binary (`mtg.base` = cpu2 `mtg.fin`).

| run (2 threads, lane) | deck | games | deck CPU (s) | restarts measured | **skippable prefix (s)** | share of CPU | aborted attempts (s) | share | priced mismatch |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| diag2 seed 9400001 | nivmizzetcombo | 100 | 232.5 | 40,367 | **2.04** | **0.88%** | 16.31 | 7.0% | 39% |
| diag2 seed 9400001 | hinata | 24 | 280.6 | 7,794 | **0.28** | **0.10%** | 2.55 | 0.9% | 3.6% |
| prof seed 9600001 | nivmizzetcombo | 20 | 68.6 | 23,777 | **0.99** | **1.4%** | 8.57 | 12.5% | 45% |
| prof seed 9600001 | hinata | 8 | 63.2 | 5,716 | **0.17** | **0.28%** | 1.57 | 2.5% | 10% |
| prof seed 9600001 | five_colour | 16 | 41.6 | 670 | 0.03 | 0.08% | 0.22 | 0.5% | 1% |
| prof seed 9600001 | maze_s_end | 16 | 41.8 | 79 | 0.007 | 0.02% | 0.29 | 0.7% | 59% |
| prof seed 9600001 | walls | 16 | 16.7 | 171 | 0.009 | 0.05% | 0.07 | 0.4% | 25% |
| prof seed 9600001 | elves | 20 | 3.7 | 12 | 0.0006 | 0.02% | 0.005 | 0.1% | 0% |

(CPU in the lane runs beside another agent's 32-thread batch, so absolute seconds are inflated; the shares are what
matter. The prof sample reproduces the cpu2 report's "niv 11.1%" aborted-attempt bound.)

**Where the restart waste really is.** Of the aborted attempts' time (niv 7-12% of its CPU), only about one eighth is
the replayed prefix a resume could skip. The rest is the backtracker run that decides the restart (HookA) and the casts
from c to the drop, both of which a resume still needs. The first changed cast is the attempt's **first recorded cast in
65% of niv restarts** (ord 0: 30,544; ord 1: 12,982; ord 2+: 3,656, search and demand restarts together), so the
skippable prefix is usually only the pre-cast part of the plan (land, setup).

**Ceiling for the whole suite**: niv is ~12% and hinata ~33% of the held-out CPU (cpu2 table), so a perfect resume saves
about 0.12 x 1.4% + 0.33 x 0.2% = **~0.2-0.25% of total CPU**, roughly 1/60 of the line payer's +14.7% and
far inside the +-3% noise band the cpu2 agent measured between identical runs. It is ~1/30 of Niv's +44%.

The payability-walk restarts (niv 222K of ~1.25M restarts per 800 games) replay a walk, which is a few payer calls at
~6 us each: ~0.1% of niv's CPU in total. Not worth touching either.

## 2. Why an exact resume is not buildable as a bounded change

1. **The replay cannot start mid-body without suspending the whole applier.** `ApplyPlanDirectBody`
   (src/ai/TurnSolver.cpp, lines 85768-97008, ~11,200 lines) pays casts from **21 `apply_one` call sites**: the
   ordered list, the sac-land loops, the Spectacle hoist, the deferred re-solve passes, the continuations of
   breakpoints, and 13 nested `ApplyPlanDirect` calls. They sit inside nested loops and lambdas with hundreds of body
   locals (bp_truncate, pin cursors, deferred-site watermarks, put-back tables, karoo/slot hooks, dig/put-back
   channels...) and 600+ thread-locals in the file. To resume "at cast c" exactly, all of that has to be captured at c
   and restored. The one existing resume point, `BpPrefixSnap` (the breakpoint node's resume at the deferred re-solve),
   covers one fixed site and needed ~30 fields, nearly each one added after a separate exactness bug (its comments list
   them: put_armed, main_bp_ord, passes, the pin cursors...). A general resume at any of 21 sites is a rewrite of the
   applier into a resumable state machine. That is the shape of risk the one-applier work just removed, not a CPU cut.
2. **Even a perfect body resume would re-price the search.** The replayed prefix charges the priced meter
   (`workctr::t_priced`, read by the priced decision ceiling) and the work counters. Skipping the prefix removes those
   charges, so the budget would trip at different events. The skip could be made meter-neutral only by charging what
   the replay WOULD have charged, and the measurement shows that is not knowable from the aborted attempt: **the
   replay's priced delta to c differs from the aborted attempt's in 39-45% of niv restarts** (demand walks that do not
   re-run after a demand restart, warm caches, one-cast checks). So a resume is a re-pricing at best: a play change
   that needs the held-out A/B, for a ~0.2% CPU saving.
3. The cheap non-exact alternative, patching the drop-time board with the realised payments' deltas instead of
   replaying (the backtracker's own `Transfer` model), is exactly what step 1b rejected: the re-apply is the truth
   (stale pins, redrops and resolutions that depend on what was tapped all exist: niv 32K stale pins per 800 games).
   It would be a play change and less sound, again for <= 1/8 of the restart time.

NC ruling check (*"We need to make the tricky payment decision before we reveal the new cards."* / *"Importantly we cannot
look at our actual future first."*): nothing here touches the NC guard; no code changes.

## 3. Validation

No src change, so the brief's byte-identity, order-independence, unit, scenario and CPU A/B runs do not apply: there is
no new binary to compare. What was run:
- the diagnostic binary (`mtg.diag`, base + the diagnostic patch, `./build.sh`, MTG_PGO=0) on prof.json against
  `mtg.base`: per-job digests and units **identical** (6/6 jobs);
- the measurements above (prof.json and a 124-game niv/hinata sample on seed 9400001).

Scratch: `/workspaces/MagicDeckTester/build/scratch/line-payer-resume/` (`diag.*`, `diagbase.*`, `diag2.*`, `mtg.diag`,
`mtg.base`).

## 4. Recommendation

Do not build restart resume. Where the line payer's remaining CPU can actually be cut, by size (from the cpu2 report and
this measurement):
1. **HookA per restart and per drop** (42% of the line payer's overhead; the bulk of the "restart waste" too): ~7/8 of
   each aborted attempt's time on niv is the backtracker run that decides it plus the casts it must re-run. Cheaper
   verdicts (a better memo key, a tighter root bound) or fewer drops are where niv's +44% lives.
2. **Untimed per-apply work**: recording snapshots on every live apply and the demand walks (hinata 22.5M, niv 10.7M per
   800 games).
Both are re-pricings (they skip payer calls that count `workctr::kPay`), so each needs the held-out A/B. Weigh them
against the USER's stance that performance compromises should buy convergence: the line payer's CPU is the price of
the convergence it bought, and it is now ~+15% with no big exact cut left.
