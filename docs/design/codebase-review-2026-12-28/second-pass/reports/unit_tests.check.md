# Check of unit_tests.md

All 14 items were re-read against the snapshot. Nothing was built or run. Counts below are my own scripts, not the reviewer's.
**No finding is refuted.** Nine are confirmed; five (1, 4, 5, 6, 7) stand with the corrections below.
Items 5, 6 and 7 must not be acted on as written.

## Corrections that change what to do

### unit_tests-5: keep the 90-second test; shorten it only
- Confirmed: 90.1 of 363.2 CPU-seconds in the 2026-12-05 log, 24 rollouts, `compared == 12`.
- **Wrong:** "The test above it already checks the property that makes this true", so the test can go with the lever.
  `docs/design/analysis-Accomplished Alchemist.md:482-491` records that this lever moved a real game (s70001 d5 gi23, T8 to T7).
  Trial values depend on trial order, through history shared between trials. The doc calls the lever "same bottoms GIVEN the trial
  values, not byte-identical in general".
- The test at line 57 checks only the priority-order half. The 90-second test is the only unit test of the other half.
- The same doc lists that dependence as an open point for the USER (line 515), so the lever is not "settled".
- **Do:** two seeds instead of six, `compared == 4`. Do not delete the test or the old path without the USER.

### unit_tests-7: do not write a "different R is refused" case
- Confirmed: no unit test includes or names the generator, batch runner, trainer or memory budget (six files, 13,673 lines).
- **Wrong:** R is listed among the fields that refuse a resume. Since a USER ruling of 2026-10-19 it is not one
  (`ExhaustiveKeep.cpp:4147-4163`): a journal with another R **carries every rollout**. A test written from the report would pin the
  reverse of the ruling. The case to write is "R differs: resumes and keeps the counts".
- Fields that do refuse: `bucket_fp`, `deck_fp`, `seed_base`, `K`, `max_mull`, `equiv_seed`, then play identity, then rollout depth
  and budget. The code already names each field that differs, so the extraction is smaller than described.
- "An unknown flag name must be an error" is already true (`BatchRunner.cpp:981-986` throws). Only a test is missing.

### unit_tests-6: limits on the deletable part
- Confirmed: the 11 Alchemist cases (I count 514 lines), and that the USER adopted V2 on 2026-11-19, which overrides those levers.
  The first review's README also calls the old order switch a deletion candidate.
- Do not delete the helper block at 3452 whole. It also holds `SortedCastsAa` and `CastActAa`, and the V2 test uses `SortedCastsAa`
  at 4423 and 4425. `FlexArmsAa` (4177), used by the V2 tests, names two of the old slots and needs an edit.
- Three of the 11 (3621, 3744, 4046) also check that the *generic* order realises a line in both worlds. If `V2=0` stays, keep
  those generic halves, not just one tier case.
- 4236 tests the exact walk that V2 uses (`AaWeatherFlexActive`, `DecisionProviders.cpp:69881`). Keep it.
- **Snow scry is overstated.** Three of the 8 cases (129, 172, 188) test the adopted USER rule. Only 98, 110 and 119 are purely the older
  variants, about 30 lines; 91 and 181 are controls. `snow-scry.md` says the variants "remain as measurement levers".
- Counts of default-off slots: I get 317 of 1,229, with 50 more whose default my script could not read; the report says 326. Consistent.

### unit_tests-1: one more silent test, and what the second run will not cover
- (a) Confirmed. My comparison of every `EnvOn` default in `test/unit` with `src` also finds exactly these three mismatches. The old log shows
  6, 4 and 4 microseconds.
- (b) Confirmed: exactly these 18 cases exit when human play is off, and 8 are in the regression program.
- (c) Confirmed: diagnostic, default off, "not adopted". The doc says the bound "needs a full card/ability proof before adoption", so
  deleting the lever drops an unfinished idea, not a refuted one. Say so when proposing it.
- **Missed, so the total is 23:** `test_cantrips.cpp`, "Discard order pooled lever: baseline and legacy CSV arms...", exits at line 1790
  unless `MTG_DISCARD_ORDER` is exactly `Island;Lightning Bolt`. It needs its own run, or the variable set for it.
- About 30 other places assert a different result when human play is on (`test_bruna.cpp:114`, `test_elves.cpp:433`, many in
  `test_cantrips.cpp`). A `human-play` suite of 18 leaves those branches unrun. Running everything with the variable set is not the
  answer: `test_creature_burn_batch2.cpp:404` requires it off.

### unit_tests-4: right, but the listener does not cover subcases
- Confirmed: the constructor sets the flag and nothing restores it; 34 lines in `TurnSolver.cpp`; shards depend on core count
  (`JOBS * 4`); no listener exists. My looser text search gives 682 of 836 cases that do not mention the flag, against 668 of 816.
- `test_case_start` runs once per case. 43 files mention `SUBCASE` (507 lines), and state still passes between those passes. Put the same
  reset in `test_case_reenter`.
- Flags cached in a function-local `static const bool` cannot be reset by any listener. That is a limit, not a fault of the proposal.

## Confirmed, with small notes

- **unit_tests-2.** 443 calls in 415 files; no "already loaded" check. My stricter match finds 297 identical loader functions, against
  298. The 15 `Register` calls are in six files. The loader never clears `m_cards`, so fixture cards already survive reloads today;
  loading once does not change that. One file loads a second, temporary JSON as a fixture (the Izzet mana fidelity test): keep that call.
- **unit_tests-3.** Direction confirmed; I did not recount the 12,200 lines. Two points on the sketch. It returns `Permanent&` from `Put`
  while the text below warns against exactly that: return the number. And a header in the precompiled header rebuilds all 434 files on
  every edit (217 core-minutes measured), so settle its contents early and keep deck-specific helpers out.
  `test_mana_payment.cpp` skips the precompiled header and must include it by name.
- **unit_tests-8.** 89 card names never quoted, 75 of them in current decklists: both reproduced. I get 64 parameters, against 62. The four
  providers are named by no test.
- **unit_tests-9.** 428 files at 217.3 core-minutes and 30 at 19.0: reproduced from the build log. The missing job limit is first review
  tooling 4; the shared object library is new.
- **unit_tests-10.** 154 files against my 152; 384 resets against my 378. The proposed guard restores the whole table, which is right for
  nested guards.
- **unit_tests-11.** 36 guards in 60 cases, confirmed. `test_mill_rules.cpp:857` is different in kind: it exits for a deliberate
  "unpruned" run, not on a copied default. Leave that one.
- **unit_tests-12.** Times reproduced. The regression program does run on one core (`regression.sh:410`).
- **unit_tests-13.** All claims confirmed by search over `src`, `test`, `scripts` and `tools`. `m_bp_resolves` is also in `ai_rest.md` and
  `unreferenced.md`: count it once.
- **unit_tests-14.** 433 files and 30 confirmed. Also stale: `regression.sh:388` says "The unit tests read no deck". Several do, among them
  the routing table, bucket policy and bottom-order tests.

## Not checked
The 37,600 helper lines and 311 groups in item 3, the overlap figures under "Healthy", and the status of the Blood Sun, Cyclone, Galadriel
and Vampires levers beyond the two documents cited.
