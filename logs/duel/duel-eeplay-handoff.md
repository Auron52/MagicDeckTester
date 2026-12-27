# duel-eeplay handoff (fix agent C, set6 review row C)

Branch `wip/duel-eeplay` (off origin/wip/ctl-int9 5ee326efe), worktree `.claude/worktrees/duel-eeplay`. Findings and
mechanisms: `logs/duel/duel-eeplay.md` (read it first). Do NOT push any shared branch; the parent lands work.

## Done (commits)
* d7ad1510f -- C1 (Wave own-attacker projection in BuildAttackTapCtx; DuelBase::TrustProjectedLethal false; EE
  self-harm back tier behind the idle pass, MTG_EE_SELF_HARM_BACK default ON), C2 back tier (O-Ring with no opposing
  target), C3 (ctrlblock::RuleKills trade cascade, MTG_CTRL_TRADE_CASCADE default ON). Tests test/unit/test_ee_selfharm.cpp.
  Build eeplay1: build=0 test=0 (5885 cases pass). Frozen binary: build/scratch/eeplay/new_bin/mtg.
* cdb9f6e51 -- MTG_EE_ORING_HOLD (default OFF, lossy provider prune) + unit test. Build eeplay2: build=0 test=0
  (5886 cases pass). Hold-arm A/B job written: build/scratch/bigq/jobs/48-eeplay_hold.job (MTG_EE_ORING_HOLD=1). Docs commits after that.

## Running / queued
* 16-game re-run on new_bin (lane, 2 slots): build/scratch/eeplay/ee16_new/{out.txt,err.txt,trace,DONE}. Compare with
  `python3 build/scratch/eeplay/tools/diverge.py build/scratch/ctl-integrated/probe_ctlint5/trace build/scratch/eeplay/ee16_new/trace <job>`
  and `tools/story.py <trace>`. Probe = base (int9 reproduces it byte for byte).
* bigq jobs written (not yet run, parent schedules): build/scratch/bigq/jobs/46-eeplay_base.job, 47-eeplay_tip.job
  (120 duel games per arm, manifest build/scratch/eeplay/mk_ab.py; report build/scratch/bigq/eeplay_tip/report.py).

## Remaining, in order
1. (done) eeplay2 green; job 48 written. The parent schedules 46/47/48. Compare HOLD against TIP (report.py reads base/tip; edit for hold).
2. Judge the 10 re-run games still to finish (6 done, table in duel-eeplay.md) (table in duel-eeplay.md); Merfolk__EE__00 is the C3 game (expect Opalescence #1
   held at round 4), EE__Cyclone__00/01 + Cyclone__EE__01 the C1 ties.
3. Root-cause the O-Ring score (coordinator ask): confirm which consumer reads the Cyclone forecast at the round-3 SWL
   root of the CEN__Cyclone__EE__00 re-run (forecast lines show burn=0 atk=0 for Cyclone every turn, even the kill turn).
4. Item 5 census (two_drop mulligans) goes to the duel keep-policy agent (USER 12-26: no hand-written keep rules).

## USER rulings given in the brief (verbatim as relayed)
* "EE attacks with an animated Parallax Wave every turn when the combo is active (USER 12-24), unless the opponent has
  hexproof creatures or a punisher."
* "1v1: cast in main 1 only when it impacts combat (X-1)."
* "The main-1 Wave–Opalescence loop is assumed acceptable (open USER question, default yes)."

## Open questions (defaults taken)
* MTG_EE_SELF_HARM_BACK / MTG_CTRL_TRADE_CASCADE default ON (order-only / premise fix); A/B 46/47 measures them.
* MTG_EE_ORING_HOLD: lossy prune, default OFF; needs A/B + large-budget check + USER agreement.
* EE curve_check two_drop: data in duel-eeplay.md C5; no change (USER-owned; keep-policy agent).
