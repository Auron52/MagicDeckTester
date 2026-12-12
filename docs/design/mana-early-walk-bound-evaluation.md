# Early walk bound: evaluated and removed

## Question

Could A's conservative resource bound reject selections above the original
scalar ceiling before the native payment checks, reducing the extra work that
pushes Gods1060172 and Cyclone1060419 past their finite search budgets?

## Experiment 942–947

The temporary default-off `MTG_AUGMENT_WALK_BOUND_FIRST` applied only to the
A-expanded portion of all three walks. Native selections below the original
ceiling, unknown bounds, human inspection and the existing audit paths remained
available. Tests checked payable ritual, Aura, untap and life-fuel selections,
scaled-land fallbacks and the useful filter-fuel continuation with the flag both
off and on. Build945 and focused tests passed; full946 passed 4,861 cases and
3,858,455 assertions, with no skips.

Finite947 compared original, A without the flag and A with it for both target
games. Every outcome, digest, work count and final fingerprint remained exact.
Gods A still wins turn 7 using 146,481 units; Cyclone A still wins turn 5 using
56,556 units. Gate queries decrease, but that does not establish CPU savings.
No isolated timing comparison was performed.

## Decision and limits

The experiment did not repair either target or reduce measured work. Its source
and tests were removed using the archived, hash-checked reverse patch. There is
no retained flag or new prune. This rejects the experiment for this objective;
it does not establish that the underlying computation can never save CPU.

Reconsider only with a concrete profile showing expensive native checks above
the original ceiling, a measured cost benefit, and a sound condition for any
negative cut. A model refusal alone cannot establish engine impossibility.
The existing nonbinding-capacity shortcut is a separate implementation.

Evidence: `logs/mana-proto-a/bound942-947-evaluated/` (43 verified members),
including canceled942, failed943/944, corrected945, full946 and finite947.
Archive SHA256:
`a9ff184490324d606ad35d2ce557a782e6700ed33dbb42c7419ef3e3f6a9ab0c`.
