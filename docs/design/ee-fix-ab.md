# EE fix (wip/ee-fix): F4 replays and the held-out duel A/B

Branch `wip/ee-fix`, worktree `.claude/worktrees/ee-fix`. Base af0d607cb, tip be476ce97 (F1, F2 (off), F3, F4b, F9, F4).
The handoffs are `logs/duel/ee-fix-handoff.md` (F1/F2/F3/F4b/F9) and `logs/duel/ee-fix-handoff-3.md` (F4).

## Build eefix5 (be476ce97, with tests)
- build=0, test=1. 5851 doctest cases: 5850 passed, 1 failed. The failure is the known base one,
  `test_ctl_w1_9.cpp:942` (`SaprolingsW19(g) == 22`, got 23).
- The three new "EE fix F4" cases in `test/unit/test_duel_wave_attack.cpp` pass.
- Frozen binary: `build/scratch/ee-fix/tip_bin/mtg` (`TIP.txt` = be476ce97).

## Replays on the F4 binary
Five decisive census games (`rep/dec5.json`, all levers at their defaults). Digests are the duel's a/b game digests.

| game | base af0d607cb | tip 5ef3d84aa (pre-F4) | tip be476ce97 (F4) |
|---|---|---|---|
| Stompy__EE__00 | Stompy r4 | Stompy r5 | Stompy r5, same game as 5ef3d84aa |
| Stompy__EE__09 | Stompy r8 | Stompy r7 | Stompy r7, same game as 5ef3d84aa |
| Merfolk__EE__01 | Merfolk r4 | Merfolk r4, same game as base | same game as base |
| Merfolk__EE__05 | Merfolk r4 | Merfolk r4, same game as base | same game as base |
| EE__Merfolk__07 | Merfolk r4 | Merfolk r4, same game as base | same game as base |

**F4 changes none of the five games at the default settings.** Every be476ce97 digest equals the 5ef3d84aa one.

### The D3 position (Stompy__EE__09, run with `MTG_KNOWN_TOP_DRAW_PUBLIC=0 MTG_EE_LETHAL_WAVE_FIRST=0`)
- **The D3 position no longer arises, so the T6 Opalescence-vs-Grove table cannot be compared.**
- With the same environment, 392e236d7 (the diagnostic binary, run `rep/s09lb`) reproduces base through T6. be476ce97 (run `rep/s09F4`)
  diverges at EE's turn 4 (round 4). F4 is the only code difference between the two binaries.
  - Base / 392e236d7: own samples k=0..6 see no win; k=7 sees a win at 8 with Enchantress's Presence. Candidates
    {Presence, pass, Presence + Wave}; pick: Presence.
  - be476ce97: own sample k=0 now sees a win at 7 with a **second Parallax Wave**; k=1..7 see no win. That is the only
    candidate, and EE casts the second Wave at T4.
  - Mechanism: F4's lookahead answer model. In sample k=0, the loop answers our attack instead of the Wave spending
    its last counters, so a two-Wave line now converts.
- The rest of the game: Presence comes down at T5. Stompy's Call of the Wild flips Natural Order, then Stompy draws and casts it on T6.
  The archdruids hit for 8, EE draws Opalescence at T6 and casts nothing, and Stompy wins at r7 for 32.
- The game is **byte-identical** to the 5ef3d84aa default-settings game, where F3 caused the same T4 choice. Both
  routes arrive at the same second-Wave T4 line.
- Verdict: **unclear, leaning neutral.** Both games are losses, and this one ends one round sooner (r7 vs r8). The
  second Wave is a legitimate line under the corrected model, and the loss comes from Natural Order into
  Terastodon, a card the model could not see. The A/B is the measurement.

## Held-out duel A/B (queued in bigq)
- Jobs: `build/scratch/bigq/jobs/22-ee_ab_base.job` (arm A, 120 jobs, base binary) and `23-ee_ab_tip.job`
  (arms B/C/D/E, 480 jobs, tip binary).
- Each job's directory (`build/scratch/bigq/ee_ab_{base,tip}/`) holds `mtg.kab`, its manifest, `logs/`, `batch.out` and `batch.err`.
- Deals: EE seeds 962pdd, opponent seeds 963pdd, game_index 74pdd. Opponents are Stompy, Merfolk and Midrange Burn,
  both seats, 20 deals per ordered pairing. Census settings (EE d5 b20, 100 ms turn budgets, NC on + nc_known, K=8).
- Arms: A = base; B = tip, all defaults (F1, F3, F4b, F4 ON; F2 OFF); C = B + F2; D = B with F4b OFF; E = B with F4 OFF.
- Report: `python3 build/scratch/bigq/ee_ab_tip/report.py`. It prints wins per pairing, paired flips, games whose
  play changed with the same winner, and CPU.

(Results are pending.)
