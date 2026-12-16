# Goblins 1526322: three focused work and ordering probes

2026-12-16. Four exact two-arm one-game controls used isolated source
`5f06e1c68cb0dc0ecf06de6358ea019a53f8a14b` (tree
`ceec4bb2ffe8d67974402fd712bf3807f89ce29d`, Release binary SHA-256
`bf80a7ee02c0e4e3f106569075066effb24a2f5d605c018473c4d6740fa98c43`).
The source has three **default-off** experimental levers: a group-aware
upper bound on A's walk capacity, a Goblins provider order that sends
turn-two Pashalik Mons plans back, and a provider order that brings
turn-two Skirk Prospector plans forward. It also has print-only unsafe
walk diagnostics. The fixed composite source has none of these changes.

Every control uses the published Goblins seed, shipped 60 ms profile,
original/A job flags, composite flags and depth-7 profile. All eight games
exit 0 with no forecast divergence. The [verifier](verify-archive.py)
checks raw win/digest/unit rows against the published block and counts the
diagnostic shapes.

| Active lever | Original win / units | A win / units | A digest change? |
| --- | ---: | ---: | --- |
| None | T3 / 103,185 | T4 / 109,782 | Baseline |
| Group-aware walk bound | T3 / 103,185 | T4 / 109,782 | No |
| Pashalik back | T3 / 66,196 | T4 / 109,852 | Yes |
| Skirk front | T3 / 103,185 | T4 / 109,782 | No |

The group bound cannot tighten this seed's turn-two calls: each arm makes
380 turn-two enumerations, **none with a multi-option group**. The
original has zero unbounded walk ceilings there; A has **71**. Every
one of those 71 is an unsafe `Skirk Prospector` candidate. Its one-step
resource model reports `in-line sacrifice outlet not built` (three
candidate builds, then cached reuses). This is a deliberate conservative
model fallback, not evidence that an actual Skirk play is unpayable.
When one candidate is unsafe, A's current global scalar walk bound is
unbounded for that entire candidate list, including selections that omit
Skirk. That is the structural next target: keep every Skirk-containing
selection available while using a finite, proven bound for selections
that omit it. The split must preserve the original plan set and order at
unlimited budget before its finite-budget quality can be judged.

The Pashalik ordering cuts the original turn-two second-main decision
from 47,400 to 10,399 units but A still reaches its 54,000-unit limit
without the turn-three tail. Moving Skirk plans forward leaves both game
rows exact. Neither provider order repairs the A deficit. The group
bound also has no effect here; these focused failures reject all three
as Goblins 1526322 repairs. They have not been screened as independent
optimizations on other decks and are not proposed for integration.

This is an improved root-cause diagnosis, **not a closed net-worse deck**.
No shared default, ground truth, reference, fixed candidate source or
**HOLD** adoption verdict changed. Run `python3 verify-archive.py` and
`sha256sum -c SHA256SUMS` here to verify the archive.
