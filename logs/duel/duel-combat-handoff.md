# Handoff: set6 row D fix agent (wip/duel-combat), 2026-12-26 ~21:35Z

Read first: `logs/duel/duel-combat.md` (this worktree) -- the full triage table of all ten items with root causes, the
three fixes, and the tests. Brief: `logs/duel/set6-review/FIX-COMMON.md` + row D of `SHORTLIST.md` (primary checkout).

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/duel-combat`, branch `wip/duel-combat` off origin/wip/ctl-int9
(5ee326efe). Fix commit **5d56e832d** (src + tests); docs commit on top (this file + duel-combat.md).

## USER rulings (verbatim from the brief)
- "1v1 casting in main 1 only when it impacts combat (X-1) -- so a haste creature that will attack belongs in main 1."
- "ATTACK_HOLD = search then prune (D-6)." (D-6 verbatim: "I think we want a search for this pretty much regardless.
  Then the question is just how much we prune this. Obviously attacking in all situations with all creatures is a
  terrible idea in 1v1, but there likely are a number of cases where we can determine "just attack" or "just hold" is
  the right move and we should prune those.")
- "Win% is the objective." ("what we are optimizing for here is not the same as goldfishing. We should be optimizing
  for win% not win turn.") Do not change scoring (winprob agent owns it).
- X-3b: "we should use inference to analyze any changes in behaviour and think about whether it is a potential
  regression or not even if there was no change in the win status."
- Owners elsewhere: winprob (objective / no-win plateau / "no win => casts nothing"), burnbugs (plan after counter,
  lord-dies SBA bug), nckeep (opponent hand sampling). Agent A (wip/duel-landchoice) = land choice.

## Fixed (5d56e832d), each with unit tests
1. **Item 3 (missed double block)** -- `MTG_DUEL_LEAF_MULTIBLOCK` (heurarm DUEL_LEAF_MULTIBLOCK, DEFAULT ON):
   `ChumpAwareTurns` (src/duel/DuelChannel.cpp) lets each blocker block once per turn (was one blocker per turn), and
   `RaceAtk::unblk` (no opposing creature can `ctrlblock::CanBlock` it: islandwalk vs Island etc.) is never blocked.
   Menu was fine (cands=4 included Mystic+Archdruid); the leaf tied DB and no-block at clock 1. `=0` byte-identical.
   Tests: test/unit/test_duel_combat_d.cpp (multi-block clock 1->2; islandwalker walled -> clock 2).
2. **Item 2 (burn reach)** -- `MTG_DUEL_LEAF_BURN` (heurarm DUEL_LEAF_BURN, DEFAULT OFF: a valuation, USER-owned):
   `duel::BurnPerCard(decklist)` (hundredths; Midrange Burn = 120, others 0), `BlockPrune::{atk,def}_burn` filled in
   DuelRunner for the real block search, `t_leaf_burn` set inside SearchBlocks; race deals hand-count x reach now + reach
   per turn. Tests: Stompy__MBurn__00 shape (no block off, chump on); BurnPerCard values.
3. **Item 4 (Searing Blaze self-target)** -- `FixedBurnCandidates` (src/core/SpellEffects.h, Multi branch): under the
   provider's `PrunesOwnFixedBurnTargets`, caster-side pairs dropped when an opposing-creature pair exists (sound
   dominance). Tests: test_midrange_burn_spells.cpp (existing case updated `own_blaze == complete`; new case).
   SpellEffects.h is in every TU -> full rebuild; goldfish can move only on a self-vs-opponent pair tie.

## Triaged, not fixed (details in duel-combat.md)
- Item 1 (dork attacks), item 5 (Tutor Archdruid over Hoof: the forced Archdruid attack kills the T4 Hoof mana): the
  standing AttackWith policy; MTG_DUEL_ATTACK_HOLD is OFF in int9, ON on wip/duel-ahprune (D-6 owner). Probe queued.
- Item 6 (haste Swiftspear main 2), item 10 (no main 2 for Stompy/Merfolk/EE/Cyclone: only MBurn has MAIN_2 steps in
  all 40 traces): wip/duel-m2-alap (DUEL_SECOND_MAIN + ALAP kAlapHaste). Tie itself = winprob.
- Item 7 (Chandra): not a defect (activations enumerated + tested; both casts were on Burn's winning turn).
- Item 8 (T1 land defer): (a) NC-K nowin=8 pick = winprob plateau; (b) main-2 search scored only `<pass>` with the drop
  open and Main2DropEnabled()==true -- UNCONFIRMED; check whether base1's int9 re-run of CEN__MBurn__Merfolk__01
  reproduces it, and if so find why EnumeratePlansWithLand(post-combat) offered no land (TurnSolver.cpp ~120578).
- Item 9 (Grove pain): land-choice tie; hand to agent A (wip/duel-landchoice is adding a basics rule in DuelBase).

## Running jobs (detached; do NOT kill)
- Burst build+unit tests: `burst4.sh <wt> combat1 test`, launched 21:23Z. Marker
  `build/scratch/duel/stage3_stack/burst_combat1.DONE` ("build=RC test=RC"); log/out beside it
  (`burst_combat1.{log,build.out,test.out}`). Binary -> `build/wt/duel-combat/Release/mtg`. Do not edit src until DONE.
- Lane syntax check (may be moot once the build is done): outputs `build/scratch/duel-combat/syn1.txt`, `syn2.txt`,
  marker `syn.DONE`.
- Base re-run on int9 binary (`build/scratch/duel-combat/mtg.base` = copy of holdtie-base build of 5ee326efe):
  `build/scratch/duel-combat/base1/` (manifest, batch.out/err, trace/, logs/), marker `base1/DONE` ("rc=N"). Jobs:
  Stompy/Merfolk x4, Stompy/MBurn x4, MBurn__Merfolk__01, MBurn__Cyclone__00.
- Attack-hold probe (same base binary, env MTG_DUEL_ATTACK_HOLD=1): `build/scratch/duel-combat/base_ah/`, marker
  `base_ah/DONE`; jobs CEN__Stompy__Merfolk__01 (does T3 Tutor now take Craterhoof and Archdruid stay home?) and
  CEN__Merfolk__Stompy__00 (seq-17 Fyndhorn attack).
- Re-run script: `build/scratch/duel-combat/rerun.sh <bin> <outdir> <jobs...>` (rerun2.sh takes XENV="VAR=1 ...").
  Lane is heavily queued (2-slot jobs wait).

## Remaining, in order
1. On burst DONE: read test.out; fix failures (only the new/changed TEST_CASEs are mine).
2. Copy the new binary to `build/scratch/duel-combat/mtg.fix1`; re-run the same 10 jobs into `fix1/` with rerun.sh;
   also with `XENV="MTG_DUEL_LEAF_BURN=1"` into `fix1_burn/` (at least Stompy/MBurn x4, MBurn__Merfolk__01,
   Merfolk__MBurn__00/01). Compare against base1 decision by decision (`build/scratch/x3b/game.py`/`why.py` read the
   probe trace dir only; adapt paths or diff the *_duel.json steps), judge each changed block/Blaze decision
   better/worse/neutral, record in duel-combat.md. Expected: Stompy__Merfolk__00 r4 double block on Lord;
   Stompy__MBurn__01 r3 Blaze at Stompy+creature; with burn on, Stompy__MBurn__00 r3 chump of Swiftspear.
3. Read base_ah: if the hold fan fixes items 1/5, report that to the parent as evidence for the ahprune landing.
4. Item 8(b) check (above).
5. Write a bigq A/B job for MULTIBLOCK (arms =1 vs =0 via manifest flags; and LEAF_BURN 0/1 on MBurn pairings),
   `build/scratch/bigq/jobs/<NN>-combat_leaf_ab.job` modelled on 30-ahprune_ab.job; tell the parent, do not launch.
   Goldfish smoke via bigq for the SpellEffects fold (ties only).
6. Push wip/duel-combat; report.

## Open questions for the USER (defaults taken)
- MTG_DUEL_LEAF_BURN (burn reach in the block leaf): adopt? Default OFF until its A/B.
- MTG_DUEL_LEAF_MULTIBLOCK shipped DEFAULT ON as a model-fidelity fix of the race (one chump a turn was a modelling
  error); the parent may prefer OFF until the A/B.

## Measurements so far
None run on the new binary yet. Base binary copied; no re-run has finished (lane queue).
