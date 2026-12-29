# 1 Drop Burn: reviewed full order validation

**Status:** USER-reviewed, enabled, validated. The USER approved the
one-card-per-row order and its Grim Lavamancer and Sunbaked Canyon
activation placement on 2026-11-18, then approved the held-card main-2
exception and conditional earlier Fireblast with automatic red float on
2026-11-19. The full history and prior 10,810-pair order A/B are in
`docs/design/analysis-1 Drop Burn.md`.

The current 60-card main deck still has twelve distinct nonland cards.
On the Phantom guarded-source baseline, `--cast-order-report` lists
twelve distinct ranks, in the approved order: Goblin Guide, Monastery
Swiftspear, Vexing Devil, Grim Lavamancer, Boltwave, Chain Lightning,
Lava Spike, Lightning Bolt, Rift Bolt, Fireblast, Needle Drop, Skewer
the Critics. Fireblast's conditional earlier rank 28 is active. The
Grim Lavamancer face activation runs before Needle Drop/Skewer when it
enables them; Sunbaked Canyon's sacrifice-draw stays after the main-1
casts. The latter two are actions outside the static card-rank table.

The isolated current-source paired check held all other flags fixed and
changed only `MTG_ONEDROPBURN_ORDER`, using the shipped value-play
setting and fresh seeds. In 1,000 standard pairs the approved order
won 13 games a turn earlier and 5 a turn later, for a net 8-turn gain;
649 games changed play digest, work units fell 39.644%, and CPU fell
41.096%. In 500 2HG pairs it won 12 earlier and 4 later, also a net
8-turn gain; 355 changed play digest, work units fell 21.429%, and CPU
fell 18.635%. All nine shipped-setting slower games tied the win turn
when replayed at depth 8 with unlimited budget. The approved order
remains default ON. Current-source artifacts are under
`build/scratch/onedropburn-order-audit/`.
