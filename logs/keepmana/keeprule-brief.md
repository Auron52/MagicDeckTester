# Keep Mana -- amended static keep rule (curve check counts real early plays): build + measure (brief)

The static keep rule is USER-OWNED policy. This is MEASUREMENT ONLY: build the amendment behind a lever, default OFF,
measure it, report. Never flip a default.

USER (2026-12-04), verbatim, still binding: *"We should optimize for performance to get down the cost of Keep Mana
rather than just accepting it."* CLAUDE.md: *"When the user's own order/rule measures worse, ROOT-CAUSE IT and propose
a fix."* -- the parent promised the USER this measurement.

## Background (ledger `docs/design/analysis-Keep Mana.md`, sections "Phase C" and "Keep-rule A/B for the cost gate")
- The profile's `curve_check: two_drop` (`src/ai/AIEngine.cpp` ~1474) keeps a 7 (or 6, mulligan_count < 2) only
  with >= 2 lands and >= 1 nonland of PRINTED mana value <= 2. Search for Tomorrow (MV 3, suspend 1 -- {G}) is a T1
  play it does not count; phase C found two games where the rule mulliganed 7s the search turns into T6 wins into
  5-card hands ("printed-MV counting misses Search for Tomorrow's suspend and 2-land ramp starts").
- The rule mulligans ~67% of Keep Mana's hands, and each mulligan's bottom is chosen by full bottom TRIAL games, which
  are ~90% of the deck's units. Fewer false mulligans => fewer trials => lower cost AND (hopefully) better play.
- `curve_check none` was measured: 7.1x fewer units but +0.180 turns worse (se 0.079), so the rule does real work.

## Task
1. From the card data (`src/cards/data/cards.json`) and the deck (`decks/Keep Mana/Keep Mana.cod`), define the
   amendment GENERICALLY (CLAUDE.md: generic cards, not deck-hardcoded): a nonland counts as an early play when its
   cheapest way to be played/started early costs <= 2 (e.g. a suspend cost), and decide from the phase C games and
   the deck what "2-land ramp starts" needs (e.g. a land that taps for 2 such as Simic Growth Chamber, or a ramp spell
   castable off 2 lands). Keep it minimal and say exactly what it counts. Read `.claude/skills/mtg-rules.md` for
   suspend.
2. Implement it as a lever: a new `CurveCheck` value or an `EnvOn` / HeuristicArm flag (`.claude/skills/coding-
   conventions.md`; per-job JSON-boolean `"flags"` lets one pooled batch carry both arms). Default OFF. List every
   suite deck whose play it COULD change (decks whose keep decision uses the static curve check -- no keep table --
   and hold a card the amendment newly counts).
3. Unit cases; build `mtg-test` and run it; `test/scenarios.sh`.
4. ONE pooled batch, held-out seeds (not 2002/3003/95001/96001/91001/5005/6006/7007/8008/20020-22022), arms
   off vs on: Keep Mana standard d3 b10 + d5 b20 and 2HG d5 b20, >= 150 games per shape per arm (more if affordable).
   Report: mulligan rate, paired avg win turn (unwon = 9), slower/faster, units/game per shape (wall is noisy on this
   host; units are the metric), and the effect on the gate's worst shape (2HG d5 b20). Every slower game: d8 b0
   recovery, then shuffle salts if it does not recover (method: `docs/design/keepmana-perf.md` "Shuffle luck").
   Also the other decks the lever could touch, if any (small A/B).

## Setup
- Create a worktree `.claude/worktrees/keepmana-keep` (under the repo, NEVER /tmp) on a NEW local branch
  `keepmana-keep` from `keepmana-prov` (b6652e5c1, the combined tree: USER prunes + discard buckets). Commit there;
  NEVER push. Build with `MTG_BUILD_JOBS=N ./build.sh` (build dir goes on the volume automatically).
  Scratch: `/workspaces/MagicDeckTester2/build/scratch/kmkeep/`. Write-up: `docs/design/keepmana-keeprule.md`.
- Do NOT edit the ledger. Read large files with grep + line ranges only.
- A sibling agent works on `keepmana-perf` (bottom-trial horizon code in AIEngine.cpp ~2250-2990); do not touch that
  code.

## CPU: USER cap 6 threads for the whole session
You have **cores 0, 1, 2 and 4** (`taskset -c 0,1,2,4`, `--threads 4`, `MTG_BUILD_JOBS=4`); the sibling has 3 and 5.
Pool arms into ONE `mtg --batch`; `setsid nohup ... &` + a DONE marker; wait with a `run_in_background` waiter on the
marker ONLY (no heartbeat watches -- each event resumes you and costs context). Never `pkill -f`; no `timeout`; no
`cd` in compound commands; no `rm -rf`. Check `free -g` before a big run.

## Context rule
At ~250K context: finish the step, commit WIP if consistent, write `logs/keepmana/keeprule-handoff.md` in the
keepmana worktree (commits, what remains in order, every USER quote above VERBATIM, running jobs + DONE markers,
measurements) and stop with a short report naming it. 400K is the never-exceed limit.

## Report (short)
The amendment as built (what it counts); decks it can touch; the A/B table (mulligan rate, avg win turn, units per
shape, worst-shape effect); slower-game attribution; the USER decision stated plainly.
