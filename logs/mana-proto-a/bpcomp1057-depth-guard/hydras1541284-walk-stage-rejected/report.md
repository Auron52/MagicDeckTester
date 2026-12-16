# Hydras 1541284: staging inside enumeration does not recover T6

2026-12-16. A default-off `MTG_AUGMENT_WALK_STAGE` probe on isolated source
`aa9ccf39e` (`HEAD:src` `ec92b16267ad588ca80b0ada7cc8567913cf04bf`)
queues selections above the original scalar mana bound and evaluates them
after the selections inside that bound. The queue is capped at 65,536
selections; at the cap it flushes and resumes ordinary order. The optimized
Release binary SHA-256 is
`ae7332a9c144970515f609d5f5f0d473b16a14b4594f9fefee4c2deb00dfc5bd`.
The source also contains earlier default-off group-bound and print-only
capacity probes. Neither is enabled here.

The same one-game A manifest and shipped depth-5/20-ms profile as the
[Hydras budget attribution](../hydras1541284-wave-budget-probe/report.md)
ran one thread under `box_lane`, with the new flag explicitly set to 0 and
1. Flag off reproduces the published A row exactly. Flag on is also **T7,
digest `5fd39a5667e61cd5`, 77,389 units**. This is a failed local quality
repair. No CPU conclusion follows from these two one-game timings.

The reason is the level of scheduling. The turn-six deficit is billed as
11,109 enumeration-charge units in A before the breakpoint-wave phase.
Reordering selections *within* each enumeration does not lower that
completed call's charge. A useful schedule change would need to reserve
decision budget for breakpoint waves or reduce actual emitted enumeration
work; this probe establishes neither. The source stays isolated and
default-off. The current candidate and adoption **HOLD** are unchanged.

Run `python3 verify-archive.py` and `sha256sum -c SHA256SUMS` here to verify
the retained rows and files.
