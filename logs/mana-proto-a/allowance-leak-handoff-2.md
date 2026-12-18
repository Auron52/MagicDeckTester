# Allowance leak, pass 2 (by construction): handoff (2026-12-18)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-allowance-leak`, branch
`wip/mana-proto-a-allowance-leak-20261217`. The predecessor's handoff is `allowance-leak-handoff.md`, in the same
directory. Read it first.

## Done (commits)

- `2361df34b` (`HEAD:src` `9c55e57bb78acb2502da11d1d2ba2b02a26eae68`): **split enumeration by construction**.
  This is WIP. It had not been built or gated when it was committed; the gate status is below. Diff vs `8b5be3187`
  on `src/`: 6 files, +435/-71. That includes the predecessor's +350/-60. This pass alone is +126/-52.
- `320a2e89f`: gate tools.
  - `logs/mana-proto-a/leak/focus_arms.py` replays focused-gate games by job name under the arms original,
    sidecar and pNN.
  - `logs/mana-proto-a/leak/drift.py <label>` prints gate 1 against `focused-m2p50` plus the drift summary.
  - Copies of `run-allowance-focused.py` and `compare-allowance-focused.py`. They take SOURCE from their own
    location, so these copies run from this worktree.

### What 2361df34b does

- **`EnumeratePlansCore`** is now a wrapper; the old body is `EnumeratePlansCoreBody`. In a split game
  (`augview::Split()`):
  1. It runs the ORIGINAL walk literally, in frame `augview::kOld`. A's generation is off there through
     `manasolve::play::SetGenerationGate(&augview::OldOnly)`, which gates `AugmentGenerationOn()` and
     `AugmentAdmits()`. Views are capped, and the walk is billed and recorded as the original.
  2. It then runs A's DELTA walk in frame `kDelta`, inside an `AugAllowanceScope`. That scope is credited with the
     original walk's units, through the new `SearchBudget::EnterAllowance(cap, credit)`, so A pays only for its
     extra work. `cachecharge::t_rec` is nulled, so the delta is never recorded into an enclosing cache's cost.
     `t_open` is raised, so nothing is shared-stored.
  3. It keeps only the delta's `mana_solver_added` plans. It drops each A twin of an original plan: a
     `BpCandFingerprint` bucket, confirmed by `Plan::operator==` with the tag cleared. The kept plans are
     appended behind the original list.
  4. It restores the running channels the delta walk dirties: `g_bp_derive_interrupted`, `g_walk_abandon_acc`,
     `decisionwork::t_charge_acc` and `foldsel::g_from_odometer`.
  5. When the allowance is spent, the delta is not walked (`t_allow_refused++`).
  6. Nested enumerations inside either frame are NOT split. In kOld they are pure original; in kDelta they are
     A's merged lists.
- **`augview::OldOnly()`**: true in kOld and false in kDelta. Outside both frames it is as before.
  **`augview::ASide()`**: kDelta, or (outside the frames) `t_full > 0` or `t_open > 0`.
  `NoSharedStore()` is now `ASide()`.
- **Base-view generation** outside enumeration (the Solve consider chain, i.e. base playouts) is now the
  original's, through the same gate. With `MTG_MANA_NATIVE_TAIL` off, base rollouts generated with A before
  this pass. That was an unscoped leak not on the predecessor's list.
- **Memos that hold generation-dependent answers** are bypassed on A's side: the Solve memo (`memo_ok`),
  `RolloutPreCombatSolve`'s m1 memo, and `SearchedSecondMainMemoized`. The searched-m2 memo's hits skip budget
  consumption, so an A-side store served to base was a live leak class.
- **kDelta keys** fold their own tag in `BuildSimKeyBase` (`"AUGDELTA"`), so everything A's walk caches lives
  apart from the original's.
- **Deleted:** leak 5's widened-visit pricing (`EnumChargeScope::aug_mode/aug_visits`, `aug_visit_bound`,
  `AugBillAllowance`). It is subsumed: the base walk is never widened now.

## Sites ledger (converted vs patched)

| Site | Status |
|---|---|
| Plan generation, everywhere (node list, main 2, continuation lists, tranche/group/rev, SolveWithLookahead root): `EnumeratePlansCore` | **CONVERTED**: original walk literally, then A's delta separately. Closes by construction EDF 1543574 (an A twin as the dedup representative: the original list never sees A) and EDF 1541798 (widened visits and different visits inside the bound; the base walk is literally the original's). Pending gate. |
| Widened-walk pricing (leak 5) | **CONVERTED** (deleted; subsumed). |
| Base playouts (Solve consider chain) | **CONVERTED** (generation gate). |
| Gen-dependent memos (Solve, rollout-m1, searched-m2) | **PATCHED**: three bypass predicates, all on the same `NoSharedStore()`. These are separate cache sites, with no common store point to convert. |
| Running channels dirtied by the delta walk | **PATCHED**: an explicit list of 4 globals saved and restored in the wrapper. **Evidence of entanglement:** the walk communicates through thread-locals with no common save point, so this list is maintained by hand. Running the delta first and the original last would avoid it for last-writer globals, but not for stride accumulators. |
| Scoring loops (A plans interleaved in the shared list; private dedup sets, `AugAllowanceScope` at FSLineWin m1, waves, group, rev, m2, m2 waves, tranche) | **PATCHED** (predecessor; kept). These are not convertible without duplicating the ~1500-line per-plan loop bodies: the loop body is a single shared routine with index-keyed state (beam, IdHint idx, `scanned`, nskip `bp_base`). A plans sit in the same list, and each base-state touch is diverted per site. This is the biggest **entanglement**. |
| Continuation lists: A behind old (`ContAddedBehind(whole)`), `CandSeq::CapAt`, walker A tails, `BpCanonFront` old-only, MAXBASE double count | Kept from the predecessor. These are construction-shaped: the old prefix is literal and A is behind. |

## Gate status

Build OK (`build/scratch/mana-proto-a/leak/mtg.split1`). Focused run at 50%:
`build/scratch/mana-proto-a/allowance/focused-split1/result.json`. The full log, including drift.py and the
compare output, is `build/scratch/mana-proto-a/leak/focused-split1.log`.

- **Gate 1 PASS.** original, off and sidecar are 46/46 identical to `focused-m2p50`.
- **Drift (the games where A leaves the result unchanged):** 12 of 46 such games; 9 exact; sum |base - original|
  = **2,367**.
  - BloodSun 1542373: +1,178. It is listed twice, as `depth1slots4__` and as `gain__`.
  - NivMizzet 1542367: +11.
  - On fix8 these games included NivMizzet at -9,243 and EDF 1543574 at -259.
  - Over all 46 games the compare script's figure is 321,898, against 417,038 on fix8 and 459,014 for the sidecar
    arm. Most of that is gain games, where base is not expected to match.
- **Gate 2 FAIL.**
  - Bruna 1543641: T5, base 39,229 = the original.
  - Gains kept: 30/34. LOST:
    - Beasts 1542528: T6 vs T5. allow 0 and base = the original exactly, so A was never scored.
    - BloodSun 1542373: T7 vs T6.
    - Elves 1542447: T4 vs T3.
    - NivMizzet 1542367: T4 vs T3.
  - Controls: BloodSun c37 1542373 changed T6 -> T7. **publoss BloodSun 1541874 changed T6 -> -1** (no win),
    with base 290,398 vs the original's 262,458. This is the worst result; investigate it first after Niv.
    Goblins 1526322 improved, T4 -> T3.
- **CPU (focused, 2 threads):**

  | Arm | cpu_ms |
  |---|---|
  | split allow | 98,914 |
  | fix8 allow | 108,454 |
  | original | 104,311 |
  | sidecar | 100,173 |

  Units: allow 1,281,676 (base 1,094,676 + allowance 187,000); 212,412 scopes, 3,398 refused. **The double walk
  does not cost CPU here.**
- **Reading:** construction removed the base drift almost everywhere. The 4 lost gains are consistent with the
  *structural gap* the coordinator named. Beasts and Elves 1542447 had no A scopes or tiny ones, so their prior-A
  gains came from A where the base view now hides it: base playouts (now native) or inner-node lists. That is the
  same question as Niv's (below).
- Not yet run on the split build: the per-witness base == original replays (AA 1543088, 1DropBurn, EDF
  1543574/1541798) and the A-later games. The focused set only covers part of them.

## NivMizzetCombo 1542367 (open item 1)

On fix8 (`build/scratch/mana-proto-a/leak/niv1542367-fix8`, `focus_arms.py`):

| Arm | Result | Units |
|---|---|---|
| sidecar (prior A, no allowance) | T3, digest 58f4ea5d | 19,995 |
| p50 | T4, digest 8af5c273 = the original's | units 41,354, allow 4,877, base 36,477, scopes 172, refused 0 |
| p100 | identical to p50 | |
| p200 | identical to p50 | |
| original | T4, digest 8af5c273 | 45,720 |

So it is **not the cap**: the allowance spends 4,877 and refuses nothing. The T3 line is unreachable under the
allowance at any percentage, which makes it structural. Base (36,477) is also below the original (45,720) at the
original's digest. That is a base-drift game too.

**Coordinator's question (not yet answered, the FIRST remaining item):** does A find T3 at d8 b0? It is one of
the 34 gains verified at exact depth, so a T3 A line should exist. If it does, find WHERE the winning A plan sits.
- At the root or a walker tail: the allowance should have found it, so it is a bug in the scoping.
- Deeper, inside a base plan's subtree: the base view hides A entries at inner nodes (capped continuation lists;
  A tails only from the FSLineWin main wave and the m2 wave), so that is a **structural gap in the split**.
  Record it in the ledger. It decides whether "base = old code, A = separate delta" can keep A's real gains.

How to find it:
- Run `focus_arms.py <bin> <out> sidecar gain__NivMizzetCombo_1542367 -e MTG_BUDGET_MS=0 -e MTG_DEPTH=8`, or
  however the d8 b0 recovery runs were configured in `allowance_p50_recover`; check its manifest.
- Then trace the sidecar arm with `MTG_FSW_TRACE=1 MTG_FSW_TURN=3` (`[fsw] aug=1` lines show the A-tagged plans
  and their `g_fsw_path` depth) against p50 with `MTG_AUG_LEAK_TRACE=1` (`[lt] refuse` / `open`).

## Remaining, in order

1. NivMizzet 1542367: the d8 b0 check plus the location of the T3 A line (above). On split1, Niv is T4 with base
   45,731 vs the original's 45,720 (allowance 8,635). Do the same location check for **Beasts 1542528** (allow 0:
   A never scored) and **Elves 1542447**, then root-cause the **BloodSun 1541874 control** (-1).
   - To test whether the playout gate is the loss, run those games with the gate limited to enumeration. Make
     `SetGenerationGate` answer only for `t_frame == kOld`: one line in `s_aug_generation_gate`'s target.
   - If Beasts and Elves recover, A's value there came through base playouts. That is a USER question: can base
     rollouts keep A? That breaks "base sees what the original sees".
2. DONE: the focused gate on the split build (above). The command, for re-runs:
   - Copy `build/Release/mtg` to `build/scratch/mana-proto-a/leak/mtg.split1`.
   - Run `AF_EXTRA="MTG_AUG_ALLOWANCE_PCT=50" bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots 2 --cap-gb 12 -- python3 logs/mana-proto-a/allowance/run-allowance-focused.py split1 build/scratch/.../mtg.split1`.
   - Then run `python3 logs/mana-proto-a/leak/drift.py split1` (gate 1 and the drift summary) and
     `python3 logs/mana-proto-a/allowance/compare-allowance-focused.py split1` (gate 2).
3. Base == original witnesses on the split build: AA 1543088, Bruna 1543641, AA 1543259/1543267, 1DropBurn
   1543353/1543709/1543738, EDF 1543574 and EDF 1541798 (`run_arms.py` with the arms old and p50; EDF 1541798
   needs `RA_ALLOW=build/scratch/mana-proto-a/allowance-p50-published`). The A-later games AA 1541749, EDF 1541798
   and AA 1543227 at play settings.
4. If base still drifts, check these first:
   - (a) The old walk's `cachecharge` record and replay: the delta walk sits inside the old walk's enclosing record
     scope (it is nulled, but check).
   - (b) Allowance-side cache stores that evict base entries in capped caches (the bp enum cache's
     `s_evicted`/`s_kept`).
   - (c) `decisionwork` still counts A units: the brief's known gap.
5. Known budget-only gaps still open: no A tails from the group, rev and SolveWithLookahead walkers; demoted-list
   A entries unreachable at budget.
6. CPU: the split walks every un-memoised base enumeration twice. Measure the premium on the focused set
   (`cpu_ms` in `result.json`) before any population screen. The population screens are the parent's to run.

## USER rulings (verbatim, as given in the brief)

- *"the biggest concern is that we struggle to support the new case without breaking something else ... The point
  is to keep things moving forward and not constantly churn on changes."*
- *"It has to show a signficantly accelerated development effort and that we can converge toward a solution."*
- *"the augment route must leave the play budget essentially untouched"* and *"(part of the issue with them being
  searched is that the budget kicks in and quality degrades, in addition to the CPU hit)"*.
- From the design doc (December 17): *"For the average test you can feel free to try additional seeds and add them
  together. ... I would focus on play settings if you can, since those are the most important. I don't
  particularly care to prioritize only the regression seeds."* and *"I'm not talking about unrecoverable games in
  the d8 b0 sense. If they cannot be recovered there that is a bug to fix. This is just for variance in the
  averages."*
- *"6% is potentially okay if it solves our problem. My bigger concern is that A might not meet our other needs. It
  has to show a signficantly accelerated development effort and that we can converge toward a solution."*

Brief constraints:
- Experimental only. Never touch `phase-1-2-deck-analyzer`, shared defaults, profiles, GT or `references/`. Push
  only your own `wip/*` branch.
- Build only with `./build.sh` (Release), waiting about 200 s after editing source.
- No timeouts. No `pkill -f`.
- Run every engine job through `box_lane.sh --slots 2 --cap-gb 12`, and never take the big slot.
- Wait on jobs with `run_in_background` and a PID or DONE marker.
- No greedy pick in the search window. Completeness at unlimited budget is the invariant.
- Do NOT launch the 69,000-game population screens.

## Running jobs at handoff

- None. The build finished (EXIT 0) and the focused gate finished.
