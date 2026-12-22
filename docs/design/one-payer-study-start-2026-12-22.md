# One-payer comparison: isolated start (2026-12-22)

This study branch, `wip/one-payer-study-20261222`, starts at the verified one-applier source `d3df21c31`. The one-applier adoption decision remains open. This branch is for measurement on copies; it does not change the shared branch, default payment, profiles, ground truth, or references.

## Boundary already in place

`AIEngine::TakeTurn` now commits a plan through `TurnSolver::ApplyPlanLive` (`src/ai/AIEngine.cpp`, the `apply_plan` closure). Search and real play therefore use the same applier. The active native payer is `TapForCostSharedOnce` in `src/ai/ManaPayment.cpp`, with the line's hard costs carried by `LineUnpaidCostScope` and `PlanTraitsScope`. The independent `manaoracle::MinimalPayments` and post-apply audit stay outside this payer. The experiment must preserve that independence.

The search chooses a **hold intent** (including hold nothing); the payer chooses taps and colours. The agreed order is legality, the current line's hard demands, then soft demands from planned holds, hand, and deck, weighted by expected use within a tier. Clairvoyant search may know its draw; 1v1 and the viewer may use only visible information and deck composition. `docs/design/duel-held-mana-interface-2026-12-22.md` is the interface contract.

## Comparison source and port boundary

Prototype A's core lives on `wip/mana-proto-a-20261210` under `src/ai/manasolve/`. Its `ResourceSolver.cpp` models a line as resources and bills over time; `LineQuery.cpp` converts plans; `Certificate.cpp` checks a proposed payment through the engine. The branch also carries `Play.cpp` and `Shadow.cpp` integration and many hooks in `AIEngine.cpp`, `TurnSolver.cpp`, `ManaPayment.cpp`, and `ManaOracle.cpp`. Those files diverged substantially from the one-applier source. Importing the whole prototype would restore the old executor seams and answer the wrong comparison. The first code slice should port the query, core, and certificate behind an isolated study API, without its old play/augment hooks. The default play path stays native while the study runs.

The existing static design study is `logs/mana-proto-a/a-partial-line-study/report.md` on the prototype branch. Its key unmeasured question is how often a breakpoint has multiple useful legal payment leftovers. A level-1 A solve has no flexibility objective; its zero-cost lands are chosen by traversal order. The comparison must therefore include native payment **and** a priced A candidate, rather than treating A level 1 as the proposed replacement.

The initial isolated port carries only the query, resource solver, certificate checker, engine control, and solver registry. It does not wire A into play. Its current conservative gaps reflect APIs that changed on the one-applier branch: recorded-tail metadata is accepted only when its pointer identity matches; payer-owned untapper host recipes are unmodeled; ETB untap choices are unmodeled because this tree has no matching `PayOption` script entry; and multi-feed converter certificates cannot be replayed through this tree's single `PreTap::feed_color`. No result from one of these gaps can count as a verified A payment. The port must report the unknown share before any quality comparison.

## First checkpoint

The isolated port builds in Release through `./build.sh release -- --target mtg mtg-test`. The five focused manasolve and one-payer cases pass (152 assertions), including a legal line with an engine-checked payment, an impossible line, and a Treasure created mid-line. The full unit executable passes 5,333/5,333 cases and 3,887,511 assertions. A 120-game held-out batch (40 each from Hinata, Maze's End, and Niv at shipped d5 settings) produced three win files byte-identical to the same jobs on `d3df21c31`. These checks verify the port's build and default-play isolation; they do not measure A's payment quality or model coverage.

The default-off `MTG_MANA_L2_STUDY=1` probe now asks A about the selected root actions at real committed plans that carry a breakpoint continuation. It strips continuation pins from its copy and logs a model verdict to `MTG_MANA_L2_STUDY_OUT`; it never supplies a payment to play. On the same 120 games it emitted 295 roots, while all three win files remained byte-identical with the flag off. The root-only verdicts were:

| Deck | Roots | Payable | Unpayable | Unmodeled |
| --- | ---: | ---: | ---: | ---: |
| Hinata | 111 | 83 | 0 | 28 |
| Maze's End | 112 | 75 | 12 | 25 |
| Niv | 72 | 70 | 2 | 0 |
| Total | 295 | 228 | 14 | 53 |

The median query plus solve took 87 µs (p95 356 µs, max 884 µs). The largest unknown categories were bank mana taps (17), Reality Spasm untap supply (8), and scaled-source witness replay failures (multiple shapes). An `Unpayable` root is not a false negative for the full selected plan: this probe neither cuts the root at the exact first draw nor checks a candidate certificate. A separate 40-game Niv run with `MTG_MANA_L2_STUDY=0` also matched baseline byte for byte and emitted no probe file. The raw records and wins are in `build/scratch/one-payer-study/l2-mini.tsv` and `l2-mini-wins/`. The next step is a true prefix capture and engine-checked candidate replay.

A second fixed-seed sample (`seed=1569001`, 40 games per deck) covers the six decks named in the comparison plan. Its 240 games finished with 319 selected-root observations:

| Deck | Roots | Payable | Unpayable | Unmodeled |
| --- | ---: | ---: | ---: | ---: |
| Niv | 91 | 85 | 6 | 0 |
| Accomplished Alchemist | 39 | 28 | 6 | 5 |
| Gods | 65 | 62 | 0 | 3 |
| Hinata | 93 | 73 | 1 | 19 |
| Jumbo Cactuar | 23 | 4 | 9 | 10 |
| Elves | 8 | 6 | 2 | 0 |
| Total | 319 | 258 | 24 | 37 |

The most common unknowns were a declared land enabling an uncompiled board untapper (14), bank mana taps (14), and an in-line Reflecting Pool land shape (5). In Jumbo, 10 of 23 roots were unmodeled for the board-untapper shape; its nine `Unpayable` roots need certificate and exact-prefix investigation before any interpretation. The sampled root query plus solve took median 83 µs, p95 134 µs, max 235 µs. Raw output is under `build/scratch/one-payer-study/l2-sixdeck.tsv`.

An initial certificate replay on the original 40-game Niv sample kept all wins byte-identical. Of 70 A-payable roots, 32 passed full `ApplyPlan` replay, 35 requested a payment after A's script ended, and 3 failed a scripted payment. The 35 script-short results show why a root model verdict is insufficient when the engine continues past a draw. The three payment failures are not yet classified: they may be root witness defects or a continuation/script alignment issue. Raw records are `build/scratch/one-payer-study/l2-cert-niv.tsv`.

The six-deck sample was then replayed two ways on copies: ordinary `ApplyPlan` (which may continue greedily after the draw), and the engine's explicit empty arm at the first breakpoint. Among its 258 A-payable roots, 167 ordinary replays and 179 empty-arm replays passed. The empty-arm results by deck were Niv 35/85, Alchemist 24/28, Gods 60/62, Hinata 53/73, Jumbo 4/4, and Elves 3/6. The 79 non-passes were 25 script-short, 41 script-long, 10 payment failures, and 3 refused taps. The two replay modes ask different questions, and neither guarantees that the query lists exactly the actions before the first real draw. In particular, the empty arm can leave some modelled script entries unused. This is a **capture-shape gap**, not evidence that A is worse than native. The certificate runner now restores its temporary hook and drop sinks even when an apply throws. Six win files were byte-identical with and without these replay checks.

The reproducible six-deck input and raw per-root records are `logs/one-payer-study/l2-sixdeck-manifest.json` and `logs/one-payer-study/l2-sixdeck-root-verdicts.tsv`; `logs/one-payer-study/l2-sixdeck-identical-wins.sha256` records the identical win-file hashes. The next implementation step must capture the actual pre-draw action prefix and its payment script from the one applier, then replay A and native candidates on that same copied prefix. The current root verdicts are a coverage and instrumentation baseline only.

The next default-off observer is installed at the one applier's breakpoint decision point. It sees the real board **after the draw and before continuation selection**, including committed and inline sites. On the same six-deck, 240-game seed set it recorded 563 events: site 3 had 314, site 10 had 145, site 0 had 74, and site 9 had 30. Every recorded site was class-enabled; 272 events carried an eligible searched continuation. Event counts by deck were Niv 129, Alchemist 61, Gods 152, Hinata 155, Jumbo 50, and Elves 16. A source-count screen found 207/563 post-draw boards with at least two untapped lands or creatures. This is not the number of distinct legal payment leftovers: creatures can be summoning-sick or constrained, artifacts and floating mana can supply alternatives, and the relevant payment was made before the draw. The raw events are `logs/one-payer-study/l2-sixdeck-breakpoints.tsv`.

The breakpoint observer preserved all six win files byte for byte against the prior run; all 319 root verdicts and certificate categories also matched as a multiset after excluding timings. The Release build and full unit suite passed again (5,333 cases, 3,887,511 assertions). The next design step is to carry the **pre-payment state, paid action prefix, and actual payment script** into this breakpoint observer on a copy. Only then can N, A0, A3, A2, and the clairvoyant bound be compared on identical states.

The observer now reads the existing outermost-payment recorder for each segment between breakpoint events. It temporarily arms that recorder only when the post-apply oracle does not already own it; with both flags enabled, the study reuses the oracle's records. The six-deck replay found 547/563 events after at least one outermost payment, 1,780 payment attempts in those segments (1,775 successful), and 350 paid events whose first payment began with at least two untapped lands or creatures. By deck, the `paid / first-pre-payment-open>=2` counts were Niv 126/40, Alchemist 61/49, Gods 148/120, Hinata 146/82, Jumbo 50/43, and Elves 16/16. These source counts are a rough screen, neither an upper nor a lower bound on distinct legal payments. Mana actions and tap-ahead entries are not captured by this outermost-payment count. The updated `l2-sixdeck-breakpoints.tsv` contains each segment's bill labels, payment count, and before/after open-source counts.

With this recorder on, all six win files and the 319 root categories still matched the previous run. A five-game Niv coexistence check also produced byte-identical wins and post-apply oracle JSONL with `MTG_MANA_L2_STUDY=1` versus oracle-only (35 turns, 26 payments, same two findings rows). The next step remains an exact paid-action prefix and replayable payment script; the `PayRec` before/after boards are available in memory at the breakpoint, but no alternative payment has been installed or scored.

## Experiment in dependency order

1. Freeze the same real breakpoint states for all arms. Use committed plans with a continuation in the one-applier `TakeTurn` path, then a small `MTG_NC_SEARCH=1` sample. Record the state before prefix payment, chosen hold intent, visible hand and deck counts, current-line bills, and post-draw continuation. Copies must run under the existing observer isolation and cannot write back to the live game. A default-off study flag uses `EnvOn` from `core/EnvFlags.h` and must leave clean and `=0` win files byte-identical.
2. Port A's `LineQuery`, resource solver, and certificate into this study branch. Keep A's model/refusal status visible. Verify its level-1 certificate against the engine on copied states before scoring it. Do not merge the old `Play.cpp` admission/augment hooks or let A decide a real payment at this stage.
3. Compare five arms at each state: **N** native payment; **A0** A level 1 without future pricing; **A3** A flow priced by expected continuation demand; **A2** scenario-best prefix payment; **OR** best payment with the actual known draw, used only as an upper bound. A3 and A2 are proposals from the static study, not yet validated. Apply each candidate prefix on a copy, evaluate the *actual remaining board* with the engine's continuation verdict, and log when A cannot model a scenario. No arm may claim a legal continuation merely because its own model says payable.
4. Start with a small fixed corpus from Niv, Accomplished Alchemist, Gods, Hinata, Jumbo, and Elves at shipped play settings. Count states with more than one distinct legal leftover before a larger run. Report per deck the N/A3/A2 win-tie-loss and regret against OR, unknown-scenario weight, per-decision CPU, and whether the payment altered the committed line. A zero-choice corpus would make a full payer A/B uninformative; widen the corpus by observed breakpoints, not by invented state shapes.
5. Test a later response-window hold separately: two Islands plus Mountain plus Forest paying `{1}{G}` while preserving `{U}{U}`; a Sol Ring that cannot spend one unit now and another after the turn boundary; a newly cast summoning-sick dork; and Counterspell/Bolt as alternative intents. This is a model/certificate test, not a shipped 1v1 policy.

## Decision gate

The user chooses native upgraded or A's core **after** the one-applier adoption review and the measured comparison. A candidate must pay legally, preserve hard current-line demands, improve meaningful breakpoint leftovers at acceptable cost, and reduce implementation churn. The oracle remains an independent checker whichever payer wins. No shared default, GT acceptance, or shared-branch landing follows automatically from this study.
