# Keep Mana m2 #4 -- brief (parent, 2026-12-05 ~23:00 UTC)

Start by reading `logs/keepmana/m2-handoff-3.md` (this worktree, `.claude/worktrees/keepmana`): it holds the state,
the commits, the repro commands and every USER quote verbatim (all binding). Earlier handoffs/briefs in the same
directory are background only. Work in worktree `.claude/worktrees/keepmana-m2`, LOCAL branch `keepmana-m2`.
NEVER push (subagents never push). Read `CLAUDE.md` and `.claude/skills/coding-conventions.md` first; large source
files: grep + narrow line ranges ONLY (a previous agent burned 290K reading whole files).

## Parent decisions (binding on you)
1. **The candidate is B+U** (`MTG_KEEPMANA_M2_DEFER_OMNATH` + `MTG_KEEPMANA_M2_DEFER_UNTAP`). The USER said of A vs B:
   *"Either are fine, but I think we should include the untappers and eldrazi there whenever we do main 2."* The
   data picks B+U (lower units d3/d5, better total win turn, fewer slower games, fewer moved games). Drop A+U work:
   do NOT inspect A+U gi133 / d5 gi74.
2. **The bucket amendment is the USER's ruled policy, so it becomes the default.** The USER gave the rules; the
   thresholds as encoded (Myriad early-first below 5 lands or while untappers in play + hand < 2; Eye fills a land
   slot only as the 6th+ land) ARE the rulings' encoding and are settled. Its A/B is 2 faster / 0 slower. Make it
   the only path: delete the lever and the superseded bucket code ("delete, don't lever"); if the old code is shared
   with something else, default the lever ON instead and say why.
3. The kept-hand games (d3 gi11, gi148): the mulligan's bottom playouts play with the lever, so the kept hand can
   change. That is a mulligan interaction, not an in-game loss. To separate it, replay each with the BASE arm's kept
   hand forced (exact hand; see `scripts/ref_bench.py --force-mulligan` or the engine's forced-hand option) at
   `--depth 8 --budget-ms 0` under B+U. Report both readings.

## Task, in order
1. Root-cause d5 gi100 (B+U): T4 Myriad (tapped) + post-combat Awakening instead of Breeding Pool + main-1 Awakening.
   Check whether the Pool line's deferred tail is scored as it would play (bank / retained pool / Omnath power with
   Awakening deferred, land drop ordering). If it is a modelling or scoring defect, fix it; if the deferral removed a
   line that is needed (the untapper's main-1 mana use), say exactly what and propose the amended rule -- the USER
   decides rules, and an amendment goes to the parent.
2. d3 gi14 (B+U, no Omnath, so no deferral turn): from a state identical to base it cracks Myriad Landscape after
   combat on T6. Why does the plan differ at all when no deferral is active? (The untapper deferral may still be
   active -- check. If U defers untappers on turns with no Omnath, that is outside the USER's "whenever we do main 2"
   scope only if main 2 is not happening; verify what U does on such turns.)
3. The cross-job cache leak (handoff section "CROSS-JOB CACHE LEAK"): find the cache, fold the per-job arm / levers
   into its key or clear it on a job change. Caches must never change units (USER). Unit case for it.
4. Rerun the d8 b0 checks for every B+U slower game (one pooled batch). Every one must recover, or have a named
   cause the parent can take to the USER.
5. If (1)-(4) leave B+U passing: make B+U the default (USER adopted main 2: *"I think we should be doing the main 2
   thing I mentioned since Omnath likes to be able to attack with power."*), validate (Keep Mana unit cases, full
   `mtg-test` after building its target, `test/scenarios.sh`, smoke `MTG_PGO=0 bash test/regression.sh --smoke`;
   known pre-existing movers: gods d0/d3/d5 s1001, gods2hg d5 s1001, cyclone d5 s1001 -- list any other mover with
   its cause), and if the fixes moved play, a held-out confirmation A/B base vs new default on fresh seeds (150
   g/shape, d3 b10 / d5 b20 / 2HG d5 b20, ONE pooled batch) with every slower game at d8 b0. If B+U still fails,
   leave it default OFF and report why.
6. Update `docs/design/keepmana-m2-defer.md` / `keepmana-provider.md`. Commit. Short report.

## CPU: USER cap 6 threads for the whole session
You now have **cores 0-5**: `taskset -c 0-5`, `--threads 6`, `MTG_BUILD_JOBS=4`. NO `nice`. ONE big process at a
time (build, batch, smoke never overlap; a few single-game repros beside a build are fine within 6 cores total).
Pool runs into ONE `mtg --batch`; `setsid nohup ... &` + a DONE marker; wait with a `run_in_background` waiter on the
marker ONLY. Never `pkill -f`; no `timeout`; no `cd` in compound commands; no `rm -rf`. Scratch
`/workspaces/MagicDeckTester2/build/scratch/kmm2/`.

## Context rule
At ~250K context: finish the step, commit WIP if consistent, write `logs/keepmana/m2-handoff-4.md` in the keepmana
worktree (`.claude/worktrees/keepmana`; commits, what remains in order, every USER quote VERBATIM -- copy handoff 3's
list plus the parent decisions above, running jobs + DONE markers, measurements) and stop with a short report naming
it. 400K is the never-exceed limit.

## Report (short)
gi100 / gi14 causes and fixes; the cache leak and its fix; the d8 b0 table; whether B+U is now the default; the
bucket default; validation; the confirmation A/B if run.
