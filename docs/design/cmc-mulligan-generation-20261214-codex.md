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

Continuity: root timer4019788/observer644, separate2h status and shared same-type
standby continuity_backup remain active. Settings completion693/session38793
actually delivered normal0 and was drained. No closed-host continuation guarantee.
Root owns this profile/report; other-agent source, PRIMARY references and GT
remain untouched. Outputs: `build/scratch/codex-artifacts-20261214-r2/CMC_Burn/`.
