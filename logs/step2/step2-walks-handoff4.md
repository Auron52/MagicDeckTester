# Step 2.0 (MTG_LINEPAYS_WALKS) -- handoff 4 (2026-12-28)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/step2-walks`, branch `wip/step2-walks-20261227` (push only this
branch, `--force-with-lease`; never the shared branch). Report: `logs/step2/step2-walks-report.md`, section "Handoff 4".
Scratch: `S=/workspaces/MagicDeckTester/build/scratch/step2-walks`.

## Done (commits on the wip branch)

* c839e7e9e  observed-arrivals refusal built (MTG_LINEPAYS_CHEAP_NO); trial requires every declared cast made
  (casts-made check); trial memo keys the prepay credits (beasts:3219); oracle: a reduced plan on the menu is no gap
  (test_mana_oracle.cpp:912; :915 unchanged and passing).
* 5cea592a0  trial's RevealLogPause BEFORE its drop sinks (viewer / claude-play / unit-after-hook-test bug: the pause
  nulled the trial's own cast sink when g_play_hooks_installed is set; garth_lotus_crack + panglacial_ramp:653).
* b3dbd88b6  observed-arrivals refusal DELETED (1,775 violations over the 51 census decks; 116 s cost vs 20 s saved);
  measurement recorded at LinePaysWalkEligible. Compiles (mtg.v17).
* 5b43d063d, 0d0dc1ee4  report sections (unit triage, refusal, A/B, non-reproduction).

Validated on v16 (= 5cea592a0): flag-off identity vs batch 9 on ident.json 25/25 IDENTICAL; 18 slower games at d8 b0
identical across off / CONFIRM / FULL; unit mode 0 5453/5453; FULL leaves only the 7 expected failures
(AA:3678, merfolk:1501, edf_pay_rescue:290, jumbo_cactuar:1038/1045, seq_free_attach:144/208); CONFIRM only AA:3678 +
merfolk:1501 (expected).

## A/B (v16, ab15.json, seed 8940001, 3 concurrent 10-thread arms) -- both modes fail the bar

CONFIRM +0.3% CPU (Sea +30.1% over the line), net +44 turns (Maze +34, AA +10). FULL +12.5% CPU (Jumbo +76.8, Sea
+65.1, Beasts +43.1, AA +34.5, EDF +31.4), net +53 (Maze +47, AA +7). `$S/ab15/{m4,m1}.cmp.txt`.

**Non-reproduction (OPEN, the main live finding):** the A/B's CONFIRM Maze slowdowns vanish in every smaller config:
Maze job alone at 2 threads (`$S/mz/m400.m4.err`) = off on all 400; the 36 differing games = off alone, also with
`MTG_PLAN_CACHE_KB=1024` (`$S/mz/pcb.m4.err`) and with `MALLOC_PERTURB_=165` (gi 0-199, `$S/mz/pt.m4.err`); gi 304
= off standalone, after 5 Maze games, and after one game of every other deck on one thread (`$S/mz/all.m4.err`).
AA re-run alone (`$S/mz/aa.m4.err`): 12 slower vs off (A/B had 10) and 4 games differ from the A/B's CONFIRM arm, so
AA's slowdown is real but the trial arm is also config-dependent there. Off is stable everywhere.
Ruled out: the plan-cache pool, a use-after-free (perturb), on-disk keep cache (no messages), shared atomics feeding
decisions (none read), salted memo key equality (exact for salted), RSS cap / mem budget (same pools in both).

## Running / queued jobs

* `chain2` (PID of flock 2305736, script `$S/ab15/chain2.sh`, waiting on the bigrun lock held by another agent's
  payer-rank census): (1) REPRO: `r_off`, `r_m4a`, `r_m4b` = the A/B shape again (`$S/ab15/r_*.{out,err}`), status line
  "repro done" in `$S/ab15/status`; (2) census c15-m0-heavy, m4 light/heavy, m1 light/heavy at 16/24 threads, RSS cap
  22 (flags in the worktree's `logs/mana_oracle/c15-*/flags.jsonl`; m0-light already done; m0-heavy at 32 threads hit
  32 G RSS with 2 G free and was killed by me); `$S/ab15/DONE`; (3) `$S/d8ab15/run.sh`: the 88 A/B slower games at d8
  b0, three arms concurrently (`$S/d8ab15/m{0,4,1}.{out,err}`, DONE `$S/d8ab15/DONE`).

## Next, in order

1. When "repro done": compare `r_m4a` vs `r_m4b` vs `r_off` vs the A/B (`python3 $S/cmp.py $S/ab15/r_off $S/ab15/r_m4a`,
   and per-game diffs of Maze/AA). If r_m4a != r_m4b, CONFIRM is nondeterministic under concurrency: find the state
   (candidates not yet checked: any per-thread cache not cleared at a job switch / game start that the trial reads; a
   wall-clock or load-dependent path reached only via the trial; thread-count-dependent pools). A reproducer is the
   first need: the Maze job at 10 threads alone, twice. The batch's SLOW-GAME lines print per-game `units=` (only for
   games over 30 s); a per-game units dump for the Maze job in both runs would show where the arms part.
2. Census: `python3 $S/census_cmp.py <c15-m0 flags.jsonl> <c15-m4|m1 flags.jsonl>` (light and heavy separately).
3. d8 b0: per arm, do the A/B slower games recover (arm d8 result <= off d8 result)?
4. Step 2.1 (MTG_EF_ADMIT_ANY with the trial): NOT affordable while FULL is +12.5% with five decks over the line.
5. Update the report, commit, push the wip branch.

## USER rulings (verbatim, from the brief)

"The mana system NEVER adds branches." "best way to pay turn with plan X is not something that should add branches."
"the search informs the mana system." NC: "We need to make the tricky payment decision before we reveal the new cards."
"Importantly we cannot look at our actual future first." "Even if we are looking at possible futures ahead to do so."
"Most cases we want to be solved without any extra search."
Parent decision: keep MTG_LINEPAYS_ACT_DROP_OK default ON under the trial; record "enumerator emits the realised plan
(spells without the unpayable activation) so the gate can refuse the phantom" as a later item (recorded in the report).
Adoption bar: many decks gain at play settings, every slower game recovers at d8 b0 (clear clairvoyance excepted:
MTG_NC_SEARCH=1), CPU kill line +25% per deck; minimise CPU, never justify it by headroom. Default stays OFF.
Box: one big run at a time under `flock /workspaces/MagicDeckTester/build/scratch/line-payer/bigrun.lock`; small jobs via
`bash scripts/box_lane.sh --slots 2 --`; `free -g` first; ./build.sh only, MTG_PGO=0; no timeout, no pkill -f.
