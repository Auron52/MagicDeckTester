# Keep Mana m2 #3: continue the main-2 deferral, and amend the discard buckets (brief)

Read first:
- `logs/keepmana/m2-handoff-2.md`: your predecessor's state, its remaining steps in order, and every earlier USER quote. It is binding.
- `logs/keepmana/m2-brief.md` with its addendum.
- `CLAUDE.md` and `.claude/skills/coding-conventions.md`.

Worktree `.claude/worktrees/keepmana-m2`, branch `keepmana-m2` (HEAD 7a827ac9e). LOCAL ONLY; subagents never push.

## A. Main 2 (continue from the handoff)
- The chain is running detached: `build/scratch/kmm2/chain2.sh`, PID 1362553. It goes pilot -> five-arm A/B -> base check, with markers `pilot/PILOT_DONE`, `ab/AB_DONE`, `pre/PRE_DONE`, `CHAIN2_DONE`.
- Wait on the markers with a `run_in_background` waiter only.
- On PILOT_DONE, check the deferral's extra cost against base. If A is well above base, apply one of the two remedies in the handoff BEFORE the A/B spends its ~4 h. It is your own run, so you may kill it and relaunch.
- New USER ruling: *"2. Either are fine, but I think we should include the untappers and eldrazi there whenever we do main 2."* So the candidates are A+U and B+U, with base, A and B as controls.
- Report a recommendation by units first, then by avg win turn. The parent tells the USER.
- Then the rest of the handoff's steps: pairing, d8 b0 replays of every slower game, full mtg-test, scenarios, smoke, docs.

## B. Discard bucket amendment (USER rulings 2026-12-05, verbatim, binding)
- *"I would keep a singletone Eye over quite a few things. It can even help with mana, so it should fill that bucket when we are doing okay on mana, but it probably should not be prioritized over a singleton Emrakul. We only need 2 untappers generally."*
- *"Also, I wouldn't deprioritize Myriad landscape unless we have a fair amount of mana out. When it is earlier the card is pretty strong."*

Encode it as in the ledger's sections "USER amendment to the discard buckets" (`docs/design/analysis-Keep Mana.md`, keepmana worktree). Thresholds are the parent's defaults, put to the USER:
- **Threat:** Emrakul > Eye > Kozilek > Ulamog.
- **Eye in the lands bucket:** a singleton live Eye fills one land-quota slot when we control at least 4 {G}-producing lands. It then ranks first among lands, after the Kruphix blue-source rule.
- **Untappers:** quota 2, net of the untappers in play. Keep one Awakening and one Wilderness Reclamation first.
- **Myriad Landscape:** first among lands (after the blue rule and an admitted Eye) while we control fewer than 5 lands; last from 5 lands on.
- **Shed order:** dead > unclassified > extra Emrakul > lands beyond the quota > ramp beyond the quota > untappers beyond 2 > extra keepers > an unkept Ulamog > an unkept Kozilek > an unkept singleton Eye > the quota cards (ramp > lands past the first > keeper > threat > first land > untappers).

How to do it:
- Write it in the bucket section of `KeepManaProvider` (`src/ai/DecisionProviders.cpp`). Use generic predicates where the existing code does (params, not names) and keep the existing style. Add unit cases for each rule.
- Do the code and unit cases WHILE the chain runs.
- The running chain uses a copied binary (`bin/mtg-new2`), so rebuilding the worktree is safe. Build with `nice -n 19 taskset -c 0,4,5`, `MTG_BUILD_JOBS=2`.
- Commit the bucket change as its OWN commit.
- Measure it after CHAIN2_DONE: one pooled batch, buckets old vs new (a heurarm lever or a per-job flag), held-out seeds, the three gate shapes. Report every game that moved, and every slower game at d8 b0.
- Bucket policy is USER-owned. Report it; do not tune the thresholds yourself.

## CPU: USER cap of 6 threads for the session
- You have cores 0,4,5 (`taskset -c 0,4,5`, `--threads 3`). Never `pkill -f`. No `timeout`. No `cd` in compound commands. No `rm -rf`.
- Long runs: `setsid nohup` plus a DONE marker.

## Context rule
- At ~250K: finish the step, commit WIP, and write `logs/keepmana/m2-handoff-3.md` in the keepmana worktree. Include every USER quote VERBATIM, running PIDs, markers and measurements. Do NOT git add it.
- Then stop with a short report naming the file. 400K is the never-exceed limit.

## Report (short)
- The pilot cost verdict.
- The A/B table and the A+U vs B+U recommendation.
- The bucket change, its tests and its A/B.
- Validation results.
