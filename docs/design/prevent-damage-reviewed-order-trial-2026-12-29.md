# Prevent Damage reviewed order trial

The USER approved Q11–Q13 in `docs/design/cast-order-review-2026-10-14.md`.
The complete proposed order and the original single-turn counterexamples are
in `docs/design/cast-order-drafts-2026-10-14/Prevent Damage.md`.

## Q11–Q12: staged

`MTG_PD_REVIEWED_ORDER` defaults off and changes only the existing
`MTG_PD_CAST_ORDER` path:

- Tamanoa and Purity retain rank 10. Green Sun's Zenith for Tamanoa takes
  rank 11, so its payment occurs after a hand-cast Tamanoa.
- Zenith for Dina takes drain rank 12. A fail-to-find Zenith takes rank 20.
- A plan containing both drain roles offers the canonical order and both
  Vito-first and Dina-first variants. Other casts keep their rank positions.
  This is a provider-owned two-way search, not a full cast permutation.

The focused unit pins the off arm, all Zenith slots, and the two drain
orders. Paired play and slower-game replays are still required. Keep the flag
off until those checks pass.

## Q13: staged, pending validation

`MTG_PD_ALL_M2` still defaults off. Its prior measurement missed the
end-of-main-2 pain sweep. This branch moves the sweep together in the real
executor and `ApplyPlanDirect`, admits payment deferral when that sweep
follows, and disables the keep-for-main-2 check at the end of main 2. The
off arm retains its main-1 behavior. Focused tests cover the held-card sweep
and a Rhox payment that benefits from deferral; build and test results are
pending. Measure the combined order and phase rule on disjoint Prevent
Damage seeds before adopting either default.
