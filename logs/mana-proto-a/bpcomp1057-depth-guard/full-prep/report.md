# Composite guard full held-out population: prepared, not launched

The next candidate quality/CPU sample is prepared at
`S8/bpcomp1057-dg-full-prep-1069/` and archived here as a compressed exact
manifest plus metadata. **No engine game has run for this population.** The
live fresh1059 Alchemist depth-8 recovery occupies the big-run slot; the
guard-on q1 comparison must complete and be reviewed first.
The q1 launcher has `--preflight`: it checks the candidate pins and refuses
to start while the Alchemist run is live, or while an owed profiled retry is
absent or active. The live preflight returned `launch_allowed:false`; a
normal invocation refused before creating any output directory.

- Candidate source: `65b01c460907d8097e881b4e9a3efae545d79f9c`,
  `HEAD:src` tree `949c0e3d77b59231a04f6c6305b34a6a76b31b12` in the
  private `mana-proto-a-fd` worktree.
- Binary: `S8/bpcomp1057/mtg-bpc1-dg`, SHA-256
  `bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4`.
- Both arms: `MTG_BP_DEV_SEQ_ALL=1` and `MTG_DVS_DEFER_DEPTH_GUARD=1` in the
  engine environment. The A arm retains its seven prototype A flags in the
  per-job manifest; the original arm has none of them.
- Fresh unused seed block: 1524000–1524999; 69 decks × 100 ten-game chunks ×
  2 arms = 13,800 jobs and 138,000 games. Play settings come from each deck's
  attached profile; max turn 8.
- Uncompressed manifest SHA-256:
  `8807dee4a735f652f01b95fb45bf89a9bcc412b407b018309fbaba4ae21fafc7`.
  `receipt.json` pins that hash and the archived compressed manifest and meta.

The preparation check compared all 13,800 candidate jobs in order with
`fresh1059-complete/manifest.json`. Every field matched except `seed` and
`game_index`, each shifted by exactly 1,000. The generated manifest has
13,800 unique names, 138,000 total games and the expected 69 decks. The
candidate worktree was clean and the binary/source hashes matched before
preparation. `FRESH_ROOT` lets the existing fresh driver, resume driver and
analyzer use the candidate worktree while retaining their original default.
`FRESH_EXPECT_MANIFEST_SHA` will reject a later generated manifest that
differs from this exact prepared one before the engine starts.
A second prepare-only invocation with that expected hash succeeded and
produced the same manifest; its checked temporary output was removed without
starting the engine.

After the Alchemist run releases the big slot and the guard-on q1 result is
reviewed, launch a new output name with the pinned binary/source/flags and
expected manifest hash. Use the existing `freshN.py` → `resumeN.py` on an RSS
cap → `analyze1017.py` chain, setting `FRESH_ROOT` to the candidate worktree
for every stage. Archive the completed population and replay every later A
game at depth 8/unlimited before making an adoption decision.

For the q1 review, `../assess-q1-vs-i137.py` compares the guard-on result to
frozen i137 on every identical job and seed, including both arms' win turns,
units, per-deck paired sums and observed job CPU. Its `--self-test` reproduced
all published guard-off q1 changes, per-arm units/CPU and paired deck sums
from the archived 880 jobs. Run it only after `analyze-q1.py` finishes.
