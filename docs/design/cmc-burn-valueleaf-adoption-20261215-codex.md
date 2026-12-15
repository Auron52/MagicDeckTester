# CMC Burn value-leaf pipeline adoption — 2026-12-15

The canonical pipeline selected a leafless play configuration: depth 6, budget
20 ms, single path, relaxed alpha. The generated learned evaluator is preserved
as `CMC Burn.value.DISABLED.json`; the active `CMC Burn.value.json` contains
play settings and provenance. This is a measured cost/quality trade, not a win-turn
improvement. Local validation and the final landing checks are complete.

## Frozen inputs and generation

Frozen commit `b2e001f1354933cb7190f0ee1df15e1324f39848`, source tree
`25e8bfb96a4b328d3ea800ba13ae843796f99181`. Official PGO training used CMC Burn
and Donate. The preliminary full-suite fingerprint reproduced every one of
93,285 current-source Release win turns and play digests, with all 787 scenarios
passing. After measured 32- and 16-worker fingerprint memory failures, its final
run used four workers; all actual leaf batches used the full 32-core affinity.
Both failed attempts and their evidence remain preserved.

`bash scripts/valueleaf.sh run 'decks/CMC Burn'` completed normally at 05:46 UTC.
It generated 10,685 unique rows from 2,500 games and trained 120 trees using
featurizer 2. It omitted 222 completeness-demoted unknown labels (2.0%), with no
budget-ceiling drops. All 52 matrix cells completed, 20,800 games, no intractable
cells and a clean risk gate. No trust candidate was nominated.

The first 48,000-game comparison selected the emulated ladder. The subsequent
160,000-game play-setting grid replaced it with `nlfit_d6b20`: 0.668x search work
versus the interim emulated policy, +0.002000 turns/game (paired t +2.49), exactly
at the documented 0.002 quality threshold. The grid records aggregate job results;
it did not request per-game win logs, so no physical parity claim is made for it.
The plain learned evaluator was notably worse in the first comparison and stays
disabled. Beam admission failed on cost at unchanged win turns. No skip allowance
was applicable; the sparse-ladder stage correctly skipped the leafless shape.

The active block retains generation depth 1 / budget 3 and `expected_buckets: 17`,
matching the user-approved mulligan table. Canonical NLFIT omitted provenance;
after terminal review, provenance was added while asserting every other JSON
field remained identical. The original canonical bytes and the metadata chain
are preserved. No card rules, deck list, provider or search source changed.

## Shipping evidence and quality decision

All 25 CMC Burn solo/2HG cases completed: 14,325 physical games over smoke,
regression and overnight. The current unit target passed 344 cases and 3,360,439
assertions; all 787 scenarios passed. All 1,102 reference replays passed, including
legacy index repairs, with zero play drift, board divergence, enum gaps or
contract failures. Both applicable suboptimal references were strictly beaten.

| Rows | Games | Net added turns |
|---|---:|---:|
| Depth 0 | 10,000 | 0 |
| Depth 3 | 1,725 | +10 |
| Solo play | 2,100 | +4 |
| 2HG play | 500 | +1 |

Across all tiers, 21 searched games became one turn slower and six became faster.
Every slower game recovered its old win turn at 4x or 16x budget. All 214 games
whose digests changed were replayed with proper old and new sidecar inputs on the
same current PGO binary: their physical win turns and digests exactly matched
committed GT and the candidate, and all opening hands and mulligan choices agreed.
The slower lines alter early land/fetch order and delay the payoff; the faster
line remains reachable. All 21 slower action sequences were inspected.

The generic explanation helper's baseline binary reads the current sidecar,
which did not recreate the old policy. Correct paired variants omitted only the
active sidecar on the old arm. The first 44-job diagnostic requested win logs
only; a separate recorded follow-up requested full traces. Both are preserved.
The strict shipping reviewer initially expected per-mode completion footers;
`--both` retains the shared nine-job footer. That review failure was preserved and
the reviewer corrected without rerunning the tier or accepting any GT.

Against the exact current-source pre-leaf smoke baseline, searched work fell
676,823 → 467,027 units (0.690x). Solo play used 0.561x, 2HG 0.582x; depth 3 cost
1.150x. The cost-first pipeline selection is retained with the small measured
quality cost disclosed. The live play configuration uses no learned model and
no trust depth. Ground truth is promoted only through the canonical scoped accept
flow; no measured wins or digests are edited by hand.

Canonical scoped promotion completed at 06:09 UTC for all three tiers. It
promoted 25 physical logs, changed 18 CMC fingerprints, and left every unrelated
GT key and physical log unchanged. The global check reports 1,762 consistent,
zero stale and zero missing logs. Generated timing data was preserved separately;
the tracked timing table was restored byte for byte.

After rebasing over the shared Buyback update, the final Release build on source
`82fe9c4cabdb79991b4363ecc66f38fd036751fb` passed scoped smoke: four normal jobs,
1,175 physical games, all turns and digests byte-identical to the reviewed PGO
shipping run and promoted GT. All 787 scenarios passed. The global GT check now
reports 1,772 consistent records, zero stale and zero missing, including the new
Buyback entries. Final landing evidence is preserved under
`logs/CMC_Burn_valueleaf/r3-shared-landing-20261215`.

Machine-readable results are in `cmc-burn-valueleaf-adoption-20261215-codex.json`.
Full evidence and immutable failures are under
`logs/CMC_Burn_valueleaf/r3-current-source-20261215`,
`r3-shipping-tiers-20261215`, and `r3-shipping-overnight-20261215`.
