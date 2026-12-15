# CMC Burn exhaustive mulligan profile — 2026-12-15

The user-selected 17-bucket FAST profile improves every measured case across
14,325 physical games. Both hard A/B gates pass, both replay arms reproduce
exactly, and every changed game is attributed. This is the first exhaustive
mulligan profile for CMC Burn. It does not change the decklist or card rules.

## Buckets and generation

The policy in `decks/CMC Burn/CMC Burn.buckets.json` merges:

- Autochthon Wurm, Emrakul, the Aeons Torn, Shadow of Mortality and Earthquake Dragon.
- Mountain, Stomping Ground, Sacred Foundry and Blood Crypt.
- Ziatora’s Proving Ground and Savai Triome.

These are the user's accepted mulligan approximations. Shock life costs,
off-colors, land types, discounts and other card differences remain active in
play. Draco and the blue sources stay separate.

The canonical settings screen selected generation d1/b3. The FAST sampler
finished in 8,884 seconds with 4,693,139 rollouts, covering all 155,884 seven-card
compositions and 75,832 smaller compositions, on both play/draw sides. Adaptive
cell counts are 2–30; size-seven counts are 3–30. This is not uniform R=30.
Independent coverage/count/bottom-target checks passed. Final raw data and the
profile are committed as gzip files, with verified byte-identical decompression.

Generation used source tree `c9aec00fb0c0af967049a904d9ab6256edc08f6b`, scripts
`cc85d3c2546dd9365c53839b43aa6c0834a24f52`, official PGO+LTO binary SHA256
`bdcd708a26b406decc2b56d05bb268a9baf969fcb6a0add9a059de582668ef06`, and the
17-bucket policy SHA256 `c213d2494ba45aed8dfeea3dc05eb56fa27bf9b1d931920458628f5745c3d58d`.

## Hard gates

Each canonical A/B planned 16 seeds × 1,000 games per arm and reached its existing
strong-evidence early-stop rule after four complete seed pairs. No sample or
threshold was reduced. Every completed pair favored the table.

| Gate | Baseline | Table | Delta (turns/game) | Paired t |
|---|---:|---:|---:|---:|
| KEEP, common lookahead bottoming | 4.463000 | 4.255250 | -0.207750 | -13.46 |
| BOTTOM, confound=3, common exhaustive keep | 4.529750 | 4.348000 | -0.181750 | -23.62 |

## Full adoption comparison

Averages score an unwon eight-turn game as turn nine. OFF and ON have identical
physical seed/index manifests and production play settings. All 25 individual
case averages improve; the following table pools seeds within a tier/setting.

| Tier | Setting | Games | OFF | ON | Delta |
|---|---|---:|---:|---:|---:|
| smoke | solo d0 | 1,000 | 5.7850 | 5.4610 | -0.3240 |
| smoke | solo d3 | 50 | 4.5200 | 4.2800 | -0.2400 |
| smoke | solo play | 100 | 4.4500 | 4.2200 | -0.2300 |
| smoke | 2HG play | 25 | 4.6400 | 4.3200 | -0.3200 |
| regression | solo d0 | 1,000 | 5.8970 | 5.4440 | -0.4530 |
| regression | solo d3 | 75 | 4.5867 | 4.3733 | -0.2133 |
| regression | solo play | 300 | 4.5400 | 4.3533 | -0.1867 |
| regression | 2HG play | 75 | 4.7867 | 4.6400 | -0.1467 |
| overnight | solo d0 | 8,000 | 5.8773 | 5.5258 | -0.3515 |
| overnight | solo d3 | 1,600 | 4.4538 | 4.3244 | -0.1294 |
| overnight | solo play | 1,700 | 4.4553 | 4.3218 | -0.1335 |
| overnight | 2HG play | 400 | 4.7175 | 4.5175 | -0.2000 |

Both runs passed 780 scenarios, strict reference reproduction (1,102 references,
zero play drift/board divergence/enum gaps/contract failures), and the two
suboptimal-reference wins. The 25 changed GT fingerprints are expected table
adoption changes, not a suite PASS claim before acceptance.

The unmodified `test/keep_adoption_attribution.py` replayed both sides. All
14,325 games reproduced the OFF baseline and ON run exactly. Classification:

- 6,968 changed mulligan counts.
- 4,212 changed bottom choices at the same mulligan count.
- 212 bottom-card-order changes with identical subsequent play.
- 2,933 unchanged games.
- Zero unexplained games; no bottom-method residue replay needed.

Every one of the 581 searched slower games is recorded in `all-game-review.json`:
483 changed mulligan count and 98 changed bottom choice. They compare different
starting hands; the independent keep and blind bottom A/Bs establish the policy
benefit, and every solo/2HG case improves. No searched capability was restricted.

## Baseline and evidence provenance

Before comparison, coverage grew by 525 games: regression 2HG 50→75 and four
solo overnight play rows 300→425. The OFF run preserves all 13,800 original win
turns. Ten historical same-turn digests moved under an existing post-mulligan
cache clear. Each current digest reproduced in a fresh default-setting control,
and every old digest recovered under `MTG_BOTTOM_POST_CLEAR=0`. This is a measured
attribution, not a coverage-only or exact-digest claim. No engine change or
production flag change was made. The strict original-prefix checker remains
unchanged; the forward review explicitly records its ten measured exceptions.

Baseline acceptance is native commit `7b3675920`; its test tree
`7bcb318abd430688569c2bf2d46732fddfcbf98b` was frozen for the ON comparison and
attribution. PGO build-test provenance remains `0d3eef11ffbac83c515f868f3af1ec8789eb1d2a`;
case-count/GT/doc changes do not alter the binary or play.

Complete evidence is on the persistent host drive in
`logs/CMC_Burn_mullgen/r5-adoption-preparation-20261214/`: OFF/ON tier manifests,
physical wins, fingerprints, logs, terminal reviews, ten-game diagnosis, and
`table-attribution-forward/all-game-review.json`. The latter names every changed
game and all searched slowdowns. Final trace archives contain all 28,710 files
(27,693 solo; 1,017 2HG), with every member verified against its source SHA256
catalog. The first transport's partial host copy is preserved too; only its
wrapper was retired after solo engines finished to replace slow individual-file
copying with archive transfer. No game was interrupted or repeated for that
transport change.

The definitive uncompressed profile SHA256 is
`a46dd9d5157d43832b3b755c850ea3ca19f69fb3767d8509a00471d77630d869`;
raw SHA256 is `e9ff51c11b361304616ee4e5c8a29e63256450d4aa491b8b0b0c00579267f424`.
Value-leaf generation is a later stage and is not evidence for this adoption.

## Shared integration verification

The current shared source tree `25e8bfb96a4b328d3ea800ba13ae843796f99181`
was built in Release and checked with the full smoke suite on 2026-12-15.
All 303 jobs and 93,285 physical games finished normally; all 787 scenarios
passed. The four CMC fingerprints changed as expected for table adoption, while
all 299 other cases matched current shared ground truth. The harness therefore
returned 1 before acceptance; this is not a claim that its pre-acceptance run was
green. Every one of the 1,175 CMC smoke games reproduced the frozen table-ON
run's win turn and play digest exactly, with matching physical manifests.
`cmc-burn-shared-parity-20261215-codex.json` records that independent review.

Only the 25 CMC fingerprints and their physical win logs were promoted through
the canonical, deck-scoped acceptance interface. All unrelated fingerprints,
per-game GT and prior binding notes were preserved. The global consistency
gate then passed 1,762 keys with zero stale or missing logs. The full smoke was
not repeated merely to turn the four reviewed CMC changes green.

The regression and overnight measurements remain the preserved, fully audited
`c9aec00fb0c0af967049a904d9ab6256edc08f6b` results above; they were not rerun
or represented as full measurements of the newer shared source. Later Buyback,
Anvil, Scepter, Ascension and suspend changes were reviewed for CMC relevance.
CMC's Autochthon Wurm uses the unchanged permissive convoke-provider default;
the other new guards do not apply to its card pool. The measured current-source
smoke parity supports carrying these CMC-only results forward. Later changes
remain within the normal periodic checkpoint policy for the unmeasured tiers.

The current shared base `c4b14d26e1edb95c6776bb71b46cfdcc71580bb6` passed
[Windows CI](https://github.com/Auron52/MagicDeckTester/actions/runs/49443598871).
Value-leaf generation still follows landing and a fresh current-source PGO build.
