# Coin Flip Tavern pruning under library- and flip-blind search

Completed 2026-12-10: pooled batch746jobs/2054games, exit0. The12blind jobs contain1320games =440paired games per arm. This is diagnostic evidence from the pre-Orchard-correction executable, not final-source ground truth or a new policy adoption. Existing user-adopted flag defaults remain ON.

The three per-job arms are baseline (MTG_COIN_TAVERN_KEEP_ENGINE=0, MTG_COIN_TAVERN_LAND_REP=0), keep-engine (1,0), and both (1,1). These are Tavern sacrifice-victim prunes, not the separate Braingeyser min-draw policy. All other settings are shared. Blind salt19088743 hides unseen library order and, through the default MTG_SEARCH_BLIND_FLIPS behavior inside blind mode, uses an independent coin-flip tape during search. Actual resolution retains the real tape. Hypothetical proof divergences under that intentionally different future remain in the log.

Two depth5/default-profile blocks use seeds880001 and881001,150games each,budget20. The80game2HG block uses882001,30life,2heads,budget20. The60game depth3 block uses883001,budget10,ignore_play_profile=true. All max_turns8, weight0; an unwon game scores9. Negative deltas mean faster.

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

This one-salt sample shows a speed/quality tradeoff: both prunes reduce search work but do not improve pooled blind play. No statistical-significance claim or automatic reversal follows. The2HG keep-only capped mean improves slightly while its win count declines; report both metrics. The existing blinded host may execute a phase planned against a sampled future before a fresh decision, which limits absolute play quality. This experiment cannot waive an illegal transition or certify final-source admission.

Reproduction/evidence: Coin worktree scratch `followups/manifest.json`, `followups/wins/blind_*.wins`, `followups/blind-final.json`, and `followups-batch.log`; Release on all arms, same pooled process and policy flags. Repeat on final source if later engine changes affect this path.
