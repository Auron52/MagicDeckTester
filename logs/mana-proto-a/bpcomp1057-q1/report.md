# Composite breakpoint q1: complete paired candidate sample

2026-12-14. This is a focused play-settings comparison of candidate
`mtg-bpc1` (SHA-256 `7b9a54c5571f1154517ce05ada0b71111dcadb6e6f4ee8af71eaf4459f356cc0`,
source commit `1a63140c1`) against frozen i137 in `fresh1049` (SHA-256
`9a0abbc0105df56ab488eb4e40040bee9ce5bb2b28570db5a1057d8f760379af`).
All 880 q1 manifest jobs are byte-identical to jobs in the published
`fresh1049` manifest: 4,400 games per arm, ten decks. The candidate has
`MTG_BP_DEV_SEQ_ALL` on by default; q1 also set `MTG_BPCOMP_CENSUS=1`.
`batch.out` ends with `=== BATCH done (880 jobs, 8800 games) ===` and every
job has complete per-game `.wins` and `.units` files. `analyze_q1.py`
reproduces `result.json` and `all-games.json.gz` from the archived q1 files
and the published `fresh1049` all-games file.

Only five win turns change versus the same-seed i137 jobs:

| Deck, seed | Arm | i137 | Candidate | Change |
|---|---|---:|---:|---|
| EldraziDisplacerFlicker 1519426 | original | T5 | T4 | earlier |
| EldraziDisplacerFlicker 1519426 | A | T5 | T4 | earlier |
| EldraziDisplacerFlicker 1519700 | A | T6 | T5 | earlier |
| Gods 1519162 | original | T7 | T8 | later |
| Gods 1519162 | A | T7 | T8 | later |

The EDF 1519700 recovery also holds at depth 8/unlimited in the separate
focused archive. EDF 1519426 is a finite-budget gain: i137 already finds T4
at depth 8/unlimited. The Gods regression is isolated to the composite lever
by the separate on/off replay. The candidate changes nine further play
digests without changing win turn: four in original, five in A.

| Arm | Games | i137 units | Candidate units | Unit ratio | i137 job CPU | Candidate job CPU |
|---|---:|---:|---:|---:|---:|---:|
| Original | 4,400 | 89,115,346 | 95,722,840 | 1.0741 | 8,522.921 s | 10,441.433 s |
| A | 4,400 | 89,566,992 | 96,244,285 | 1.0746 | 9,966.272 s | 12,390.564 s |

The pooled measured job CPU ratio is 1.2349. The q1 candidate emitted extra
composite census logs, and the two runs had different concurrent box loads;
this is an observed q1 cost, not a production CPU estimate. The unit increase
is deterministic on these identical jobs. The candidate has no net paired A
loss in q1 from Gods because the regression affects both arms, but the
one-turn absolute loss is a quality blocker. Do not cherry-pick this candidate
until that loss is explained and fixed, then repeat the play-settings quality
and CPU gates without the census flag.

The deterministic unit cost is uneven across decks. The counts below pool
both arms of each deck; `games/arm` is the number of fresh1049 seeds in q1.
They are recomputed from `result.json`, which in turn checks the archived
per-game unit receipts.

| Deck | Games/arm | i137 units | Candidate units | Ratio | Added units |
|---|---:|---:|---:|---:|---:|
| NivMizzetCombo | 200 | 12,290,104 | 14,989,851 | 1.2197 | +2,699,747 |
| Dragonstorm | 200 | 622,649 | 691,749 | 1.1110 | +69,100 |
| MeliraPod | 200 | 36,836,026 | 40,729,272 | 1.1057 | +3,893,246 |
| EldraziDisplacerFlicker | 1,000 | 26,163,572 | 28,756,011 | 1.0991 | +2,592,439 |
| Snow | 200 | 26,555,598 | 28,123,394 | 1.0590 | +1,567,796 |
| Elves | 1,000 | 3,861,921 | 4,072,529 | 1.0545 | +210,608 |
| AccomplishedAlchemist | 1,000 | 39,295,843 | 40,811,563 | 1.0386 | +1,515,720 |
| Gods | 200 | 21,563,811 | 22,239,852 | 1.0314 | +676,041 |
| FiveColour | 200 | 11,470,902 | 11,530,992 | 1.0052 | +60,090 |
| BreachingDragonstorm | 200 | 21,912 | 21,912 | 1.0000 | 0 |
