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

Read-only balanced rollout review at16:44 identifies a causal horizon change in
candidate15. Both start from exactly the same Krark hand at t2/d1/cutoff4. The
Island+Krark child's t3/d0 rollout wins7 in both (lines3–15), and the delayed
Island+Krark child returns no win in both (16–27). The same pass/defer child's
rollout begins at28–30; old line31 picks Braingeyser(x1)+Orchard, while current
picks Orchard+Stitch and later Braingeyser(x2). Old returns no win at38, current
wins6 at40. The improved leaf6 now beats the unchanged Island+Krark leaf7.
Consequently the outer old t2 chooses Island+Krark at39, current defers at41 and
casts Krark with SteamVents at78. The setup chain therefore runs one round later.
Old reaches Combo Off at5421 and returns4 at5422; current reaches its final
turn4 main2 at29733 then returns9 at29734. Here9 means max_turns+1: no win within
the enclosing cutoff4, not a forecast actualturn9. Both balanced files have one
outer d1/cutoff4 call and every nested call closes. No illegal action, suspect
TT reuse or exact binding budget site was established. This explains how a
better greedy continuation can worsen a finite-horizon outer choice.

A narrowly scoped diagnostic was then admitted on the SAME four original slower
games at unchangedb20: the existing MTG_GREEDY_ORCHARD_FLAT_FOLD=0 flag tests
whether the newer duplicate-work fold changes the choice. It is not a policy,
source or budget adoption, and no new seed/cohort. Tracked helperda56346b3;
physicalR/coin-existing-flatfold0-07517454902c. Actual16:46:21–16:47:41 rc0, allpins unchanged and bothprocesses absent.
Solo2024 wins3 with EXACTold9da17ef110684e4e;2HG2024 wins3 with digest
2cff863b96181b6c. Other1040/3015 remain5 with EXACTcurrentdigests. This recovers
one turn per format if the other original cases stay unchanged; no whole-deck
neutrality or flag adoption is inferred from these four witnesses.

Source audit then identified a concrete missing-candidate mechanism. AvailableManaPool
(ManaPayment.cpp9106) ALREADY adds ordinary floating mana when default-on
FloatLeftoverManaEnabled is active (SpellEffects.h266–274). CollectActions'
turn_pool caches that pool (TurnSolver.cpp48876), but DrawX unconditionally adds
the SAME float again at50531. The collected Orchard state has one real banked
unit, whereas the old flat pre-tap state has zero. CoinDrawXCandidates offers
only maximumX below its keepback thresholds. Two untapped Islands plus one
Orchard-banked unit therefore ought to offer BraingeyserX1; double-credit sizes
only unpayableX2 and hides X1. This directly matches the earlier greedy Geyser
versus Stitch divergence. The fresh runtime regression fixture now PASSES:
twoIslands+tappedOrchard+bankedR1 offers exactlyGeyserX1 and its applied plan
draws one realForest. The rebuilt939-case native target passed all3,401,182
assertions with0skipped at17:10:40; input/image/source/test pins independently
reviewed. Physical B/native-terminal-reviewed.json, where B is
R/plan-owned-build-47f5d05d7dcb-drawx-float-fix-sole-2.

Repair isolated in .claude/worktrees/coin-drawx-float-fix-20261216-codex,
commitae57f73e7, SRC47f5d05d7dcb7cb2f8bab50c31ce3bdff473d6e2 /
TESTfb523885a442d0824b1aa781fb018e2c9a4b9e39. The extra DrawX AddPool now runs
only for the preexisting legacy no-float path, matching existing payment-path
precedent. No policy/budget/fold default changed. Official Release development
build completed17:09:50rc0. The exact four original b20 witnesses on the actual
repair/defaultfoldON completed17:13:23rc0:2024solo and2HG both restore EXACTold
turn3/digests9da17ef110684e4e and2cff863b96181b6c respectively.1040/3015 remain
turn5/EXACTprior075digests. Independent four-case review SHA
87a3a086377e158affd4ae5cef32353abfd516c2085b2f465dafe44993c88682.
This removes two turns across these four witnesses, without claiming whole-deck
neutrality. Official new-source PGO ACTUALLY launched17:13:34; all13originalCoin
rows/2247games remain owed, pooled with unchanged307smoke jobs after PGO completes.
No source/profile/GT adoption. Original075 baseline is terminal at its own memory
guard; immutablePGO and FIX805 remain untouched. Native Triple has no own DrawX;
foreign Stroke can be stolen from AA opponents, and its direct exile-freecast
uses mana_waived/X0 so this emission is inert. Whole1000-profile identity across
this source change has NOT been established and must not be assumed.
