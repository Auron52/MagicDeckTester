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

The recommend scout completed normally at19:03:39UTC. The full floor took8225s
at401rollouts/s over3,299,642cell-sides. Its rough FAST projection is45.7hours,
COMPLETE91.4hours. FAST is a rough guide; COMPLETE is the engine's upper-bound
projection before adaptive trimming. Neither is a promised completion ETA. Slowest discovery11.121s / keep rollout10.056s. All original data remain.
Six lossless host-drive archives passed decompressed SHA256 checks before a
new writer launched. Bank indexSHA684e23c1e444572865b40d099007f26069d478aedcafd177f0d9dce1b0a5d813;
`logs/CMC_Burn_mullgen/frozen-scout-bank-20261214/`. Terminal scout receipts and
logs also retained at `logs/CMC_Burn_mullgen/20261214-scout-terminal/`.

**Current: canonical fast generation active**, launched19:06:59UTC with
`python3 /workspaces/MagicDeckTester/build/scratch/codex-artifacts-20261214-r3-disk-guard/run.py 'CMC Burn' generate --launch`.
Driver212981/start72597977, childSID213060/start72598984; exec91548 and verified
actual completion waiter944. Old710/session24687 drained normal0. Screened d1/b3,
K24 discoverycache hit, R30, all32workers. Native PROBE-CARRY accepted the entire
3,299,642cell-side floor byte-identically; generation rolls only r>=1. Same source,
test0d3 and scriptscc85 remain frozen/clean. Whole-session14GiB, hostRAM4GiB,
freeSwap10GiB; hostdisk6GiB admission/4GiB running reserve. Journals/backups and
preservation archives stay on the host drive. No source or reference relocated.
See [disk guard and preservation](cmc-generation-disk-guard-20261214-codex.md).

No completed generation, A/B pass, GT acceptance or artifact adoption yet. Actual
normal terminal must be followed by inspection of sub-table R, keep and confounded
bottoming results and original regression evidence. A zero script exit alone is
not a pass. If interrupted after a candidate exists, preserve and resume validate,
not blind regeneration against an unvalidated candidate. Value leaf follows
reviewed mulligan adoption; carry the private leaf-metadata fix first.

Continuity: ACTIVE root goal, root4019788/observer750 and shared4095203/observer58
with standby continuity_backup. Separate2h statuses remain; latest actual shared
19:07 was audited. No verified closed-host/conversation wake guarantee; root
retains the active turn. Output R3 `CMC_Burn/generate/`. PRIMARY viewer8081 and
references protected. Other-agent source and GT untouched.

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

Historical R2 audit preparation17:31, superseded by the forward R3 below (preserved, never launched):
`build/scratch/codex-artifacts-20261214-r2/CMC_Burn/adoption-preparation/`
contains an immutable copy of all25 original CMC GT logs /13,800games. Index SHA256
`7ad2cdec6f49c87e7157a43f98faa80dd480220ad916085288f3b8c0779784f0`.
Read-only `audit_coverage_extension.py` SHA256
`9e0fb28025d506cb0f6942c959751f4c4d7a91b39c2213777117d82ae4c3f82c`
requires exact original indices/results/digests and only525 specified new games.
Synthetic exact-prefix success and changed-old-game rejection both passed. Its
result alone cannot establish a normal engine terminal, tableOFF environment,
artifact validity or GT acceptance; inspect those independent receipts as well.

Historical R2 tier runner prepared17:35, superseded by forward R3 (preserved, never launched):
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

Current [forward R3 adoption preparation](cmc-adoption-forward-r3-20261214-codex.md)
consumes the actual R3 generation receipt and retains disk guards. Its auditor
requires all25oldcases as well as the five extended tails; all8meaningful fixtures
pass. This closes the old auditor's omitted-unchanged-case gap. Source/native
scripts/test/GT remain untouched. No actual tier run or acceptance yet.
