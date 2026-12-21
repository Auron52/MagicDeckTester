# One applier, step 3 (fourth part, 3g): `cont` phases re-gated onto the applier; two fresh-plan repros

Branch `wip/one-applier-20261221`. Release (`MTG_PGO=0`), `MTG_RSS_CAP_GB=30`, full `test/regression.sh --smoke` via
`build/scratch/one-applier/chain-s3d.sh s4a` (lever OFF with census + post-apply oracle, then lever ON with post-apply
oracle + `MTG_FD_ORACLE`). Scratch: `/workspaces/MagicDeckTester/build/scratch/one-applier/` (`smoke-s4a-{off,on}.log`,
`wins-s4a-{off,on}`, `s4a-off-census.jsonl`, `s4a-{off,on}-pa.jsonl`, repros under `rp/`). PARTIAL report: written at
the 250K handoff (see `step3-handoff.md`).

## Commit

| commit | what |
|---|---|
| (this commit) | `apply-cont`: a searched (committed or fresh) plan whose apply reaches a dig / self-return / cycling step goes to the applier (AIEngine.cpp `one_applier_verdict`), with the comment naming why the executor does not continue there. Report, `step3g-*` evidence. |

## Smoke, both ways (binary = this commit's source)

| run | lever | result |
|---|---|---|
| s4a-OFF | OFF + census | **ALL PASS 311/311, "no searched-depth slowdowns or play changes"** (makespan 11m58s) |
| s4a-ON | ON | 71 configs changed (240 pass); searched **450 play-changed, 0 slower, 4 faster**; scenarios pass |

Faster searched: buyback d5 gi 16 (unwon -> T8; the Sprout Swarm buyback recast, also seen in s3e), niv d5 gi 81,
shades d3 gi 42, th2hg d5 gi 47 (the three from s3f, causes in report 3).

## Why the executor does not continue at these occurrences (task 1)

3,139 searched first-entry phases (census `apply-cont`): almost all are committed lines whose apply reaches a site-10
(put-in-hand / hand-entry) occurrence that the applier resolves with `BpUnbranchedCanon` (`lr 10:c`), plus 43 buyback
fresh phases (`10:r`, the live re-solve hook) and a few extraturns / th / fluctuator dig phases. 2,795 are fingerprint
equal; 344 differ: breaching 239 (which copy), extraturns 89, buyback 14, th 2.

- **Committed lines.** The executor's end-of-main hand-entry route (`section_fallback`) is gated on
  `!fd_plan_committed`, and a cast-armed occurrence (`put_in_hand_armed`) takes `replay_segment()`, which is empty for a
  hand entry the search's world never had (a Horn of Greed / Howling Mine draw, a cascade or Breaching Dragonstorm
  self-bounce on a different library). The executor's own COMMITTED-LINE MIRROR (`resolve_draw_breakpoint`:
  `BpUnbranchedCanon` at every untargeted occurrence, USER 2026-10-03 "We should not search again") is never reached
  there. Worse, at a cast-armed occurrence on a committed line the executor gathers the plan's remaining casts as
  "leftovers" for the recorded segment and breaks (`bp_trunc_exec`); with an empty segment those PLANNED casts are
  dropped. Repro extraturns d5 gi 72 T5 (seq 13): plan `Time Warp + Horn of Greed + Howling Mine`; the executor casts
  Time Warp and Howling Mine, ends with Horn of Greed in hand and {U}{U}{U} floating; the applier casts Time Warp,
  Howling Mine, Walk the Aeons (canon) and Horn of Greed. Both win T5. So the executor is the drift here, not the
  applier; no rules difference.
- **Fresh lines (buyback Sprout Swarm).** A buyback self-return is the same card number that was in hand when the
  section opened, so `SectionHandGainedACard` sees no gain and the executor does not re-solve; the search's applier
  arms site 10 on the return, and the live hook re-solves (recasts Sprout Swarm with buyback). Executor drift again.
- **Breaching which copy.** The long cascade / self-bounce chain ends with the same cards, identical copies swapped
  (e.g. Boarding Party #5 vs #8); the executor also logs extra cascade reveals that find nothing. Kind 1.

Decision taken (no rule required otherwise): the applier, which is the scored policy, takes these phases. Not ported:
an executor-matching "play nothing at an unrecorded hand entry" rule, because the executor's behaviour there loses
planned casts and the measurement shows 0 slower games without it.

## s4a lever-ON moved searched games (450), by class (`step3g-moves-lever-on.txt`)

| class | games | kind |
|---|---:|---|
| which identical copy (breaching / breaching2hg, the new `apply-cont` share) | 195 | 1 |
| log only, both won (alchemist post-win hand entry; 3c class) | 92 | L |
| hidden state (graveyard / hand / staged) | 39+13+7+6+4+2+1 | H |
| applier cast beyond the plan after a mid-phase draw / return (extraturns canon, buyback recast) [nobp] | 30 | 1 |
| log only, state equal | 23 | L |
| executor re-solved at a breakpoint (buyback Karoo; snow) | 10 | 1 |
| searched bp_choice re-derived outside the solve context | 8 | 4 |
| breakpoint plan, both greedy, continuation differs | 6 | 1 |
| recorded continuation replayed by executor, re-derived | 5 | 4 |
| **executor left a planned cast in hand** (extraturns gi 38 Extraplanar Lens, the leftovers drop above) | 4 | 3 |
| different card discarded / milled | 2 | 1 |
| depletion land at 0 counters (breaching2hg gi 42 Gemstone Mine) | 1 | 3 |
| applier cast beyond the plan [bp] (bruna gi 100) | 1 | 1 |
| **other**: breaching d5 gi 118 T3 (copy swap of Maelstrom Wanderer / Breaching Dragonstorm, plus a Ferrous Lake on the executor's battlefield vs a Gemstone Mine in the applier's graveyard) | 1 | ? |

The one "other" game is not yet root-caused (likely the copy swap plus the depletion-land class, both known); it did
not move the game's win turn. It is the only unexplained move.

## Payment findings (`step3g-pa-compare.txt`)

OFF: DOMINATED 965 / END-FLOAT 24,345 / UNPAYABLE 3,771. ON: 963 / 24,151 / 3,788.
- **Unmoved games: 0** among the 311 configs. The one scenario record remains, `seed=1 T3 m1 END-FLOAT +1 g1` (job
  "-"): a pays-180 apply where the lever-OFF executor's pays-178 record floats `*1`. Not yet named: a per-scenario
  runner (`build/scratch/one-applier/scen_pa.sh <tag>`, every scenario with its own PA file) is written but was not run
  at the handoff; running it and grepping for `"pays":180` names the scenario.
- **Moved games:** UNPAYABLE 17, all alchemist / alchemist2hg (the oracle's untapper gap, same class as 3c-3f);
  DOMINATED 1 (extraturns d0 seed 1283, d0 second-pass class); END-FLOAT 287 (moved buyback / hinata / cyclone /
  alchemist games).

## Fresh-plan repros (task 2)

- **mirrorwing d5 gi 15 T7** (plan `(defer) + Oracle's Restoration + Ancestral Anger`): executor casts both, draws
  Sandstone Needle, and plays NO land on T7 (neither main); it plays the Needle on T8. The applier plays it on T7 and
  casts Frontline Heroism + Fortifying Draught on T8. Both games unwon. Cause: Ancestral Anger is a `solo_target_trick`
  draw (site 5 in the applier); in the executor it is neither `is_draw_engine` nor `acq_deferred` nor
  `put_in_hand_armed` (param-keyed), and `note_draw_engine` sets `cast_draw_engine`, which blocks the end-of-main
  `section_fallback` re-solve. On a fresh plan nothing then decides the `(defer)` drop. Rules (mtg-rules skill, land
  drops): playing a land is a permission, so skipping it is legal, and the unused drop is lost at the untap step. So
  this is an executor PLAY defect, not a rules violation. **The applier is right** (it realises the scored deferral).
  hinata d5 gi 45 T6 (Gamble): the executor plays Izzet Boilerworks in main 2 instead, timing only.
- **buyback d5 gi 6 T2** (plan `land=Simic Growth Chamber + Brainstorm`): both re-solve after Brainstorm. The executor
  plays Breeding Pool #9 (shock, 2 life) and keeps the Chamber, then casts Birds in main 2; the applier plays the
  reserved Chamber (bounce Breeding Pool #10) and discards a Pool at cleanup. Both unwon. The applier keeps the Karoo
  reservation (`bp_play_searched_land`'s karoo lockstep) and plays the land the plan was scored with; the executor
  loses the reservation somewhere between the re-solve and `exec_play_deferred_karoo` (the re-solve-land branch has
  the same karoo guard, so it is another route; not traced yet: needs a trace build). Verdict so far: the applier
  matches the scored plan; neither is a rules issue.

## Estimate

`apply-cont` cost about half a day. The executor now keeps only `rec-miss` (7), the tail, `pinned` (3) and d0's
breakpoint / cont phases on searched play. Remaining refactor estimate unchanged at roughly 10-15 days, mostly d0
(second-pass replacement, d0 breakpoint phases) and step 4 (deletion).

## What remains, in order

1. Root-cause breaching d5 gi 118 (the single unexplained move) from a repro (`build/scratch/one-applier/replog.sh`).
2. Name the END-FLOAT scenario (`scen_pa.sh`), and trace the executor's Karoo loss in buyback d5 gi 6 T2.
3. Step-1 log leftovers (Niv draw loop, hoisted equips, typecycling) as their phases reach the lever.
4. d0 breakpoint phases; NOT unless asked: d0 second-pass replacement, Cyclone / Fluctuator / Treefolk cycling ports.
