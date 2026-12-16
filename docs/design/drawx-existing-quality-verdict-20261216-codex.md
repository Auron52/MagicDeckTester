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
finite-budget evidence is preserved, with current-source recovery now independently verified:1040wins4 and3015wins3
at explicitd8/b0. No new searched slowdown is introduced by
this repair. Other decks' previous searched totals remain neutral or better.
Coin d0 adds30turns over2,000games:0.015turn/game,31slower/23faster. Focused review of two depth-zero examples and both equal-turn searched changes
is complete, described below.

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

The focused helper6a003eb78 actually completed all10games with zero exits and
unchanged frozen pins. All four old075 replays exactly match preserved40db win
turns AND digests; all four current47 replays exactly match the316queue. Current
source47 deep recoveries:1040/gi39 wins4, digest`e81b1cc9a7c6b2cc`;3015/gi12 wins3,
digest`af66ef365f6c32ff`, both explicitd8/b0 and original global indices.
Independent resultSHA`78f8ab912a9031e686a03c485a580330a9c7811b3e75729512df224e05798149`
is R/drawx-existing-focused-review-47f5d05d7dcb/terminal-reviewed.json.

The d0 examples are1482/gi481 (5→6) and1655/gi654 (4→8). Both keep the identical
opening hand and choose the newly offered legal BraingeyserX1 before Stitch in
Time, altering later draws/coin flips; this is the depth-zero policy reacting to
the corrected collected-float availability. The searched totals remain neutral.
Alchemist1058/gi57 still wins4 with different final spell order (Wild Growth is
left in hand; Scholar is cast in the combo route). Coin d3 2006/gi4 replaces first
land Sulfur Falls with Mountain and still wins3. No new slower searched line or
confirmed illegal payment/target was identified in this focused review.

The original Coin aggregate limit and its two remaining slower-game recovery
requirements are cleared on this EXISTING measured sample. This does not accept
GT or transfer validation to a later engine. Current MEMORY source21d still owes
runtime equivalence, work/cache and memory verification before integration.
