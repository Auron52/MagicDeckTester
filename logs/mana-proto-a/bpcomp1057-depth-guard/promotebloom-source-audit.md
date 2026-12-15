# Compact pending-slot filter: source invariant audit

This is an audit of the isolated Bloom variant `e3dda2fa6`, engine source tree
`df3e80b5394b42bbcee244283460064360e0ae4a`. Its only engine delta from
the hash-index variant is in `src/ai/TurnSolver.cpp`. It remains an experiment.

`PendingBloomMaybe` is a **negative filter** for `PromoteComposite`. A false
positive still reaches the original exact comparison of template, occurrence,
full-slot marker and prefix. To avoid a false negative, every full slot in
`m_deferred_all` must have its three filter bits set while it is pending.

- `DevSeqCanonDrop` marks a `parent_all` full slot before appending it to
  `m_deferred_all` (line 105816). Its separate rank-0-only slot has `kcap=1`,
  never calls promotion, and is not marked (line 105837).
- `DevSeqOpen` marks a `composite` full slot before appending it (line 105871).
  These are the only two full-slot append sites in this class.
- On growth, `PendingBloomInsert` rebuilds the new bit vector from every
  existing `m_deferred_all` slot with `kcap<0`, then marks the new slot before
  its caller appends it (lines 105761–105772). The vector begins at 2,048
  64-bit words and grows to at most 8,388,608 words, or 64 MiB.
- Successful promotion removes the exact full slot and decrements the count;
  its bits remain set until a rebuild or tier swap (lines 105776–105785).
  Stale bits can cause extra scans, but cannot hide a pending slot.
- When the composite tier becomes active, `m_deferred_all` swaps into
  `m_deferred`, and the filter and count reset together (lines 105227–105231).
  No full slot remains outside the active wave at that point.

`PendingBloomMark` and `PendingBloomMaybe` compute the same three bit positions
from the same full-slot hash and vector size. Therefore a negative result
cannot skip an exact match under the insertion, growth, promotion and tier
transitions above. This is a source-level invariant, not a proof of all runtime
behavior. False positives and vector growth may cost CPU or memory.

The [unit screen](promotebloom-unit-screen/report.md) passes all 4,867 cases.
The [focused identity archive](promotebloom-identity-complete/report.md) checks
13 EDF play/depth-8 jobs, including all win turns, digests, units and forecast
divergences. Broad same-seed identity, end-to-end CPU and the older Alchemist
1523401 recovery verdict remain open. No default or adoption state changed.
