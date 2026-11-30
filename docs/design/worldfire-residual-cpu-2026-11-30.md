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

The Worldfire mana-clean sample retains 14 APPLY-DROP-ORDER events per 2,000 games. The 14 unique `seed,T,main` events in `build/scratch/wf-fix/oracle5/ab.err` are not one swap: seeds 33000614, 33000900, 33001048, 33001368, 33001433 and 33001446 need Mystical or Personal Tutor before a draw; 33001227 and 33001295 need Ponder before Brainstorm; 33001151 and 33001952 reorder rituals; the others mix cantrips, rituals and suspend. A payable-order rescue needs to cover these without changing the user-owned cast ranks. The wider CPU premium of the shipped line levers also remains; this guard trims only its converter strand.

Source lead for the tutor cases: `PayableCastOrderCoreImpl` enters its ordinary order search only when it sees a funding producer or reveal-cost cast; a plain tutor plus cantrip does not enter through that scan. Whether the general sequential retry can safely admit and price this shape across a draw breakpoint remains to be checked on the exact seeds above.
