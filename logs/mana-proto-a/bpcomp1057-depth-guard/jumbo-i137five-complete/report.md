# Composite candidate: matched Jumbo Cactuar remeasure on five i137 blocks

This run tests whether the composite breakpoint candidate changes the
known Jumbo Cactuar play-quality deficit. It replays the **same 5,000 seeds
per arm** as frozen-i137 fresh1049/1051/1055/1057/1059, seed range
1519000–1523999, as one 1,000-job / 10,000-game batch. The exact generated
manifest was checked field-by-field against all five archived i137 manifests
and the candidate full-population Jumbo template; only job identity, seed
and game index differ. The old and A seed sets match exactly. Manifest
SHA-256: `a46450423489944476e3d4e94854c666936a2043fe85e8b8f4a23dadcb01db0e`.

Candidate source commit `65b01c460907d8097e881b4e9a3efae545d79f9c`,
`src` tree `949c0e3d77b59231a04f6c6305b34a6a76b31b12`, binary SHA-256
`bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4`.
Both arms used `MTG_BP_DEV_SEQ_ALL=1` and
`MTG_DVS_DEFER_DEPTH_GUARD=1`; A alone used the seven mana prototype
flags from its job templates. This is a comparison-only run. It used
28 workers (32 available cores) and a 12 GiB process cap to preserve
memory headroom beside the separate frozen Alchemist d8 long tail.
The engine exited 0 and the analyzer verified all 1,000 win/unit job
pairs, all 10,000 games, every input hash and every paired seed.

| Seed block | Candidate A minus original, summed win turns | Frozen i137 |
|---|---:|---:|
| fresh1049 (1519000–1519999) | +1 | +1 |
| fresh1051 (1520000–1520999) | +1 | +1 |
| fresh1055 (1521000–1521999) | 0 | 0 |
| fresh1057 (1522000–1522999) | 0 | 0 |
| fresh1059 (1523000–1523999) | 0 | 0 |
| **All 5,000 seeds** | **+2** | **+2** |

Jumbo Cactuar's candidate means are original 4.0530, A 4.0534,
paired delta +0.0004 (SE 0.000283). There are exactly two later A games,
1519021 original T4/A T5 and 1520125 original T3/A T4, with no earlier
or lost/recovered game to offset them. Nine additional same-turn digests
change. There are no forecast-divergence lines. The candidate A/original
in-game thread CPU ratio is 1.2494 (1,638.1 / 1,311.1 seconds), and
deterministic units ratio is 1.0728 (38,265,571 / 35,668,927).

The per-seed comparison to frozen i137 found one win-turn change in each
arm: seed 1519019 improves T4→T3 in both original and A, leaving their
paired difference zero. Seven digests per arm and 190 original / 188 A
unit counts differ; `vs-i137-five.json` lists every changed seed and pins
the five source archives by SHA-256. Cross-run CPU seconds do not isolate
candidate-vs-i137 overhead because machine load differed.

The exact [focused candidate replays](../full-complete/known-jumbo/)
confirm the two later games reproduce frozen-i137 play win turns,
digests and units, and both arms win at the original turn under d8/b0.
These are finite-play-budget quality losses, not unrecoverable lines.
They nevertheless make this deck **net +2 on a large matched sample**.
The user's strict per-deck net-≤0 bar fails here: +1 is not neutral.
**Recommendation: hold adoption and repair or offset the Jumbo play-budget
deficit without losing useful lines.** The composite candidate remains
comparison-only; no defaults, ground truth or clean-deck ledger changed.

This archive contains the terminal manifest and metadata, per-game data,
result/table, all 2,000 win/unit files in `wins.tar.gz`, compressed stderr,
batch output, wall report, i137 comparison and a SHA-256 receipt.
