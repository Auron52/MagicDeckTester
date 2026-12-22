# One-applier adoption evidence (2026-12-22)

Branch `wip/one-applier-20261221`, source head `d3df21c31`. The shared branch, defaults, profiles, ground truth, and references have not been changed. This report records the evidence for the user's step-5 adoption decision; `step4-report.md` contains the executor-deletion trace and payment details. Scratch `$S` is `/workspaces/MagicDeckTester/build/scratch/one-applier`.

## Pooled matrix on the final one-applier binary

The full `test/regression.sh --both` run on `d3df21c31` completed 818 jobs (221,879 scheduled games) with `MTG_POST_APPLY_ORACLE=1` and rollout audit enabled. It passed all 5,326 local unit cases / 3,887,258 assertions, 796/796 scenarios, 1,132 strict viewer references with zero play drift or enum gaps, and the two require-beat references. The harness exited 1 because GT has not been accepted: 190/311 smoke and 334/507 regression fingerprints pass. All 818 final win files, including every per-game score and play digest, are byte-identical to the prior `b865f33b8` pooled run. Output: `$S/d3df-both.log`, `$S/d3df-both-pa.jsonl`, `$S/wins-d3df-{smoke,regression}`.

| Sample | Comparison | Games | Old mean | New mean | Delta | Slower / faster | Loss change |
|---|---|---:|---:|---:|---:|---:|---:|
| Searched smoke | old executor | 17,430 | 4.609868 | 4.609581 | −0.000287 | 0 / 5 | −2 |
| D0 smoke | old executor | 78,100 | 5.634059 | 5.622292 | −0.011767 | 542 / 1,087 | −259 |
| Searched regression | committed GT | 48,242 | 4.529704 | 4.529642 | −0.000062 | 4 / 6 | −1 |
| D0 regression | committed GT | 78,100 | 5.639846 | 5.627810 | −0.012036 | 547 / 1,112 | −267 |

Means use the loss-penalized score, unwon = 9; lower is better. The smoke searched gains are Buyback d5, Niv d5, Treasure Hunt 2HG d5, Shades d3, and Hinata d5. The four slower searched regression rows are three Maze's End seeds: 2012 (d3 and d5), 1073, and 3115. The old executor reproduces the committed wins at their original settings. At d8 b0, both binaries win on T5, T5, and T6 respectively, so each slowdown recovers.

## Payment and correctness

The final pooled payment JSONL is record-for-record identical to the prior `b865f33b8` audit (62,101 records, compared as a multiset). The smoke-only comparison `$S/pa-compare-d3df-smoke.txt` finds zero new `DOMINATED` or `UNPAYABLE` labels in games whose GT outcome did not move. It lists the same 14 changed `END-FLOAT` labels: 11 games have lower unused mana, two Hydras games move an equal +1 green from main 2 to main 1 with the same board after main 2, and one Shades game adds +1 black on turn 3 with the same visible actions, life totals, and T5 win. The exact-label handoff bar is therefore still 14; this exception needs explicit review. `END-FLOAT` is informational in `PostApplyOracle.h`.

For the 86,221 smoke games with identical old/new wins records, no game gains a DOMINATED or UNPAYABLE payment. Their totals fall from 869 to 677 and 3,080 to 72 respectively. Total END-FLOAT units fall from 55,598 to 55,484; only Shades seed 1523 rises, from 2 to 3 across the game. The oracle's independent untapper fix eliminates 915/915 Alchemist and 2,116/2,116 Jumbo d0 UNPAYABLE reports on their 1,000-game smoke seeds without changing mean scores or END-FLOAT counts. The oracle remains separate from the payer.

## Held-out play-setting A/B

The fresh-seed paired A/B from `$S/rp/heldout-play-1562001.json` completed 1,000 games per deck on each binary, nine shipped d5 play settings and 9,000 exact seed/game-index pairs. The arms ran one at a time without payment-audit flags. The final `d3df21c31` replay (`$S/rp/heldout-d3df/wins`) finished all 225 chunks and is byte-identical to the prior `b865f33b8` arm across all 9,000 records. Input hashes are in `$S/rp/heldout-inputs.sha256`; the paired calculation and all slower seeds are in `logs/one-applier/heldout-compare.txt`. Delta is new minus old, so negative is better. SE is the standard error of the *paired* loss-penalized game deltas.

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

The six slower games are Extra Turns seed 1562592 (T4→T5), Hinata 1562782 (T5→T6), Maze's End 1562080 (T4→T5), 1562109 (T3→T4), 1562193 (T7→T8), and Niv 1562905 (T3→T4). All 27 changed outcomes, including their seeds and digests, are listed in `logs/one-applier/heldout-moved-outcomes.tsv`; 1,411 play digests change across the 9,000 games, with the other 1,384 retaining their win score. All six slower games recover their old win turn at d8 b0. Hinata is T5 with the same digest; the three Maze's End seeds are T4, T3, and T7 with the same digests. Extra Turns is T4 and Niv is T3 on both binaries, with different d8 play digests. The replay wins are `$S/rp/{hinata-1562782,mazesend-heldout,more-heldout}-d8b0-{old,new}`. The positive Hinata and Maze's End mean deltas are measured, though each is about one paired SE and could be sampling noise; they require explicit consideration in the adoption decision.

### Fresh confirmation of the small positive means

A disjoint 4,000-game paired block per deck (`$S/rp/confirm-play-1566001.json`) finished for Hinata and Maze's End. Its paired outcomes and the combined 5,000-game calculations are in `logs/one-applier/combined-confirm-compare.txt`; all nine changed outcomes in the fresh block are in `logs/one-applier/confirm-moved-outcomes.tsv`.

| Deck | Fresh 4,000 old → new | Fresh delta ± SE | Combined 5,000 old → new | Combined delta ± SE | Combined slower / faster |
|---|---:|---:|---:|---:|---:|
| Hinata | 5.438750 → 5.438750 | 0.000000 ± 0 | 5.435400 → 5.435600 | +0.000200 ± 0.000200 | 1 / 0 |
| Maze's End | 5.360500 → 5.361250 | +0.000750 ± 0.000750 | 5.360000 → 5.361000 | +0.001000 ± 0.000721 | 9 / 4 |

The fresh Hinata block changes 1,018 play digests but no win score. A complete 4,000-game Hinata replay on the final `d3df21c31` binary (`$S/rp/hinata-confirm-d3df/wins`) finished all 100 chunks with exit 0, and every win file is byte-identical to the prior `b865f33b8` arm. Thus the combined 5,000-game Hinata result in the table also applies exactly to the final source. The fresh Maze's End block has six one-turn slower and three faster games, with unchanged loss count (34); the six slower seeds are 1567121, 1567193, 1567585, 1567817, 1567855, and 1568853. A complete 5,000-game Maze replay on `d3df21c31` is byte-identical to `b865f33b8` at the shipped d5 setting: mean 5.360000 → 5.361000, delta +0.001000 ± 0.000721 paired SE, nine slower / four faster, and 901 play-digest changes. At d8 b0, all nine slower games now recover their old win turn: five fresh-block seeds already recovered on `b865f33b8`, and 1567855 now matches the old T4 win and exact digest on `d3df21c31`. The small positive Maze mean remains visible for the adoption decision.

### Recorded committed continuation correction

Seed 1567855 at d8 b0 isolated the problem to the one-applier transition: the old executor wins T4, and the deletion baseline, first payment guard, and narrowed guard all win T5 with the same new play digest. `MTG_FD_TRACE` shows the same T1 committed search line on both binaries, with Archdruid's Charm scheduled on T4. The live applier cast that Charm on T3 after the line's recorded Sylvan Scrying continuation. Commit `73bb258bc` suppressed the extra cast and restored the old T4 digest, but its broad empty-continuation rule failed three scenarios (two Cyclone and one Burn); that CI run was canceled. Commit `68940e768` selected playback after any unrecorded main-level tail. Its 319 completed pooled jobs exposed six searched slowdowns in Cyclone and Maze's End, each one turn slower than both the old executor and `b865f33b8`; that invalid run and its dependent jobs were stopped. Paired traces showed that rule suppressed Cyclone's committed Ponder continuation and Maze's End's activated ability.

Commit `d3df21c31` closes a committed continuation only when its canon would cast the next committed phase's first spell within the current phase. The isolated probe selects record playback when that closure changes the recorded tree. This preserves the needed Cyclone and Maze continuations while keeping Charm on T4. Direct paired replays of all six slow seeds match the old executor's win turn and digest; seed 1567855 at d8 b0 also matches the old T4 win and digest. The final full unit gate, 796/796 scenarios, pooled matrix, 5,000-game Maze replay, nine-deck A/B, and Windows CI are complete.

## Path coverage

A 20-game Treasure Hunt `MTG_NC_SEARCH=1` probe at d5/b20, K4/depth1, gave identical per-game win turns and mean 4.65 on old/new. The separate 1,000-game paired NC sweep at that setting (`$S/rp/nc-th-1565001.json`) finished on both binaries: loss-penalized mean **4.748 → 4.728** (delta −0.020 ± 0.0079 paired SE), 11 slower / 30 faster, losses 37 → 34. The final `d3df21c31` replay (`$S/rp/nc-th-final-1000/wins`) finished all 20 chunks with exit 0 and is byte-identical to the previous `b865f33b8` new arm on every win file, so those paired numbers apply to the final source. The per-game comparison is `$S/rp/nc-th-compare.txt`. This opt-in policy has different decisions; the result checks path operation, not shipped play quality.

The deck-scoped Coin Flip overnight tier finished all 13 jobs, including 1,200 shipped d5/b20 games and 8,000 d0 games, without `--accept` (`$S/rp/coin-overnight.log`). Its unit gate and 796/796 scenarios passed. The complete final `d3df21c31` harness (`$S/rp/coin-overnight-d3df.log`) also finished: expected exit 1 from unaccepted GT, 2/13 committed-GT fingerprints passing, with 11 differences pending adoption review. All 13 final win files (`$S/rp/coin-overnight-d3df-wins`) are byte-identical to the previous `b865f33b8` tier, including every score and digest; no GT has been changed. The four 300-game play rows have loss-penalized mean **4.331667 → 4.328333** (−0.003333), eight one-turn slower and seven faster games. The 31 searched d3/backstop games have identical win turns; two play digests move. The d0 blocks score **5.868625 → 5.879250** (+0.010625), with 196 slower / 164 faster; d0 has low weight in this adoption decision. The per-game audit lists all eight searched slowdowns and 95 searched same-score play changes; its explanation helper times out on one slow replay and lacks an old binary snapshot for direct old/new line diffs. The 4x/16x budget classifier completed: five of the eight searched slow seeds recover the old win by 16x, while 4261, 5197, and 6066 remain a turn later. At d8 b0, all eight seeds have identical old/new win turns and play digests: 4261 T3, 5036 T3, 5197 T6, 6066 T6, 6268 T4, 7092 T5, 7095 T3, and 7155 T5 (`$S/rp/coin-d8b0/`). The three 16x nonrecoveries thus do not isolate an applier regression; 5197 and 6066 also slip a turn on the old executor at d8. The standard tier output does not expose an observed-native completion counter. A documented seed 3015 at d5/b20 selected an observed suffix and won T5 on both binaries, but neither trace showed a completed observed-native replay. A targeted production trace scan of the eight Coin Flip searched slow seeds (`logs/one-applier/coin-observed-scan.txt`) found selected suffixes on 4261, 5197, and 7092, but zero exact completed real-board phases; the other five seeds selected none. Seed 4261 selected a round-5 suffix while the actual game won on turn 4, so that suffix was never reached. The focused observed-native unit path passes. A separate long-game scan found seed 6191 (d5/b20, overnight row s6006 gi185): the production path selected an eight-phase observed suffix and completed all eight real-board phases with `exact=1`, followed by `TERMINAL exact=1`. The final `d3df21c31` binary reproduced its T8 win and digest `f443e23793da17bc`, equal to the overnight record. The complete opt-in trace is `logs/one-applier/coin-observed-completion-6191.txt`; this closes the production completion receipt.

## Decision still pending

Windows CI for the final source head `d3df21c31` passed (run `51026317886`: Release build, unit tests, viewer line-build, and reference-safety check). No GT acceptance or shared-branch landing has been attempted. The final Coin Flip and Hinata confirmation checks are recorded. The user must decide whether the 14 exact END-FLOAT label changes and the small positive held-out Hinata and Maze's End means are acceptable, then whether to adopt the one-applier source: accept new smoke/regression GT and land it on the shared branch through the push queue. That shared adoption remains a user-owned decision. The single-payer native-versus-A experiment then follows the lexicographic intent ranking in the handoff and the design in `logs/mana-proto-a/a-partial-line-study/report.md`.
