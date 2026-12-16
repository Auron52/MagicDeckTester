# Early model refusal does not repair Hydras; Cyclone saving is local

2026-12-16. A default-off, comparison-only `MTG_AUGMENT_WALK_CUT=1` probe
skips an A-widened selection before the odometer charge when A's optimistic
resource prefilter proves it cannot pay. Source commit `fc1581ced` on
`wip/mana-proto-a-walk-cut-20261216` is based on the exact published
alpha-1.26/Bloom source `6385e446b` (`src` tree `db5b06c86ba40786de0cadf1bd2b15f2a6492774`).
The probe's `src` tree is `7009b7837ff806474b5868bf9e61ed86367ac286`;
its optimized Release binary SHA-256 is
`39089ece04312c607406597d8e9ca4d35e528864b5188a221c1b48758af40304`.
The flag stays **off** on the main prototype branch.

Both arms used that same binary, exact published job manifests, one thread
under `box_lane`, and the fresh block's process flags: `MTG_BP_DEV_SEQ_ALL=1`,
`MTG_DVS_DEFER_DEPTH_GUARD=1`, `MTG_AUGMENT_HASTE_SPLIT=1`,
`MTG_EDF_EMPTY_M2_MIRROR=1`, `MTG_DRAGONSTORM_T1_BLOOM_FRONT=1`,
`MTG_LA_START_ALPHA_PCT=126`, `MTG_FD_ORACLE=1`, `MTG_DUMP_UNITS=1`.
Only `MTG_AUGMENT_WALK_CUT` differed. Hydras also used print-only
`MTG_BP_WAVE_PROBE=1` and `MTG_TURN_CENSUS=<arm>/census.csv`.

| Sample | Flag off CPU | Flag on CPU | Change | Raw win/digest/units |
|---|---:|---:|---:|---|
| Hydras 1541284 | 2,149 ms | 2,192 ms | +2.0% | exact T7, 77,389 units |
| Cyclone ten seeds, off then on | 21,943 ms | 20,759 ms | −5.40% | all ten exact |
| Cyclone ten seeds, on then off | 21,724 ms | 20,838 ms | −4.08% | all ten exact |
| Gods ten seeds | 30,663 ms | 30,702 ms | +0.13% | all ten exact |
| Blood Sun ten seeds | 61,549 ms | 62,445 ms | +1.46% | all ten exact |

All 60 Gods, Blood Sun and first Cyclone raw `.wins`/`.units` files across
flag off/on exactly match the published matched-profile archive. The second
Cyclone pair also matches its first pair. No arm logged an FD divergence.
These are small Release samples, **not** a PGO population CPU forecast.

In Hydras, turn-six odometer entries fall 25,202→19,534, but emitted plans
stay 2,439, enumeration charge stays 11,109 units, and breakpoint-wave
work stays 208 units. Win turn, aggregate digest and total units remain
exactly the published A result: T7, `5fd39a5667e61cd5`, 77,389. The
existing no-plan credit already removes the charge for skipped empty
selections. The wider selections that emit plans still displace the Nissa
wave. Thus this probe **does not close Hydras**.

Cyclone has a repeatable local CPU saving, but Gods is flat and Blood Sun
slows slightly. The cut is not a demonstrated block-wide cost solution,
and its safety across all decks and unlimited search has not been tested.
Do not integrate or adopt this general rule from these samples. The
December 22 quality and cost gate remains open; adoption is **HOLD**.

`runs.tar.gz` contains the exact manifests, all per-game rows, complete
batch stdout/stderr and Hydras census files. Run `python3 verify.py` here,
then `sha256sum -c SHA256SUMS`.
