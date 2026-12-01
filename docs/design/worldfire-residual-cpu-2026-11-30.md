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

The original six tutor oracle seeds were replayed on the final Release binary. Five clear their APPLY-DROP-ORDER event (33000614, 33000900, 33001368, 33001433, 33001446). Seed 33001048 initially reported two events: the printed base plan is `{Ponder, Personal Tutor}` and the dropped Seething Song comes from a later breakpoint continuation. A level-3 oracle trace showed the alleged rescuing order pays `{U}` for Brainstorm as its third payment, while Song costs `{2}{R}`. Brainstorm puts the root-hand Song into the library, and `LeftHand` counts that move as hand use. The oracle now requires a dropped root-hand cast to leave both hand and library before treating a realisation as a rescue. On the rebuilt Release binary, those two reports move from APPLY-DROP-ORDER to CONTINUATION-DIFFERS; the other four residual order seeds retain their seven events. This changes only oracle verdicts, not play.

Full Release units pass (4,409 cases, 3,761,872 assertions). Full smoke: 261/263 configurations unchanged; only Worldfire and Worldfire 2HG moved, with one slower searched game (gi38 T4 to T5) that recovers at 4x, 16x and depth 8/unlimited budget, and five same-turn play changes. Full regression: 417/421 unchanged; only Worldfire and 2HG moved, with two faster games (gi4 T6 to T3, gi57 T6 to T4), zero slower, and nine same-turn play changes. Viewer references, suboptimal references, scenarios and `check_gt_logs.py` pass. Smoke and regression Worldfire GT were accepted together with the code; overnight GT remains for the periodic run.

Fresh shipped-play A/B (`build/scratch/wf-residual/tutor_heldout.json`, same final binary with flag off/on): Worldfire 2,000 games has 35 faster, 13 slower, net 23 fewer win turns, with search units +2.9%; Worldfire 2HG 500 games has 8 faster, 8 slower, net 1 extra win turn, with search units +4.2%. Every one of the 21 slower games recovers to the baseline result at depth 8/unlimited budget (`tutor_heldout_slower_d8b0.json`). A paired 50-game no-tutor Cyclone perf sample is play- and unit-identical; the signature check alone costs +0.009% instructions (498,723,541,720 off, 498,769,188,166 on).

Other Worldfire order cases remain. Seeds 33001227 and 33001295 need Ponder before Brainstorm; 33001151 and 33001952 reorder rituals; the others mix cantrips, rituals and suspend. A payable-order rescue needs to cover these without changing the user-owned cast ranks. The wider CPU premium of the shipped line levers also remains; the converter-spent guard trims only its converter strand.

### 2026-12-01: Ponder-before-Brainstorm searched-variant trial (not shipped)

A searched plan variant swapped only Ponder/Brainstorm slots, retaining the original plan and every tutor, ritual and suspend position. It cleared the six APPLY-DROP-ORDER events on seeds 33001227 and 33001295; the four-seed oracle replay fell from seven events to the one Seething Song/Irencrag Feat event on 33001952. The focused unit and all 4,410 unit cases passed. On the fresh 2,000-game standard Worldfire A/B (`build/scratch/wf-residual/ponder_heldout_*.out`), it had four faster and four slower games, net **one extra win turn**, and +1.2% search units (60,073,814 to 60,799,333). The 500-game 2HG arm had no win-turn changes. All four slower standard games recovered the baseline turn and play digest at depth 8/unlimited budget (`ponder_slower_d8_*.out`). This misses the no-worse-per-deck shipped-play bar, so the trial code was removed. A lower-cost order rescue is still needed.

### 2026-12-01: cast-cap ritual before draw trial (not shipped)

The remaining seed 33001952 is a real drop. The combined `MTG_TAPDBG` and `MTG_DBG_MULTI` trace (`ritual_combo_diag.err`) shows Brainstorm cast first and put Irencrag Feat back; Seething Song then casts, and the planned Feat has `hand=0->0`. A searched order that rotates an ordinary ritual before the cast-cap ritual, marks the plan `searched_order`, and puts both before Brainstorm clears that oracle event (7 to 6 APPLY-DROP-ORDER events in the same four-seed replay). The focused unit and all 4,410 unit cases passed.

The 2,000-game standard Worldfire held-out A/B (`cap_heldout_*.out`) had zero faster and one slower game, net one extra win turn; the 500-game 2HG arm also had zero faster and one slower, net one extra turn. Search units rose from 60,073,814 to 60,385,740 (+0.5%). This misses the no-worse-per-deck bar in both shapes, so the trial code was removed. The next rescue should make the payable plan's realisation match its chosen order without adding a searched branch to every matching subset.

The promising next seam is Brainstorm's put-back choice, not another cast permutation. `ResolvePutBackFromHand` in `src/core/SpellEffects.h` is shared by executor and rollout. For an unpinned default put-back, a plan could reserve the exact `Card::m_number` of a hand card it still intends to cast; if rank zero would put a reserved copy back, choose the first provider-ranked put-back candidate that leaves those copies in hand. This would preserve the provider's ranking among legal choices and add no searched plan. Capture numbers from `Action::hand_index` before the plan mutates the hand, scope them through both `ApplyPlanDirect` and `AIEngine::TakeTurn`, and leave explicit searched/human put-back pins alone. Test duplicate names, earlier casts, nested breakpoint scopes, and the old tutor seed 33001048 before adoption. This is a lead, not an implemented rule.

Source lead for the remaining cases: `PayableCastOrderCoreImpl` enters its ordinary order search only when it sees a funding producer or reveal-cost cast. The tutor fix keeps two searched plans across the draw breakpoint; other cantrip and ritual permutations need their own sound, bounded search path or apply-order rescue.

### Current continuation and build state

The rejected Ponder and cast-cap trials have been removed from source; the landed tutor variant is the play baseline. A fresh Release rebuild completed on 2026-12-01. The oracle-only Song put-back check built and passed 4,409 Release unit cases / 3,761,872 assertions. In the six tutor seeds it moved only the two seed 33001048 APPLY-DROP-ORDER verdicts to CONTINUATION-DIFFERS; in the four residual order seeds all seven verdicts remain. Windows CI for landed commit `5618aa06c` is run `46549577107` and was still in progress at the latest check. The oracle fix is local, pending the next batched landing.

The Codex thread has a local detached watchdog at `build/scratch/wf-residual/codex_watchdog.sh` (PID recorded in `codex_watchdog_detached.pid`, log in `codex_watchdog.log`). It checked once at 01:29 UTC and queued a continuation; resume was refused because this turn already had an active writer. It retries at two-hour intervals. This is a local process, not a verified wakeup after a finalized turn and not durable across a container restart. The next technical step is to test a plan-aware default Brainstorm put-back policy against the four residual oracle seeds and held-out play, then batch the validated result with this oracle checker fix for the next landing.
