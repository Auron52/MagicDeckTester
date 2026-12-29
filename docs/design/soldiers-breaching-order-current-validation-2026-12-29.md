# Soldiers and Breaching Dragonstorm: current-source order validation

Both complete orders were USER-approved on 2026-10-14 and enabled by default
on 2026-10-15. The original full record is
`docs/design/soldiers-breaching-cast-order-2026-10-15.md`: Soldiers had no
slower game in 59,000 paired games across shipped, d3 and d0 cells;
Breaching Dragonstorm had no moved win turn in 45,000 games. The current
`--cast-order-report` still prints 17 distinct approved nonland ranks for
Soldiers and seven for Breaching Dragonstorm. The guarded-source unit and
scenario gate, including their order checks, passed.

## Fresh paired check

Binary: `build/scratch/phantom/mtg.ph4` from guarded source `1d37e0e50`.
The shipped profile and value play were used at depth 5 / 20 ms. Each
deck's only changed flag was its order flag (`MTG_SOLDIERS_ORDER` or
`MTG_BREACH_ORDER`); all other defaults were the same. Standard had 1,000
pairs per deck, 2HG had 500 pairs per deck with 30 starting life and two
opponent heads. Seeds start at 9740001/9750001 for Soldiers standard/2HG
and 9760001/9770001 for Breaching Dragonstorm. The pairs share each
game's seed and index.

| Deck and format | Pairs | Order faster | Order slower | Changed play digest | Search units on/off | CPU on/off |
|---|---:|---:|---:|---:|---:|---:|
| Soldiers standard | 1,000 | 9 | 0 | 474 | 0.96203 | 0.95953 |
| Soldiers 2HG | 500 | 8 | 0 | 288 | 0.98626 | 0.98911 |
| Breaching Dragonstorm standard | 1,000 | 0 | 0 | 0 | 1.00000 | 0.99249 |
| Breaching Dragonstorm 2HG | 500 | 0 | 0 | 0 | 1.00000 | 1.00000 |

Every Soldiers gain is one turn; neither deck has a slower game to replay.
Breaching's shipped-play identity is expected: its order becomes relevant
on later turns with more than one hand cast, exercised by the unit and
scenario cases and by the earlier d0 census. The paired manifest, logs
and per-game wins are in `build/scratch/soldiers-breaching-current/`.

**Verdict:** both complete USER-reviewed orders remain enabled and pass
their current-source check. No order change is proposed.
