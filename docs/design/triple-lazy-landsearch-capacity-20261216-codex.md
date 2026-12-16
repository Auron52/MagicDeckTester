# Lazy land-search storage: materialization capacity regression

The initial prototype passed 942 native cases on source `d34d7ec9e84b`, test
`b5a42000e80f`, including exact candidate order, fold maps, fan prototype pricing,
and preparation-list append. This did not establish the heap price of the
materialized output.

The added fixture in MEMORY commit `195370c97` checks all three land-string
capacities and preserves an idle input. Its test-only build succeeded. The actual
focused run on December 16 at 18:04:41 UTC failed: at candidate position 4,
`land_to_play.capacity()` was **30 lazy versus 16 eager**. The run used the
same source `d34d7ec9e84b`, test `16d6e1dfc851`, and stopped at the first failed
assertion (`--abort-after=1`). This is an expected failing witness, not a native
suite result.

Both `PbLazyLayout::Synth` and `CandSeq::Synth` assign a prototype into scratch
storage. On libstdc++, assigning a 16-character string into the default 15-byte
string capacity can grow it to 30. Eager land-search clones are copy-constructed
with capacity 16. Moving that scratch plan into a stored list retains the extra
capacity, which `ApproxPlanBytes` charges.

MEMORY commit `85473fcb5` repairs only materialized land-search fans. Both
`PbLazyMaterialize` and `CandSeq::Materialised` copy-construct their stored plan
directly from the prototype, apply its pin row, and retain the existing position
and remapped-base stamps. The scratch readers retain their reusable buffers.
The test oracle now compares `ApproxPlanBytes` of both materialization routes
against every eager entry, in addition to candidate equality and prototype price.
Source is `ef4aa4f52d486b667522460cb23489a580f8aa9e`; test remains
`16d6e1dfc851bb960a58202b1f7b8ade4af0aff1`.

The repair build launched at 18:06:34, detached driver 569545/start10690240,
with one small-lane compiler worker and a 6 GiB cap, and actually returned zero.
All fresh images and frozen pins were independently reviewed. Fresh native tests
ran at 18:11:17–18:11:29: actual rc0, 942/942 cases, 3,402,473 assertions, zero
skipped. Both materialization price routes and the idle oracle pass. Reviewed
driver/child identities are absent; immutable test image SHA256 is
`35f65fbd7639ca7abf83e452b97078acb019a72da17d30aee30bf56240e1aa36`.

No measured memory improvement, runtime equivalence, source adoption, profile,
or ground-truth acceptance is claimed. Next: bounded lever 0/1 candidate/order/
remap/continuation/work/cache checks, then current-PGO measurements of original
native 15 and guard-failing native 48 before another standard baseline. Serialize
the heavy build with the running source47 quality queue; preserve host guards.

Evidence is under BUILD scratch `claude-orchard/current-recovery-20261216/`:

- `plan-owned-build-d34d7ec9e84b-lazy-landsearch-dev1/`: reviewed first build,
  immutable binaries, and actual 942-case native pass.
- `plan-owned-build-d34d7ec9e84b-lazy-capacity-witness1/`: successful test-only
  build, immutable witness image, `capacity-witness.json`, and exact failing log.
- `plan-owned-build-ef4aa4f52d48-lazy-materialized-price1/`: repair launch pins,
  actual successful build/native logs, immutable images, independently verified
  `build-terminal-reviewed.json` and `native-terminal-reviewed.json`.
