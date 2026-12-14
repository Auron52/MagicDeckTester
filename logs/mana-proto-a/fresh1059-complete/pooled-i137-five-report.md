# Frozen i137 held-out cohort

`fresh1049`, `fresh1051`, `fresh1055`, `fresh1057` and `fresh1059` all use
source tree `af72a96edba169359c4d9b0ca5653be1109c6c9a` and frozen binary
SHA-256 `9a0abbc0105df56ab488eb4e40040bee9ce5bb2b28570db5a1057d8f760379af`.
Together they cover 69 decks × 5,000 matched held-out seeds per arm:
345,000 paired games, 690,000 games total. `pooled-i137-five.py` recomputes
the result from each archived `all-games.json.gz`, checks every population's
source/binary and each per-deck delta against its `result.json`, and scores
an unwon `wt=-1` as turn 9.

| Cohort result | Value |
|---|---:|
| Decks better / tied / worse | 8 / 59 / 2 |
| Original in-game thread CPU | 497,141.953 s |
| A in-game thread CPU | 531,151.460 s |
| A / original CPU | 1.068410 |

The two worse decks are JumboCactuar +2 and UnpredictableCyclone +1 summed
turns. Among the gainers, Elves is −81, EldraziDisplacerFlicker −21,
AccomplishedAlchemist −11 and Bruna −8. NivMizzetCombo is −1. The strict
no-worse-deck adoption gate fails on the current binary cohort as well as
the full eight-population pool.

The largest absolute CPU increases are AccomplishedAlchemist +3,736.2 s
(1.460×), EldraziDisplacerFlicker +3,644.3 s (1.344×), Gods +2,952.3 s
(1.057×), UnpredictableCyclone +2,803.3 s (1.166×) and Snow +2,314.9 s
(1.093×). The whole-cohort increase is 34,009.5 s of in-game thread CPU.
This is a current-binary estimate; the eight-population pool mixes i134,
i135 and i137 and has a 1.0713 ratio. Exact integer sums and all 69 deck
values are in `pooled-i137-five.json`.
