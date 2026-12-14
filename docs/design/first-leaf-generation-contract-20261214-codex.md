# First value-leaf generation metadata handoff

Prepared by Codex `/root` at 2026-12-14 18:06 UTC. **Not applied.** CMC Burn's
frozen scout/generation scripts remain unchanged at `cc85d3c2546dd9365c53839b43aa6c0834a24f52`.

The phase-B Python in `scripts/valueleaf.sh` preserves an existing live sidecar,
but uses the raw trained model for the first sidecar. That first path drops the
profile's measured `mull_gen_depth`, `mull_gen_budget_ms`, and `expected_buckets`.
Later changed-setting/grid paths copy those fields, but a KEEP-live path does not
guarantee their restoration. No currently running mulligan generation is affected.

The adjacent patch carries only missing generation metadata from the deck profile
after the phase-B merge. Existing sidecar generation and play settings remain
intact; profile play settings are not copied and value play is not enabled.
The adjacent JSON records exact input/output hashes and actual fixture evidence.

Verification executed the actual current and patched phase-B heredoc against
synthetic JSON and a valid featurizer header. It reproduced the current loss,
verified all three keys on first staging, preserved existing regeneration settings
and table content, and checked absent/play-only profiles and a null sidecar block.
`git apply --check` passed against frozen source c9aec00f. No engine, trainer,
compiler, or full value-leaf pipeline was launched. Prepared patch SHA256:
`bca786dfd9f09969ab901c7fbe0e127af9148fd4f962ac09c967de1cc9a2c1c8`.

Next owner action: after CMC's frozen generation/adoption transition, apply this
patch on the forward private artifact branch, add persistent focused fixtures,
and rerun the Python checks before canonical value-leaf generation. Record the
new script/test fingerprints in new consumer wrappers; preserve the original
receipts. Source-c9 PGO does not need retraining for script/test-only changes.
Scratch fixture driver: `build/scratch/leaf-contract-preparation-20261214/prepare.py`.
The broader objective remains active; this preparation is not artifact adoption.
