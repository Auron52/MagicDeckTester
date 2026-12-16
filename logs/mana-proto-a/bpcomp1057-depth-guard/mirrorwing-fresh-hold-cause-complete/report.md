# Mirrorwing coverage gaps: fresh Treasure hold ablation

2026-12-16. A four-seed, two-arm ablation used the combined candidate's
PGO binary (SHA-256
`427ae0c3ae757e313d3347a4f5f9be35370f133c255e4b3c7340e1748109659f`)
and the exact [Mirrorwing gap seeds and shipped jobs](../mirrorwing-current-coverage-wins-complete/report.md):
30024000, 30024003, 30024004 and 30024008. Each run used one small-lane
worker, a 4 GiB cap, the composite flags in both arms and the same 20 ms
profile. All jobs exited 0 with no forecast divergence. Raw manifests,
scripts, job rows, win/unit rows and oracle streams are archived here.

| Comparison mode | `ENUM-GAP` per arm | Win turns for the four seeds | Digests vs baseline | Search units vs baseline |
|---|---:|---|---|---|
| Published controls | 18 | T4, T4, T4, T3 | Baseline | Baseline |
| `MTG_MANA_PRUNE=0` | 18 | T4, T4, T4, T3 | Exact | Exact |
| `MTG_PAYSAC_FRESH_HOLD=0` | 0 | T4, T4, T4, T3 | Exact | Lower in all four |
| Both switches off | 0 | T4, T4, T4, T3 | Exact | Same as hold-off |

The oracle reports survive disabling total-mana pruning, but disappear
when the fresh Treasure hold is disabled. This pins **all 18 selected
reports in each arm** to the existing fresh-hold policy on these seeds,
not to a new A-only payment gap. The hold prevents a freshly minted,
magnetless Treasure from paying a later action in the same nonlethal plan;
the oracle demonstrates that the payment itself is legal. The source's
searched fresh-spend axis admits alternative release worlds only after
its line outcome passes the win test. The [overhaul record](../../../../docs/design/mana-order-and-reserve-overhaul.md)
already documents that disabling the hold globally made 73 Mirrorwing
training games slower and 31 faster, so this four-seed ablation is a
diagnosis, not an adoption proposal.

No mode changes a win turn or digest in these four games at shipped play
settings. A further [exact depth-8, budget-0 control](d8b0-four/) reran
the four original-arm games with and without the fresh hold. Its engine
log confirms `depth=8 budget=0ms` for every job; all eight win turns and
digests remain exact, and the search units match the corresponding
shipped-setting modes. Thus there is **no measured earlier win** from the
broad hold release on this sample even at that larger search setting.
This still does not prove that a particular omitted plan cannot improve
a future outcome: the search may select the same line after the broader
menu is exposed. A direct forced-line check is required to call individual
gaps harmless. The result narrows the next coverage question to the
fresh-hold policy and leaves the deck deficits, cost bar and **HOLD**
adoption verdict unchanged.

Run `python3 verify-archive.py` and `sha256sum -c SHA256SUMS` in this
directory to check the archived controls.
