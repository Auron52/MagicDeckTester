# Keep Mana -- perf round 2: get the deck under the 3x suite cost gate (brief)

USER (2026-12-04), verbatim:
- *"We should optimize for performance to get down the cost of Keep Mana rather than just accepting it."*
- *"We should prune land searches to 1 option each and Eye of Ugin searches to 1 option (Emrakul) in most cases."*
- *"For lands you get Breeding Pool with anything that can get it (Nature's Lore, Misty Rainforest) and Forest with
  everything else, unless we are out of the desired target."*

## Setup
- Worktree `/workspaces/MagicDeckTester2/.claude/worktrees/keepmana-perf`, branch `keepmana-perf` (LOCAL, from
  `keepmana-analysis` c8e5dc7d6). Commit there; NEVER push. Absolute paths; no `cd` in compound commands; no `timeout`;
  no `rm -rf`. Build with `MTG_BUILD_JOBS=N ./build.sh` inside the worktree (its `build/` goes on the volume).
- Do NOT edit `docs/design/analysis-Keep Mana.md` (the parent owns it). Write your write-up to
  `docs/design/keepmana-perf.md` in your worktree; the parent folds it into the ledger.
- Read first: `CLAUDE.md` (NO GREEDY rule: heuristics live only in a DecisionProvider and only restrict/order options;
  COMPLETENESS AT LARGE BUDGET; COLLAPSE WASTED SEARCH; NO UNBUDGETED-ONLY CHANGES; the adoption bar),
  `.claude/skills/coding-conventions.md` (every `MTG_*` flag via `EnvOn`), `.claude/skills/mtg-rules.md` before
  touching rules code, the ledger sections "Cost work", "4-bis / 5j", "d0 / rollout evaluation", and
  `logs/keepmana/perf-handoff.md` (round 1: what was measured and ruled out). Card data: `src/cards/data/cards.json`.

## CPU: USER cap 6 threads for the whole session
You have cores 1-5 now (`taskset -c 1-5`, `--threads 5`, `MTG_BUILD_JOBS=5`). The parent has one run on core 0;
when `/workspaces/MagicDeckTester2/.claude/worktrees/keepmana/build/scratch/keepmana/fetchab/M2_DONE` exists you may
use cores 0-5 (6 threads). Pool A/B arms into ONE `mtg --batch` (manifest per-job `"flags"` takes HeuristicArm levers
as JSON booleans; other env flags need separate processes). Wait on runs with a `run_in_background` waiter on a DONE
marker (`setsid nohup ... &`; `$!` is setsid's PID, not the child's). Never `pkill -f`.

## The target
Gate = per (deck key, depth, budget) shape, thread-wall ms/game, worst shape vs Hinata's worst, in ONE pooled tier run
(`scripts/suite_gate.py`; round 1's clean measurement: `build/scratch/kmperf/gate.out`, rows in
`logs/keepmana/rows.patch`, which is NOT applied to `test/regression_cases.sh` -- measure with a scratch manifest of
those rows + Hinata's searched regression rows, the way round 1 did). Round 1: keepmana2hg d5 b20 **37.05 s**
(worst), keepmana d5 b20 25.51 s, keepmana d3 b10 12.94 s; Hinata worst 9.08 s -> **4.08x**. Under 3x means the
worst Keep Mana shape <= ~27 s at Hinata 9.08 s; aim for clear margin (<= 2.7x), because the host is shared and noisy.
~90% of units are the mulligan bottom TRIAL games (no keep table; the static keep rule mulligans 67% of hands and is
USER-owned -- do NOT change it).

## Step 1 -- the USER's prunes (USER-approved heuristics; implement in KeepManaProvider, default ON)
Provider hooks only (they restrict options; the search still branches over what is left). Human play (viewer /
claude-play) and `MTG_UNPRUNE=fetch` / `tutor` (the existing unprune gates for these hooks) must still offer every
legal option.
1. **Land searches -> 1 option.** Any search that can find Breeding Pool (Nature's Lore: a Forest card; Misty
   Rainforest: Forest or Island) gets Breeding Pool; everything else (Search for Tomorrow, Myriad Landscape, any other
   basic-only search) gets Forest. If the desired target is not in the library, fall back to the other (Forest for a
   Pool search; for a basic search with no Forest left, whatever basic remains). Myriad Landscape's COUNT axis (fetch
   fewer than two): the USER said "1 option each" -- take the full count unless the code shows the partial count is a
   separate decision the USER's words don't cover; if you keep it, say why in your report.
   Breeding Pool's shock choice (pay 2 or enter tapped) is an as-enters choice, not a search target -- leave it searched.
2. **Eye of Ugin tutor -> Emrakul "in most cases".** Default: Emrakul whenever one is in the library. The parent's
   provisional exception (surfaced to the USER, not confirmed): when the tutored Emrakul could NOT be cast this turn
   but Ulamog or Kozilek could (mana after the {7} activation), offer {Emrakul, that castable one}. With no Emrakul
   in the library: Ulamog, then Kozilek. Fail-to-find stays wherever the engine offers it now unless it is dominated.
3. Validate as a play change: unit (`./build.sh release -- --target mtg-test`, run it; add unit cases for both
   hooks), scenarios, smoke (`MTG_PGO=0`, `THREADS=5`); every smoke mover must be a Keep Mana row (Keep Mana is not in
   the suite, so smoke should be byte-identical except the 4 known Gods rows + Cyclone d5 s1001 gi65 already moving vs
   GT -- not yours). Do NOT accept GT. Measure the effect on the Keep Mana rows: paired win turns (every slower game
   explained) and units/wall per shape.

## Step 2 -- if still over 3x: remove wasted work in the bottom trials (SOUND first)
Round 1 found the trial machinery tight (name dedupe, preference order, strict stop at `pass_best - 1` via
`m_bottom_turn_cap`, shared TT) and no sound cut beyond it. Fresh angles to evaluate (measure before building):
- The strict stop is a loop check the trial's SEARCH never sees (AIEngine.cpp ~2447): a trial capped at turn S still
  searches/rolls out to max_turns 8, though no win after S can change the pick. Letting the trial's search know S
  (horizon clipped, or leaves past S priced as no-win) is a budget re-pricing that stays complete at unlimited budget
  -- but it changes which line the trial plays, so it is a play change: A/B it (bottom picks + avg win turn), and
  check every slower game recovers at `--depth 8 --budget-ms 0`.
- A sound winless certificate for this deck (`KeepManaProvider::Certificate()` is NotAssessed): a cheap upper bound
  on damage by turn S (no Eldrazi castable -> only Omnath / Kruphix bodies; mana bounded by lands + ramp + untappers
  + retention) that ends a hopeless trial early. Only if provably sound; prove it in the code comment.
- Why 2HG costs 45% more than standard (30 life -> later incumbents -> longer trials?) -- measure the split.
Anything LOSSY (cheaper trial settings `bottom_eval_*`, two-stage TOPK, a heuristic bottom) is a USER decision:
measure it, report it, leave it OFF.

## Context rule
At ~250K context: finish the step, commit WIP if consistent, write `logs/keepmana/perf2-handoff.md` (commits, what
remains in order, every USER quote above VERBATIM, running jobs + DONE markers, measurements) and stop with a short
report naming it. 400K is the never-exceed limit.

## Report (short)
Commits; Step 1 validation numbers and the per-shape cost before/after; the gate ratio (clean pooled measurement);
Step 2 findings; anything that needs a USER decision (stated, not adopted).
