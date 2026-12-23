# Windows default-on unit failure: static review

Status: **STATIC REVIEW; patch UNAPPLIED; build and runtime UNRUN.** Owner `/root/notrade_windows_failure_review`; PRIMARY owner and acknowledged backup `/root`.

CI 51295020888 on `e043a95d67f227be2b60878f647c4e1fc2580be8` built successfully, then reported 5,432 of 5,433 unit cases passing. The single failed case, `mana oracle: a drop on a line that has already won is DROP-COVERED`, returned empty verdict vectors with `MTG_ORACLE_DROP_WON` both disabled and enabled. Preserve that failure and its raw logs. This review does not turn it into a passing measurement.

## What the source establishes

1. The test at `test/unit/test_mana_oracle.cpp:2204` constructs an unstamped `Board`. `GameState::deck_has_mana_untapper` defaults to true (`src/core/GameState.h:1509`), and `RefinePayment` passes that bit as `no_trade` (`ManaOracle.cpp:4098`). Therefore the newly enabled bound reaches this fixture even though the listed board, hand, and library contain no same-phase untapper.
2. The bound's only new production behavior is returning false before candidate refinement under its guarded ceiling condition (`ManaOracle.cpp:3672–3706`). `PayRefineAfter` interprets false as retaining the native payer's existing payment (`ManaPayment.cpp:14146–14149`); true can restore and substitute another payment (`14153–14180`). It does not directly change `MTG_ORACLE_DROP_WON`, `AuditPlan`, or its classification.
3. `PlanVerdict` runs native `EngineApply` for the menu and the requested plan (`ManaOracle.cpp:8276`); `EngineReal::Full()` means both actual dropped-cast and dropped-activation sinks are empty (`6288`). `AuditPlan` reads this result (`7153`). The won-cover classifier is only reached inside `!e_full` (`7450`), after establishing a complete paying witness or appropriate alternate order (`7578`, `7763`). A won board alone must never earn `DROP-COVERED` when no cast actually dropped.
4. The complete-side payment path is separate: `TapForCostSharedCore` returns through `ScriptedPay` for the oracle-owned target before reaching `PayRefineAfter` (`ManaPayment.cpp:14716–14719`, `14761–14766`). Float-only probes are also excluded from refinement. This fixture has no draw/breakpoint continuation to create a new searched decision. Consequently there is no direct bound gate removing the oracle's ordinary scripted full-payment witness. The native-payment/drop premise is the source-supported explanation for the observed movement.
5. The fixture's explanation that greedy replicate consumed the second spell's mana is stale on its already-dead-opponent board: after a successful cast's payment and cast triggers, `ApplyPlanDirect` returns before resolution if `OpponentHasLost(state)` (`TurnSolver.cpp:88603`); the replicate resolver is later at `89576`. The live-opponent sibling test at `test_mana_oracle.cpp:1284` exercises a different path and passed this CI. It does not prove the zero-life fixture still has a drop.

**Limit of the causal claim:** CI captured verdict names, not `EngineReal::Full()`, individual payment taps, or all complete-side witness records. An empty verdict by itself is not a formal proof of native `Full()`: a partial complete-side result can also return without a classification. The source routing strongly identifies the native payment premise as the changed path, but this static-only assignment cannot certify the precise first payment, its eligibility, or exclude a cache/probe side effect. Do not report an executed native trace, a measured fix, or a new production resource-loss counterexample. Original-fixture characterization remains owed at the next runtime boundary: record `AuditLine.audited`, `engine_full`, `dropped`, `payable`, `partial`, and an actually applied native post-apply board under explicit bound 0 and 1, with all other arms restored. Preserve the original immutable Slivers fixture and record hand contents/physical identities, cast count, both actual drop sinks, terminal/life state, and payment traces including bound eligibility and chosen taps. Only that evidence can close the precise native-versus-complete-side causal distinction.

## Recommended fixture correction

Use the existing controlled historical EDF over-tap from the earlier viewer line-check test. `Edf3000T4()` provides Conservatory, Mariposa Military Base with Fertile Ground, and Shivan Gorge. Explicitly disable its historical payment repairs (`PAY_SHRINK`, `PREPAY_COLOURS`, `PAY_REFINE`, `LINE_KEEP_CRIT`) so the engine drops Eldrazi Displacer after attempting Training Grounds, while a different payment of the same order pays both. This is an intentional checker fixture, not a claim that the current live payer should retain that defect.

The proposed patch requires all prerequisites before either verdict assertion: the actual native drop named by `AuditLine`, a complete same-order oracle payment with no partial result, and a separately applied board that still has the lost opponent and exactly one cast. It then requires exactly `APPLY-DROP` with `DROP_WON=0` and exactly `DROP-COVERED` with `DROP_WON=1`. Empty vectors, partial searches, different dropped cards, and missing payment witnesses fail. It checks default/unset and both explicit no-trade arms; since refinement is deliberately disabled, those checks establish classifier isolation and cannot validate no-trade quality. RAII restores the complete heuristic arm and clears the payment memo; `OracleEnvPin` restores the classifier's per-call environment value.

A smaller alternative is to keep the Slivers fixture and explicitly pin `heurarm::PAY_REFINE_NOTRADE_BOUND=0` with RAII. That is valid only if the test is explicitly documented as a historical controlled-drop classifier test and its native-drop/payable/won premises are asserted. It is inferior as a diagnosis because its zero-life replicate story is already inaccurate and it preserves an accidental payer dependency. Changing the environment via `OracleEnvPin` alone is **not** a valid no-trade override: `NotradeBoundOn()` caches the environment in a function-local static. The per-thread `heurarm::t_arm` slot is the supported per-call test lever.

Do not weaken the old checks to accept an empty verdict, manufacture a drop by deleting a card, or alter the production guard to satisfy this classifier fixture. Do not flip `deck_has_mana_untapper` merely to obtain a desired verdict; a correct deck stamp is a separate factual claim and also changes refinement acceptance.

## Proposed patch and follow-up

`controlled-won-drop.UNAPPLIED.patch` changes only `test/unit/test_mana_oracle.cpp`. SHA256: `5f644bd12011a9b654962f238f7133499a4b4173951b6693e76d2dcf6ffbc41e`. `git apply --check` returned actual exit 0. `git diff --numstat -- src test scripts` was empty. No source/test/scripts file was edited; no binary, build, engine, or unit was run. `PINS.json` records exact inputs and the raw CI log hash.

After ROOT reviews and chooses a safe PRIMARY boundary, characterize the original negative first, then apply the patch if its premises hold. Build only through the official script, using the existing admission/lock and no overlapping timed engine run:

```sh
MTG_BUILD_JOBS=1 MTG_BUILD_STAGED=1 ./build.sh release -- --target mtg-test
build/Release/mtg-test --test-case='mana oracle: a drop on a line that has already won is DROP-COVERED'
build/Release/mtg-test --test-case='mana oracle:*'
build/Release/mtg-test
```

Also run fresh-process explicit no-trade ON/life-guard ON and OFF/life-guard ON focused/full controls as ROOT's source-bound Linux plan specifies; retain actual exit codes and nonzero doctest/assertion counts. Watch a new Windows CI run after publishing the reviewed test change. A failing premise requires diagnosis, not dropping the premise. PRIVATE cost source and all running cost/baseline inputs remain frozen.
