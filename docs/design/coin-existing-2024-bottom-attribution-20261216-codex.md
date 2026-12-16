# Existing Coin2024: the slowdown begins in London bottom evaluation

Source075, original solo regression seed2024/globalgi22/b20, reproduces the
committed witness exactly: old6b wins3/digest9da17ef110684e4e; current wins4/
c2382f0bb4ca3c81. Both sampled the same seven cards and kept five. The bottom
choice changes before any real main-phase search.

| Physical bottom trial | Old6b | Current075 |
| --- | --- | --- |
| Mask33: Muddle40 + Stitch50 | Wins4 | Wins4 |
| Mask3: Muddle40 + SteamVents47 | Wins3 | Does not win by its turn3 cutoff |

The existing print-only MTG_BOTTOM_TRIAL_TRACE identifies each mask as id=mask+1.
All21 legal two-card subsets were evaluated in each arm. Mask33 runs first and
establishes turn4; strict preference ordering requires later masks to beat it by
turn3. Old mask3 does so. Current mask3 does not, leaving the preferred mask33
selected. This is an evaluation difference, rather than a changed tie breaker.

For the SAME mask3 hand, the completed T1 shallow search reports projected4 in
both engines. Old tutors Krark, the Thumbless (that candidate projects4); current
tutors Gamble (Krark projects9, Gamble4). Actual current root cost136868 versus
old26753 units. Pass1 reports complete; that message alone does not establish
that every nested rollout avoided finite-budget bounds. No exact binding site
or source repair has yet been established.

The earlier apparent expansion from one to two land choices compared different
kept hands: current keeps SteamVents while old keeps Stitch. It cannot establish
a changed legal frontier for an identical state. The old/current mask3 roots each
have42 diagnostic lines and do start from the same hand. Matching these signatures
against the already captured simulation logs isolates the same Krark candidate:
5423 old versus29735 current lines, identical initial board/hand, different tails.

Previously completed b80/b320 traces provide independent corroboration in BOTH
solo and2HG: b80 keeps Vents and wins4; b320 restores the exact old kept numbered
hand (bottom Muddle40+Vents47) and wins3. No new seeds or larger cohort were run.
This does not change the current b20 searched aggregate of+1 total turn in EACH
format; the source-adoption limit remains unresolved. Coin's separately verified
source6b waiting-for-mulligan checkpoint remains valid for that source.

A subsequent four-job, one-pool forced-hand isolation (16:20:32–16:20:40UTC)
preserves the original b20 play setting on exactly these existing solo/2HG games.
The current-hand controls reproduce turn4/digestc2382f0bb4ca3c81 exactly. Keeping
the OLD numbered hand also wins4 in both formats, digestcad349792ed9a8da: T1
Reef+Gamble tutors another Gamble, rather than the old Krark target. Its fresh
T1 cost136868 equals the measured mask3 trial. Thus changing the bottom choice
alone does NOT recover the slowdown. A bottom-only budget increase is not an
established remedy. The difference also occurs during original-budget play from
the same hand; no further cohort or policy change was made.

Physical forced-hand evidence is sibling directory
coin-existing-2024-forced-hands-07517454902c, tracked launcher546c97e4c;
independent terminal review pins all inputs, all four numbered openings, both
control win/digest identities and both counterfactual outcomes. Receipt SHA256
77a019c580a3507f04e6a2bcc95f113b5399f22f3144f182445b8bb6152a92d8.

Actual diagnostic capture16:10:55–16:11:46UTC, both armsrc0. Independent review
checks all15 input/image pins and both win/digest records against the original
isolated witnesses. BUILD scratch/claude-orchard/current-recovery-20261216/
coin-existing-2024-bottom-trials-07517454902c contains receipt, terminal review,
per-arm stderr and extracted bottom-mask3/root-simulation/candidate files.
Tracked launcher95ad81171. No engine, setting, profile, GT or PRIMARY mutation.
