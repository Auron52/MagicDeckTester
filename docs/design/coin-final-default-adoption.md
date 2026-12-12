# Hinata default candidate for final Coin integration

This private candidate enables the two user-requested Hinata policies by default:
main-two-only casting and concrete Orchard preparation before selected Soulfire,
Crackle, or Magma Opus payoffs. It is **not a landing or an adoption verdict**.
Current-source quality, cost, individual slower-game and correctness gates remain
required before it is eligible to land.

The executable delta from `d36dbdac2c5c69c416498db96ab9696ac7ee731f` / source
`490276f9db69eacd078aeab15be597c76c7aaa5f` is exactly two existing provider reads:
`EnvOn("MTG_HINATA_PAYOFF_ORCHARD_PREP", true)` and
`EnvOn("MTG_HINATA_ALL_MAIN2", true)`. Other source changes are comments only.
The candidate source is `7a6ea0105752073f142e65ebc4cf0326136925e6`. JOINT stays off. Explicit environment `0` and
per-job arm `0` retain the comparison policy. Human/unpruned gates, concrete
mana faces, all colour choices, setup and target collectors remain unchanged.
No deck, profile, value leaf, mulligan table, reference, or ground truth changed.

Old explicit `MAIN2=1, PREP=1` has the same effective booleans as new unset/empty
defaults. Existing source490 logical outcomes and units can be reported under
that exact mapping after those measurements complete. They remain **old-source
measurements**. CPU/wall timing and binary provenance cannot be relabelled.
Keep the source490 checkout and frozen binaries unchanged.

No local compiler or engine is launched for this candidate yet. Required actual
new-source work is Release/focused/full unit builds, genuine PGO with actual
three-deck 48-game training receipts, clean-default/explicit-zero bridge checks,
scenarios, strict references and 20 actual Coin CLI terminal games. Exact-head
Windows CI is watched asynchronously: a pending run does not delay landing or
the next stage, while an actual failure is investigated before continuing. The
predeclared same-pool default bridge is 18 jobs / 1,087 games:
12 searched cost shapes (1,065 games) plus six unchanged 2M production guards
(22 games). Preserve the exact completed490 job dictionaries and compare every
physical turn/digest/unit; no stale stamp copying or PGO retag is permitted.
Any other executable/input change invalidates this narrow equivalence argument.

The private candidate also records the two default-sensitive Hinata settings in
snapshot metadata and restores them only for baseline explanatory replay. This
harness change does not alter simulator source, cards, profiles, references or
measured jobs. It preserves unset versus empty versus explicit zero. Invalid or
duplicate metadata fails explicitly, and capture/write failure aborts a snapshot.
Ten engine-free reproduction/metadata checks passed on the applied patch.

Source490 raw run directories, binaries and metadata stay immutable. After all
landing gates and the actual source7a default bridge pass, normal acceptance can
copy the actual490 binary and its original metadata. The separately reviewed
reconstruction helper then adds actual490 replay pins only to the COPIED baseline
metadata, binding the measured child ELF/environment and original metadata hashes.
It refuses raw aliases/hard links and replaces copied metadata atomically. This
is still source490 execution evidence; source7a never claims to have produced the
full209,958-game standard run. Fresh source7a build/PGO/bridge/refs are required;
CI is reported separately under the repository's nonblocking CI policy.

The first private default-on Windows run exposed four legacy RFX fixtures that
intentionally cast in main one while enabling second-main support. Those tests
now explicitly select the existing main-one escape arm and retain every payment,
target, search and live-executor assertion. The dedicated main-two policy and
automatic preparation fixtures keep their existing policy settings. This is a
test-only adjustment; simulator source7a is unchanged, and validation of the
corrected tests remains pending.
