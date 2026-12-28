# Review: deck providers and flags (snapshot 4df8cc9d7)

Read-only. Nothing was built or run. Labels: MEASURED = counted or replayed by a script over the source; READ = read in the code or docs; INFERRED = my reasoning, not checked by running.

**Routing replay.** I extracted the conditions of `DetectDecisionProvider` (`src/ai/DecisionProviders.cpp:39918-41306`), translated them to Python and evaluated them over `cards.json` and the 86 decklists. It gives each of the 86 decks its own distinct provider, so I trust it for the what-if numbers below. The scripts are in `/tmp/route.py` and `/tmp/r2.py` (temporary).

## Recommendations, ranked

### 1. Let a deck declare its provider; keep card detection as a cross-check
- **Kind:** safety, simplification
- **Evidence**
  - Routing is about 90 card-parameter conditions followed by an ordered chain of about 85 `if (...) return g_x;` lines. A comment at the top says each signature is exclusive ("verified"). It is not: with its own rule removed, 75 of the 86 decks route to another deck's provider and only 11 to Generic (MEASURED). A new deck should therefore expect to be misrouted at first.
  - One edit is enough to change provider. For 85 of 86 decks, adding one card from the pool within the deck's colours reroutes it; the median is 69 such cards per deck (MEASURED). Examples: Burn + Arid Mesa -> AntiLifegain; Burn + Aether Vial -> Vial; Knights + Accorder Paladin -> WhiteKnights; Goblins + Scourge of Valkas -> Dragons.
  - Cutting one card does it for 11 decks: Auras, Blood Sun, Bruna, Burn, Dragonstorm, Firebreathing, Hinata, Midrange Burn, Modern Auras, Slivers, Triple Triad. Slivers without Aether Vial and Burn without Searing Blaze both fall to Generic (MEASURED).
  - `MTG_PROVIDER_DECK` (`DecisionProviders.cpp:41308`) protects `deck_compare.py` and the tourney scripts. The analyzer, viewer, mulligan and value-leaf generators and a hand-edited list have no pin. It is also one value per process, so one batch cannot pin two base decks.
- **Cost today:** misroutes are recorded in 21 `analysis-*.md` files. Each new deck needs new conditions plus a hand-chosen position in the chain.
- **Change:** store the provider name beside the deck (a `"provider"` key in `<deck>.profile.json`, or a small sibling file). `Decklist` has no path or provider field today (`src/deck/DeckLoader.h:6`), so `DeckLoader::LoadFromFile` would fill one. `SelectDecisionProvider` uses pin > declared > detected, and an unknown name is a hard error. Detection stays for undeclared lists and prints a line when it disagrees. Add an optional per-job `provider` to the batch manifest. New decks then need no detection rule.
- **Already on file:** `deck-onboarding-hardening.md` section 5 suggested "data-driven archetype binding" in July and it was not built. New here are the measurements and the declare-first design. It fits the USER's rule that every deck owns a provider.
- **Benefit:** removes the misroute class for shipped decks and their edits.
- **Risk:** no play change if each declared name equals today's detected one. Archived `v1-*` lists need the key too.
- **Effort:** M. **Verify:** declared == detected for all 86 decks, then byte-identical smoke.
- **Conflicts:** `shrines-analysis` and any onboarding branch touch the chain (small conflicts).

### 2. Make the routing check a gate that runs before CI
- **Kind:** process
- **Evidence**
  - `scripts/provider_audit.py --check` is called by no script or tier; it is only an instruction at `.claude/skills/analyze-deck.md:421`.
  - `verify_deck.py`'s `gate_provider_policy` (line 571) already runs a batch that prints `provider=<name>`, but it reads only the RED-FLAG lines. A deck on the wrong provider passes.
  - The full routing table is a unit test (`test/unit/test_pirates_provider.cpp:221`). That file is not in `mtg-regression-test` (`CMakeLists.txt:780`), so smoke and regression never run it.
  - Eight commits since 2026-11-29 only add a forgotten deck to that table: 6728e7cfd, 863fc62a8, 8513f5506, 697163df5, d99ec76c9, 624cd6192, 035bc956f, dfe715b8e. Four of them name a CI failure.
  - The Beasts ledger (`analysis-Beasts.md:264`) says the global `--check` exits 1 because of the known Landfall and Selesnya policy flags. A check that is always red hides a new failure. (READ; I did not run it.)
- **Change:** (a) add a `provider_routing` finding to `verify_deck.py` from the output it already has: fail on Generic, a shared provider, or a mismatch with the declared name; (b) move the routing test to its own small file in `mtg-regression-test`; (c) give `provider_audit.py` separate exit codes for routing and for policy flags.
- **Benefit:** misroutes and missing table rows are caught locally instead of on the shared branch.
- **Risk:** none to play. **Effort:** S. **Verify:** delete one table row locally and confirm the regression target fails.
- **Conflicts:** `shrines-analysis` adds a table row.

### 3. Break cast-order ties by card name for every deck, through one hook
- **Kind:** simplification (changes play)
- **Evidence**
  - `CastOrderLessRanked` (`src/ai/ManaPayment.cpp:5198`) leaves equal ranks in plan order, which is hand order, unless the provider opts in.
  - There are two opt-in hooks for the same thing, `CastOrderTotalByName` (`DecisionProvider.h:2034`) and `CastOrderTiesByName` (`:2387`). An integration note of 2026-10-15 in the comparator says to unify them; that is still open.
  - Both default to false. Of 87 concrete providers, 34 have no cast order of their own and 26 have one but use neither hook (MEASURED by scanning class bodies). So about 60 can still order tied casts by draw order, though some of the 26 may already give every card its own rank.
  - USER, 2026-10-14: "Let's fully order the cards in each list inasmuch as possible. I don't like the randomness of choosing the order." The 2026-12-26 rule repeats it for drafted orders.
- **Change:** one hook, default true. Any deck whose A/B says otherwise opts out by name with a stated reason.
- **Benefit:** the same board plays the same way whatever the draw order, and a new deck complies without extra code.
- **Risk:** changes play and ground truth for many decks. Name order is arbitrary, so some decks may get slower. The code records one such case: a Scourge of Valkas / Lathliss swap cost a turn (comment in the comparator). Cast order is USER-owned, so per-deck results go to the USER.
- **Effort:** M. **Verify:** unify the hooks first (must be byte-identical), then flip the default in one pooled held-out A/B over the affected decks.
- **Conflicts:** any branch drafting a cast order. Shrines already opts in.

### 4. Enforce the stated conditions of the root's pruning defaults
- **Kind:** safety
- **Evidence:** several root hooks remove options for every deck, and state in a comment when that stops being correct. Nothing checks the condition.
  - `OffersLifegainOpponentTarget`, default false (`DecisionProvider.h:~3192`): "IT STOPS BEING DOMINANT the day a list pairs one of these cards with an opponent-lifegain payoff ... the default would silently hide that line."
  - `SpellCastEmblemTarget`, always face (`:2776`): "A deck with damage/death payoffs must override this."
  - `OffersExertTokenActivation` false (`:2935`), `OffersTuckRemovalCast` false (`:3072`) and `OffersJitteNonCombatModes` false (`:3217`) are USER rulings, some made with a particular deck in mind.
  - No provider overrides any of these five (MEASURED). No shipped deck breaks the lifegain condition today: only Anti-Lifegain has the flip, and it holds no "target player gains life" card (MEASURED). This is a trap for the next deck, not a current bug.
- **Change:** extend the registry in `ProviderHeuristicRequired.{h,cpp}` with a second kind of entry: prune, triggering parameter, and the parameters that invalidate it. A deck holding both gets the existing RED-FLAG line, which `verify_deck.py` already blocks on. The defaults themselves stay as the USER set them.
- **Benefit:** a new deck is told when an inherited prune no longer holds.
- **Risk:** none to play. **Effort:** S-M. **Verify:** unit test with a synthetic list (Tainted Remedy + Heroes' Reunion) that must flag, and all 86 decks that must not.
- **Conflicts:** none found.

### 5. Retire settled levers in batches, and stop the growth
- **Kind:** simplification
- **Evidence (MEASURED)**
  - 3,247 distinct `MTG_*` names in `src/`. The backlog doc counted 290 on 2026-07-30 and about 714 in early September.
  - Of those with a single `EnvOn` default, 1,699 are on and 1,051 off. About 631 of the off ones do not look like instruments by name, and 440 of the 631 appear in no test, script, tool or skill.
  - 107 names start with `MTG_NO_` or `MTG_LEGACY_`.
  - `DecisionProviders.cpp` had 400 flag names on 2026-10-17 and has 1,044 now.
- **Settled by their own comments (READ)**
  - `MTG_PB_STRAND_FOLD` (`TurnSolver.cpp:38254`): "measured NOT exact ... Not exact => not shipped".
  - `MTG_RESERVE` (`SpellEffects.h:58789`): "SUPERSEDED by whole-turn batch pre-payment".
  - `MTG_AL_BP_CONDEMN` (`DecisionProviders.cpp:13786`): "MEASURED INERT ... NOT adopted".
  - `MTG_LADDER_EMULATED` (`TurnSolver.cpp:151300`): `per-deck-levers.md` lists the emulated ladder as dead.
  - `MTG_MINOTAUR_DISCARD_*`: about a dozen variants beside the adopted `MTG_MINOTAUR_EV_DISCARD`.
- **Not candidates:** `MTG_UNPRUNED` / `MTG_UNPRUNE` (the backlog doc says keep), and levers waiting on the USER (list below).
- **Change:** delete one family per commit, starting with the five above. For growth, have `cmake/FlagRegistry.cmake` or a small script report flags with no `DEFAULT` comment and no mention outside `src/`, so each onboarding ends with its own cleanup.
- **What is new:** backlog items D1/D2 required asking the USER first. CLAUDE.md now says an agent's own dead lever is simply deleted.
- **Benefit:** fewer branches in hot hooks, smaller files, and a flag list someone can review.
- **Risk:** deleting an off branch cannot change default play. A manifest or fixture that names the flag will fail, so grep `test/` and `scripts/` first.
- **Effort:** S per family, L overall. **Verify:** byte-identical smoke per batch.
- **Conflicts:** high for families in active decks (Cyclone, Blood Sun, Panglacial, Shrines). Start with old ones.

### 6. Three per-job flags are accepted and do nothing
- **Kind:** bug (measurement)
- **Evidence:** `FREE_EQUIP_MANDATORY`, `P17_INWIN_ANYLEAF` and `P17_LEAFLESS_READ` are still in the slot enum and name table (`src/ai/HeuristicArm.h:294, 897, 900` and `:1515, 2101, 2104`), but no code reads them. The only other mentions in `src/` are two comments in `TurnSolver.cpp` about the retired equip flag.
- **How it is reached:** a manifest with `"flags": {"MTG_P17_LEAFLESS_READ": true}` passes `heurarm::SlotOf` (`BatchRunner.cpp:979`), which rejects only unknown names, and the job then plays the baseline. The header's own comment calls this the failure that "corrupts an A/B". Setting it in the environment gives no warning either, because `FlagRegistry.cmake` whitelists every `"MTG_..."` literal in `src/`, including the name table. `docs/design/sampled-gate-ladder.md:12` still cites this flag as part of a result, so a rerun is plausible.
- **Related:** `MTG_BOARS_FETCH_PIPS` and `MTG_FETCH_RANK_PIPS` share one slot with different defaults (`DecisionProviders.cpp:782` and `:6276`). A per-job `MTG_FETCH_RANK_PIPS` override also drives the Boars lever, and `MTG_BOARS_FETCH_PIPS` cannot be used in a manifest (it throws).
- **Change:** delete the three slots. Add a build-time or unit check that every slot has a reader outside `HeuristicArm.h`. Give Boars its own slot, or state that sharing is intended.
- **Risk:** none to play. **Effort:** S. **Verify:** a manifest naming a removed flag must throw.
- **Conflicts:** `HeuristicArm.h` is edited on most branches (line-level).

### 7. Define each per-job lever once, in a way that does not rebuild everything
- **Kind:** simplification, build time
- **Evidence**
  - 1,195 levers sit in two parallel lists about 1,200 lines apart (`HeuristicArm.h:32` and `:1268`). The `static_assert` checks only the count, so a swapped pair would compile and measure the wrong lever. Today the order is correct: 1,183 names match exactly and the other 12 are plain aliases (MEASURED).
  - The header reaches 24 of the 30 engine `.cpp` files and is in the unit-test precompiled header (`CMakeLists.txt:832`). Adding a lever rebuilds nearly the whole engine and every unit test. The 2026-11-30 profile put those at about 41 and 164 core-minutes.
  - 101 of the 563 commits touching `src/` in the last month changed this header (MEASURED).
- **Change:** one X-macro list (slot, env name) generating both the enum and the names. Then move the names and long descriptions out of the header, and consider a separate slot block per deck so a deck's lever does not touch the global enum.
- **Benefit:** ends the mismatch risk. The rebuild saving comes only from the second part.
- **Risk:** none to play if slot order is kept; `Flag()` must stay an inlined array read (22M reads in one game, per the header).
- **Effort:** S for the macro, M for the split. **Verify:** `mtg --list-flags` identical, smoke byte-identical.
- **Conflicts:** textual conflicts with every branch that adds a lever. Land it in a quiet window.

### 8. Put new deck providers in their own .cpp files
- **Kind:** simplification, build time
- **Evidence**
  - `DecisionProviders.cpp` is 90,187 lines, up from 44,854 on 2026-10-17. About 170 commits touched it in the last month.
  - Any edit recompiles all of it. Ninja logs show 222 s and 706 s for optimized builds on this machine, and the 2026-11-30 profile measured 439 s. Parsing was only 12 s of that.
  - The profile doc warned that splitting needs care with shared helpers. New: 54 of 88 provider classes have all their member functions in one contiguous run (MEASURED). Good first moves are Donate (89076-90181), Blood Sun (85014-86672), Maze's End (82624-84740) and Cyclone (50042-52615).
- **Change:** from the next deck on, use `src/ai/providers/<Deck>.cpp`. Expose shared helpers through a small internal header as they are needed. Move old providers only when someone is already working on them. No big-bang split.
- **Benefit:** editing one deck's policy recompiles one small file, and onboarding branches stop colliding in one file.
- **Risk:** no logic change. Release has no LTO, so a hot helper that loses inlining could slow down; measure units and ms. File-local statics must not be duplicated.
- **Effort:** S for the convention, M per batch moved. **Verify:** byte-identical smoke plus an ms comparison with `MTG_PGO=0` on both arms.
- **Conflicts:** moving existing code conflicts with any branch editing that deck. Shrines (+794 lines here) could be the first new file if it has not landed.

### 9. Replace deck-name checks in the engine with provider hooks
- **Kind:** simplification, possible missing line
- **Evidence**
  - `TurnSolver.cpp:66222` tests `Name() == "JumboCactuar"` with card names Lightning Greaves, Arbor Elf and Voyaging Satyr. Only that deck may equip Greaves twice in one plan (haste the Elf, tap it for mana, then move Greaves).
  - `main.cpp:518` tests "MidrangeBurn" and `main.cpp:2211` tests "Mill". `GoldFishRunner.cpp:74, 105, 197, 207` use `dynamic_cast` to four providers.
- **Possible gap (INFERRED, not tested):** Green Stompy also plays Lightning Greaves and Arbor Elf. "Greaves on a fresh Elf, untap a Forest, cast a creature, move Greaves to it, attack" would need two Greaves equips. The post-entry re-plan (breakpoint site 9) may already reach it. A scenario fixture would settle it.
- **Change:** a hook such as `EquipSourceMayMoveInPlan(state, action)` and a `UsesSecondMain(deck)` hook, with today's behaviour as defaults. If the Green Stompy fixture fails, that is a completeness fix for every Greaves deck.
- **Risk:** none for the refactor. Opening the line for more decks changes play and widens the search.
- **Effort:** S for the hooks, M if the gap is real. **Verify:** byte-identical smoke for the refactor; the fixture at a large budget for the gap.
- **Conflicts:** none found for these lines.

### 10. Show and gate the "no second main" default
- **Kind:** safety
- **Evidence:** `GoldFishRunner::DeckUsesSecondMain` (`GoldFishRunner.cpp:59`) is a list of card parameters with 30 `return true` sites; any other deck gets no post-combat main. Its own comments say why this matters: for Indrik Stomphowler, "unfindable without the post-combat main at any budget". The batch `[play]` line prints the provider but not this choice, and `verify_deck.py` does not mention it. Only skill text asks the agent to look (`analyze-deck.md:228-282`).
- **Change:** print `second_main=0/1` and the card that triggered it on the `[play]` line. Add a `verify_deck.py` finding listing the deck's cards with combat-related parameters when the answer is 0.
- **Not proposed:** turning the second main on everywhere. The default is deliberate and the phase is costly (about 1.6x on one deck, 4.25x at d1/b3 on Fungus, per code comments).
- **Risk:** none to play. Scripts that parse the `[play]` line need a check. **Effort:** S. **Verify:** compare the printed value for all decks with the current function.
- **Conflicts:** none found.

### 11. Move the three file-based defaults into the code
- **Kind:** simplification
- **Evidence:** `src/ai/data/heuristic_defaults.env` turns on `MTG_STUFFY_ESCAPE_SCRY_LAST` and `MTG_CG_ORCHARD_HOLD_EVAL`, while their read sites say `DEFAULT OFF` (`DecisionProviders.cpp:4319` and `:26580`, the latter "pending measured adoption"). The third line, `MTG_HINATA_SOULFIRE_ORCHARD_PREP`, repeats a default that is already on (`:7894`). Only `mtg` and `mtg-analyze` apply the file (`main.cpp:13680`, `analyzer/main.cpp:990`); no unit test does. So unit tests run Stuffy Doll and Creature Giving under a policy we do not ship.
- **Change:** set the two code defaults to on, correct the comments and empty the file. Keep the mechanism for `auto_heuristics.py`, with the rule that an adopted line moves into code.
- **Risk:** no play change for the binaries. Unit tests that assume the old default may need updating. **Effort:** S. **Verify:** byte-identical smoke for both decks, plus their unit tests.
- **Conflicts:** none found.

### 12. Two small flag clean-ups
- **Kind:** bug (minor), simplification
- **`MTG_HUMAN_PLAY=0` means on.** It is read with `EnvSet` at `DecisionProviders.cpp:2027` and `:2194` and `GameLogger.h:1635`, which the coding-conventions skill forbids for an on/off flag. Every caller I found sets it to 1, so nothing is wrong today. Use `EnvOn`.
- **`MTG_WALKER_CAST_ACTIVATE` has opposite defaults:** off in the root (`DecisionProvider.h:2780`), on for Critter Lifegain (`DecisionProviders.h:4093`). Its comment says other decks can "never use a walker the turn it was cast". That is out of date: the post-entry breakpoint now covers it, and `critter_walker_post_entry_activation.json` tests that with this flag off. Correct the comment and A/B whether the Critter variant still earns its extra plans; if not, delete the lever.
- **Risk:** the first changes nothing in use. The second changes Critter Lifegain and Lifegain Heliod Combo if removed. **Effort:** S. **Verify:** smoke for the first; paired A/B on those two decks for the second.

## For the USER to consider
- **Drafts parked behind default-off levers.** The code marks these as waiting for you: `MTG_VAMPIRES_ORDER` and `MTG_VAMPIRES_BUCKET_DISCARD` (since 2026-10-18), `MTG_COLOSSUS_BUCKET_DISCARD`, `MTG_AA_CAST_ORDER` (2026-10-21), `MTG_DONATE_PUTBACK_BUCKETS`, and several Cyclone cantrip proposals (traced since: most are answered or superseded, see `open-proposals-traced.md`). I did not check whether each was already put to you or replaced by a later version. Reviewing them in one sitting would let the losing code be deleted (item 5).

## Checked and found sound
- All 86 current decks reach their own provider, and none shares one (by replay).
- The slot enum and name table are in the same order.
- Each lever I could match to its reader has one default, apart from the Boars pair in item 6. The other apparent double defaults (`MTG_ELVES_CAST_ORDER`, `MTG_OPP_SPAWN_NEEDS_LAND`, `MTG_EDF_CO_ROOT`, `MTG_EDF_CO_LOOK`) are deliberate paired reads (I read all four).
- The `EnvOn` convention is well kept: about 2,756 flags use it, and I found no raw `getenv` on/off read that treats 0 as on. `MTG_HUMAN_PLAY` is the one `EnvSet` case.
- An unknown per-job flag throws, and the provider pin fails loudly on an unreadable path.
- No clearly dead virtual hook turned up in a text scan of 561. 310 are overridden by exactly one deck and about 95 by none; the ones I read in the second group are root policies with real callers.
- Providers deriving from another deck's provider (Knights from Vial, Martyr from Equipment, and others) follow the USER's 2026-09-18 wording, so I do not list them as a problem.
