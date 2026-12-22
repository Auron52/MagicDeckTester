# Corrected on-the-play Cantrips functional qualification

Source a162c1aa0a2f2d8edf6648788d455ce7c68fee43, test
18ce84988f058b69ccd223b61e361485b97d1d11, built at a15a2a471.
Explicit on_the_play=true now matches the seven-card T1 deal and skipped T1 draw
in the paid native Ring history. Runtime is unchanged from earlier qualification.
Official ./build.sh release built mtg, mtg-analyze, mtg-regression-test,
mtg-cantrips-test and mtg-test. All eight checks exited normally with zero failures:
paid Ring1/240; focused83 default/allfourON; full5483 baseline/default/allfourON;
human21/4625 and unpruned21/6169. Full assertion counts4000223/4000223/4000222.
Exact commands/environment, binary hashes and log hashes are in the receipt,
qualification driver and wrapper. Binary copies remain in the persistent build
volume, not git. Historical earlier fixture negatives and v1 green evidence are
preserved in their original ledgers/logs.

Functional qualification only. No final profile, large paired quality,
Hinata <=3x cost gate, viewer, Codex-play, regression admission or adoption claim.
A newly found passive scheduled-opponent-spawn forecast issue is still under
static investigation; this green fixture set does not cover that issue.
