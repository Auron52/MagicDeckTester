# Check of runner_main.md

Read against the snapshot; nothing was run. All 14 findings checked. None is refuted outright. Seven need corrections;
the ones that would cause harm if followed as written are in items 7, 8 and 5.

| id | Verdict | Short reason |
|---|---|---|
| 1 | confirmed | wrong prefix, whole directory is one group |
| 2 | corrected | real, but its one named user already verified its games |
| 3 | confirmed | plus one legacy key to allow; the open question about `mana_clean.py` is settled |
| 4 | corrected | fix must also wake workers parked in `Pool::Take` |
| 5 | corrected | counts right; inheritance disturbs hand-packed `GameState` padding; wrong citation |
| 6 | confirmed | |
| 7 | corrected | two deletions incomplete as listed; EDF is closed by the USER, not owed a sweep |
| 8 | corrected | recommended slow-game rule reverses a user-directed decision |
| 9 | confirmed | |
| 10 | confirmed | |
| 11 | corrected | table needs a predicate per rule, not a mode column |
| 12 | confirmed | |
| 13 | corrected | partly in first review (providers 9); limit it to provider-scoped rules |
| 14 | confirmed | |

## 1. Confirmed
- `GoldFishRunner.cpp:1172` needs `run_`; `MakeRunId` (`:1149`) gives `<date>_<time>_<seed>` and `:1398` writes that name. All files share the
  key `""`, and the inner loop at `:1188` has no size test, so above 500 MB everything directly in the directory goes.
- Narrowing: only `GoldFishRunner::Run` calls it. `--claude-play --log-dir` (viewer saves, reference tools) returns earlier in `main()`, so
  `references/` is NOT exposed. Subdirectories are safe (`directory_iterator`, regular files only).
- `repro_d0.sh` is weak evidence: one game per own directory, nowhere near 500 MB. A long logged run losing its own logs is the likely case.

## 2. Corrected: value medium, not high
- The code reading is right: `:1293` overwrites a supplied map with the deck-local one; `SetupGame` `:3014-3021` forbids that.
- Only `StableShuffle` reshuffles (`SpellEffects.h:3395, 3409`) key on `m_number`. Mulligan reshuffles are positional (`AIEngine.cpp:1626-1709`), so opening hands do not move.
- Only one script sets `MTG_DECK_NUMBERING` (`mw_libation_logs.sh`). All others use the per-job `deck_numbering` key. That script's output is checked per game against
  the screen (`mw_libation_classify.py:129` excludes mismatches), and `docs/design/analysis-libation-vs-anger-oracle.md:36` records that the reproduction matched every win turn.
  So "those logs may show other games" did not happen there. It is a trap for a future deck that reshuffles.
- The same change must stay consistent with `MTG_LEGACY_UNNUMBERED` (item 7): with that flag, `:1293` is the only numbering. Remove both together.

## 3. Confirmed
- `ParseJob` (`BatchRunner.cpp:815-1135`): I count 83 key names, no unknown-key check.
- `mana_clean.py`: resolved. `key`, `deck_sha`, `chunk`, `est_ms_per_game` belong to its plan file (`:397-400`). The jobs it sends (`:408-409`) hold only known keys.
- One known-dead key is tolerated ON PURPOSE: `lookahead_bottoming` (`BatchRunner.cpp:1025`). `test/fd_quick_ab.sh:38` and `test/fd_overnight_ab.sh:37` still write it, and the
  example in `test/lib/harness.sh:218` and `docs/design/batch-runner.md:48` teach it. Clean those in the same change, or allow the key.
- My scan of literal dictionaries in scripts/ and test/ found no other extra key reaching the engine; dictionaries extended later in code are not covered.

## 4. Corrected
- No `try`/`catch` in either runner: confirmed. An uncaught worker exception terminates the process.
- "Without naming the job" is right, but libstdc++'s terminate handler normally prints the exception text, which names the card in the guard cases. The loss is the job/game and the other results.
- The proposed "record it, stop taking work, join" can HANG. Idle workers wait on a condition variable while items are parked (`Pool::Take`, `:1996-2000`) and are woken only by
  `OnFinished`. The handler needs a pool-level stop flag tested in `Take` plus `notify_all`. Finished partial results should be kept for `--resume`.
- Profile loads on a cache miss: every job's profile was already loaded once in `ParseJob`, so this needs eviction followed by a file change.
- Part (a) alone (guards at parse time) is small, safe and covers the deck guards.

## 5. Corrected (still worthwhile)
- Recounted: 133 fields stamped, 117 merged; the three flags named are the only presence flags missing. The three carrier cards and their absence from `OpponentDeck*` also check out.
- **Risk missed:** `GameState` layout is packed by hand. `GameState.h:706-726` and others place `deck_has_*` bools in padding because one more bool elsewhere cost 8 bytes
  (measured). Moving 133 fields to a base class rearranges all of that and may change the size of the most copied object. Require unchanged
  `sizeof(GameState)` and a units-and-ms comparison. Safer first step: leave the fields where they are and use member pointers in the table; that gives the one-loop fill and merge.
- Defaults differ: many flags default TRUE for unstamped states ("only err true"). The table must keep each default.
- Seed-dependent stamps: confirmed for cost reducer and spell tax (`:2686`, `:2709`).
- Citation: `ExhaustiveKeep.cpp:844` is the 64-game play-digest battery. The per-rollout call is `:3198`. The claim itself holds.

## 6. Confirmed
Flag, three functions and dispatch have no other reference in the snapshot; the one document hit (`clairvoyant-reference-shortfalls.md:433`) is about `--trace`. `--trace` has its own route in the ordinary path.

## 7. Corrected
- **`MTG_LEGACY_SHROUD`:** there are FIVE reads, not four. Missing: `TurnSolver.cpp:3751` (`s_legacy_shroud`), used at 12 sites (`:23800, 25065, 25104, 31021, 53508, 56569, 56723, 57235, 57463,
  59152, 93504, 105783`). Deleting the four listed would leave the search honouring the flag while the executor and viewer do not, breaking lockstep under it. Delete all five and the comments
  (`CardDatabase.h:2144`, `SpellEffects.h:7835`, `TurnSolver.cpp:3746, 23788`).
- **`MTG_PUTBACK_PRICE_LOG`:** the flag and print can go. The accessor cannot: `test/unit/test_brainstorm.cpp:529, 532` calls `TurnSolver::PutBackPriceCharged()`. Smoke would not catch the break (it does not compile unit tests).
- **`MTG_EDF_M2`:** not "still owed" a sweep. `docs/design/analysis-Eldrazi Displacer Flicker.md` ("USER directive: no searched second main", 2026-09-08) records that the USER closed the route:
  "we don't have extra mains to search"; the A/B was cancelled and the lever kept as measurement-only, "never to be adopted". The code comment ("DEFAULT OFF until the sweep") is stale. Move it to deletable.
- **`MTG_AL_SINGLE_MAIN`** (not traced by the author): `docs/design/antilife-main-phase-split.md:32, 94` calls it a measured rejection, but lists "delete or keep as instruments" as an open USER decision.
- **`MTG_PD_SECOND_MAIN`, `MTG_PD_ALL_M2`, `MTG_SL_SECOND_MAIN`:** correct not to delete. Already put to the USER as Q13 and Q77 in `cast-order-review-2026-10-14.md:559, 653`. PD is not ready: Q13 needs an end-of-main-2 pain sweep built and a re-measure first.
- `MTG_CIPHER_M2_PER_TURN` and `MTG_NIV_SECOND_MAIN` default ON (`:376`, `:359`); they are live rules, not candidates.
- `MTG_UTVARA_M2`, `MTG_LEGACY_UNNUMBERED`, `--timeout-ms`, duplicated comment: confirmed. For `--timeout-ms` also fix the usage text and the comment in `SearchBudget.h:21`.

## 8. Corrected
- The two loops and the divergences are real.
- **Do not adopt "the batch rule" for `MTG_SLOW_GAME_MS`.** `docs/design/keepgen-no-off-switches.md` (goal marked user-directed) says slow games must be reported in every situation, with no off option, and decision 3 applies that to the
  goldfish runner by name: "no rollout path anywhere may run with slow reporting off". The clamp is deliberate; batch is the outlier. CLAUDE.md documents the batch off switch, so two user-level texts conflict.
  Report it to the USER or leave the difference; do not settle it inside a refactor.
- `test/deck_scope_audit.py:84` passes `MTG_SLOW_GAME_MS=0` to a batch run, so removing the batch off switch needs a look there.
- The clamp also caps the threshold at 30 s in the single run; scripts that set 1 or 5000 are fine under either rule.

## 9. Confirmed
Repeated finish block and the double row condemnation are as described. The two condemnation messages differ ("after N games at a MEDIAN" against "at a running MEDIAN (in-flight included)"): keep both texts if anything parses them.
`MTG_BATCH_STATE_DUMP`: prefer the function over deletion. `docs/design/batch-pool-contamination.md:99` names it as the instrument to use if the fault returns.

## 10. Confirmed
53 lines with `exit(70)` recounted. The chooser helper itself is viewer 12 in the first review; the file split is new. Not checked: which file-local statics the writers and the harness share (the move must not duplicate them).

## 11. Corrected
- 16 flags, 31 parameters, 21 defaults: confirmed. Stamping one key per rule is noted in viewer 10; the table is new.
- The checker's logic is not a key list with a mode. `fetch_on_play` is tested only when `fetch_activation` is present; `opponent_land_entry` only when `opponent_land_model` is; two rules read the diagnostic variable `VPC_FREE_TURN_DIAG`;
  the Orchard rule is a retry (`viewer_protocol_check.py:581-616`). The stamps have matching conditions. Each row needs a "requires key" field and the special cases stay in Python.
- Put viewer 10's format number in the same change, so later rules need no new flag.
- `scripts/ref_bench.py` also names legacy flags; include it.

## 12. Confirmed
`std::stoi` trailing text and the missing usage entries are as stated. The batch parser drops a second unknown argument silently, and a value flag without its value becomes the manifest path.

## 13. Corrected
- 12 levers and four casts: confirmed. A `UsesSecondMain(deck)` hook is already proposed in the first review (providers 9), so only the helper, the scan consolidation and the comment move are new.
- Limit the move to the four provider-scoped rules. The others are keyed to card parameters on purpose, so that any deck holding the card gets its main 2 (the Browbeat and Vampires comments, `:60-140`). In a provider they would be lost for
  every other deck, and lines would become unfindable: a play change, not a move.

## 14. Confirmed
`RunScenario` attaches the eval and value sidecars only (`main.cpp:12153-12154`). `KeepTable.h` describes the seekable table; its launch cost in play mode was not measured by either of us.

## Not checked
The bodies of the JSON writers, the per-row zone list in item 5 beyond the three examples named, and line totals in the opening table.
