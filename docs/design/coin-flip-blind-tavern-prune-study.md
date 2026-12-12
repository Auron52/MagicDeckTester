# Coin Flip Tavern pruning under library- and flip-blind search

Completed 2026-12-10: pooled batch of 746 jobs and 2,054 games, exit0. The 12 blind jobs contain 1,320 games: 440 paired games per arm. This is diagnostic evidence from the pre-Orchard-correction executable, not final-source ground truth or a new policy adoption. Existing user-adopted flag defaults remain ON.

The three per-job arms are baseline (MTG_COIN_TAVERN_KEEP_ENGINE=0, MTG_COIN_TAVERN_LAND_REP=0), keep-engine (1,0), and both (1,1). These are Tavern sacrifice-victim prunes, not the separate Braingeyser min-draw policy. All other settings are shared. Blind salt 19088743 hides unseen library order and, through the default MTG_SEARCH_BLIND_FLIPS behavior inside blind mode, uses an independent coin-flip tape during search. Actual resolution retains the real tape. Hypothetical proof divergences under that intentionally different future remain in the log.

Two blocks at depth 5 with the default profile use seeds 880001 and 881001, 150 games each and budget 20. The 80-game 2HG block uses seed 882001, 30 life, two heads and budget 20. The 60-game depth-3 block uses seed 883001, budget 10 and ignore_play_profile=true. All use max_turns=8 and weight=0; an unwon game scores 9. Negative deltas mean faster.

| Sample | Pairs | Baseline mean | Keep mean | Both mean | Keep delta | Both delta |
|---|---:|---:|---:|---:|---:|---:|
| d5a | 150 | 6.5267 | 6.5600 | 6.5333 | +0.0333 | +0.0067 |
| d5b | 150 | 6.4733 | 6.5933 | 6.6533 | +0.1200 | +0.1800 |
| 2hg | 80 | 6.5375 | 6.5125 | 6.5875 | -0.0250 | +0.0500 |
| d3 | 60 | 6.7000 | 6.9333 | 6.9333 | +0.2333 | +0.2333 |
| Pooled |440|6.5341|6.6136|6.6386|+0.0795|+0.1045|

| Arm | Wins /440 | Faster / same / slower vs baseline | Search units | Unit ratio |
|---|---:|---|---:|---:|
| Baseline |313|—|279148463|1.000|
| Keep engine |308|23 / 377 / 40|215428376|0.772|
| Both |306|27 / 365 / 48|168564929|0.604|

This one-salt sample shows a speed/quality tradeoff: both prunes reduce search work but do not improve pooled blind play. No statistical-significance claim or automatic reversal follows. The 2HG keep-only capped mean improves slightly while its win count declines; report both metrics. The existing blinded host may execute a phase planned against a sampled future before a fresh decision, which limits absolute play quality. This experiment cannot waive an illegal transition or certify final-source admission.

Reproduction/evidence: Coin worktree scratch `followups/manifest.json`, `followups/wins/blind_*.wins`, `followups/blind-final.json`, and `followups-batch.log`; Release on all arms, same pooled process and policy flags. Repeat on final source if later engine changes affect this path.

The full manifest, summaries and 440 paired per-game outcomes/digests are preserved in [the committed result artifact](coin-flip-blind-tavern-prune-results.json).
