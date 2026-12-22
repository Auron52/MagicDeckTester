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

## Experiment in dependency order

1. Freeze the same real breakpoint states for all arms. Use committed plans with a continuation in the one-applier `TakeTurn` path, then a small `MTG_NC_SEARCH=1` sample. Record the state before prefix payment, chosen hold intent, visible hand and deck counts, current-line bills, and post-draw continuation. Copies must run under the existing observer isolation and cannot write back to the live game. A default-off study flag uses `EnvOn` from `core/EnvFlags.h` and must leave clean and `=0` win files byte-identical.
2. Port A's `LineQuery`, resource solver, and certificate into this study branch. Keep A's model/refusal status visible. Verify its level-1 certificate against the engine on copied states before scoring it. Do not merge the old `Play.cpp` admission/augment hooks or let A decide a real payment at this stage.
3. Compare five arms at each state: **N** native payment; **A0** A level 1 without future pricing; **A3** A flow priced by expected continuation demand; **A2** scenario-best prefix payment; **OR** best payment with the actual known draw, used only as an upper bound. A3 and A2 are proposals from the static study, not yet validated. Apply each candidate prefix on a copy, evaluate the *actual remaining board* with the engine's continuation verdict, and log when A cannot model a scenario. No arm may claim a legal continuation merely because its own model says payable.
4. Start with a small fixed corpus from Niv, Accomplished Alchemist, Gods, Hinata, Jumbo, and Elves at shipped play settings. Count states with more than one distinct legal leftover before a larger run. Report per deck the N/A3/A2 win-tie-loss and regret against OR, unknown-scenario weight, per-decision CPU, and whether the payment altered the committed line. A zero-choice corpus would make a full payer A/B uninformative; widen the corpus by observed breakpoints, not by invented state shapes.
5. Test a later response-window hold separately: two Islands plus Mountain plus Forest paying `{1}{G}` while preserving `{U}{U}`; a Sol Ring that cannot spend one unit now and another after the turn boundary; a newly cast summoning-sick dork; and Counterspell/Bolt as alternative intents. This is a model/certificate test, not a shipped 1v1 policy.

## Decision gate

The user chooses native upgraded or A's core **after** the one-applier adoption review and the measured comparison. A candidate must pay legally, preserve hard current-line demands, improve meaningful breakpoint leftovers at acceptable cost, and reduce implementation churn. The oracle remains an independent checker whichever payer wins. No shared default, GT acceptance, or shared-branch landing follows automatically from this study.
