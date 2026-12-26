# W1-1 handoff 7 (agent #6 -> next), 2026-12-26

Branch **wip/ctl-w1**, worktree **/workspaces/MagicDeckTester/.claude/worktrees/control-w0**. Everything below is
pushed to origin/wip/ctl-w1 and NOTHING else is. Accept NO ground truth. Previous state: `logs/control-decks/w1-1-handoff-6.md`
(primary checkout) -- items B, C, D there are unchanged and still owed.

## Done
1. `27237512a` **E7 chain completeness, item A** (TurnSolver.cpp only, plus 4 scenario fixtures). Syntax-checked
   (`-fsyntax-only` rc=0); **NOT built, NOT measured yet.**
   - **Defect (confirmed by trace, `build/scratch/ctl-w1/e7scen/diag6/`).** MTG_BP_CONT_TRACE=3 on `cs_d3_b0` shows the
     first cycle's site-4 list `#0 land=Capital City:` (canon front: play the City, cycle nothing -> chain ends),
     `#1 land=Capital City: Forsake the Worldly`, ... The kill needs non-front choices at TWO consecutive chain
     occurrences (City + cycle, then Stinger + cycle); one deviation per apply cannot express it, so root 1 = no win at
     any budget and at b0 the PROVEN NO-WIN finish ends the turn. `MTG_BP_DEV_SEQ_ALL=1` on the old binary FINDS it at
     d3 b0 (46 units, `bp_choice=1@1 pre=[1]`, T3 win) -- the machinery expresses it, the shipped scope never offers it.
   - **Fix: `MTG_BP_DEV_SEQ_CHAIN` (static `BpDevSeqChainOn`, EnvOn default true; =0 only for A/B).** The site-4 occurrence
     that a TARGETED continuation's own cycle seed created is a SCOPED MTG_BP_DEV_SEQ occurrence (same shape as
     `BpDevSeqDropOn`/`BpDevSeqDeferredOn`: sets `g_bp_scoped_mask`, latent record in pass 1 so FullSearchLine's second
     pass runs). The walker opens a compound slot there keeping the variant's deviations, one deviation more = a later
     wave, priced via CanonWaveBillScope, never a gate.
     Bookkeeping in ApplyPlanDirect: `bp_targeted_out` (set in bp_searched_plan when `eligible && tape_by_plan<0 &&
     resolved`, cleared if the same object resolves untargeted), `chain_seed_targeted` (set in apply_continuation_plan's
     seed hook when `&cp == bp_targeted_out`, consumed at cycle_chain_step entry), `chain_step_scoped` (set right before
     cycle_chain_step's `bp_searched_plan(4, extra)`, consumed at bp_searched_plan's top whatever the site).
   - **Completeness argument (unlimited budget):** induction on the chain. A compound variant targeting occurrence k with
     ANY rank (rank 0 = canon front included) whose continuation cycles creates k+1 by a targeted seed, so k+1 is scoped
     in turn; every sequence of choices along a chain is some compound variant's line (a canon link is expressed as its
     targeted rank 0). Decks whose chains never leave the canon pay nothing.
   - Known remaining hard cap: `cycle_chain_depth >= 32` in cycle_chain_step (a chain longer than 32 steps is cut at any
     budget). Not touched; report it.
   - Fixtures: `test/scenarios/fluctuator_drawn_land_{casts,after}_stinger_d{3,8}_unbudgeted.json` (b0, env
     MTG_HAND_CYCLE_SEARCH=2). Expected: PASS with the fix, FAIL with MTG_BP_DEV_SEQ_CHAIN=0.

## The risk to check FIRST after the build
`_ALL` was rejected 2026-10-29 because Fluctuator's b0 backstop rows abandoned games at the 2,000,000-unit ceiling
(seeds 30009 / 30018, d3 and d5; `docs/design/bp-empty-arm-deferred-site.md` 6.1). The chain rule is a strict subset of
_ALL, but in a NO-WIN chain the compound walk can still be exponential (W^L along long Fluctuator chains), and
backstop rows abandoning = the regression tier FAILS. **Fallback if it explodes:** a breakpoint-level transposition for
site-4 chain occurrences (key = GameState at the occurrence + the enclosing continuation frames' residue: their pending
activations / plan traits), so compound slots are not reopened at a state already walked; the doc says a board-only key
is not provably complete. Bigger change; design it before coding. Do NOT fall back to weakening the PROVEN NO-WIN
proof alone (USER 2026-10-03: "No win found by search in d8 b0 means we should be done").

## Jobs / markers
- **Burst build (parent):** pid 1474782, 4th in queue; marker `build/scratch/duel/stage3_stack/burst_w1itemA.DONE`
  ("build=RC test=RC"; `burst_w1itemA.test.out` = mtg-test units). Never edit sources / rebase while it is queued.
- **Baseline probe (mine, may have been killed when agent #6 stopped):** `build/scratch/ctl-w1/itemA/bs1/run.sh` under
  `scripts/box_lane.sh --slots 2 --cap-gb 4`; binary = snapshot of the PRE-fix build `itemA/bin_base/mtg`; Fluctuator
  backstop rows s30001 d3/d5 b0 20 g abandon 2M, mode 2, arms `base` (MTG_BP_DEV_SEQ_ALL=0) and `all` (=1). Marker
  `itemA/bs1/ALL.DONE`; per-arm `bs1/<arm>/DONE`, `batch.out`, `batch.err`. If `bs1/lane.out` is empty and no
  box_lane process for it runs, relaunch: `bash scripts/box_lane.sh --slots 2 --cap-gb 4 -- bash .../itemA/bs1/run.sh`.
- **After the build:** `mkdir -p build/scratch/ctl-w1/itemA/bin_fix && cp <worktree>/build/Release/mtg .../bin_fix/mtg`,
  then in the lane:
  - `post_scen.sh` (1 slot): the 6 drawn-land fixtures fix vs CHAIN=0 (`itemA/scen/summary.txt`), FD + DEV_SEQ_STATS
    trace of the d3 b0 repro (`scen/trace_d3b0.txt`), whole scenario suite SCEN_JOBS=1 (`scen/suite.txt`). Marker
    `scen/DONE`.
  - `post_meas.sh` (2 slots): manifest `itemA/meas_manifest.json` = the 2 backstop rows + the 4 Fluctuator smoke rows
    (s1001: d0 1000 g b0; d3 50 g b10; d5 175 g b40; 2HG d5 75 g b40), mode 2, arms `fix` vs `off` (CHAIN=0), same
    binary, 1 thread each. Marker `itemA/meas/ALL.DONE`. Compare with GT (mode 0): d0 4.9760, d3 3.4600, d5 3.5257, 2HG
    d5 3.4800; mode 2 without fix: d0 5.006, d3 4.26, d5 4.2171, 2HG d5 4.1333. **The X-9 option (c) number is the
    `fix` arm vs those.** Backstop: units per game and any ABANDONED games, fix vs off vs bin_base `all`.
- Then (if the fix holds) the parent needs a full smoke M2 run fix vs `=0` (other cycling decks move: Cyclone, Wizards,
  Probe UW...) -- a smoke-sized job, ask the parent. Update `docs/design/generic-dig-gate.md` X-9 option (c) with the
  numbers (it currently says "unbuilt; cost unknown").

## Remaining, in order
A. finish item A as above (build, scenarios, backstop risk, Fluctuator smoke M2 fix numbers, X-9 doc).
B. `{"Wizards","Wizards"}` routing case in test_pirates_provider.cpp once `decks/Wizards` exists.
C. OWED perf report: slow Wizards duel turns (Merfolk B 3.7 h); ProbeUW Stompy near the RSS cap; slow ProbeUW__2
   goldfish (4.7 M units at b20); a longer b0 memory probe for the lazy fan (`lazyfan/mem_manifest.json`, run past the
   blowup turn).
D. Delete the MTG_HAND_CYCLE_SEARCH selector (keep the USER's pick) once X-9 is ruled; `g_hand_cycle_mode_test` is used
   in two tests. Do NOT delete before the ruling.

## Box notes
`scripts/box_lane.sh` is not executable: invoke with `bash scripts/box_lane.sh ...`. Never `timeout`; wait with
run_in_background waiters on markers.

## USER rulings (verbatim, binding)
- Legend rule (Wizards, Archmage of Echoes token copies): "Yeah, I think it's fine to just keep the card when you have a
  legend. I don't think there is any benefit to keeping the token in the deck." / "Technically that should probably be
  a provider prune rather than a forced decision, though, since it is possible some other deck could have a reason to
  keep the token." -> engine offers both; only WizardsProvider restricts to the card.
- No greedy pick inside the search window: heuristics live only in a DecisionProvider, only to restrict or order;
  "do nothing more" is always an option; a lossy prune needs data + the USER's agreement, so a NEW prune ships default
  OFF unless it is a sound fold.
- Q20 default (cycling): new decks are searched; E7 converts existing decks.
- USER 2026-09-29 generic dig ruling: "that would be mostly just when using clairvoyance. I believe a non-clairvoyant
  engine would not want to do so (or only very rarely)." and "We shouldn't cycle when we have a lot of useful things in
  hand", "It's mostly to find something useful when you have none."
- USER 2026-10-14 (Treasure Hunt): a dig prune is fine in the provider "if the deck desires it"; "the deck wants its
  dig"; and "dig-while-affordable is okay as a search prune in a provider heuristic if the deck desires it. It is not
  okay as greedy logic built into the search."
- Parent rulings: Q3 price shape done (ecec15e70); Q4 comment (8f2e3e650); Q2 unchanged; Q5/Q6 out of scope; Q1/X-9 =
  USER question, keep E7 droppable, selector default 2, measure, no GT accept.
- Parent brief for item A: fix the completeness defect regardless of how the USER rules X-9; prefer the structural fix
  (X-9 option (c)); weakening the proof alone is not enough, the proof must be sound.

## ADDENDUM: baseline probe finished (05:50 UTC), `build/scratch/ctl-w1/itemA/bs1/`
Pre-fix binary, mode 2, Fluctuator backstop s30001, 20 games/row, abandon 2M units:
- `base` (DEV_SEQ_ALL=0, i.e. E7 mode 2 as shipped on wip/ctl-w1): **already abandons 3 games**:
  - d5: 19 played, avg 4.2632, 3,640,375 units, 573 s; gi17 (seed 30018) abandoned.
  - d3: 18 played, avg 4.2222, 2,912,779 units, 286 s; gi4 (30005) and gi17 (30018) abandoned.

  So **E7 mode 2 by itself fails the Fluctuator unbudgeted backstop**. This is a new finding, independent of item A,
  and the parent/USER must hear it (it bears on X-9). GT for these rows is mode 0: d3 3.7000, d5 3.6500.
- `all` (DEV_SEQ_ALL=1): explodes. d5: 9 played, avg 3.6667, 3,765 s wall; abandoned gi3, gi4, gi7, gi8 (seeds 30004,
  30005, 30008, 30009) and more. d3: SLOW-GAME 207-415 s per game, gi10 abandoned. The arm was then terminated
  (rc=143) before d3 finished. 17 ABANDONED/SLOW lines in `all/batch.err`.

**Reading for item A:** the backstop row must be compared fix vs `off` (post_meas.sh does this). "off" already
abandons 3 games, so the bar is "the fix adds no abandoned game and no large unit rise". The explosion repros for
studying the transposition fallback are seeds 30018 / 30005 (base) and 30004 / 30008 / 30009 (_ALL).
