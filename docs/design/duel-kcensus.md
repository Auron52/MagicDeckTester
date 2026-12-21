# NC-K census: how often is EE's root pick carried by 1-2 of the K samples? (2026-12-20/21)

This is measurement only. It changes no play, and the choice of K stays with the USER. The USER's words (2026-12-20):
*"Maybe, but perhaps we don't even want 16 samples, but 12 or something else. It really comes down to how much value
this provides in terms of winning, which I'm not sure of. If there is a tendency to get drawn away by 1-2 bad rollouts
it might make sense to have enough that these don't derail sensible play"*

## What was run
* EE (side A) vs Stompy Surprise, Merfolk, Unpredictable Cyclone and Burn, 10 deals each, 40 games. K8 on both sides,
  with the standard duel job shape (k16-extension E315B: budget_ms 20, turn budgets 100, race/respond/develop/develop_alt
  on, nc + nc_known on, max_turns 15). Manifest: `duel-kcensus/mkman.py <out> 10`. EE seed 8200001+e with
  e = 300+20*o+i; opponent seed 8100001+i.
* Binary: the tip-src Release build (HEAD:src d146a72c, clean; the rs1-burn build, snapshot
  `build/scratch/duel/kcensus/bin/mtg.tip`). It ran with the existing print-only `MTG_NCK_TRACE=1`, in the small-job
  lane with 2 threads (`duel-kcensus/run_trace.sh`). Raw stderr is in `build/scratch/duel/kcensus/tr/out/batch.err`.
* `trace2census.py` rebuilds one line per decision from the trace: every candidate's win turn on each of the K
  samples. `analyze.py` recomputes `nck::Pick` and the census measures. Pick was reproduced on 119/119 decisions here
  (and 362/362 in the older traces below), so the reconstruction is faithful. Two inputs are approximated because the
  trace does not print them: the entry flag (rule: no absent sample, and the candidate is a sample's own proposal or
  wins somewhere) and the land tie keys.

## The aggregate, from the code (src/ai/AIEngine.cpp ~5121-5340, src/ai/NcK.h)
Each of the K samples (joint draws of EE's library order and the opponent's hidden hand and library) runs EE's own
search, which proposes a root plan. Every proposed plan, plus `<pass>`, plus whatever the completeness rounds find, is
then scored on EVERY sample by the same search with its root restricted to that plan. A plan's score on a sample is its
win turn, or no-win (max_turns+1 = 16).

`nck::Pick` ranks the plans by:
1. most samples won;
2. then the lowest sum of win turns;
3. then the land-drop tie key;
4. then the candidate order.

So it is not a vote; it is "win count, then mean turn".

## Census definitions (analyze.py)
* **Material alternative:** a plan whose multiset of non-land cards cast or activated differs from the winner's.
  Land, fetch, order and Aura-target variants of one play count as the same play.
* **L1 / L2 flip:** Pick is recomputed with 1 (or 2) of the 8 samples removed. It counts as a flip when the new pick
  is a materially different play.
* **Carried <= 2:** the winner's lead over the best material alternative rests on 1-2 samples. Either it leads by 1-2
  samples won, or the samples won are equal and its turn-sum lead disappears once its 1-2 best samples are removed.
* **Derailment shape** (the USER's case): the runner-up is at least as fast on every sample where both win, strictly
  faster on one, and loses only on the 1-2 samples that hand the winner its lead.
* **Bootstrap P(same play):** the 8 samples are resampled with replacement at n = 8, 12 and 16. This is a plug-in
  estimate: it cannot see worlds the 8 samples missed, so it flatters larger n.

## Results: review set 1, K8, 40 games
EE made 279 root decisions. In 160 of them all 8 samples' own searches proposed the same plan, so no aggregate was
needed. 119 were scored. Of those, 88 were decided by the samples between materially different plays. Of the other
31, 19 were exact ties settled by tie order, and 12 had only one entered candidate or only same-play variants.

| opp | root dec. | sample-decided | L1 flip | flip <=2 | carried <=2 | derail shape | 1-sample win lead or 1-turn lead | boot P(same) n=8/12/16 |
|---|---|---|---|---|---|---|---|---|
| Stompy | 58 | 18 | 8 (44%) | 10 (56%) | 15 (83%) | 1 | 13 (72%) | 0.81 / 0.84 / 0.88 |
| Merfolk | 64 | 20 | 2 (10%) | 5 (25%) | 13 (65%) | 0 | 6 (30%) | 0.94 / 0.95 / 0.96 |
| Cyclone | 106 | 30 | 10 (33%) | 14 (47%) | 16 (53%) | 0 | 13 (43%) | 0.85 / 0.90 / 0.92 |
| Burn | 51 | 20 | 5 (25%) | 9 (45%) | 16 (80%) | 2 | 8 (40%) | 0.89 / 0.91 / 0.93 |
| **ALL** | 279 | 88 | 25 (28%) | 38 (43%) | 60 (68%) | 3 (3%) | 40 (45%) | 0.87 / 0.90 / 0.92 |

Per game, that is about 1 decision that a change of 1-2 samples would flip to a different play, about 0.6 that a
single sample would flip, and 0.075 of the derailment shape.

By turn (L1 / flip <=2 among sample-decided decisions):

| turn | decisions | L1 | flip <=2 |
|---|---|---|---|
| T1 | 22 | 4 | 6 |
| T2 | 21 | 7 | 12 |
| T3 | 21 | 8 | 10 |
| T4 | 10 | 1 | 2 |
| T5 | 6 | 3 | 5 |
| T6-7 | 8 | 2 | 3 |

The fragile picks are mostly T2-T3 development choices.

**Noise floor.** Two entered candidates that are the SAME play disagree on win/no-win in 2.5-4% of samples. Materially
different plays disagree in 6%. In the older traces the figures are 6-9% and 12-15%. A large share of the win/no-win
differences between plays is therefore of the same size as the evaluation's own noise. A 1-sample lead at K8 is often
inside it.

**Cyclone is a special case.** Almost every Cyclone decision is in a won game (EE won 9 of 10, with all 8 samples won
for most candidates). Its fragility is a 1-turn difference in the summed win turn, out of 8 samples. That is tempo
within wins, not win/loss.

**CPU at K8, per game** (from the [duel] lines):

| opp | EE (A) | opponent (B) | EE wins |
|---|---|---|---|
| Stompy | 394 s | 236 s | 3/10 |
| Merfolk | 561 s | 522 s | 2/10 |
| Cyclone | 627 s | 1225 s | 9/10 |
| Burn | 383 s | 113 s | 2/10 |
| ALL | 491 s | 524 s | 16/40 |

## Example decisions (per-sample win turns, nw = no win)
* **KC8__burn__01, T3 main1: derailment shape.**
  * Chosen, `Temple Garden` (hold): 8/8 won, `[8 11 12 8 8 8 9 11]`.
  * Runner-up, `Temple Garden + Parallax Wave`: 7/8 won, `[7 nw 12 8 8 8 9 11]`.
  * Wave is as fast or faster on every other sample; one sample (k=1) decides the pick.
* **KC8__stompy__00, T2 main1: derailment shape.**
  * Chosen, `Plains + Sterling Grove`: 4/8 won, `[7 nw nw 7 10 7 nw nw]`.
  * Runner-up, `Plains + Enchantress's Presence`: 3/8 won, `[nw nw nw 7 9 7 nw nw]`.
  * Presence is faster on k=4 and loses only k=0.
* **KC8__burn__01, T4 main1: the case K is FOR, not derailment.**
  * Chosen, `Parallax Wave`: 8/8 won at T8, `[8 8 8 8 8 8 8 8]`.
  * Runner-ups: `Enchanted Evening` `[8 8 8 8 nw 8 8 8]`, Opalescence and the land-only plan all lose k=4.
  * Wave is the only play that survives the world where every other play dies, and it is no slower anywhere else.
* **KC8__stompy__01, T3 main1.**
  * Chosen, `<pass>`: 4/8 won, `[9 nw nw 8 7 7 nw nw]`.
  * Runner-up, `+ Parallax Wave`: 3/8 won, `[nw nw nw 8 7 7 nw nw]`.
  * Passing wins only because of k=0. Removing that single sample casts the Wave.
* **KC8__cyclone__00, T5 main1: a turns-tier coin flip.**
  * Chosen, `<pass>`: mean 9.00, `[9 9 8 9 10 8 9 10]`.
  * Runner-up, `Idyllic Tutor`: mean 9.12, `[8 10 9 10 9 9 9 9]`.
  * 4 of the 8 single-sample removals flip the pick.

## Older K8 traces (recent binaries, general opponents)
| data | sample-decided | L1 | flip <=2 | carried | derail | boot P(same) n=8/12/16 |
|---|---|---|---|---|---|---|
| landdrop census (AL, Dragons, Merfolk, PD, Stompy; 3 arms deduped) | 76 | 36% | 57% | 74% | 8% | 0.84 / 0.88 / 0.91 |
| landtie fix arm (PD, 60 games) | 181 | 33% | 50% | 71% | 9% | 0.85 / 0.90 / 0.92 |

Full reports are in this directory (`review-set1-k8.report`, `sup_*.report`).

## Prior K16 data on these four opponents
This is a subset of the 419-pair K16 vs K8 A/B, run on an older binary:

| opp | EE wins K16 / K8 |
|---|---|
| Stompy | 6 / 5 |
| Merfolk | 6 / 3 |
| Cyclone | 15 / 16 |
| Burn | 6 / 4 |
| **total** | **33 / 28 of 80 (+6.25pp)** |

Discordant pairs split 9 for K16 and 4 for K8 (two-sided sign test p ~ 0.27, not significant). Over all 419 pairs the
difference was -0.72pp, 95% CI [-4.49, +3.06], with A-CPU at 2.09x.

## Reading for the K decision (input to the USER; the USER decides)
* **Fragility at the margin is common.** 43% of sample-decided picks, about one per game, would change with 1-2 samples.
* **The USER's derailment pattern is real but rare.** It is 3% here and 8-9% in the older traces, about 1 in 13 games.
  Some apparent derailments are the aggregate doing its job (the Burn T4 Wave hedge above).
* **More K helps decision stability modestly.** The bootstrap gives P(same play) 0.87 at K8, 0.90 at K12 and 0.92 at
  K16 for these decisions. That is an upper bound on the gain.
* **Measuring this in wins needs a big paired run.** In the 419-pair A/B, 15.5% of pairs were discordant. That gives a
  95% CI half-width of about ±5.5pp at 200 pairs per comparison and about ±3.9pp at 400.

## A/B design if the USER wants it
* **Manifest:** `python3 docs/design/duel-kcensus/mkman.py <out>.json <deals> 8,12,16`.
  * Paired: identical deals in every arm. Side B is fixed at K8; only `a_nc_k` differs.
  * Arms are interleaved per deal, so a partial run stays paired.
* **Run:** under the big-run lock, pooled, with `--threads $(nproc)`, `MTG_PGO=0` and `MTG_RSS_CAP_GB=20`. Unset
  `MTG_DUEL_CENSUS`, `MTG_DUEL_NC_K`, `MTG_DUEL_NC`, `MTG_DUEL_AGREE`, `MTG_DUEL_VIEWER_PROC` and `MTG_NCK_TRACE`. This
  is the same shape as `build/scratch/duel/castorder/run_ab.sh`.
* **Report:** wins per arm by opponent, with a paired CI.
* **Cost estimate** (K8 game ≈ 1015 core-s; K12 ≈ 1.55x on A, ≈ 1285; K16 ≈ 1550):
  * 50 deals per opponent (200 per arm, 600 games): ≈ 214 core-h, about 9 h on 24 cores.
  * 100 deals per opponent: about 18 h.
  * A K8-vs-K12-only run at 100 deals per opponent: about 11 h.
