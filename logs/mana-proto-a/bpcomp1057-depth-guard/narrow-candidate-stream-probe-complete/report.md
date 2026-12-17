# Persistent candidate-wave scheduling: first focused result

**2026-12-17.** Private branch `wip/mana-proto-a-candidate-stream-20261217`
has five isolated source commits: admission refactor `68caf1240`, cadence
probe `bc02f63af`, burst probe `daf37dcdf`, early-work cap `5fbc8014e`
and a turn-scope diagnostic `1694b39a9`. The new path is default off and
finite-budget only. A persistent breakpoint walker admits base-plan slots
after their base is scanned and retains its rank cursor, prefix cache and
compound slots between priced wave handouts. The existing `ConsumeAt` site
charges each handout. The base subsequence stays in the old order; the final
wave phase still drains any admitted ranks. At unlimited budget the probe
stands down. This remains a scheduling comparison, not a fully unified
original/A payment candidate queue.

The behavior-neutral admission refactor and the cadence flag-off build each
replay all seven previous reserve-off focused rows exactly, including play
digests and units. One wave handout per cadence boundary keeps both Storage
Lands T6 wins but repairs none of the three hard losses. With cadence 3 and
burst 16, Hydras 1541284 improves from T7 to **T6** at 67,041 units versus
77,389 baseline. Both Storage T6 digests, sampled EDF T3 and Elves T3 remain.
Blood Sun stays T7 and Goblins T4 at depth one. Cadence 10/burst 64 gives
the same focused win turns and digests.

| Focused arm | Hydras | Goblins | Blood Sun | Storage 1542271 / 1542473 |
|---|---:|---:|---:|---:|
| Reserve-off A baseline | T7 | T4 | T7 | T6 / T6 |
| Cadence 3, burst 16, depth 1 | **T6** | T4 | T7 | T6 / T6 |
| Cadence 3, burst 16, depth 2 | **T6** | **T3** | T7 | T6 / T6 |
| Same, reserve 10% | T6 | T3 | T7 | **T7 / T7** |

The depth-two combination is a real two-loss closure on these controls:
Goblins takes its original T3 play digest while the stream keeps Hydras T6.
On the **34 fresh A-earlier seeds**, depth-one cadence/burst retains every
win turn and digest at **+1.10%** pooled units; the depth-two, cap-1%,
reserve-off combination also retains all 34 at **+13.08%** pooled units
(283,254→320,312). Summed per-job `cpu=` rises 12,474→13,170 ms
(**+5.58%**) in this short two-worker Release sample. It is not a
same-cohort 69-deck CPU result, and no broad quality claim follows.

Blood Sun 1542373 remains the unresolved witness. A 1–10% cap on early
interleaved wave work permits reserve 10 to recover its T6 at depth one, but
both Storage seeds become T7. At depth two, Blood Sun stays T7 even with
reserve 10. Restricting reserve to turn one restores Storage 1542271 T6,
but Storage 1542473 remains T7 and Blood Sun remains T7 at depth two.
The `FSLineWin` T1 trace shows the reserve-only T6 arm cuts at 31/32 bases
with 882 units left. Its scored T1 wave candidates have tail 9, so the
observed T6 improvement cannot be attributed to a direct T1 wave-win
handout. With uncapped cadence, extra early handouts run and that reserve
cut disappears; with a 1% cap, the cut returns and Blood Sun is T6 at
depth one. A turn gate or fixed reserve does not explain the needed
allocation across these seeds.

**Decision:** do not run the paired 69-deck block for this combination yet.
The next comparison must identify the Blood Sun T1 line and its budget
dependence, and reduce the global depth-two cost without giving up Goblins.
The December 22 gate should require all focused controls and the 34 gains
before spending on the held-out quality/CPU block. The present experiment
shows progress on two losses with no new selected loss at reserve off, but
the remaining allocation conflict and cost leave convergence unproven.

Run `python3 verify.py` and `sha256sum -c SHA256SUMS` here. The archive
contains the exact Python runners for the pooled batches, their manifests,
binary/source identity, raw `.wins`/`.units` rows, batch output, and the
three Blood Sun diagnostic trace arms. No shipped default, profile,
ground truth, reference or shared branch changed.
