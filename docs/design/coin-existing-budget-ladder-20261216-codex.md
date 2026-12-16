# Four existing Coin slower cases: finite-budget recovery

The same four original smoke/regression games recover at budget320; none recovers
at80. The completed eight-job pool used source07517454902c and its official PGO,
the original deck/profile, global indices and formats, with two small-lane workers.
It ran15:20:25–15:26:39UTC and returned0. No new cohort, source, policy or GT change.

| Original case | Old6b | Current20 | Current80 | Current320 |
|---|---:|---:|---:|---:|
| solo smoke1040 / gi39 |4|5|5|4|
| solo regression2024 / gi22 |3|4|4|3|
| solo regression3015 / gi12 |4|5|5|3|
|2HG regression2024 / gi22 |3|4|4|3|

This establishes finite-budget recovery. The search trace is interleaved across
jobs, so it does not establish the exact selection or budget-pressure mechanism.
The original current20 searched aggregate remains+1totalturn in EACH format and
does not meet the standing per-decknet<=0 adoption bar. No budget setting was
adopted; no blanket GT acceptance follows. Existing20unique d8/b0 recoveries and
22original identities remain completed evidence and must not be rerun.

Tracked launcher: `coin-existing-budget-ladder-20261216-codex.py` at14715e7f7.
Physical evidence is BUILD scratch/claude-orchard/current-recovery-20261216/
coin-existing-budget-ladder-07517454902c/{receipt.json,terminal-reviewed.json,
manifest.json,run.stdout,run.stderr,wins/,traces/}. Terminal review independently
checks all pinned inputs and eight win records; receipt SHA256 is
f5e28a4459bfad2d0deb944080680062ad64b6402178de58ebb8927b97ece736.
