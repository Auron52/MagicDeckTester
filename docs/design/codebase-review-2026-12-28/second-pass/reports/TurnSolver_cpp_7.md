# TurnSolver.cpp 87226-101762: the applier, combat and turn step of the search

All `file:line` are the snapshot `build/scratch/review2/tree`; `TS` = `src/ai/TurnSolver.cpp`. READ = seen in the code,
COUNTED = grep or script output, INFERRED = reasoning, not run. Nothing was built or run.

**The main point.** Since the one-applier change (`1d53c873c`, "the real game applies plans through the search's applier") this
region is the *only* plan applier. The executor's own cast loop, replay and breakpoint re-solve are gone. The code and comments
still describe two appliers in lockstep, some executor halves remain that only tests call, and a hand-written record of each cast
has drifted twice more. Findings 1-4 follow from that. Lockstep still matters for the turn structure (`GameEngine` against
`SimulateEndAndStartNextTurn` and combat); do not relax it there.

## Outline (READ)

| Lines | What | Size |
|---|---|---|
| 87226-87420 | `ApplyRewind`, `ApplyPlanDirectLinePay` (restart loop) | 195 |
| 87421-87940 | attack release: `atkrel`, `AtkRelIntendedAttack`, `AtkRelBetter`, `ApplyPlanDirect` | 520 |
| 87945-99287 | **`ApplyPlanDirectBody`** | **11,340** |
| - 89405-90175 | lambda `bp_searched_plan` | 770 |
| - 90375-94689 | lambda `apply_one` (one cast and its whole resolution, 22 positional parameters) | 4,315 |
| - 94690-95064 | `ripple_trigger`, `cyclone_replaced_draw`, `cycle_chain_step` | 375 |
| - 95120-95284 | native-stack wrapper around `apply_one` | 165 |
| - 95286-96385 | lambda `apply_plan_actions` (cast sections) | 1,100 |
| - 96390-97750 | lambda `apply_trailing_activations`, a 31-way chain on `Action::Kind` | 1,360 |
| - 98444-98816 | deferred breakpoint loop | 370 |
| - 98836-99201 | playout dig loop | 365 |
| 99304-99840 | staged merge, combat steps | 540 |
| 99845-100814 | echo / Drop of Honey counters, `SimulateEndAndStartNextTurn` (about 590), upkeep, draw | 970 |
| 100821-101211 | rollout land drop | 390 |
| 101215-101762 | ordering gate, `sigxaudit`, `branchstats`, same-turn Aura helpers | 550 |

4,770 of 14,537 lines are whole-line comments (COUNTED). I counted references for the file-scope functions, and each has at least
one caller. Exact duplication inside the region is low: a 7-line-window scan found one block over 9 lines (finding 5).

## Findings

### TurnSolver_cpp_7-1. The recorded cast drops two of its riders: `awaken` and `trick_redirect` (bug)
- **Evidence (READ).** `apply_one` rebuilds an `Action` field by field for the breakpoint record (TS:91761-91927, about 55 `rec.x =`
  lines). `CastRiders::Of` (TurnSolver.h:1296-) reads `a.awaken` and `a.trick_redirect` (h:1388, 1390). I diffed the `rec.` names
  against the rider fields: neither is ever written. `miracle` and `free_remand` are also absent, but `Of` does not read those.
- **Path.** `LivePlaybackPlan` (TS:34805) copies these records into the plan the real game plays when a committed line's
  record tree differs (AIEngine.cpp:5845, 5921). A recorded *awakened* Part the Waterveil is then cast for its ordinary cost, with
  no land counters. A recorded Spellskite redirect becomes a plain trick at the original target.
- **Reach.** The deck files of `Extra Turns`, `Modern Auras` and `Morph` name one of the two cards (main deck or sideboard not
  checked); the redirect is only offered in decks with a "becomes the target" watcher, such as Morph. INFERRED rare: the cast must be inside a
  breakpoint continuation *and* the line must be played back. No game reproduced.
- **The pattern matters more than the two fields.** The comments in this block record at least ten earlier omissions of the same
  kind, most with a named lost game (chosen_float_color, adventure, kick_count, emerge, attach_equip_id, pitch_name, ...).
- **Change.** (a) S: add the two assignments. (b) M: add `void CastRiders::StampOn(Action&) const` beside `Of`, and a unit test
  that sets every rider and checks `Of(stamped) == original` (`operator==` exists; exempt `miracle` and `free_remand`). The native
  route already avoids the problem by copying the whole action (`Action record = *owned;`, TS about 95190).
- **Play:** (a) may move those three decks; (b) none beyond that. **Risk** low. **Size** 2 lines, then about 45 moved.

### TurnSolver_cpp_7-2. Executor halves that no longer run: about 420 lines, kept alive by tests (dead code)
- **Evidence (COUNTED,** whole-tree grep of `src` and `test` for calls outside comments).
  - `AIEngine::UseSurplusLandAbilities` (AIEngine.cpp:6951): called only from `mtg_test_seam.h` and `test_cyclone_phase3.cpp`.
  - `AIEngine::PerformDig` (7072): only the test seam and `test_cyclone_phase1.cpp`.
  - `AIEngine::PerformDigFull` (7077-7326, 250 lines): only the two functions above and the tests.
  - `LandDrawCensusAfterDig` (7327): only `PerformDigFull` (7286). So `LandDrawCensusBeginTurn` / `EndTurn` and the `ldcensus`
    report can never record a land in a real game, though `GameEngine.cpp:285` still calls them.
  - `ExecBindContinuationLine` (static, AIEngine.cpp:608): no call; every other mention is a comment.
- **Why it matters beyond size.** `test_cyclone_phase1`, `_phase3`, `_stage5`, `_remand_chain` and `test_sacdraw_refind` pass by
  exercising a dig the game does not perform. The live dig is TS:98836-99201 and TS:96230-96330.
- **Change.** Point those tests at the applier (`ApplyPlanLive` or the existing rollout seams), confirm they still cover the
  behaviour, then delete the five functions, their declarations and the census. Port first; do not simply drop the tests.
- **Play:** byte-identical. **Risk** low in production, moderate in the tests. **Effort** M. The AIEngine reviewer may list these too.

### TurnSolver_cpp_7-3. Up to three heap copies of the largest closure on every apply (inefficiency)
- **Evidence (READ).** Six recursive lambdas are `std::function` objects built on every `ApplyPlanDirectBody` call: declared at
  89123, 89127, 89133, 89247, 90361, 90367. `apply_one` captures by `[&]` over a very large scope, so it cannot fit the
  small-object buffer. It is then wrapped at TS:95120-95121: `const auto apply_one_with_sba = std::move(apply_one);
  apply_one = [&, apply_one_with_sba](auto&&... args)`. That captures the function **by value**, which allocates and copies the
  closure. The captured member is `const`, so moving the wrapper into `apply_one` copies it again (INFERRED from the language
  rule; compilers may elide some of it).
- **Change, step 1 (S, one token).** Capture by reference: `[&]`. `apply_one_with_sba` is a local of the same function, and
  `apply_one` is only called before that function returns, so the reference stays valid.
- **Step 2 (M).** Replace the six with one local struct holding references and ordinary member functions (or a light
  function-reference type). That removes the remaining allocations and is the first step of finding 4.
- **Play:** byte-identical. **Risk** very low for step 1. Benefit unmeasured: count instructions before and after.

### TurnSolver_cpp_7-4. `ApplyPlanDirectBody` is one 11,340-line function; a workable way to split it (refactor)
- **Evidence.** Outline above. `search.md` item 7 lists its size and a file-level seam but no way to divide the function itself.
  What blocks extraction is about 80 locals shared by reference among some 30 lambdas.
- **Change, in this order, each a separate byte-identical landing.**
  1. `struct ApplyFrame` holding those locals (sinks, deferred-loop flags, land-position state, human-sequence state), built at the
     top. Mechanical; no logic moves.
  2. `apply_one`'s 22 positional parameters become `const Action&`. COUNTED: 21 call sites. Eleven spell out
     `a.card_name, a.sacrifice_land, ...` mostly on a single very long line (e.g. TS:95737, 95883, 96039, 96066, 96133,
     96180, 96199, 96212). Ten pass a row of defaults `(name, false, false, 0, false, 0, std::string{}, 0, 0, -1, -1, 0, ...)`
     (91568, 91668, 91742, 94746, 94894, 95082, 95114, 96357, 97394, 97608). A helper `cast_action(a)` covering
     `arm_cast_action` + `RsArm(4)` + call + the restart check removes a five-step ritual where forgetting a step is silent.
  3. The 31 branches of `apply_trailing_activations` (96461-97750) become one function per `Action::Kind` behind a `switch`. They
     are the most independent part. `ActivatePermAbility` alone is 450 lines (96750-97196).
  4. The `else if` resolution chain in `apply_one` (92346-94330, about 45 branches) goes to `ResolveCastPayload(frame, def, ...)`.
- **Play:** byte-identical if done as above. **Risk** moderate: destructor order of the scope objects is load-bearing (the comments
  at 90386-90394 say so), so keep every scope in the outer function. **Effort** L in total; steps 1-2 are M.

### TurnSolver_cpp_7-5. The breakpoint snapshot is written out twice, 27 lines each (refactor)
- **Evidence (COUNTED).** TS:98469-98495 and TS:98516-98542 are identical after whitespace and comments are stripped (27 lines); the
  two blocks differ only in `pending` and in which counter goes to `bp_seen`. The inverse is hand-listed at TS:97757-97800, and
  `BpPrefixSnap` (TS:83832) declares the fields: four places per new pin. The struct's comments record three fields that were
  missed (`put_armed`, `main_bp_ord`, `pre_plan_keys` / `pre_plan_acts`).
- **Change.** One lambda `capture_prefix(int seen, bool pending)`, and put the global pins in a small `ScriptedPinState` with
  `Read()` / `Install()` used by both capture and resume. Keep the conditional restore of `pin_bounce` and the `tutorpin` note.
- **Play:** byte-identical. **Size** about -45 lines. **Risk** low. **Effort** S.

### TurnSolver_cpp_7-6. Comments describe functions that no longer exist (docs, misleading)
- **Evidence (COUNTED).** `cast_by_name` (27 mentions in `src`), `replay_recorded` (24) and `resolve_draw_breakpoint` (38) have no
  definition or call left: every hit is a comment. So are `exec_play_deferred_karoo`, `exec_karoo_slot`, `exec_slot_hook`,
  `exec_trailing_activations`, `exec_cont_reveal_precast`, `exec_drop_rearm_loop` and `exec_continuation_activations`. About 115
  lines in 13 files carry such a name, 60 of them in TurnSolver.cpp. In this region 425 lines match a wider
  "twin / lockstep / mirrored / AIEngine::TakeTurn" pattern; many of those are still true (GameEngine) and need reading.
- **Why.** A reader told "Mirrored in AIEngine::TakeTurn" goes looking for a second copy to change, or reasons about a divergence
  that cannot happen. The record block of finding 1 explains itself entirely through the deleted `replay_recorded`.
- **Change.** First the named-function mentions (mechanical, about 115 lines): say "played back by `LivePlaybackPlan`" or delete.
  Then the pairs in this function. Add a short header at `ApplyPlanDirect` stating who calls it: search, rollout, real game.
- **Play:** none. **Risk** none. **Effort** M.

### TurnSolver_cpp_7-7. The restricted-Aura injector omits `Action::def`, which its sibling says caused a bug (bug)
- **Evidence (READ).** `AppendCreatureTargetAuraCandidates` sets `a.def = def` and explains why: "Missing here, every reader that takes
  a null def for 'unknown card' misread these injected casts" (TS:101710-101713). Its twin `AppendSequencedAuraCandidates` builds
  the same `Action` in `inject` (the lambda after TS:101562) without setting `def`. Both are called back to back (104122, 104125), and
  nothing fills it in between them.
- **Reach.** Decks with an "another Aura" or "modified" Aura (Daybreak Coronet, Lion Umbra). Effect on a game not traced.
- **Change.** Add `a.def = def;`. Better, one helper `MakeAuraCast(state, i, def, target)` used by both.
- **Play:** may move Auras-type decks slightly; treat as a play change. **Size** 1 line, or -10 with the helper. **Effort** S.

### TurnSolver_cpp_7-8. Four hand-copied "walk, reveal, offer, free-cast" blocks (refactor)
- **Evidence (READ).** Shuffle-reveal (TS:91521-91572), cascade (91617-91680), enter-trigger drain (91685-91750) and the Cyclone walk
  (ending 94880-94900) each do: walk, build kept / bottomed lists, `EmitReveal`, legality test, provider answer, human
  chooser, `EnterHand`, `NoteTopFreeCast`, `cascade_free = true`, `apply_one(defaults)`, legend-rule check.
- **They have already drifted.** Shuffle-reveal and cascade offer the human chooser whenever the hit is castable. The drain offers it
  only if the provider already said yes (`if (take && g_play_free_cast_chooser)`), so a human cannot take a cast the
  provider declines. Rare today: the generic provider declines only a suspend burn spell that would be lethal to us.
- **Change.** `bool OfferAndFreeCast(Card&&, label, seen, fallback)` for the common tail; the walks stay separate. Offer
  the human choice on legality in all of them.
- **Play:** autonomous byte-identical; the viewer gains one prompt. **Size** about -70 lines. **Effort** S-M.

### TurnSolver_cpp_7-9. Untap reset: about 125 lines identical to GameEngine, by exact range (refactor)
- **New evidence for `rules.md` item 4** (which counts "about 60 assignments"). COUNTED with a 9-line window, comments stripped:
  TS:100319-100378 = GameEngine.cpp:484-547 (60 code lines), TS:100381-100452 = 550-629 (48), TS:100476-100501 = 641-671 (18).
  Also TS:100142-100164 = 2371-2396 (17) and TS:99973-100020 = 2240-2297 (19).
- **Change.** Start with these: `ResetTurnScopedState(GameState&)` in core, called by both. The blocks contain no logging or
  executor-only step in the matching ranges, so this part does not need the hook design `rules.md` discusses.
- **Play:** byte-identical. **Size** about -125 lines. **Risk** low. **Effort** S.

### TurnSolver_cpp_7-10. Old opt-outs whose losing side can go, with the owner of each decision (dead code)
Each row is a flag in this region whose non-default side is an old behaviour. COUNTED by whole-tree grep.

| Flag | Read at | Set anywhere? | Verdict |
|---|---|---|---|
| `MTG_NO_DEFER_CANTRIP` | 88388 | docs only | deletable; it was to match an executor that is gone |
| `MTG_LEGACY_STAGED_HANDLIMIT` | 100067 | one doc | deletable; the old side contradicts CR 514.1 |
| `MTG_ET_ROLLOUT_LAND_RANKER` | 101079 | nowhere | deletable (default ON, no doc mentions it) |
| `MTG_ORDER_DROP_LABEL` | 101211 | nowhere | deletable; labels only. It also reads the environment during static start-up |
| `MTG_FB_SBA` | 99766 | one doc | deletable; the off side is phantom mana |
| `MTG_NO_KAROO_DEFER` | 72465, 88671, 129850, 168830 | docs only | delete at all four reads together |
| `MTG_LEGACY_NO_AURA_NEW_CREATURE`, `MTG_LEGACY_NO_SEQ_AURA` | 101662, 101501 | docs only | as below |
| `MTG_LEGACY_SEARCH` | 99226, 100053, 100468, AIEngine.cpp:580 | three `test/*ab*.sh` scripts | as below |

**USER decision needed:** `code-pruning-and-refactor-backlog.md` records "NOT deleted: the `MTG_LEGACY_*` hatches (user chose keep),
all `MTG_NO_*` hatches". That was 2026-07-30. The reason given in the code for `MTG_LEGACY_SEARCH` ("frozen as the held-out
ground truth") no longer holds: no accepted tier uses it, and the applier around it has been replaced. Recommend asking once for
the whole family. Yes would remove roughly 120 lines here, including the second discard loop (`else` branch after TS:100105).
**Play:** byte-identical at defaults. **Effort** S.

### TurnSolver_cpp_7-11. An unadopted improvement still marked "measuring" (awaits the USER; do not delete)
- **Evidence.** `MTG_ROLLOUT_LAND_RANKER` (TS:100940) is "DEFAULT OFF -- measuring". `analysis-Fluctuator.md` (about line 882) says it
  was measured at -0.0013 / -0.0009 turns over the suite, "never worse on any deck on either block", and "is an unadopted candidate".
- **Change.** Re-measure on the current engine and put it to the USER. Adopting it deletes the hand-written two-pass land choice in
  `SimulateLandPlayOne` and a second notion of the best land. **Play:** changes it. **Effort** S code, M measurement.

### TurnSolver_cpp_7-12. Spent diagnostics inside the hot function (dead code)
Default-off prints for closed investigations. The inline blocks sit in code that every apply reads past.
- `MTG_BP5_TRACE` (TS:98590-98645, about 55 lines, with its four `dbg_bp_*` locals at 89402-89403)
- `MTG_SF_PUT_TRIAL` (97542, 4 lines; no doc mentions it)
- `MTG_BP_DUP_SAMPLE` (from 89694, about 40 lines; no doc mentions it)
- `MTG_KOB_TIMING` (`kobtime`, 99917-99937, 100309 and 159062-159085; no doc mentions it)
- `MTG_PB_EXACT_WIDTH_DEBUG` (88187, 93247, 120593; no doc mentions it)
- **Keep:** `MTG_DBG_MULTI` and `MTG_BRANCH_STATS` (documented tools in use), `MTG_PREPAY_STAGE_SHADOW` and
  `MTG_LINE_PAYER_ATTACK_MEMO_VERIFY` (they check a claim the code states as measured, not proved).
- **Change.** Delete the five; about 150 lines. **Play:** none. **Risk** low; check nobody is mid-investigation. **Effort** S.

### TurnSolver_cpp_7-13. The attack-release memo scans 1,024 keys and holds up to 2,048 boards per thread (inefficiency)
- **Evidence (READ).** `atkrel::Memo::Find` (TS:87577) walks all `kMemoN` = 1024 keys on every lookup. Each entry owns two full
  `GameState`s and a `Plan`, and `ClearPerGame` clears the keys but keeps the boards. The key hashes both whole boards.
- **Scale.** `sizeof(GameState)` is 2,016 bytes before its vectors (`search.md` item 2), so the floor is about 4 MB a thread and
  libraries push it well above (INFERRED). `performance.md` lists other board stores but not this one.
- **Change.** Index by `h % kMemoN` with a short probe, or a small hash index. Print `memo_hit` / `memo_put` with
  `MTG_LINE_PAYER_ATTACK_STATS` first: the 87468-87500 comment gives no hit rate, and 128 entries may do as well.
- **Play:** none (the full comparison stays; the counted work is replayed on a hit). **Effort** S.

### TurnSolver_cpp_7-14. Smaller items (style)
- Very long lines: 30 exceed 160 characters and 10 exceed 300 (COUNTED), nearly all `apply_one`
  calls; finding 4 step 2 removes them.
- `SimulateLandPlayHeld` stops at `guard < 9` (TS:101008) while its twin 20 lines above was changed because that cap
  "capped a Fastbond turn at nine lands". Use the same bound. May move play only with a held drop and ten or more drops.
- `SubsetHasUnenabledRestrictedAura`'s header says "caller gates on HumanPlayActive() so autonomous enumeration never pays for
  it". `SeqAuraOrderingEnabled` has made it the autonomous default. It rebuilds `LegalEnchantTargets` vectors for
  every subset; compute them once per enumeration for these decks.
- "Is this a restricted Aura" is spelled as two string compares (`"another_aura"`, `"modified"`) in three functions
  (101562, 101615, 101642). One helper, or an enum parsed at load.
- The Garth payment test `a.tutor_target == "Shivan Dragon"` appears three times (95785, 95944, 97742). One `GarthCopyIsCreature(a)`.
- `static thread_local` board pools with a depth counter are written twice within 150 lines (`EntryLease`, 87341, and
  `atkrel::Lease`, 87458). The second's comment names the first; use one.
- In `AtkRelBetter`, the `Quiet` struct repeats part of `ApplyRewind::RestoreOutputs`. Give `ApplyRewind` a `RestoreSinks()`.

## Healthy, no action
- Hot-path gating is careful: snapshots are skipped when no reader can run (88085-88102), and most per-deck work starts with a
  `deck_has_*` test.
- Card behaviour is keyed on parameters. The only literal card names found in the region are Garth's copy, Mihail (95855,
  98137), a log label (96655) and a trace.
- The attack release states its exactness argument and has a verification mode.
- The capture / resume and re-arm rules in the deferred loop each name the game that motivated them.

## Coverage
- **Read closely:** 87226-88110; the head of `apply_one` (90340-90700); 91518-91930; 95065-95285; 96000-96275; 98425-98816;
  99200-99290; 100936-101100 in part; 101345-101762; the resume block 97752-97806; the consumers of cast records.
- **Skimmed (top-level statements or excerpts):** the rest of the body's scope set-up 88110-90340, the resolution chain's branch heads
  92346-94690, the trailing-activation branch heads, the turn step 99944-100582.
- **Not read:** the bodies of the resolution branches (92346-94690), most of `apply_trailing_activations` (96461-97750), the human
  whole-sequence walk (95300-96000), most of `bp_searched_plan` (89700-90175), the dig loop (98930-99200), combat (99326-99840) and
  the first half of the turn step. Card-rule errors in those would not have been seen.
- The search for flags and functions covered `src`, `test`, `scripts`, `tools`, `docs` and `.claude`. `decks/` is not in
  the snapshot; the three deck names in finding 1 come from the primary checkout.
