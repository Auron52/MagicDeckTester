# Burn order B1-B3 -- HANDOFF (2026-12-20)

Worktree `.claude/worktrees/duel-burn-order`, branch `wip/duel-burn-order` (from origin/feature/control-mode c40293560).
You may push `wip/duel-burn-order`; NEVER push feature/control-mode or phase-1-2-deck-analyzer. Commit with
`git commit -- <paths>`; trailer "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>". Leave the primary checkout's
dirty test/ref_bench.json and untracked o1.txt / r*.txt alone.

## USER rulings (verbatim, 2026-12-20)
* B1 (`MTG_BURN_BLOOD_FIRST`): "That could be fine, but a lot of the time you want to hit different targets with blood
  and blaze and kill them both. However, if there is one high-value or only target that has 5 or less toughness hitting
  with both, blood first makes sense."
* B2 (main 2, spectacle live, no land entered and none in hand: Light Up the Stage before Searing Blaze): "That makes
  sense to me."
* B3 (duel, Opalescence: burn the animated O-Ring holding our hasty creature first): "Yes, we should consider this option."

## Done
* 09f10a98f WIP (UNCOMPILED, UNTESTED):
  * src/ai/HeuristicArm.h: slots BURN_BLOOD_FIRST_NARROW, BURN_LUTS_BEFORE_BLAZE, BURN_RETURN_HASTE_FIRST (+ kNames), all
    default OFF.
  * src/ai/DecisionProviders.cpp (BurnProvider, near "THE USER'S ANSWERS ON THE BURN ORDER"): lever readers; helpers
    BurnHoldsOurCard / BurnHighValueTarget / BurnRemainingToughness / BurnBlazeDamageThisTurn / BurnOpposingCreatureTargets
    / BurnCastKillsPermanent; CastOrderActionRank: B3 -> rank 21, B2 -> LUtS rank 23, B1-narrow; new
    BurnProvider::BurnCreatureTargetCandidates override (B1 lever only): killable by REMAINING toughness first, then
    high-value. Tier names for 21/23. Levers off = the old code path exactly.
  * "High-value" = an opposing creature the OPPONENT's duel provider names IsLockOrComboPiece (new
    OpponentProfile::lock_piece_names, filled in DuelProviders.cpp DeriveOpponentProfile; EE: Opalescence, Enchanted
    Evening, Parallax Wave) OR one holding our card in linked exile. Existing notions, no new scale. USER decision.
  * src/runner/BatchRunner.cpp: duel "b_flags" (side B per-job levers), ported from wip/duel-threat-tiers 589845374
    minus its job_name half. Without it, side B NEVER gets per-job levers at c40293560.
  * test/unit/test_burn_duel_order.cpp (registered in CMakeLists.txt): B1 goldfish ranks (only target, two 3/3s, 6/6,
    no-landfall cap 3, damaged 4/4, 2/2, sub-lever), B1 duel (Wave = high-value pick + Blood first; two HV -> list), B1
    split offered under both forms, B2 ranks + negatives, B3 (RingHolds() builds a real channel position: EE
    Opalescence + O-Ring exiles our GG/Swiftspear, Burn's state holds the link), B3 legal target + GG returns (rollout +
    executor), B3 search finds Bolt-the-Ring at FromVirtualMs(40) d3, B3 order lever.

## Running / queued (nothing else of mine)
* Lane build: PID 773197 (`bash scripts/box_lane.sh --slots 2 --cap-gb 8 -- ./build.sh`, cwd the worktree), QUEUED behind
  rs1-wpc2's build and wpb's validation. Log build/scratch/duel/burn-order/build1.log, marker build1.DONE (rc). It builds
  the 09f10a98f content (CMakeLists edit was made before admission).
* Baseline identity runs: PID 775214 chain (`ident/run.sh base gold; ident/run.sh base duel`), queued on the lane.
  Markers build/scratch/duel/burn-order/ident/base_gold/DONE and ident/base_duel/DONE. Binary mtg.base = copy of
  build/wt/rs1-burn/Release/mtg (rs1-burn: clean, HEAD only ever c40293560, built 05:07).
* My background waiters were stopped; arm your own (PID / DONE marker, never pgrep -f).

## Remaining, in order
1. When build1.DONE lands: fix compile errors if any; run units via the lane
   (`bash scripts/box_lane.sh --slots 2 --cap-gb 8 -- <build>/Release/mtg-test`, full suite + `-tc="burn*"`). The B3
   tests rest on unverified assumptions: (a) the projected Ring is a 3/3 creature in Burn's state after Project + armed
   type statics, (b) the Bolt kill reaches FireLeavesBattlefieldTriggers in both worlds, (c) the d3 b40 search picks
   Bolt@Ring (EE at 4, Mountain library). If (c) fails, root-cause it; do not weaken the test.
2. Copy Release/mtg to build/scratch/duel/burn-order/bin/mtg.bo (+ write bin/mtg.bo.commit). Run `ident/run.sh bo gold`
   and `ident/run.sh bo duel`; compare digests with base_* (the [duel] line's a_digest/b_digest; goldfish digest lines).
   Must be byte-identical with levers unset.
3. Commit fixes. Push wip/duel-burn-order.
4. A/B (PARENT runs it, not on the big box by an agent): build/scratch/duel/burn-order/ab/manifest.json (120 jobs, 40
   fresh deals seeds 8900001+/8910001+, arms C / N=B1 narrow / L=B2 via duel.b_flags), run_ab.sh (both locks,
   MTG_PGO=0, MTG_RSS_CAP_GB=20, nproc threads, bin/mtg.bo), compare.py (paired report + pairs.csv). make_manifest.py
   regenerates the manifest.
5. Finish logs/duel/burn-order/findings.md and report to the parent.

## B1 finding for the USER (the line the literal narrowing drops)
The split ("Blood and Blaze on two creatures, both die") needs a creature Blood kills ALONE; then Blood's pick is
killable and Blood-first never fires under either rule, and Blaze's pin is searched over every creature. So the split
is already offered. Blood-first fires only when no creature dies to Blood alone. In THAT case the literal narrowing
removes a line: two equal non-high-value creatures Blood cannot kill alone, e.g. two 3/3s with landfall on.
Old rule (Blood first): Blood A (2), Blaze A (3) -> A dies, Blood trigger 3 + Blaze 3 = 6 to the face (or Blaze B).
Narrow (Blaze first): Blaze kills A (3 to the face), Blood can only bruise B (no trigger). "Blood + Blaze on A, +3
trigger" is UNREACHABLE. Suggested alternative: the toughness cap only (Blood cannot kill alone AND remaining toughness
<= 2 + Blaze damage), without the only/high-value clause. The A/B arm N measures the literal form.
Also: Blood's target is still ONE unsearched pick (R2-39 / WP12b, not done). The base pick ignores marked damage, and
the HeuristicArm.h comment for BURN_BLOOD_FIRST says "Default OFF" but the code default is ON (stale comment).
