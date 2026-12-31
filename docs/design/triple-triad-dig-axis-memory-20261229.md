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

The supported repair direction is a **lossless lazy dig representation** preserving every searched candidate, candidate order, dig groups, end-of-axes marks and materialized copy capacities. The stored-cache pricing decision is recorded below. This note implements no repair and does not justify removing legal branches, disabling ordering, changing the workload, or retrying the baseline.

## Fan-kind discriminator and engineering decision, 13:26 UTC

ROOT ran one additional bounded diagnostic in `build/scratch/codex-triple-gi67-kindtrace-20261229/` with the same source, binary, workload and resource guard. The only environment addition was the existing print-only `MTG_PB_LAZY_MAT_TRACE=1`; all three source read sites were reviewed. Release SHA256 `07e610473b37b6b792882e37f5484c129038ceb60c723e4cbd738ac69bedd02e` binds this scope. It again failed the owned 8 GiB cap at13:23:43 UTC: RSS8,496,032KiB, swap0, available8,073,460KiB and PSI0. Native24767/cell1671 collected exit1 and all exact runtime identities closed. Closure receipt `c4915b536092fffe181f582e1bbcbb2a289b3e85d735dbb64174135a9c4baca5` seals18 payloads in place.

All nine observed materializations were at line123739. The final, largest row was:

```text
[pb-lazy-mat] line 123739 lazy=598617 real=4698 fans(kind=fans/entries): k5=2298/598617
```

An earlier mixed row had real376 and lazy26,872: k0 put-back140fans/18,254entries plus k5 cast-trigger60fans/8,618entries. The other seven rows were k5 only. This establishes the implicated large fan as cast-trigger target storage; it does not imply all future axes or decks have that kind.

ROOT authorized a flat k5 dig overlay in isolated `.claude/worktrees/triple-dig-lazy-20261229-codex`, branch `codex/triple-dig-lazy-20261229`, starting from d889366f31270b7b970bc497571b7704e0e7b3bc/source4e60. Triple owns implementation; Curses independently reviews and prepares isolated build/test targets; ROOT owns runtime and integration. Covered unsupported kinds and later consumers must retain complete eager fallback. No candidate, target, legal choice, order or provider permission may be removed. Group identities, later-clone marking, materialized capacities, selection/remaps and mixed-list parity remain hard gates.

The engineering choice deliberately permits changed **stored cache admission**, with every new retained allocation charged under the existing accounting convention. The smaller representation must not be described as unchanged pricing, units or gameplay. Existing post-axes compaction does not universally reproduce the old storage: Triple lacks PW's generic compaction hook, and the later shell comparator retains target/dig pins. Recreating the entire historical storage evolution is outside this first patch. Required held-out quality, canonical cost and recovery gates must measure the admission effect before adoption; memory improvement alone is insufficient. An isolating `MTG_PB_LAZY_DIG=0` retains the old path for comparison, with no cache-cap increase. The implementation and all runtime validation are still pending.

Detailed proposal: `codex-triple-lazy-dig-repair-proposal-20261229/PROPOSAL.md` SHA256 `bf1ef9b7a791fe71556c73eb3833852d504e9caf4d3cf4ea119a6b3ca875c2f0`; practical engineering addendum `engineering/RECOMMENDATION.md` SHA256 `12e955d195dc5d795399c91b22cbaee139176c14ecd652f92ed1d9c69073c672`. Independent source review receipt: `codex-triple-lazy-dig-independent-review-curses-20261229/RECEIPT.json` SHA256 `ab9b46175fdbaa296420198a15fa2167b3c4f235e997f0bd9ce0bef46269d727`. These are preparation evidence, not implementation or adoption verdicts.

## Current-source verification, 14:15 UTC

Frozen candidate a75b10d8973055a3430c6c62a6c6e483e168a4b1/source0d6c14dbd35a52cd8d9d2bf0deb8296eafb9bc95 is preserved on origin/codex/triple-dig-lazy-20261229. The canonical full-source Release build and focused tests passed: default168 cases/14,069 assertions; separate MTG_PB_LAZY_DIG=0 arm5/1,287; separate MTG_DIG_SEARCHED_CHOICE=0 arm4/4,185. Their sealed ROOT-CLOSURE receipts live under the corresponding codex-triple-dig-lazy-unit scratch directories. These are representation/API checks, not held-out gameplay-quality proof.

The first patched-source gi67 diagnostic is running under release178fc68a30fa1d451597ac738cad8de5062e0cc87e660b2309525e51b298698d in codex-triple-gi67-lazy-dig-20261229; all521input/5recipe pins and closed units were independently rehashed before launch. It uses the same logical seed/gi/depth/budget/horizon/default profile, a newly built canonical Release core, and the existing eight-GiB guard. Timing is not comparable to the prior PGO diagnostic. No result, baseline, profile or adoption credit exists yet.

Independent post-repair transition review identified a missing gate in the existing prepared10,050-game quality/cost pool: its Triple fixed/castOff/tutorOff/topOff/discardOff/bottomOff/oldPlay arms do not include MTG_PB_LAZY_DIG=0. Preserve that immutable recipe and add an explicitly reviewed paired lazy-on/off component in the single shared pool (or review a complete revised inventory) before release. Fixed final apparatus, matched seed/game index/horizon, per-game slower-case classification/recovery and per-deck net<=0 remain required. The old path's measured memory hazard must remain guarded; do not silently drop failed games or call an incomplete comparison a pass.

## First patched replay closed; remaining string-capacity fallback

The a75/source0d6c diagnostic closed normally with win_turn7; native39624/cell1776 collected0. Command and guard both returned0, all exact owned identities were absent, and all521input pins still matched at closure. ROOT-CLOSURE SHA17a30057ecae49dab73e9e3d02386c40fb267346736aa0e7e61ae70ed4eaa3ab seals28payloads and was independently rehashed. Peak owned RSS+swap was7,314,500KiB, minimum host available14,151,960KiB, ownswap0. Normal final and1/2/4/6GiB sampled heaps survive. This proves this particular new-source diagnostic finished under the guard; different stored admission may alter the line, so it does not prove identical upstream states or gameplay neutrality.

Six large refused layouts contained110102,170852,198773,319093,185766 and206250 virtual entries. Every refusal was k5 fan0, land Wooded Foothills/fetch Breeding Pool, capacities source16/15/15/3/0, fresh30/15/15/3/0, copy16/15/15/3/0 (land/fetch/face/actions/breakpoint-actions). The remaining eager fallback is therefore concretely string-capacity-only at those observed checks. ROOT authorized a narrow exact-shell follow-up before full baselines. It must preserve live/in-place capacity30 and corresponding by-value/cache-copy16 contracts, charge actual retained storage, and retain fallback for unsupported/non-string differences. Proposal941c08df5f9f900fa99640bfa9e11a68388cbc718c90c5a27b434b973cf2a70e is still preparation evidence until independently reviewed, built and tested.
