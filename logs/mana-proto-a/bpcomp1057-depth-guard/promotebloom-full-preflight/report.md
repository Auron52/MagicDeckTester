# Bloom full-identity manifest preflight

The isolated Bloom branch `e3dda2fa6` generated the exact fixed-candidate fourth-population manifest under a dry run. All 13,800 jobs, 138,000 games, 381 hashed inputs, shared engine flags and budget overrides match the published fixed-candidate archive. The generated and published manifest SHA-256 is `837f21a25f3dbe08fabc9c3e1550d381a03c2a3d696ad3e0aaa5a101565b8fa9`.

The binary SHA-256 is `4424e8e141a0900fe8a6bcc9f5ba10c5da8ca86e0120867650ce2a9a6882a281`; source tree `df3e80b5394b42bbcee244283460064360e0ae4a`. The dry run exited 0 with `FRESH_PREP_ONLY=1`; no engine launched. The `meta.json` retains input hashes and flags. `receipt.json` hashes this report and metadata and records the generated manifest hash. This is a pinned input check, not a game-result or adoption claim.
