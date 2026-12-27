# Step 2.0 (LinePays walks) -- handoff 2 (2026-12-27 ~21:20 UTC)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/step2-walks`, branch `wip/step2-walks-20261227`, rebased onto
origin/phase-1-2-deck-analyzer 03ff521b6 (batch 8). Scratch `$S=/workspaces/MagicDeckTester/build/scratch/step2-walks`.
Report: `logs/step2/step2-walks-report.md` ("Handoff 2" section). Push the wip branch with `--force-with-lease` (rebased;
it carries the predecessor's a9d63c998). NEVER push phase-1-2-deck-analyzer.

## Done (commits)
- rebase onto 03ff521b6 (conflict in LinePayProbe.{h,cpp}: RungsRetired deleted upstream; NcGuardActive kept).
- 7dbc97e60 uniform activation-drop reporting (`ReportActDrop`, 28 kinds; reporting only) + `ApplyRewind` rewinds
  `g_act_drop_sink` on a line-payer restart + `MTG_LINEPAYS_REUSE_PROBE` diagnostic.
- a9d63c998 (predecessor) v8 A/B numbers in the report.
- 0df8339d0 trials stand down inside an ApplyPlanDirect (continuation menus), per the design note
  (`MTG_LINEPAYS_WALKS_IN_APPLY=1` restores the old routing); `MTG_LINEPAYS_WALKS_TRACE=<turn>` prints every trial + drops.
- 93ccbba8d `MTG_LINEPAYS_TRIAL_NOBILL` diagnostic (mute trial work meters + refund its budget units).
- Binaries: `$S/mtg.v9` (Release, = 7dbc97e60), `$S/mtg.r10` (RelWithDebInfo, = 0df8339d0), `$S/mtg.r11` (RelWithDebInfo,
  = 93ccbba8d), `$S/mtg-test.v9` (Release unit target, = 7dbc97e60 source).

## Measurements
- Flag-off identity: v9 == v8 on ident.json (300 games) AND on ab.json (8000 games, `ab9.off` vs `ab8.off`).
- Census flag-off light c8 -> c9 (uniform reporting): APPLY-DROP 36 -> 171, PHANTOM 6772 -> 6991, ORACLE-GAP 72 -> 53,
  ENUM-GAP 145 = 145. New baseline = `logs/mana_oracle/c9-off-{light,heavy}` (heavy was still running, chain9).
- v8 A/B (chain8b, sequential arms, 20 threads): confirm +5.6% CPU (EDF +56.9%, Jumbo +29.1%), net +14 (Maze +13);
  full +54.9% CPU, net +3. The v8 m4/m1 census arms were NOT run (chain8b stopped by me at 20:2x: superseded by v9 + memory
  pressure; only c8-off-light finished).
- Reuse ceiling (cmp5): CONFIRM: 94% of yes-trials have an identical later apply (trial 30.9 s, ~3/4 reusable);
  FULL: yes-trials only 22% of 525K trials, cost dominated by fail-fast "no" trials -> reuse cannot fix FULL's CPU.
- Maze's End confirm-mode loss (gi 4, seed 8910005, single game reproduces: m0 T5, m4 T6, m1 T6):
  * NOT the trial's billing (NOBILL=1 still T6); NOT the in-apply routing (gate on/off both T6).
  * Recovers when the budget is unlimited: m4 d5 b0 = T5, d8 b0 = T5; d8 b20 = T6. So budget-bound.
  * The T3 root menu is identical in m0 and m4 (MTG_PLAN_DUMP); the vetoes are inside the T3 search's T4 nodes:
    {Guild Summit, Maze's End act} -> "Maze's End (activation)" unpaid (x12); {Sylvan Scrying, Maze's End act} and
    {Maze act, Maze act} -> act "noTap" (PermAbilityDeadReason 2 = source untapped but not live). These look like TRUE
    phantoms (the applier itself does not realise them), so the open question is why removing them loses at b20:
    candidate mechanisms not yet tested -- (1) the phantom's realised board is not a state-dup of a surviving plan
    (e.g. the Summit gate-tap pin variant that survives differs), (2) budget allocation over a shorter menu,
    (3) the trial verdict memo (SpsCrossEnumMemo, salted) key missing something the trial reads (library: Scrying /
    Maze tutor targets) -> a stale verdict. Next test: MTG_PLAN_DUMP at the T4 node, and a trial with the memo bypassed.
- Uniform reporting changes nothing at flag off; in m4/m1 it changes verdicts (more vetoes, e.g. the noTap ones).

## Results that landed after the first write
- d8slow DONE (mtg.r10 = in-apply gate ON): 17 of 18 slower games recover at --depth 8 --budget-ms 0 in BOTH m4 and m1.
  NOT recovered: Maze's End gi 266 (seed 8910267, game-index 266): m0 T6, m4 T7, m1 T7 at d8 b0 -- the first case to
  root-cause (an unbudgeted loss is a verdict question, not a budget one; start with MTG_LINEPAYS_WALKS_TRACE on the
  diverging turn).
- chain9 DONE: c9-off-heavy census written (MISS=10284, ORACLE-GAP=0); no v8 heavy census exists to diff against.

- scen10 DONE (mtg.r11): 856/856 PASS in modes 0, 4 and 1.
- unit9 DONE (mtg-test.v9 = 7dbc97e60): mode 0: 1 FAIL -- test_mana_oracle.cpp:915 ("ENUM-GAP: a realisation that skipped
  a stale activation stands for the plan without it"): the test encodes the OLD blindness (Sliver Hive's TapForTokenPay
  skipped "without a drop"); with uniform reporting the realisation now carries the drop, so EnumGapVerdict returns ""
  instead of "ENUM-GAP". FIX FIRST (flag-off unit must be green): teach EnumGapVerdict that a realisation whose only
  losses are reported ACTIVATION drops stands for the plan without them (as the silent skip did), or update the
  expectation if the oracle should now call it APPLY-DROP -- decide by what the census should report.
  Mode 4: that + AA:3678 (expected: CONFIRM removes the phantom {Wild Growth, Living Wish}). Mode 1: 14 failing cases
  (v8 had 14): uniform reporting FIXED test_ramp_filter_c_feed:120; still failing: AA:3678, beasts_cards:3219,
  edf_pay_rescue:290, garth_lotus_crack (colour / Birds), generator_servant:501, jumbo_cactuar (hosts / u.count(30)),
  land_search_gaps:206-207, panglacial_ramp:653 (46 drops), payable_order:250, sac_fodder_menu:485, seq_free_attach
  :144/:208, storage_lands:1017, + the oracle test. Most read "a plan the test says must not be offered IS offered":
  FULL-mode phantom yes the trial still cannot see -- triage each with MTG_LINEPAYS_WALKS_TRACE.

## Running at handoff (all mine)
Nothing. (All jobs below finished.)
- (finished) chain9 (`$S/chain9.sh`, flag-off v9: ab off [done, identical] + census c9-off-light [done] + c9-off-heavy [running],
  12 threads, NOT under the big-run lock -- the coordinator asked: next big run MUST use
  `flock /workspaces/MagicDeckTester/build/scratch/line-payer/bigrun.lock`). Status `$S/chain9.status`, DONE `$S/chain9.DONE`.
- (finished) d8slow (`$S/d8slow.sh` via box_lane 2 slots, mtg.r10, 18 slower games of ab8.m4/m1 at d8 b0, modes 0/4/1) ->
  `$S/d8slow.m{0,4,1}.err` ([win] lines), DONE `$S/d8slow.DONE`. (First attempt failed: needed ignore_play_profile.)
- unit9 (`$S/unit9.sh` via box_lane 1 slot, mtg-test.v9, modes 0/4/1) -> `$S/unit9.m{0,4,1}.log`, DONE `$S/unit9.DONE`.
- scen10 (`$S/scen10.sh` via box_lane 2 slots, mtg.r11, 856 fixtures, modes 0/4/1) -> `$S/scen10.m*.log`, DONE `$S/scen10.DONE`.
- Compare census: `python3 $S/census_cmp.py <base flags.jsonl> <arm flags.jsonl>`; A/B: `python3 $S/cmp.py <off> <arm> --moved x.tsv`.

## What remains, in order
1. Read d8slow (every slower game must recover at d8 b0), unit9 (v8 had m4: 1 fail AA:3678 expected; m1: 14 fails --
   most are "offered a plan the test says must not be offered" = phantom yes in FULL, plus Garth Lotus crack colour,
   land_search_gaps rock_mana, Panglacial dropped==0 (46)), scen10.
2. Maze's End root cause (see above). The parent's rule: a trial that wrongly says unpayable is a soundness bug -- the
   trace says these vetoes are real drops, so prove or refute "phantom" with the T4-node dump.
3. CPU: CONFIRM reuse is worth ~3/4 of its excess (would bring EDF from +57% to ~+15%); FULL needs cheaper NO verdicts
   (reuse cannot help). Exact reuse design constraints are in the report. Decide with the parent whether to build it.
4. v10 A/B (off|m4, off|m1 CONCURRENT pairs at 10 threads, identical games -- see the trimmed-out pairs in git history of
   chain9 idea) + census m4/m1 vs c9-off, under the big-run lock.
5. Step 2.1 = `MTG_EF_ADMIT_ANY=1 MTG_LINEPAYS_WALKS=1` (the ef-admit path calls SubsetPayableSequential, which routes to
   the trial in mode 1/2; mode 4 cannot rescue). Census light vs c9-off-light; targets: Mirrorwing spell Treasure,
   Goblins Skirk (47 gaps).
6. Default stays OFF; adoption bar not met (Maze net +13 in confirm, EDF/Jumbo over +25% CPU, FULL +55%).

## Rulings (verbatim from my brief)
- Parent decisions: "Make the applier's activation drop reporting UNIFORM: every activation kind whose mana payment fails
  must report a drop ... Keep play unchanged by this step (report-only), verify byte-identity (digests) on a pooled sample,
  and note any census movement it causes (... the census baseline must be the new flag-off build)."
- "CPU: take the route of reusing the trial's result board for the search's later apply of the same plan (so the trial is
  nearly free), plus any other exact reuse. The kill criterion stays: any deck > +25% CPU at play settings means find an
  alternative. Measure CPU side by side (both arms at the same time, identical games)."
- "with uniform drop reporting, re-evaluate full mode (it is the target -- the payer as the only payability authority;
  confirm mode is only an intermediate) and triage its unit failures; then step 2.1 (MTG_EF_ADMIT_ANY pointed at the
  trial, 47 light-census gaps: Mirrorwing spell Treasure, Goblins Skirk)."
- Adoption bar: "many decks gain or neutral at play settings (paired A/B, MTG_PGO=0 both arms, one pooled batch per arm,
  held-out seeds); every slower game checked at --depth 8 --budget-ms 0; census gaps closed with few previously-correct
  verdicts broken; CPU within the kill line. If met, flip the default in a separate commit and delete the replaced walk
  code (delete, don't lever)."
- Rules: "The mana system NEVER adds branches"; no cast-order enumeration (order decider untouched); NC: no re-choice after
  hidden information; engine heuristic-free inside the search window. Builds/small runs via box_lane --slots 2; big runs
  under the big-run lock with nproc threads; never timeout; never pkill -f / pgrep -f; wait ~200 s after edits before
  building; never touch references/.
- Coordinator 21:xx: "Big runs must take the bigrun lock ... Wrap your next big run in flock ... Small jobs go through
  scripts/box_lane.sh --slots 2."
