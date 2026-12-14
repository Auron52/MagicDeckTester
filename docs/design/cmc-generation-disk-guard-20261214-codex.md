# CMC generation: host disk guard and scout-bank preservation

Prepared by Codex `/root`, 2026-12-14 18:52 UTC. **No generation launch yet.**
CMC scout710/session24687/driver185272/child185328 remains the sole engine.

The host drive has about10GB free; build volume has over500GB. The initial idea
of an artifact checkout on the build volume was rejected before any change:
CLAUDE.md requires source, deck artifacts, generation journals and backups to
persist on the host drive. No checkout, journal, source, artifact or reference
was moved or deleted. Native sourcec9/test0d3/scriptscc85 remain unchanged.

Forward recipe `build/scratch/codex-artifacts-20261214-r3-disk-guard/run.py`
adds a6GiB host-disk admission floor and4GiB running reserve to the existing
14GiB whole-session/4GiB host RAM/10GiB free swap guards. It runs the same
canonical `bash scripts/mullgen.sh run 'decks/CMC Burn' fast`, same ROOT,
same frozen PGO binaries, same parameters and canonical output paths. It requires
the completed original R2 scout, exact input pins/inventory, and a verified
host-drive preservation bank. Only the forward wrapper identity differs.

After actual COMPLETE_SCOUT/normal0 and projection/slow-cell review:

1. Run `python3 build/scratch/codex-artifacts-20261214-r3-disk-guard/prepare_host_bank.py`.
   It requires a completed full-floor probe, retired R1 journal, frozen inputs and
   exact inventory; writes lossless gzip copies of every deck sibling, verifies
   decompressed SHA256 against the original and retains every original file.
   Host bank: `coin-viewer-controls-codex/logs/CMC_Burn_mullgen/frozen-scout-bank-20261214/`.
   Original R2 and forward R3 wrappers, preparation helper, completed settings/scout
   receipts and phase logs are also copied there. Atomic publication follows all
   checks. No references or binaries are copied into the bank.
2. Inspect the actual bank-index receipt, then explicitly launch the R3 wrapper
   with `'CMC Burn' generate --launch`. Arm a new actual completion waiter and
   record its driver/child starttimes and next stages. Do not launch R2 generation.
3. Keep the existing canonical hard gates, original regression preservation and
   expandedOFF/ON adoption plan. A future tier runner must point at the R3
   generation receipt with reviewed new test pins; the unlaunched R2 preparation
   must not blindly consume a different receipt.

Actual checks: both Python ASTs pass; no-launch exits normally; the preservation
helper rejects the currently active scout before creating any files. Full-bank
copy/roundtrip and generation are UNRUN until the completed scout. Adjacent JSON
records exact hashes; adjacent patch preserves both prepared scripts relative
to immutable R2. No lower samples, foreign-carry override, simulator change, or
adoption claim. If a disk guard fires, preserve the journal and inspect/resume
its matching recipe; if a candidate already exists, resume validation rather
than regenerating against an unvalidated incumbent.

Actual19:08 transition: scout normal0, six host archives roundtrip verified,
bank index684e23c1e444572865b40d099007f26069d478aedcafd177f0d9dce1b0a5d813.
R3 canonical generation active212981/213060, completion944/session91548.
See main handoff for exact starttimes, full projection and next validation/adoption.
