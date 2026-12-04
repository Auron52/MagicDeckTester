# Keep Mana -- perf round 2, agent #4 (brief)

Continue from `logs/keepmana/perf2-handoff-3.md` (read it first: commits, running jobs, measurements, every earlier USER
quote) and the original brief `logs/keepmana/perf2-brief.md` (setup, rules, the gate target). Worktree
`/workspaces/MagicDeckTester2/.claude/worktrees/keepmana/.claude/worktrees/keepmana-perf` (nested, by accident; leave
it), branch `keepmana-perf`, LOCAL; never push. Write-up: `docs/design/keepmana-perf.md`. Do not edit the ledger.

## New USER ruling (2026-12-04), verbatim
*"Sure, dropping for just Emrakul and then testing to make sure we don't lose any lines seems good."*
(About the Eye of Ugin cast exception: its two-option menu never applied to any of the 21 executed activations.)

## Tasks, in order
1. **Collect the two running A/Bs** (inherited; PIDs and markers in handoff-3): horizon v2 (`build/scratch/kmperf2/hz/
   HZ2_DONE`, cores 1-4) and the blind-search A/B (`build/scratch/kmperf2/blind/BLIND_DONE`, core 5). Wait with a
   `run_in_background` waiter on each marker. Verdicts into the write-up (v2: paired turns, every slower game; blind:
   does the land prune lose anything without clairvoyance).
2. **Delete the Eye cast exception** -- the code and `MTG_KEEPMANA_EYE_CAST_EXCEPTION`, not a default flip ("delete,
   don't lever"). Eye fetches Emrakul; with no Emrakul in the library Kozilek, then Ulamog (USER: Kozilek over Ulamog).
   Update the unit cases; run `mtg-test`.
3. **"Make sure we don't lose any lines"**: Emrakul-only vs the unpruned tutor (`MTG_UNPRUNE=tutor`, everything else
   as shipped), one pooled batch, held-out seeds, d5 b20 + 2HG d5 b20 (+ d3 b10). Every slower game: d8 b0 recovery,
   and if it does not recover, the shuffle-salt test (the method you already have). Also list the executed Eye
   activations where the unpruned search did NOT take Emrakul (`MTG_EYE_TUTOR_TRACE`), with the reason.
4. **Clean gate re-measure** (`gate2.json`, one pooled run, Hinata rows in the same run): the tree after step 2, plus
   a v2 arm if v2 passed the adoption bar. Report the worst Keep Mana shape vs Hinata's worst.
   NOTE: a sibling agent (branch `keepmana-prov`) is building discard buckets and an optional main-2 deferral of
   Eldrazi casts; the parent will re-gate after merging it, so your number is the "prunes only" reading.
5. Unit + scenarios on the final commit. Smoke only if the engine (not just KeepManaProvider) changed since
   d37765765 -- the horizon lever touches every deck with bottom trials, so a v2 adoption needs smoke.

## CPU: USER cap 6 threads for the whole session
The inherited runs hold cores 1-4 (HZ2) and 5 (blind). After HZ2_DONE you get **cores 1-3** (core 4 goes to the
sibling agent, which already has core 0); after BLIND_DONE also **core 5**. So at most 4 threads (`taskset -c 1-3,5`).
Pool A/B arms into ONE `mtg --batch`. `setsid nohup ... &` + a DONE marker; never `pkill -f`; no `timeout`; no
`cd` in compound commands; no `rm -rf`; build with `./build.sh` only.

## Context rule
At ~250K context: finish the step, commit WIP if consistent, write `logs/keepmana/perf2-handoff-4.md` (commits, what
remains in order, every USER quote VERBATIM, running jobs + DONE markers, measurements) and stop with a short report
naming it. 400K is the never-exceed limit. Read large files with grep + line ranges only.

## Report (short)
Commits; v2 and blind verdicts; the Emrakul-only lines check (slower games and their attribution); the gate ratio;
USER decisions (stated, not adopted).
