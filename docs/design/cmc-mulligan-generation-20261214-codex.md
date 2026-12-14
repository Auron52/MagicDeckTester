# CMC Burn mulligan generation — 2026-12-14

Owner: Codex `/root`; broad objective remains active. Source is frozen at
`c9aec00fb0c0af967049a904d9ab6256edc08f6b`; current-source readiness is recorded
in [the readiness report](cmc-frozen-readiness-20261214-codex.md).

The canonical settings stage completed normally at 16:43:59 UTC, alone on the
box using matching PGO+LTO. Its measured contract is **depth 1, budget 3 ms,
K=24 buckets**. The screen scored 48 openers at R=24 against the deck's built-in
d5/b20 play policy. Selected d1/b3 has raw Spearman rho0.9879, reference noise
ceiling0.9728, adjusted fidelity1.0000 against floor0.990, and1392 work units per
rollout versus8266 for play (0.168x). This is a measured labelling tradeoff,
not exact hand-rank identity or a wall-clock generation projection.

Only `value_play.mull_gen_depth`, `mull_gen_budget_ms` and `expected_buckets`
were inserted into the baseline profile. Play settings/policy are unchanged;
no value sidecar was created. The measured K is surfaced here and retained as
the generator's refusal guard; user authorization permits continuing without
waiting on confirmation. Settings source/test/scripts/cards/list/binaries and
whole-session normal0/frozen postchecks passed. Peak committed memory1,939,447,808
bytes; no guard fired. Full receipt and actual arm table are preserved in the
[companion JSON](cmc-mulligan-generation-20261214-codex.json).

Current scout launched after measured-contract commit/push0402b3ecb:

driver185272/child185328, completion710/session24687 READY+PID delivered.
The scout confirmed K=24 and counted 1,227,388 size-7 hands, 1,649,821 across all
sizes. Its ten-minute monitor reports 0% worker idle time and a current journal.
The first pass is still running; no completed projection or validation is claimed.

The explicit separate phase command is:
`python3 /workspaces/MagicDeckTester/build/scratch/codex-artifacts-20261214-r2/run.py 'CMC Burn' scout --launch`.
Inspect the actual recommend projection and slow cells before launching canonical
`bash scripts/mullgen.sh run 'decks/CMC Burn' fast`. Preserve the discovery cache
and scout probe for reuse. No generated table, A/B pass, GT acceptance or adoption
is claimed by this checkpoint. After generation, inspect the actual hard keep and
confounded-bottoming A/Bs and artifact outputs, then attribute every changed tier
game before deliberate GT acceptance. Value-leaf work follows mulligan adoption.

Continuity: root timer4019788/observer750 (old644 retired), separate2h status and shared same-type
standby continuity_backup remain active. Settings completion693/session38793
actually delivered normal0 and was drained. No closed-host continuation guarantee.
Root owns this profile/report; other-agent source, PRIMARY references and GT
remain untouched. Outputs: `build/scratch/codex-artifacts-20261214-r2/CMC_Burn/`.

## Required case coverage at adoption

Read-only matrix review found two below-floor sets. Once the generated table has
cleared its hard A/B and artifact gates, increase only these game counts in
`test/regression_cases.sh`: regression `cmcburn2hg` seed 2002 from 50 to 75, and each
of the four overnight `cmcburn` play rows (seeds 4004/5005/6006/7007) from 300 to 425.
These match Hinata's required keep-table floor in the same tier/format. Existing
smoke/solo-regression/overnight-2HG counts already meet it. Keep existing depths,
budgets and physical seed/index conventions. Do not edit the frozen test tree
while settings/scout/generation is running.

Preserve the canonical generation's original regression evidence. The new physical
indices also need a valid old-side baseline: after resizing the counts, run the
three tiers together canonically with `MTG_EXHAUSTIVE_PROFILE=none`, scoped to
`cmcburn,cmcburn2hg`. Verify every existing committed index exactly reproduces its
win turn and digest, inspect all new index coverage, then deliberately accept this
coverage-only baseline. This changes no existing game's play; any changed old
index blocks that baseline acceptance. Preserve the full baseline evidence.

Then run the final enlarged smoke/regression/overnight tiers together in one
canonical pooled invocation with the generated table active. Attribute both deck
keys separately for every tier against the expanded committed baseline, explain
any residual bottoming-method differences, and inspect before deliberate accept.
The second pooled run is necessary to distinguish the artifact from the newly
added coverage; neither the new indices nor a map-size mismatch can be called an
explained keep decision. No count or GT has changed at this checkpoint.

These count changes and later GT acceptance move `HEAD:test` without changing
engine source. Matching source-c9 PGO stays valid; do not rebuild it solely for
GT changes. After that transition, prepare fresh reviewed validation/Donate/Coin
wrappers with explicit new test pins and the original PGO build provenance.
Old artifactR2 and prepared Coin invariantR5 are bound to test tree 0d3 and must not be
launched or silently patched after the test tree changes. Preserve originals.

Coverage-only audit preparation17:31 (not executed on generated artifacts):
`build/scratch/codex-artifacts-20261214-r2/CMC_Burn/adoption-preparation/`
contains an immutable copy of all25 original CMC GT logs /13,800games. Index SHA256
`7ad2cdec6f49c87e7157a43f98faa80dd480220ad916085288f3b8c0779784f0`.
Read-only `audit_coverage_extension.py` SHA256
`9e0fb28025d506cb0f6942c959751f4c4d7a91b39c2213777117d82ae4c3f82c`
requires exact original indices/results/digests and only525 specified new games.
Synthetic exact-prefix success and changed-old-game rejection both passed. Its
result alone cannot establish a normal engine terminal, tableOFF environment,
artifact validity or GT acceptance; inspect those independent receipts as well.

Post-generation tier runner prepared17:35, not launched:
`adoption-preparation/run_tiers.py` SHA256
`2401f271b7f28228140c9ddba2e85626665865c4b5c70dcd65414041c15cfdb2`.
It requires a generation-review receipt, preserved original regression evidence,
explicit committed current test-tree pin and the five exact enlarged rows.
`baseline-off` pools allthree tiers with the table disabled; `table-on` additionally
requires the reviewed/accepted expanded baseline's new test pin. It keeps the
original source-c9 PGO build-test0d3 provenance separate from current consumer
test pins, preserves tier evidence and never accepts GT. Same whole-SID14GiB /
host4GiB /SwapFree10GiB guards and sole-engine admission. Both no-launch modes
and Python AST parsing passed; actual engine execution remains un-run.
