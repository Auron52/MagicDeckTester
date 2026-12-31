# runner_main: src/main.cpp and src/runner/*

Read-only review of the snapshot. READ = seen in code. COUNTED = a grep or small script over the snapshot. Nothing was run.
Paths are relative to the snapshot. "Code lines" excludes blank and `//` lines.

Shape of the area (COUNTED):

| Part | Lines | Code lines |
|---|---|---|
| main.cpp 47-7082, JSON writers and labels | 7,036 | 4,937 |
| main.cpp 7083-7655, spec parsers, line validation | 573 | 419 |
| main.cpp 7656-11758, claude-play harness | 4,103 | 3,209 |
| main.cpp 11759-12015, `--diag-depth` | 257 | 200 |
| main.cpp 12115-13543, `RunScenario` (one function) | 1,429 | 1,061 |
| main.cpp 13544-13740, `--cast-order-report` | 197 | 153 |
| main.cpp 13754-14501, `main()` | 748 | 539 |
| BatchRunner.cpp 1486-3200, `RunManifest` (one function) | 1,715 | 1,082 |
| GoldFishRunner.cpp 1527-2768, `StampDeckTraits` (one function) | 1,242 | 893 |

Suggested order: 1, 2, 3, 4 are small and independent. 6 and 7 are deletions. 5 pays off most over time. 8-10 are structure and
should wait until branches that touch these files have landed.

---

## runner_main-1. `--log-dir` can delete every file in the directory it is given
- **Theme** bug (data loss). **Value** high. **Effort** S. **Play** byte-identical.
- **READ** `src/runner/GoldFishRunner.cpp:1157-1194` (`CleanupLogs`), called after every logged run at `:1423-1427` with a 500 MB cap.
  - It groups files by a prefix, taken only when the name starts with `"run_"` (`:1172`). Every other file gets the prefix `""`.
  - The files the runner writes are `run_id + "_game_N.json"` (`:1398`), and `run_id` is `YYYYMMDD_HHMMSS_<seed>` (`MakeRunId`, `:1149`).
    They never start with `run_`.
  - So all regular files in the directory form one group. Above 500 MB in total, the inner loop (`:1188-1192`) removes the whole group:
    this run's own logs, older runs, and any unrelated file directly in that directory.
- **Who is exposed:** any `--log-dir` pointing at a directory that also holds other files. `scripts/critter_order_ab/repro_d0.sh:16` writes
  its `out.txt`/`err.txt` in the same directory; `.claude/settings.local.json:22-23` shows past use of `--log-dir logs` itself.
  A default run is 10,000 games, so its own logs may reach the cap alone; `main.cpp` then still prints "Game logs written to".
- **Not verified:** that it has ever fired. The reading of the code is unambiguous.
- **Change (recommended):** delete `CleanupLogs` and its call (about 45 lines) and let the caller own the directory. If a cap is wanted,
  match only this program's names (`^\d{8}_\d{6}_\d+_game_\d+\.json$`), never touch the current `run_id`, and stop as soon as the total fits.
- **Risk:** without a cap, a directory can grow. That is the safer failure.

## runner_main-2. `--log-dir` changes play when a deck numbering is supplied
- **Theme** bug. **Value** high for screening diagnosis, otherwise none. **Effort** S. **Play** unchanged for ordinary runs; moves
  `MTG_DECK_NUMBERING` runs made with `--log-dir` or `--force-mulligan`.
- **READ** `GoldFishRunner.cpp:1293`: `if (logging || forced) { AssignCardNumbers(state, numbering); }` with the deck-local
  `BuildCardNumbering(deck)`. This runs after `SetupGame`, which has already numbered every copy (`:3020`).
  - With no supplied map the second pass repeats the first, so it is redundant.
  - With a supplied map it overwrites it. `SetupGame` says at `:3014-3016` that a supplied numbering "MUST NOT be renumbered here".
  - Mid-game reshuffles are keyed on `m_number` (`:3006`), so in a deck that reshuffles the logged game can differ from the screened one.
- **Concrete user:** `scripts/mw_libation_logs.sh:39,44` sets `MTG_DECK_NUMBERING` and passes `--log-dir`, to obtain logs of games that a
  batch had screened. Batch does not renumber, so those logs may show other games.
- The viewer path has the same second pass (`main.cpp:11619-11620`), harmful only if the variable is set there.
- **Change:** delete the call at `:1293`. Pass the logger the numbering actually in force (the supplied map or the built one).
  Correct the stale comment at `main.cpp:11616` ("goldfish only does this under --log-dir").
- **Check later:** one reshuffling deck with a numbering map, with and without `--log-dir`: win turns must match.

## runner_main-3. A misspelled manifest key is silently ignored
- **Theme** bug (wrong A/B). **Value** high. **Effort** S. **Play** byte-identical for correct manifests.
- **READ** `BatchRunner.cpp:827-1135` (`ParseJob`) reads about 80 keys by name (COUNTED) and never looks at the rest. No unknown-key check
  exists in the file (grep for unknown / ignored / typo). The same holds for the `condemn` block (`:1505-1536`).
- An unknown name inside `"flags"` does throw, and the comment at `:973` gives the reason: a dropped flag "reads as this arm was" the other
  one. A job with `"budget-ms"` or `"detph"` has exactly that problem: it plays at the deck's default and reports a result.
- COUNTED: a scan of literal job dictionaries in `scripts/` and `test/` found bookkeeping keys too, for example `scripts/mana_clean.py`
  (`key`, `deck_sha`, `chunk`, `est_ms_per_game`). I did not check whether that dictionary reaches the engine as is.
- **Change:** one table of accepted keys; anything else throws, naming the job. Allow keys starting with `_` for driver bookkeeping. About 40 lines.
- Same for the command line: the `--batch` parser (`main.cpp:13801-13811`) drops an unknown argument without a word and takes an unknown
  first argument as the manifest path. The other parser warns (`main.cpp:14044`). Use the same warning, or an error.
- **Risk:** existing drivers with extra keys fail loudly at start. Run every manifest writer once in a dry parse when landing it.

## runner_main-4. An exception in one game kills the whole pooled batch without naming the job
- **Theme** bug (robustness). **Value** medium. **Effort** S-M. **Play** byte-identical.
- **COUNTED** no `try`/`catch` in `BatchRunner.cpp` or `GoldFishRunner.cpp`. An exception leaving a `std::thread` body calls `std::terminate`;
  the `catch` in `main()` cannot see it.
- **READ** things that throw on a worker: `StampDeckTraits` (`GoldFishRunner.cpp:2437`, additional-upkeep guard), `SetupGame`
  (`:2993`, incomplete numbering), the numbering loader (`:1477`), and the profile load on a cache miss (`BatchRunner.cpp:2558`).
  `StampDeckTraits` also calls `std::exit(3)` from a worker for the Blood Sun guard (`GoldFishRunner.cpp:2405`), a second convention.
- **Change:** (a) run the per-deck guards once per job while parsing the manifest, so a bad deck stops the batch before the first game;
  (b) wrap the worker body: print job, game index and message, record it, stop taking work, exit non-zero after joining;
  (c) replace `std::exit(3)` with the same throw. About 40 lines.

## runner_main-5. `StampDeckTraits`: 43 card loops and a 120-line hand-written merge, already out of step
- **Theme** refactor. **Value** high: every new card touches it. **Effort** M. **Play** byte-identical if the zones are kept as they are.
- **COUNTED** in `GoldFishRunner.cpp:1527-2768`: 43 `LookupCached` loops; 133 fields stamped. The typical trait costs a declaration in `GameState.h`,
  a local bool, a scan line, an assignment, a merge line in `StampReachableOpponentRules`, and a note in `Dominance.h`.
- **The merge has drifted.** `StampReachableOpponentRules` (`:2825-2947`) merges 117 of the 133. Most omissions are deliberate (its comment
  lists provider, phase, colour and counters). Three presence flags look forgotten: `deck_has_cant_lose_lock`,
  `deck_has_cumulative_upkeep_cost`, `deck_has_upkeep_exchange`. Harmless today: only Abyssal Persecutor, Illusions of Grandeur and
  Puca's Mischief carry those parameters, and none is in the opponent card pool (COUNTED over cards.json and `src/core/OpponentDeck*`).
- **The zones differ without a stated reason.** 18 traits scan the mainboard only (for example `deck_has_extra_turn`, `deck_has_miracle`,
  `deck_has_attack_untap`); most of the others scan mainboard and sideboard. A wished-for sideboard card with a mainboard-only trait would play with
  the trait off. COUNTED: of the five current lists holding Living Wish, Legion Angel or Glittering Wish, no sideboard card needs one of
  the parameters I checked, so there is no live bug. (Deck lists are not in the snapshot; I read them in the shrines-rb worktree.)
- **Change:**
  1. Put the stamped fields in `struct DeckTraits` and make `GameState` inherit from it. All names stay valid, including 576 direct
     assignments in `test/unit` (COUNTED).
  2. One table: field, zones, predicate on `CardDefinition`, garth rule, merge rule (or / and / min / own only). One loop fills it and one loop merges it.
     Keep the irregular ones (untap cover, colour masks, life-inert) as named functions.
  3. Preserve today's zone for each row in the first commit. Widening the 18 mainboard-only rows to wish decks is a separate change.
- About 1,250 + 180 lines become roughly 500. **Risk:** a transcription slip. Guard it with a temporary test comparing old and new stamps over all decks.
- **Speed, unmeasured:** the stamp, the numbering map and provider selection are rebuilt for every game and every keep-table rollout
  (`ExhaustiveKeep.cpp:844` calls `SetupGame`). Most of it is constant per deck and flag set, so a cached `DeckTraits` could be copied in. Exclude
  what depends on the seed: `deck_has_cost_reducer` and `deck_has_spell_tax` read the seeded opponent list (`:2686`, `:2709`).

## runner_main-6. Delete `--diag-depth`
- **Theme** dead-code. **Value** medium. **Effort** S. **Play** byte-identical.
- **READ** `main.cpp:11759-12015` (`PlayOutWinTurn`, `PlayOutLogged`, `RunDepthDivergenceDiagnostic`), flag at `:14054`, dispatch at `:14308-14313`.
  About 265 lines, 200 of code. It compares depth 3 with depth 4 bottoming, a question from June (`a99c5e657`, 2026-06-05).
- **COUNTED** no caller in `scripts/`, `test/`, `tools/` or CI. One mention, in `docs/design/clairvoyant-reference-shortfalls.md`.
  The two helpers have no other caller. `GameEngine::PlayOut` stays: other files use it.
- It also has five `SetupGame` calls of its own and is one of the hand-made game loops in item 8.
- **Keep** `--trace`: it also works on the ordinary single-game path (`main.cpp`, `trace_goldfish`). Fix its comment, which refers to `--diag-depth`.

## runner_main-7. Smaller deletions
Theme dead-code. Effort S each. "No tool" = no hit in scripts/, test/ or tools/ (COUNTED).

| Item | Where | Evidence | Verdict |
|---|---|---|---|
| `MTG_UTVARA_M2` | `GoldFishRunner.cpp:466` and its ~14-line rule, plus up to 58 lines of history above | Its own comment says "DEFAULT OFF (retired)". Read in one file, no tool | Delete; keep one line pointing to `docs/design/search-recoverability-audit.md` |
| `MTG_PUTBACK_PRICE_LOG` | `BatchRunner.cpp:18, 2700, 2716-2724`; accessor `TurnSolver.h:3605`, `TurnSolver.cpp:38606` | No tool, no document | Delete, unless its author is still measuring |
| `MTG_LEGACY_UNNUMBERED` | `GoldFishRunner.cpp:3013-3018` | A/B hatch for a landed fix; no tool. Its document records that `--log-dir` overrides it | Delete; note it in `card-numbering-shuffle-consistency.md` |
| `MTG_LEGACY_SHROUD` | `main.cpp:4674, 4770`; `SpellEffects.h:7841, 27039` | Restores a rules error; no tool, no reference flag uses it | Delete all four reads |
| `--timeout-ms` | `main.cpp`, alias of `--budget-ms` | No tool | Delete; the name misleads, since the budget is not wall time |
| `--eval-hand`, `--eval-mull`, `--eval-draw` | parse, plus about 45 lines in `main()` | No tool; two keep-table documents describe it | Keep if used by hand; otherwise delete. If kept, move it out of `main()` |
| Duplicated comment | `main.cpp`, start of `on_job_done` and again before `case_digest` | The same 5-line "Goldfish metric = avg" text twice in one lambda | Delete one |

**Do not delete yet** (default off, but not rejected):
`MTG_DONATE_M2_ON_DAMAGE` (comment: "USER-owned main-2 placement"); `MTG_PD_SECOND_MAIN` ("PROVISIONAL, for user review": 1.6x CPU, no gain
in 600 games); `MTG_PD_ALL_M2` (asked for by the USER on 2026-09-29); `MTG_EDF_M2` ("until the sweep measures it": still owed);
`MTG_SL_SECOND_MAIN` (measured 2.15x CPU for identical win turns, but the comment names two cases for re-testing). PD and SL have
their measurements, so they are ready to put to the USER; EDF needs its sweep first; I did not trace the state of the other two. I did not trace `MTG_AL_SINGLE_MAIN`, `MTG_CIPHER_M2_PER_TURN` or `MTG_NIV_SECOND_MAIN`.

`--gate-probe` has no tool in the tree, but documents dated 2026-12-23 use it. Leave it.

## runner_main-8. Two real-game loops; make the single-deck command a one-job batch
- **Theme** refactor. **Value** medium-high. **Effort** M. **Play** byte-identical (same setup, same engine).
- **READ** `GoldFishRunner::Run` (`GoldFishRunner.cpp:1200-1430`) and the batch worker (`BatchRunner.cpp:2452-3140`) both do: create engine, take a game,
  `SetupGame`, opponent spawns, logger, work meter, `RunGame`, slow-game line, win dump, averages. They have diverged:
  - **`MTG_SLOW_GAME_MS=0`** turns the report off in batch (`:805-812`), as CLAUDE.md says. In the single run 0 is ignored on purpose and larger values are capped
    at 30 s (`GoldFishRunner.cpp:1312-1322`). One variable, two meanings.
  - Only batch prints a play digest, work units and CPU, so a single-game reproduction cannot be checked against a batch row directly.
  - Only the single run writes full logs under `--log-dir`; batch has `--game-trace-dir`.
  - Item 2 is a third divergence.
- **Change, two steps:** (1) extract `PlayOneGame(job, index, engine, logger) -> GameOutcome` and call it from both; share the slow-game threshold.
  (2) Build one `Job` from the command line and run it through the batch core, keeping the printed summary. `GoldFishRunner::Run` then goes (about 230 lines).
- **Risk:** several scripts parse the text of the single run; keep it byte for byte. Resolve the slow-game rule first (recommended: the batch rule, which is
  the documented one).

## runner_main-9. Split `RunManifest` (1,715 lines, one function)
- **Theme** refactor. **Value** medium. **Effort** M. **Play** byte-identical.
- **READ** it holds manifest parsing, cell and row bookkeeping, resume, ordering, the reducer, the condemnation hook, the worker, and five diagnostics, sharing
  state through many parallel vectors indexed `[job][game]`.
- **Repeated blocks:**
  - "last game of the job finished: reduce, lock, call back" appears at `:2497-2502` and `:2522-2527`, with a variant at `:2258-2263`.
  - The per-row condemnation is written twice: in the hook (`:2285-2295`) and in the worker (`:2972-2984`).
  - Per-job thread settings are assigned field by field at `:2537-2553`. A setting added to `Job` but missed there silently plays the default.
- **Change, in this order:** `GameRecord` (win turn, digest, units, bottom cost, flags) in one `vector<vector<GameRecord>>` instead of the parallel vectors;
  `FinishJobGame(job)`; `Condemner`; `ApplyJobThreadState(job)` beside `struct Job`; then move `ParseJob`, `ProfileCache`, `Heartbeat` and `PartialStore` to their own files
  (the last two are already classes). `BatchPartial.*` is a good model: small, separate, tested.
- `MTG_BATCH_STATE_DUMP` (about 30 lines inside the worker) can become a function or go: no tool uses it, five documents mention it.

## runner_main-10. Split main.cpp by mode
- **Theme** refactor. **Value** medium. **Effort** M, mostly moves. **Play** byte-identical.
- 81% of the file is the play protocol. Proposed files under `src/play/` and `src/cli/`:

| New file | From main.cpp | Lines |
|---|---|---|
| `play/DecisionJson.cpp` (43 `Write*DecisionJson` writers, labels) | 76-7082 | ~7,000 |
| `play/PlaySpecs.cpp` (line and side-channel parsers, validation) | 7083-7655 | ~570 |
| `play/ClaudePlayHarness.{h,cpp}` | 7656-11758 | ~4,100 |
| `cli/Scenario.cpp` | 12115-13543 | ~1,430 |
| `cli/CastOrderReport.cpp` | 13544-13740 | ~200 |
| `cli/BatchCommand.cpp` (dispatch, result line, `.wins` / `.units` / `.abandoned` writers) | 12016-12114, batch block | ~330 |
| `main.cpp` (dispatch and flags) | rest | ~500 |

- Move Scenario and CastOrderReport first: they are self-contained and fewer branches touch them. The viewer branches listed in the first review's
  `viewer.md` touch the rest. `viewer.md` item 12 (one helper for the positional choosers) is easier after the move; COUNTED now: 46 retry labels, 53 `exit(70)`.
- `RunScenario` is one 1,429-line function. Split it into load, build board, run, check expectations.

## runner_main-11. One table for the 16 `--legacy-*` replay flags, and one options struct
- **Theme** refactor. **Value** medium. **Effort** S-M. **Play** byte-identical.
- **READ** each past rule change is written by hand in four places: a parse line (`main.cpp:14067-14082`), a global or a parameter, a stamp in
  `WriteClaudePlayTrace` (`:7750-7808`), and a test in `test/viewer_protocol_check.py:581-616`. Two of the 16 are threaded as parameters instead of globals.
- All 16 are in use: the checker passes them for references without the stamp. **None can be deleted** while those references exist.
- **Change:** `struct LegacyRule { flag, stamp_key, stamp_value, bool* target }` in one table that drives parsing and stamping, and a
  `--list-legacy-rules` output that the checker reads instead of its own list. Rules whose flag is passed when the stamp is *present*
  (`--legacy-combat-swap-defer`) or as a fallback (`--legacy-orchard-turn-tap`) need a mode column.
- **Also:** `RunClaudePlay` takes 31 parameters (`main.cpp:11586-11609`), 21 with defaults, ten of them bool, passed by position from one call. Two swapped bools compile silently.
  Pass one `ClaudePlayOptions`, filled directly by the parser; this removes about 60 lines of declarations and forwarding.

## runner_main-12. Flag parsing: one declarative table
- **Theme** refactor. **Value** low-medium. **Effort** S. **Play** byte-identical.
- **READ** two hand parsers (`main.cpp:13801-13811` and `:14050-14220`). The second splits value-less from value flags because the `else if` chain needs `i + 1 < argc`; three comments warn of that trap.
- `std::stoi` accepts trailing text, so `--games 100x` plays 100 games. `--choices` is parsed the same way.
- `PrintUsage` (`:47-74`) lists about a dozen of roughly 55 options and none of the modes (`--batch`, `--scenario`, `--claude-play`).
- **Change:** a table of {name, takes value, target, help}; strict number parsing; usage printed from the table. About 200 lines become 90.
  `test/mtg_cli_selftest.py` is the place for the checks.

## runner_main-13. Second-main rules: move the deck-specific ones to the providers
- **Theme** refactor. **Value** low-medium. **Effort** M. **Play** byte-identical if done as a move.
- **READ** `DeckUsesSecondMain` (`GoldFishRunner.cpp:60-536`) is about 480 lines, mostly comments. It holds 12 levers and four `dynamic_cast`s to named providers (the casts are
  already noted in the first review, `providers.md`). Five blocks repeat the inner scan "does any other card have parameter X".
- **Change:** `DecisionProvider::UsesSecondMain(deck)` returning yes / no / no opinion, asked first; a helper `DeckHas(deck, predicate)` for the pair scans (it also serves item 5);
  measurement history moved to the documents the comments already name.

## runner_main-14. Stale comments that mislead
- **Theme** docs. **Value** low. **Effort** S.
- `main.cpp:14252` and the usage text (`:67`) say the keep table costs "~68s/launch to parse". `src/ai/KeepTable.h` now provides the seekable table on disk (`MTG_KEEP_TABLE`), so the
  reason for skipping it in play mode should be re-measured; if it is now cheap, the `--exhaustive-keep` flag and the viewer's separate hint process could go.
- `main.cpp`, same comment: "autonomous / batch / scenario paths always load it". `RunScenario` attaches only the eval and value sidecars, not the keep table.

## Healthy
- `BatchPartial.*`: small, documented, single purpose.
- Resume identity includes the binary and cards.json; files are written before the result line; failed output writes give exit code 5.
- Unknown `MTG_*` variables and unknown per-job flags are reported. Items 3 and 12 extend that standard to keys and arguments.
- `SetupGame` really is the single setup path: the analyzer, batch, single run and viewer all use it. Only scenarios and the cast-order report stamp a board themselves.

## Coverage
- **Read closely:** `main()` whole; `GoldFishRunner.cpp` code whole (comments partly); `BatchRunner.cpp:2140-2590` and parts of `2640-3030`; headers of both runners.
- **Skimmed:** `ParseJob` (keys only), the diagnostic, the start of `RunScenario`, trace stamping, `RunClaudePlay`'s signature.
- **Not reached:** the bodies of the 43 JSON writers, the harness installers (`main.cpp:8560-11585`), most of `RunScenario`, `BatchRunner.cpp:1142-2140` (resume, ordering, ceilings) and `3030-3200`,
  and the interior of `BatchPartial.cpp` (its "healthy" rating rests on its size, header and use).
