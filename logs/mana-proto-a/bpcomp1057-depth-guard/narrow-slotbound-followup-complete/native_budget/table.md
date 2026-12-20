# Native at more budget vs A (six A-gain decks, seven blocks, net turns vs original d5 b20)

| Deck | nb30 net (earlier/later) | nb40 net (earlier/later) | S10 net | S10P net | CPU nb30 | CPU nb40 |
|---|---:|---:|---:|---:|---:|---:|
| AccomplishedAlchemist | -31 (33/2) | -49 (51/4) | -46 | -34 | +22.9% | +40.4% |
| EldraziDisplacerFlicker | -19 (23/4) | -29 (34/5) | -21 | -16 | +13.4% | +21.9% |
| Elves | +2 (0/2) | +0 (0/0) | -119 | -118 | -2.4% | -1.8% |
| Bruna | -31 (33/3) | -47 (48/2) | -4 | -4 | +28.6% | +63.8% |
| NivMizzetCombo | -155 (169/15) | -245 (262/20) | -5 | -5 | +45.7% | +80.4% |
| Beasts | +0 (0/0) | -20 (20/0) | -3 | -3 | +35.3% | +59.1% |

Totals: {'nb30': -234, 'nb40': -390, 'S10': -198, 'S10P': -180}
Six-deck CPU vs nb20 (1542000, same batch): {'nb30': 28.3, 'nb40': 50.7}
Identity (nb20 vs original 1542000): 31 digests differ [('Elves', '1542528'), ('Bruna', '1542012'), ('Bruna', '1542157'), ('Bruna', '1542676'), ('Bruna', '1542769'), ('Beasts', '1542118'), ('Beasts', '1542189'), ('Beasts', '1542275'), ('Beasts', '1542309'), ('Beasts', '1542360')]

Overlap with S10's earlier games (nb40 vs S10, same seven blocks): AA A-earlier 47 / nb40-earlier 51 / both 5;
EDF 22 / 34 / 6; Bruna 5 / 48 / 0; Niv 4 / 262 / 1; Beasts 3 / 20 / 0. So budget and A gain on mostly DIFFERENT games:
A's AA/EDF gains are not what native gets from more budget (consistent with the a-benefit L1 model gap), and the two are
additive. Route offset of the explicit d5 b20 settings vs the default play policy (1542000): 31 digests differ (Beasts 26,
Bruna 4, Elves 1), net +5 turns (Beasts +4, Bruna +1); AA / EDF / Niv identical.
