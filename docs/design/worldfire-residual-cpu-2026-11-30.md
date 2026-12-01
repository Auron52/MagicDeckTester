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

### 2026-12-01: Worldfire planned-copy Brainstorm put-back

`MTG_PLAN_PUTBACK_KEEP` (default on; `=0` restores the old provider default) implements that lead for Worldfire only. Worldfire's Brainstorm single-candidate rule prunes the searched put-back fan, so these plans have `putback_group=0`; an earlier trial that required a positive group was inert on the four residual seeds. The final rule scopes exact `Card::m_number` values of the plan's hand casts through rollout and executor. At an unpinned Brainstorm resolution, if the provider's first put-back would move one of those copies, it takes the first provider-ranked candidate that leaves them in hand. Explicit searched pins, human play and blind resolution are unchanged. It respects the existing last-copy remap for duplicate names. There is no extra searched branch.

The four residual oracle seeds (33001227, 33001295, 33001151, 33001952) moved from seven APPLY-DROP-ORDER events to zero. Whole-class counts moved from `APPLY-DROP-ORDER=7 PHANTOM=371 DOMINATED-LAND=6 CONTINUATION-DIFFERS=8 DROP-COVERED=18` to `PHANTOM=379 DOMINATED-LAND=8 CONTINUATION-DIFFERS=8 DROP-COVERED=15`; this is a verdict redistribution, not a claim that every oracle concern vanished. The narrowed final flagged build has the same four-seed play outcomes as the successful trial.

Fresh shipped-play A/B on `tutor_heldout.json`, final rule on versus the same baseline as the prior order trials: standard Worldfire 2,000 games had 11 faster and 5 slower, net 10 fewer win turns, 130 changed play digests, and 47,437,647 -> 47,735,917 search units (+0.63%). Worldfire 2HG 500 games had 8 faster and 4 slower, net 4 fewer win turns, 38 changed play digests, and 12,636,167 -> 12,655,473 units (+0.15%). All nine slower games recovered the baseline win turn or better at depth 8 with no time budget; 2HG gi194 required 2,442,034 units, past the first replay's 2,000,000-unit diagnostic cap. The shipping-default Release unit suite passed 4,410 cases and 3,761,948 assertions.

The shipping-default combined smoke/regression run finished its 684 pooled cases in 27m16s. Only Worldfire rows changed: smoke 259/263 configurations unchanged and regression 416/421 unchanged. The searched smoke row had one slower game, gi22 T3->T4, and no faster games. The searched regression rows had two slower (s2002 gi6 T4->T5; s3003 gi4 T3->T6) and two faster (d3 s2002 gi0 T5->T4; d5 s2002 gi0 T5->T4), net two extra win turns across the regression searched games. Each slower game changed its early line and later draws; each recovered the baseline win turn at 4x and 16x its shipped budget and at depth 8 with no time budget. The two regression slowdowns recovered the exact play digest at depth 8; smoke gi22 still won on T3 by a different line. This small-tier churn was accepted on the larger held-out improvement above. The d0 rows were mixed: smoke net two fewer win turns per 1,000 games and regression net three extra per 1,000; representative unwon cases were inspected, and play-depth results carry more weight.

Scenario sanity passed. Strict viewer replay found 1,012 references with zero play drift, board divergence, enum gap or contract failure; both active suboptimal references were strictly beaten. `test/check_gt_logs.py` found all 1,527 logs consistent after accepting both tiers. The reference safety scan checked all 324 worktrees and found no unprotected user references. The accepted Worldfire GT and job costs accompany the code.

Source lead for the remaining cases: `PayableCastOrderCoreImpl` enters its ordinary order search only when it sees a funding producer or reveal-cost cast. The tutor fix keeps two searched plans across the draw breakpoint; other cantrip and ritual permutations need their own sound, bounded search path or apply-order rescue.

### Current continuation and build state

The rejected Ponder and cast-cap trials have been removed from source; the landed tutor variant is the play baseline. The oracle-only Song put-back check built and passed 4,409 Release unit cases / 3,761,872 assertions. In the six tutor seeds it moved only the two seed 33001048 APPLY-DROP-ORDER verdicts to CONTINUATION-DIFFERS; it is committed locally as `82518629d`, pending the next batched landing. Windows CI for landed tutor commit `5618aa06c` passed in run `46549577107`. The planned-copy Brainstorm rule above is the accepted next batch; the residual line-walk CPU premium remains open.

The Codex thread now has an active native Goal for the Worldfire mana-analyzer convergence work. OpenAI's Goal dispatcher checks continuation at safe turn boundaries when the thread is idle; it is not a fixed-interval timer. The earlier local detached `codex_watchdog.sh` queued messages while a writer was active and was stopped on 2026-12-01 so its queued input would not interfere with Goal continuation. It was never a verified durable wakeup. The shipping-default Release build and full unit suite passed (4,410 cases / 3,761,948 assertions), and the four-seed oracle still has zero APPLY-DROP-ORDER reports. The combined gate and per-game audit are recorded above (`build/scratch/wf-residual/pbkeep_ship_both.out`), and the accepted GT is staged for the next single batched landing with the oracle checker fix. The residual line-walk CPU premium remains a separate active Goal item.

### 2026-12-01: landed batch and residual CPU isolation

The oracle checker fix, planned-copy Brainstorm rule, accepted GT, job costs and this evidence landed together as `3c8fa143c` through the push queue. Post-rebase Release units passed 4,410/4,410 cases and 3,761,948/3,761,948 assertions, smoke passed 263/263 configurations with no changed game, `check_gt_logs.py` found 1,527 consistent logs, and the reference safety scan again found all 324 worktrees safe. Windows CI run `46567272388` started after the push.

On the landed Release binary, single-thread `perf stat -e instructions:u` measured the five Worldfire line levers on/off on the same 25-game Worldfire and 25-game Cyclone blocks (`build/scratch/wf-residual/cpu_profiles/`). Every arm had the same play digest within its shape. Worldfire used 100.773B instructions with all five on versus 99.081B off (+1.71%); Cyclone used 266.407B versus 261.299B (+1.95%). Turning one lever off at a time saved this share of the all-on instruction count:

| Lever off | Worldfire | Cyclone |
| --- | ---: | ---: |
| `MTG_CONT_LINE_KEEP` | 0.81% | 0.99% |
| `MTG_CONT_LINE_SEQ` | 0.73% | 0.57% |
| `MTG_LINE_KEEP_SEQ_WALK` | 0.57% | 0.80% |
| `MTG_LINE_SEQ_ORDER` | 0.15% | 0.08% |
| `MTG_LINE_SEQ_KEEP_MAKER` | 0.00% | -0.02% |

The savings overlap, so they do not sum to the all-off delta. With `MTG_LINE_REDUCER_KEEP_STATS=1`, 791,465 of 796,443 Worldfire calls and 1,469,909 of 1,479,767 Cyclone calls ended in the rung's filtered phase. Temporary counters split the common early refusals: Worldfire hold mismatch 10,308, no later coloured pip 158,419, float covers bill 164,016, critical-source gate 259,980, joint amount refusal 174,402; Cyclone 78,462 / 286,342 / 287,981 / 325,224 / 443,482 respectively. A trial caller guard mirrored the first three tests (`MTG_LKR_EARLY_FILTER`), preserved both play digests and unit counts, but changed instructions only -0.0205% on Worldfire and +0.0031% on Cyclone. Its source was removed. The next cut should target continuation seeding or actual judge work rather than function entry.

Continuation sections with zero or one action are common: Worldfire 255,003 zero and 145,578 one out of 575,843 bindings; Cyclone 1,179,762 zero and 713,859 one out of 2,289,687. The existing `LineReducerCredit` and `LineKeepBound` already return immediately for fewer than two actions, while `LineSeqScope` must still shadow the outer sequence, so a blanket skip is not sound. A second exact trial skipped `LineKeepCritGate`'s board scan when every owed colour is the current bill's only colour (no non-colour pip could spend its source). It kept play and units identical but saved only 0.014% instructions on Worldfire and 0.048% on Cyclone; that trial source was also removed. The 10M-instruction sampled profiles attribute only about 0.1-0.3% each to `LineKeepCritGate`, `LineReducerKeepHold` and continuation seed builders, so no single helper explains the full premium. The next lead is to reduce repeated continuation work across the many short sections without exposing the invoking line's stale seed or sequence.

### 2026-12-01: residual Ponder and Overmaster order

A 2,000-game oracle sample on the landed code found three APPLY-DROP-ORDER events, all in seed 33001290. Its turn-four searched plan casts Overmaster before Ponder. Casting Ponder first can set the top card for Overmaster's draw. The searched plan emitter now retains both orders for the exact two-cast Worldfire plan, and the plan signature records their order so deduplication cannot erase the rescue. `MTG_WF_PONDER_OVERMASTER_ORDER=0` restores the old plan set. This leaves the provider's default cast ranks intact.

The one-game oracle replay changed those three events to zero with the variant enabled; the oracle still reported other classes for that seed. A paired shipped-play A/B on 2,000 standard Worldfire games and 500 2HG games found no faster or slower wins in either shape. Three standard games changed play digest, and none of the 2HG games did. Search units rose 47,735,917 to 47,818,828 (+0.174%) in standard and 12,655,473 to 12,673,786 (+0.145%) in 2HG. The changed standard lines all won on turn four. With the flag default on, the Release build and full unit suite passed 4,411 cases and 3,761,974 assertions. The combined gate passed smoke 263/263 and regression 421/421 with zero changed keys, plus 679/679 scenarios, 1,012 strict viewer references without drift or gap, and both suboptimal references strictly beaten.

The final 2,000-game oracle replay (`po_ship_oracle_2000`) reported zero APPLY-DROP-ORDER events versus three on the landed baseline. The 15 APPLY-DROP events persisted, with no ORACLE-GAP, UNMODELED or CAPPED decisions. All 80 job win averages stayed equal; eight oracle-enabled job digests changed. Oracle class counts shifted from PHANTOM 60,068 to 60,031, DOMINATED-LAND 3,942 to 3,943, CONTINUATION-DIFFERS unchanged at 1,289, and DROP-COVERED 3,187 to 3,200. The variant is accepted for the next landing without a GT update.

The same 2,000-game oracle sample reported 15 APPLY-DROP events across ten other seeds. Those and the measured line CPU premium remain separate follow-ups.

### Next APPLY-DROP diagnosis: seed 33000199

The one-game `MTG_TAPDBG=1 MTG_DBG_MULTI=1` trace (`build/scratch/wf-residual/oracle_drop_199.err`) reproduces the T3 main-one drop after a plan that names only Brainstorm. The engine pays Brainstorm by tapping Saprazzan Skerry alone, leaves one blue floating, then its draw continuation cannot pay Seething Song's `{2}{R}` or Irencrag Feat's `{1}{R}{R}{R}`. The oracle's payable script taps both Skerry and Steam Vents for the first payment, then uses Mountain for Song and floating mana for Feat. This is a continuation payment reservation problem: the lost casts are not in the original plan, so the current planned-copy put-back rule does not address it. A fix should preserve a payable early-tap option across the draw breakpoint without forcing the Steam Vents tap on every Brainstorm line. The other nine APPLY-DROP seeds still need their own trace classification.
