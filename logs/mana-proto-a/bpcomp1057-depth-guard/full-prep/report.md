# Composite guard full held-out population: prepared and launched

The next candidate quality/CPU sample is prepared at
`S8/bpcomp1057-dg-full-prep-1069/` and archived here as a compressed exact
manifest plus metadata. The actual run started at 14:16 UTC in
`S8/bpcomp1057dgfull1069/` after the guard-on q1 comparison completed and
was reviewed. This prepared manifest was reproduced byte-for-byte; the
launched manifest has the same SHA-256. Its quality and CPU result is pending.
The q1 launcher has `--preflight`: it checks the candidate pins and normally
refuses while the Alchemist run is live or an owed profiled retry is absent.
Its earlier preflight refused before creating output. The later
`--overlap-profile-pid 616248` invocation checked the exact live process,
2.43 GiB profile RSS and 38.26 GiB available memory, then admitted the
two-worker q1 run under a 16 GiB process cap. The prior exact q1's observed
heartbeat peak was 2.1 GiB. This is the long-tail exception in `CLAUDE.md`;
the [q1 result](../q1-complete/report.md) has no worsened game versus i137
and the intended Gods repair.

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

The 14:16 UTC launch used the pinned binary/source/flags and expected manifest
hash, with 28 workers and an 18 GiB RSS cap. Its preflight read 10.86 GiB RSS
for the separate one-worker Alchemist depth-8 tail and 30.31 GiB available
memory; prior frozen 28-worker populations peaked near 11.2 GiB. Both jobs
have active memory monitoring. On an RSS-cap exit, use `resumeN.py` with a
lower worker count, then `analyze1017.py`, retaining `FRESH_ROOT` on the
candidate worktree for each stage. Archive the completed population and
replay every later A game at depth 8/unlimited before an adoption decision.

For the q1 review, `../assess-q1-vs-i137.py` compares the guard-on result to
frozen i137 on every identical job and seed, including both arms' win turns,
units, per-deck paired sums and observed job CPU. Its `--self-test` reproduced
all published guard-off q1 changes, per-arm units/CPU and paired deck sums
from the archived 880 jobs. Both analyzers have now completed; their
[terminal q1 result](../q1-complete/report.md) justified launching this
full candidate population.
