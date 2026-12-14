# Composite breakpoint guard: complete fresh held-out population

The comparison-only candidate completed all 69 decks on fresh seeds
1524000–1524999, 1,000 seeds per arm per deck (13,800 ten-game jobs;
138,000 games). The engine exited 0; the analyzer verified every job,
per-game win/unit pair, input hash and paired seed before writing the result.
The launched manifest SHA-256 is
`8807dee4a735f652f01b95fb45bf89a9bcc412b407b018309fbaba4ae21fafc7`,
identical to the [prepared manifest](../full-prep/report.md). Candidate
source commit `65b01c460907d8097e881b4e9a3efae545d79f9c`, `src` tree
`949c0e3d77b59231a04f6c6305b34a6a76b31b12`, binary SHA-256
`bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4`.
Both arms enabled `MTG_BP_DEV_SEQ_ALL=1` and
`MTG_DVS_DEFER_DEPTH_GUARD=1`; only the A arm enabled the seven prototype
mana flags in the manifest. Neither shared defaults nor ground truth changed.

## Quality and cost

| Measure | Result |
|---|---:|
| Deck means better / tied / worse under A | **5 / 64 / 0** |
| Games earlier / later / recovered / lost under A | **35 / 6 / 1 / 0** |
| Same-turn digest changes | 426 |
| A/original in-game thread CPU | **1.06650** (104,220.3 / 97,721.7 s) |
| A/original deterministic units | 1.00134 (1,589,282,227 / 1,587,148,976) |
| Forecast-divergence lines | 30 lines, 15 seeds; all 15 in both arms |

The five improving decks are Elves −16 summed win turns, Eldrazi Displacer
Flicker −8, Bruna −4, Niv-Mizzet Combo −2 and Unpredictable Cyclone −1.
Accomplished Alchemist is net zero with five earlier and five later games.
Gods and Jumbo Cactuar are also net zero in this seed block; this new block
does not erase the older frozen i137 Jumbo Cactuar losses. Bruna seed 1524497
is the one A-only recovered win: original unwon, A turn 7.

The CPU ratio compares A with original **within this candidate binary**.
It does not measure the causal cost of the composite change against frozen
i137 on identical seeds. The matched [q1 check](../q1-complete/report.md)
found candidate units about 7.4% higher than i137 in each arm and no
worsened q1 game, but its job CPU comparison ran under different loads.
Deck CPU A/original ratios here include Accomplished Alchemist 1.432,
Bruna 1.269, Eldrazi Displacer Flicker 1.207, Elves 1.266 and Jumbo
Cactuar 1.226. The total ratio is not a bound for any one deck.

## Unlimited recovery gate

The six later A games are Accomplished Alchemist 1524012, 1524063,
1524479, 1524804 and 1524885, plus Eldrazi Displacer Flicker 1524845.
The [exact candidate d8/b0 replay](recover/edf1524845/) of the EDF game
finished with engine exit 0, one CLI depth/budget banner and no forecast
divergence. A wins turn 3 with digest `a08d5b3adcf68345` and 7,841 units,
recovering the original play-settings turn-3 win from A's turn 4. The five
Alchemist later games remain **unverified at d8/b0**. Separately, the frozen
i137 fresh1059 six Alchemist later games remain open: its first seed
1523401 is in a one-worker profiled depth-8 run after 16 GiB and 30 GiB
attempts ended at memory caps without a win row. A cap exit is inconclusive.

**Recommendation: hold adoption.** This candidate passes the per-deck
net-≤0 bar in this complete held-out block, and its EDF later game recovers,
but the strict gate requires every later A game to recover at d8/b0. The
Alchemist verdicts are still owed. The previous Jumbo Cactuar budget losses
and the composite's causal CPU cost also need resolution before adoption.

`result.json`, `all-games.json.gz`, `main69-table.md`, `manifest.json`,
`meta.json`, `batch.out`, compressed stderr, all 27,600 per-job win/unit
files in `wins.tar.gz`, the wall report, FD lines and their SHA-256 receipt
are archived here. The EDF replay includes its exact manifest, metadata,
win/unit files, trace and streams with a separate receipt.
