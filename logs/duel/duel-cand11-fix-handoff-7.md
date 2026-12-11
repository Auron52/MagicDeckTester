# duel-cand11-fix handoff (agent #6 -> #7, parent session 9343bb0f; 2026-12-11 ~23:50 UTC; handing off at ~250K)

Read first: `logs/duel/duel-cand11-fix-handoff.md` (agent #5's, still valid for background), then CLAUDE.md.
Worktree `.claude/worktrees/duel-cand11-fix`, now ON BRANCH **wip/duel-cand11-fix-land** (the old work branch
wip/duel-cand11-fix is untouched at d5f8a428b, = origin/wip/duel-cand11-fix-as). Scratch: build/scratch/duel/c11fix6/.

## Landing (item 3) -- commit made, gates RUNNING, NOT pushed as -land yet
* 9d6a640e9 on origin/feature/control-mode 54cb2c47a (ce958785b + a docs checkpoint): the NET diff 21fa320a8..d5f8a428b
  (agents #1-#5) applied as one commit (a 17-commit rebase conflicted at every intermediate lever; history stays on
  origin/wip/duel-cand11-fix-as). One conflict, GenericWindow vs upstream's two-stage window: the forced always-sweep
  now fixes Y's option and X's answer to it is X's own searched decision (real_answers + answer_search, or asked of a
  human X) instead of x = 0 unsearched. -fsyntax-only rc 0.
* Pushed as **wip/duel-cand11-fix-land-unverified** (this file's commit). Push `wip/duel-cand11-fix-land` only when gates pass.
* Gate chain: `build/scratch/duel/c11fix6/land/chain.sh`, PID 3609733 (setsid, ppid 1). Lane build (2 slots, full
  rebuild, was 311/507 at 23:45, slow beside the nck A/B) -> land/bin/{mtg,mtg-test,SHA.txt} -> units (land/units.log,
  units.DONE) -> identity 23 vs nc/landid (land/id/identity_result.txt must say "compared=23 identical=23 ").
  Markers: land/status.txt, land/ALL.DONE (success), land/STOPPED (failed gate, names which).
  DO NOT edit src in this worktree while the build runs (REBASE-BUILD rule).
* Then: `git push origin wip/duel-cand11-fix-land`; give the parent the tip; `gh run watch <id> --interval 60` in bg.
  Never push feature/control-mode or phase-1-2-deck-analyzer.

## Item 2: M1 / M2 verified (c11fix5/bin replays, build/scratch/duel/c11fix6/m1/)
* stompy gi72 (stompy__e072_g05): T4 now casts **Opalescence** (binland: Enchantress's Presence); own end-step sweep
  forced (R4); EE WINS R6 (binland lost R6). No counter-value term needed for this case.
* stompy gi2 (stompy__e002_g15): EE WINS R7 (binland lost R9); the Wave no longer fades with Wurm linked.

## Item 3 (memory): done -- no balloon
probe/new peak RSS 0.79 GB vs probe/land 0.72 GB on NF__merfolk__e153_g06 (both end round 5; new a_cpu 155 s vs 220 s).
The WM2 10+ GB balloon is gone with WM2 reverted.

## Item 1: root cause of the net-negative decks (IN PROGRESS)
Replays of all 17 ->opp flips (antilife 2, boars 4, creature_giving 1, elementals 4, merfolkturns 3, pd 3) on both
binaries: AS logs `c11fix6/rep/as2/` (17/17, digests == the A/B), LAND logs `c11fix6/rep/land3/` (16/17 at 23:45;
run3.sh PID 3625890; marker rep/DONE3). Tools: `python3 c11fix6/fdiff.py <key> --b c11fix6/rep/land3` (first divergence,
END_TURN view text ignored), `c11fix6/why3.py`.
FINDINGS:
1. **The always-sweep prune itself is NOT the cause.** In all 17 ->opp flips the real duel never reached a forced sweep
   (0 "always-sweep" lines) and mostly never cast Opalescence. Across the whole A/B: 33 of 40 ->EE flips had a forced
   sweep, 1 of 27 ->opp (mill__e113_g02). (Selection caveat: a game lost early never assembles the loop.)
2. **The divergence is EE's own SEARCH, early, before any loop exists**, so it comes from the search-side changes only:
   the lookahead pre-attack sweep (DuelChannel LookaheadOpponentCombat) and/or M2 (PerformWaveOpalSweep release) inside
   rollouts; HEX is default-off; nothing else differs (binland src == 21fa320a8 src, verified).
3. **Systematic pattern: AS de-prioritises Opalescence / holds mana.** First divergences:
   - Idyllic Tutor at T2 (LAND casts it -> Opalescence; AS holds it, 3 mana unused): antilife__e002_g07,
     boars__e012_g19 (AS: Sterling Grove instead), merfolkturns__e002_g18n, pd__e002_g10n, pd__e025_g16 (AS: O-Ring;
     LAND Tutor -> Wave). NOTE gi=2 keys share EE's seed 8200003 (same EE hand): antilife/boars/merfolkturns/pd e002
     are ONE correlated decision, not four independent losses.
   - Opalescence replaced by Enchanted Evening: boars__e022_g09n (T4), creature_giving__e068_g05n (T3); boars__e002_g11
     T3 EE instead of Wave (dies to Decimator R4).
   - Holds development: elementals__e072_g01 (no fetch + Wild Growth T1), elementals__e021_g08 (no Sprawl T2),
     boars__e055_g14n (no EE T4), antilife__e028_g17 (land drop differs R2), elementals__e000_g15 (life paid R1 differs).
   - Others: elementals__e004_g15 (Tutor->EE vs Presence T3), merfolkturns__e073_g12 (Grove fetch Opal->top vs EE),
     pd__e038_g19 (FoV vs Tutor->EE R6). merfolkturns__e058_g14n pending (last land3 game).
   MECHANISM NOT YET NAMED. Hypotheses to test: (a) the pre-attack sweep changes the value of Opal lines in EE's
   depth-5 lookahead (expected to RAISE it, yet AS avoids Opal -- look for a modelling gap: DevelopTo re-adding swept
   creatures at the end step, or the RefreshTypeStatics/TypeStaticsSbaCheckpoint now run BEFORE the projected combat
   whenever Opalescence is out, even with no loop); (b) M2 release in rollouts mis-modelling a parked attacker's return.
4. **T2 traces (the next evidence):** `c11fix6/t2/run.sh` PID 3637535 (setsid), queued in the lane: boars__e012_g19 on
   AS and LAND with MTG_TRACE_SOLVE=1 MTG_TRACE_SOLVE_TURN=2 -> `c11fix6/t2/{as,land}.err` (root candidates + values of
   EE's T2 Tutor-vs-Grove decision), logs in t2/{as,land}/, marker t2/DONE, rc in t2/rc.txt. Compare the Tutor line's
   value in both. (EE's T2 decision is not in the duel json's [search] why lines -- only T1 roots are recorded there.)
5. Next after the trace: a diagnostic split (scratch-only env toggles, never committed: lookahead sweep off / M2 off) on
   the LANDING base, replay the 17 keys + the gi=2 hand, then fix the named cause and measure ALL 21 decks in one pooled
   --batch under `flock build/scratch/control-mode/BOX.lock` (the nck A/B ~11-14 h holds it now; queue, don't jump).
   Measure on the landing base (upstream WP10 two-stage window / NC stamps / scorer deck-out fix change play).

## A/B (already reported by the parent): AS vs binland, NC, 1257 paired: ALL 41.2 -> 42.2% (+1.0 pp, se 0.7; 40/27).
Net negative: boars -5.0 (1/4), antilife -1.7, creature_giving -1.7, elementals -1.7 (3/4), merfolkturns -1.7 (2/3), pd -1.7 (2/3).

## For the USER / parent
* MTG_DUEL_HEX_SEARCH is still a default-OFF lever in the landing (HX3: -0.020 se 0.029 on 150 Merfolk). "Delete,
  don't lever": it needs a USER/parent decision (adopt ON or delete) -- it is a model of the opponent, not a heuristic.
* Always-sweep trigger is "an opponent creature our Wave can target" (hexproof/shroud-only boards do not force it).

## USER rulings (VERBATIM)
* "Yes, we shouldn't read the opponent's hand. We should, however, know how many cards they have and do some rollouts under uncertainty."
* "Always sweep makes sense for any opponent creatures."  Earlier (12-09): "always sweeping creatures immediately upon
  combo availability and when new creatures enter is possibly the best option."
* "I'm more thinking the full set of decks. It's possible that 60% is also an overestimation, especially without a
  mullligan profile. I'm not sure what the exact numbers should be for the deck, but I think it should be at least even
  and probably better than even as it is considered strong. That said, it does seem to have a problem with the burn
  decks from your numbers so far. I'm a little surprised it is losing to tribal decks, but that might be a result of
  bad mulligans. The deck should usually have an edge in those matchups because landing Parallax Wave on T3 isn't too
  unusual and by T4 would be pretty common. Almost no creature deck can win through an early parallax wave that is
  followed up properly. (either by Opalescence or by Enchanted Evening shenanigans."
* No greedy pick inside the search window; pass is always offered (except the USER's always-sweep prune vs creatures);
  completeness at large budget. "Delete, don't lever."  "removing the macro is not an option; it was a diagnostic".
* "If I gave you an order you should try to figure out why it doesn't work and maybe suggest alternatives."
  (Always-sweep is the USER's ruling: do not propose turning it off.)

## Running jobs (all setsid, ppid 1; own experiments except the landing gate)
* 3609733 c11fix6/land/chain.sh (landing gates) -> land/ALL.DONE | land/STOPPED.
* 3625890 c11fix6/rep/run3.sh (LAND traced replays, 16/17) -> rep/DONE3.
* 3637535 c11fix6/t2/run.sh (T2 root traces, queued) -> t2/DONE.
