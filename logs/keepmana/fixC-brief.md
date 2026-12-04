# Keep Mana — phase C brief: pre-combat bank fix + AI-misplay root cause

Worktree `/workspaces/MagicDeckTester2/.claude/worktrees/keepmana`, branch `keepmana-analysis` (LOCAL).
Commit locally; NEVER push (the parent pushes through the push queue). Use absolute paths; never `cd`
inside a compound command. Read `CLAUDE.md`, `.claude/skills/mtg-rules.md` (before touching rules code),
`.claude/skills/coding-conventions.md` (before adding any `MTG_*` flag), and the ledger
`docs/design/analysis-Keep Mana.md` sections "Standing decisions", "Phase A", "Phase B", "Claude-play sweep",
"Cost work".

## CPU: at most 4 threads (USER cap is 6 for the whole session; the parent uses the other 2)
`MTG_BUILD_JOBS=4 ./build.sh`, `THREADS=4` for the harness, `--threads 4`, and pin with `taskset -c 0-3`.
Never wrap commands in `timeout`. Wait on long runs with a `run_in_background` waiter on the real PID or a
DONE marker (`setsid nohup ... & echo $!` gives setsid's PID, not the child's).

## Context rule
When your context passes ~250K tokens, finish the current step, commit WIP if consistent, write
`logs/keepmana/fixC-handoff.md` (commits, remaining steps in order, USER rulings verbatim, running jobs,
measurements) and stop with a short report naming it. 400K is the never-exceed limit.

## USER rulings (verbatim)
- Bank fold: "We don't need to search this. I don't think the viewer should be obnoxious about it either.
  Asking me about individual lands certainly would be. It should just bank it when it would be wasted
  otherwise. i.e. Just before any untaps."
- Pre-combat Omnath bank: "The Omnath thing makes sense as well. We have almost no blue in the deck (only
  Kruphix which only need one blue so there is no real drawback to banking like this. The only exception is if
  we want to use the Simic Growth Chamber blue man, but that should just be used up in main 1 to be safe."
- "once the deck can produce 20 mana with Eye of Ugin out we have an Emrakul loop." / "It doesn't need to be
  20 mana's worth of lands. It can be Awakening and 10 mana or Awakening + Wilderness Reclamation and 7 mana."
- Mulligan/keep policy and main-1-vs-main-2 are USER-owned: do NOT change the profile's keep rule, and do not
  adopt `uses_second_main` for the deck. Measure only.
- Engine is heuristic-free inside the search window (CLAUDE.md NO GREEDY rule); no lossy narrowing.

## Task 1 — pre-combat bank vs a human / claude-play main 2 (the sweep's one flag)
`PerformPreCombatGreenBank` (src/ai/ManaPayment.cpp, ~line 18900) is gated on `!state.uses_second_main`, but
human play (viewer) and `--claude-play` offer a post_main every turn. The bank taps Breeding Pool / Simic
Growth Chamber for {G}, so their {U} is gone in main 2 (reproduced in seed 77015: T5, Kruphix drops off the
main-2 menu). Forests lose nothing.
Fix: when a main 2 WILL be offered (human/claude-play, or `uses_second_main`), pre-combat-bank only sources
whose every mana face is {G} and that have no other {T} ability. Autonomous single-main play must stay
byte-identical (prove with smoke: no new movers versus the current tree; note the 4 Gods rows and Cyclone
d5 s1001 gi65 already move versus GT and are NOT yours). Add a unit test. Re-check 77015 with the saved
choices (`logs/keepmana/sweep_choices/77015.csv`) that Kruphix is castable in main 2 where the flag said it
was not (the CSV prefix may stop replaying after the fix changes the menu; that is expected; verify at the
flagged decision). Also check the viewer path (tools/play/server.js drives the same engine; no per-land prompt
may appear). Validate: unit (`./build.sh release -- --target mtg-test`, run it), scenarios, smoke
(`THREADS=4 MTG_PGO=0 test/regression.sh smoke`). Do NOT accept GT. Update the ledger's sweep section:
flags -> 0 unresolved, with the fix commit.

## Task 2 — root-cause the AI's slower games (seeds 77006, 77015; 77005 is budget-limited, skip)
AI benchmark: d5 b20, same seeds, `--max-turns 10`. Claude won 77006 on T8 (AI T9) and 77015 on T6 (AI T7).
Both mulliganed. Claude's full choice CSVs: `logs/keepmana/sweep_choices/<seed>.csv` (replay with
`build/Release/mtg "decks/Keep Mana/Keep Mana.cod" --profile "decks/Keep Mana/Keep Mana.profile.json"
--claude-play --seed S --max-turns 10 --reveal 6 --choices "<CSV>"`; the plan index is the plan's "index"
field). AI game logs at `build/scratch/keepmana/sweep/aimiss/`. Earlier finding: unchanged at b200 and with
`MTG_FORCE_USES_M2=1`, so likely mulligan/bottom differences. Find the first decision where the lines diverge,
and name the mechanism: different keep/bottom (user-owned static rule; say so), a search defect, a missing
option, a provider prune, or a card-modelling error. If it is a defect, fix it under the adoption bar in
CLAUDE.md (sound or play-change validated; every slower game recovers at `--depth 8 --budget-ms 0`). If the
divergence is a mulligan bottom choice, check whether the bottom-trial machinery chose by an objective that
looks wrong, and report; do not change the keep rule.

## Report (short)
Commits; Task 1 validation numbers; Task 2 verdict per seed with the mechanism and evidence; anything that
needs a USER decision (stated, not adopted).
