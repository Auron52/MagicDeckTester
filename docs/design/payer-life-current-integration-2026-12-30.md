# Payer-life integration on the current goldfish branch

**Status:** Work branch only (`wip/payer-life-integrate-20261230`, merge
`9911e14c9` on shared `10c0f8e05`). The user chose the 1v1-only default and
requires its CPU cost to stay reasonable. The current goldfish branch has no
representative true-1v1 control-mode game, so the 1v1 CPU landing gate remains
open. The source branch's measurements and full design are in
`.claude/worktrees/payer-life/logs/payer-life/report.md`.

The merge kept both independent newer rules at each conflict: the current
damage-replacement funnel and lethal-tap memo alongside the life hold; the
current oracle's pre-reveal-point check alongside the life reveal check; and
the current reviewed-order slots alongside the life release slots. The held
minimum-pain solve now prices its source sets with
`dmgev::TapSelfDamageNow`, matching the current damage-replacement rule.
The integration tree omits the source branch's large measurement logs; those
remain available on `wip/payer-life-20261227`.

Release `mtg` and `mtg-test` built successfully with `MTG_PGO=0 ./build.sh`.
The focused life-release unit selection passed **9 cases / 636 assertions**.
A same-binary 10-game paired check on each of Melira Pod, Eldrazi Displacer
Flicker, Selesnya Lifegain, Fungus, and CMC Burn matched win turns, play
digests, and work counts exactly between `MTG_LINE_PAYER_LIFE=0` and the
1v1-only default arm. This checks that goldfish routes around the release.

A separate older-binary/current-binary comparison matched the first four
decks. CMC Burn was not a valid cross-binary identity cell: the older binary
used its default depth-5 play setting, while the merged binary selected the
current value-play depth-6 setting from the same sidecar. The same-binary
paired CMC Burn cell above is the relevant routing check. Logs and manifests:
`build/scratch/line-payer/payer-life-merge-{identity,route}.*`.

The full unit executable passed **5,716 cases / 4,098,168 assertions** on the
merged source. Before shared landing:
verify the payer and oracle on current-source regression
cases, measure paired CPU in representative 1v1 control-mode games after that
mode is integrated, and rerun the landing gates on the then-current shared
source. The unit's focused 1v1-style board proves routing, not full-game cost.
