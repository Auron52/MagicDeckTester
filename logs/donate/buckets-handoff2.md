# Donate keep buckets / control prune: HANDOFF 2 (2026-12-10 ~09:05 UTC)

Worktree `/workspaces/MagicDeckTester2/.claude/worktrees/donate-buckets`, branch `donate-buckets` (local only, NOT pushed).
Predecessor handoff: `logs/donate/buckets-handoff.md`. Spec: `docs/design/donate-keep-buckets.md` (USER rulings verbatim,
sections 1-9). Scratch: `S=/workspaces/MagicDeckTester2/build/wt/donate-buckets/scratch/claude-donate-buckets`.

## Done (commits, after REBASE onto donate-analysis 6d01f8aeb = task D's rebase, source only)
- `7d595b14b` keep buckets + control prune (rebased a94642496; one HeuristicArm.h conflict resolved: donate-analysis's
  NESTED_EXH_PUTBACK (now DEFAULT ON) + XTURN_M2_FOLD slots kept, our 4 slots after them). Rebase verified by diffing
  the diffs: identical.
- `f3fcc6110`, `efc8d22df` spec commits (rebased).
- `99a0fcdb2` **WIP, UNBUILT, UNTESTED**: sections 5-6 + the USER put-back ruling in the spec:
  - `MTG_DONATE_FETCH_FIRST` (heurarm DONATE_FETCH_FIRST, DEFAULT OFF): in `DonateBucketRank`, fetches take land slots
    before non-fetches (hand group before looked group), key +1 in land buckets, count toward delve fuel. Inert
    without the buckets. Off = byte-identical by construction (same land order).
  - Section 5 finding: the land-after-Brainstorm/Ponder position ALREADY EXISTS (no-land "defer" plans + the cantrip's
    draw breakpoint continuation; Donate overrides none of NoLandPlanDominated / OffersLandDeferral / Main1PlanFoldLive;
    PERF part 2's "(b,a)+fetch" bp children are the evidence). NO new axis added. Spec section 9 says so.
  - Section 6: new hooks `DecisionProvider::EchoInvertRestrictLive` / `EchoInvertOffered` (DecisionProvider.h, after
    PayEchoToKeep); `EchoInvertAllowedMask` in TurnSolver.cpp (before AppendEchoAxisRange) applied in
    `AppendEchoAxisRange` and `EchoBoundaryPins`. Donate: `MTG_DONATE_ILLUSIONS_PAY` (DEFAULT ON) = pay only;
    `MTG_DONATE_ILLUSIONS_DECLINE_FIRST` (DEFAULT OFF) = USER fallback (decline only at age 1 with another copy in hand).
    The Puca's exchange already resolves before echo obligations in both worlds, so no exception branch is needed.
  - Unit tests appended to `test/unit/test_donate_buckets.cpp` (fetch-first x2, Illusions pay prune incl. boundary fan
    and enumeration fan, section-5 root-list test). NOTE: ILLUSIONS_PAY is DEFAULT ON, so it moves Donate play: the
    unit/scenario/smoke expectations for Donate may move (it is a play change; accept GT via the normal flow only if
    the parent says so).

## Remaining, in order
1. Build: `MTG_BUILD_JOBS=2 ./build.sh release -- --target mtg-test` (and `--target mtg`) -- ONLY after rc1 finishes (2-thread
   cap, USER). Fix compile errors; run `build/Release/mtg-test` (Donate tests: `-tc="Donate*"`) and `test/scenarios.sh`.
   Commit as a proper (non-WIP) commit, or amend.
2. Finish task A with rc1 (below): classify every slower game; adopt P (and buckets if it meets the bar) default ON,
   one commit each with numbers.
3. NEW USER RULING (below): non-clairvoyant (blind) test of MTG_DONATE_PUTBACK_BUCKETS, paired, folded into task E.
4. Task E: ONE pooled held-out batch on the rebased binary at --threads 2: arms base / adopted / adopted+5+6 (+ the
   decline-first variant) + the put-back pair under the blind. Generator ready: `$S/mkE.py out.json '<adopted flags json>'
   <seed> <games>` (use a FRESH held-out seed, e.g. 8008, not 7007/2002 which chose the adoption); compare with
   `$S/cmpE.py <m.err> arm:base,...`. Blind jobs need `"blind_salt": k` per job (several salts per game).
5. Task F: spec results + `logs/donate/buckets-status.md`.

## USER rulings (verbatim)
- 2026-12-09 ~22:10 (buckets / control prune): in the spec, "USER ruling (verbatim, 2026-12-09 ~22:10 UTC)".
- 2026-12-09 ~22:30 fetch lands: *"Fetch lands would be preferable if handled right because they allow us to ditch
  unimportant cards we viewed with Brainstorm or Ponder and also are good Dredge fodder."* / *"Sorry yes, I meant
  delve."* / *"I don't think we need to hold fetches in this deck as there is no landfall. We just might want to play the
  land after brainstorm or ponder."*
- 2026-12-10 ~06:30 Illusions upkeep: *"As a side note, we can heurisitically prune our payment. We need to pay it unless
  we can change control of it using something like Puca's Mischief."* / *"(change control of it before the sacrifice
  would happen that is)"* / *"I mean realistically its true that you could just lose the 20 life, but that is always
  going to be dominated by not playing it when we did in a goldfish scenario."* / *"Yeah, I don't expect it to matter
  much, but if the delve does matter at all I would at least prune doing this with our only copy of Illusions and only
  consider it for the first turn."*
- 2026-12-10 (via parent) put-back / take: *"Yes, Brainstorm put-back and Dig Through Time would be best taking
  advantage of the discard buckets. We should test it non-clairvoyantly, though, and address any issues we run into."*
  Parent's instructions with it: test with the known-library-top blind (manifest `blind_salt`); pair PUTBACK on vs off,
  both on top of the adopted prune + buckets, held-out seeds, d3 and d5, ONE pooled batch at 2 threads (fold into E);
  read every game where the put-back/take looks wrong or is slower under the blind, name the bucket rule, AMEND it and
  re-measure -- do not drop the lever; default ON once better-or-equal under the blind, cheaper, no unexplained slower
  game; REPORT every amendment to the bucket rules (the buckets are the USER's heuristic).
- Standing adoption ruling: *"if a prune is providing better quality overall, not cutting off lines that we cannot
  immediately recognize as clairvoyance and presumably helping performance then we can adopt it"*.
- Limits: 2 threads total for engine runs AND builds (`MTG_BUILD_JOBS=2`, `--threads 2`); never push; never touch the
  primary checkout or a viewer.

## Running job (my own run; safe to let finish)
- rc1: recovery (10x budget: d3 b100 / d5 b200, 31 single-game jobs) + known-top blind ensemble (d3 b10, salts 0-5,
  96 jobs) of ab2's slower games. Binary `$S/mtg.ab2` (the ab2 binary, pre-rebase). PIDs: bash 3876961, mtg 3876962.
  Started 08:18 UTC. Manifest `$S/rc1/m.json` (generator `$S/mkrc.py`), per-game lines in `$S/rc1/m.err`
  (`SLOW-GAME ... job=rc_<arm>_<set><gi>_d<D>_b<B>` / `bl_<arm>_<set><gi>_d3_s<salt>`), DONE marker `$S/rc1/DONE`.
  17/127 games at 09:02 UTC; the heavy 10x jobs ran first.

## Measurements so far
ab2 final (per-game lists: `logs/donate/ab2-final.txt`; all 420 games won). Held-out s7007 x25, train s2002 x10:
| arm | ho d3 avg / units xA | ho d5 avg / units xA | tr d3 | tr d5 |
|---|---|---|---|---|
| A base | 5.520 / 1.00 | 5.400 / 1.00 | 5.500 | 5.500 |
| P prune | 5.400 / 0.70 | 5.320 / 0.68 | 5.400 (0.70) | 5.400 (0.67) |
| B buckets | 5.320 / 0.68 | 5.360 / 0.74 | 5.400 (1.01) | 5.400 (0.96) |
| PB | 5.400 / 0.52 | 5.320 / 0.51 | 5.500 (0.76) | 5.500 (0.70) |
| PBO (ordering only) | 5.400 / 0.75 | 5.240 / 0.75 | 5.500 (0.85) | 5.500 (0.83) |
| PBT (+put-back) | 5.280 / 0.49 | 5.240 / 0.46 | 5.500 (0.70) | 5.500 (0.66) |
Slower vs A: P ho gi24 (6->7, d3 and d5). Bucket arms: tr gi0 (5->6 all bucket arms, both depths); ho gi18 (PB/PBO/PBT
d3 7->8, d5 6->7; B d5 6->8); ho gi23 (B, PB 5->6; PBO d3 5->7). Vs P (P adopted first): PB ties held-out, +0.1 on train
(gi0); PBT -0.12 (d3) / -0.08 (d5) held-out, +0.1 train (gi0).
rc1 so far (10x budget, win turn): gi18 d5: A 5, P 5, PB 6, PBO 6, PBT 6; gi18 d3: A 5, P 5, PB 6, PBO 7, PBT 6 ->
**the bucket arms are NOT recovered on gi18 by budget** (needs the blind verdict from rc1's bl_* jobs, then a
root-cause of the first divergent bucket decision if not clairvoyance). gi23 d3/d5: A 5, P 5, PB 5, PBO 5 ->
recovered. gi24 (P's slower game) and tr gi0: pending.
