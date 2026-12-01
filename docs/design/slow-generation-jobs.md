# Slow generation jobs -- tracker

USER 2026-10-27: *"Let's keep track of the slow jobs. It might be necessary to do some optimizations."*

One section per deck/stage whose generation spends hours in a tail of degenerate rollouts. Each entry records
the evidence (where the numbers came from), the hands, and a mechanism *hypothesis*. A hypothesis is not a
diagnosis until a single-rollout repro has been profiled (census / odometer, see
`keepgen-cost-concentration.md`). Add a new run's numbers to the deck's section rather than a new section.

Machine context: this box has 23.5 GB RAM, and every engine run sets `MTG_RSS_CAP_GB=20`. The planned +16 GB
upgrade would raise that headroom; the cap must be re-derived after it is fitted. A run that reaches the cap
aborts itself, so the journal and its rolling backups bound the loss.

## Melira Pod -- mulligan (keep table), recipe `fast` (R=30), d3 b3, K=23

Run: artifact worker `artifact-queue-d7d6a5`, frozen at `60f525f17`. Generation binary: PGO, src tree
`aba41d81c`. The run started 2026-10-25 19:16 UTC, was paused by the USER on 2026-10-26 22:22 UTC (27 h in), and
resumed 2026-10-27 12:25 UTC.

Evidence: `decks/Melira Pod/Melira Pod.keepmodel.exhaustive.raw.json.slow.log` (rollouts over 30 s) and
`logs/Melira_Pod_mullgen/gen.log` (monitor lines and the top-3 list), both in the worker's frozen worktree.
Snapshot at 2026-10-27 19:11 UTC:

- **874 SLOW-ROLLOUTs (over 30 s), 50.8 core-hours between them.**
  - Duration: median 48 s, p90 143 s, p99 1,411 s.
  - Hand size: 579 at size 7, 246 at size 6, 45 at size 5, 4 at size 4.
- **The worst single rollouts, each one core for hours:**

  | time | size, draw/play, r | seed | hand |
  |---|---|---|---|
  | 36,891 s (10.2 h) | size 6, draw, r=20 | 18054083110755917170 | Kitchen Finks, Forest, Felidar Guardian, Caves of Koilos, Carrion Feeder ×2 |
  | 30,253 s (8.4 h) | size 7, play, r=1 | 4354685594354933543 | Orzhov Basilica, Murderous Redcap, Caves of Koilos ×2, Carrion Feeder ×3 |
  | 22,027 s (6.1 h) | size 7, play, r=1 | 4354685568366855579 | Kitchen Finks ×3, Caves of Koilos ×2, Carrion Feeder, Bloodthrone Vampire |
  | 7,642 s (2.1 h) | size 6, draw, r=1 | 4354686363641241394 | Orzhov Basilica, Forest, Carrion Feeder ×4 |
  | 1,778 s | size 7, play, r=1 | 4354685676544180110 | Reclamation Sage, Birds of Paradise, Ignoble Hierarch ×2, Chord of Calling, Carrion Feeder ×2 |
  | 1,583 s / 1,410 s / 1,166 s / 1,161 s | size 7 | — | Carrion Feeder ×2–4 with Chupacabra / Ranger / Finks |

- **87% of the slow-rollout time is in hands holding Carrion Feeder.**

  | card | slow rollouts | core-hours |
  |---|---|---|
  | Carrion Feeder | 557 | 44.4 |
  | Caves of Koilos | 325 | 36.3 |
  | Kitchen Finks | 635 | 32.4 |
  | Forest | 195 | 18.2 |
  | Orzhov Basilica | 313 | 17.9 |
  | Bloodthrone Vampire | 263 | 14.4 |
  | Felidar Guardian | 107 | 12.5 |

- **Memory and durability.**
  - Generator RSS: 9.6 GB → 10.9 GB → 16.5 GB by 18:47 UTC, against the 20 GB cap. The previous session saw
    16 GB in the same phase.
  - At 19:11 UTC the monitor warned that the journal had not been written for 4,444 s while 28,098 rollouts
    had been fed in the last 300 s. That work is unbanked: a kill or a cap abort discards it.
  - Throughput: roll7 sat at 0/s for about 2 h (16,202–22,503 s into the session, the tail of a sub-wave),
    then recovered to 93–111/s.
  - `keepgen-producer-barrier-and-durability.md` gives the discriminator between a producer barrier and cost
    concentration. Here the journal mtime is frozen (barrier-like) while SLOW-ROLLOUT size<7 entries keep
    appearing (concentration-like), so both may be present.

**Mechanism hypothesis (UNVERIFIED).** The deck runs two free sacrifice outlets: Carrion Feeder costs {B} to
cast and sacrifices a creature for a +1/+1 counter; Bloodthrone Vampire sacrifices for +2/+2. It also runs two
persist creatures, Kitchen Finks and Murderous Redcap, and the blink creature Felidar Guardian. Every
sacrifice is an activation with no mana cost, so it can sit at any point in the turn. Each persist return
re-triggers an ETB, and Redcap's ETB carries a target choice. With 2–4 Feeders the outlets can also eat each
other. The searched turn's branching would grow combinatorially in the number of sac-able bodies, which fits
both the hand list (Feeder ×2–4) and the RSS growth.

**DIAGNOSED 2026-10-27 (replay of the 62.9 s rollout, `Kitchen Finks x2; Caves of Koilos x2; Carrion Feeder x3`,
size 7 draw r=0, via `MTG_KEEP_REPLAY` on the frozen binary -- play digest b2c25a26e00f1eba reproduced).** The
hypothesis above was half right. The fodder sacrifices were already gated (`MeliraPodProvider::FodderSacUseful`,
the USER's 2026-09-05 rule), so the generic sac was not the problem. The cost is the COMBO-ACTIVE case: on the
board `Carrion Feeder x3, Kitchen Finks x2, Celes, Rune Knight` (Celes = a live loop-closer) the persist-loop
block in `CollectActions` emitted K=1 / growth-K variants for EVERY (outlet, persist body) pair, 12 loop actions,
crossed by the breakpoint enumeration into 13,824 plans per node. Two pre-combat decisions (t4, t5 of the
rollout) each ran into the 1M-unit decision work ceiling (`MTG_DECISION_WORK_X=1000` x b3), ~25 s each; an
ordinary rollout costs ~0.25 s (40-rollout sample: 25 ms - 1 s).

**Fix: `MTG_POD_LOOP_FOLD` (TurnSolver.cpp, default ON).** One loop variant per DISTINCT (outlet, body) state:
twin outlets / twin bodies (same card, tap state, counters, everything `PermIsPlainForFold` reads) give states
that differ only by permuting identical permanents, so the twin pair adds no reachable outcome. Oldest copy kept.
Single replay on the new binary: **69.1 s -> 5.2 s (13x), units 2.17M -> 229k, same win turn (6).**

**Replay A/B, same binary, `MTG_POD_LOOP_FOLD=0` vs `1`** (`MTG_KEEP_REPLAY_LIST`: every 8th slow-log line at or under
150 s, plus 1,000 ordinary sampled rollouts; generation suspended so both arms had the box):

| population | n | wall off -> on | avg win turn off -> on | on better / worse |
|---|---|---|---|---|
| slow tail | 98 | 14,212 s -> 2,146 s (**6.6x**) | 6.29 -> **5.98** | **30 / 0** |
| ordinary | 1,000 | 377 s -> 327 s (1.15x) | 5.764 -> 5.764 | 1 / 1 |

The freed budget buys play on the tail (30 rollouts win a turn earlier, none later), and the ordinary rollout is
untouched. Generation was restarted on the fixed commit with `MTG_KEEP_RETAIN_FOREIGN=b2c25a26e00f1eba` (USER
2026-10-27: "it would be nicer if we could retain what we have done") -- the rollouts banked under the old engine
stay in the journal.

**After the restart (2026-10-27 20:41 UTC, PGO, play 008e4fce2050a0cd).** The resume kept **600,866 completed
cell-sides (9,394,320 rollouts)** from the old engine and dropped 3,152,320 PARTIAL size-7 records, which re-roll.
The in-memory work since the journal's last write (17:56) was also lost. The SIGSTOP used for the A/B inflates
the last few pre-restart SLOW-ROLLOUT ages (~1,620 s each); ignore those entries.

| | before (12:25 session, 60f525f17) | after (99977194b, first 65 min) |
|---|---|---|
| size-7 rollouts | 560k in 28,700 s, with ~2 h at 0/s | 542k in 3,900 s, 100-150/s, no stalls |
| journal | unwritten for up to 8,852 s (subwave 274,256) | written continuously (subwave 35,031) |
| generator RSS | 16.5 GB | 4.8 GB |
| worst rollout so far | 22,027 s (6.1 h) | 2,082 s, the SAME hand and seed |

Still open: that hand (`Kitchen Finks x3; Caves of Koilos x2; Carrion Feeder x1; Bloodthrone Vampire x1`, size 7
play r=1, seed 4354685568366855579) still costs 35 min. It has two DIFFERENT free outlets (Feeder, Bloodthrone),
which the twin fold does not merge. That is the next replay to profile.

2026-10-28 02:43 UTC: the size-7 floor pass FINISHED (3,152,324 rollouts = 788,081 cells x 2 x play/draw) in
~5.9 h; the sub-tables are rolling at ~142/s, RSS 5.8 GB. New entry in the top 3: **994 s, `Llanowar Wastes x2;
Voice of Resurgence; Kitchen Finks x3; Bloodthrone Vampire`** (size 7 play r=1, seed 4354686331573145191), with NO
Carrion Feeder. The residual tail is therefore Bloodthrone Vampire + several Kitchen Finks, not the Feeder twins.

**Originally listed checks** (1 is answered above; 2-3 remain):
1. Single-rollout repro of the 7,642 s hand (Basilica, Forest, Feeder ×4: the smallest hand, nearly pure
   Feeder), run under the per-decision census. Does the time go to sacrifice-activation enumeration, and
   are interchangeable outlets/bodies being pooled the way the sac-outlet pooling collapse already does
   elsewhere?
2. Whether the free-sacrifice menu is reachable from positions where no payoff exists. On a goldfish board
   with no death trigger, persist return or counter consumer that matters, sacrificing is a pure loss.
   `SelfSacHasDeathPayoff` is the existing gate shape. If the menu is open without one, that is a sound
   dominance to collapse.
3. The unbanked-journal warning: a 4,400 s gap at 16 GB RSS is the durability risk named in the barrier
   doc. Check whether defect 1 (producer barrier) is still open at `60f525f17`.

**PAUSED by the USER 2026-10-28 03:43 UTC** ("cancel it for now ... restart it overnight to finish"), in the size-7
refine phase: 6.9% of 1,576,162 cell-sides frozen and accelerating (~100/s at pause). Estimate given to the USER
for the remainder: refine ~1-3 h, validation ~0.5-1 h, value leaf ~0.5-1 h (the generator's own "~91 h" guide is
pessimistic; it said 79 h for Goblins, whose size-7 phase took 11.4 h). Journal copied to
`.journal.prepause-20261028` (377 MB). Owed: the replay of the 994 s Bloodthrone hand
(`build/scratch/melira_replay/bt.err`, `MTG_DECISION_PROGRESS` + `MTG_BP_DERIVE_SLOW_MS` output).

**Bloodthrone replay DONE 2026-10-28** (the 994 s hand, `Llanowar Wastes x2; Voice of Resurgence; Kitchen Finks x3;
Bloodthrone Vampire`, size 7 play r=1, via `MTG_KEEP_REPLAY` on the frozen binary, play digest 008e4fce2050a0cd
reproduced). **640.8 s, win turn 6, only 374k units.** Almost all of it is ONE decision, rollout t6 pre-combat:
640.5 s for 356k units, about 1.8 ms per unit against ~0.03 ms per unit for an ordinary decision. That makes it a
**per-unit cost**, not branching inside the search, and the budget never binds because the work is not charged.
- Where the time goes: **906 `bp-derive-slow` breakpoint derivations, ~295 ms each, 331 s in total**, each deriving
  **86,016 plans** from `subsets_entered=65535` (2^16 subsets of breakpoint-relevant actions). The board at those
  derivations is Celes, Rune Knight (a live loop-closer) + Bloodthrone + 2-3 Carrion Feeder (Chord fetched them) +
  3 Kitchen Finks, with mixed tap states.
- So the Feeder twin fold does not cover this. The outlets are not twins (different cards, or different tap
  states), and the cost sits in the breakpoint subset enumeration over the free sacrifice / loop actions, which
  `ChargeDecisionUnits` does not price.
- **Next (owed, not started):** census of which 16 actions enter the subset set on this board, and whether any are
  dominated or identical, e.g. a sacrifice of a Finks that already has a -1/-1 counter vs one without, or a tapped
  vs untapped Feeder used as an outlet where tap state is irrelevant to a free activation. Also whether the derive
  should be charged in units, so a finite budget re-prices it (BUDGET MAY RE-PRICE rule). Repro: the
  `MTG_KEEP_REPLAY` command in `build/scratch/melira_replay/` (bt.err holds the full output).

**RESTARTED 2026-10-28 10:59 UTC** (same recipe `fast`, frozen tree 99977194b, journal retained: 600,866 cell-sides
re-admitted, refine resumed). Status 12:18 UTC: refine **36.3%** of 1,576,162 cell-sides frozen at 4,500 s, ~130
cell-sides/s (roll7 ~180/s), idle 0.0%, load 32/32. At that rate the refine finishes in roughly 2 h, so ~14:30 UTC,
then validation. The slow-rollout tail persists: a 176 s size-7 Reveillark/Redcap/Feeder hand in the current top-3.

Status 14:18 UTC: refine **70.0%** frozen at 11,700 s, idle 0.0%, load 32/32, but freezing has slowed from ~130 to
~28 cell-sides/s (rollouts still ~140/s, so the cells now left need more rollouts each to converge). At that rate the
remaining 472k take ~4.7 h, so ~19:00 UTC before validation. The tail is still the Feeder/Bloodthrone sac-loop board:
a **779 s** size-7 hand (`Llanowar Wastes, Ignoble Hierarch, Forest, Caves of Koilos, Carrion Feeder x2, Bloodthrone
Vampire`, draw r=2, seed 15755400944471724403), consistent with the breakpoint subset derive found in the replay above.

Status 16:18 UTC: refine **80.0%** frozen at 18,900 s, idle 0.0%, load 32/32. Freezing keeps slowing: ~20
cell-sides/s now (vs ~28 at 14:18 and ~130 at 12:18), and rollouts are steady at ~150/s. The remaining 314k would take
~4.4 h at the current rate, so ~20:40 UTC at the earliest. The top-3 slow list is unchanged since 14:18 (worst 779 s).

Status 18:18 UTC: refine **86.1%** frozen at 26,100 s, idle 0.0%, load 32/32, rollouts steady ~150/s. Freezing is down
to ~11 cell-sides/s (130 -> 28 -> 20 -> 11 over the day), so a linear ETA is no longer meaningful; the 218k left would be
~5.5 h at today's rate and the rate is still falling. New worst rollout: **1,994 s** (33 min), size 7 draw r=8,
`Orzhov Basilica, Kitchen Finks x2, Caves of Koilos x2, Carrion Feeder x2`, seed 10372713029942101962 -- another
Feeder board, and no Bloodthrone this time, so the sac outlet in the loop is the Feeder itself.

Status 20:18 UTC: refine **90.6%** frozen at 33,300 s, idle 0.0%, load 32/32, rollouts ~150/s. Freezing ~8 cell-sides/s
(still falling); 147k left. If `cap=30` (R) bounds each cell-side's rollouts, the worst case is 147k x 30 / 150/s
~ 8 h, so the refine should land by ~04:30 UTC 2026-10-29. Worst rollout still the 1,994 s Feeder hand; a new 405 s
Recruiter/Chord/Feeder hand entered the top-3.

Status 22:18 UTC: refine **93.8%** frozen at 40,500 s, idle 0.0%, load 32/32, rollouts ~155/s, freezing ~5.7
cell-sides/s (~27 rollouts per freeze, i.e. the remaining cells mostly run to the R=30 cap). 97k left: worst case
97k x 30 / 155/s ~ 5.2 h, so ~03:30 UTC 2026-10-29. Top-3 slow list unchanged.

**Melira Pod mulligan DONE 2026-10-28 23:27 UTC: VALIDATION PASSED** (refine finished between 22:18 and 23:20 UTC,
much sooner than the worst case). Pooled A/B new vs old **-0.0126 t** (25/32 seeds better, mean/se -4.59); the
visibility regression run moved GT net faster (searched faster 23 / slower 20). The table is live in the worker's
frozen tree, not yet landed. The value leaf started 23:32 UTC and was **PAUSED by the USER 2026-10-29 00:08 UTC**
(machine shutdown for a memory upgrade); `artifact_queue.py start` on the artifact-queue checkout resumes it.
The mulligan's whole wall here was ~2 days of refine across three sessions, dominated by Carrion Feeder sac-loop
hands (worst single rollout 1,994 s); the breakpoint subset-derive cost above is still owed as an engine fix.

## LifegainHeliodCombo -- first mulligan profile (started 2026-10-29 06:30 UTC)

`bash scripts/mullgen.sh run decks/LifegainHeliodCombo fast` in `.claude/worktrees/lhc-gen`, frozen at 1d78d3511
(src 07c4ce01d). Discovery (400 probes, threshold 0.01): one merge, Soul Warden + Soul's Attendant -> K=14,
~77.5k distinct hands. USER 2026-10-29: *"Yes, Soul Warden and Soul's Attendant should merge."* -- the discovered merge is APPROVED. No `buckets.json` written mid-run (a policy enters bucket_fp); write one after this run lands if a regeneration should pin it. Voice of the Blessed / Ajani's Pridemate (dist 0.0175, the nearest unmerged pair) stay APART -- USER agreed 2026-10-29: Voice's {W}{W} is 2 devotion for Heliod's 5 vs Pridemate's 1, the only goldfish difference and the measured deviation. The value leaf follows
when this validates. Melira Pod's paused value leaf stays paused until then (stages are serial).
- 2026-10-29 06:32 UTC: PGO build stage (first step of the run).
- 2026-10-29 07:07 UTC: mulligan DONE, **VALIDATION PASSED** (48,866 entries): keep -0.2337 t vs static (4/4,
  mean/se -26.95), confounded bottoming -0.0350 t (4/4). Landed af14097d9 + GT b8b87b27a (only lhc/lhc2hg rows moved,
  every key faster; references 0 drift). Overnight lhc rows were resized to 500 b20 first (aba9d4340).
- 2026-10-29 08:26 UTC: **value leaf started** -- `bash scripts/valueleaf.sh run decks/LifegainHeliodCombo`
  in lhc-gen at b8b87b27a, alone on the box; queue `logs/vlq_lifegainheliodcombo`. Melira's value leaf stays paused.
- 2026-10-29 08:41 UTC: **value leaf DONE in 15 min** (phase A 2,500 games -> 11,577 rows; every phase one pool, no
  slow games). The trained model LOST to the leafless shapes and stays staged (`logs/eval/...STAGED.json`, -0.00075 t
  at 0.46x vs no sidecar). E.5 installed `nlesc` (escalation, leaf none: -0.00287 t at 0.555x); E.7's grid then
  replaced it with `nlfit_d6b20` (single ladder, leaf none, relaxed alpha, target_depth 6, budget 20: +0.00025 t =
  one game in 8,000, at 0.773x). Net vs before: ~-0.0026 t at ~0.43x search units. Trust d5 REJECTED (never engaged:
  byte-identical on 8/8 seeds); E.6 not applicable (no ladder escalations). Two recorded TRADES not taken (live
  nlesc at d5b30 / d5b40: -0.00013 t at 1.08x / 1.15x -- one game). Landing = sidecar + lhc smoke/regression GT.
- 2026-10-29 08:52 UTC: **LHC landed**: sidecar + lhc smoke/regression GT pushed c67260501. LifegainHeliodCombo
  generation is DONE (keep table + leafless d6/b20 sidecar); the lhc overnight GT waits for the next full overnight run.
- 2026-10-29 08:55 UTC: **Melira Pod value leaf RESUMED** (artifact-queue worker artifact-queue-d7d6a5, pid 493949,
  in-flight job at 99977194b; its table already landed 9af42771d). The worker continues the fleet queue afterwards.
- 2026-10-29 10:53 UTC (Melira value leaf): phase A was already banked (11,489 rows); C0 nothing to calibrate (profile
  pins leaf depth 0). Phase C matrix (started 08:57) ran ~20,500 games at 32/32 workers; now in its TAIL: one game,
  s10010 gi=308, running 1.6-1.7 h in 7 cells (H4, H5, V4-V8) -> 7/32 cores busy. The matrix's wall-clock backstop
  (predictive cut 120 min ~10:57, hard cap 210 min ~12:27) is the designed bound; left to it. Same Carrion Feeder
  sac-loop tail family as the mulligan's refine (worst rollout 1,994 s).
- 2026-10-29 11:11 UTC: Melira value leaf -- phase C finished 11:09 (no backstop cut; ~2 h 12 min). C.5 risk gate CLEAN (<=0.19% abandoned per cell; no verdict moved). Phase D: crossover 1->2 ... 5->6, trust d5 NOT trusted (V4 gap +0.0013, 95% upper 0.0027 > tol). Phase E (56 A/B jobs) started 11:10.
- 2026-10-29 11:54 UTC: Melira value leaf -- phase E done 11:26: live leaf kept (staged +0.00025 @1.00x; nlesc +0.0054 @1.19x; nlfit +0.021 @0.80x; emul -0.0011 @1.21x = TRADE, user's call). E.7 grid (live d5/b60) picked d4b60 (+0.0011 t, t +2.05, 0.97x units); trades d5b90 -0.0019 @1.13x, d5b120 -0.0030 @1.21x; d6bX == d5bX at every budget (depth 6 never reached). E.7b nothing to recheck. E.6 running.
- 2026-10-29 11:58 UTC: Melira value leaf DONE 11:54 (worker log: valueleaf KEPT INCUMBENT). Result branch artifact-refresh/melira_pod-20261029-1154 NOT auto-landed (cherry-pick conflict): its keep table is byte-identical to the landed one (no-op); value.json differs ONLY in target_depth 5->4 (E.7 d4b60) -- HELD for USER sign-off, as is its ledger entry. Live emul_r [6.78,57.62,124.87,312.92] vs recalibrated [6.58,4.51,2.24,1.29] = the phase-E emul trade (-0.0011 @1.21x). Rescue branch artifact-refresh/rescue-artifact-queue-d7d6a5-20261029T115512 only records a stale deletion of the tracked Dragonstorm journal (file present, plus backups, in the worker tree) -- nothing lost. Worker continuing to minotaur.
- 2026-10-29 12:10 UTC: USER: play settings never below depth 5 -> play_setting_stage.py clamps the grid at d5 (853ac54f4; copied into the worker's frozen tree for Bruna). Melira landed = ledger entry only (kept-incumbent; d4b60 NOT landed; table no-op). Budget 60 confirmed by USER (the 2026-10-21 emulated-ladder adoption). OWED: AccomplishedAlchemist and Giants ship d4/20 from E.7 (2026-10-22/25) -- move to d5 with their smoke+regression GT when the box is not generating (one heavy process at a time). Worker claimed Bruna (valueleaf) 12:01.
- 2026-10-29 12:45 UTC: USER adopted Melira d5/b120 (trade, Melira 0.16x Hinata): sidecar budget_ms 60->120, melira/melira2hg d5 rows 60->120 in all tiers; smoke+regression (deck-filtered) 0 slower / 1 faster each, refs 689 with 0 drift; accepted. Overnight melira rows -> next periodic run. USER: LHC b30/b40 and Melira emul_r recalibration stay OFF.
- 2026-10-29 12:55 UTC (2-hourly check): worker alive; Bruna value leaf in PHASE A tail (started 12:18; heartbeat 2/32 busy, slowest game 0.44 h, per-game hard cap 4 h) -- the one designed barrier before training, left running. Using the idle cores: AccomplishedAlchemist + Giants d4 -> d5 (USER floor) deck-filtered smoke+regression at 8 threads with a memory watchdog.
- 2026-10-29 13:05 UTC: AccomplishedAlchemist + Giants back to d5/b20 (USER depth-5 floor). Deck-filtered tiers: smoke 0 slower / 1 faster; regression 1 slower (alchemist s2002 gi127 5->6 = churn, 5 at 4x/16x) / 1 faster; refs 689 0 drift. Accepted smoke+regression; overnight rows -> next periodic run.
- 2026-10-29 14:55 UTC (2-hourly check): worker alive, box full (load 32). Bruna value leaf: phase A done 13:48 (tail cleared, 0 games >= 2 h), C 13:49-14:04, C.5 CLEAN, D trust UNSET; E.5 ADOPTED nlesc (escalation, leafless) -0.0034 t (t -2.35) at 0.79x units vs live (staged 1.00x tie; nlfit -0.0025 @0.77x; emul +0.0003 @0.72x). E.7 grid (200 jobs, d>=5 clamp active) running since 14:13.
- 2026-10-29 15:25 UTC: Bruna DONE 14:56 and LANDED by the worker (dc35363d4 + e076b5cb7): nlesc + d6b20 (E.7: -0.0005 @0.99x) + E.6 skip allowance (units -2.1%, 1 game 6->5). Its tiers: smoke 0 slower; regression 2 slower / 6 faster, both slower games churn (s2002 gi8 7 -> 6 at 16x; s3003 gi18 5 -> 4 at 4x/16x); refs 689 0 drift. Unadopted TRADES (USER): d5b30 -0.0051 @1.23x, d5b40 -0.0073 @1.42x, nlfit_d5b30 -0.0034 @1.14x. Worker now on Galadriel mulligan (complete, R=40) since 15:18.
- 2026-10-29 16:55 UTC (2-hourly check): worker alive. Galadriel mulligan REJECTED 15:37 (fresh complete table new-vs-old +0.00825 t, 1.09x cost; incumbent kept; verdict landed 97fc2c237). Fluctuator mulligan REJECTED (+0.0110 t, mean/se +6.3; incumbent kept). Fluctuator value leaf since 16:43: phase C matrix ~20,750 games in.
- 2026-10-29 17:00 UTC: Fluctuator DONE 16:57, verdict landed 5b88c1a04: mulligan + value leaf KEPT INCUMBENT (staged +0.0001 @1.13x; nlfit -0.0005 @1.09x TRADE; emul +0.0089 worse); E.7 kept d5/20 (TRADES: d6b30 -0.0016 @1.18x units, d6b40 -0.0024 @1.29x, d5b40 -0.0020 @1.27x); E.6 kept existing allowance. Worker continues the queue.
- 2026-10-29 17:40 UTC: treasure_hunt DONE 17:17, LANDED by worker 01b0072eb: nlfit (leafless single pass) +0.0011 t n.s. @0.86x + E.7 d6b20 -0.0004 @1.00x. Tiers: smoke 1 slower (s1001 gi71 8->loss), regression 4 slower / 3 faster; all 5 slower games CHURN (recover at 16x, 4 of 5 at 4x; gi71 back to 8 at 4x); refs 689 0 drift. TRADES (USER): d6b30 -0.0024 @1.13x, d6b40 -0.0040 @1.21x.
- 2026-10-29 18:55 UTC (2-hourly check): worker alive, box full (load 32). Goblins mulligan refresh (fast, R=30 = incumbent's recipe) running since 17:33.
- 2026-10-29 20:55 UTC (2-hourly check): worker alive, box full (load 32). Goblins mulligan refresh (fast, K=21 R=30) 3 h 20 min in: 1.90M rollouts fed, journal 54.4 MB and growing, rolling backups current.
- 2026-10-29 21:20 UTC: LifegainHeliodCombo.buckets.json written (USER yes): merge Soul Warden + Soul's Attendant; keep_apart Voice of the Blessed / Ajani's Pridemate. Matches the shipped table's buckets (K=14); generation-only (bucket_fp), play unaffected.
- 2026-10-29 22:00 UTC: USER adopted treasure_hunt + Fluctuator d6b40 (trades; both stay <= 0.05x Hinata). Sidecars = the E.7 d6b40 variants; 21 d5 rows 20->40 in all tiers. Deck-filtered smoke+regression: 0 slower / 3 faster, refs 689 0 drift; accepted. Bruna d5b30 NOT adopted (USER: would move Bruna 0.89x -> 1.10x Hinata, #5 -> #2).
- 2026-10-29 22:55 UTC (2-hourly check): worker alive, box full (load 32). Goblins mulligan refresh 5 h 20 min in: 2.13M rollouts fed (+0.23M since 20:53; in_flight 149 -> 24, i.e. into the tail), journal 63 MB and growing.
- 2026-10-30 00:55 UTC (2-hourly check): worker alive, box full (load 33). Goblins mulligan refresh 7 h 20 min in: 2.38M rollouts fed, journal 73 MB, rolling backups current (monitor: phase=floor, roll7 183/s). Not a tail (in_flight back to 286). The 2026-10-25 Goblins fast gen took ~11.5 h to VALIDATION, so expect ~05:00-06:00 UTC.
- 2026-10-30 02:55 UTC (2-hourly check): worker alive, box full (load 32). Goblins mulligan refresh 9 h 20 min in: floor phase done, now REFINE; 3.85M rollouts fed (+1.47M in 2 h), journal 142 MB.
- 2026-10-30 04:25 UTC: Goblins mulligan refresh DONE 04:21 (10 h 48 min): fresh fast table TIES the incumbent (+0.00006 t, se 0.003, 96 seeds) at 0.979x cost -> KEPT INCUMBENT, flagged as a TRADE for the USER; verdict landed 80c4bb8fc.
- 2026-10-30 04:40 UTC: Creature Giving mulligan refresh FAILED at the K guard (expected_buckets 20 vs the shipped table's K=21; the 20 was recorded 2026-09-03 by a discovery whose table never shipped). Fixed: expected_buckets -> 21 (generation-only key; play unchanged); the changed sidecar blob makes the queue retry it. Worker re-running Fluctuator's mulligan (complete) -- the queue counts its new d6/b40 play setting as drift.
- 2026-10-30 04:55 UTC (2-hourly check): worker alive, box full (load 32). Fluctuator mulligan refresh (complete, R=40) 27 min in, floor phase, idle 0%; its last refresh took ~65 min. Creature Giving retry queued by the expected_buckets fix.
- 2026-10-30 05:30 UTC: Fluctuator mulligan refresh (complete) REJECTED again: new-vs-old +0.011 t (se 0.010), incumbent kept; verdict landed 8c6810221.
- 2026-10-30 05:45 UTC: CORRECTION -- Creature Giving expected_buckets back to 20. The USER ruled K=20 (2026-10-30, artifact-queue-tool 0caf930ba: rediscovery merges Overgrown Tomb with Forest / Tree of Tales; mulligan_env.creature_giving = MTG_KEEP_REDISCOVER=1). The 04:24 failure was this worker running the tool 2 commits behind origin/artifact-queue-tool (no mulligan_env, no settings_answered fix -- the same staleness re-ran Fluctuator's mulligan 05:28).
- 2026-10-30 06:35 UTC: worker exited after the redundant Fluctuator run (rejected again, verdict 60935d372); RESTARTED on current tool code 0caf930ba (pid 952319). Next: Creature Giving with MTG_KEEP_REDISCOVER=1 (USER K=20).
- 2026-10-30 06:36 UTC: restarted worker claimed FiveColour value leaf (06:32). Creature Giving's 04:24 failed claim (made by the stale tool) RELEASED (queue 0522313d2), so the worker re-buckets it at K=20 when it comes up.
- 2026-10-30 07:40 UTC: FiveColour value leaf DONE 07:35, verdict landed 226ef40b2: KEPT INCUMBENT (staged +0.0043, nlesc +0.0106, nlfit +0.0206, emul +0.0141 -- all notably worse); trust d7 accepted only on the STAGED model; E.7 kept d7/20; E.6 n/a. TRADES (USER): d7b40 -0.0050 t (t -10.8, 8/0) @1.15x -> ~726 ms/game = 0.33x Hinata, still #9; d7b30 -0.0029 @1.09x; d8b40 -0.0051 @1.15x.
- 2026-10-30 08:42 UTC (2-hourly check): worker alive, box full (load 32), tool current. Creature Giving mulligan refresh (fast, MTG_KEEP_REDISCOVER=1 per USER K=20) since 07:36: 1.64M rollouts fed, floor phase.
- 2026-10-30 09:30 UTC: FiveColour play setting d7/b20 -> d7/b40 (USER trade on the E.7 result, -0.0050 t at 1.15x units; still #9 at ~0.33x Hinata per game). Deck-filtered smoke + regression: 0 slower, 9 faster, 20 same-turn play changes; GT accepted for the fivecolour/fivecolour2hg keys only.
- 2026-10-30 10:42 UTC (2-hourly check): worker alive, box full (load 32), tool current (bbbce1b24; worker pid 952319 still runs the pre-retry-rule code, restart at the CG job boundary). Creature Giving mulligan refresh (fast, K=20 rediscovery) at 3 h: 2.40M rollouts fed, floor phase, sub-rollouts 100%, rollsub ~1.1-1.3k/s; slowest rollout 102 s (Defense of the Heart hands), no stall. Next: TreasureHunt mulligan at complete, then Burn mulligan.
- 2026-10-30 12:41 UTC (2-hourly check): worker alive, box full (load 32, idle 0%). Creature Giving mulligan refresh (fast, K=20) at 5 h: refine phase, 4.01M rollouts fed, 74.1% of size-7 cells frozen, sub-tables done; no stall.
- 2026-10-30 14:42 UTC (2-hourly check): worker alive. Creature Giving mulligan refresh FINISHED 14:32 (fast, K=20 rediscovery, ~6.9 h): new-vs-old -0.0122 t -> ADOPT the new table, VALIDATION PASSED; suite (visibility) searched faster 53 / slower 42, d0 131/127. Same job continued to its value-leaf stage at 14:33 (frozen 226ef40b2); phase A 9/10 jobs done, one slow game in the tail (load 4 for a few minutes, expected). Lands at job end.
- 2026-10-30 15:41 UTC: Creature Giving refresh DONE 15:24 (~7.8 h total): keep table ADOPTED (-0.0122 t, 0.968x cost), value leaf kept incumbent. The worker's landing build hit a transient 9p 'Cannot allocate memory'; landed by hand 58dcb4505 (smoke+regression accepted, gt_logs consistent 883; searched faster 59 / slower 49 = keep-table churn). Worker RESTARTED on tool bbbce1b24 (pid 1174438). Next: TreasureHunt mulligan at complete, then Burn mulligan.
- 2026-10-30 16:40 UTC: Burn mulligan (R=60 incumbent, regenerated at complete) KEPT INCUMBENT (+0.0029 t, 1.009x; verdict 2c1a959d5). Anti-Lifegain: 10-25 rejected keep-table verdict landed verdict-only dd7127d5f; value leaf regenerated and ADOPTED (0.997x, +0.0004 t n.s.; play setting kept d5/b20, d5b30..d6b40 better at 1.08-1.27x are TRADES for the USER) a748affe7, suite 0 slower. Colossus Hammer 10-25 rejected verdict landed verdict-only cfa44a4ef (its branch carried the pre-6e42ca948 stray raw; d1/b1 = the incumbent's own gen setting). Queue drained for this box at 16:37 (Hinata2 + TreasureHunt running elsewhere, Dragonstorm/Colossus under min_drift since their verdicts); worker idles hourly.
- 2026-10-30 20:42 UTC: TreasureHunt keep table (regenerated at complete on 647f24, -0.0204 t @1.033x, a TRADE) ADOPTED by the USER -> landed with --force 7294cc39e (smoke+regression accepted, gt_logs consistent 883; regression searched faster 78 / slower 49 = keep-table churn). Snow's 10-25 table was landed outside the queue (another agent fixing its metadata). Queue drained here; worker idles hourly.
- 2026-11-03 13:58 UTC: Cyclone mulligan (first version, fast R=30, d1/b1, K=21) RESUMED through the artifact queue: tool artifact-queue-tool 093522428 releases the `exclude`, worker artifact-queue-d7d6a5 (pid 678112) on phase-1-2 tip 0b7d581f5 (src 8c5df5675f, PGO). The banked 2026-11-02 journal (1,647,274 cell-sides, ~52.6% of size-7 cell-sides frozen) was copied in from cyclone-landing905 (originals + .prestart-20261103T1300 copy stay there): "RESUME(journal): reloaded ... -> continuing", play digest a7b3171c556b4179 unchanged, discovery cache hit (22 -> USER-merged 21). Box full (3073% CPU). Next in the queue: Cyclone value leaf (marked), then hinata2 / dragonstorm drift rows.
- 2026-11-03 14:47 UTC (2-hourly check): worker artifact-queue-d7d6a5 alive (pid 678112), box full (load 32, idle 0%). Cyclone mulligan (fast R=30, resumed) 50 min in: refine phase, 173k size-7 rollouts this run (69-86/s), frozen 648,887/1,193,406 size-7 cell-sides (54.3%, from 52.6% at resume), journal writing every ~minute; no stall, no MISMATCH.
- 2026-11-03 16:47 UTC (2-hourly check): worker alive (pid 678112), box full (load 32, idle 0%). Cyclone mulligan 2 h 50 min in: refine phase, 605k size-7 rollouts this run, rate falling 86/s -> 48/s (slower hands now), frozen 656,354/1,193,406 (54.9%; +0.6 pt in 2 h), journal advancing; no stall, no MISMATCH.
- 2026-11-03 18:47 UTC (2-hourly check): worker alive (pid 678112), box full (load 32, idle 0%). Cyclone mulligan 4 h 50 min in: refine phase, 1.04M size-7 rollouts this run (61-70/s), frozen 744,326/1,193,406 (62.3%; +7.4 pt in 2 h -- freezing picked up), journal advancing; no stall, no MISMATCH.
- 2026-11-03 20:47 UTC (2-hourly check): worker alive (pid 678112), box full (load 32, idle 0%). Cyclone mulligan 6 h 50 min in: refine phase, 1.46M size-7 rollouts this run (50-55/s), frozen 799,194/1,193,406 (66.9%; +4.6 pt in 2 h), journal advancing; no stall, no MISMATCH.
- 2026-11-03 22:47 UTC (2-hourly check): worker alive (pid 678112), box full (load 32, idle 0%). Cyclone mulligan 8 h 50 min in: refine phase, 1.88M size-7 rollouts this run (~61/s), frozen 848,082/1,193,406 (71.0%; +4.1 pt in 2 h), journal advancing; no stall, no MISMATCH.
- 2026-11-03 23:54 UTC: Cyclone mulligan PAUSED by the USER (`artifact_queue.py pause`; claim marked paused, inflight.json kept -- `start` from the artifact-queue checkout resumes it in the same frozen worktree at 0b7d581f5). At pause: 10 h of this run, frozen 872,361/1,193,406 (73.0%), journal 223 MB (copy aside: *.journal.prepause-20261103T2355 in the worker tree). Box handed back to the budget-rebalance work.
- 2026-11-04 14:49 UTC (2-hourly check): Cyclone mulligan RESUMED 12:32 by worker artifact-queue-d7d6a5 (pid 986642) at 0b7d581f5, fast R30; journal reloaded 1,647,274 cell-sides, same flip_eps/se_prior/r_batch as the paused run. 2 h 15 min in: refine, ~60 rollouts/s, idle 0%, frozen 878,574/1,193,406 (73.6%). ~80 min post-resume warm-up froze nothing, then advancing in bursts; no stall.
- 2026-11-04 16:49 UTC (2-hourly check): worker alive (pid 986642), load 32, idle 0%. Cyclone mulligan 4 h 17 min since resume: refine, ~65 rollouts/s, frozen 895,145/1,193,406 (75.0%; +16.6K cells in 2 h, accelerating); journal current; no stall.
- 2026-11-04 18:49 UTC (2-hourly check): worker alive (pid 986642), load 32, idle 0%. Cyclone mulligan 6 h 17 min since resume: refine, ~50-85 rollouts/s, frozen 932,921/1,193,406 (78.1%; +37.8K cells in 2 h); journal current; no stall.
- 2026-11-04 20:49 UTC (2-hourly check): worker alive (pid 986642), load 32, idle 0%. Cyclone mulligan 8 h 17 min since resume: refine, ~45-70 rollouts/s, frozen 965,827/1,193,406 (80.9%; +32.9K cells in 2 h, ~7 h left at this rate); journal current; no stall.
- 2026-11-04 22:49 UTC (2-hourly check): worker alive (pid 986642), load 32, idle 0%. Cyclone mulligan 10 h 17 min since resume: refine, ~60 rollouts/s, frozen 995,948/1,193,406 (83.4%; +30.1K cells in 2 h); journal current; no stall.
- 2026-11-05 00:49 UTC (2-hourly check): worker alive (pid 986642), load 32, idle 0%. Cyclone mulligan 12 h 17 min since resume: refine, ~55-70 rollouts/s, frozen 1,020,239/1,193,406 (85.4%; +24.3K cells in 2 h, slowing as the tail cells need more rollouts); journal current; no stall.
- 2026-11-05 02:49 UTC (2-hourly check): worker alive (pid 986642), generation alone on the box (load ~33 = gen + editor processes), idle 0%. Cyclone mulligan 14 h 17 min since resume: refine, ~50-58 rollouts/s, frozen 1,042,732/1,193,406 (87.3%; +22.5K cells in 2 h); journal current; no stall.
- 2026-11-05 04:49 UTC (2-hourly check): worker alive (pid 986642), load 32, idle 0%. Cyclone mulligan 16 h 17 min since resume: refine, ~58-70 rollouts/s, frozen 1,061,680/1,193,406 (88.9%; +18.9K cells in 2 h); journal current; no stall.
- 2026-11-05 06:49 UTC (2-hourly check): worker alive (pid 986642), load 32, idle 0%. Cyclone mulligan 18 h 17 min since resume: refine, ~52 rollouts/s, frozen 1,078,452/1,193,406 (90.3%; +16.8K cells in 2 h); journal current; no stall.
- 2026-11-05 08:49 UTC (2-hourly check): worker alive (pid 986642), load 32, idle 0%. Cyclone mulligan 20 h 17 min since resume: refine, ~58 rollouts/s, frozen 1,121,318/1,193,406 (93.9%; +42.9K cells in 2 h, faster than the last window); journal current; no stall.
- 2026-11-05 10:49 UTC (2-hourly check): Cyclone keep-table GENERATION DONE 09:54 UTC (size-7 continuous, 4,469,614 rollouts, 76,816 s since resume; frozen 1,192,773/1,193,406). Validation ACCEPTED: keep exh vs static -0.1945t (t -11.9, 4/4 seeds), confounded bottoming -0.0910t (t -17.2, 4/4). Now in mullgen's visibility regression + reference-protocol check (single-threaded step, load ~2); worker alive (pid 986642), adoption -> value leaf next.
- 2026-11-05 12:49 UTC (2-hourly check): Cyclone keep table adopted by the worker; VALUE LEAF running since 10:51 UTC (frozen 0b7d581f5). Phase A (row generation, 10 jobs, one pooled batch) was 32/32 busy until ~11:55, now in its tail: 2/32 workers busy, slowest game 1.42 h (829 games over 30 s; worst finished 72 min, 137M units). Worker alive (pid 986642); no stall -- designed one-tail barrier, per-game cap 4 h.
- 2026-11-05 14:49 UTC (2-hourly check): Cyclone VALUE LEAF phases A (rows; tail ended ~13:00), B (train) and C0 (leaf calibration, 5.1 min) done; PHASE C matrix running since 13:21 UTC (one pool, H1-5 x V1-8, 400/cell target; 10,719 games / 430 chunks so far, one 25-game chunk abandoned 24/25), load 32, worker alive (pid 986642). Matrix wall backstop: predictive cut 120 min, hard cap 210 min (~16:51 UTC).
- 2026-11-05 16:49 UTC (2-hourly check): Cyclone value leaf phases C/D/E done. E.5 adopted (worker tree, uncommitted) shape nlfit = final-depth single pass, leafless: -0.1425t (t -19.0, 8/8 seeds) at 0.99x units / 1.24x core-s vs live. TRADES left for the USER: staged leaf -0.1754t at 1.04x units / 1.48x core-s; nlesc -0.1274t at 1.05x units. Now PHASE E.7 play-setting grid (152 jobs, 152,000 games), load 32, worker alive (pid 986642).
- 2026-11-05 18:49 UTC (2-hourly check): Cyclone value leaf PHASE E.7 play-setting grid running since 16:37 UTC, 136/152 jobs (1,000 games each) reported, heartbeat 32/32 busy, worker alive (pid 986642). Then landing.
- 2026-11-05 19:55 UTC: Cyclone job DONE 19:03 UTC and LANDED (e4ad12898 artifacts + e7882bfb7 smoke/regression GT accept, overnight GT left to the periodic run). Mulligan: keep table adopted (keep -0.1945t, bottoming -0.0910t). Value leaf: no leaf; shape nlfit (final-depth single pass, leafless) -0.1425t at 0.99x units / 1.24x core-s; play setting d6b20 (tie with d5b20: +0.00025t, t +0.68, same cost). Worker's own landing build failed on a 9p ENOMEM read during a full-parallel compile; relanded by hand with MTG_BUILD_JOBS=12. Worker moved on to nivmizzetcombo mulligan (fast R30) at 19:13 UTC.
- 2026-11-05 20:49 UTC (2-hourly check): worker alive (pid 986642), load 32, idle 0%. NivMizzetCombo mulligan (fast R30) 80 min in: phase=floor, ~50 rollouts/s, journal 126,451 records, frozen 0/277,074 cells (floor phase freezes nothing yet); no stall.
- 2026-11-05 21:58 UTC: NivMizzetCombo mulligan PAUSED by the USER (to pivot back to budget rebalancing), 2 h 45 min in, phase=floor, journal ~12.2 MB (copy aside: NivMizzetCombo.keepmodel.exhaustive.raw.json.journal.prepause-20261105T2158 in the worker tree). Claim marked paused; resumes when worker artifact-queue-d7d6a5 next starts (python3 scripts/artifact_queue.py run in .claude/worktrees/artifact-queue).
- 2026-11-07 21:40 UTC: NivMizzetCombo mulligan RESUMED through the artifact queue after the user authorized it as the fallback to Gods optimization. Worker `artifact-queue-d7d6a5` restarted in the same frozen worktree (`8ea3bb015`), PID 533179. The fast R30 preflight found the 26 MB banked journal's R=30, K=16, d1/b1 and play digest `4394d093e1523684` matched the recipe, and backed it up before resuming. PGO+LTO `mtg-analyze` started at 21:41 UTC. Gods remains outside the suite after its formal 7.18× cost-gate failure and 5.87× effective ratio with the adopted Keranos target heuristic; no Gods artifacts were started.
- 2026-11-07 23:12 UTC: NivMizzetCombo mulligan PAUSED again by the USER (worker pid 533179 stopped mid-job, ~1 h 31 min after the 21:40 resume) so the session could return to the Gods draw/dredge branching audit (`analysis-gods.md`, "Follow-up branching audit (2026-11-07)"). The worker was restarted twice on 2026-11-10 (18:52-20:29 and 20:33-21:40 UTC, same frozen `8ea3bb015`, both paused by the USER) and has been PAUSED since 2026-11-10 21:40 UTC (STOP marker in `logs/artifact_queue/artifact-queue-d7d6a5/`); the 11-10 Gods merge handoff says the queue should remain paused. Gods has since joined the suite (`test/regression_cases.sh`). Source: the worker's own `worker.log`. (Entry added 2026-11-11 when the 11-07 line was ported.)
- 2026-11-11 14:37 UTC (2-hourly check): Hydras mulligan (FIRST version, fast R30, d1/b1, K=14 = the USER's prediction; 67,431 distinct hands, 41,626 size-7) running in `.claude/worktrees/hydras` at 438bf8b4c (src 4fb4b4fa76, PGO+LTO), started 13:08 UTC (PGO build + settings screen + discovery 12:39-13:08). Discovery was the slow part: 487 s, single probes to 285 s (probe 283, every candidate 174-285 s; Garruk on three probes 182-283 s). Floor pass 4,647 s at 54 rollouts/s over 134,862 cells; projection fast ~13.6 h (complete R40 ~27.3 h). Keep rollouts up to ~40 s (Garruk / Gauntlet / Greaves / Steelbane / Vernal Bloom hands); slow.log 130 lines. Load 32, idle 0%; refine phase; journal advancing. Mechanism of the slow probes: hypothesis only (Garruk/Nissa token and Forest-animation boards), not profiled.
- 2026-11-11 18:37 UTC (2-hourly check): Hydras mulligan DONE 15:44 UTC after ~2.6 h (not the projected 13.6 h: adaptive keep froze most cells early); keep -0.183t, bottoming -0.063t; adopted locally 387b4b646. Hydras VALUE LEAF started 16:18 UTC (frozen 387b4b646, play fingerprint 47e17d5a3a99). PHASE A (rows, 10 jobs x 250 games, one pool) was 32/32 busy until the tail; at 18:37 it is in its one-tail barrier: 1/32 busy, slowest game hydras_rows_00500_000 gi=147 at 2.15 h (per-game cap 4 h). 104 SLOW-GAMEs; 30 over 10 min; 19 over 30 min, the worst 6,744 s (seed 901915 gi 165). Units of the slow games cluster at ~9.0e8 (900,082,044 .. 905,417,812 on 9 of the 19), with outliers 3.6e8 .. 3.0e9 -- the 9.0e8 cluster looks like a ceiling being hit, HYPOTHESIS ONLY, not profiled. Repros (`mtg decks/Hydras/Hydras.cod --profile decks/Hydras/Hydras.profile.json` at the rows job's settings): --seed 901915 --game-index 165; --seed 901943 --game-index 193; --seed 902009 --game-index 9; --seed 900514 --game-index 14; --seed 902219 --game-index 219 (3.0e9 units). Box ~idle (load ~1) behind the tail; not touched (generation runs alone).
- 2026-11-11 22:40 UTC (2-hourly check): Hydras value leaf phase C matrix (started 18:40) is 77% done (16,071/20,800 games) and STUCK behind two H4 (d4, unbudgeted) games, `hydras_staged_H4_s9009_off0` gi=15 and `hydras_staged_H4_s11011_off275` gi=287, each ~3.9 h of CPU, PAST the 3.5 h hard wall cap (`max_game_wall_sec` 12600). Box ~2/32 busy; the remaining ~1 core-h of cells is queued behind them (seed 9009 and 11011 chunks). perf on both threads: 100% inside `EnumeratePlans` -> `EnumeratePlanPositions` / `FungibleEquipCopyAdvance` (under SolveSecondMainInSearch inside an FSLineWin rollout). That odometer charges no budget units by design, and the wall backstop is only polled from unit charges (`gamework::CheckDeadline`, every 64 units), so neither the unit ceiling (40M) nor the wall cap can reach a game inside one enumeration. Not killed (user-requested run). Single-core repro of gi=287 launched to see whether it terminates (`build/scratch/hydras-night/runaway/`).
- 2026-11-11 23:20 UTC: still stuck (gi 15 at 4.5 h, gi 287 at 4.4 h). The single-core repro of gi 287 reaches the same enumeration within 30 min, so it is deterministic, not load. A third game with the same signature was cut earlier by the predictive stage: H4_s9009 gi 391, 7,298 s for only 33,119 units. Write-up and remedies: `docs/design/uncharged-enumeration-backstop-hole.md`. The proposed unblock (stop the batch, add the two games to `matrix.txt.skipped.json`, resume) is the USER's call; the run is left as is. A diagnosis agent (P8) is working on the mechanism in its own worktree at <= 2 cores.
- 2026-11-12 00:34 UTC: still stuck (gi 15 at 5.8 h, gi 287 at 5.7 h; box ~2/32). P8's diagnosis (`logs/hydras-research/P8-runaway-enum.md`, branch `hydras-runaway` 34ed82b48, local): both games sit on a turn-5 main-2 rollout node with a 27-32 card hand and 3 mana; at budget 0 the group-wave tranches re-walk it wider each time (13 -> 23+ groups, 2e10 -> 6e14 positions), every walk taking the flat fallback because each X Hydra is a 25-option group; Gargos's reduction lets the pay gate pass. Hundreds of tranches, so hours to days more. Unblock (skip list + resume) still awaits the USER.
- 2026-11-12 02:37 UTC (2-hourly check): unchanged; gi 15 at 7.8 h, gi 287 at 7.7 h, box ~3/32. Skip-list + resume still awaits the USER.
- 2026-11-12 04:37 UTC (2-hourly check): unchanged; gi 15 at 9.8 h, gi 287 at 9.7 h, box ~3/32. Skip-list + resume still awaits the USER.
- 2026-11-12 05:10 UTC: USER authorized the unblock. Matrix stopped, gi 15 / gi 287 skip-listed, value leaf resumed (4,731 games owed, 0 overlap with finished games). The finished games of the two killed chunks (at most 48) are replayed (batch reports per job, not per game) -- owed fix recorded in uncharged-enumeration-backstop-hole.md.
- 2026-11-12 05:31 UTC (Hydras value leaf, resumed): phase C finished 05:21 (11 min after the resume; 4,731 games), risk gate CLEAN (H4/H5 one abandoned each = the two skipped runaways), phase D staged crossover 1->1 2->1 3->1 4->2 5->3 6->4 7->6 8->6, phase E0 emul R calibrated, phase E (48 jobs / 48,000 games, one pool) running since 05:22; load 32.
- 2026-11-12 06:33 UTC: Hydras value leaf DONE (not adopted; DISABLED shipped), rebased + GT re-accepted, pushed cc24d1362 (CI watch running). Launched P7 (cache determinism, .claude/worktrees/hydras-enum) and P9 (runaway enumeration fixes, .claude/worktrees/hydras-runaway) in parallel; artifact queue waits on P7; per-game batch persistence agent queued after P7.
- 2026-11-12 06:37 UTC (status check): steps 1-3 done (leaf done + pushed cc24d1362, P7 launched); P7 and P9 just started (rebasing/reading, box idle meanwhile); CI watch pending; artifact queue waits on P7.
- 2026-11-12 08:37 UTC (status check): P9 PUSHED e839facf6 + fe0152699 (runaway enumeration fixes; SELF_EXCL ON), its CI pending; cc24d1362 CI success. P7 wrote P7-handoff.md 08:31 (root cause: muted recompute consumed caller's scripted pins; fixed), its smoke tier running (box load 32); artifact queue still waits on P7's push.
- 2026-11-12 08:57 UTC: P9 DONE (pushed, CI green 43180898982). P7 stopped at handoff (thread-count bar met; pooled-vs-solo ET drift NOT fixed, reproduces on base -> cross-thread shared state outside the plan caches). Launched P7b (finish + push P7's fix) and P10 (mtg --batch per-game persistence). Next: P11 hunts the pooled drift; artifact queue waits on it (USER: finish that work first).
- 2026-11-12 09:29 UTC: P10 handed off (persistence built, kill test PASS: 106/106 finished games kept, byte-identical resume); launched P10b (verify + push) and P11 (pooled-vs-solo drift hunt). P7b in regression. Artifact queue waits on P7b push + P11.
- 2026-11-12 10:37 UTC (status check): box oversubscribed (load 99: P10b overhead arms + P11 drift repro + P7b gi21 repro/builds); memory OK (11G avail). P7b A/B clean (48/48 digests+units identical, odo 0.65x, pay 0.78x), checking a Hinata regression change (gi21) solo before pushing. P10b in its smoke on/off + regression chain. P11 hunting. Artifact queue still held (waits on P7b push + P11).
- 2026-11-12 10:40 UTC: CORRECTED oversubscription (load ~110: P11 ran a 12-way xargs solo loop AND a 32-thread pool beside P10b's 32-thread smoke). USER asked to correct it. Rule sent to P7b/P10b/P11: every multi-core run goes through `flock /workspaces/MagicDeckTester/build/scratch/box.lock <cmd>` (one multi-core workload box-wide; builds and --threads 1 single games exempt). P10b's wall-clock overhead since ~10:00 is contaminated (use CPU time). Every future brief, and the artifact queue launch, uses the same lock.
- 2026-11-12 11:40 UTC: P10b regression running (batch-persist); P11 asked to hand off at ~340K; P7b on Hinata gi 21 repro. Launched P12 (worktree hydras-shapes): why nlfit/nlesc do not beat the heuristic ladder on Hydras (USER: "the heuristic ladder generally points to a problem"); findings -> docs/design/hydras-shapes-vs-heuristic-ladder.md.
- 2026-11-12 ~12:10 UTC: USER: nlfit should search like the ladder minus the unnecessary leaves (P12 redirected: FIT's start gate is ~8x stricter than the ladder's; phase E nlfit set no fit_alpha). USER: optimize Hydras' cost overnight ("probably fixable") -> P13 launched (worktree hydras-perf, branched from hydras-enum-collapse); ledger in analysis-hydras.md 'Cost work (P13)'.
- 2026-11-12 12:37 UTC status: box busy (P7b Hinata A/B holds box.lock, ~23 cores, 15 min in). Queued on the lock: P13 yardstick (yard_base), P11b chain4 (units->smoke->regression), P12b nlfit A/B (heur/nlfit/nlfitL 3x24k). Landed: P10b batch persistence 036cf31c8 (CI in progress). P12 done: nlfit's rollout pass shallower than heur's committed depth on 21/21 decisions; predictor overprices 2.4-20x; BP_DEV_SEQ zeroes the probe record; prototype fit_gate ladder 6fc82b00d (local). Artifact queue still held (P7b, P11b not landed).
- 2026-11-12 14:37 UTC status: box busy (load 33; a regression tier holds box.lock). 7 runs queued on the lock (P7b regression, P11b chain5, P13b smoke + A/B, P14 fleet round 1, P10b lock-fix kill test + ABBA). Landed since 12:37: P12b findings doc afd791934 (nlfitL -0.00071 t at 1.154x units / 1.075x core-s; old nlfit +0.0050); P10b CI green (036cf31c8). Launched P13b (Hydras cost, from P13 handoff) and P14 (FIT climb fleet screen, ~3 h box). Origin took the periodic overnight GT accept (fec16d7d2). Artifact queue still held (P7b, P11b not landed).
- 2026-11-12 16:37 UTC status: box busy (load 44). P14 fleet round 2 holds box.lock; queued: P11b (pool-drift regression), P10b (batch-lock ABBA). Building: P7b (re-rebase; Hinata GT accept next), P13d (SUBRED+XWASTE+walk pretest). Landed since 14:37: 9caf3af8c (P13b per-node leaks, CI green). Hydras ~0.20-0.27x Hinata (P13b yardstick). Origin keeps moving (another session's mana_clean item 6 / Pirates), so landings re-rebase. Artifact queue still held (P7b, P11b not landed).
- 2026-11-12 18:37 UTC status: box busy (load 29). P13d smoke+regression holds box.lock; queued: P7b tiers (Hinata accept), P11b chain7. PUSH RULE (CLAUDE.md, USER 11-11) was being broken: this session pushed 8x today via subagents; all agents now push wip/* only; parent integrates in ONE batch at the next window, 21:14 UTC. Landed: b48949bae (P10b per-job lock, ABBA: on within noise of off). Origin Windows CI RED from Morph's __builtin_popcount (SpellEffects.h:25756), not ours; include the std::popcount fix in the 21:14 batch if still red. Artifact queue after the 21:14 push.
- 2026-11-12 19:56 UTC: all three fixes tested together on wip/session-batch-1 9df83841d (P15; base origin 4f3522ad4; units 2913, smoke 199/0, regression 316/0, Hinata GT rides in on 0bf1d36f4, check_gt_logs clean). Shared-branch push held for the 4-h window (21:23 UTC; one-shot timer 21:17). Box idle (load 0.9), so the ARTIFACT QUEUE was started: worker artifact-queue-d7d6a5 resuming nivmizzetcombo mulligan at frozen 8ea3bb015 (log build/scratch/artifact-queue-run.log, harness task bx2lbra4b).
- 2026-11-12 20:37 UTC status: artifact queue running (nivmizzetcombo mulligan fast resume, load 33). Origin moved past 4f3522ad4 (831f74445): batch needs rebase + rebuild + smoke before the 21:23 push.
- 2026-11-12 21:47 UTC: ONE batch push 831f74445..714f955bc (16 commits: P7b plan-cache determinism + Hinata gi21 GT; P11b Extra Turns per-game reset; P13d SUBRED / X-waste / walk pre-test). Rebased onto 831f74445 (GT header conflict -> origin's line), rebuilt, units 2915/2915, smoke 199 unchanged, hinata regression 6/6 unchanged, check_gt_logs 1146/0, refs OK. CI 43313663265 watched in background. Next shared-branch window 01:47 UTC. Artifact queue running (nivmizzetcombo mulligan).
- 2026-11-12 22:22 UTC status: artifact queue healthy -- nivmizzetcombo mulligan (fast) running 2h25m at ~29 cores, load 32; journal 44.7 MB -> 54.4 MB since resume, written 22:21. CI 43313663265 (batch 714f955bc) watch still running.
- 2026-11-12 ~22:30 UTC: CI 43313663265 (batch 714f955bc) GREEN: ubuntu, windows, determinism parity.
- 2026-11-13 00:22 UTC: artifact queue healthy -- nivmizzetcombo mulligan fast still generating (journal 64.4 MB, up from 54.4 MB at 22:22), load 32.6/32, worker artifact-queue-d7d6a5 running, no EXIT.
- 2026-11-13 00:54 UTC: artifact queue PAUSED by the USER (`artifact_queue.py pause`, worker pid 3861910, EXIT 143). nivmizzetcombo mulligan claim = paused; `start` from the artifact-queue worktree resumes it. Journal copied aside (.prepause-20261113T0054, 67.5 MB). Status cron 3e9e1d26 deleted.
- 2026-11-25 18:35 UTC (status check, session c1b1c320 overnight chain): Worldfire value leaf stopped at phase A on a resume-denominator defect in the slow-game bar (2/3 resumed games read as 66%; true 2/2500); fixed 3ddd5026d (wip/worldfire-mullperf); finish pending the box. Maze's End mullgen running since 17:28 (d1 b1, K=33, 7.36M size-7 cells, ~65 rollouts/s -> floor ~60 h).
- 2026-11-25 20:37 UTC (status check, session c1b1c320): Maze's End mullgen healthy -- floor 620,733/14,717,788 rollouts (4.2%) at ~69/s avg, journal 15.9 MB with rolling backups, load 32, 8 GB avail; floor ETA ~57 h. Worldfire finish still queued behind the chain.
- 2026-11-25 21:26 UTC: Maze's End K=33 mullgen stopped by the USER (journal copied to maze-gen logs/maze_journal_stop-20261125T212636Z/); USER bucket ruling K=20 (c0acd9741, 471,964 size-7 hands, floor ~3.8 h). Worldfire `valueleaf.sh finish` started 21:26:53.
- 2026-11-25 22:15 UTC (status check, session c1b1c320): Worldfire phase C matrix in its tail -- 18,487/20,800 games after 47 min, load falling 28 -> 12; B/C0 done (10,709 rows; leafcal K=none). Maze's End K=20 mullgen queued behind it (chain_maze2.sh).
- 2026-11-26 00:15 UTC (status check, session c1b1c320): Worldfire matrix done 23:59 (2.5 h tail), C.5 CLEAN, D crossover 4->3 5->4. Phase E ADOPTED shape nlesc (escalation + leafless probe): 0.92x units, -0.054 turns (t=-14.8, 8000 games); staged arm -0.062 at 1.007x was a trade, not taken. E.7 play-setting grid started 00:15 (Gods took ~4 h here). Maze K=20 still queued.
- 2026-11-27 01:10 UTC: Elves mullgen (complete, K=17, ~245K hands) STARTED from .claude/worktrees/elves-int under heavy.lock; log build/scratch/elves-int/mullgen.log (owner session e3bd4e46).
- 2026-11-27 (correction): the 01:10 entry's "complete" was a mislabel (no recipe was passed -> fast). That run was stopped for the USER's reference games.
- 2026-11-27 10:05 UTC: Elves mullgen RESTARTED, recipe fast (R30, USER default), from .claude/worktrees/elves-int under heavy.lock after landing f2e307fe3. K=17; settings screen picked gen d1 b1 (rho 0.9907, 0.18x play cost). GEN 09:49Z; 225K rollouts fed by 667 s (~340/s), ~28 cores busy; 13 slow rollouts (30-57 s, Lodge/Visionary/Priest hands) out of 225K -- a thin tail. Logs: build/scratch/elves-int/mullgen2.log, logs/Elves_mullgen/gen.log; rc marker build/scratch/elves-int/mullgen.launch (owner session e3bd4e46, cron d1bc103d).
- 2026-11-27 10:06 UTC: Elves mullgen OOM-KILLED (global OOM at anon-rss 20.6 GB, 17 min into GEN; RES 4.5 GB at 10:01). Resumed 10:07 with MTG_RSS_CAP_GB=16: the engine cap tripped 16 s in, every in-flight rollout a Genesis Wave hand. One Wave rollout alone (MTG_KEEP_REPLAY_LIST, 1 thread) peaks at 8.8 GB and takes 13-34 s at d1 b1 -- an engine memory defect, not scheduling. Journal intact (copies *.oom-20261127T1005). Fix agent on wip/elves-mem2 (play-neutral fix required so the journal resumes). Generation PAUSED until it lands; Maze's End NOT started (it would hold heavy.lock for many hours ahead of the Elves fix). Status cron dc51fd7e (session e3bd4e46).
- 2026-11-27 12:47 UTC status check (Elves mullgen, session e3bd4e46): still PAUSED.
  - Box busy: the elves-mem2 Task A build holds heavy.lock; a d8 b0 informational lane job runs beside it.
  - The tap-order fix measured a clean win and is being flipped default ON (wip/elves-r2). It is a play change, so the paused journal will NOT resume: the restart is fresh, and the resume gate renames the old journal aside. Copies `*.oom-20261127T1005` are kept.
  - Restart once mem2 (+fold) and r2 are integrated, validated and landed.
- 2026-11-27 14:47 UTC status check (Elves mullgen, session e3bd4e46): still PAUSED on memory.
  - The lazy fix 6ab2cfe77 is validated, but the worst Wave rollout still peaks at 3.8 GB. The fold was lossy and parked.
  - The mem4 agent (wip/elves-mem4) has a massif breakdown and a dominated-X cap (X* = max(library, max MV)) in validation.
  - The box was underused (load 7, 15 GB free), so the coordinator launched the lordcast round-3 A/B on heavy.lock (~20 min; DONE marker build/scratch/elves-lordcast/DONE3).
- 2026-11-27 18:05 UTC (Elves mullgen restart, session e3bd4e46): the run started 17:00 and was ABORTED at 18:04 by the engine's MTG_RSS_CAP_GB=20 (rss 20.10G); the journal is safe (~428K records, .bak1/.bak2 rotated).
  - Phase: sub-refine wave 1.
  - Suspect: one rollout 114 s in flight, size5 draw r=5 seed=13064056893581132306 (Genesis Wave, Taunting Elf, Priest, Marwyn, Forest). All other in-flight rollouts were short.
  - Earlier slow rollouts reached 267 s.
  - Replaying it alone to measure its peak (build/scratch/elves-int/replay_hog.out).
- 2026-11-27 18:47 UTC status check (Elves mullgen, session e3bd4e46): still STOPPED after the 18:04 rss-cap abort; the journal is safe.
  - Fix 9b9e82fa4 (the executor reads the breakpoint continuation in place; play-identical, 2000-game digest 0 changed) took the hog rollout 14.0 → 3.32 GB.
  - The 37 worst rollouts at once on 32 threads peak at 15.2 GB under the 20 GB cap.
  - Cherry-picked onto elves-int; build/units/smoke running (validate2.status). Then land, and RESUME the mullgen from the journal (same play).
- 2026-11-27 20:47 UTC Elves mullgen (resumed 19:07 from journal, mullgen5.sh, head c4d5de01f): phase=refine, frozen 242146/279352 cells (86.6%), roll7 388/s, idle 0.0%, ~27 cores busy, RSS 9.5 GB (8 GB free). Slowest rollout 165 s (Wave + 4 Priest). Healthy.
- 2026-11-27 23:17 UTC Maze's End K=20 mullgen (fast, maze-gen2, src d8c96049, launched 21:21): phase=floor, roll7 308,525 of the 943,928 floor (45/s now, ~60/s average), idle 0.0%, ~30 cores, RSS 3.9 GB (13 GB available). Floor done ~02:30-03:00 UTC, then refine. Elves value leaf chained after it (chain_after.sh).
- 2026-11-28 01:17 UTC Maze's End K=20 mullgen: phase=floor, roll7 766,060/943,928 (81%), ~65/s average since 23:30 (37/s latest window), idle 0.0%, ~30 cores, RSS 4.2 GB (13 GB available). Floor done ~02:15-02:30 UTC, then refine.
- 2026-11-28 01:29 UTC Maze's End K=20 mullgen, CORRECTION: the two lines above read the floor as 943,928 rollouts. That number is the CELL-SIDES (471,964 hands x play/draw); the size-7 floor is R=2 per side = 1,887,856 rollouts (Worldfire's floor stopped at 2.02x its 671,282 sides). Now roll7 838,531 (44%). Work model from 15 finished generations: size-7 floor 1.89M + sub-tables ~20 rollouts x 368,860 = ~7.4M + refine ~4.5 x 943,928 sides = ~4.2M, about 13.5M rollouts at ~60/s = ~62 h total (Worldfire scaled by sides and rate: ~77 h). ETA ~2026-11-30 06:00 UTC to 2026-12-01 01:00 UTC; size-7 floor alone done ~06:30 UTC 11-28.
- 2026-11-28 01:34 UTC Maze's End K=20 mullgen PAUSED by the USER ("That is a really long generation. We'll do the Elves value-leaf instead.") at roll7 ~838k of the 1.89M floor; journal intact (copies *.prepause-20261128T0134, *.paused-final in maze-gen2). Resume with build/scratch/maze-gen2/mullgen.sh after the Elves value leaf. Elves value leaf launched 01:34 UTC (build/scratch/elves-int/valueleaf.sh).
- 2026-11-28 03:17 UTC Maze's End K=20 mullgen (resumed 02:07 from the journal, 429,601 cell-sides reloaded): phase=floor, +199,263 roll7 this run (~1.04M of the 1.89M size-7 floor in total), 43/s, idle 0.0%, 15 GB available. Elves value leaf DONE 02:01 (nlfit, d6b20); landing in validation.
- 2026-11-28 05:07 UTC Maze's End K=20 mullgen: phase=floor, +642,228 roll7 this run (~1.48M of the 1.89M size-7 floor), 69/s, idle 0.0%, 15 GB available; floor ends ~06:45 UTC at this rate. Elves landing: rebased Release build still compiling on the 2-slot lane (356/402 at 05:07), lease held (queue otherwise empty).
- 2026-11-28 06:54 UTC Maze's End K=20 mullgen: size-7 floor DONE (1,028,654 roll7 this run + ~838k before); sub-tables 40,649/368,860 (11.0%) at 43.2 sub-cells/s (rollsub 86/s; early rate, may slow), idle 0.0%, 15 GB available. Elves batch LANDED 038940b9f 05:54; Windows CI 46114204080 running.
- 2026-11-28 08:54 UTC Maze's End K=20 mullgen: sub-tables DONE (368,860 sub-cells, only 737,720 rollouts = 2/cell, not the ~20/cell assumed); refine wave started (246,491 tasks of <=16 rollouts at flip_eps 0.1), idle 0.0%, 14 GB available. Re-estimate: refine ~4M roll7 at ~65/s = ~17 h -> table ~2026-11-29 02:00-06:00 UTC, then validation A/Bs (CORRECTS the Nov 30-Dec 1 ETA, which priced sub-tables at 7.4M rollouts). Elves CI 46114204080 green.
- 2026-11-28 10:54 UTC Maze's End K=20 mullgen: adaptive sub-refine wave 1 (246,491 batches x 16 rollouts) at 21,390 batches done, ~3.3 batches/s (rollsub 50-55/s) -> wave 1 alone ~19 h more, ends ~2026-11-29 06:00 UTC; later waves shrink. idle 0.0%, 14 GB available. CORRECTS the 08:54 ETA: table ~2026-11-29 midday-evening UTC, then validation A/Bs.
- 2026-11-28 12:54 UTC Maze's End K=20 mullgen: sub-refine wave 1 at 48,762/246,491 batches (+27,372 in 2 h, 3.8/s; rollsub 65/s) -> wave 1 ends ~2026-11-29 03:30 UTC. idle 0.0%, 14 GB available. Table ETA unchanged (~11-29 midday-evening UTC).
- 2026-11-28 14:54 UTC Maze's End K=20 mullgen: sub-refine wave 1 at 80,785/246,491 batches (+32,023 in 2 h, 4.4/s; rollsub 76/s) -> wave 1 ends ~2026-11-29 01:30 UTC. idle 0.0%, 14 GB available.
- 2026-11-28 16:54 UTC Maze's End K=20 mullgen: sub-refine wave 1 at 117,968/246,491 batches (+37,183 in 2 h, 5.2/s; rollsub 90/s) -> wave 1 ends ~2026-11-29 00:00 UTC. idle 0.0%, 14 GB available.
- 2026-11-28 18:54 UTC Maze's End K=20 mullgen: sub-refine wave 1 at 163,252/246,491 batches (+45,284 in 2 h, 6.3/s; rollsub 113/s) -> wave 1 ends ~22:30 UTC. idle 0.0%, 14 GB available.
- 2026-11-28 20:34 UTC Maze's End K=20 mullgen PAUSED by the USER ("Let's set aside the Maze's End mulligan profile for now. We'll probably finish it later this weekend."), about 18 h 27 min into the 02:07 resume. Sub-refine wave 1 was at 214,749/246,491 batches (split=583,609/4,173,704); the size-7 floor and sub-tables are DONE. Journal intact at 77.95 MB (copies `*.prepause-20261128T2033` for the journal/.bak1/.bak2, `*.paused-final-20261128T2034` in maze-gen2). Status cron 1e476f1c deleted. Resume steps: docs/design/mazes-end-work-queue.md, "Mulligan profile PAUSED".
