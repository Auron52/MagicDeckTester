# Step 2.0 (LinePays walks) -- handoff 3 (2026-12-28 ~00:00 UTC)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/step2-walks`, branch `wip/step2-walks-20261227`, REBASED onto
origin/phase-1-2-deck-analyzer 4df8cc9d7 (batch 9, payer strands, landed 2026-12-27 ~23:10; clean rebase). Push only
this wip branch (`--force-with-lease`, it was rebased). NEVER push phase-1-2-deck-analyzer (subagents never push the
shared branch). Scratch `$S=/workspaces/MagicDeckTester/build/scratch/step2-walks`. Report:
`logs/step2/step2-walks-report.md`, section "Handoff 3".

## Done (commits; hashes after the rebase -- see `git log`)
- WIP commit "Step 2.0 WIP: cheap refusal ..." (rebased) + uncommitted at the time of writing: the act-scope shield in
  `LinePaysColourShort` and the trial-trace drop reasons (`MTG_LINEPAYS_WALKS_TRACE` now prints `why:` reasons, the
  probe's land and our untapped permanents before/after). Commit them with the next step.
- Item 3 (unit test_mana_oracle.cpp:915): `EnumGapPlan` (ManaOracle.cpp) -- when no full realisation exists and the
  engine's own apply of the plan pays every cast but drops activations, the plan less those activations (removed once
  each, by card name from the drop text) is judged instead; a gated-off reduced plan is an ENUM-GAP exactly when it is
  nowhere on the menu or in the enumeration. The test's expectation is unchanged (it should pass again). UNIT RUN NOT
  YET DONE (the 432-TU mtg-test rebuild after the rebase was stopped twice to free the lane; `$S/buildt12.*` chained).
- New diagnostics (all default off): `MTG_LINEPAYS_WALKS_NOMEMO`, `MTG_LINEPAYS_ACT_DROP_OK` (activation-only drops,
  including cast-sink "(activation)" names, answer yes), per-verdict trial time in the `MTG_LINEPAYS_WALKS_STATS` line,
  `MTG_LINEPAYS_CHEAP_NO` (1 refuse / 2 shadow with VIOLATION prints).
- Guild Summit pinned to N = 0 (decline) in the trial's probe plan (mana-maximal choice of a searched ETB axis).
- Binaries: `$S/mtg.b9` (= the landed batch 9 smoke binary, flag-off baseline), `$S/mtg.v10` (pre-rebase, diagnostics),
  `$S/mtg.v11` (rebased + cheap-no + Summit pin), `$S/mtg.v12` (v11 + trace reasons; built after this file).

## Findings
- gi 4 (Maze, s8910005, d5 b20): NOT a false no. All trials are inside rollouts (rnest=1) on `{X, Maze's End act}`
  subsets the applier really drops; NOMEMO, NOBILL, ACT_DROP_OK all still T6; recovers at d5/d8 b0 (meets the bar).
  Memo hypothesis refuted (the game-scoped key holds every library in full).
- gi 266 (Maze, s8910267, d8 b0, off T6 / m4 T7 / m1 T7): ROOT CAUSE FOUND. Divergence at T4; all 257 trials are on
  T6 boards inside the T4 search and all vetoed `{..., Maze's End act}` as "Maze's End's ability costs {3}; only 2 mana
  available" -- TRUE drops (6 mana for a 7-mana subset; the native yes is a phantom), but each phantom is a distinct
  payable cast line (the declared activation shapes Guild Summit's pay-first Gate count etc.), reproduced by no other
  plan. With activation-only drops answering yes (`MTG_LINEPAYS_ACT_DROP_OK=1`, v12) m4 and m1 both win T6.
  FIX COMMITTED (not yet built): `MTG_LINEPAYS_ACT_DROP_OK` DEFAULT ON (=0 strict veto). SHADOW (mode 3) = T6. The
  Summit N=0 pin alone did not change gi 266 (kept: an unpinned cast answers for one clone only).
- Cheap refusal shadow on gi 4 FULL: 43 of 74 routed calls refused, all 38 classed trials were fail-fast noes, 0
  violations. Census-deck shadow: `$S/cn1` (below).
- Route B (walks paying through the line payer per cast) = what the native walks already do since the line payer is
  unconditional; their unsoundness is the resolution model, not the payment. Not a candidate (report section).

## Measured since the draft
- IDENTITY: v11 flag-off == landed batch 9 on ident.json, 25/25 digests (`$S/cn1/{b9,v11}.dig`).
- Cheap-refusal shadow (FULL, v11, 51 census decks, 352 games): UNSOUND -- 3,201 violations (Concordant Crossroads
  haste dorks, Glittering Wish + Wild Growth, Birds / Pilgrim arrivals), and it would save only 17% of the fail-fast
  time. Fail-fast "no" trials are 75% of FULL's trial time (25.8 of 34.1 s; yes 6.0 s, act-only no 2.4 s). Keep
  `MTG_LINEPAYS_CHEAP_NO` default 0; the next design is RestBound with OBSERVED arrivals (report, last section).

## Running at handoff (all mine)
- Unit build `$S/buildt13.log` (DONE `$S/buildt13.DONE`), then CHAINED v13 build `$S/build13.log` -> `$S/mtg.v13`
  (DONE `$S/build13.DONE`). Nothing else. (cn1 big run finished: `$S/cn1/`.)
- After buildt13: run the oracle test file at mode 0 via
  `bash scripts/box_lane.sh --slots 1 -- build/Release/mtg-test -sf="*test_mana_oracle*"` (item 3 must pass), then
  modes 4/1 as in `$S/unit9.sh`. NOTE buildt13 links the v12 core (ACT_DROP_OK still off by default there).

## What remains, in order
1. v13 (= HEAD 097857c24: ACT_DROP_OK default on) is CHAINED after the unit build: `$S/build13.log`, binary copied to
   `$S/mtg.v13`, DONE `$S/build13.DONE` (never run two builds in this worktree's build dir at once). Re-check gi 266 (d8 b0) and gi 4 (d5 b20) in m4 and
   m1 (scripts `$S/g266/run9.sh`, `$S/g4/run.sh` -- point them at mtg.v13 and drop the ACT_DROP_OK env), then the 18
   d8slow games (`$S/d8slow.json`, `$S/d8slow.sh`, modes 0/4/1) -- every one must recover at d8 b0.
   NOTE the cheap-no shadow in cn1 runs v11 (strict veto): its VIOLATION count is still the right soundness check
   (the bound only refuses on a CAST-level shortfall), but its yes/no split moves with ACT_DROP_OK.
2. Unit: test_mana_oracle green at mode 0 (item 3), then triage the m4/m1 unit failures listed in handoff 2.
3. FULL's CPU: build the RestBound-with-observed-arrivals refusal (report, last section: carry the subset's
   resolutions unpaid, refuse only when the summed bill + arrival-aware split cannot be paid), shadow-verify it on
   `$S/censusdecks.json` (0 violations), and measure the fail-fast time it removes. Then decide FULL vs CONFIRM.
4. v11+ paired A/B (held-out seed, play settings, MTG_PGO=0 both arms, one pooled batch per arm, concurrent arms at
   nproc/2 threads each, under the big-run lock), CONFIRM and FULL(+cheap-no) vs off; census m4/m1 vs a NEW flag-off
   census baseline on the rebased tree (batch 9 changes the census; c9-off-* is pre-rebase).
5. Step 2.1 (`MTG_EF_ADMIT_ANY=1 MTG_LINEPAYS_WALKS=1`) if FULL is affordable.
6. Adoption bar (USER): many decks gain at play settings, every slower game recovers at d8 b0 (clear clairvoyance
   excepted, check with MTG_NC_SEARCH=1), CPU kill line +25% total (minimise, never justify by headroom). Default OFF.

## USER rulings (verbatim, from the brief)
- "The mana system NEVER adds branches." "best way to pay turn with plan X is not something that should add branches."
  "the search informs the mana system."
- NC: "We need to make the tricky payment decision before we reveal the new cards." "Importantly we cannot look at our
  actual future first." "Even if we are looking at possible futures ahead to do so." "Most cases we want to be solved
  without any extra search."
- Parent decisions: (1) no byte-exact trial/apply reuse; make FULL's "no" verdicts cheap with a sound early refusal,
  verified by a shadow comparison over the census decks; evaluate route B and pick the cheaper sound one. (2) Soundness
  first: root-cause gi 266 and gi 4 (memo hypothesis). (3) Unit test 915: make EnumGapVerdict treat activation-only
  drops as the plan without them (an ENUM-GAP), unless wrong. (4) Then the A/B, census, step 2.1.
- Box: ONE big run at a time under the bigrun lock; small jobs via `scripts/box_lane.sh --slots 2`; `free -g` first;
  `./build.sh` only (MTG_PGO=0, never pgo); no `timeout`, no pkill -f / pgrep -f, no rm -rf with variables, never touch
  references/; wait ~200 s after edits before building. Context: hand off past ~250K, never above 400K.
