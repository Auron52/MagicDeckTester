# Prevent Damage reviewed order trial

The USER approved Q11–Q13 in `docs/design/cast-order-review-2026-10-14.md`.
The complete proposed order and the original single-turn counterexamples are
in `docs/design/cast-order-drafts-2026-10-14/Prevent Damage.md`.

## Q11–Q12: approved cast amendment

`MTG_PD_REVIEWED_ORDER` was staged default off and changes only the existing
`MTG_PD_CAST_ORDER` path:

- Tamanoa and Purity retain rank 10. Green Sun's Zenith for Tamanoa takes
  rank 11, so its payment occurs after a hand-cast Tamanoa.
- Zenith for Dina takes drain rank 12. A fail-to-find Zenith takes rank 20.
- A plan containing both drain roles offers the canonical order and both
  Vito-first and Dina-first variants. Other casts keep their rank positions.
  This is a provider-owned two-way search, not a full cast permutation.

The focused unit pins the off arm, all Zenith slots, and the two drain
orders. The order-only arm passed the isolated disjoint check and now defaults
on. The phase experiment below remains separate.

## Q13: phase experiment remains off

`MTG_PD_ALL_M2` still defaults off. Its prior measurement missed the
end-of-main-2 pain sweep: the real executor and `ApplyPlanDirect` currently
sweep only after main 1, while `PainDeferQuery` refuses payment deferral in
main 2. The next change must move those three linked behaviors together and
retain the current main-1 behavior in the off arm. The end-of-main-2 sweep
must not hold a land for a further main phase. The combined phase trial
lost a turn on standard gi210 at depth 8 with unlimited budget. The
order-only arm excludes `MTG_PD_ALL_M2`.

## Current shared-source paired check

On the current shared source, 1,000 standard and 500 2HG paired games
varied only `MTG_PD_REVIEWED_ORDER`. Every win turn tied in both formats.
Work ratios were 1.002 / 1.003 and CPU ratios 1.056 / 1.018. This
rechecks the approved cast amendment on the integration base; the
main-phase experiment remains off.
