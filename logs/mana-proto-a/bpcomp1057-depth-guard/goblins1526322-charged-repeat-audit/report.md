# Goblins 1526322: charged repeated keys return identical plan lists

2026-12-16. A print-only exact-list probe on isolated source
`a80316e31d2c466bb4111e0b6284de00c20991f7` (source tree
`2b14f1f62b21247c078bdab01c39b9c0e269ebe4`) compared every
small, charged, budget-reading repeated breakpoint list with the first
list for its exact key. The optimized Release binary SHA-256 was
`7a980d1cad71198d971f63724f5fa4fb72ee523716539f98ba154456c500fc27`.
The paired manifest and composite flags match the
[projected-enumeration attribution](../goblins1526322-projected-enum-attribution/report.md),
with one arm per process so the thread-local summary is arm-specific.
Both arms reproduce the published turns, digests and deterministic units;
the A turn-two depth-two pass still reaches 54,002/54,000 units.

| Arm | Charged budget-reading derivations | First exact keys | Repeats | Exact list matches | Repeat odometer visits |
| --- | ---: | ---: | ---: | ---: | ---: |
| Original | 8,388 | 439 | 7,949 | 7,949 | 78,588 |
| A | 7,521 | 231 | 7,290 | 7,290 | 141,688 |

There are **zero exact-list differences**, zero lists above the probe's
256-plan cap and zero keys beyond its 4,096-key cap in either arm. The
repeat counts and odometer visits exactly match the existing
`MTG_BP_REENUM_CENSUS` `why=0x230` class. The comparison uses
`SameBpListExact`, which checks each complete `Plan` in order, with fold
group labels compared under consistent relabeling. The probe changes no
cache admission, search charge or play decision.

This makes state-keyed plan-list reuse a **specific CPU candidate** for
reducing redundant Goblins enumeration. It does not establish a safe
cache repair: the repeated derivations charge decision units and read
budget predicates, and those charges affect the finite-budget cutoff.
Reusing the list while replaying equivalent charges would leave the
observed A T4 quality loss intact. Recovering that T3 needs a better
search schedule or a separately justified repricing of repeated work.
The 141,688 A visits are whole-game repeat visits, not a claim that all
are removable or that they equal the 7,064 billed-visit turn-two gap.
The next CPU source test must separate invariant list construction from
budget-dependent work, preserve exact budget billing and side counters,
then measure a saving under matched load. Any quality repair must also
show the original T3 witness, all A gains and broad held-out quality.
The current combined candidate and **HOLD** verdict are unchanged.

Run `python3 verify-archive.py` and `sha256sum -c SHA256SUMS` in this
directory to check the retained raw results.
