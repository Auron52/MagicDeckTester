# Hydras 1541284: turn-six Nissa continuation is the first play split

2026-12-16. The [fresh alpha/Bloom population](../full-alpha-bloom-1541000-complete/report.md)
has a single Hydras slowdown: original T6, A T7 at shipped play settings.
This archive replays both arms on the same PGO+LTO binary with action
traces, then repeats them as isolated one-game jobs with print-only
turn-six full-search traces. The verifier checks that every play win,
digest and unit row exactly matches the complete population and that
neither trace produces a forecast divergence.

The first committed action difference is **turn 6, first main**, after
eleven identical actions: Forest, Search for Tomorrow, eight draws and
Garruk's −3 draw ability. The original casts Nissa, Who Shakes the World,
uses her +1 to animate and untap a Forest with three +1/+1 counters, and
attacks for lethal from opponent life 17. A casts another Search for
Tomorrow and Three Visits, then attacks to opponent life 3. It wins on
turn 7.

The isolated `MTG_FSW_TRACE=1`, `MTG_FSW_TURN=6` logs have **4,568
identical search-trace lines** in both arms before the original alone
prints one winning breakpoint-wave continuation for Nissa (`after=0`,
`kill=1`). This locates the quality loss at the turn-six continuation
search, not at the earlier mulligan or turn-five actions. The print
surface does not show whether A generated the Nissa continuation and
ran out of budget before it, or never generated it. That distinction is
the next diagnosis; this archive is not a source repair.

The [exact recovery](../full-alpha-bloom-1541000-recover-complete/report.md)
finds T6 under A at depth 8/budget 0. An alpha-1.10 control preserves
the T6/T7 play rows, digests and units exactly, so alpha 1.26 did not
cause the fresh deficit. Hydras remains +1 on its held-out block and
adoption remains **HOLD**.

Run `python3 verify-archive.py` and `sha256sum -c SHA256SUMS` here.
