# Exact-target native work replay — authored, runtime UNRUN

ROOT owns this recipe. It implements the first experiment from `../cantrips-copy-native-work-review-20261223/`: fresh-process old A0, new B0, old A1, new B1, each with the two physical targets2064/gi62 and2204/gi202. The current fixed1700 cost continues unchanged. No stage has been prepared and no diagnostic engine/build/sampler has run.

The preparer requires both complete strict cost qualifications and the full1700 mismatch comparator's actual normal exit1. It rechecks the entire mismatch list and completed output pins before selecting these two reviewed targets. Additional later mismatches remain in the complete report and still need diagnosis; selecting these two does not dispose of them. The old/new executable, data, defaults, profile and full runtime library closure are copied from their respective immutable completed cost stages. No current-source or PGO stamp is reused to certify a different source.

The runner uses the staged loader with its complete pinned closure, unchanged1111 policy, depth omission resolving to5, budget20, maxturn8, stack64MiB, affinity32, default cache caps and exactly2 actual workers. Two workers are intentional fresh-process determinism diagnostics, not performance evidence. Renamed jobs preserve physical RNG/global identity but reconstruct their engines and do not recreate the original native32 worker history.

After the full cost comparison and native mismatch report, prepare four separate destinations by invoking:

```
python3 prepare-native-work-replay.py FULL1700_REPORT ACTUAL_COMPARATOR_EXIT old 0 DEST_A0
python3 prepare-native-work-replay.py FULL1700_REPORT ACTUAL_COMPARATOR_EXIT new 0 DEST_B0
python3 prepare-native-work-replay.py FULL1700_REPORT ACTUAL_COMPARATOR_EXIT old 1 DEST_A1
python3 prepare-native-work-replay.py FULL1700_REPORT ACTUAL_COMPARATOR_EXIT new 1 DEST_B1
```

ROOT must inspect the final mismatch list, independently review/pin the recipe, obtain fresh resource and small-lane admission, capture the actual lane-wrapper and host PIDs, arm/verify a completion waiter and a separate recurring2h timer, and only then issue ROOT_GO for each process. Use `scripts/box_lane.sh --slots 2 --cap-gb 3` and preserve affinity32. The staged runner checks the64MiB soft/hard stack. Run these four processes serially; do not run any beside the current timed cohort. Existing ROOT ownership timer and same-type backup remain required. A stage is single-use and all output writes are exclusive.

Invoke the copied staged `run-native-work-replay.py STAGE ADMISSION`; it waits for monitored ROOT_GO before loader/engine execution. Capture actual outer and separate timer normal exits in `launcher-exit.json` and `ROOT_2H_EXIT.json`, respectively, with actual process IDs and stage SHA. Only then run the staged `qualify-native-work-replay.py STAGE --admission-input ADMISSION` and retain its actual normal process receipt. Qualification checks complete saved/streamed WT/digest/units, effective settings, aggregates, worker geometry, pinned closure and all normal process exits. Differences from native32 are saved in qualified.json rather than normalized or discarded.

Finally invoke `compare-native-work-replays.py OUTPUT --replay A0 A0_QUALIFIER_EXIT --replay B0 B0_QUALIFIER_EXIT --replay A1 A1_QUALIFIER_EXIT --replay B1 B1_QUALIFIER_EXIT`. A/A instability exits1 and retains all deltas. Stable A/A exits0 with every A/B and original-native32 delta retained; it does not identify a cause or admit adoption. Any turn/digest change escalates to gameplay/finite-budget analysis. Conditional original-job history and charge-localization controls remain in the read-only plan; no instrumented seam or production fix is implemented here.

`STATIC-CHECK.json` records syntax and three pure synthetic comparison checks only. Independent static review passed for the original four script hashes. ROOT then added recommendationsR1/R2 (explicit repeat input/binary equality and exact effective-source assertion), reviewed the assertion-only delta, and repeated syntax/three pure comparison checks; see STATIC-CHECK-v2.json. The original reviewed receipt is preserved. Native runtime and all staging remain UNRUN.
