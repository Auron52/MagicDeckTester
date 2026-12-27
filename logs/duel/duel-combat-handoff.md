# Handoff #2: set6 row D fix agent (wip/duel-combat), 2026-12-27 ~04:10Z

Read first: `logs/duel/duel-combat.md` in this worktree. It holds the triage of all ten items, the fixes, the successor
refinements, the base re-runs, the AH probe and the fix1 verdict table. Common brief:
`/workspaces/MagicDeckTester/logs/duel/set6-review/FIX-COMMON.md`.

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/duel-combat`, branch `wip/duel-combat` (pushed), off
origin/wip/ctl-int9 5ee326efe.

## Commits
- 5d56e832d (predecessor): MTG_DUEL_LEAF_MULTIBLOCK (default ON), MTG_DUEL_LEAF_BURN (default OFF), Searing Blaze
  caster-side fold. Tests are in test_duel_combat_d.cpp and test_midrange_burn_spells.cpp.
- d5ee2ac4a: race-leaf refinements, both on the MULTIBLOCK path.
  (1) `unblk` is now asked of an UNTAPPED copy of each opposing creature. The tapped attackers made every defender
  creature read as "unblockable".
  (2) Lazy chumps: survivors block for free, one chump a turn, more chumps only while that turn would be lethal. The
  eager version could die sooner than the old one-block race.
  Two tests added.
- 59d586571: a Wave-held creature that returns as a blocker (wave left <= 0) can block our attackers in the race.
  `RaceAtk::unblk_any` is a synthetic 99/99 reach blocker check that keeps landwalk etc. unblockable. This fixes the
  combat1 unit failure test_duel.cpp:829 ("Wave exiles an unblockable lethal-ish attacker" w2). That test passed
  before only by accident, through the tapped bug. Syntax-checked only; build pending (combat2).
- Docs commits up to effa7c11f (this file, duel-combat.md).

## Build / test state
- combat1 (d5ee2ac4a): build=0. Tests: 5886/5887 passed. The one failure (test_duel.cpp:829) is fixed by 59d586571.
  int9c passes all 5880.
- **combat2 (59d586571) RUNNING:** `build/scratch/duel/stage3_stack/burst_combat2.{log,DONE,test.out}`; binary goes to
  `build/wt/duel-combat/Release/mtg`. Check test.out for `test cases:` and confirm 0 failed (test_duel.cpp:829 must
  pass now).

## Parent rulings (verbatim from the brief)
- MTG_DUEL_LEAF_MULTIBLOCK: "(one-blocker-per-turn + blocking unblockable attackers was a modelling error) stays ON by
  default as a bug fix, validated as a play change."
- MTG_DUEL_LEAF_BURN: "is a valuation: stays OFF until a duel A/B; then it becomes a USER question with numbers."
- Do not change MTG_DUEL_ATTACK_HOLD's default (D-6 / ahprune owns it).
- USER X-3b: "we should use inference to analyze any changes in behaviour and think about whether it is a potential
  regression or not even if there was no change in the win status."

## Verified results
- base1 (int9 binary, 10 games): byte-identical to the probe_ctlint5 traces, so the probe traces are the int9 base.
- **Item 8** reproduces on int9. Mechanism (b): `HeldLandBarredFromMain2` (TurnSolver.cpp ~3504) folds a land held since
  main 1 out of the main-2 menu, so after main 1 picks "defer", main 2 can only `<pass>`. The defect is (a): the NC-K
  pick on the no-win plateau (winprob agent).
- **base_ah** (int9 + MTG_DUEL_ATTACK_HOLD=1): both games diverge at T1, so positions are analogues only.
  - Item 1: resolved in Stompy__Merfolk__01 (Stompy never attacks). In Merfolk__Stompy__00 a lone Archdruid attack into
    four Merfolk remains (seq 61).
  - Item 5: untestable here (Archdruid died T2, Tutor took Vaultborn Tyrant).
  - The AH-run Tutor turn (seq 26-28: Tutor cast, no land, no Mystic) is NOT an executor bug. The MTG_BP_TRACE repro
    (`build/scratch/duel-combat/base_ah_bp/`) shows `[nc-k] T3 pick=9 changed=1 nowin=78`: the same plateau mechanism as
    item 8, for winprob.
- **fix1** (combat1 binary, 10 games, `build/scratch/duel-combat/fix1/`): winners and rounds unchanged in all 10; 4
  games byte-identical. Verdicts per decision are in duel-combat.md "Re-runs on the fix build": 9 better, 2
  worse-looking, 1 questionable.
  - Worse-looking 1: Silvergill held in main 1, a search win-turn preference.
  - Worse-looking 2: Stompy paid 3 life for Symbiosis T1, a land-choice tie owned by agent A. Both are perturbed by the
    new leaf, not caused by it.
  - Questionable: Archdruid trades for a Tide Shaper. Pre-existing: int9 makes the same block in base_ah.
  - Better: the Blaze now targets Stompy + Priest and Incinerator kills Archdruid; gang blocks; no dork attacks; Lord
    kept home vs the correct double block; Burn's T1 Mountain + Swiftspear.

## Running jobs (do NOT kill)
- `build/scratch/duel/stage3_stack/burst_combat2.DONE` (build + unit tests of 59d586571).
- Lane: `build/scratch/duel-combat/fix1_burn/` (combat1 binary, XENV MTG_DUEL_LEAF_BURN=1; jobs Stompy__MBurn__00/01,
  MBurn__Stompy__00/01, MBurn__Merfolk__01, Merfolk__MBurn__00/01). Marker `fix1_burn/DONE`. Compare against fix1
  for the first five. For Merfolk__MBurn__00/01, compare against the probe traces
  (`build/scratch/ctl-integrated/probe_ctlint5/trace`). Those two were not in fix1, so their diff mixes MULTIBLOCK and
  BURN. Expected: Stompy__MBurn__00 r3, an elf chumps the Swiftspear.
- Tools: `python3 build/scratch/duel-combat/dd.py first|diff|why|game <dir> ...` (any re-run dir or trace dir);
  `rerun.sh <bin> <out> <jobs>`, `XENV="..." rerun2.sh ...` (lane, 2 slots); `waitany.sh <markers>` (110-min waiter).

## A/B jobs (written, HELD, NOT launched)
`build/scratch/bigq/jobs/40-combat_base.job`, `41-combat_fix.job`, `42-combat_burn.job`, `43-combat_smoke.job`. Each is
held by a `<job>.DONE` containing `rc=HOLD ...`. bigq skips those. The parent releases a job by deleting its .DONE or
by running prio_run.sh.
- 40: int9 base binary (`combat_ab_base/mtg.kab` = duel-combat/mtg.base). Small set, 20 ordered pairings x 10 deals =
  200 games.
- 41: the fix binary at defaults, on the same 200 deals.
- 42: MTG_DUEL_LEAF_BURN=1 on both sides (BURN, 160 games, MBurn pairings, deals 0-19) plus FIXX (off, deals 10-19, 80
  games). BURN deals 0-9 pair with 41's FIX.
- 43: goldfish smoke of the worktree (only midrangeburn keys can move, via the Blaze fold).
- Seeds 9460000+k / 9470000+k, gi 12000+. Manifests are made by `build/scratch/duel-combat/mk_ab.py`.
- Dry check: `python3 build/scratch/bigq/combat_ab_fix/dry_check.py`. Report:
  `python3 build/scratch/bigq/combat_ab_fix/report.py` (BASE->FIX and OFF->BURN, per-deck wins, flips, play changes, CPU).
- Projected cost at 20 threads: about 4.4 h for 40+41 and about 2.7 h for 42 (about 800 CPU-s per game).
- **MUST CHANGE BEFORE RELEASE:** `combat_ab_fix/mtg.kab` and `combat_ab_burn/mtg.kab` are the STALE combat1 binary.
  Their BIN.txt says STALE. When combat2 is green:
  1. `cp build/wt/duel-combat/Release/mtg` to both.
  2. Rewrite BIN.txt to "59d586571 combat2".
  3. Re-run dry_check (expect OK).
  Only then tell the parent the jobs are releasable. If 43 is released, it builds nothing: it uses the worktree's
  build/Release/mtg, which is combat2 once that lands.

## Remaining, in order
1. combat2 DONE: read test.out (expect 0 failed; fix and re-burst otherwise). Refresh the A/B binaries (above), dry-check.
2. fix1_burn DONE: diff and judge each changed block decision (better/worse/neutral). Record it in duel-combat.md. This
   is the qualitative input to the LEAF_BURN USER question.
3. Optional: re-run one EE game on combat2 vs base (the Wave fix touches only Wave decks), e.g. CEN__EE__Stompy__00 /
   CEN__Stompy__EE__00, and judge any Wave decision changes.
4. Commit + push wip/duel-combat; final report to the parent. It must cover: tip, build/test, verdicts, the A/B job
   paths 40-43 (held), and open questions.

## Open questions (defaults taken)
- MTG_DUEL_LEAF_BURN adopt? Default OFF; it becomes a USER question with numbers after job 42.
- The Archdruid-for-Tide-Shaper trade (block valuation does not price a lord/mana engine over a 1-drop): pre-existing.
  Proposed for the block-valuation / review owner. Not changed here.
- Bug in the trace dump only: the opposing side's board shows unpumped P/T (B's Archdruids/Mystic listed as 2/2 and
  1/1 with two Archdruids out, Merfolk__Stompy__00 seq 60). Combat resolved correctly (Silvergill 4/3 and Archdruid
  3/3 traded). Not investigated.
