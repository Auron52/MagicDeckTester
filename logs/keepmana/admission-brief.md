# Keep Mana -- suite admission (Stage 5j) + full-size 5c2 (brief, parent 2026-12-06)

The cost gate now PASSES: 1.99x Hinata (ledger `docs/design/analysis-Keep Mana.md`, section "2026-12-06 03:30 UTC").
Per CLAUDE.md ("A DECK MUST BE IN THE REGRESSION SUITE BEFORE THE VALUE LEAF OR MULLIGAN PROFILE") admission is now a
required step. Work in THIS worktree (`/workspaces/MagicDeckTester2/.claude/worktrees/keepmana`, LOCAL branch
`keepmana-analysis`, HEAD b915fbfd4). NEVER push (subagents never push). Do NOT edit the ledger -- the parent folds
your report into it.

Read first: `CLAUDE.md`; `.claude/skills/regression-testing.md` (adding a deck, "Sizing a deck's overnight rows",
"Unbudgeted backstop rows", the accept flow, `test/check_gt_logs.py`); `.claude/skills/analyze-deck.md` (Stage 5j and
5c2 only -- grep for them, do not read the whole file); the ledger's sections "4-bis / 5j" and "5c2". Large files:
grep + narrow line ranges ONLY.

## Task, in order
1. Apply `logs/keepmana/rows.patch` (`git apply --check` passes at HEAD). Re-read its comments for anything now
   stale (e.g. "No keep table / value leaf yet" is still true; the 2026-12-03 date is the drafting date) and amend.
2. Unbudgeted backstop rows: screen and add Keep Mana's, exactly as the skill describes.
3. Record Keep Mana's cost in `test/suite_cost.json` the way the skill / `scripts/suite_gate.py` expects. The gate
   run to use is `build/scratch/kmint/gate/gate.out` (one pooled run at this tree's src, Keep Mana + Hinata, regression
   shapes); if the tool insists on its own measure, run it filtered to keepmana + hinata (one pooled run).
4. Run the tiers the skill prescribes for a new deck (smoke + regression as ONE pooled run where the harness supports
   it; the overnight ENTRY rows per the skill's new-deck instructions), accept GT for the Keep Mana rows ONLY. The 5
   known pre-existing movers (gods d0/d3/d5 s1001, gods2hg d5 s1001, cyclone d5 s1001) are NOT ours: do not accept
   them; make sure an accept does not sweep them in (if the accept flow is all-or-nothing, say so and stop before
   accepting -- ask the parent). Then `python3 test/check_gt_logs.py`. `scripts/suite_gate.py --require "decks/Keep
   Mana"` must pass.
5. Full-size 5c2 (the ledger's 5c2 section ran a REDUCED sample and owes the full size): run it per the skill at this
   tree, report the verdict and numbers. A default change from it is the USER's -- report, do not flip.
6. Commit each step (test/ files, GT, gt_logs, suite_cost.json). Write `logs/keepmana/admission-report.md` (git add
   -f) with what you ran, the numbers, and anything for the USER. Short final report.

## CPU: USER cap 6 threads
Cores 0-5 only: `taskset -c 0-5`, `THREADS=6` / `--threads 6`, `MTG_BUILD_JOBS=4`, `MTG_PGO=0` (no PGO build). NO
`nice`. ONE big process at a time. The Release binary at this HEAD is already built (`build/Release/mtg`, same src
tree 272f35dd3). Detached runs: `setsid nohup ... &` + a DONE marker; wait with a `run_in_background` waiter on the
marker ONLY. Never `pkill -f`; no `timeout`; no `cd` in compound commands; no `rm -rf`. Scratch
`/workspaces/MagicDeckTester2/build/scratch/kmadmit/`.

## Context rule
At ~250K context: finish the step, commit, write `logs/keepmana/admission-handoff.md` (what is done with hashes, what
remains in order, running jobs + markers, measurements) and stop with a short report naming it. 400K never-exceed.

## USER rulings that bind here (verbatim)
- *"We should not be changing the mulligans in order to get it below the gate."*
- *"We should do the search work first anyway. Let's try to get it under 3x as that shouldn't require much."*
- The USER's 6-thread cap: *"we should keep the CPU usage low for now (say no more than 6 threads) to allow for work in
  the other container."*
