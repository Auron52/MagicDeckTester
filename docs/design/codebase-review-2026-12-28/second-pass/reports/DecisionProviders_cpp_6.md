# DecisionProviders.cpp lines 76295-91553 (per-deck heuristics, part 6)

Read-only review of the snapshot. Nothing was built or run, so no finding is reproduced by a game.
READ = read in the code or docs. COUNTED = counted by a grep or script over the snapshot. INFERRED = my reasoning, not tested.
All line numbers are in `src/ai/DecisionProviders.cpp` unless another file is named.

**What the range holds (COUNTED).** 596 multi-line or one-line function bodies found by script (12,166 lines, plus a macro block of 24 Maze levers),
in this order: Melira Pod, Colossus Hammer, Clerics, Martyr Lifegain, Niv-Mizzet Combo, Lifegain Heliod, the burn decks, Shadowborn, Maze's End,
Blood Sun, the two Elves decks, Zombies, Storage Lands, Keep Mana, Donate, Cantrips.
235 distinct `MTG_*` names appear. A whole-tree scan of `src/` and `test/` found **no function in the range without a caller**.
The dead weight is in levers, not in orphaned functions.

## Summary table

| # | Finding | Kind | Changes play? | Effort |
|---|---|---|---|---|
| 1 | Blood Sun narrows menus by decision root but never tells the plan cache | bug | yes | S + A/B |
| 2 | Donate refuses every nonfetch land drop while it could cast Brainstorm, at any budget | bug | yes | S-M + A/B |
| 3 | Settled levers whose losing side can go | dead code | no | S each |
| 4 | Blood Sun prunes marked "not a dominance proof" also apply at large budgets | rule question | yes | S + A/B |
| 5 | The Grim Tutor family: 15 default-off flags over three versions of one rule | dead code after a decision | no | M |
| 6 | `ElvesScalingAdmit` builds string keys for every plan before a hash that does the same job | inefficiency | no | S |
| 7 | The Elves trial memo survives from game to game and ignores the job's flags | bug | rarely | S |
| 8 | Blood Sun recomputes the same board and hand facts by hand in many functions | refactor | no | M |
| 9 | Ten Blood Sun switches have two environment names each; most cannot be set per job | style | no | S |
| 10 | Donate `PutBackRanking` is one 154-line function with three amendments, and its comments are out of date | refactor, docs | no | S |
| 11 | The Elves cast order has ties | rule question | yes | S + A/B |
| 12 | Elves cast order: string scans and label building on every arrangement | inefficiency | no | S |
| 13 | Comments sitting above the wrong function | docs | no | S |
| 14 | Discard functions repeat the same scaffolding; how to split the longest functions | refactor | no | M |
| 15 | Diagnostics mixed into play functions | style | no | S |

---

## DecisionProviders_cpp_6-1. Blood Sun narrows its menus by decision root, but the plan cache is not told

- **Contract (READ).** `src/ai/DecisionProvider.h:1164-1169`, `EnumerationContextKey`: a provider whose narrowing reads "every input OTHER THAN THE STATE"
  must return a digest of it, and `BuildBreakpointKey` (`src/ai/TurnSolver.cpp:163523`) folds it. The comment says this keeps "a list narrowed under one
  context from being served under another". Only `GodsProvider` overrides it (:33638).
- **Violation (READ).** `BloodSunProvider` (`DecisionProviders.h:4984`) has no override. It reads the decision root in five places:
  - `BloodSunRevPriorityThisTurn` (:85597): `TurnSeq() == DecisionRootTurn()`; also `turncensus::t_probe`
  - `RevelationPriorityPackages` (:85898, root test at :85906)
  - `RevelationXAdmitted` (:86115-86117): root has Blood Sun, root turn
  - `CastTriggerTargetsOpponentOnly` (:87252-87254): root has Blood Sun, root holds a tutor
  - `OffersCastNow` (:87287-87290): the same, plus the nominal turn
- **The key does not cover it (COUNTED).** grep for `DecisionRootTurn|NominalTurn|BloodSun|HasBloodSunTutor` in `TurnSolver.cpp`: no use in a key builder.
  The context mix at `TurnSolver.cpp:131827` folds only whether a root is open and whether the budget is finite.
- **How it can go wrong (INFERRED).** The breakpoint plan cache `bpcache::t_plans` is cleared per game, and `ClearPerGameCaches` says "Within-game reuse
  across decisions is kept". A continuation list built for a *future* state (narrowed: no Ulamog cast, fewer Revelation X values) can therefore be served
  when the game *reaches* that state, where the provider would now offer the full menu. The main-phase memos are dropped per decision
  (`TurnSolver.cpp:132586`), so they look safe. The effect would depend on cache contents, which makes it hard to see in an A/B.
- **Change.** Override `EnumerationContextKey` with a small digest: is this the root turn, is it the root's nominal turn, does the root have Blood Sun,
  does the root hold a tutor, is this a bottom-trial game. Two other callers (`TurnSolver.cpp:137797, 137891`) return early on any nonzero key.
  Read what they switch off, and return 0 for the ordinary "at the root turn" context if that path matters.
- **Size** about 15 lines and one unit test. **Play:** may move Blood Sun only. **Risk:** more cache misses, so more units. **Effort:** S plus an A/B.
- **Check first:** `MTG_BP_ENUM_VERIFY` on a few Blood Sun games should report content differences if this happens in practice.

## DecisionProviders_cpp_6-2. Donate refuses every nonfetch land drop while Brainstorm could be cast

- **Evidence (READ).** `DonateProvider::LandPlayOffered`, :90085-90103, under `MTG_DONATE_BRAINSTORM_NEXT_DRAW` (default ON through
  `!DonateLegacySearchOn()`, :90056). If an unstaged Brainstorm is in hand and any untapped permanent makes blue, it returns false for every nonfetch land.
  The plan enumeration then skips the land (`TurnSolver.cpp:129574`, `:129600`). There is no budget condition, so this holds at unlimited budget.
- **The line it removes (INFERRED from costs in `cards.json`).** Three untapped lands including a blue one; hand: Island, Brainstorm, Illusions of Grandeur
  ({3}{U}) or Abyssal Persecutor ({2}{B}{B}). The natural turn 4 is land, then the four-drop, holding Brainstorm. The land is refused until Brainstorm is
  cast, and Brainstorm spends one of the four mana. The four-drop is then a turn late, whatever the budget.
- **Why it matters.** This is the "a line must be findable at large budget" rule. The lever was motivated by one hand (seed 81024, index 14) and first
  screened on 20 games with identical win turns (`docs/design/analysis-Donate.md:1983-1999`); `donate-keep-buckets.md:103` says it later passed paired
  and blind checks. I found no mention of the four-drop case in the grep hits I read.
- **Change.** Keep the intent as an order, not a refusal: prefer Brainstorm first, but leave the land on the menu. A narrower alternative is to refuse only
  when no other spell in hand becomes castable with the extra land. First write a scenario fixture for the turn-4 line above.
- **Size** about 20 lines. **Play:** moves Donate. **Risk:** the units this lever saves may come back. **Effort:** S for the fixture, M with the A/B.
- **Related.** The known-top fetch rule just above it (:90064-90080) is also a refusal, but it is limited to a hand with another suitable land.

## DecisionProviders_cpp_6-3. Settled levers whose losing side can go

I took "settled" from the comment, `docs/design`, or both. Deleting the off side is byte-identical. Every slot named also needs its line removed from both lists in
`src/ai/HeuristicArm.h`, and any unit test that arms it. Grep saved manifests first.

### Deletable now

| Lever (default) | Where | Why it is settled | About |
|---|---|---|---|
| `MTG_DONATE_PUTBACK_BUCKETS` (off) | :90231, used at :90744, :90897, :90932 | `donate-keep-buckets.md:100`: "OFF (superseded by the two rows below)" | 10 lines + one test arm |
| `MTG_DONATE_M2_ON_DAMAGE` (off) | :89912-89923, `GoldFishRunner.cpp` | `handoff-donate-2026-12-10.md:136`: superseded by main-2-only; measured 8 worse / 3 better | 20 |
| `MTG_LEGACY_DONATE_SEARCH` (off) | :90042 | restores the full pre-adoption search; every lever it feeds is documented ON "after paired and blind checks" | 6, and five defaults become plain `true` |
| `MTG_DONATE_BRAINSTORM_NO_SHUFFLE_FULL` (off) | :90251, :90903-90925 | a diagnostic; `analysis-Donate.md:1951-1966` moves on to `NEXT_DRAW` | 28 |
| `MTG_BLOODSUN_PLAN_PRICE`, `_PER` (off) | :87260 | `blood-sun-pipeline.md:2129`: changes no decision, adds time; the hand-off lists it for deletion. That doc says "kept until the USER rules", so mention it when deleting | 10 |
| `MTG_LHC_MARTYR_LATE` (off) | :79980, :80020 | A/B arm only; the USER adopted the final set on 2026-10-29 | 4 |
| `MTG_LHC_PAYOFFS_FIRST` (off) | :79984, :80139-80149, :80163 | same document, lines 389-391: "stay A/B arms (OFF)" | 16 |
| `MTG_LHC_HELIOD_BEFORE_PAYOFFS` (off) | :79986, :80071-80087 | same | 20 |
| `MTG_LHC_BALLISTA_SINK_WAIT` (off) | :79993, `ManaSinkActivationCounts` :80279-80294 | `HeuristicArm.h:721`: "Default OFF (USER adoption 2026-10-29, measured)" | 20, whole override goes |
| `MTG_LHC_MARTYR_CAST_LATE` (ON) | :79982, the hoist at :80052-80057 | USER adoption 2026-10-29; with it on, `early` in `LhcFixups` is always false, so the Martyr hoist never runs | 8 |
| `MTG_SHADOWBORN_FREE_INTENT_TAKE` (off) | :81899, `if` at :82255 and the rest of that function | USER 2026-11-03: never take a free Diabolic Intent (`analysis-Shadowborn Apostle.md:1002`) | 35 |
| `MTG_MAZE_ACTIVATE_FIRST` (off) | :83914-83937 | measured, no gain (`analysis-Maze's End.md:788, 891`: "stays OFF"). It implements a USER suggestion, so say so when deleting | 35 with its comment |
| `MTG_MAZE_FETCH_TIER_FULL` (off) | :83180, :84693 | replaced by `MTG_MAZE_FETCH_RANK_COND`, ON by USER ruling 2026-11-21 | 3 |
| `MTG_ELVES_NONEPAY_IDEAL` (off) | :88858-88861 | "the first build's rule"; reached only with the engine judge off or inside a trial | 3 |

**Flags on sound or approved folds.** Seven switches guard folds whose comments call them sound, or that the USER approved: `MTG_MIDRANGE_FIREBLAST_PAIR` (:80695),
`MTG_CB_FIREBLAST_PAIR` (:80709), `MTG_ONEDROPBURN_FIREBLAST_PAIR` (:81239), `MTG_MIDRANGE_LAVAMANCER_FUEL` (:80726), `MTG_ONEDROPBURN_LAVAMANCER_FUEL` (:81246),
`MTG_MIDRANGE_FIREBLAST_PAID` (:80759), `MTG_ONEDROPBURN_FIREBLAST_PAID` (:81259). The human and `MTG_UNPRUNED` gates already restore the full menu. Without the flags
the five pair and fuel overrides become one-line calls. `test/` names four of the seven, so check those tests.

### Agent trials with no result I could find on record

- `MTG_BLOODSUN_LOTUS_SAC_MANA3` (off, "blind trial", :87110). No mention in `docs/`, `.claude/` or `scripts/`. It alone keeps alive `BsLotusPairTooCostly` (:87116),
  `BsLotusPairLostMana` (:87131), `BsTutorSunRoutePays` (:87369), `BsLotusTutorSunRoute` (:87389) and `BsLotusSacCostly` (:87462): about 130 lines plus
  branches in `test_bloodsun_perf.cpp:603-668`. **The largest single deletion in the range.** Ask the Blood Sun session whether the trial finished.
- `MTG_DONATE_PONDER_CANTRIP_FIRST` (:90266, the body of `PonderOrder` :90555-90595, about 40 lines) and `MTG_DONATE_PONDER_KEEP_SHUFFLE` (:90271). Neither appears in `docs/`.
- `MTG_DONATE_T1_ISLAND_PONDER` (:90033, :90104-90115, about 18 lines). Works only with `MTG_DONATE_KEEP_BUCKETS`, which is off.
- `MTG_MAZE_TALON_LACKDROPS`, `_ATMOST1`, `_EFFECTIVE` (:83185-83188). Three variants, no result found in the Maze document by name.
  With all three off `MazeTalonOffered` (:83251) returns true at once, so its remaining lines never run.

### Not deletable: waiting for the USER or an A/B

- `MTG_MARTYR_MAIN_SPLIT` and `MTG_MARTYR_SPLIT_AMEND`. Listed under "OPEN USER DECISIONS" (`analysis-Martyr Lifegain.md:328`): the amended split was net +5 / -5
  and 4 slower games did not recover. If the USER says no, about 100 lines go (:77846-77966 and part of `CollectedActionAllowed`).
- `MTG_NIV_LOOKOUT_RULE2`, `_SERVANT`, `MTG_NIV_SERVANT_UNPAIR`: marked pending the USER. The first carries an unanswered "OPEN USER QUESTION" in its comment (above :79449).
- `MTG_NIV_ORDER_*` (five flags, :79132-79136, about 85 lines to :79204): "pending its A/B" since 2026-10-23.
- `MTG_ELVES_ORDER_VIS_FIRST`, `MTG_ELVES_ORDER_XROADS_LATE`: `analysis-Elves.md:1104` calls them "PROPOSALS for the USER, measured and not adopted".
- `MTG_DONATE_M2_ONLY`: a USER-requested experiment that slowed play by 0.32-0.36 turns (`analysis-Donate.md:1254-1265`). Confirm the USER has seen the result, then delete it with its five overrides (:89925-89955).
- `MTG_DONATE_CAST_ORDER`, `MTG_DONATE_KEEP_BUCKETS`, `MTG_BLOODSUN_BUCKET_DISCARD`, `MTG_COLOSSUS_BUCKET_DISCARD`: USER-owned order or bucket policies.

## DecisionProviders_cpp_6-4. Blood Sun prunes that say they are not proofs, yet apply at large budgets

- **Evidence (READ).**
  - `OffersCastNow` (:87272): on later turns Ulamog is not offered while the opponent is above 20 life. Comment: "a blind-quality-screened heuristic, not a dominance proof". Applies at every budget, unlimited included.
  - `CastTriggerTargetsOpponentOnly` (:87236): "a quality-screened heuristic, not a generic target equivalence". Every budget.
  - `RevelationXPruneActive` / `RevelationXAdmitted` (:86097, :86106): X values are dropped whenever `DecisionBudget() != nullptr`, which is every finite budget. A budget of any finite size never
    restores them; only `--budget-ms 0` does.
- **Why it matters.** The rule is that adding budget should fill in more lines. The third item is a cliff between "very large" and "unlimited", and a `--budget-ms 0` recovery check cannot see what it drops.
  Providers may prune, so whether the first two are acceptable is the USER's call. I found none of these flag names in `docs/`, `.claude/` or `scripts/`, so the USER may not have seen them.
- **Change.** Put the X rule into the existing Revelation waves (`revwave`): admit the preferred X values first and the rest in a later wave. Report the other two to the USER with their A/B numbers.
- **Play:** moves Blood Sun. **Risk:** cost. **Effort:** S to report, M for the wave.

## DecisionProviders_cpp_6-5. The Grim Tutor rule exists in three versions behind 15 default-off flags

- **Evidence (COUNTED).** `MTG_BLOODSUN_GRIM_*`: `PRUNE`, `REV_GATE`, `LAND_DROP`, `LAND_BOARD`, `TW_ANY`, `AMEND_LATE`, `V2`, six `V2_*`, `REV_MANA7`, `REV_EXEMPT_MULTI` are 15 on/off flags, all off; `REV_MANA` is a number.
  `PRUNE` and `REV_GATE` gate the other thirteen, so all are inert by default, because `TutorCandidates` (:86696) reads `grim` and `rev_gate` as false.
- **Code behind them:** readers :85615-85730 (about 115 lines) and rules :86441-86692 (about 250 lines), plus large parts of `test_bloodsun_perf.cpp`.
- **State of the decision (READ).** `blood-sun-pipeline.md:2266`: "amended + LATE" recovers every slower game and measured faster than ship with 13% fewer units, "no default chosen". The later V2 list was specified by the USER on
  2026-11-22 and built; `handoff-bloodsun-2026-11-22.md` says its A/B binaries were frozen. I found no V2 result in `docs/`.
- **Change.** Find or finish the V2 result, put the two finalists to the USER in one table, then delete the losers. If V2 wins, `BloodSunGrimAdmitImpl` and the three amendment arms go; if "amended + LATE" wins, V2 and its six arms go. Either way about 150-200 lines leave.
- **Until then** do not delete any of it. **Play:** none until a default changes. **Effort:** M.

## DecisionProviders_cpp_6-6. `ElvesScalingAdmit` builds string keys that its own hash makes unnecessary

- **Evidence (READ).** :87709-88039. For every plan with a scaled sink, step (2) builds a vector of strings (three `std::to_string` calls and several concatenations per action), sorts it, joins it, and uses the result as an
  `unordered_map<std::string, ...>` key. Inside each bucket the code then hashes the ordered actions with a cheap integer mix and compares plans exactly. The comment records one bucket of 215,000 plans, and the header comment a list of 240,928.
- **Also per action:** `ElvesSinkOf` calls `CardDatabase::Lookup(a.card_name.str())`, a lookup by name, and the outer loop repeats it for each action; `Row` stores the sink name as an owned `std::string`.
- **Change.** Drop the outer map. Mix the land name and the sink into the existing hash, keep the exact compare, and compare the sink as well when joining a class. Store the sink as the interned name. Look up each action's definition once per plan.
  Do not switch blindly to `a.def`: the comment at :87613 says the base card is wanted.
- **Size** about 25 lines removed, 10 changed. **Play:** byte-identical, since the partition is the same and the verdict is per row. **Risk:** low; `MTG_ELVES_SCALING_CENSUS` counts must match before and after. **Effort:** S. I have no profile, so the gain is unmeasured.

## DecisionProviders_cpp_6-7. The Elves trial memo outlives the game and ignores job flags

- **Evidence (COUNTED).** `t_elves_short_memo` (:88527) has four references, all in this file: the declaration, a find, a clear at 32,768 entries, and an emplace. `TurnSolver::ClearPerGameCaches` clears the neighbouring memos and explains why a reused worker must not carry one over; this one is missing.
- **Consequence (INFERRED).** The key (:88577-88585) holds the board, seed, phase and line, but no job identity. Two jobs in one batch with the same seed (d3 and d5, or two A/B arms) on one worker can share entries. The stored value is how many steps `ApplyPlan` drops, so an A/B lever that changes payment can be
  answered from the other arm. Trial units, if charged, would also depend on which jobs shared the thread. Default ON for Wellwisher Elves, off for Elves.
- **Change.** Clear it in `ClearPerGameCaches`, like `FluctKeepPayableClearMemo`. **Size** 4 lines. **Play:** should be identical except where a stale entry was served. **Effort:** S.

## DecisionProviders_cpp_6-8. Blood Sun recomputes the same facts by hand

- **The same land formula, four copies (READ).** "Mana a land adds, net of the lands it costs": `BloodSunRole` :85804-85809, `BloodSunTurnManaEstimate` :86426-86434, the `net` lambda in `BloodSunGrimAdmitImpl` :86536-86544, `BloodSunGrimV2Candidates` :86644-86650. Only the second treats a tapped entry as 0, which is easy to miss.
- **"Sum our lands' effective mana"** is written out in at least seven functions, for example :85862, :86338, :86416, :86546, :86637, :87034 and twice inside `RevelationPriorityPackages`.
- **Adding two mana costs field by field:** :86485 (`both`), :86601 (`bill`), :86997 (`fastbond_bridge_bill`). None adds hybrid or Phyrexian pips; harmless for these cards, but a trap to copy.
- **"Is this Grim Tutor?"** is a five-part parameter test in :86454, :86478 and :86584, and a name comparison in :85752, :86327 and :86176.
- **Names and parameters are mixed.** Blood Sun has the most name comparisons in the range: 54 of about 145 (COUNTED by regex). `RevelationPriorityPackages` finds a held Fastbond by parameter and a Fastbond on the battlefield by name, in the same function.
- **Per-call library scans.** `RevelationXAdmitted` (:86125-86141) walks the hand and the whole library comparing strings on every call, and `TurnSolver.cpp:52248` calls it once per X value.
- **Change.** One `BloodSunCensus` struct built once per call site (held, on board and in library counts, land mana, open drops), plus `BsNetLandMana`, `BsAddCost` and `BsIsGrim`. Pass the census into the X loop. Niv-Mizzet's `BuildNivCensus` (:78820) is a good model in the same file.
- **Size** about 150 lines removed, 60 added. **Play:** byte-identical if the tapped-entry difference is kept as a parameter. **Risk:** medium, because of such small differences. **Effort:** M. Do it after item 5, which removes two of the copies.

## DecisionProviders_cpp_6-9. Two environment names per switch, and no per-job slot

- **Evidence (COUNTED).** Twelve `MTG_LEGACY_BLOODSUN_*` flags. Ten are read as `EnvOn("MTG_X", true) && !EnvOn("MTG_LEGACY_X")` (:85626, :85632, :85638, :86019, :86099, :87072, :87246, :87248, :87278, :87280), so `MTG_X=0` and the legacy name do the same thing. The other two (:86119, :86786) have only the legacy name.
- **Cost.** None of these switches has a slot in `HeuristicArm.h`, so a batch manifest cannot set them per job and an A/B needs two processes. A file that mixes both styles also hides which switches can be tested together.
- **Change.** Remove the ten duplicate legacy names. Give a slot only to switches still under test, and delete the rest once accepted. Three of the pairs are named in `test/`.
- **Size** about 15 lines. **Play:** byte-identical at defaults. **Effort:** S.

## DecisionProviders_cpp_6-10. Donate's put-back ranking: split it, and correct its comments

- **Evidence (READ).** `DonateProvider::PutBackRanking` (:90741-90894, 154 lines) is one bucket sort followed by three separate amendments: the delve swap, the "two future cards" rule, and staging Illusions. Each does its own battlefield and hand scan, then the same erase-and-insert.
- **Out-of-date statements:**
  - :90753 "Keep this amendment separate and default off until its paired and blind screens finish". Its lever is ON by default (:90246).
  - :90737 header: "MTG_DONATE_PUTBACK_BUCKETS / MTG_DONATE_BRAINSTORM_DISCARD, proposed". The second is adopted.
  - `docs/design/donate-keep-buckets.md:104` calls `MTG_DONATE_FETCH_FIRST` "Inert while `MTG_DONATE_KEEP_BUCKETS=0`". `DonateBucketRank` reads it unconditionally (:90469) and now also serves Brainstorm and Dig, which are ON. An A/B arm built on that sentence would be wrong.
- **Two readers of one flag:** `DonateBrainstormNextDrawOn` (:90054) and `donatebuckets::BrainstormNextDrawOn` (:90246) are the same function twice.
- **Change.** Three static helpers taking `(state, rank, ranked)`; one `MoveTo(ranked, card, position)`; one flag reader; corrected comments. **Size** about 20 lines fewer. **Play:** byte-identical. **Effort:** S.

## DecisionProviders_cpp_6-11. The Elves cast order has ties

- **Evidence (READ).** `ElvesExplicitOrder` (:88626) ranks Llanowar Elves, Elvish Mystic and Fyndhorn Elves all 20, and Taunting Elf, Joraga Warcaller (unkicked) and Allosaurus Shepherd all 40. `ArrangeCastOrder` sorts with `stable_sort` on that key, so ties keep the inherited order.
- **Rule.** USER 2026-12-26: every item gets its own rank, no ties. The list was reviewed on 2026-12-06, before that ruling. It is live for Wellwisher Elves by default.
- **Change.** Ask the USER to confirm a full order for these six cards, then give them distinct ranks and add a unit test that no two cast entries share one. I would propose the listed order as it stands. The three mana Elves are interchangeable; the second group is not.
- **New next to providers.md item 3,** which covers decks relying on hand order generally: this list was meant to be complete. **Play:** may move Wellwisher Elves. **Effort:** S plus an A/B.

## DecisionProviders_cpp_6-12. Elves cast order: avoidable work on every arrangement

- **Evidence (READ).** `ElvesOrderKey` (:88662) compares the card name with up to 25 list entries as strings, for each action of each arrangement; `ActivationOrderRankForAction` (:88865) does the same for each activation. `ArrangeCastOrder` (:88680) builds the `rung` label with `std::string` and `std::to_string` (:88848)
  even when `MTG_ELVES_ORDER_PROBE` is off, and copies every candidate order before judging the first, which usually wins.
- **Change.** Build one table per deck from interned name to rank at first use. Build the label only when the probe is on. Generate candidates one at a time and stop at the first with no shortfall.
- **Size** about 40 lines touched. **Play:** byte-identical. **Effort:** S. Unmeasured: the trial `ApplyPlan` probably costs far more, so do this only together with item 7.
- **Splitting.** The function is 184 lines: classify, build candidates, judge by engine, judge by hand walk. Those are four natural helpers. The 173-line hand walk `ElvesOrderPays` (:88328) is now used only inside a trial or with `MTG_ELVES_ENGINE_PAY=0`; replacing that nested use would let it go, but may move play.

## DecisionProviders_cpp_6-13. Comments that sit above the wrong function

Inserted helpers have separated several rule comments, some quoting the USER, from the code they describe:

- :85822 "BLOOD SUN step 6: Diabolic Revelation's ordinary package order" is above `MayOpenRestrictedSecondMain`; it belongs to `RevelationClassOrder` (:85873).
- :86401 the B12 description of Grim Tutor's targets is above `BloodSunTurnManaEstimate`; it belongs to `BloodSunGrimAdmitImpl` (:86507).
- :86777 the USER's rule on Revelation X is above `BloodSunRevSunRedPackageOn`; it belongs to `RevelationPackageRestrict` (:86799).
- :86886 the B5 rule on casting Dimir Machinations is above the go-off flag; it belongs to `NeverCast` (:87267).
- :87320-87342 the 20-line land-drop rule is above `BsSunCastableWith`; it belongs to `LandPlayOffered` (:87482).
- :86306 the B3 target rules are above `BloodSunRevExplorationBridge`; they belong to `BloodSunTutorTargetCap` (:86356).
- :88269 the Elves ladder is described as "judged by ElvesOrderPays"; the engine trial is the default judge since `MTG_ELVES_ENGINE_PAY`.

**Change:** move the blocks. No code change. **Effort:** S. This matters more than usual here, because these comments are the record of USER rulings.

## DecisionProviders_cpp_6-14. Discard scaffolding, and seams for the longest functions

- **Discard functions (COUNTED).** 13 calls to `CleanupDiscardRankingCounted` / `WithOrder` end 12 per-deck shed orders in the range. The ones I read (Pod, Blood Sun, Zombies, Keep Mana, Donate) each repeat the empty-hand guard, the staged-card skip, `LookupCached` into a `defs` vector, a class array, a board census, quota counting and a final stable sort. The `at` cast lambda is redefined in several.
- **Change.** A small `DiscardView` (hand indices without staged cards, their definitions, own-board iteration) and a `BucketShed` helper that takes cards, tiers and tie keys. Keep each deck's rules where they are; they are USER-owned. Convert a deck only when someone is already editing it. Roughly 20-30 lines saved per deck. Byte-identical. Effort M overall.
- **A cheap readability gain.** 375 lines in the range contain `static_cast<std::size_t>` (COUNTED). A file-level `at()` or `Idx()` helper would shorten most of them.
- **Longest functions:** `MeliraPodProvider::CleanupDiscardCandidates` 584 lines (:76572), `ElvesScalingAdmit` 331 (:87709), `Retain` 325 (:91053), `ShadowbornProvider::CleanupDiscardShedOrder` 321 (:82803), `LifegainHeliodComboProvider::CleanupDiscardCandidates` 304 (:80321), `ShadowbornProvider::TutorCandidates` 225 (:82542).
  - **Pod** already has numbered sections. The board census, hand classification, dead-card tests and castability can become four functions sharing one struct. The hybrid and Phyrexian pip handling is written twice within 40 lines (the "Celes" colour test and `pip_masks`).
  - **`ElvesScalingAdmit`:** collect rows, census the attackers, group into classes, apply the band. The 45 lines of comment on Ezuri's pump belong above an extracted `EzuriCountAdmits`.
- **File split.** These deck blocks are contiguous and self-contained, so they suit the per-deck files proposed in providers.md item 8. Cantrips, Keep Mana and Donate at the end of the file look easiest; `CreatureBurnProvider`, `OneDropBurnProvider` and `MidrangeBurnProvider` share static helpers and should move together.

## DecisionProviders_cpp_6-15. Diagnostics mixed into play functions

- **Evidence.** `MTG_ELVES_SCALING_CENSUS`, `MTG_ELVES_SCALING_TRACE`, `MTG_ELVES_EZURI_TRACE`, `MTG_ELVES_CHOSEN_CENSUS` (its 94-line function at :88055), `MTG_ELVES_ORDER_PROBE` (read in two places), `MTG_ELVES_ORDER_TURNS` (:88692), `MTG_LOOKOUT_TRACE` (:79534), `MTG_COLOSSUS_DISCARD_FAN`, `MTG_SHADOWBORN_DISCARD_FAN`.
- **Problem.** In `ElvesScalingAdmit` the trace and census are roughly a quarter of the 331 lines, and the census makes extra work run (`ez_look`). `MTG_ELVES_ORDER_TURNS` and the two `_DISCARD_FAN` flags change play, although they are described as diagnostic or testing only.
- **Change.** Delete the ones whose investigation is finished: the scaling trace, the Ezuri trace and the order turns are the best candidates. Route survivors through the shared `TRACE` macro, as Elves' discard already does (:89201). Mark play-changing test switches with a common prefix.
- **Size** about 100-150 lines. **Play:** byte-identical at defaults. **Effort:** S.

---

## Checked and healthy

- No orphaned function in the range (whole `src/` and `test/`, comments stripped).
- The `EnvOn` convention holds. The two `getenv` reads (:87651, :88692) take values, not on/off.
- The no-greedy rule is respected in what I read: hooks restrict or order, and check human play and the unpruned gate. `OneDropBurnProvider`, `MidrangeBurnProvider` and `LifegainHeliodComboProvider` are clear and well argued.
- Martyr's sacrifice prunes, Niv-Mizzet's cantrip package and Keep Mana's buckets carry their USER rulings and results beside the code.

## Coverage

- **Read closely:** Blood Sun (nearly all of :85560-87545); Donate (nearly all of :89908-91000); Elves scaling admission, trial judge and cast order; Lifegain Heliod :79900-80320; Niv-Mizzet look order, Lookout and Servant rules; Zombies and Keep Mana discard; Midrange and 1 Drop Burn folds.
- **Skimmed:** the first third of the Pod discard; Martyr's splits and prunes; Maze levers, Talon and plan-order hook; Shadowborn's prune switches; scattered parts of Colossus Hammer.
- **Outline and flag census only:** Clerics; most of Colossus Hammer; Maze's win certificate, cast dominance and mana ranking (:84068-85560); most of Shadowborn (:81360-83140); `ElvesOrderPays`, `XCandidates` and the Elves discard; Keep Mana's search prunes and main-2 deferral; Cantrips (:91000-91553).
- **History:** I tried one `git log -S`; it ran past two minutes and I stopped it, so lever status rests on comments and `docs/design`, not on commits.
- **Line totals** for deletions are estimates from the outline, not a trial edit.
