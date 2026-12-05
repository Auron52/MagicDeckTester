# Keep Mana -- reduce the cost of SEARCH (general, sound) to get under the 3x gate (brief)

USER rulings (2026-12-04/05), verbatim, binding:
- *"We should optimize for performance to get down the cost of Keep Mana rather than just accepting it."*
- *"We should not be changing the mulligans in order to get it below the gate."*
- *"That also sounds like the same kind of deal. It is a change meant to cheat the gate rather than optimize play."*
  (said of the bottom-trial horizon v2 / refute levers, which only cheapen the pre-keep-table bottom trials)
- *"We don't need to optimize mulligans. That is what the mulligan profile does."*
- *"Or rather than optimize to reduce its cost by making it weaker."*
- *"So, to be clear reducing its cost by reducing the cost of search is a great thing, because it helps everywhere.
  What I don't want to do are changes that only impact the performance before the mulligan profile. That is what I
  consider cheating the gate."*

- *"Essentially those changes do not help mulligan profile generation or the search after, so they are completely
  useless."* / *"All they do is make it look like the deck is faster than it actually is."* (of the v2 horizon /
  refute levers and the keep-rule arm)

So: OUT = anything touching keep/mulligan/bottom-trial logic, anything that makes play weaker (lossy narrowing to buy
cost). IN = sound collapses of wasted branching and per-node cost in the play search, generic (every deck benefits).

## Where things stand
Ledger `docs/design/analysis-Keep Mana.md` (sections from "Perf round 2" on). Base tree (USER land/Eye prunes +
discard KEEP buckets) costs 3.02-3.09x Hinata on the gate's worst shape (2HG d5 b20; gate4 table in the ledger).
Pre-existing perf work: `docs/design/keepmana-perf.md`. ~90% of units are bottom trials, but those are full games at
play settings, so a cheaper play search cheapens them too -- and that is the legitimate route. Measure the REAL-GAME
decisions (e.g. `--bottom-trials` excluded / the per-decision census of the played game), not trial-only cost.

## Task
0. **Delete the useless levers first** (USER: "completely useless"), in their own commit(s): `MTG_BOTTOM_TRIAL_HORIZON`
   (v2, incl. `m_real_horizon_cap` and its GameEngine plumbing), `MTG_BOTTOM_TRIAL_REFUTE` (+ `budgetbind::t_silent`,
   which only the refutation reads), `MTG_CURVE_EARLY_PLAY` and the `MTG_BATCH_MULL_STATS` diagnostic, with their
   HeuristicArm slots, unit tests and code comments. Find them with `git log -p` on this branch (commits d37765765..,
   6a79c1a0e, 68bfbd91b, 9c518f9f1, 0b7f8e94b and their rebased equivalents) -- remove the code, keep the design docs
   (add a short "DELETED 2026-12-05 per USER" note at the top of `bottom-trial-horizon-crossdeck.md` and
   `keepmana-keeprule.md`; keep `proven-no-win-finish.md`'s site audit, noting the counter is gone and that the
   go-off seeds running only unbudgeted is still owed to the USER). Leave `MTG_KEEPMANA_M2_DEFER*` (a pending USER
   decision) and the Keep Mana land/Eye prunes + discard buckets. All of these levers are default OFF, so the deletion
   must be BYTE-IDENTICAL: verify with one pooled batch (the gate4 km_* rows with flags all false + a few rows of
   Walls / Clerics / Storage Lands / Hinata) against the pre-deletion binary
   `/workspaces/MagicDeckTester2/build/scratch/kmprov/gate4/bin/mtg` -- same digests and units.
1. **Census.** On Keep Mana at the gate shapes (std d5 b20, 2HG d5 b20; d3 b10), find where the play search's units
   go: per-decision units, the most expensive decision types, and their branching (the repo's enumeration/odometer
   census tools -- grep `docs/design/` and `src/ai/` for census / odometer / `MTG_*CENSUS*`). Name the top cost sites
   with numbers.
2. **Find unreasonable branching** at those sites (CLAUDE.md COLLAPSE WASTED SEARCH): symmetric or dominated options,
   interchangeable permanents (untappers, identical lands, mana-payment permutations, fetch/land-drop orders,
   Eldrazi cast timing duplicates...). For each: is a SOUND dominance / identity fold available (collapse freely,
   default ON) -- or is it lossy (USER decision; build behind a lever default OFF, measure, report; do not adopt)?
3. **Implement the sound folds**, generically (CLAUDE.md: generic cards, not deck-hardcoded; NO GREEDY; COMPLETENESS
   AT LARGE BUDGET; NO UNBUDGETED-ONLY CHANGES; "do nothing more" always offered). Unit cases.
4. **Validate:** `mtg-test` (build its target first), `test/scenarios.sh`, smoke (`MTG_PGO=0`; known pre-existing
   movers vs GT: the 4 Gods rows + Cyclone d5 s1001). A sound fold that moves a suite deck's play is a play change:
   held-out A/B on the decks that move (one pooled batch, per-job flags), every slower game to `--depth 8
   --budget-ms 0`. Then a Keep Mana gate re-measure (manifest `build/scratch/kmprov/gate4/gate4.json`, km_* + hinata
   rows only, flags all false; run with cwd = a worktree root).
5. If nothing unreasonable is left, say so: then the residual cost is per-node (allocation / evaluation profiling with
   `./build.sh profile` + perf) -- report the top per-node costs rather than stopping.

## Setup
- New worktree `.claude/worktrees/keepmana-search` (under the repo, NEVER /tmp) on a NEW local branch
  `keepmana-search` from `keepmana-analysis` (695e82adc or later). LOCAL; NEVER push (subagents never push).
  Build `MTG_BUILD_JOBS=4 ./build.sh` (build dir goes on the volume). Scratch: `/workspaces/MagicDeckTester2/build/
  scratch/kmsearch/`. Write-up: `docs/design/keepmana-search-cost.md`. Do not edit the ledger.
- The levers `MTG_BOTTOM_TRIAL_HORIZON`, `MTG_BOTTOM_TRIAL_REFUTE`, `MTG_CURVE_EARLY_PLAY`, `MTG_KEEPMANA_M2_DEFER*`
  stay OFF; do not build on them.
- Read first: `CLAUDE.md`, `.claude/skills/coding-conventions.md`, `.claude/skills/mtg-ai.md`. `src/ai/TurnSolver.cpp`
  is ~120K lines: grep + line ranges ONLY. Use Explore subagents for wide greps if that saves context.

## CPU: USER cap 6 threads for the whole session
You have **cores 1,2,3,4,5** (`taskset -c 1,2,3,4,5`, `--threads 5`, `MTG_BUILD_JOBS=4`); one leftover single-thread
d8 b0 replay may still occupy a core. Pool arms into ONE `mtg --batch`; `setsid nohup ... &` + a DONE marker; wait
with a `run_in_background` waiter on the marker ONLY (no heartbeat watches). Never `pkill -f`; no `timeout`; no `cd`
in compound commands; no `rm -rf`. Check `free -g` before a big run.

## Context rule
At ~250K context: finish the step, commit WIP if consistent, write `logs/keepmana/searchcost-handoff.md` in the
keepmana worktree (commits, what remains in order, every USER quote above VERBATIM, running jobs + DONE markers,
measurements) and stop with a short report naming it. 400K is the never-exceed limit.

## Report (short)
Top cost sites (numbers); each unreasonable branching found and its classification (sound / lossy); folds built,
their tests and validation; gate re-measure; anything needing a USER decision.
