# duel-cand11-fix handoff (agent #7 -> #8, parent session 9343bb0f; 2026-12-12 ~02:35 UTC; handing off at ~253K)

Read first: `logs/duel/duel-cand11-fix-handoff-7.md` (agent #6, on origin/wip/duel-cand11-fix-land-unverified), then CLAUDE.md.
Worktree `.claude/worktrees/duel-cand11-fix7`, branch **wip/duel-cand11-fix7** from 9d6a640e9 (the landing commit).
Only this handoff + a patch file are committed. Scratch: `build/scratch/duel/c11fix7/`.

## State of the worktree (READ BEFORE EDITING)
* Uncommitted `src/duel/DuelChannel.cpp` holds SCRATCH DIAGNOSTIC TOGGLES. They must NEVER be committed:
  `MTG_DIAG_NO_LA_SWEEP=1` (skip the lookahead's pre-attack PerformWaveOpalSweep call in LookaheadOpponentCombat) and
  `MTG_DIAG_LA_NEEDWAVE=1` (call it only while we control a Parallax Wave with a counter). Copy:
  `build/scratch/duel/c11fix7/diag_toggles.patch`. Remove them (`git checkout -- src/duel/DuelChannel.cpp`) once the D1
  runs below have finished (the build dir clone does not need the source afterwards).
* Not applied any more, but saved: `logs/duel/duel-cand11-fix7-wip.patch` (also c11fix7/wip_all.patch) = the HEX change
  (below) + an M2 diag toggle in SpellEffects.h (`MTG_DIAG_NO_M2`, scratch, never commit). Apply only the HEX hunks
  (GameState.h comment + DuelChannel.cpp PrepareDuelState `s.duel_hex_search = true;`).
* Worktree `build` is a symlink -> `/workspaces/MagicDeckTester/build/wt/duel-cand11-fx7`, a CLONE of the landing build
  dir (9d6a640e9 objects). Same-length path trick: `.claude/worktrees/duel-cand11-fx7` is a symlink to this worktree and
  every build file says `duel-cand11-fx7` (clone script c11fix7/clone_build.py; .ninja_log hashes recomputed by
  c11fix7/rehash.py; all tracked sources back-dated to 2026-12-10 so only edited files rebuild). Result: a
  DuelChannel.cpp-only change rebuilt in 8 ninja steps. Build with
  `bash scripts/box_lane.sh --slots 1 --cap-gb 4 -- ninja -C build/wt/duel-cand11-fx7 -f build-Release.ninja -j1 mtg`
  (NOT build.sh: its configure would see a source-dir mismatch). An edited HEADER (SpellEffects.h/GameState.h) rebuilds
  almost everything (~3 h in 2 lane slots). Any edited file must get a fresh mtime (Edit does that). For the final
  pushed fix, a normal `./build.sh` in a clean worktree is the trustworthy build (the gate binary).

## Item 1: mechanism (NOT YET NAMED; evidence so far)
* The T2 traces in c11fix6/t2 are USELESS for the duel root: MTG_TRACE_SOLVE_TURN=2 printed only goldfish/dev rollouts
  ("rollout depth=1"). EE's own turns decide through the FULL-LINE path (TurnSolver::FullSearchLine, AIEngine's [fd]
  path, RootTrace.h FdSolve); the duel json shows only BUDGETED [fd]/[search] roots, and EE's early turns record none
  (gi12: AS has one [search] root at T4, LAND none). MTG_FD_TRACE=1 output ([fd] T2 LINE ... searched_depth=1) has no job
  id and is interleaved with forecast games. To see T2 roots: make DuelRunner.cpp DrainSearch print unbudgeted FdSolve
  records for the side's own thread too (log only), or MTG_FD_TRACE on a single-game --threads 1 run.
* boars__e012_g19 (gi12, EE seed 8200013, hand Forest, Sterling Grove, Wild Growth x2, Idyllic Tutor, Sunpetal Grove):
  rounds 1 identical. EE T2 (4 mana): AS = Sunpetal + Wild Growth + **Sterling Grove** (1 floating); LAND = Wild Growth +
  **Idyllic Tutor -> Opalescence**. AS: T3 Parallax Wave, T4 Sprawl + Tutor->Opalescence + Wave activation, T5 **Enchanted
  Evening instead of Opalescence**, dies R6 (-21). LAND: T3 Grove, T4 Wave, T5 Opalescence, loop sweeps, wins.
* Code facts checked: with HEX off, the only search-side differences landing vs binland are (a) the LookaheadOpponentCombat
  pre-attack PerformWaveOpalSweep and (b) M2 release in PerformWaveOpalSweep; both act only with Opalescence on EE's
  projected board. NOTE PerformWaveOpalSweep runs RefreshTypeStatics + TypeStaticsSbaCheckpoint at its TOP whenever
  Opalescence is out, even when no loop is possible (no Wave) -- so (a) adds a type-statics refresh + 0/0 SBA + orphaned-
  Aura sweep before every projected attack of an Opalescence line. Suspect to check first if D1 names (a).
* Earlier finding (40294e6dc comment): the loop re-makes the Wave and its Grove as NEW objects; on our own main phase they
  are summoning sick and lose attacks (rollout tail T9 vs T7). Check whether the pre-attack sweep's re-entered Wave/Grove
  are treated as sick on EE's next turn in the lookahead (they should not be: they entered on the opponent's turn).

## RUNNING (own experiment; launched with setsid, ppid 1)
* `build/scratch/duel/c11fix7/d1/chain.sh`, PID 3684551 (ppid 1). Build DONE (binD1 = landing + toggles, sha in
  c11fix7/binD1/SHA.txt). Now QUEUED in the lane (box_lane PID 3700809, 2 slots): the 17 ->opp keys on binD1 default
  (`d1/df`, == landing behaviour) and `MTG_DIAG_NO_LA_SWEEP=1` (`d1/nola`), --threads 1 each. Outputs d1/df.out,
  d1/nola.out (+ .err), logs d1/df/, d1/nola/. Markers d1/runs.DONE, d1/ALL.DONE. ~1-1.5 h after lane admission.
  Read: `python3 build/scratch/duel/c11fix6/fdiff.py <key> --a .../c11fix7/d1/df --pa Ddf --b .../c11fix7/d1/nola --pb Dnola`
  (keys = names after the prefix, e.g. boars__e012_g19). Compare each arm's winner with AS (c11fix6/rep/as2, all 17 lost)
  and LAND (c11fix6/rep/land3, all 17 won). If nola recovers the LAND decisions (gi12 T2 Tutor->Opalescence) -> (a) named;
  then the NEEDWAVE toggle splits "refresh/SBA with Opalescence only" vs the real sweep. If not -> M2 (needs a header
  build) or the landing base itself differs.
* Landing gate chain (PARENT's): c11fix6/land/chain.sh PID 3609733: build rc=0 01:23, units rc=0 02:28, identity next.
* The earlier binG diagnostic (c11fix7/dg1) was cancelled before it ran (superseded by D1).

## Remaining, in order
1. Read D1; name the mechanism with the gi12 T2 decision + flips. Remove the diag toggles.
2. Fix it (no default-off flag; "Delete, don't lever"). If a DuelChannel-only fix, the clone build dir builds it fast.
3. Replay the 17 ->opp keys + a sample of ->EE keys (c11fix5/pair5.py flip list) in the lane (<=2 slots).
4. Full 21-deck A/B vs the landed binary (c11fix6/land/bin/mtg) in ONE pooled --batch under
   `flock /workspaces/MagicDeckTester/build/scratch/control-mode/BOX.lock` (queue behind the nck A/B and others). One batch
   needs both arms in one binary: a temporary per-job heurarm slot (src/ai/HeuristicArm.h, manifest "flags") for the
   fix, deleted after the A/B; or two arms run side by side under the one lock. Manifest base: c11fix5/ab/manifest.json
   (1257 duels, 21 decks); report with a pair5.py variant (ALL first, non-burn, burn, per deck, se, flips).
5. MTG_DUEL_HEX_SEARCH disposition (decided by agent #7, apply it): it GATES A MODELLING CAPABILITY, not a heuristic
   narrowing -- it removes no option, only makes a tapped-out noncreature spell's predicted outcome the real one vs a
   PUBLIC Hexcatcher (no hand reading), so a keep-{1}-up line becomes findable. Per "Delete, don't lever" -> make it
   UNCONDITIONAL (patch hunks above; s.duel_hex_search = true in PrepareDuelState; GameState.h comment). Measured
   -0.020 se 0.029 on 150 Merfolk duels (noise). Include it in the A/B arm or measure on the Merfolk decks.
6. Push wip/duel-cand11-fix7 rebased on the landed tip (no merges); gates: units + identity 23/23 vs
   build/scratch/duel/nc/landid. Never push feature/control-mode or phase-1-2-deck-analyzer.

## Measurements so far
* AS vs binland (agent #6): ALL 41.2 -> 42.2% (+1.0 pp, se 0.7; 40 ->EE / 27 ->opp); net negative boars -5.0,
  antilife/creature_giving/elementals/merfolkturns/pd -1.7. The 17 ->opp replays: AS lost 17/17, LAND won 17/17
  (c11fix6/rep/as2 vs land3; digests == the A/B).
* gi12 T2 decision as above. Nothing measured by agent #7 yet.

## USER rulings (VERBATIM, from the brief)
* "Always sweep makes sense for any opponent creatures."
* "Yes, we shouldn't read the opponent's hand. We should, however, know how many cards they have and do some rollouts under uncertainty."
* "Duel keep policy: We can leave this for now. I just want to make sure the play is sensible. The keep will be based on the play once we've generated a profile."
* "I think it should be at least even and probably better than even as it is considered strong. ... The deck should usually have an edge in those matchups because landing Parallax Wave on T3 isn't too unusual and by T4 would be pretty common. Almost no creature deck can win through an early parallax wave that is followed up properly. (either by Opalescence or by Enchanted Evening shenanigans."
* No greedy pick inside the search window; pass is always offered (except the USER's always-sweep prune vs creatures); completeness at large budget.
* (handoff-7) "removing the macro is not an option; it was a diagnostic". "Delete, don't lever." "If I gave you an order
  you should try to figure out why it doesn't work and maybe suggest alternatives." (Always-sweep is the USER's ruling:
  do not propose turning it off.)
