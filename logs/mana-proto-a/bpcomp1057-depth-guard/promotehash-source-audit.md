# Promotion-index source invariant (2026-12-15)

Scope: isolated variant `b399ad4c3`, source tree
`e4b0dd5d8126f931e8b0e9195e11cf4d8c439504`, relative to the fixed
composite candidate `65b01c460`. This is a source audit of the narrow hash
filter, not an all-game equivalence proof or adoption decision.

`m_pending_full_hashes` counts pending **full-list** `m_deferred_all` slots
(`kcap < 0`) by a hash of their `(template, at, pre)` key. The two full-list
insertion sites into that vector both increment the corresponding count.
There is also a rank-0-only insertion (`kcap = 1`) that is deliberately not
counted: `PromoteComposite` excludes it in the original exact comparison.
The only individual removal is `PromoteComposite`: it first checks the same
hash, then retains the original exact slot comparison, decrements the count
only on a full-list match, and moves that slot to `m_deferred` in its original
order. The remaining mutation swaps the entire composite tier into the
active tier; it clears the now obsolete hash map at that swap. There are no
other `m_deferred_all` writes in this source tree.

Thus, while the composite tier is pending, a missing hash implies there is
no exact matching **promotable** slot. A hash collision can cause an extra scan,
but cannot promote a wrong slot because the exact comparison still governs
the move. The variant adds no search-window greedy choice and does not
change slot insertion order or tier order. The argument depends on the count
invariant at those mutation sites; it is not a substitute for runtime tests.

The focused [identity receipt](promotehash-identity-complete/report.md)
matches 13 EDF play/depth-8 jobs, and the breakpoint unit screen passes all
10 cases. The later [FIT replay control](promotehash-fit-replay-control/report.md)
passes the full unit suite after the same test-only correction as the fixed
candidate. The [simultaneous perf samples](aa1523401-simultaneous-perf/report.md)
support the scan hotspot diagnosis but do not measure an end-to-end saving.
