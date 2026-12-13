# Orchard recovery -- handoff 8 (Claude, 2026-12-13 ~17:30 UTC)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/orchard-recover-claude`, branch `wip/orchard-recover-claude`.
Scratch `S=/workspaces/MagicDeckTester/build/scratch/claude-orchard`, `C=$S/census`. Full detail: doc
`docs/design/orchard-deck-slowdown-recovery.md`, section "Session 8".

## Done this session (all pushed to wip/orchard-recover-claude)

| commit | what |
|---|---|
| 7cc8eced6 | MTG_SEARCH_ORCHARD_FLAT_FOLD default OFF + Session 7 doc correction |
| 72f896d43 | WIP b16: VERIFY board matching, wild fold (later deleted), doc draft |
| 27234afee | MTG_GREEDY_ORCHARD_PROMOTE DEFAULT OFF (held-out Hinata d0 31 slower / 18 faster with it on) |
| daceb7824 | unit tests re-expressed (state-fold test with NON-interchangeable Orchards; joint-ranking notes PROMOTE off) |
| 0f74a6838 | doc: chain_i held-out table, greedy-only stays general, gi350 re-trace |
| 95fade4de | DELETE the wild (per-colour) fold and the searched flat fold; symmetry VERIFY matches equal post-prefix boards |
| 181712228 | HeuristicArm: SEARCH_ORCHARD_FLAT_FOLD slot deleted; PROMOTE comment DEFAULT OFF |
| ca9313653, 9172d1c79 | doc: b17 tier, PROMOTE/g13, census, d8 b0 table |

Binaries: `$S/mtg-b17` (95fade4de src), `$S/mtg-b18` + `$S/mtg-test-b18` (181712228 = HEAD src; same play as b17).

## Measurements (b17/b18 = shipped config of this branch)

* Unit suite b18: 4,905 / 4,905 PASS. (unit15's two failures: 3975 was stale under PROMOTE ON, now OFF; 4205 stale
  because the symmetry fold already removes identical Orchards' transposition -- re-expressed with non-interchangeable
  Orchards. unit16's 4 failures at test_rfx_pipeline.cpp:3777-3790 were the wild fold's real defect; fold deleted.)
* VERIFY b17/b18: symmetry 0 / 145,210 (Hinata census), 0 / 13,415 (Stuffy).
* Wild fold VERIFY (b16, before deletion): Hinata wild_lost 248, wild_extra 7,643; Stuffy 0/0; CG+Coin 0/0. Cause: the
  payer's plain drain spends a wild unit on the first uncovered pip in fixed WUBRG order, not where the face menu put it.
* Searched flat fold VERIFY (b16): genuine misses (Soulfire own_targets=1 after one 13R tap not offered by the prefix
  walk on the equal board) -> deleted. OWED completeness item: why the prefix walk's tail menu omits own_targets=1.
* Tier b17 vs pre-Coin (hs_tier.json, 32 threads, cap 18 GB, 2,355 s): Hinata d0 41/19 net +22; Hinata searched 19/10
  net +9; Stuffy d0 2/8 net -6; Stuffy searched 2/0 net +2. (b15: Hinata d0 +19, searched +5; the difference is
  PROMOTE off: g13 T5 with it, T6 without.)
* Census (units / searched subsets / greedy subsets / CPU s): Hinata pre-Coin 1.34M/0.54M/1.20M/100; b15
  1.62M/1.34M/3.20M/137; b18 2.07M/1.06M/3.17M/203. Stuffy pre-Coin 215K/95K/117K/7.4; b18 341K/132K/173K/17.3.
  No-extra-branches target NOT met.
* d8 b0: every searched slower game so far reaches pre-Coin turn or better (table in doc). Pending: reg d3 s2002 g23
  (pre 5) and smoke d5 g46 (pre 5; not slower on b17).
* Held-out A/B (chain_i, b15): see doc table. FLAT_FOLD greedy and FILTER_EXACT_FEED clean (ON); PROMOTE not (OFF);
  greedy-only general (Stuffy ngo 0/0, g56 T4 both ways at d8 b0).

## Running jobs (mine)

* PID 3568490: `$S/mtg-b16 --batch $S/val/d8b0_b16.json` (MTG_ORCHARD_WILD_FOLD=0, holds build/scratch/claude_box.lock);
  out `$S/d8b0_16/out.txt`, marker `$S/d8b0_16/STATUS` gets `DONE`. 20/21 done; smoke d5 g46 left.
* PID 3596487 (lane, box_lane 3593345): `$S/mtg-b17 --batch $S/val/new_d8b0.json`; out `$S/val/new_d8b0.out`. 2/3 done;
  reg d3 s2002 g23 left.

## What remains, in order

1. Read the two pending d8 b0 results; update the doc's d8 b0 line.
2. Hinata d0 residual (+22 vs pre-Coin, 41 slower): not justified losses (the USER: no logical reason for Hinata/Stuffy
   to be slower). gi350 example: greedy casts Preordain + Ornithopter where pre-Coin cast Spasm + Crackle; 11 levers
   off one at a time all T6. Root-cause the d0 greedy choice. Idea to measure (held-out, never adopt unmeasured):
   PROMOTE scoped to the beyond-horizon playout only (held-out: it helps searched +2/-1, hurts d0 -13).
3. Searched Hinata net +9 vs pre-Coin: all recover at d8 b0 (budget class), but the adoption bar also needs each deck's
   aggregate net <= 0 -> not met for Hinata.
4. Branching: searched subsets ~2x, greedy ~2.6x pre-Coin. Every extra fold tried was lossy by VERIFY. Remaining space
   is face x Orchard x level of genuine pre-tap options.
5. Owed: prefix walk omits Soulfire own_targets=1 after a pre-tap (completeness).
6. Coordination with wip/cg-orchard-claude: its MTG_ORCHARD_TWIN_FOLD (6e377158e) folds twin Orchards in the walk with
   the same OrchardsInterchangeable test as this branch's MTG_ORCHARD_PREFIX_SYMMETRY_FOLD -> when both land keep ONE
   (theirs covers both routes; composing them is sound but redundant). Their OrchardTapFloatsAnyColour (57b81e3b0) is
   the same mechanism as the deleted wild fold: provider opt-in; Hinata must NOT opt in (wild_lost 248). CG+Coin read
   0/0 on this branch's check 3, which supports their opt-in for CG only.
7. Remove scratch worktree `.claude/worktrees/orchard-verify-claude` via `scripts/safe_worktree_remove.sh` after
   `python3 scripts/check_references_safe.py`.

## Parent rulings (carried)

1. Greedy-only changes move order only: keep default ON; scope only if valid only for Hinata.
2. FLAT_FOLD / PROMOTE / FILTER_EXACT_FEED clean only if net <= 0 on held-out seeds for EVERY deck that moves.
3. Filter-land payer: A/B per filter deck; do not accept GT.
4. Branching is the USER's central test; each fold default ON with VERIFY, unit test, census.
5. Then d8 b0, justified losses, unit tests. CG d0 belongs to the CG agent.
6. (this session) The tier is the ONE big process: full threads (nproc), MTG_RSS_CAP_GB=18; lane jobs wait for it.
7. (this session) Reuse wip/cg-orchard-claude's OrchardTapFloatsAnyColour rather than a second implementation; make the
   twin fold and the symmetry fold compose; never edit that branch's worktree.

## Open USER questions (surface, do not block)

* Defaults of MTG_HINATA_ORCHARD_HOLD_EVAL, MTG_HINATA_ORCHARD_READER_GATE, MTG_HINATA_ORCHARD_READER_FOLD,
  MTG_STUFFY_ORCHARD_READER_FOLD, MTG_STUFFY_ORCHARD_CHAIN_CREDIT, MTG_ORCHARD_HOLD_EVAL_GREEDY_ONLY.
* MTG_FILTER_EXACT_FEED moves filter-deck play (held-out clean: Hinata/Morph/TH +1 each, others 0).
* Delete MTG_GREEDY_ORCHARD_PROMOTE (now OFF), or measure a playout-only scope?
* Budget-only recoveries (all searched slower games recover only at d8 b0).

## USER rulings (verbatim, carried)

- "We should not be accepting Hinata and Stuffy being slower..."
- "There is no logical reason for them to be slower. For creature giving we need to go through the results in detail
  as well as I don't want it to be slower except where it specifically required the creature generated before the
  upkeep in the original. (there was no way to get 3 creatures for the opponent before that)"
- "Maybe the better way for Creature Giving would be to do an incremental change to the original to make it the
  beginning of the main phase."
- "And then work from there to change it to the final result."
- "That way the change should show no slowdown when going from beginning of main -> on tap and we can isolate the
  justified losses."
- "I don't think we should see any changes like that from Stuffy or Hinata, though. Let me know if you see anything
  different and we can discuss further."
- "I think this is still fine because: If we need the mana in main 1 we create the token then. If we don't we create it
  at the beginning of main 2, since all of our sweepers (that care about opponent creatures) are cast there."
- "Yes, but if that is the case it is still a defect. It means we aren't properly ordering those things. The token
  should be created before we cast and pay for the costs."
- "If the spells were instants it would be possible to cast in response to the trigger, but magic doesn't allow
  sorceries to be cast before the trigger goes off and the creature is present. So it is actually an invalid line."
- "(to pay the higher cost for Blasphemous Act)"
- "Okay, nevermind, you are right that it can be tapped to pay and end up with the sorcery cast under the trigger.
  However, it is also correct that we wouldn't choose that as it simply wastes mana."
- "+1 is not neutral. 0 is neutral."
- 2026-12-13: "Possibly, but we should still tap orchards before the end of turn when goldfishing with these decks."
- 2026-12-13: "That's a maybe from me. Ideally these changes don't require extra branches, so I'm a bit dubious. A
  small amount of extra CPU is likely expected, though."
- Brief: target NO extra branches vs pre-Coin; budget-only recoveries are not an acceptable end state; a d0 game is
  justified only if no legal ordering reaches the pre-Coin outcome (list with proof). Adoption bar: every slower game
  recovers at d8 b0 AND each deck's aggregate is net <= 0 vs pre-Coin.
- Parent brief: mana floated from a pre-cast Orchard tap stays in the pool through the phase, and the Orchard makes any
  colour.

## Standing rules

No timeouts; one big process under `build/scratch/claude_box.lock` (the tier at nproc threads, cap 18), small work via
`scripts/box_lane.sh --slots <=2`; MTG_RSS_CAP_GB <= 20; pooled batches; no greedy in the search window; "do nothing"
always offered; sound folds default ON, lossy OFF until A/B; never accept GT; never push phase-1-2-deck-analyzer, push
only wip/orchard-recover-claude; never json.dumps cards.json; never touch Codex PID 2688203 or Coin launchers 2760531
2761584 2775190 2805337; rebase only; rebuild mtg-test before trusting unit results; never edit src while a lane build of
this worktree compiles; never edit wip/cg-orchard-claude's worktree; hand off at ~250K context (never above 400K).
