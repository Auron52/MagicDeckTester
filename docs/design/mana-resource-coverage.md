# Mana redesign: coverage and completion criteria

Prototype A remains an additive payment model on `wip/mana-proto-a-20261210`. This is the short coverage
map; measurements and rejected variants are in `mana-proto-a-report.md`, and live jobs in
`logs/mana-proto-a/handoff.md`. A passing small fixture is a mechanic recovery, not a clean-deck claim.

## Representation to keep

One declared line is compiled into ordered resource events. Sources have identity, availability, expiry,
restricted output lanes and whole-bundle properties. Bills use canonical engine costs and pinned plan
choices. A chooses a payment witness; the engine validates that witness before it is installed. The
ordinary engine answers first; A's refusal never removes an old accepted line. An unsupported dependency
stays explicit. Do not replace it with another card-specific payability estimate.

There are three distinct payment completeness boundaries:

1. **Candidate generation:** does the line reach A? A perfect payment model cannot repair an earlier prune.
2. **Resource proof:** can A describe and choose every required event and physical payment?
3. **Execution:** does the chosen complete witness resolve the actual plan in search and live execution?

Each new case must identify its failing boundary. Preserve an engine witness before changing a verdict.

**Strategic selection is a separate boundary.** USER: "having more lines is not always worthwhile if
those lines are bad ones" and "simply mark certain violations as resolved or prune those options in
some way." A legal alternative order need not become an additional search branch. Compare it with the
best retained alternative (including holding a resource enabler), then record either a useful recovery
or an intentional strategic exclusion with its conditions and evidence. Heuristic restrictions belong
in the provider; the payment model retains a truthful answer and human/unpruned inspection retains the
legal choice. A sampled exclusion is not a general dominance theorem.

## Coverage map

| payment feature | current mechanism and evidence | boundary still open / next proof |
|---|---|---|
| Generic, coloured, true colourless, snow and hybrid bills | demand masks/tags; canonical plan cost pins | exercise mixed restrictions and every cost variant against engine witnesses; do not infer support from parsing alone |
| X, alternate costs, Phyrexian life choices and other pinned modes | chosen face/cost becomes the bill; coupled spectacle/damage-dependent bills can use one relaxed resource witness proved by strict and both SAFE complete engine applies | intermediate bills, other dynamic families and allocation-dependent feedback remain open; broad standalone spectacle trial still fails quality after native-order correction and is removed; those cases are not waived |
| Restricted mana and shared energy | tagged lanes and a shared energy capacity; Hub fixtures; Sage one-colour repair | subtype/ability restrictions and reserve tags need explicit coverage for unsupported source classes |
| One tap, one colour bundle | existing colour choice; Sage indivisibility; independent U then G on pinned Alchemist returns | nonpinned ETB returns still share source-level choices; default physical choices are incomplete with extension off |
| Filters with an upfront payment | time slots for feeding and output, existing filter choice; i47 adds an exact mixed-unit generic feed receipt, proved through complete engine replay | scaled source yield/mode compilation is still absent; a receipt fixture does not establish Nykthos/Three Tree City/Baldur support |
| Yield changes during a line | Aura/growth windows; canonical scaler growth; late-window colour priority | growth on later pinned retaps is incomplete; early windows can be necessary even when a later window yields more |
| Finite repeated pure self-untaps | private invocation events; K1/2/3 strict+SAFE and exact remainders | compound Staff/pump invocations and loop-to-need are not equivalent to this finite expansion |
| ETB land untaps | physical target receipts, Aura-grown hosts and consecutive deadlines | independent bundle choices, new host identities and interactions with later changes |
| New sources and consumption | declared hand-copy binding; guaranteed Treasure; live outlet and cast-fodder fixtures | source birth references for repeated tokens/blinks; new outlet lifetimes; no prediction of future physical card numbers |
| Autonomous spending policy | safe pre-taps reuse canonical PaySacSpendableNow; held Gold Rush mint rejected with freshmode0, explicit freshmode1 accepted; strict legal inspection retained | potentially held-source admissions now prove canonical policy, retaining a completing ordinary payment before requiring strict plus both SAFE certificate contexts; 86 sampled payer drops disappear; legal ENUM reports remain; other policy-source families still need explicit coverage |
| Conditional internal payments | conservative fused-Clue handling, exact bill labels | a banked Clue or other optional branch needs an event guard reproduced by the witness |
| Unknown/revealed cards | a whole draw plan may prove only when its complete apply is covered | new decisions need new segments on their actual resulting boards; no prefix presented as a whole-plan certificate |
| Declared hand cycling | canonical ability bill, unstaged hand-copy binding, prefix Fluctuator reduction; zero/nonzero strict+SAFE proofs | life cycling, seed reserve splits, sacrifice-draw and multiple/unknown continuation seeds remain unsupported |
| Other resources and fixed costs per tap | energy is shared; pain is currently represented mainly as an objective | establish low-life multi-source fixtures; per-unit objective costs alone do not establish a legal shared budget for fixed activation fees |
| Reaching the gate | narrow haste admission; resource-summary walk widening recovers the recorded AA subset; Cyclone T2's purported extra-land gap resolves through actual oracle land-entry provenance | separate Solve rollout ceiling and other early filters; preserve decided no-land versus undecided contracts; no broad projection justified by the resolved Cyclone witness |
| Paying an old accepted plan | preserve complete ordinary payments; marked A-added repairs prove ordinary recording and committed applies; complete node-capable calls use the canonical hosted-site guard; live casts serve certified tap-ahead and query only the remaining plan after a successful land drop | node capture/resume and post-combat tails stay outside this path; an unmarked old-admitted plan can still drop and needs recovery from its original board |
| Selecting order | one general ideal plus user-approved A–E constraints, only on A-added plans | C/E plus preserved-tap priority port; prefix and complete fixed-assignment proofs select at most one stronger-first candidate; B reviewed witness intentionally excluded; arbitrary order recovery remains outside scope |

The life/activation-fee row is a code/design audit lead, not a demonstrated failing case. A candidate
fixture is two two-mana damaging sources at low life and a bill requiring both; compare the model's
verdict with the engine's complete result before implementing a constraint or reporting a defect.

## Implementation sequence

- Policy control source306/i46 proves potentially held-source policy and avoids duplicate walk credit.
  Final12-deck18,000-game control meets every off mean; independent1,000Mirror remains
  4.098 versus4.097. Whole ideal CPU is +39.5% in the broad control. Preserve the
  AA/burn recoveries and diagnose the remaining horizon choice before adoption.
- Port the measured scaled generic-feed source (Beasts/Nykthos) from canonical engine
  semantics. Its native payment fixture already passes. A fixed ordinary proof is an
  alternative only with actual action/payment receipts and complete segment closure;
  H6/no-drop alone is insufficient.
- Take the next uncapped analyzer case and compile its missing mechanic into the existing event/source
  representation. Likely interfaces are source-birth receipts, guarded internal events, then compound
  repeat/closed-form loop descriptors. Do not unroll a sentinel or truncate a declared count.
- Measure unmarked old-payer drops separately. A retry must use the original board and isolate failed
  trial observations. Search callers often already retain an immutable parent board; evaluate borrowing
  that parent before introducing an unconditional second board copy on every apply. Committed execution
  has different observer/rollback requirements. This is an engineering option, not an implemented path.
- Add the global-resource and interacting-restriction fixtures. A hard feasibility limit must be part of
  the model or explicitly unsupported; an objective preference and a failing final certificate are not
  equivalent to exact feasibility.
- Tighten CPU only against measured waste. Reuse the canonical resource summaries/keys; do not add a
  second independent mana approximation, omit legal lines, or change shipped search budgets to hide a
  quality failure.

## When this can be called complete

- The missing-line cases in the mana completeness workflow are recovered or resolved with specific
  evidence, including deliberate strategic exclusions whose retained alternative and conditions are recorded. Caps/unmodelled reports remain open work, not clean results. Opening-only samples do not
  establish full-game convergence.
- The admitted line executes every declared action through a complete strict and SAFE witness, or its
  existing engine path is independently proved. Additional tokens/steps cannot consume an unlisted script.
- Held-out **per-deck** quality averages are at least even with the current engine. Keep individual lost
  wins visible even when the average improves. A larger diagnostic budget is evidence, not an adoption fix.
- Whole-prototype CPU and each new choice/search site's frequency and cost are reported. CPU ranks below
  quality, but major overhead remains an engineering issue to mitigate and discuss.
- Adoption is the user's decision. No default-on switch, ledger rebaseline or ground-truth change is part
  of these experiments.
