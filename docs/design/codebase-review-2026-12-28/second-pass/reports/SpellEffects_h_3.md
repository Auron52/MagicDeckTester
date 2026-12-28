# SpellEffects.h, lines 29539-44307 (region 3)

Read-only review of the snapshot. All line numbers are `src/core/SpellEffects.h` unless another file is named. Nothing was
compiled or run, so "byte-identical" below is a reading of the code; confirm each with smoke when it lands.

**State of the region.** About 14,770 lines, of which 3,980 (27%) are whole-line comments, holding about 390 top-level items
(functions, structs, globals). I outlined all of them by script and counted each name across `src/`, `test/unit/`, `tools/` and
`scripts/`. The region is in fair health: almost every function has a caller, there are few hard-coded card names, and the executor and the rollout share these functions. The gains are in repeated code, settled levers, diagnostics mixed into effects,
and a few stale comments. There is no large block of dead code here.

## Findings, most valuable first

### SpellEffects_h_3-1. One helper for "damage or life loss to a player" (35 hand-written copies in this header)
- **Evidence (script count).** The sequence `-lifechange::ChangeNoEvents(...)`, set `opponent_lost_life_this_turn`,
  `MarkPlayerDealtDamage`, then `FireOppLifeLossWatchers` appears within 8 lines of itself 35 times in `SpellEffects.h`
  (20 with the `Mark` step), 6 in `src/ai/TurnSolver.cpp`, 3 in `src/core/EffectHandler.cpp`. In this region: 29876, 31360, 32572, 32792, 33798,
  34132, 39410, 39572, 43999.
- **The copies already differ.** 32572-32575 calls the watchers even when `damage_lost` is 0; 32792-32795 and 43999-44002 call the
  each-head form only when it is above 0. The event text also differs: 29861 re-checks `lifechange::LockedNow` to print
  the new life total, 33809 uses `before - damage_lost`.
- **Change.** Add `int DamageOpponent(state, player, amount, HeadScope)` beside `lifechange`, and `LoseLifeOpponent` for the
  15 copies without `Mark`. First pass: replace only copies that match exactly. Second pass: settle the differing ones against the rules.
- **Size.** Roughly 120-150 lines removed across the three files. **Play:** first pass byte-identical; second pass may move play.
  **Risk:** low, then medium. **Effort:** M.

### SpellEffects_h_3-2. The combo-off sinks: three settled levers guard one duplicated check
- **Evidence (read 43585-44128).** "Can I pay this sink and still pay the loop?" is written three times: `SinkKeepsLoopPayable`
  (43604-43615), `SpendSurplusOnDamageSinks` (43961-43986), `CrackCluesForCards` (44107-44117). Each has the same real trial on a
  state copy and the same pooled fallback, and each has its own default-ON lever: `MTG_COMBO_OFF_TLESS_TRIAL` (43597),
  `MTG_COMBO_OFF_SINK_TRIAL` (43961), `MTG_COMBO_OFF_DRAW_TRIAL` (44077; also used at about 44489).
- **The levers are settled.** `docs/design/combo-off-sweep-catalogue.md` and `analysis-Eldrazi Displacer Flicker.md` record why each trial
  replaced the pooled check, and that a fixture does not win with the draw lever at 0. A whole-tree grep finds no script or test that sets any of them.
- **Change.** Give `SinkKeepsLoopPayable` an optional "tap this source first" argument, call it from all three, delete the three
  levers. Keep the pooled fallback: it still serves `probe_pay == nullptr` (calls at 52435-52453).
- **Size.** About 45 code lines and 3 flags. **Play:** byte-identical at defaults. **Risk:** low; keep the two trace lines. **Effort:** S.

### SpellEffects_h_3-3. A comment promises autonomous play cannot be affected; it can
- **Evidence.** 43954-43960 says the damage-sink trial is "COMBO OFF ONLY" and that "autonomous play is byte-identical by construction".
  The gate actually used is `ComboOffExactApplyActive()` (`src/core/GameLogger.h:2144`), which is
  `g_combo_off_finish || (EdfExactExecutorOn() && !HumanPlayActive())`, and `MTG_EDF_EXACT_EXECUTOR` is default ON (`GameLogger.h:2122`).
  The comment names the other predicate, `ComboOffFinishActive()`. `GameLogger.h:2126` warns against exactly this confusion.
- **It is reachable.** The plan-apply call site `TurnSolver.cpp:96737` always supplies `probe_pay`, so with the lever on the real trial runs in autonomous search
  and rollouts. The same outdated claim is repeated at 44485-44489 and `TurnSolver.cpp:96731-96733`.
- **Why it matters.** A reader would skip a ground-truth run for a change here. The comment also calls the autonomous half "a separate, measured
  decision"; the exact-executor lever appears to have taken it, so check the catalogue's entry.
- **Change.** Rewrite the three comments to state the real gate. Comment only, no play change. **Effort:** S.

### SpellEffects_h_3-4. Defense of the Heart upkeep: a live path called "Legacy", and two copies of the trigger loop
- **Evidence (read 36597-36890).** `PerformUpkeepSacTutorLegacy` (36720-36821) is not legacy: it is the only path for every provider except
  `CreatureGivingProvider`, the one override of `CanRespondToSacTutor` (`DecisionProviders.cpp:26771`), and the fallback for that one.
  `PerformUpkeepSacTutor` (36826-36889) repeats its marker clearing (36838-36845 / 36746-36754), the intervening-if (36847 / 36756),
  the cover census (36849-36857 / 36769-36775) and the source sacrifice (36640-36650 inside the resolver / 36760-36765).
- **The two differ on purpose in one place.** The human chooser (36778) is consulted only in the Legacy loop. That is sound today: the response path is
  refused under human play (`DecisionProviders.cpp:26670`). One loop would make this visible instead of implied.
- **Change.** One loop: clear marker, check condition, census, build list, human choice, optional response taps, resolve. Rename.
  Keep the draw-flush difference: per trigger on the response path, all triggers together otherwise.
- **Size.** About 60 lines. **Play:** intended byte-identical. **Risk:** medium (trigger scope and census order). **Effort:** M.
- **Related.** 36726-36734 scans the battlefield only to warm `Card::m_def`, because that cache pointer takes part in state equality
  ("can affect memo hits/work budgets"). Exclude `m_def` from `Card`'s defaulted `operator==` (`Card.h:693`) or fill it at
  creation, and both this loop and the uncached `Lookup` at 36610 go. That may move budgeted play; do it as its own change.

### SpellEffects_h_3-5. About 100 lines of Goblin Lackey logging inside the combat trigger
- **Evidence (read 33357-33490).** `FireCombatDamageCheatIntoPlay` is 290 lines; `MTG_LACKEY_TRACE` (33357-33370, 33412-33418) and
  `MTG_LACKEY_PREF` (33383-33389, 33419-33490) are print-only. The second counts copies of "Muxus, Goblin Grandee" (33463) and builds
  an affordable-cards string. Grep over `src test tools scripts docs .claude`: no reader outside this function, only
  `docs/design/lackey-put-ranking.md`, `handoff-matron-combat.md` and `main-phase-classification.md`, plus a comment at `TurnSolver.cpp:156137`.
- **Change.** Delete both. If you want to keep the ranking study repeatable, move the second to a non-inline function in `SpellEffects.cpp`.
  Keep the forward declaration at 33117, but fix its comment (33115): it says "solely" for this diagnostic and "never by game logic", yet `ProjectEtbDestroyK` (33162) uses it.
- **Size.** About 100 lines, 2 flags. **Play:** none. **Effort:** S.

### SpellEffects_h_3-6. Settled default-ON levers whose losing side can go
`static const` reads with no script or test that sets them (whole-tree grep), unless noted.

| Lever | Read at | What goes | Note |
|---|---|---|---|
| `MTG_TECTONIC_ORDINALS` | 32612 | the old "first trigger takes the pin" branches: 32663-32668, 32773-32777, 32873-32878, `SpendPins::on` | also a heurarm slot; update `GameState.h:2131-2135` and `TurnSolver.h:2204` comments |
| `MTG_COMBAT_STABLE_SOURCES` | 33321 | the index-based loop 33561-33575 and two `if (stable)` tests | loop reads indices that a trigger can shift; shared by other sites, remove everywhere at once |
| `MTG_ATTACK_TAP_BEFORE_PUMP` | 33701 | 2 lines | a rules fix; OFF is the wrong rule |
| `MTG_TAP_BURST_RESERVE_EXACT` | 41270 | reader and one test | comment says pure prune, same results either way |
| `MTG_UNTAP_BURST_SEED` | 41301 | reader and one test | OFF credits mana that cannot be made |
| `MTG_UNTAP_BURST` | 41336 | reader | OFF restores a missing ability; also named in a comment at `DecisionProviders.cpp:11700` |
| `MTG_REFLOAT_WILD_C`, `MTG_EDF_LOOP_DRAW` | 42902, 44064 | readers and slots | `test/edf_refloat_ab.sh` and `test/edf_finish_ab.sh` set them; both compare states already adopted, so delete them together |

- **Keep for now:** `MTG_SPASM_UNTAP_LITERAL`, `MTG_FILTER_FEED_STRICT`, `MTG_FEED_FILTER_FIRST`, `MTG_ORCHARD_LAST_PRIORITY_TAP`, `MTG_DOTH_FOLDS`. They are adopted,
  but their removal reaches the payer or `DecisionProviders.cpp`; do it with the payment work.
- **Size.** About 80 lines here. **Play:** byte-identical at defaults. **Risk:** low. **Effort:** S each, M together.

### SpellEffects_h_3-7. Default-OFF levers: which are dead and which are not
- **`MTG_TECTONIC_KEEP_LAND` (32843-32860): deletable.** `docs/design/placeholder-card-reads.md:99-100` and `analysis-Giants.md:2047, 2070` record "no
  measurable effect" and that it stays off. Also slot `HeuristicArm.h:745` and `1983`. About 18 lines. `analysis-Giants.md` calls it a coordinator's
  call, so mention the deletion to the user.
- **`MTG_FLOAT_COMMIT_NET` (43112-43118, 43136-43148): probably deletable, not alone.** With it Hinata measured 5 slower / 2 faster against 6 / 1 without
  (same document, line 69), and lines 101-102 say the real fix is a sequence-aware commit, not this pip total. Remove it when `MTG_PLACEHOLDER_MANA` is redone.
- **`MTG_OMNITOOL_M2` (35682; `DigSecondMainLive`, 35671-35708): not dead by itself.** `docs/design/omnitool-restricted-second-main.md:9` records a
  user ruling: not needed "without Omnitool". Leave it unless the user agrees to drop it.
- **Play:** none (all off). **Effort:** S.

### SpellEffects_h_3-8. Small deletions with no caller
Whole-tree word grep (`src test tools scripts docs`); every other hit is a comment or a document.

| Item | Lines | Note |
|---|---|---|
| `ApplyConvokeTaps` | 30484-30487 | comments in `TurnSolver.h:656`, `TurnSolver.cpp:51722, 97837` and here at 30396 still name it; the live ones are `ApplyConvokeTapsEx` and `ApplyConvokeTapsForCard` |
| `ConvokePipColorOf` | 30623 | |
| `TopLibraryMV` | 42365-42374 | the comment claims planner, rollout and executor use it |
| `ExileTopLibrary` | 42376-42382 | |
| `StageTopLibraryCard` | 42384-42398 | the comment says it is shared by `EffectHandler` and `apply_one`; the comment at 5833 also cites it |
| `UntapManaSources` | 42771-42795 | replaced by `RitualUntapSources`; two design documents still list it as live |
| `g_attack_put_pin_miss` | 38166, 38221, comment 38156 | incremented, never read or printed; either print it or drop it |
| duplicate forward declarations | 31906-31907 | could go by moving 33722-33773 above 31911 |
| `FireAttackCreateTokens` overload | 38389-38392 | only unit tests use it (`test_spirits_cards.cpp`, `test_spirits_millicent.cpp`); change those calls to pass `-1` |

- **Size.** About 85 lines. **Play:** none. **Risk:** very low. **Effort:** S.

### SpellEffects_h_3-9. Shared helpers for four scans written out by hand
Script counts within the region:

| Pattern | Copies | Examples | Helper |
|---|---|---|---|
| Loop over attacker indices with a range test and a controller test | 31 | 31692, 31758, 31800, 32024, 32080, 32346, 32371, 32757, 33042, 33566, 33585, 33596, 34022, 34035 | `ForEachAttacker(state, controller, idxs, n, fn)` |
| "Any of these subtypes, or all types" | 10 here, 17 in the file | 31713, 31765, 33899, 34002, 38456 | `MatchesAnySubtype(perm, list, empty_means_all)` |
| Find a permanent or its definition by number | 12 | 29672, 29693, 29703, 29741 (four in one function), 30292, 43483, 43546 | `FindPermanentByNumber`; only `RefindPermanentByNumber` (220) exists |
| Clear `equipped_to` and `aura_attached_to` on leaving | 23 in the file | 29602, 38414 | belongs to the first review's leave-the-battlefield helper (rules 2) |

- **Watch out.** The subtype copies are not all equal: 32359 tests only `CardHasSubtype` and skips `AnimatedAllTypes()`, while its neighbours at 31735 and
  32500 test both. By the rules an animated all-types land
  (Mutavault) attacking beside Dwynen is an attacking Elf and should count, so this looks like a small rules bug. Its projection at 32446 has the same omission, so
  the two agree; fix both together. I did not check which decks hold both cards.
- **Loops that must stay different:** those whose body can change the battlefield. `ForEachAttacker` must re-read the size or be used only for read-only and pump bodies.
- **Size.** Roughly 200 lines. **Play:** byte-identical if each copy keeps its flags. **Risk:** low-medium. **Effort:** M.

### SpellEffects_h_3-10. `ApplySacCreatureOutlet` (442 lines) should be split
- **Evidence (read 29667-30108).** One function does source lookup, X choice, victim choice, removal, payoff copying, mana, damage, life, tokens, draw,
  self-pump, target ranking for haste or shrink, land destruction, death triggers, combat prevention, and infinite-life detection. The definition is looked
  up at 29672 and again, identically, at 29703. The victim's facts are captured twice in the same six statements (29785-29790 and 29822-29826).
- **Change.** Extract `ResolveSacVictimAt(idx)` returning a `SacrificedVictim` struct (card, token flag, counters, owner, last-known power, death trigger), used by
  both branches; `RankOutletCreatureTargets` (29924-30014); `DetectPersistInfiniteLife` (30086-30107). What is left reads as cost, then effects.
- **Lookup note.** The second lookup may be a safety step around the chooser call; keep one re-lookup only if a chooser can change the board.
- **Also.** `ApplySacCreatureOutletBurst` (30288) and `ApplyPersistLoop` (30328) call it per iteration, so each pass repeats all four source scans and copies `mana_color`
  and `tsub` (29839, 29850). `CardParams` lives in the database, so those two can be references.
- **Size.** Net about -50 lines. **Play:** byte-identical. **Risk:** medium; order of effects matters. **Effort:** M.

### SpellEffects_h_3-11. Strings and vectors built on rollout paths with nobody listening
- **Evidence (read).** These are used only for events or human prompts but are built always: `src_name` at 32362 and 32386; `sub` and `name` copied into `Src` at
  32477-32487; `Spec` at 38438-38467 (three string-vector copies and two strings per source); `TokenSpec` at 38323-38359; `names`/`gone` in
  `ApplyAnnihilator` (32033-32057) and `ApplyAnnihilatorToDeclaredHeads` (31969); `names` at 33041-33050; `src_name` at 36638 and 36758.
  `FireCombatDamageCheatIntoPlay` already shows the right pattern: it passes `InternedName` and converts only at the prompt (33584-33604).
- **Change.** Hold `const CardParams*` plus `InternedName` instead of copies; call `.str()` inside the sink test. The pointers stay valid
  when tokens reallocate the battlefield.
- **Benefit.** Not measured. These run only when the attacking deck has the card, so expect a small gain on token and attack decks, none elsewhere.
- **Size.** About 40 lines touched. **Play:** byte-identical. **Risk:** low. **Effort:** S.

### SpellEffects_h_3-12. Two rules for when an event may be printed
- **Evidence (script count over `if` lines naming `g_play_event_sink`).** 41 also test `!g_tap_speculating`; 29 do not: 30021, 30031, 32364, 32392, 32414, 32509, 32576, 32796,
  32902, 32982, 32994, 33018, 34321, 34498, 34580, 34702, 34940, 35076, 35093, 36105, 36311, 36710, 36952, 38525, 39818, 43188, 43538, 44004.
  In `ApplySacCreatureOutlet` one effect uses both (29854 guarded, 30021 and 30031 not).
- **Risk today.** An unguarded site reached inside a speculative payment would print an event that did not happen. I did not find a case that does: the comment at 34796 says the sink is null in search and rollouts,
  so only human or logged games are exposed.
- **Change.** `inline bool EventsVisible()` for both tests, used everywhere. **Play:** none; viewer log only. **Effort:** S (mechanical).

### SpellEffects_h_3-13. Attack-created tokens: only the last one is tapped under a token doubler
- **Evidence.** 38366-38370: after each `CreateToken`, only `battlefield.back()` is set tapped. The comment at 38363-38366 admits it "taps only the last replica of
  each group ... separately questionable". `FireMilitiaPrideTokens` (38133-38142) does it correctly, one token at a time.
- **Reach.** `attack_creates_tokens` cards: Adeline, Hero of Bladehold, Geist of Saint Traft. Doublers: Doubling Season, Parallel Lives,
  Primal Vigor. A scan of `decks/*/*.txt` and `*.cod` finds no deck with one of each, so nothing is wrong in play today.
- **Change.** Tap the tokens from `first` onward that match the created name: the same loop already runs at 38377-38380 for the exile list.
- **Size.** About 5 lines. **Play:** byte-identical for current decks. **Effort:** S.

### SpellEffects_h_3-14. `ResolveSoloTargetTrick` (352 lines): two duplicate parts
- **Evidence (read 40446-40797).** The "rank own creatures by printed power" block is identical at 40606-40618 and 40765-40777. The "best own attacker, else any"
  pair is at 40494-40495 and 40596-40597. 40736-40737 looks the same definition up twice in one expression.
- **Change.** Extract `RankStriveExtras`, `BestTrickRecipient` and `ResolveTrickTargetIndex` (40452-40566); reuse one definition pointer.
- **Note.** The strive ranking is a fixed engine choice by printed power, with ties by board order. The first review does not list it. If a deck strives
  inside the search window, the extras should be in the plan or come from the provider. I did not trace whether they are.
- **Size.** About 35 lines. **Play:** byte-identical for the extraction. **Effort:** S-M.

### SpellEffects_h_3-15. `PayFromPool` pays generic with any-colour mana before single colours
- **Evidence.** 33637-33638 spends colourless, then `wild`, then white, blue, black, green, red. The comment (33646-33652) explains it was
  designed to keep red for red pump costs. It is now also used by the payer (`ManaPayment.cpp:6214, 6536, 7688`), a provider (`DecisionProviders.cpp:42836`), and pump costs of any colour.
- **Failure shape.** Pool {W, any}, cost {1}: it spends the any-colour mana, leaving W, so a later {U} is refused though W could have paid. Most callers work
  on an estimate, so the effect is a missed option rather than an illegal payment.
- **Change.** Decide with the payment work: single colours not needed later first, `wild` last. **Play:** may move play. **Risk:** medium. **Effort:** S plus an A/B.

### SpellEffects_h_3-16. `ApplyFirebreathing`: repeated work, and a stale description
- **Stale text.** The header comment (before 33657) says "The real mana sources are NOT tapped" and that the parameters "exist only on Scourge/Lathliss". Taps are real when
  `payer` is set (33917-33973), and `cards.json` has 19 lines with `firebreathing_cost` or `team_pump_cost`.
- **Structure (249 lines).** Each activation rescans every attacker and the whole battlefield, and repeats the team-pump match (33898-33905 / 34001-34004). Extract
  `TeamPumpAffects(def, perm)`, `BestPump(...)`, `PayPump(...)` (33917-33973) and the pay-life finish (34019-34060).
- **Play:** byte-identical. **Risk:** low-medium; this code has fixed two past crashes (comment 33928-33934). **Effort:** M.

### SpellEffects_h_3-17. `CastOffSuspend` (265 lines) repeats the "count this cast" step
- **Evidence.** 34489-34497 (rebound) and 34541-34554 (suspend, kinship) are the same: lower `casts_remaining_this_turn`, apply `max_casts_after`,
  add to `spells_cast_this_turn` and `mv_cast_this_turn`. The three kinds of arrival are separated by early returns and `from_suspend` tests.
- **Change.** Extract `NoteFreeCast(state, def)`, then split into `CastReboundCard`, `CastSuspendedSpell` and `CastSuspendedPermanent`.
- **Possible bug, latent.** For a kinship call (`from_suspend` false) that is direct damage, `FireOnCastTriggers` runs at 34559 and again at 34588. The kinship call is at
  63715; I did not check whether it can supply a burn spell. If it is creature-only, add an assertion.
- **Size.** About 15 lines. **Play:** byte-identical. **Effort:** S-M.

### SpellEffects_h_3-18. Minor items
1. `MTG_SAC_TRACE` (34993-34994) uses raw `std::getenv`, the only such read in the region; use `EnvOn`.
2. Hard-coded names in effects: `"Mountain"` at 34318 excludes other Mountain-type lands from floating mana before a Fireblast sacrifice, though `FireblastMountains` (34169)
   accepts them by subtype. Use the land's mana ability. May move play for a deck with such lands.
3. Fixed ceilings: `kEotFaceUpMaxCands = 7` (37553, applied at 37564) silently drops face-down creatures past the seventh at every budget, and `kTectonicMaxOrdinals = 4`
   (32609) leaves later copies on the default. The project rule is no widths; at least count when they are hit.
4. `FireblastMountains` (34163) and `WalkBuybackIslands` (34184) are the same function with a different subtype: `OwnLandsWithSubtype(state, controller, sub)`. About 10 lines.
5. `ApplyBattleCry`, `ApplyAnnihilator` and `ApplyAttackExileDefenderTop` each have a "declared heads" twin for the owned-stack path (31932, 31998). Their bodies differ for good
   reason (per-head totals), so this is a note, not a merge request.

## A split that would help more than any single item
The region divides cleanly by subject, and one third of it is comments. Suggested headers, in file order: sacrifice outlets (29539-30390), convoke and madness (30390-31170),
attack triggers (31460-33110 with 38088-38485), firebreathing (33610-34062), alternative costs and suspend (34140-35185), upkeep (35189-36960),
combat power and toughness (36967-37300), end-step and day/night (37455-38050), tricks and coin flips (39028-40800), scaled mana and land bonuses (40855-42360),
Soulfire and refloat (42408-43460), blink loop (43477-44307). It makes no build faster by itself, because every file still includes all of them; its value is
finding things. Do it only after in-flight branches land: it conflicts with everything.

## Checked and healthy
- Attack triggers pass indices, tokens and `declared_n` consistently between `GameEngine.cpp:1995` and `TurnSolver.cpp:99608`.
- `FireAttackPutFromHand` and the stable half of `FireCombatDamageCheatIntoPlay` correctly re-find permanents by number after triggers.
- Projection twins (`CountAttackLifegainTeamPump`, `CountAttackThresholdTeamPump`) match their appliers on the terms I compared.

## Coverage
- **Whole region:** outlined by script (name, size, name-use count); flags, names, scans and event guards counted by grep.
- **Read closely (code; most comments skipped):** 29568-30388, 31686-32095, 32333-32590, 32739-32910, 32969-33075, 33155-33260, 33316-34062, 34141-34340,
  34458-34722, 35565-35708, 36597-36890, 38088-38480, 40446-40797, 41332-41360, 42365-42398, 42771-42795, 43094-43157, 43595-44300.
- **Not read beyond the outline:** convoke and madness (30390-31170), Pod, blink and transmute (31174-31460), `ApplySacForMana` (34891-35115), upkeep counters and echo
  (35716-36590), end-step face-up and day/night (37455-38060), legend rule and exile-all (38503-39020), draw pings and Keranos (39164-39600), coin flips and doubler payment
  (39670-40240), scaled dorks and land bonuses (40855-42360 apart from the lines above), `SoulfireDig`, most of the refloat path, `ApplyBlink`.
- **Counting limits:** pattern counts come from regular expressions over a few lines, so read them as close, not exact. Caller counts are by name, so overloads share one count.
