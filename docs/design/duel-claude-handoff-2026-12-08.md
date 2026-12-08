# 1v1 handoff to Claude — 2026-12-08 00:35 UTC

Read `CLAUDE.md`, `logs/duel/audit2/RULINGS.md`, and `docs/design/duel-handoff.md` before resuming. This is the short current-state checkpoint; section 7 of the live handoff has the detailed WP5 gate. The user asked Codex to create this document and **not** launch Claude.

## User intent and current run state

The user wants continuous 1v1 progress through tomorrow and has repeatedly called out low CPU utilization and gaps after jobs finish. Their latest direction was: “Did you stop? If so, let's go to a handoff to Claude. You seem to be having difficulty keeping this running and I don't want this work to stop at all.” Codex stopped after finishing WP5 and its handoff update; this was a real gap, about 24 minutes by the next check. At 00:33 UTC, there was **no active 1v1 runner**. Do not claim a run is ongoing. Pick up the next measured task promptly, and keep an active session waiter and the repository's required status timer for long runs. Continue to the next dependent step when a job finishes; CPU activity alone is not a result.

No Claude process was launched by Codex for this handoff. The existing interactive Claude session reported by `claude agents --json` was idle; this document is for the user to hand to Claude.

## Completed and pushed

* `feature/control-mode` tip `563018c70` is the current integration candidate, pushed. It includes the narrowed WP14 variant (`263485bb5`), WP16 and WP19e audit docs, and the WP5 audit conclusion **as docs only**. WP5 source is not integrated.
* WP5 remains isolated and pushed on `wip/duel-wp5` tip `15e17f726`. Full Release A/B completed 2,350/2,350, no quarantines: EE base9 38.1% to WP5 36.2%, 120 paired gains, 165 losses, net **-45/2,350 = -1.9 percentage points**, paired SE 0.7 pp. Main deck deltas: Merfolk -26/150, Dragons -11/150, Critter -10/150, Burn -5/150, Cyclone +10/150. Report: `build/scratch/duel/wp5/ab_release/paired_vs_base9.txt`; completion proof: `postprocess_status.json` in that directory. WP5 rules tests passed (4,556/4,556; 3,728,594 assertions), focused tests passed, and EE goldfish identity passed. Do **not** adopt this WP5 version.
* Replayed losses on the frozen binaries include Burn `e085_g16n`, `e062_g17`, `e140_g01`; Critter `e081_g16n`; Dragons `e009_g02`; Merfolk `e000_g03n`, `e029_g16n`; Spirits `e030_g17`. They reproduce search choices before Parallax Wave, especially tutor/land choices under early creature pressure. Sampled traces did not reveal an illegal state transition. Cyclone `e034_g17` is a real gain from preserving Opalescence through Emrakul's annihilator trigger.
* WP14's narrowed live defender variant passed its full A/B at +3/2,350. WP4, WP14a, WP16, and WP19e follow-up audits are complete and pushed; details and tips are in the live handoff.
* The first WP5 search follow-up was tested and rejected. A temporary default-off `MTG_EE_WAVE_PRIORITY` tutor-order change built in Release, but the saved Merfolk `e000_g03n` replay remained byte-identical with flag off/on: it still tutored Opalescence and lost on turn 4. This experiment was discarded. Replay artifacts: `build/scratch/duel/wp5_wavepriority/replay_e000/`. The temporary worktree and branch are gone; its generated ~1 GB build cache remains because an `rm -rf` cleanup was rejected by automatic approval review.

## Next work, in order

1. Diagnose **why the WP5 tutor evaluation selects Opalescence/Enchanted Evening before survival through Wave** in the reproduced Merfolk and Dragons losses. Establish whether Wave is generated as a legal candidate, where it is pruned, and how its survival value is scored. The failed order-only probe shows that moving Wave to the front is insufficient.
2. Make one motivated, isolated search-quality candidate on the WP5 base, with a focused exact-seed replay and relevant rules/identity checks. If that candidate fixes the trace without breaking other cases, run the full paired 2,350-duel Release gauntlet against base9 and held-out seeds before proposing adoption. Preserve `.wins` checkpoints and use the existing watchdog/recovery pattern in `scripts/recover_batch.py` / `build/scratch/duel/wp5/`.
3. Keep `feature/control-mode` at the currently measured integration candidate until a successor passes its gate. The engine chain after WP5 is WP6 onward; do not carry this negative WP5 result forward as if it were adopted.

The full WP5 batch used about 20–21 of 24 cores while jobs were plentiful and a five-second sample showed 99.5–99.9% CPU busy. Utilization fell on the final few single-threaded games. Its runner used a 15-minute CPU-idle and one-hour no-progress watchdog; no restart was needed. No validated heavy batch is currently queued, so the immediate task is diagnosis and a candidate, followed by the full run if warranted.

## Repo closeout

The live handoff is `docs/design/duel-handoff.md`. The reference-safety scan passed across all 62 worktrees at the prior Codex closeout; rerun `python3 scripts/check_references_safe.py` before your own session ends, as `CLAUDE.md` requires. Keep package work isolated in `.claude/worktrees/duel-<wp>` and follow the box lock and small-lane rules in the live handoff.
