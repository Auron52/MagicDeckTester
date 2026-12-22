# One-applier adoption evidence (2026-12-22)

Branch `wip/one-applier-20261221`, source head `b865f33b8`. The shared branch, defaults, profiles, ground truth, and references have not been changed. This report records the evidence for the user's step-5 adoption decision; `step4-report.md` contains the executor-deletion trace and payment details. Scratch `$S` is `/workspaces/MagicDeckTester/build/scratch/one-applier`.

## Pooled matrix on the narrowed one-applier binary

The full `test/regression.sh --both` run completed 818 jobs (221,879 scheduled games) with `MTG_POST_APPLY_ORACLE=1` and rollout audit enabled. It passed all 5,326 local unit cases / 3,887,258 assertions, 796/796 scenarios, 1,132 strict viewer references with zero play drift or enum gaps, and the two require-beat references. The harness exited 1 because GT has not been accepted: 190/311 smoke and 334/507 regression fingerprints pass. Output: `$S/payguard3-both.log`, `$S/payguard3-both-pa.jsonl`, `$S/wins-payguard3-{smoke,regression}`.

| Sample | Comparison | Games | Old mean | New mean | Delta | Slower / faster | Loss change |
|---|---|---:|---:|---:|---:|---:|---:|
| Searched smoke | old executor | 17,430 | 4.609868 | 4.609581 | −0.000287 | 0 / 5 | −2 |
| D0 smoke | old executor | 78,100 | 5.634059 | 5.622292 | −0.011767 | 542 / 1,087 | −259 |
| Searched regression | committed GT | 48,242 | 4.529704 | 4.529642 | −0.000062 | 4 / 6 | −1 |
| D0 regression | committed GT | 78,100 | 5.639846 | 5.627810 | −0.012036 | 547 / 1,112 | −267 |

Means use the loss-penalized score, unwon = 9; lower is better. The smoke searched gains are Buyback d5, Niv d5, Treasure Hunt 2HG d5, Shades d3, and Hinata d5. The four slower searched regression rows are three Maze's End seeds: 2012 (d3 and d5), 1073, and 3115. The old executor reproduces the committed wins at their original settings. At d8 b0, both binaries win on T5, T5, and T6 respectively, so each slowdown recovers.

## Payment and correctness

The final smoke payment comparison `$S/pa-compare-payguard3-smoke.txt` finds zero new `DOMINATED` or `UNPAYABLE` labels in games whose GT outcome did not move. It lists 14 changed `END-FLOAT` labels: 11 games have lower unused mana, two Hydras games move an equal +1 green from main 2 to main 1 with the same board after main 2, and one Shades game adds +1 black on turn 3 with the same visible actions, life totals, and T5 win. The exact-label handoff bar is therefore still 14; this exception needs explicit review. `END-FLOAT` is informational in `PostApplyOracle.h`.

For the 86,221 smoke games with identical old/new wins records, no game gains a DOMINATED or UNPAYABLE payment. Their totals fall from 869 to 677 and 3,080 to 72 respectively. Total END-FLOAT units fall from 55,598 to 55,484; only Shades seed 1523 rises, from 2 to 3 across the game. The oracle's independent untapper fix eliminates 915/915 Alchemist and 2,116/2,116 Jumbo d0 UNPAYABLE reports on their 1,000-game smoke seeds without changing mean scores or END-FLOAT counts. The oracle remains separate from the payer.

## Held-out play-setting A/B

The fresh-seed paired A/B from `$S/rp/heldout-play-1562001.json` completed 1,000 games per deck on each binary, nine shipped d5 play settings and 9,000 exact seed/game-index pairs. The arms ran one at a time without payment-audit flags. Input hashes are in `$S/rp/heldout-inputs.sha256`; the paired calculation and all slower seeds are in `$S/rp/heldout-compare.txt`. Delta is new minus old, so negative is better. SE is the standard error of the *paired* loss-penalized game deltas.

| Deck | Old mean | New mean | Delta ± SE | Slower / faster | Losses old → new |
|---|---:|---:|---:|---:|---:|
| Buyback | 6.619 | 6.615 | −0.004 ± 0.002 | 0 / 4 | 173 → 169 |
| EDF | 4.014 | 4.013 | −0.001 ± 0.001 | 0 / 1 | 1 → 1 |
| Extra Turns | 4.740 | 4.736 | −0.004 ± 0.0035 | 1 / 3 | 10 → 9 |
| Hinata | 5.422 | 5.423 | +0.001 ± 0.001 | 1 / 0 | 11 → 11 |
| Maze's End | 5.358 | 5.360 | +0.002 ± 0.002 | 3 / 1 | 17 → 16 |
| Niv | 4.526 | 4.526 | 0.000 ± 0.0014 | 1 / 1 | 1 → 1 |
| Shades | 5.316 | 5.314 | −0.002 ± 0.0014 | 0 / 2 | 4 → 4 |
| Treasure Hunt | 4.034 | 4.028 | −0.006 ± 0.0042 | 0 / 3 | 8 → 7 |
| Treasure Hunt 2HG | 4.376 | 4.368 | −0.008 ± 0.0035 | 0 / 6 | 16 → 15 |
| **Equal-deck pooled** | **4.933889** | **4.931444** | **−0.002444 ± 0.000831** | **6 / 21** | **241 → 233** |

The six slower games are Extra Turns seed 1562592 (T4→T5), Hinata 1562782 (T5→T6), Maze's End 1562080 (T4→T5), 1562109 (T3→T4), 1562193 (T7→T8), and Niv 1562905 (T3→T4). Hinata already recovers exactly at d8 b0: both binaries win T5 with the same play digest. The other five d8 b0 checks are running in the small lane. The positive Hinata and Maze's End mean deltas are measured, though each is about one paired SE and could be sampling noise; they require explicit consideration in the adoption decision.

## Path coverage

A 20-game Treasure Hunt `MTG_NC_SEARCH=1` probe at d5/b20, K4/depth1, gave identical per-game win turns and mean 4.65 on old/new. The separate 1,000-game paired NC sweep at that setting (`$S/rp/nc-th-1565001.json`) finished on both binaries: loss-penalized mean **4.748 → 4.728** (delta −0.020 ± 0.0079 paired SE), 11 slower / 30 faster, losses 37 → 34. The per-game comparison is `$S/rp/nc-th-compare.txt`. This opt-in policy has different decisions; the result checks path operation, not shipped play quality. A documented Coin Flip seed 3015 at d5/b20 selected an observed suffix and won T5 on both binaries, but neither trace showed a completed observed-native replay. The focused observed-native unit path passes; production overnight coverage remains open. The deck-scoped Coin Flip overnight tier is running now.

## Decision still pending

Windows CI for the narrowed source head is building; the previous source run passed. No GT acceptance or shared-branch landing has been attempted. After the slower-game checks, Coin Flip coverage, and CI are recorded, the user must decide whether to accept the exact END-FLOAT exception and the small positive held-out deck means, and adopt the one applier. The single-payer native-versus-A experiment then follows the lexicographic intent ranking in the handoff and the design in `logs/mana-proto-a/a-partial-line-study/report.md`.
