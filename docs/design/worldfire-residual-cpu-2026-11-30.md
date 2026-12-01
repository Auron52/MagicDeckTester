# Worldfire continuation walk CPU follow-up, 2026-11-30

The Worldfire line levers landed with the in-order amount bound, which removed most of the walk's CPU cost. The remaining held-out instruction premium was about 1.8% on Worldfire and 1.9% on Unpredictable Cyclone (`logs/wf-fix/cut4_results.txt` in the `wf-fix` worktree). This note records the next narrow cut.

## Change

When a later cast produces floating mana, `LineSeqRestAmountBound` can use its residual-colour proof if every possible payment of the current bill must tap each live mana converter. It checks that by removing each converter from the board's sound mana upper bound; if any payment might leave a converter untapped, the previous summed-bill fallback still runs. `MTG_LINE_KEEP_SEQ_WALK_CONV_GATE=0` restores the old converter fallback.

The focused test uses Seething Song into Brainstorm on Steam Vents, Cascade Bluffs, and Island. Song needs all three sources, so the Bluffs cannot convert the Song's later red float into blue. Adding a second Island makes a payment that leaves Bluffs up possible, and the fallback stays in force.

## Measurements

Release unit suite: 4,408 cases and 3,761,820 assertions passed. Focused `Worldfire cont line*`: 7 cases, 421 assertions passed.
Release smoke tier: 263/263 configurations and 82,212 games passed; no changed game or play digest.

Direct guard A/B on the final Release binary, the same game indices and all Worldfire line levers on (`build/scratch/wf-residual/c4_gate` vs `c4_baseline`, `instructions:u`, one thread per job):

| Deck | Games | Guard on | Guard off | Instruction change | Play digest |
| --- | ---: | ---: | ---: | ---: | --- |
| Worldfire | 100 | 311,247,835,192 | 311,244,562,728 | +0.001% | identical in all four jobs |
| Unpredictable Cyclone | 50 | 497,753,187,177 | 499,834,356,010 | -0.416% | identical in both jobs |

The guard cuts a real Cyclone strand, but the Worldfire sample has almost no converter-shaped calls. The earlier diagnostic binary with the whole line suite on versus off still showed about +1.6% Worldfire and +1.4% Cyclone instructions on these short blocks (`build/scratch/wf-residual/c2`); those are remaining costs, not this guard's direct effect. A trial that skipped a scratch-board copy was removed from the final source because it did not cut the cost.

An attempted full smoke/regression run was stopped after four Five Colour play differences appeared. Exact replays of those four games were identical with this guard on and off, and identical on the clean-source Release and PGO binaries from `.claude/worktrees/overnight-1130`; the committed regression GT differs from all four. The difference is in the baseline, not this patch. The scratch-board-copy trial was removed as it had no measurable Worldfire benefit. Its removal also left those four replays unchanged.

## Still open

### 2026-12-01: tutor-before-draw searched plan variant

`MTG_TOP_TUTOR_DRAW_ORDER` defaults on and keeps both draw-then-tutor and tutor-then-draw searched plans whenever a tutor-to-top shares a plan with a cantrip. The plan signature records the relative order of every tutor and draw so deduplication retains the variants. `=0` restores the old plan set. No user-owned cast rank changed. The Worldfire unit test checks that both orders are enumerated for Mystical Tutor plus Brainstorm and Personal Tutor plus Ponder.

The original six tutor oracle seeds were replayed on the final Release binary. Five clear their APPLY-DROP-ORDER event (33000614, 33000900, 33001368, 33001433, 33001446). Seed 33001048 still reports two events, but its printed plan is `{Ponder, Personal Tutor}` while the alleged dropped action is `Seething Song`, which is absent from that plan. Investigate the oracle/apply reporting path before treating those two as a remaining payable-order defect.

Full Release units pass (4,409 cases, 3,761,872 assertions). Full smoke: 261/263 configurations unchanged; only Worldfire and Worldfire 2HG moved, with one slower searched game (gi38 T4 to T5) that recovers at 4x, 16x and depth 8/unlimited budget, and five same-turn play changes. Full regression: 417/421 unchanged; only Worldfire and 2HG moved, with two faster games (gi4 T6 to T3, gi57 T6 to T4), zero slower, and nine same-turn play changes. Viewer references, suboptimal references, scenarios and `check_gt_logs.py` pass. Smoke and regression Worldfire GT were accepted together with the code; overnight GT remains for the periodic run.

Fresh shipped-play A/B (`build/scratch/wf-residual/tutor_heldout.json`, same final binary with flag off/on): Worldfire 2,000 games has 35 faster, 13 slower, net 23 fewer win turns, with search units +2.9%; Worldfire 2HG 500 games has 8 faster, 8 slower, net 1 extra win turn, with search units +4.2%. Every one of the 21 slower games recovers to the baseline result at depth 8/unlimited budget (`tutor_heldout_slower_d8b0.json`). A paired 50-game no-tutor Cyclone perf sample is play- and unit-identical; the signature check alone costs +0.009% instructions (498,723,541,720 off, 498,769,188,166 on).

Other Worldfire order cases remain. Seeds 33001227 and 33001295 need Ponder before Brainstorm; 33001151 and 33001952 reorder rituals; the others mix cantrips, rituals and suspend. A payable-order rescue needs to cover these without changing the user-owned cast ranks. The wider CPU premium of the shipped line levers also remains; the converter-spent guard trims only its converter strand.

Source lead for the remaining cases: `PayableCastOrderCoreImpl` enters its ordinary order search only when it sees a funding producer or reveal-cost cast. The tutor fix keeps two searched plans across the draw breakpoint; other cantrip and ritual permutations need their own sound, bounded search path or apply-order rescue.
