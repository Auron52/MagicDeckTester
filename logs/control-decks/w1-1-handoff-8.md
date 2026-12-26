# W1-1 handoff 8 (agent #7 -> next), 2026-12-26

Branch **wip/ctl-w1**, worktree **/workspaces/MagicDeckTester/.claude/worktrees/control-w0**. Everything below is pushed
to origin/wip/ctl-w1, and NOTHING else is. Accept NO ground truth. Previous state: `logs/control-decks/w1-1-handoff-7.md`.
Items B, C, D there are unchanged and still owed.

## Done (item A, built and measured)
1. `27237512a` MTG_BP_DEV_SEQ_CHAIN (agent #6) built in burst w1itemA: build=0, units 5073/5073.
2. `ab117b483` **MTG_BP_DEV_SEQ_CHAIN_TT** (the handoff-7 fallback: a breakpoint-level transposition for site-4 chain
   occurrences). Built in the lane (`itemA/tt/build.sh`): build=0, units 5073/5073. Design and soundness argument are in
   the comment at `BpDevSeqChainTtOn()` (TurnSolver.cpp, about line 37465). The key is BuildDedupKey(state) + the plan's
   deviations before the chain's first step + the open chain levels' traits hashes + CurrentPlanTraitsHash() + every
   deferred/pending ApplyPlanDirect local. The walker folds the template (DevSeqOpen, `m_chain_tt`). Not keyed: under a
   level that owes trailing activations, or after pending_cont_acts / lo_pending grew in the chain; seeds carry no key.
   Census: `[dev-seq-chain-tt] opened= skipped(transposed)=` under MTG_DEV_SEQ_STATS.
3. `docs/design/generic-dig-gate.md` X-9 has a new "Option (c), built and measured" block with every number below
   (this handoff's commit).

## Results
* Fixtures: the 4 `fluctuator_drawn_land_*_d{3,8}_unbudgeted` PASS with CHAIN (TT on or off) and FAIL with CHAIN=0.
  The 2 budgeted fixtures pass either way. Scenario suite: 682/682 with CHAIN, and 682/682 with CHAIN+TT.
  (`itemA/scen/`, `itemA/tt/scen/`)
* Smoke s1001, mode 2: GT d3 3.4600 / d5 3.5257 / 2HG 3.4800 / d0 4.9760; mode 2 4.26 / 4.2171 / 4.1333 / 5.006;
  **mode 2 + CHAIN (TT identical digests): 4.2600 / 4.2171 / 4.1067** / d0 unaffected (depth 0). Units +20% / +26% /
  +42%. Paired vs GT, d3: 28 slower, 0 recovered. X-9 games 7/4/21 at d3 b100 = 6/5/6 with or without CHAIN (GT 3/3/4).
  (`itemA/meas/{fix,off}`, `itemA/tt/meas/{tt,off2}`, `itemA/b0g/`)
* **Backstop (b0, abandon 2M, s30001 20 g):** mode 2 WITHOUT CHAIN already abandons 3/40 (d3 gi4 s30005, d3 gi17
  s30018, d5 gi17 s30018; GT finished all 40). So **mode 2 alone already FAILS Fluctuator's regression backstop rows**.
  With CHAIN: 7 of the first 11 d5 games abandoned. `_ALL`: 12/20 d5. With CHAIN+TT: games 7/4/21 at d3 b0 all abandon
  (`itemA/b0g2/`: transposed 2,223,019, opened 1,258,166, cls4 dup end states 4.27M). Without CHAIN those three are 5/4/6
  at b0 (GT 3/3/4).
* Blowup shape (`itemA/shape/`, s30001 d5 gi0 to 400K units): 305,092 compound hand-outs, 942 fresh, prelen 4+ = 304,715.

## Still running (mine; the next agent reads them, no action needed unless stalled)
* `itemA/tt/meas/` (lane, 2 slots, started 14:45 UTC): the arms `tt` (CHAIN+TT) and `off2` (CHAIN=0) on the backstop
  rows. The smoke rows are already in. Marker `itemA/tt/meas/ALL.DONE`, per arm `<arm>/DONE`. The number to read is
  ABANDONED lines in `tt/batch.err` for fluctuator_bs_d3 / _d5. off2 must equal base (336261e8 / 7878ce7b); its d5
  already does.

## For the parent / USER
* **Do NOT integrate `27237512a` + `ab117b483` as they stand.** CHAIN defaults ON and makes Fluctuator's b0 backstop
  rows abandon far more often, while recovering nothing at smoke. Options: (i) flip MTG_BP_DEV_SEQ_CHAIN to default OFF
  and keep it as the documented completeness gap (a completeness defect stays open, which the USER must accept);
  (ii) build the chain as a memoised search node (a DFS over chain states with the value reused across prefixes),
  larger than item A; (iii) a permutation-canonical key for the transposition (merges hand/graveyard ORDER, which
  the order-exact key keeps apart). The residual is the engine's tie-breaks, like P5b-2's land-order fold, and it
  needs the USER's agreement. Unknown whether it gets under 2M.
* X-9 itself: option (c) as built is worse than (a) (same smoke, more units, worse backstop). Mode 2 already fails
  Fluctuator's backstop rows, which is new information for (a) as well. (b) mode 3 is byte-identical to GT on all 12
  of the 3 opted-in decks' smoke rows (agent #6).
* Known hard cap, untouched: `cycle_chain_depth >= 32`. The transposition can also prefer a slot whose occurrence index
  is higher (under the 64-bit scoped mask) than the skipped one's.

## Remaining, in order
A. Parent/USER decision above, then either flip the default, or design the node-based chain search.
   docs/design/generic-dig-gate.md is updated.
B, C, D: as in handoff 7 (D waits on X-9).

## Box notes
`scripts/box_lane.sh` is not executable: invoke with `bash scripts/box_lane.sh ...`. The lane was congested all day:
1-2 h admission waits. Single-TU TurnSolver.cpp relink + units in the lane (2 slots): about 1 h end to end.
Snapshotted binaries: `itemA/bin_base` (pre-fix), `itemA/bin_fix` (CHAIN), `itemA/bin_tt` (CHAIN+TT).
(itemA = /workspaces/MagicDeckTester/build/scratch/ctl-w1/itemA)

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

## Addendum 16:30 UTC (itemA/tt/meas, partial)
* off2 (CHAIN=0) FINISHED: every digest equal to itemA/meas/off (bs_d5 336261e8, bs_d3 7878ce7b, d0 5.0060 f0222f5e,
  smoke d3/d5/2HG). The transposition is inert with the chain rule off.
* tt (CHAIN+TT), bs_d5 in progress (about gi 17): 4 abandoned so far (gi 3, 4, 7, 16). CHAIN without TT abandoned
  7 of its first 11 (gi 0, 3, 4, 7, 8, 9, 10); off abandons 1 of 20 (gi 17). So TT roughly halves the d5 abandons but
  does not clear them. bs_d3 has not started. Marker `itemA/tt/meas/ALL.DONE`.
