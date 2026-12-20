# Replace-gap probe: how far is prototype A from REPLACING the native mana payer? (2026-12-20)

Diagnostic only. No source, default, profile, ground truth or reference changed. Binary
`build/scratch/mana-proto-a/inner/mtg.inner10` (HEAD:src `59f53dff`, branch `wip/mana-proto-a-payfix-20261219`,
`d0fa9cb20`), the S10 binary. Small lane only (2 threads). Scratch: `build/scratch/mana-proto-a/replace-gap/`.
History tables: [`fix-history-native.md`](fix-history-native.md) (40 native fixes, 2026-10-25 to 12-10) and
[`fix-history-protoA.md`](fix-history-protoA.md) (53 A rows, Dec 10-19). Analysis tools: `tools/analyze.py`
(b1/b2 tables), `tools/native_vs_a.py` (b3 table), `tools/causes.py` (b2 cause census); outputs `analysis-b1b2.txt`, `analysis-b3.txt`,
`analysis-causes.txt`.

## Bottom line

**No: A does not beat native on development speed and convergence. On the replace question it is unproven at
best, and the trend since Dec 13 is the wrong way.**

* **What is fast in A is its model, and the model is no longer the problem.** A's missing-mechanic fixes (class d)
  are contained, about 1-2 h each, and rarely break anything. Every no-verdict cause left in this probe sits in one file
  (`ResourceSolver.cpp`), and all but one are missing mechanics (the exception, EDF's Clue-crack policy, is class a).
  Every A-only refusal against native's own gate comes from A's order-free bound or from the ordering cases. In replacement mode A already answers 94-100% of gate asks on 9 of
  10 decks (Hinata: 14%, one cause, Reality Spasm). Its play matches native on every paired game but two (one each in Gods and Niv).
* **What is slow in A is everything around the model, and that is where all recent work went.** Since Dec 13, no
  commit touched `ResourceSolver.cpp`. 75% of Dec 13-19 commits reworked earlier A commits. All but one of the
  Dec 13-19 rows sit at an integration seam (class b), in the payment that is re-decided after the search (class c),
  or in cost (class e); the exception is a weather-placement / memo-key fix (a / g). The certificate path alone was reworked 11 times. Native's November chain had the same
  signature: 58% of its commits were class c.
* **The replacement itself does not remove any native defect class.** In replacement mode A answers the gate and
  consider. The native payer, the executor's payment, ManaOracle and the order decider all stay, and they are what
  the open native defects live in. Mirrorwing ENUM-GAP 18/18, Merfolk ORACLE-GAP 52/52 and Beasts APPLY-DROP
  236/236 are unchanged with A. The deletable native code is about 3,000 of ~31,000 lines (secondary).
* **Regressions per fix are similar.** Native: 23 of 40 fixes (0.58) had a recorded regression or follow-up. A: 0.38 broken
  seeds per fix over the ledger's 60 fixes. The two are not measured the same way (see §5.1); neither shows the
  "significantly accelerated" effort the USER asked for.
* **Is replacement reachable in about a week?** The model side, yes. The five no-verdict causes and three bound gaps are
  bounded model work (Reality Spasm, Staff of Domination's self-untap loop, Blood Sun's life-budget cap, the
  Clue-crack policy, Marwyn; untap-activation, untapper and Irencrag Feat supply in the bound), each comparable to a
  past 1-3 h d-class fix. The Sea ordering cases need hand-written order rules the USER agrees one by one. But replacement as measured here leaves A at +10% to +94% CPU over
  native on 8 of 10 decks, and it deletes only the two gate chains. A replacement that removes the classes that
  cost the most (c, and the seams b) needs the payment to follow A's certificate in the applier and executor. That
  is "Stage 2" (report §8.3), which was judged not contained on Dec 11, and A's 11 certificate-path reworks since
  then are its partial attempts. Nothing in this probe shows that landing in a week.

The USER's bar: "If it doesn't help that bar vs the original we should just discard it." On this evidence A does not
help that bar. The one thing it does show is that a single shared model of mana effects makes MODEL fixes cheap.
The cost moves to the seams between that model and the engine's own payer.

## 1. Run design

One pooled batch per stage, 2 threads under `scripts/box_lane.sh --slots 2`. Play settings per deck (d5/d6, b20).

| batch | arms | games | what it adds |
|---|---|---|---|
| b1 | R = replacement (`MTG_MANA_SOLVER_PLAY=1`, augment off); A = S10 augment flag set; O = native | 10 decks x 20 paired games x 3 arms + 3 S10 spot checks | CPU, win turn, per-site ask / pay / refuse / no-verdict counts |
| b2 | R only, the same 200 games | `MTG_MANA_SOLVER_PLAY_AUDIT` (+ trace), `MTG_MANA_SHADOW=resource` 1/256 | Each A verdict re-checked by the engine's own apply of the line; a 1/256 census of no-verdict reasons |
| b3 | O only (native play), 16 of the same games (the ones with the most b2 disagreements) | `MTG_MANA_SHADOW=resource` 1/4 | Native's FINAL verdict next to A's on the same gate / consider subsets: is a b2 disagreement A's alone, or shared with native? |

Checks: the A arm reproduces S10 (Elves, Jumbo and Sea spot-check digests `9ce4651e5da6b551`, `cf0e610e162f2c30`,
`4c43514dc5631893` equal `s10-p100-pooled`). b2's R arm reproduces b1's R arm on 199 of 200 games; the one
exception is Gods gi 1560019 (b1 T7, b2 no win by T8). The audit adds work inside a budgeted search, and that game
binds its budget. Not investigated further.

b3 was added in this session. b2's "A refuses, the applier pays" count compares A with the engine's apply, not with
native's gate, so it cannot say whether native refuses the same lines. b3 answers that directly.

## 2. Item 1: per-deck tables

### 2.1 b1: replacement mode against native and against S10 augment (20 paired games per deck)

| deck | CPU O / A / R (s) | R vs native | R vs S10 | avg win turn O / A / R | paired R-O (slower / faster) | R gate asks | gate pay / refuse / no verdict | R consider asks | consider pay / refuse / no verdict |
|---|---|---|---|---|---|---|---|---|---|
| AccomplishedAlchemist | 38 / 60 / 50 | +33% | -16% | 4.55 / 4.55 / 4.55 | 0 / 0 | 911,562 | 36.0% / 58.0% / 6.03% | 162,503 | 69.3% / 23.7% / 7.08% |
| BloodSun | 689 / 785 / 862 | +25% | +10% | 4.45 / 4.45 / 4.45 | 0 / 0 | 3,145,338 | 88.8% / 10.5% / 0.78% | 5,137,968 | 95.2% / 4.7% / 0.01% |
| EldraziDisplacerFlicker | 11 / 28 / 9 | -18% | -67% | 3.80 / 3.80 / 3.80 | 0 / 0 | 157,040 | 16.2% / 78.5% / 5.25% | 5,678 | 67.5% / 29.9% / 2.54% |
| Elves | 1 / 2 / 1 | +35% | -12% | 4.10 / 4.10 / 4.10 | 0 / 0 | 13,357 | 73.7% / 20.8% / 5.48% | 0 | -- |
| Gods | 346 / 416 / 330 | -5% | -21% | 5.55 / 5.55 / 5.60 | **1** / 0 | 1,030,092 | 95.9% / 4.1% / 0.00% | 51,440 | 95.7% / 4.3% / 0.00% |
| Hinata | 99 / 147 / 182 | **+85%** | +24% | 5.35 / 5.35 / 5.35 | 0 / 0 | 4,486,669 | 6.4% / 7.2% / **86.41%** | 1,529,484 | 32.9% / 9.3% / **57.87%** |
| JumboCactuar | 7 / 10 / 7 | +10% | -28% | 4.10 / 4.10 / 4.10 | 0 / 0 | 250,463 | 20.0% / 80.0% / 0.00% | 17,015 | 78.3% / 21.7% / 0.00% |
| NivMizzetCombo | 31 / 40 / 50 | +61% | +25% | 4.25 / 4.25 / 4.30 | **1** / 0 | 371,583 | 84.3% / 15.7% / 0.00% | 201,481 | 94.7% / 5.3% / 0.00% |
| SeaCreatures | 17 / 24 / 32 | **+94%** | +35% | 5.70 / 5.70 / 5.70 | 0 / 0 | 828,237 | 19.5% / 80.5% / 0.00% | 450,234 | 42.8% / 57.2% / 0.00% |
| Snow | 148 / 193 / 215 | +45% | +12% | 5.60 / 5.60 / 5.60 | 0 / 0 | 1,861,129 | 59.0% / 41.0% / 0.00% | 2,659,053 | 84.7% / 15.3% / 0.00% |

This reproduces the previous agent's table exactly. Further readings:

* **Play.** R's final state equals native's on 180 of 200 games; win turns differ in 2 (Gods gi 1560006 T7 vs T6,
  Niv gi 1560018 T4 vs T3, both slower). Job digests R == O on 24 of 40 jobs.
* **No "Capped" verdict anywhere.** Every no-verdict in the b2 census is Unmodeled.
* **Where R's CPU goes.** A's own solve time is 3% (Gods) to 47% (Sea) of R's CPU (gate memo-hit rate 38-98%).
  Hinata's +85% is mostly paying twice: A works out a no-verdict, and then the native chain answers the same ask.
* **Caveat on size.** 20 games per deck is a coarse quality check. The Dec 11 losses were 17-29 slower games in 500
  (Elves, Jumbo, AA), so about 1 would be expected in 20. "0 slower" here is consistent with those being fixed,
  not proof of it.

### 2.2 b2: A's verdict against the engine's own apply of the line (R arm, same 200 games)

| deck | asks (gate + consider) | A pays, applier drops an action | ...of which A's certificate replays | A refuses, applier resolves every action |
|---|---|---|---|---|
| AccomplishedAlchemist | 1,073,774 | 2,762 (0.26%) | 846 | 92,995 (8.66%) |
| BloodSun | 8,276,807 | 1 | 0 | 13,438 (0.16%) |
| EldraziDisplacerFlicker | 162,718 | 876 (0.54%) | 760 | 2,437 (1.50%) |
| Elves | 13,357 | 287 (2.15%) | 282 | 72 (0.54%) |
| Gods | 1,103,277 | 9,989 (0.91%) | **0** | 15 |
| Hinata | 6,009,347 | 48,991 (0.82%) | 1,693 | 1,308 (0.02%) |
| JumboCactuar | 267,457 | 111 (0.04%) | 83 | 20,085 (7.51%) |
| NivMizzetCombo | 572,794 | 8,210 (1.43%) | 5,814 | 1,244 (0.22%) |
| SeaCreatures | 1,278,471 | 258 (0.02%) | 258 (all) | 3,873 (0.30%) |
| Snow | 4,519,616 | 144 | 144 (all) | 4,026 (0.09%) |

The per-site split (gate / consider) is in `analysis-b1b2.txt`; gate dominates everywhere except Hinata's
pays-drops (29,644 gate / 19,347 consider).

**The right-hand column overstates A's replace gap: b3 shows native's gate refuses most of the same lines.** For
example, AA [Utopia Sprawl, Staff of Domination, Seedcradle Witch] (4,752 b2 refusals): native refuses it in all
1,440 b3 records. Jumbo [Tooth and Nail, Lightning Greaves] (2,348): native refuses 305 of 305. AA [Utopia Sprawl,
Seedcradle Witch] (6,286): native refuses 984 of 1,157. Both gates are conservative there, and the engine's apply
can still resolve the line. Report §8.1 already noted that the audit's "pass" is the drop sinks' silence, so it is
not by itself proof of a legal payment. So this column measures how conservative both gates are against the
applier. It does not measure A against native.

### 2.3 b3: A against native's own verdict on the same subsets (native play, 16 games, A shadowed on every 4th call)

Native's FINAL verdict = its site's answer, then its deferred check on a provisional admit, then the engine's own
apply of the line. Shares are of the sampled records of these 16 games (chosen for the most b2 disagreements),
not of the deck.

| deck | site | records | both pay | both refuse | A refuses, native pays | A pays, native site/deferred check refuses | A pays, native admits, applier drops | A no verdict (native pays / refuses) |
|---|---|---|---|---|---|---|---|---|
| AccomplishedAlchemist | gate | 66213 | 28899 (43.6%) | 28564 (43.1%) | 1348 (2.0%) | 511 (0.8%) | 78 (0.1%) | 6741 (10.2%) / 72 (0.1%) |
| AccomplishedAlchemist | consider | 6252 | 4026 (64.4%) | 899 (14.4%) | 74 (1.2%) | 61 (1.0%) | 0 (0.0%) | 1079 (17.3%) / 113 (1.8%) |
| BloodSun | gate | 106630 | 87176 (81.8%) | 19453 (18.2%) | 0 (0.0%) | 0 (0.0%) | 0 (0.0%) | 1 (0.0%) / 0 (0.0%) |
| BloodSun | consider | 226384 | 220112 (97.2%) | 3089 (1.4%) | 16 (0.0%) | 3167 (1.4%) | 0 (0.0%) | 0 (0.0%) / 0 (0.0%) |
| EldraziDisplacerFlicker | gate | 113 | 21 (18.6%) | 71 (62.8%) | 17 (15.0%) | 1 (0.9%) | 0 (0.0%) | 1 (0.9%) / 2 (1.8%) |
| Elves | gate | 22 | 18 (81.8%) | 3 (13.6%) | 1 (4.5%) | 0 (0.0%) | 0 (0.0%) | 0 (0.0%) / 0 (0.0%) |
| Gods | gate | 1899 | 1815 (95.6%) | 52 (2.7%) | 0 (0.0%) | 0 (0.0%) | 32 (1.7%) | 0 (0.0%) / 0 (0.0%) |
| Hinata | gate | 60704 | 12467 (20.5%) | 18144 (29.9%) | 268 (0.4%) | 0 (0.0%) | 7061 (11.6%) | 3778 (6.2%) / 18986 (31.3%) |
| Hinata | consider | 40534 | 15594 (38.5%) | 1341 (3.3%) | 0 (0.0%) | 159 (0.4%) | 781 (1.9%) | 14935 (36.8%) / 7724 (19.1%) |
| JumboCactuar | gate | 17445 | 793 (4.5%) | 16447 (94.3%) | 202 (1.2%) | 1 (0.0%) | 2 (0.0%) | 0 (0.0%) / 0 (0.0%) |
| JumboCactuar | consider | 3587 | 692 (19.3%) | 2860 (79.7%) | 0 (0.0%) | 34 (0.9%) | 1 (0.0%) | 0 (0.0%) / 0 (0.0%) |
| NivMizzetCombo | gate | 1009 | 651 (64.5%) | 312 (30.9%) | 4 (0.4%) | 38 (3.8%) | 4 (0.4%) | 0 (0.0%) / 0 (0.0%) |
| NivMizzetCombo | consider | 90 | 63 (70.0%) | 18 (20.0%) | 2 (2.2%) | 6 (6.7%) | 1 (1.1%) | 0 (0.0%) / 0 (0.0%) |
| SeaCreatures | gate | 62463 | 8813 (14.1%) | 53000 (84.9%) | 375 (0.6%) | 275 (0.4%) | 0 (0.0%) | 0 (0.0%) / 0 (0.0%) |
| SeaCreatures | consider | 45473 | 10661 (23.4%) | 31550 (69.4%) | 0 (0.0%) | 3262 (7.2%) | 0 (0.0%) | 0 (0.0%) / 0 (0.0%) |
| Snow | gate | 120933 | 47659 (39.4%) | 73274 (60.6%) | 0 (0.0%) | 0 (0.0%) | 0 (0.0%) | 0 (0.0%) / 0 (0.0%) |
| Snow | consider | 15859 | 10478 (66.1%) | 2944 (18.6%) | 0 (0.0%) | 2437 (15.4%) | 0 (0.0%) | 0 (0.0%) / 0 (0.0%) |

* **On gate records A answers, A and native agree on 95-100%** on AA, Blood Sun, Gods, Jumbo, Niv, Sea and Snow.
  EDF is 84% on only 113 records (one game). Hinata's large disagreement is lines that BOTH gates admit and the
  applier then drops (11.6% of gate records), not A-only answers. At consider, the disagreements are mostly A-only
  admits (below).
* **A-only refusals ("A refuses, native pays") are 0-2% of records** (AA 2.0%, Jumbo 1.2%, Sea 0.6%, Hinata 0.4%,
  Niv 0.4%; EDF 17 of 113). Each one is refused by A's order-free bound, or after its aura-window / order-rule
  search (the ordering cases) (§4.2).
* **A-only admits** ("A pays, native refuses") are mostly at consider: Snow 15.4%, Sea 7.2%, Blood Sun 1.4%. A's
  certificate passes on them, and for Sea and Snow native's own site admitted them provisionally before its deferred
  check refused. These are A gains over native's consider chain, not defects. Play still matched native in b1.
* **A no verdict** follows §4.1: Hinata 37-56% of records, AA 10-19%, elsewhere about 0.

## 3. Comparison with the Dec 11 tables (report §8: `ip500`, 500 games; `t1`, 20 games audited)

| deck | CPU vs native Dec 11 -> now | quality Dec 11 (paired d turn) -> now (slower in 20) | pays-drops gate / consider, t1 -> b2 | refuses-applier-pays gate / consider, t1 -> b2 |
|---|---|---|---|---|
| Sea Creatures | +136% -> +94% | -0.002 (neutral) -> 0 | 1,098 / 2,651 -> 38 / 220 | 0 / 0 -> 3,452 / 421 |
| Jumbo Cactuar | +62% -> +10% | **+0.056** -> 0 | 197 / 6 -> 70 / 41 | 4,633 / 144 -> 20,006 / 79 |
| Elves | +24% -> +35% | **+0.034** -> 0 | 333 / 0 -> 287 / 0 | 2,319 / 0 -> **72 / 0** |
| NivMizzetCombo | +48% -> +61% | +0.006 -> 1 slower | 3,603 / 2,128 -> 4,557 / 3,653 | 900 / 79 -> 1,197 / 47 |
| Eldrazi Displacer Flicker | **+464%** -> -18% | +0.004 -> 0 | 2,104 / 314 -> 846 / 30 | 14,077 / 256 -> 2,307 / 130 |
| Accomplished Alchemist | **+310%** -> +33% | **+0.045** -> 0 | 2,610 / 2,706 -> 1,767 / 995 | 53,372 / 26,655 -> 89,817 / 3,178 |
| Blood Sun, Gods, Hinata, Snow | not measured Dec 11 | -- | see §2.2 | see §2.2 |

Seed blocks differ (t1 and b2 are both 20 games per deck), so per-deck counts move with the games, not only with
the code.

* **The Dec 11 missing mechanics:**
  * **Elves Elf-count scaler: FIXED.** It was really haste grants (R15, `bb2508658`) plus scaler growth.
    Elves refusals fell from 2,319 to 72, and play matches native.
  * **AA repeat sentinel: FIXED as a wrong verdict.** `MTG_RESOURCE_UNTAP_LOOP` is default ON, and no 2^20 bill
    appears. Staff of Domination's loop is now an honest "not built" no-verdict (§4.1). The AA lines that A alone
    refuses are all Staff / Crab Umbra / Seedcradle Witch activation lines, refused by A's order-free bound (§4.2).
  * **Jumbo: mostly fixed.** Play matches native. The remaining A-only refusals are Overgrowth +
    Chariot / Greaves lines that A's order-free bound refuses on untapper supply, the same shape as Dec 11's open
    case (§4.2). The residual mode-1 loss (+0.014) was never root-caused.
* **CPU fell most where one pathology dominated** (the EDF / AA order search, removed in session 6). On the plain
  decks, replacement still costs more than native: Sea, Niv, Snow and Hinata cost +45% to +94%.

## 4. Item 2: the remaining no-verdict and refusal causes

Mechanic and class per cause. CONTAINED = one local model change in A, of a kind A has fixed before at about
1-3 h with few breaks. STRUCTURAL = the cause is in how A is attached to the engine, not in the model.

### 4.1 No verdict (A answers Unmodeled; the native chain answers instead)

Census: b2's 1/256 shadow over the R games, gate + consider records with no verdict (none Capped).

| deck | share of R asks with no verdict (gate / consider) | cause (A's reason string, `ResourceSolver.cpp`) | sampled records | mechanic | kind / rough size |
|---|---|---|---|---|---|
| **Hinata** | **86.4% / 57.9%** | "needs unmodelled supply: untap ritual: Reality Spasm" (`CastUnmodeled`, l.1523: `untap_x_mana_sources` is marked SOFT unmodelled supply) | 23,005 of 23,005 (100%); also every Hinata no-verdict at the payer sites (sps 11,550, ops 6,181, apco 435) | Reality Spasm {X}{U}{U}, "untap X target permanents", X cancelled by Hinata's per-target discount (`discount_targets_scale_x`). A does not credit the untapped sources' second tap. If the line is unpayable without that supply, A cannot say Unpayable, because the supply might cover it. It cannot say Payable either. So at least 86% of Hinata's gate asks are subsets that include Reality Spasm and are not payable without it. | CONTAINED, class d. One supply effect: untap up to X own tapped mana sources at resolution, with X a choice whose cost is reduced per target. The parts exist: ETB "untap N lands" (Cloud of Faeries, §11, 3 commits, 1.4 h, 0 breaks), and the certificate already treats `untap_x_mana_sources` as a tap-ahead step (l.3198). The new part is the X-dependent cost (l.1524 marks "dynamic cost after earlier steps" as hard today). Roughly half a day to a day. |
| AccomplishedAlchemist | 6.0% / 7.1% | "Staff of Domination self-untap between activations not built" (l.1451) 181; "untap loop before a later step (the loop's later activations spend board supply)" (l.2397) 55; "Staff of Domination untap loop not built" (l.1455) 20; "special step not built" 1 | 257 | Repeated activations of one permanent with a mana-paid self-untap (Staff {1}: untap) feeding Crab Umbra / Seedcradle Witch untap loops. This is report §1.2's group R2 ("K activations"), which the Dec 11 report flagged as the churn-risk group. | CONTAINED in location (one effect family in `ResourceSolver.cpp`), but the one group A's own report called churn risk: each loop iteration is a timed supply/demand pair, and the loop already exists for Seedcradle Witch (session 6). About 1 day. |
| BloodSun | 0.78% / 0.01% | "life-budget prototype exhausted fixed choices (life effects incomplete)" (l.5053) 105; "life-budget witness: you control no copy of ..." / "-1 life" 5 | 110 | A's life-payment model is a prototype with a fixed-choice cap. When the cap runs out, A gives no answer. | CONTAINED, class d/e (finish the life model or raise its cap). §78/§85 life fees took 2 commits / 1.6 h. Small. |
| EldraziDisplacerFlicker | 5.25% / 2.54% | "automatic Clue crack may be skipped when it cannot be funded" (l.1438, a `refusal_unknown`) | 38 | The engine's automatic Clue-crack POLICY may skip a crack. A can prove a pay, but it cannot prove a refusal without copying the policy. | Class a (A must copy an engine policy, a second description). Small to write, but it is exactly the agreement shape that recurs. |
| Elves | 5.48% / -- | "hasted life/power-scaled dork in line: Marwyn, the Nurturer" (l.1263, soft) | 3 | Marwyn's tap yields her power, and her power grows with life gained in the line. | CONTAINED, class d. Small. |

So **Hinata's 86% has a single cause**, and it is a missing mechanic, not a cap. With it built, Hinata would join
the 93-100%-answered decks. No cause in this table is structural.

### 4.2 Refusals that native does not make, and admits the applier drops

From b3 (native play, A shadowed on 1 in 4 gate / consider calls; table in §2.3):

| deck | where A and native disagree | mechanic | kind |
|---|---|---|---|
| AccomplishedAlchemist | A refuses / native pays on 2.0% of gate records: Staff of Domination, Crab Umbra and Seedcradle Witch activation lines ([Staff, Crab Umbra] 272, [Staff, Witch] 149, [Witch] 123, [Ezuri, Staff, Umbra] 117, ...). Every one is refused by A's ORDER-FREE BOUND (total supply < demand; 1,343 of 1,348 records), on lines native's gate admits and the engine's apply resolves. A pays / native refuses on 0.8% ([Sprawl, Staff, Umbra] 171, [Sprawl, Staff] 145) | The R2 activation loops of §4.1. A's bound credits less supply than the engine realises from repeated untap activations, so A's refusal is wrong there (a model gap in the bound). Elsewhere A credits more than native's flat pool | CONTAINED in location (the bound's supply count for untap activations); the R2 churn-risk group |
| JumboCactuar | A refuses / native pays on 1.2% of gate records: [Overgrowth, Chariot of Victory] 40, [Overgrowth, Chariot, Chariot] 35, [Overgrowth, Lightning Greaves] 26, [Overgrowth, Overgrowth] 21; all refused by A's order-free bound at the first step (Overgrowth) | The same shape as Dec 11's open Jumbo case (report §8.1: "modelled supply 7 G against 9"): the bound credits less untapper supply (Arbor Elf / Voyaging Satyr re-tapping an Aura'd land) than native and the engine's apply realise. Still not root-caused | CONTAINED in location (the bound's untapper supply), open since Dec 11 |
| SeaCreatures | A refuses / native pays on 0.6% of gate records: land-Aura stacks ([Overgrowth, Overgrowth] 73, [Utopia Sprawl, Wild Growth, Wild Growth] 63, [Overgrowth, Sprawl, Wild Growth, Wild Growth] 42, ...), after the aura-window search and the engine-rule order | The ORDERING CASES: a line only an order other than the plan's or the engine rule's pays. A has no order search (USER ruling, session 6: "I don't want to search every order"); native gets the order from `ApplyPayableCastOrder` | STRUCTURAL by ruling: report §9.4 (2,026 OK -> MISS when the order search was removed, Sea 663). Each fix is a hand-written order rule, none implemented |
| Hinata | A refuses / native pays on 0.4% of gate records: [Irencrag Feat, Magma Opus] 164, [Feat, Soulfire Eruption] 68; all refused by the order-free bound at the second step | Irencrag Feat's seven-{R} ritual followed by a multi-target spell under Hinata's per-target discount: the bound's demand or supply for that pair differs from the engine's | CONTAINED, class d (small) |
| Hinata | **Shared, not A's:** 11.6% of gate records are lines BOTH gates admit and the applier then drops: [Crackle, Soulfire, Irencrag Feat] and the like | Irencrag Feat: "you can cast only one more spell this turn" (`max_casts_after`). Neither gate checks it. A's certificate replays only 1,693 of 48,991, so this is not a payment that A gets right and the applier gets wrong. | Shared enumerator / legality gap (class a in both systems). Not a replace gap |
| Gods | Shared: 1.7% of gate records both admit, applier drops (Careful Study, Faithless Looting, Life from the Loam, Magus of the Bazaar). A's certificate replays none (0 of 9,989 in b2) | Draw / discard / dredge lines whose later casts depend on cards the earlier steps draw or discard: not a mana question | Shared, not mana; not a replace gap |
| BloodSun | A pays / native refuses on 1.7% of consider records ([Time Warp] 460, [Blood Sun] 240, ...) | A admits single expensive casts at consider that native's consider chain refuses. These are likely A gains, with 0 applier drops | Not a defect; unresolved whether they matter (play matched native) |
| Niv, EDF, Elves, Sea, Snow | b2 pays-drops are mostly lines A's certificate replays (Niv 5,814 of 8,210; EDF 760 of 876; Elves 282 of 287; Sea and Snow all) | The engine's payer re-decides the payment and strands a later cast that A's payment would fund | Class c, payment re-decided after the search: the "Stage 2" prize. Not fixable in the model at all |

**Reading.** Every A-only refusal in b3 comes from two places: A's order-free supply bound, on three named
mechanics (untap-activation loops, untapper re-taps of Aura'd lands, Irencrag Feat + Hinata's discount), which are
local model fixes; and the ordering cases (Sea), which exist by the USER's no-order-search ruling. The larger disagreements are not A's: lines both gates admit and the applier drops (Hinata,
Gods), and lines A's certificate pays but the engine's payer re-decides and drops (class c). Those are outside the
model, and replacing the gate does not touch them.

## 5. Item 3: how a fix lands in A vs in native

### 5.1 History: the two fix chains side by side

| measure | native (Oct 25 - Dec 10, 40 fixes, ~184 commits) | A (Dec 10-19, 53 rows, 128 src commits) |
|---|---|---|
| Regressions per fix | 23 of 40 fixes (0.58) had a recorded regression or a follow-up repair | 23 seeds over 60 ledger fixes (0.38 per fix), in 8 break events; 6 of 23 never repaired in A's core |
| Rework share (commits changing an earlier landed fix) | 47% (69% excluding Worldfire's 65 per-line rule commits) | 45% overall: **25% Dec 10-12, 75% Dec 13-19** |
| Largest class of effort | c, payment re-decided after the search: 58% of commits (35% excluding Worldfire); a, two descriptions disagree: 32% | d, missing mechanic: 26%; e, cost / budget: 26%; c: 19%; b, integration seams: 15% |
| Which classes broke things | a 10 of 15 rows; c 9 of 17 | b 6 of 9 rows; c 3 clear + 2 ambiguous; e 3 of 8; d 2 games |
| Convergence | Clean decks 1/21 (11-03) -> 28/69 (12-10); issue decks 31 (11-16) -> 41 (12-10): a plateau | No native defect class moved (ENUM-GAP, APPLY-DROP, ORACLE-GAP unchanged); A's own defect list kept producing new integration defects through Dec 19 (latch, payfix, augmeter) |

The two regression rates are measured differently: native counts fixes with any recorded slower game or follow-up,
while A counts broken seeds on fixed controls. They cannot be compared closely. Neither is near zero, and A's is
not a step change.

**Per-fix landing, measured from the history (facts, not estimates):**

* **A, class d (missing mechanic):** 14 rows, 33 commits, typically 0.3-2.6 h each. 2 games broke, plus 4
  own-logic corpus defects. Each landed as one `EffectOf*` or bill change in `ResourceSolver.cpp`, verified on the
  shadow corpus (records OK/GAIN/MISS) and then the ledger controls. This is the shape A was built for, and it works.
* **A, classes b / c / e (integration):** 30 rows, 76 commits (59%). These are 6 of 9 b rows broken, 11
  certificate reworks, and multi-day lines (row 43: ~3 days; row 44: ~1 day; latch: 36 h unnoticed, then a
  138,000-game rerun). They touch `Play.cpp`, `Certificate.cpp`, TurnSolver's gate / consider hooks, the executor's
  certificate replay, the budget meters and the allowance. They were verified by whole-cohort A/B blocks
  (69,000-483,000 games), because a seam defect shows as play drift anywhere.
* **Native, class a:** 15 rows, 10 of them with a regression. Each fix adds a rule to one of ~15 payability
  approximations (§5.1 of `unified-mana-payment-solver.md`: land Auras encoded at ~14 sites, filters at ~10), and
  a second site then disagrees. Example: the `wild` {C} class was fixed four times (#1, #14, #15, PREPAY_FLOAT_C_PHYS).
* **Native, class c:** 17 rows, 107 commits. The line-keep rung (#25-#29, #36), Worldfire's 65 per-line reserve
  rules, the Dragonstorm APPLY-DROP rounds 1-5. Each changes the post-search payer, and the next deck's line finds
  the next hole.

### 5.2 Each remaining cause: how a fix would land in A and in native

| cause | landing in A | landing in native | verification | rough effort A / native |
|---|---|---|---|---|
| Hinata: Reality Spasm untap ritual | One effect in `ResourceSolver.cpp` (`CastUnmodeled` -> an `EffectOf` supply event with an X choice and an X-dependent discount); the certificate's tap-ahead step exists | Already answered by native's chain (it is what answers today); the card note says the X-untap combo is the HinataProvider's deferred Layer-2 item, so native's own coverage of the line is partial | Shadow corpus on Hinata + ledger controls | 0.5-1 day / n/a (native: provider work, unknown) |
| AA: Staff of Domination self-untap loop (R2) | Extend the existing untap-loop model (session 6) to a mana-paid self-untap; same file | Native pays it through TapForCostShared's activation handling; its gate approximates it in the flat pool | Corpus + AA controls; AA is the deck where A's R6 / untap-loop fixes exposed 3,339 / 757 records | ~1 day / unknown; churn-risk group in both |
| Blood Sun life budget | Finish the life model or raise its fixed-choice cap (l.5053) | n/a (native has no such cap) | Corpus | hours |
| EDF Clue crack policy | Copy the engine's auto-crack policy into the model (a second description of a policy) | n/a | Corpus | hours, but class a |
| Sea ordering cases (§4.2) | A hand-written order rule per §9.4 shape (the USER agrees each), or an order search (ruled out) | Native already gets these from `ApplyPayableCastOrder` | Corpus + Sea controls | hours per rule; recurring (every new Aura shape) |
| Jumbo / AA / Hinata bound refusals (§4.2) | The order-free bound's supply count for untap activations, untapper re-taps and the Feat + discount pair (`ResourceSolver.cpp`). The Jumbo case has been open since Dec 11 | Native already admits these lines | Corpus + controls | hours each; the Jumbo one was open for 9 days |
| Payment re-decided (Niv, EDF, Sea, Snow, Elves pays-drops) | Stage 2: the applier and the executor pay by A's certificate. Four parts (report §8.3): two apply worlds with 68 `TapForCost` call sites, per-final-plan certificates, breakpoint hand-off, and fallback on a failed script. The certificate path has been reworked 11 times so far | Per-line payer rules (Worldfire 65 commits; Dragonstorm 12 commits over 26 days) | Whole-cohort A/B | weeks / per line, recurring |

### 5.3 The three named native defects

| defect | what it is (coverage inventory, 2026-12-16) | with A | landing in A vs native |
|---|---|---|---|
| Mirrorwing ENUM-GAP 18/18 | All 18 pinned by ablation to the fresh-Treasure HOLD policy (a payer/provider policy), not to payability | Unchanged (18/18 in both arms) | Neither system's gate is the cause. The fix is a policy change in the provider / payer in both. A adds nothing. |
| Merfolk ORACLE-GAP 52/52 | The oracle (ManaOracle) and the engine disagree; 48 of 52 are in a game already won T5 | Unchanged | ManaOracle stays in both designs. Same landing in both; A adds nothing. |
| Beasts APPLY-DROP 236/236 | The applier drops a dropped-fee alternative; the pump-checker discrepancy is open | Unchanged | Class c. In native, a payer rule. In A, only Stage 2 would touch it. |

None of the three is in the part A replaces. A replacement of the gate and consider chains does not reach any of
them.

## 6. Which root classes a design could remove by construction (facts only)

| class | native share of commits | A share | evidence about removability |
|---|---|---|---|
| a. two descriptions of payability disagree | 32% (15 rows) | 8% (5 rows) | A merged native's ~15 approximations into one model, and A's class-a share fell to 8%. But the model is still a second description beside the engine's apply: the Clue-crack policy (§4.1), Irencrag Feat's cast limit (§4.2), and the Dec 11 sentinel are all disagreements between A's model and the engine. D (one description: the engine's own apply) agreed with the engine on 26,575 of 26,575 Sea plans. |
| b. integration seam | <1% (1 row; secondary in 3) | 15% (9 rows, 6 with breaks) | Native had almost none because it IS the engine. A's seams exist because A was added beside native (gate, consider, payer, executor, meters, rollouts). In replacement mode (R) the augment seams (allowance, meters, latch) do not exist. The gate / consider / applier seam remains. |
| c. payment re-decided after the search | 58% (17 rows) | 19% (13 rows; 11 certificate reworks) | The largest class in both. It exists whenever the payer re-decides a payment the search already chose. A's certificate replays most of A's pays-drops (Sea, Snow, Elves all, Niv 71%, EDF 87%), so a design in which the line carries its payment and the executor replays it would remove those by construction. A has not built that (Stage 2). |
| d. missing mechanic | 3% (1 row) | 26% (14 rows, few breaks) | Never removable; it is the work itself. A shows a single model makes it cheap and contained. |
| e. cost / budget | 3% | 26% | A's e-work is the price of a second solver on every ask (here +10% to +94% CPU on 8 of 10 decks). A design that does not run a second solver beside the first would not have it in this form. |
| g. USER-owned order / hold rules | 4% | -- (A's ordering cases, report §9.4, are the analogue) | Policy, not mechanism. |

## 7. Item 4: size (secondary)

If A answered every gate and consider ask, about 3,000 native lines become deletable: the two chains (1,491 + 554
lines in `TurnSolver.cpp`) plus 52 helpers (1,026 lines). That is about 3,000 of ~31,000 native mana lines. The
payer (`TapForCostShared*`), the order decider and ManaOracle all stay, while A adds ~12,300 lines.

## 8. Open items (status, not questions)

* b3's coverage is 16 games, chosen for the most disagreements, so its shares are of those games, not of the deck.
* The audit's "applier pays" relies on drop-sink silence (report §8.1). It was not re-verified here.
* Gods gi 1560019 diverged under audit (b1 T7, b2 no win by T8). Not investigated.
