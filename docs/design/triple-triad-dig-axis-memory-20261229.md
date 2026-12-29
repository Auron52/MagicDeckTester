# Triple Triad gi67: dig-axis allocation evidence, 2026-12-29

The isolated gi67 diagnostic reproduced the memory spike with a fresh AI. Sampled live allocations identify eager dig-axis materialization and copied candidate storage as the dominant allocation path. This is a failed diagnostic with useful heap evidence; it supplies no baseline, profile, completed-game, or gameplay-quality credit.

## Identity and closure

- Production source tree: `4e60c49202a12901a51f7b82d4be8912ef720cee` in `.claude/worktrees/decks-linear-20261229-codex` (W).
- Diagnostic binary: `build/wt/triple-gi67-diagnostic-20261229-codex/Release/mtg-triple-gi67-diagnostic`, SHA256 `d44569326190beec3fa25e06bd5019dc92fbe79487af9c3d7da491334517aee0`.
- Runtime scope (D): `build/scratch/codex-triple-gi67-diagnostic-20261229/`. Its `ROOT-CLOSURE.json` SHA256 is `efe2fb37e300407d5b276b82cccdb9a085fb78766529c3ad4cc827db22b78644`.
- Offline analysis scope (A): `build/scratch/codex-triple-gi67-heap-review-curses-20261229/`. Sealed `RECEIPT.json` SHA256: `c8db416a7ecc666bfd1d95dad88328d5b408f5c25809b70fecc2e7f0e4c1880e`. It pins inputs, reports, typed stacks, symbol mapping, disassembly and inspection scripts.

The harness uses the original deck, fresh default TwoDrop profile, worker-thread AI at depth 5/budget 20, `SetupGame(seed23261297, gi67)`, and `RunGame(T8)`, without opponent spawns or profile sidecars. It imports the existing PGO core; only the harness was compiled and linked. The imported archive/object inventory was recorded at preparation time: it is not a retrospective hash attestation of the original bootstrap build.

ROOT's runtime closed at 13:07:08 UTC with typed `DONE.returncode=125`. The external guard observed owned RSS **8,406,004 KiB**, owned swap0, MemAvailable 8,062,624 KiB and host swap growth 18,580 KiB. The abort was the owned 8 GiB RSS limit. Four threshold dumps survived; there is no normal final heap. Runner 1661485, child 1661486 and guard 1661487 were verified closed. The original A5 analyzer failure remains a separate preserved failure.

## Four live-allocation snapshots

All values below are bytes. “Live total” is the sum of successful typed collapsed profile weights. The Action column includes copy construction and copy assignment; the Plan column includes backing-array reserve, range insertion and emplacement. These are flat allocation categories and can be added without cumulative-stack double counting.

| Dump tag | Observer RSS at dump | Estimated live total | Action copies | Plan backing arrays |
| --- | ---: | ---: | ---: | ---: |
| 1 GiB | 1,088,098,304 | 1,100,190,794 | 778,317,445 | 217,156,196 |
| 2 GiB | 2,321,186,816 | 2,366,641,519 | 1,802,510,407 | 454,134,360 |
| 4 GiB | 4,316,921,856 | 4,031,053,404 | 3,072,642,656 | 840,010,328 |
| 6 GiB | 6,586,097,664 | 7,308,113,847 | 4,555,626,282 | 2,618,395,224 |

At 6 GiB, those two categories total **7,174,021,506 bytes (98.17%)**. Full demangled stacks distinguish `vector<Action>` from other template instantiations: Action copy construction contributes 2,283,598,743 bytes and copy assignment 2,272,027,539. Plan range insertion contributes 1,140,850,688, emplacement 939,524,096, and reserve 538,020,440. Short text output merges some constructor names; its 6 GiB constructor aggregate2,289,904,523 must not all be called Action storage.

The 6 GiB cumulative report attributes 7,195,939,956 bytes (98.5%) to `AppendSubdecisionAxes`/`PbAxesAndTwins`,3,156,976,057 (43.2%) to `AppendDigSiblings`, and2,808,898,451 (38.4%) to `PbLazyMaterialize`. These cumulative values overlap and must not be summed.

## Typed stack and exact call-site proof

In frozen W `src/ai/TurnSolver.cpp`:

- `PbLazyLayout::Synth` at 6202 assigns `out = protos[f]` at 6207 before editing the clone.
- `PbLazyMaterialize` at 6325 reserves the full real-plus-virtual list at 6349, synthesizes/copies entries at 6361–6367, then swaps the list and retires the layout.
- `AppendDigSiblings` at 116835 copies each covered Plan at 116841 and appends its allowed dig-choice siblings.
- `AppendSubdecisionAxes` remaps recorded indices and calls materialization through `axes_materialize` at 118811. The dig axis calls it at **123739**, before accumulating siblings and inserting them into `all` at 123758.
- `PbAxesAndTwins` at 129523 runs the axes before the later Triple/PW storage compaction. That later compaction cannot prevent this earlier eager expansion.

The sampled materialization stacks contain `PbLazyMaterialize` offsets0xa0ac6a/0xa0acf4, optionally `PbLazyLayout::Synth`0xa0b3aa, the axes lambda 0xa0ab3f, and the enclosing axes caller 0x4a32c6. Independent ELF symbol/heap-map arithmetic and disassembly resolve that enclosing call specifically to the dig barrier: instruction 0x4a32ad increments `pblazycands::g_dig_barrier`; 0x4a32b6 loads line argument `0x1e35b` (**123739**); 0x4a32c2 calls the materialization lambda. This is stronger evidence than a generic materialization symbol alone.

The 2 GiB soft memory budget prices caches; it does not bound these transient candidate vectors and their Action payloads. The fresh-worker reproduction shows retained allocations from preceding analyzer games are not necessary for this spike. It does not reproduce their complete allocation history.

## Inspection and limits

Offline inspection used one small-lane slot on CPU21, without running the engine:

```sh
/usr/bin/jeprof --text --show_bytes "$binary" "$heap"
/usr/bin/jeprof --text --show_bytes --cum "$binary" "$heap"
/usr/bin/jeprof --collapsed --show_bytes "$binary" "$heap"
nm -anC "$binary"
objdump -d --start-address=0x4a32a0 --stop-address=0x4a32dc "$binary"
```

A/`INPUTS.json` binds the absolute binary and four heap paths; A/`DONE` records eight successful text reports. Typed exports and `typed-comparison.json` provide the table. The optional local `--raw` export failed as unsupported by this jeprof; its incomplete output/error remain preserved and are excluded from successful evidence.

Jemalloc uses 1 MiB sampling (`lg_prof_sample20`). Live-byte estimates can exceed RSS; threshold names are not exact dump-time RSS. Text and collapsed totals differ by 18–21 bytes through per-stack rounding. PGO/LTO lacks DWARF source lines and folds inline/clone frames; full typed symbols and the call-site disassembly support the source attribution together. Sampling and the observational thread add overhead, so this is not an exact unprofiled RSS/timing measurement. Exact fan counts, triggering card identity and live Plan counts were not recorded.

The supported repair direction is a **lossless lazy dig representation** preserving every searched candidate, candidate order, dig groups, end-of-axes marks and cache-priced capacities. This note implements no repair and does not justify removing legal branches, disabling ordering, changing the workload, or retrying the baseline.
