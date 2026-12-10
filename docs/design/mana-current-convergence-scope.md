# Current mana convergence measurement (2026-12-10)

The coordinator stopped the old-binary `c8` tail after a further 12 hours was projected; see the updated original
handoff. That run must not be resumed. Current source has since fixed Treasure supply, haste admission, and
several certificate execution gaps. Its completeness evidence needs a fresh measurement.

## First stage: opening mana decisions

- Snapshot: `s8/mtg-i3`, source commit `d0d5166fa`, src tree `52c5e002d8d2fb10e621f2e6c12f07b29fa021d5`.
- SHA256: `5ab04bb3e3839bd2c278f09994bd600d34baa155b1d6e408c2d95c230d317723`.
- Existing driver: `build/scratch/mana-proto-a/s8/conv.py`; no new game harness.
- Run directory: `build/scratch/mana-proto-a/s8/c11-t2/`, with manifest, per-deck metadata and `scope.json`.
- All 69 ledger decks, their existing profiles and ledger seed/game-index pairings; off versus augd.
- Audit **turn 2 only** via the existing `MTG_MANA_ORACLE_ONLY_TURN=2` diagnostic. Ordinary play still completes
  each game. This targets the measured Treasure and haste admission families while avoiding the old late-game
  oracle tail in this first stage.
- Cap AA, EDF, Niv, Snow, Storage Lands and Landfall Elementals at two games each; cap other decks at ten. The
  existing driver's 600-core-second sizing estimate can lower a count further. Final manifest: 621 games per
  arm, 194 jobs. The old full-game cost estimate is not a calibrated runtime estimate for this scope.
- One pooled process, 32 workers (`nproc`), 40 GB RSS cap, under `build/.heavy.lock`.

Command from this worktree:

```sh
flock /workspaces/MagicDeckTester/build/.heavy.lock env MTG_RSS_CAP_GB=40 MTG_MANA_ORACLE_ONLY_TURN=2 \
  python3 -u /workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8/conv.py run c11-t2 \
  --bin /workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8/mtg-i3 --threads 32
```

Keep the tool session live. Check the driver's own exit status **and** `c11-t2/DONE`'s engine return code: the
legacy driver does not propagate a nonzero engine status. Its stdout/stderr are `run.out` / `run.err`; it retains
whole issue lines up to the existing per-class cap and compact counter lines thereafter. After successful
completion, use `conv.py tally c11-t2` and `conv.py sigs c11-t2`, then group surviving admission/payment/order/
oracle limitations. No ledger or ground truth edit.

## Remaining coverage

A zero count here means no observed issue in the sampled turn-2 decisions. It is not full-game completeness,
a clean mana-ledger verdict, or evidence that later costs are solved. The original full-gamut objective remains.
Follow with selected later-turn cases using the cost evidence from the old attempts and the new signature
groups. Known obligations include Goblins' sacrifice-fodder line (30145054 T2), AA growth (30005001 T4), Jumbo
Finale and draw/dig visibility, EDF's investigate plus Clue composite payment, repeated untaps, and unmarked
old-payer drops. Budget/CPU and the AA quality regression also remain unresolved.

Before widening the census, classify its residual examples and estimate the next stage from observed cost.
Retain heavy EDF/AA oracle games as their own cost investigation instead of silently including an hours-long
tail in a small measurement. The held-out play A/B and certificate audits remain distinct evidence.
