# Prototype A: per-fix table (2026-12-10 to 2026-12-19)

Compiled read-only from docs and git on 2026-12-20 for the replace-gap report (`report.md` here). This is a
research-agent extraction.

Sources: report = docs/design/mana-proto-a-report.md; ledger = logs/mana-proto-a/convergence-ledger-1017.md; rethink =
docs/design/mana-proto-a-integration-rethink-2026-12-16.md; payfix / pricedfix = logs/mana-proto-a/payfix-1544185.md
and pricedfix.md (payfix worktree). Effort = src commits and the gap since the previous src commit (a serial agent's
cadence, not time from opening a defect to landing it). A break = a previously correct outcome that got worse; "corpus"
= shadow-corpus records (report §1.1). Classes: a = two descriptions disagree; b = integration seam; c = payment
re-decided after the search; d = missing mechanic; e = cost/budget/scheduling; f (added) = defect in the ORIGINAL
engine exposed by A's diagnostics (fixed for both payers); g (added) = cache / memo-key soundness.

| # | fix (commit, date) | regressions / follow-ups | contained / churn | rework? | class | effort |
|---|---|---|---|---|---|---|
| 1 | Sessions 2-4: R6, R8, R4, R13, R4b, R9, R12 (2f1cee7ce..36b3587ac, Dec 10) | corpus: R6 3,339 records, R4 3,111 (1,860 R4's own memo key -> R4b), R13 10, R4b 14, R9 20 (+880 unaligned), R12 7 -> 14 -> 0; the report calls most breaks "exposures" of open groups | contained (0/7 rework) | own-logic re-passes | d (R4b: g) | 8, ~4 h |
| 2 | Session 5: replacement mode MTG_MANA_SOLVER_PLAY (825a28c2f); order rule v1/v2 | Jumbo, Elves, AA lose (4-5 se); order rule v1 3,672 OK->MISS, v2 663; rejected | n/a | no | b; a | 1, 0.8 h |
| 3 | Session 6 (9748aafa3): cycle bound, untap-loop sentinel, untapper growth, order search removed | cycle bound 0 changes; untap loop 2 OK->UNMODELED; untapper Jumbo 0, AA 757 unaligned; order-search removal 2,026 OK->MISS and 4,182 GAIN->OK by design | contained | no | a / d / e | 2, 1.1 h |
| 4 | R15 haste grants (bb2508658) | 1 OK->UNMODELED | contained | no | d | 1, 0.9 h |
| 5 | Session 8 subset-dominance cut (964088faf) | 5 unsound verdicts; cut deleted | n/a | no | g | 1, 1.3 h |
| 6 | §10 plan certificate (134363e35) | 0 landed; base of the later certificate churn | additive | no | c | 1, 3.6 h |
| 7 | §11, 12a, 12b (d102defde, 474ec4609, d0d5166fa) | 0 | additive | no | c | 3, 1.4 h |
| 8 | §14 draw-plan certificate (0a039ac95) | 1 seed (Mirror 950363); repaired by §29.2 | contained | no | c | 1, 0.7 h |
| 9 | §15 investigate bills, §16 sac fodder (2e2efff2e, ea493ee74) | 0 | contained | no | d | 2, 1.4 h |
| 10 | §17 ideal order on all plans (41976da64) | 5 seeds (AA 950020/145/330, EDF 950050/311) | CHURN | no | a | 1, 0.4 h |
| 11 | §18 Aura-grown ETB untaps (b7f5d18cb) | 0 landed (4 rescues lost, caught pre-landing) | partial shared rework | no | d | 1, 0.3 h |
| 12 | §19.2 / §20 (2f86cb349, d3d286d37) | Mirror 950363 gain lost (ambiguous) | CHURN | yes (§17) | a | 2, 0.3 h |
| 13 | §22-24 (c66076b30, cd9458339, a7b008ac5) | 0 | §23 reworks A-internal logic | §24 iterates §23 | d, a | 3, 2.0 h |
| 14 | §25 widened walk ceiling (13cb80019) | 3 seeds / 5 arm-games; EDF 950110 never repaired | CHURN | no | b | 1, 0.3 h |
| 15 | §25.2 soft extras (9938e166b) | 0 | contained | partial | e | 1, 0.2 h |
| 16 | §26.1 cycling, §27.3 stronger-Aura funding (039585b0c, 5d82cb8f3) | 0 | contained | no | d | 2, 1.8 h |
| 17 | §29.2 fresh-Treasure policy (ce0a17d0c) | 1 ambiguous; 2 fixtures re-pinned | contained | yes (§14) | c | 1, 0.6 h |
| 18 | §30.2-30.7 (9117075f3, f47311b17, c256fad0d, 0bb84fed8) | §30.2 5 seeds / 9 arm-games; §30.6 3 AA seeds; EDF 950025 left slower | CHURN | yes, 3 times | c | 4, 1.5 h |
| 19 | §32 conditional bills (cd41c30b9, 21f9bdcae, cd100e385) | 0 landed; two broad variants each slowed 2 seeds, rejected | contained | no | d | 3, 1.1 h |
| 20 | §35.1-35.3 (543392c78, bee5c867b, 306a362d6) | Mirror 955610 gain lost (ambiguous) | CHURN | yes (§10, §25) | c, e | 3, 1.6 h |
| 21 | §36-37 scaled sources (432be7c13, 6820a89dc, + 80af11f16 / b49950c6b) | Maze 955612 never repaired in A's core; 9,475 cache mismatches fixed pre-landing; 2 reverts (dcfd75d88, d9ae2cf26) | shared-key rework | no | d (+g) | 4 + 2 reverts, 2.6 h |
| 22 | §40 either-subtype reducer (f3a8f7624) | Treefolk 3 seeds; recover only under a default-off lever | contained | no | d | 1, 0.3 h |
| 23 | §46-47 flashback (d5d2e7371, db1617b25) | 0 | contained | no | d | 2, 0.4 h |
| 24 | §51 / §54 (3353110d1, 6d2a4e12d) | 0 | CHURN | yes | c | 2, 1.2 h |
| 25 | §59 / 67 / 68 / 84 perf | 0 | contained | no | e | 4, 2.8 h |
| 26 | §64 / §65 (6d47250ed, f51b54639) | 0 (target CPU 3.5 s -> 19.6 s) | §64 original-engine fix | no | f, d | 2, 1.8 h |
| 27 | §78 / §85 life fees (243bd348f, f255733ac) | 0 | §85 partial shared rework | no | d / a | 2, 1.6 h |
| 28 | §86 rad entry (47c0a95db) | 0 | additive | no | d | 1, 0.5 h |
| 29 | §92 / §96 cache keys (bb2f19781, fb04d473b) | 0 (fixed 505 live cache mismatches) | shared key | yes | g | 2, 3.4 h |
| 30 | §108-115 Grove data, §110 companion fee (d9a80366d, 9f0cc88c8) | 0 | contained | no | d, a | 2, 2.3 h |
| 31 | §123 capture keeps the certificate (d8215273c) | EDF 1060207/317 broke during §123-129 (unattributed) | CHURN | yes (§30.7) | c | 1, 0.3 h |
| 32 | §125 / 127 / 128 / 129 | 0 | original-engine fixes | no | f | 4, 1.6 h |
| 33 | §135 Grove sweep (52fc030e6) | 0 | contained | no | d | 1, 2.6 h |
| 34 | §141 / §143 (d488513ee) | 0 landed | CHURN | yes | c | 1, 1.3 h |
| 35 | §144 flush depleted lands (25c7d8212) | 0 | original-engine fix | no | f | 1, 0.4 h |
| 36 | §153 / §160 / §161 (27ba2a3fa, 205074f8a, adb758cff) | 0 (716-game control exact) | CHURN (boundary moved §143 -> §153 -> §161) | yes | c | 3, 5.0 h |
| 37 | Dec 13 (8a24bb500, 1bb6d5635) | not measured | CHURN | yes | c | 2, 8.1 h |
| 38 | Dec 13 perf / memory (6 commits) | none reported | contained | no | e | 6, ~10 h |
| 39 | Weather placement 1bd7a5834, memo-key leak fix 5f8c1cac4 | cross-job memo leak needed the follow-up | n/a | yes | a, g | 2, 3.2 h |
| 40 | fd1048 recorded child installs certificate (c2d7d3ff5) | n/a | churn | yes | c | 1, 1.0 h |
| 41 | edf1053 added-behind (7ae7970c9, 9d51af9a7, aef287447) | lost A's own lines at d8/b0; default OFF | n/a | yes, 2 times | e | 3, 4.8 h |
| 42 | bpcomp composite breakpoints (1a63140c1 + 3 diagnostic) | Gods regression (validation-status 12-14) | n/a | no | e | 4 |
| 43 | Dec 15-16 reserve / gate / order probes (ba49e1890 .. adeeac97f + side branches) | fixed reserve: 7 decks worse (BloodSun +43, Cyclone +16), 1 A-only forecast divergence; bounded reserve BloodSun 1541895 T4->T5; positive guard Storage +2; Apex gate discards 20 gains | CHURN | yes, repeatedly | e | 10 in line, ~3 days |
| 44 | Dec 17 compound / sidecar (depth-2, depth-1 cadence, early compound, isolated walker, fe300fd68, be7f67573) | 9 worse decks; 3 worse (fresh); Maze T5->T6; BloodSun T6->T7; the sidecar passed (7/62/0) | CHURN | yes, 4 times | b (+e) | ~1 day |
| 45 | Allowance (784cad797, 25bb001a6, 8b5be3187) | AA 1543088 T4->T5 (base-meter leak); EDF 1543574 gain lost | new boundary | no | e / b | 3, ~6 h |
| 46 | Leak fixes 1-5 (eba607ad6, 3ba6348d8, 4fe8cad46) | 3ba6348d8 introduced the cross-job latch (36 h unnoticed; 3 blocks' original arms contaminated); Niv 1542367 gain lost | CHURN | yes | b | 3, 6.2 h |
| 47 | Split by construction / leaks 6-7 (2361df34b, 5e84c3489, 59df06d40, 79951d95c, d22ef42c3) | both splits on: 4 gains lost, BloodSun 1541874 control unwon; lists-only kept 32/34; pooled 9/56/4 with 2 A-only forecast divergences | CHURN | yes | b | 5, 2.6 h |
| 48 | Inner-node pass (7b1d50941, ef41672ca, de29bf40c) | 0 win-turn changes in 276k games; moved no pooled loss | n/a | yes | b | 3, 5.7 h |
| 49 | PCT=0 arm a06ccf523, identity fix 623e2715c | 6/69,000 AA games broke identity; fixed in 17 min, then 69,000/69,000 | n/a | yes | b | 2 |
| 50 | Priced allowance + observer billing (fd0f1d451, b1eb7d349; default off) | Q rescored 10/57/2 | n/a | yes | e | 2, 3.6 h |
| 51 | Latch fix (d949dcdaa) | forced a 138,000-game clean rerun; S fell from 22 to 10 better decks | n/a | yes (#46) | b | 1 |
| 52 | Payfix (b8e0c1e0c) | fixed 2 A-only forecast divergences; no broad A-on rerun, no unit test | 11th certificate-path rework | yes | c | 1, 1.0 h (first seen ~1.5 d earlier) |
| 53 | Augmeter (d0fa9cb20) | recovered 3 losses; S10 9/60/0 at CPU +28.5% | n/a | yes (a leak the allowance created) | b / e | 1, 3.2 h |

## Aggregate (primary class per row; 128 of the 155 src commits on the main + payfix lines)

| class | rows | commits (share) | rows with a measured break |
|---|---|---|---|
| a two descriptions disagree | 5 | 10 (8%) | 1 clear (§17, 5 seeds) + 1 ambiguous |
| b integration seam | 9 | 19 (15%) | 6 |
| c payment re-decided after the search | 13 | 24 (19%) | 3 clear + 2 ambiguous |
| d missing mechanic | 14 | 33 (26%) | 2 games (§37, §40); 4 incl. own-logic corpus defects |
| e cost/budget/scheduling | 8 | 33 (26%) | 3 |
| f original-engine defect | 3 | 6 (5%) | 0 |
| g cache / memo soundness | 2 | 3 (2%) | 1 |

* Regressions per fix (ledger, §10-§164): 23 seeds over 60 fixes = 0.38; 8 break events; by block 0.47, 0.71, 0, 0,
  0.18. Of those seeds: class c 10 + 2 unattributed, a 5, b 3, d 4; 6 of 23 never repaired in A's core.
* Rework: 57 of 128 commits (45%). Dec 10-12 (rows 1-36): 19 of 77 (25%; the ledger's own shared-logic rework share is
  26/60 = 43%). Dec 13-19 (rows 37-53): 38 of 51 (75%). The certificate path (class c) has been reworked 11 times.
  After Dec 13 no commit touched ResourceSolver.cpp (the model).
* Caveat: the ledger measures breaks as game outcomes on fixed controls; sessions 2-7 measured corpus records. The two
  cannot be added.
