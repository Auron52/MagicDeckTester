# Triple Triad Codex-play sweep, 2026-12-28

Owner: root. Objective: finish15–20 independent games on distinct seeds, each driven by a fresh same-type Codex agent, classify every flag, and integrate the result into analyze-deck convergence. Current stage:1/16 games played, sweep incomplete. Handoff/continuity: docs/design/claude-to-codex-handoff-20261228.md; root157/8 plus standby125 and dedicated game timers. Root goal remains active.

Frozen worktree .claude/worktrees/triple-land-20261228 at84251d935; immutable mtg-410080704 SHA25635a7c188b46bd7dece3859edb2b3d28e959e1a102657661a0de975b4585d1e1b. Max8, default profile absent, scope-card definitions read first by each agent. Parent owns a single16-job autonomous baseline pool, not one new baseline per child. Both play frames and baseline use one CPU; separate legal fetch choices can change later unknown draws. Full choices CSV and any cast-order pins are part of each reproduction.

| Seed | Codex | Baseline | Alignment | Flags/verdict | Evidence |
| --- | --- | --- | --- | --- | --- |
|10510001|T4, extra2|T5|Exact same original7, both keep0|0 unresolved engine flags. AI misplay candidate: baseline T1 Sacred Foundry/no Elf; Codex fetched Temple Garden + Elf. Fresh baseline profile and budget counterfactual still owed before causal/adoption conclusion.|triple-codex-play-s10510001-20261228.md; scratch/codex-play/s10510001|

Seed1 confirms actual Congregation **reorder** prompt in f034.decision.json, decision_index45/T4/extra1, source Congregation at Dawn, six ordered options for selected two Emrakuls+Kozilek. This is direct runtime decision-surface evidence, distinct from the still-running mechanical sweep's missing-reorder escalation. Its preceding sac_tutor prompt f033 shows selection max3 and12candidates; the final51-decision trace preserves all62CSV integers. Therefore do not assume reorder is replaced entirely by upkeep_priority package labels. No auditor source has been changed.

Seed1 expected-contract observations: optimistic proposal606 rejects canonical cast-before-untap but exact tap Garden→Elf→Triad validates and resolves; full cast-order pin is archived. f058 discloses menu truncation, so no missing-play claim. These are classified, not engine bug claims. Baseline T1 divergence and complete autonomous action summary are archived in s10510001/baseline-causal-summary.json. AI candidate remains open pending profile-backed counterfactual; no source change/adoption inferred from one seed.

Next: root archive/commit completed game1, spawn fresh agent for seed10510002 once slot is free, continue all16 distinct games and aggregate all correctness/AI flags. Preserve running mechanical viewer,16-job baseline and inherited PW Stage4 processes. Root exclusively owns candidate/PW/Triple writes; Curses owner retains its worktree. No host-closure wake guarantee.
