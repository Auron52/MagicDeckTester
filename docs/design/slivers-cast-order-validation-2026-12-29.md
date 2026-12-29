# Slivers: current-source validation of the reviewed cast order

The 2026-11-03 USER review approved the full 13-position order in
`docs/design/cast-order-drafts-2026-10-14/slivers_vial.md`. The current
`Slivers.txt` has those 13 nonland names and `--cast-order-report` shows the
approved ranks with no tie. `MTG_SLIVERS_ORDER` is default ON. This check
isolates that order from the replicate top-count rule, which was included in
the earlier combined A/B.

## Paired play on the guarded current engine

Binary: `build/scratch/phantom/mtg.ph4`, built from the guarded phantom-plan
source `1d37e0e50`. Both arms set `MTG_SLIVERS_REPLICATE_TOPK=1`; only
`MTG_SLIVERS_ORDER` differs. The shipped Slivers profile and value play are
used, at depth 5 / 20 ms. Each pair has the same seed, game index, deck and
format. Standard uses seeds from 9520001; 2HG uses seeds from 9530001,
30 starting life and two opponent heads. Each format has 5,000 pairs, split
into 50-game jobs, with per-game win turns and digests. The original 500-pair
pilot in each format had no changed win turns.

| Format | Pairs | Order faster | Order slower | Changed play digest | Search units, on/off | CPU, on/off |
|---|---:|---:|---:|---:|---:|---:|
| Standard | 5,000 | 5 | 0 | 1,705 | 0.99660 | 0.99609 |
| 2HG | 5,000 | 5 | 0 | 1,798 | 0.99836 | 0.99936 |

Every faster game gains exactly one turn. The standard indices are 180, 368,
2752, 3907 and 4035. The 2HG indices are 1372, 1863, 4140, 4244 and 4553.
There is no slower game to replay at depth 8. The A/B manifest, logs and
per-game `.wins` files are in `build/scratch/slivers-order-b6/`.

## Mana oracle

An order-OFF 5,000-game census with the replicate rule ON used seed 9560001,
indices 120000-124999, and the same binary. It found **0 MISS, 0
ORACLE-GAP, 0 UNMODELED and 0 CAPPED**; oracle on/off play was byte-identical.
Its report is `logs/mana_oracle/slivers-b6-off-20261229/report.md` in the
`phantom-plans` worktree. The 552 DOMINATED-LAND observations are the existing
land-reserve class, outside the cast-order completeness verdict.

The order-ON census on the same games also found **0 MISS, 0 ORACLE-GAP,
0 UNMODELED and 0 CAPPED**, with byte-identical oracle on/off play. Its
report is `logs/mana_oracle/slivers-b6-on-20261229/report.md` in that
worktree. The only flag class in either arm is DOMINATED-LAND: 552 OFF
versus 550 ON, in 322 versus 320 games (318 shared). There is no new
mana-completeness class caused by the cast order.

**Verdict:** the complete USER-reviewed 13-position order is enabled and
validated on the current guarded source. No order change is proposed.
