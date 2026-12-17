# First same-node priced-stream comparison

**Completed 2026-12-17. Decision: reject this ordering-only variant; keep the
narrower integration review active.** Private source `0e2f674ed`, tree
`0efb95cf62027ebe0f631d340ad0cfea08e9778c`, adds default-off
`MTG_MANA_PRICED_STREAM`. It interleaves old-admitted and A-added plans
within each existing win/provider-priority tier at `FSLineWin`. Each candidate
is still searched and charged at the same node. All comparisons used the
**same Release binary** SHA
`9cb4794f5b20e384e7309bf74b7d5f38220b90a585bb70c560349683f9e71f43`,
shipped play profiles, two engine workers, and a 12 GiB process cap.

| Focused control | Flag off | Stream on | Readout |
|---|---:|---:|---|
| Storage Lands 1542271 | T6 | T6 | Both retain original digest and 53,978 units |
| Storage Lands 1542473 | T6 | T6 | Both retain original digest and 32,090 units |
| Hydras 1541284 | T7 | T7 | Required T6 closure absent |
| Goblins 1526322 | T4 | T4 | Original T3 still absent |
| EDF 1542488 | T3 | T3 | Sampled A gain retained; units 650→651 |
| Elves 1542919 | T3 | T3 | Sampled A gain retained; units 521→567 |

The flag-off Storage rows exactly reproduce the prior same-binary
reserve-off ablation; Goblins matches the published A T4 digest and units;
the two gain controls match the fresh A digests. This validates the flag-off
baseline before attributing any stream change. No focused win turn or digest
changes with the stream.

We then replayed **all 34** fresh A-earlier seeds in both arms. The stream
changes **zero win turns**, one same-turn digest (Bruna 1542114), and 15 raw
rows when units are included. Total deterministic units are 283,254→283,213
across these 34 games. It preserves the win turns of the flag-off baseline,
but that baseline already loses **Blood Sun 1542373** from the fresh A T6 to
T7 when the reserve is absent. Thus the stream preserves only **33 of 34**
fresh A-earlier play outcomes. The 34-game thread CPU sums are 12,357 ms and
12,225 ms; this small sequential Release sample is not a block-wide cost
case, and the stream repairs none of the measured deficits.

A separate **same-PGO-binary** Blood Sun ablation on source `adeeac97f`
changes only `MTG_BP_WAVE_RESERVE_PCT`: reserve 0 gives T7/digest
`22041ec1452e1bdb`/75,426 units, and reserve 10 gives the fresh A
T6/digest `42fd91ddb226de5c`/124,447 units. The reserve therefore buys a
useful earlier line here as well as the known Hydras T6, while it makes the
two Storage T6 wins T7. Those four witness outcomes are a concrete
finite-budget allocation conflict, not a case a simple base-plan weave
resolved.

The next comparison needs to price **breakpoint wave candidates** at the
search node while preserving original base-plan access, and to address the
charged continuation derivation responsible for the separate Goblins
deficit. This experiment only reorders already admitted base plans; it does
not test that deeper boundary. Do not run a broad 69-deck cost/quality block
for this variant. Its source remains default-off and private; no adoption,
profile, ground truth, reference or shared-default change follows.

Run `python3 verify.py` and `sha256sum -c SHA256SUMS` here. The focused,
gain-sweep and Blood Sun folders retain manifests, process metadata, full
batch output and every `.wins`/`.units` row; each runner is archived with the
SHA recorded at execution.
