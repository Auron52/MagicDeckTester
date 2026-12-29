# Snow: current-source cast-order validation (2026-12-29)

The default-ON `MTG_SNOW_CAST_ORDER` implements the existing USER order
in `cast-order-drafts-2026-10-14/Snow.md`: Astrolabe, Slumber, the
distinct snow permanent ranks, and the activation order. This check
compares that shipped order with `MTG_SNOW_CAST_ORDER=0` on guarded
PHANTOM source `1d37e0e50` (`build/scratch/phantom/mtg.ph4`). Each
paired arm used the same seed, deck, profile and shipped play setting;
only the order flag varied. The 60 jobs ran in 50-game chunks on one
worker. The unapproved Slumber-before-Astrolabe amendment was **not**
part of this comparison.

| Mode | Pairs | Generic average | Reviewed average | Earlier | Later | Search units, reviewed / generic |
|---|---:|---:|---:|---:|---:|---:|
| Standard | 1,000 | 5.640 | 5.639 | 1 | 0 | 1.0013 |
| 2HG, 30 life | 500 | 6.066 | 6.068 | 0 | 1 | 1.0051 |

The only standard change was game index 408, turn 7 to turn 6. The
only slower 2HG game was index 437, turn 6 to turn 7 at shipped play
settings. Its exact two-arm replay used seed 9950438, game index 437,
depth 8, unlimited budget, 30 starting life and two opposing heads:
both arms won on turn 6. The slower game therefore recovered at the
required deeper setting. All 1,500 pairs and both replay games
completed with status 0.

The deterministic search-work totals were 60,502,057 versus
60,422,182 standard units and 49,090,464 versus 48,842,808 2HG units
(reviewed versus generic). CPU timing was collected amid concurrent
build and small-lane jobs and is not a clean speed comparison.
Manifests, per-game outcomes and logs are under
`build/scratch/snow-order-current/`. The existing reviewed order passes
this current-source quality check and remains default ON. The
Slumber-before-Astrolabe proposal in the older draft remains a
separate, unapproved amendment.
