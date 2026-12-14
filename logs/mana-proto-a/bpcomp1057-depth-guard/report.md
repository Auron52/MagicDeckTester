# Composite candidate: deferred-depth ranking guard

2026-12-14. **Comparison only; default off.** Candidate branch
`wip/mana-proto-a-bpcomp-20261214` commit `65b01c460`, source tree
`949c0e3d77b59231a04f6c6305b34a6a76b31b12`; Release binary
`S8/bpcomp1057/mtg-bpc1-dg` SHA-256
`bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4`.
The main prototype branch does not contain this behavior.

The experimental `MTG_DVS_DEFER_DEPTH_GUARD=1` changes only the selection at
`DevSeqDeferredP2::cd_finish`. Under a finite budget, if pass 2 committed at a
shallower depth than pass 1 and offers only a beyond-horizon forecast, the
held pass-1 line wins the comparison. A verified pass-2 win is still eligible.
At an unlimited budget the guard does nothing; it does not remove a move or
composite branch from the search. This is a finite-budget ranking experiment,
not a proof that the held line is always better.

The `run.py` driver reused the archived Gods and EDF focused manifests. It
ran each guard setting in a separate one-worker process with the same binary,
`MTG_BP_DEV_SEQ_ALL=1`, the FD oracle, unit dump and print-only P16/P17
traces. All 28 jobs completed: seven play jobs, six depth-8/unlimited jobs,
and one additional A-arm Gods job under each guard setting.

| Play-setting witness | Guard off | Guard on |
| --- | --- | --- |
| Gods 1519162 original | T8, 79,930 units | **T7, 54,410 units** |
| Gods 1519162 A | T8, 79,930 units | **T7, 54,410 units** |
| EDF 1519700 original / A | T5 / T5 | T5 / T5 |
| EDF 1519243 original / A | T6 / T5 | T6 / T5 |
| EDF 1519309 original / A | T4 / T3 | T4 / T3 |

Both Gods guard-on arms reproduce the pre-candidate T7 digest
`acc05fecc262009e`. Gods guard-off reproduces the candidate T8 digest
`52fbf903f45d52f8`. The play EDF jobs are byte-identical between guard
settings in win turn, digest and units. The Gods original-arm P17 trace
records the intended turn-3 change: `first=7 held=7/c4 second=6/c3`, with
`take=1 guard=0` versus `take=0 guard=1`.

All six EDF depth-8/unlimited jobs are byte-identical between guard settings
in win turn, digest and units: original/A 1519700 T5/T5, 1519243 T6/T5,
1519309 T4/T3. Thus the focused composite recovery and the two A-favored
reverse cases remain available at the user's backstop. The FD oracle emits
one existing original-arm divergence on EDF 1519243 in each of the play and
depth-8 runs; it is identical between guard settings and matches the prior
candidate receipts. No new forecast-divergence line appears.

This focused result repairs the known Gods regression without losing these
three EDF witnesses. It does **not** establish a broad quality or CPU win:
the q1 sample must be repeated with the guard, then a fresh 69-deck held-out
population and resource measurement are needed before considering the
candidate for adoption. The default remains off and the candidate stays on
the private branch.

`run-q1.py` pins the 880-job q1 manifest, guard binary and source tree for the
matched sample started at 13:04 UTC beside the one-worker Alchemist depth-8
long tail after a live memory preflight. `analyze-q1.py` will compare its
per-game results, job CPU and FD lines against the archived guard-off q1.
Its `--self-test` read all 880 archived jobs / 8,800 games and reported zero
changes, identical units and CPU, and identical FD lines when comparing q1
with itself.
