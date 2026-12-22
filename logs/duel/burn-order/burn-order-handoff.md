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

## Session 2 (2026-12-20/21) -- progress
* 21fd67c62 compile fix (include duel/OpponentProfile.h). Pushed wip/duel-burn-order.
* chain2 (lane): build OK; units: full suite 4812 cases, 4811 pass, 1 FAIL = "B1 split offered under both forms" (both
  forms). Root cause: the test used EnumerateMainPlans = group-wave TRANCHE 0 only; the menu held only Blaze@Grove
  (3 plans). Fix (uncommitted at the time of writing): the test uses EnumerateMainPlansExhaustive. B3 tests all pass
  (incl. the d3 b40 search finding Bolt-the-Ring).
* Identity, levers unset: goldfish (Burn 24 g, d5 play depth, b10) base == bo digest b24f545228a29efb; duel 3 deals
  base == bo (a/b digests identical; 001 67623b41/d38ae405 EE r8, 000 d8b862a9/791016c4 Burn r4, 002 3e134a14/3414188a
  Burn r5).
* Lever-on: goldfish N/L/R/all-on all == b24f545228a29efb (none fired); duel all three on via b_flags: all 3 deals
  identical to control. POWER CHECK 1 (deal 001, b_flags MTG_BURN_ORDER=false): ALSO identical -> b_flags power not
  shown yet. chain4 re-runs it on all 3 deals.
* Found: side B's shared-mulligan key ignored b_flags (comment said "side B has no flags"). Fixed in BatchRunner
  (b_flags_key appended only when b_flags is present: key unchanged otherwise).
* A/B manifest now 160 jobs (arm R = B3 added; `make_manifest.py CNL` restores the 120-job one).
* RUNNING: chain4 lane job PID 1220451 (build/scratch/duel/burn-order/chain4.sh; markers chain4/STAGE, chain4/DONE):
  rebuild, units (burn*, *Duel*, *duel*), split diag, bo2_gold / bo2_power / bo2_duel identity.
* chain4 results: units burn*/Duel*/duel*: 348/349 pass; the split test STILL failed with the exhaustive menu. Diag:
  candidates hold BOTH Blaze pins (@burn/0/700034/1 Grove, @burn/0/700032/1 Wave) but every menu (wave0 AND exhaustive)
  holds only Blaze@Grove. ROOT CAUSE: PlanSignatureFast / plan_signature_legacy key a fixed-burn pin (#BT) only for
  NON-Multi burn, so two Blaze plans differing only in WHICH opposing creature share a signature and the dedup keeps the
  higher static plan.value -- an unsearched pick in the window; Blaze on the 2nd creature unreachable at any budget.
  FIX (uncommitted at writing): key Multi pins with first==0 && second>0 (opposing creature) in both signatures.
  Goldfish unaffected by construction (no opposing creature; a passive spawn is already one pin). A PLAY CHANGE for
  every Burn-family duel (Burn, Creature Burn, Midrange Burn, Modern RW Burn): needs the parent's validation.
* Identity after BatchRunner change: gold b24f545228a29efb unchanged; duel 3 deals unchanged.
* POWER: b_flags MTG_BURN_ORDER=false on all 3 deals: ALL identical to control. Unresolved: plumbing vs insensitivity.
  chain5 runs: b_flags {ORDER, M2_RULE, BLOOD_FIRST all false} on deal 001; the same deal SWAPPED (Burn side A) with
  and without job "flags" (side A's proven path); goldfish ORDER=false (must differ).
* RUNNING: chain5 lane PID 1311411 (chain5.sh; chain5/STAGE, chain5/DONE): syntax, build, FULL units, dbg,
  bo3_gold, bo3_gold_power, bo3_duel, bo3_power2.
* chain5: full units 4812/4812 pass; split fixed by 5c05854bf (Multi pin keyed); b_flags power shown (multi-lever
  b_flags moved deal 001); gold b24f... unchanged; duel 3 deals unchanged. Commits 5c05854bf, 6ed04569a pushed.
* 68f58f8af MTG_BURN_BLOOD_FIRST_CAP (arm K); manifest now 200 jobs (CNLRK).
* RUNNING: chain6 lane PID 1340777 (chain6.sh; chain6/STAGE, chain6/DONE): syntax, FULL rebuild (header change),
  full units, bo4_gold, bo4_gold_cap, bo4_duel. Then: copy is done inside (bin/mtg.bo); report A/B ready to parent.

# HANDOFF (2026-12-22)
Worktree `.claude/worktrees/duel-burn-order`, branch `wip/duel-burn-order` (pushed). Scratch: `build/scratch/duel/burn-order/`.

## USER rulings (verbatim, 2026-12-20)
* B1: "That could be fine, but a lot of the time you want to hit different targets with blood and blaze and kill them
  both. However, if there is one high-value or only target that has 5 or less toughness hitting with both, blood first
  makes sense."
* B2: "That makes sense to me."
* B3: "Yes, we should consider this option."
All levers default OFF; adoption / defaults are USER-owned. Never push feature/control-mode or phase-1-2-deck-analyzer.

## Commits (on top of c40293560)
* 09f10a98f WIP levers B1/B2/B3 + b_flags port + tests;  ed29dbc25 docs
* 21fd67c62 compile fix (include duel/OpponentProfile.h)
* 5c05854bf duel: key Searing Blaze's opposing-creature pin in PlanSignatureFast + plan_signature_legacy (NO-GREEDY
  fix; a PLAY CHANGE for Burn-family duels; goldfish unaffected by construction)
* 6ed04569a batch: side B's shared-mulligan key includes b_flags (unchanged key when no b_flags)
* 68f58f8af MTG_BURN_BLOOD_FIRST_CAP (B1 alternative, default OFF; new HeuristicArm slot -> full rebuild) + unit test
* (this commit) handoff/findings docs

## Running
* chain6: lane job PID 1377970 (`bash scripts/box_lane.sh --slots 2 --cap-gb 8 -- bash build/scratch/duel/burn-order/chain6.sh`).
  Markers: chain6/STAGE, chain6/DONE ("OK" or "FAIL build"). Steps: ./build.sh (full rebuild, header change; ~4 h at 2
  slots last time) -> cp Release/mtg to bin/mtg.bo (+ bin/mtg.bo.commit) -> FULL units (chain6/units.log, ends rc=) ->
  ident/bo4_gold, ident/bo4_gold_cap, ident/bo4_duel (each DONE rc=, out, err).
* WHEN IT LANDS, CHECK: units 4812+5 new... i.e. all pass (expect 4813 cases incl. the new CAP test); bo4_gold digest ==
  b24f545228a29efb; bo4_gold_cap == b24f545228a29efb (no opposing creatures in goldfish); bo4_duel [duel] lines:
  001 a=67623b4171d310dc b=d38ae405667ba5e1 (EE r8), 000 a=d8b862a9aa4942f1 b=791016c4284f76d4 (Burn r4),
  002 a=3e134a14c63974e4 b=3414188aaa37d847 (Burn r5). If chain6 says FAIL build: read chain6/build.log, fix, requeue.
  NOTE: the syntax pre-check was removed from chain6 (a stale PCH makes -fsyntax-only of a test TU fail after a
  header change); bin/mtg.bo.commit is rewritten by chain6.

## Remaining, in order
1. Check chain6 (above). Commit/push any fix.
2. Report the A/B ready to the parent (the PARENT runs it on the big box): `bash build/scratch/duel/burn-order/run_ab.sh`
   (both box locks, MTG_PGO=0, MTG_RSS_CAP_GB=20, nproc threads, bin/mtg.bo, --resume). Manifest ab/manifest.json =
   200 jobs: 40 fresh deals (seeds 8900001+/8910001+, gi 900+, EE side A vs Burn side B, K8/K8, b30, turn budgets 100,
   NC on) x arms C control / N MTG_BURN_BLOOD_FIRST_NARROW / L MTG_BURN_LUTS_BEFORE_BLAZE / R MTG_BURN_RETURN_HASTE_FIRST
   / K MTG_BURN_BLOOD_FIRST_CAP, levers via duel.b_flags. `python3 make_manifest.py CNL` restores the 120-job set.
   Report: `python3 build/scratch/duel/burn-order/compare.py` (paired per arm vs C, identical-deal count = trigger
   rate, pairs.csv). Cost: a deal ~6-18 min CPU-wall at 2 threads in the identity runs.
3. After the A/B: findings.md + report to the USER with numbers (B1 literal vs CAP, B2, B3); B1 question below.
4. Also owed: 5c05854bf is a play change in Burn-family duels -> parent validates it (duel GT / smoke as the duel
   workflow requires). Stale comment: HeuristicArm.h BURN_BLOOD_FIRST says "Default OFF" but code default is ON.
   Blood's target is still ONE unsearched pick (R2-39 / WP12b).

## Measurements so far
* Units (after 5c05854bf, before 68f58f8af): full suite 4812/4812 pass; B3 search finds Bolt-the-Ring at d3 b40.
* Identity, levers unset: goldfish Burn 24 g (play depth 5, b10) digest b24f545228a29efb on base (c40293560) and on
  every bo binary; the 3 duel deals identical base vs bo, also after 5c05854bf (the fix did not move those 3 games).
* Lever-on: goldfish N/L/R/all identical (none fires); duel 3 deals all levers on: identical (no trigger).
* b_flags POWER: MTG_BURN_ORDER=false alone: 3 deals identical; {ORDER, M2_RULE, BLOOD_FIRST}=false on 001:
  differs (EE r8 -> r7; a 25b4494ebf06457e b 7d60f3327f48863e) -> b_flags reaches side B. Swapped deal (Burn side A)
  control vs job flags: differs (b 5876ee33 -> 5adab1ff). Goldfish ORDER=false: b24f... -> 0bc01974aa531e4c.
* Split board (Grove 2/2 + Wave 3/3, Blaze+Blood, landfall): before 5c05854bf menu = 3 plans, only Blaze@Grove; after
  = 5 plans incl. Blaze@Wave + Blood (both die, opp 20 -> 14).

## B1 finding for the USER (the question; numbers come from A/B arms N and K)
The split ("Blood and Blaze on two creatures, both die") needs a creature Blood kills alone; Blood-first never fires
then, and with 5c05854bf Blaze's target is searched over every opposing creature, so the split is offered under every
form (it was UNREACHABLE in the duel before 5c05854bf, a signature-dedup defect, not the order). Blood-first fires only
when no creature dies to Blood alone; there the LITERAL narrowing ("only or one high-value target") removes a line:
two equal non-high-value creatures Blood cannot kill alone (two 3/3s, landfall): old rule / CAP: Blood A, Blaze A ->
A dies, +3 Blood trigger (+3 Blaze to the face); narrow: Blaze first kills one, Blood only bruises the other, the +3
trigger line is unreachable. Proposed amendment = MTG_BURN_BLOOD_FIRST_CAP: Blood first iff Blood cannot kill its
target alone AND Blood + Blaze can (remaining toughness <= 2 + Blaze damage this turn: 5 with landfall, else 3), no
only/high-value clause; damage-aware, high-value-first Blood pick. USER picks between literal (N), CAP (K), or old.
