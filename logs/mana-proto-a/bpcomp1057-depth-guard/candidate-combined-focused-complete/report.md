# Fixed-candidate combined repair: focused source controls

Candidate branch `wip/mana-proto-a-candidate-combined-20261216` descends from the published fixed-composite source `841e0598e`, with the default-off haste split and EDF empty-main mirror. The PGO+LTO binary source stamp matches its committed source tree. Both repairs are enabled only for these comparison runs.

The 84-job, 42-paired-seed flags-off control exactly reproduces the published Jumbo and sixth-block losses. With both repairs enabled, only three win turns change, all in the A arm: Jumbo 1519021 T5→T4, Jumbo 1533316 T5→T4, and EDF 1534977 T4→T3. All original-arm win turns and every other focused win turn are unchanged. The raw check reports three changed digests and four changed unit rows. Both runs exited 0 with no forecast divergence, haste-split violation, or memory-cap line.

A fresh 69-deck, ten-seed-per-deck smoke ran the same 1,380 games with the haste cut in verification mode and then enabled mode. All win turns and digests match. Only two A-side Jumbo unit rows change; no old-arm row changes. Both runs exited 0, with no forecast divergence or emitted-plan violation. This checks the cut's sampled soundness and immediate integration; it does not establish all-deck quality or CPU.

`controls.tar.gz` preserves both manifests, all four engine streams and every per-job win and unit file. `result.json` records each changed row; `meta.json` pins source and binary identities. A full fresh 69-deck population and six-block published Jumbo replay are still required before counting a deck closure. No shared default, profile, ground truth or reference changed.
