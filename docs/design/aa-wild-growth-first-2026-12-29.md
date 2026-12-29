# Accomplished Alchemist: Wild Growth before Utopia Sprawl

The USER kept this amendment on 2026-12-29. The full Accomplished
Alchemist V2 order was already approved on 2026-11-19. Its preferred
land-Aura prefix now casts **Wild Growth before Utopia Sprawl** when both
are in the line and that sequence pays. If it cannot pay the full line
but the old Sprawl-first sequence can, the provider keeps Sprawl first.
If neither pays, Wild Growth stays first and the existing payable-order
fallback handles the line. `MTG_AA_WG_FIRST=0` restores the old prefix.

The change is isolated to `AccomplishedAlchemistProvider::ArrangeCastOrder`
and the `AA_WG_FIRST` per-job arm on the Phantom source baseline
`1d37e0e50`. The generic `(a)/(b)/(c)` cast-order prototype is absent.
The static cast-order report retains the V2 Sprawl-first ranks and now
prints the dynamic Wild Growth-first preference and payable fallback.
The earlier 15,000-game A/B and oracle census on the generic-rule branch
found zero changed win turns or census flags for this amendment; the
USER chose to retain the stated preference despite that neutral result.

The isolated branch builds in Release. Its paired shipped-setting pilot
(depth 5, 20 ms, value-play profile) ran 300 standard and 100 2HG games
per arm. Standard had no win-turn changes and four same-turn play-digest
changes; work units increased 0.010% and CPU fell 0.055%. 2HG had one
faster game (gi30, turn 6 to 5), no slower game, and three play-digest
changes; work units fell 1.013% and CPU fell 1.257%. The per-order walk
counts across the batch were 45,552 Wild Growth first, 2,101 payable
Sprawl-first fallbacks, and 144,429 cases where neither full ordering paid.
The last category remains under the existing payable-order fallback.

The exact depth-8/unlimited-budget replay of 2HG gi30 tied: both arms
won on turn 6 with the same play digest. The shipped-setting gain is a
budget-sensitive decision change, not an exact-order win difference.
The scoped regression and final oracle census remain to be done after
the Phantom source baseline lands. This is a USER-reviewed amendment to
the existing complete order, with validation still in progress.
