# Bottom-trial horizon v2 (`MTG_BOTTOM_TRIAL_HORIZON`) -- cross-deck evidence for a USER decision (brief)

USER (2026-12-04), verbatim, still binding: *"We should optimize for performance to get down the cost of Keep Mana
rather than just accepting it."* Keep Mana is at ~2.6-3.0x Hinata on the suite cost gate with the USER's prunes, and
**1.87x with v2 ON**. v2 is engine-generic (every deck whose mulligans play bottom trials), so whether it ships ON is the
USER's decision. Your job is the EVIDENCE for that decision. Do NOT flip the default; do NOT accept GT.

## What v2 is
Read `docs/design/keepmana-perf.md` section "Step 2" (the v1 failure, its root cause, the v2 design, the Keep Mana A/B:
0 slower / 8 faster over 360 games, units -23..-36%). Code: `src/ai/AIEngine.cpp` ~2250 (trial horizon),
`m_real_horizon_cap` (the real game plays the chosen trial's horizon through round S), `GameEngine::RunGame` /
`PlayOutFrom`. HeuristicArm `BOTTOM_TRIAL_HORIZON` (per-job JSON-boolean `"flags"` in one pooled `mtg --batch`), env
`MTG_BOTTOM_TRIAL_HORIZON`.

## Setup
- Worktree `/workspaces/MagicDeckTester2/.claude/worktrees/keepmana/.claude/worktrees/keepmana-perf` (nested by
  accident; leave it), branch `keepmana-perf` (LOCAL; NEVER push). Binary: its existing Release build
  `/workspaces/MagicDeckTester2/build/wt/keepmana-perf/Release/mtg` (tip ddbbc00ee; rebuild with `./build.sh` only if
  the tree's src differs). Scratch: `/workspaces/MagicDeckTester2/build/wt/keepmana-perf/scratch/hzx/`.
- Write-up: a NEW file `docs/design/bottom-trial-horizon-crossdeck.md` in that worktree, committed on keepmana-perf
  (docs only; do not change src without telling the parent -- the parent rebases another branch onto this one).
- Read first: `CLAUDE.md` (the adoption bar: every slower game recovers at `--depth 8 --budget-ms 0`, every DECK's
  aggregate net <= 0 vs the committed tree on a large held-out sample, *"+1 is not neutral. 0 is neutral."*; COMPLETENESS
  AT LARGE BUDGET; NO UNBUDGETED-ONLY CHANGES), `.claude/skills/regression-testing.md` (tiers, smoke, GT, the held-out
  seed rules), `.claude/skills/mulligan-profile.md` (when bottom trials run: keep tables vs no table).
  Read large files with grep + line ranges only.

## Tasks, in order
1. **Which decks does v2 touch?** From the code and each suite deck's artifacts, list the decks (and formats) whose
   PLAY runs bottom trials at all (e.g. no keep table / table without bottoms), and the decks where v2 is provably inert.
   Cheap check: a few games per deck with the lever on/off, same digest => inert for that sample (say how sure).
2. **Smoke with v2 ON** (`MTG_PGO=0`, env `MTG_BOTTOM_TRIAL_HORIZON=1`) against the smoke GT: list every mover. Known
   pre-existing movers vs GT that are NOT v2's: the 4 Gods rows and Cyclone d5 s1001 gi65 (and Keep Mana is not in the
   suite). If the tier harness cannot take the env cleanly, say so and use the pooled batch below instead.
3. **Held-out A/B, ONE pooled batch**, per-job flags, off vs on, on every deck v2 touches, at the deck's suite shapes
   (standard d3 b10 + its play depth; 2HG where the suite has 2HG rows). Held-out seeds (not any tier's seeds; check
   `test/regression_cases.sh`). Size so each touched deck has >= ~120 paired games (more for decks with many mulligans).
   Report per deck: paired avg win turn, slower/faster counts, units and thread-wall ms/game ratios.
4. **Every slower game**: d8 b0 recovery (both arms); if it does not recover, the shuffle-salt test (method in
   keepmana-perf.md "Shuffle luck"), and name the mechanism (train/serve mismatch? trial capped wrong?).
5. Report: the per-deck table, every slower game's verdict, cost per deck, and the USER decision stated plainly
   (adopt v2 default ON for all decks / Keep Mana only is NOT an option the engine has -- say if a per-deck scope would
   be needed and what it would cost to build).

## CPU: USER cap 6 threads for the whole session (shared with a sibling agent and the parent)
You have **cores 3 and 5** now (`taskset -c 3,5`, `--threads 2`). The parent will message you when more cores free up;
do not take more without that message. Pool everything into ONE `mtg --batch` per stage; `setsid nohup ... &` + a
DONE marker; wait with a `run_in_background` waiter on the marker (never polling turns). Never `pkill -f`; no
`timeout`; no `cd` in compound commands; no `rm -rf`; build with `./build.sh` only. Check `free -g` before a big run.

## Context rule
At ~250K context: finish the step, commit WIP if consistent, write `logs/keepmana/hzx-handoff.md` (commits, what
remains in order, every USER quote above VERBATIM, running jobs + DONE markers, measurements) and stop with a short
report naming it. 400K is the never-exceed limit.

## Report (short)
Touched decks; smoke movers; the per-deck A/B table; slower-game attribution; the USER decision (stated, not adopted).
