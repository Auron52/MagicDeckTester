# DrawX repair: existing quality results

The source47 repair completed the unchanged307 smoke plus9 Coin regression jobs
on December16 at18:25:12UTC: actualrc0,316jobs,95,532games,32workers, peak
12,628,062,208bytes below its12GiB guard. Both actual571273/571509 are absent.
Independent review verifies every frozen input/source/test/image pin and all316
complete `.wins` files with no coverage gaps. ReviewSHA256:
`8ba81cdb1ef87030e3a4cc2effb0baebd3e6acc4440e3b2fec5e64f6dc04ddf1`.

Against preserved40db,309files are byte-identical. No searched game is slower.
Coin solo197searched games and2HG50 each gain one total turn: original2024/gi22
returns4→3 in both formats, with the exact committed turn3 digests. The only
other searched changes keep their win turn: Coin2006/gi4 and Alchemist1058/gi57.
Alchemist d0 improves one turn; Coin d0 adds16turns over2,000games.

Against committedGT, Coin searched NET IS ZERO in BOTH formats. Solo's two
remaining slower games are1040/gi39 and3015/gi12 (both4→5), unchanged from the
already reviewed075 witnesses;2024 now recovers its lost turn. Existing deep and
finite-budget evidence is preserved, with current-source recovery verification
still to be assessed before adoption. No new searched slowdown is introduced by
this repair. Other decks' previous searched totals remain neutral or better.
Coin d0 adds30turns over2,000games:0.015turn/game,31slower/23faster. Depth-zero
examples and the two equal-turn searched changes still need a focused review.

This is the EXISTING quality sample, including13Coin rows/2,247games. It is not
a new cohort and does not claim canonical-harness, scenario or reference stages.
No source/profile/ground truth adoption has occurred. Preserve original807 and
all prior20deep/22identity/307smoke/792scenario/1102reference evidence. Do not
repeat42/807, a new eight-hour Coin comparator or an unchanged Triple baseline.

The independent reviewer initially failed because play rows intentionally omit
`depth` so the attached profile selects it. The reviewer now classifies the
nominald5 row from its key, asserts consistency for explicit depths, and allows
omission only on play rows. No engine/input/result file changed; the corrected
review then returned zero and wrote the immutable reviewed receipt.

Evidence: BUILD scratch `claude-orchard/current-recovery-20261216/`
`drawx-existing-smoke-coin-quality-47f5d05d7dcb/terminal-reviewed.json` plus pinned
receipt,manifest,baseline-map,run.stdout/run.stderr and316 `.wins` outputs.
