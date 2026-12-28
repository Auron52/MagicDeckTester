# TurnSolver.cpp 162805-168300: human plan menu, continuation-list cache, line legality (second reader)

Line numbers are `src/ai/TurnSolver.cpp` in the snapshot unless a file is named. Nothing was built or run.
**Read** = seen in the code. **Counted** = by search. **Inferred** = my reasoning, not tested.

**In short.** The most useful finds are in the viewer's legality check: it calls several legal lines "illegal". The continuation cache is
carefully built, but its two entry points have drifted apart, and about 600 of its lines are one-off diagnostics, several of them undocumented.
I found no proven error in autonomous play. Two suspected ones are marked as such.

## Findings, most valuable first

### TurnSolver_cpp_12x-1. The viewer calls some legal lines illegal -- bug, high (viewer only)
`BoardActivationIllegalReason` (167816-168299) must say "illegal" only when no order of the line could work (170843-170847). It runs only when no
enumerated plan matched. These tests break that rule. All **read**; no failing line was replayed.

| Verb | Line | What it forgets | Legal line it refuses |
|---|---|---|---|
| `landsearch=`, `taptoken=`, `animate=` | 167830, used at 167864, 167903, 168094 | A land played after the casts. `live()` knows only the battlefield and `spec.casts`; with `landafter=` the land is deliberately not on `s` (from 170775) | "Sol Ring, then Evolving Wilds, then crack it" |
| `blink=` | 168002-168008 | A second copy. It stops at the first permanent with the outlet's name | With two Eldrazi Displacers, the second blinks the first. The EDF deck document lists 3 Displacers |
| `pod=` | 168106-168117 | A Birthing Pod, or a creature to feed it, cast by this line | "Cast Pod, activate it" (an artifact can tap at once) |
| `ooze=` | 168125-168133 | Scavenging Ooze cast by this line; its ability does not tap | "Cast Ooze, exile a card" |
| `gyplay=` | 168275-168283 | Kaldring cast by this line | "Cast Kaldring, use it" |
| `equip=` and every `live()` test | 168141 | Permanents put in by `sfput=` or a Vial. Only the Figure of Destiny block adds the Vial (168183-168185) | "Stoneforge puts an Equipment in, equip it" |

- **Why it matters.** The human gets a wrong rules message, and a real gap in enumeration is hidden. For the first row there is a second loss:
  `CheckLine` retries with the land played first only after `LegalNotEnumerated` (168650), so "illegal" also cancels the retry that would have matched.
- **Change.** Let `live()` also accept `spec.land`, `spec.vial_deploys` and `spec.sf_puts`. Use it in the Pod, Ooze and Rimestaff blocks. In `blink=`, refuse
  only if every controlled copy of the outlet is the target and the line casts no other copy.
- **Touches** about 30 lines. **Play:** none; line check only. **Risk** low: it only turns "illegal" into "legal, not enumerated" or a match.
  **Effort** S, with one line test per row.

### TurnSolver_cpp_12x-2. The two derivation entry points have drifted; one can leak a "more packages" flag -- suspected bug and refactor, medium
- **Read.** `BpEnumEntryFor` (166848-166879) and `BpCanonFront` (167460-167476) wrap the same call in the same envelope: route-cut count, emit count, charge
  scope, side counters, channels. They have already drifted once: the comment at 167461 says the "interrupted" rule was missing in the twin.
- **Still missing.** `BpEnumEntryFor` saves, clears and restores `revwave::g_state.pending` (166859-166866) so that "a host's own enumeration flag never sees a
  continuation's". `BpCanonFront` does not. A miss there can leave the flag set for the host, while a hit does not.
- **Effect (inferred).** Extra Revelation waves that depend on what was cached. It needs a deck with Diabolic Revelation plus a look-top watcher, or one of the six cards
  `BpCanonFrontPays` tests for (Ponder, Brainstorm, Brainsurge, Portent, Dimir Machinations, Blast of Genius). I found no such deck, so it is latent.
- **Change.** One helper, `DeriveContinuation(state, options) -> {list, lazy layout, cost, interrupted, cut, rv_more, pin_unread}`, called by both.
- **Removes** about 30 lines. **Play:** byte-identical for current decks. **Risk** low. **Effort** S-M.

### TurnSolver_cpp_12x-3. The proven-kill list is passed through the "new cards only" filter -- suspected bug, medium
- **Read.** When the untap loop's mana pays for a kill, 165272 replaces the continuation list with the kill plans alone, on the ground that nothing can beat
  a win now. The list then goes through the common steps (165918), which start with `MTG_BP_NEW_ONLY` (165446).
- A Stroke of Genius already in hand is an old card. Unless the plan itself casts it, `keep()` drops it (165605-165619, 165692). The list becomes empty, and the
  promised fallback ("any miss falls back to the full list", 165267) does not happen, because the list was not empty when 165285 tested it.
- **When it bites.** Only if a pre-draw hand is bound at that point. `CantripOrderScope` is constructed at 94273, 97004 and 98551, and I saw no such binding for site 9,
  where the loop re-plans. So it needs a loop re-plan nested inside a deferred continuation. I did not prove that this occurs. The Combo Off route
  usually finds these kills another way.
- **Change.** Remember that the list came from the kill fold and skip the filter for it. This follows the fold's own argument.
- **Diagnose first** with `MTG_BP_NEW_ONLY_TRACE=<turn>` on an Accomplished Alchemist loop game: look for a dropped lethal Stroke.
- **Touches** 3 lines. **Play:** may improve that deck only. **Risk** low. **Effort** S.

### TurnSolver_cpp_12x-4. About 600 lines of one-off diagnostics sit in and around the cache -- dead code, medium
All are off by default. **Counted:** none is named in `test/`, `scripts/` or `tools/`. The earlier reports list `LIBCHECK`, `BP_USE_CENSUS` and `CASTSET_PROBE`; they are not repeated here.

| Flag | Lines | Documents | Advice |
|---|---|---|---|
| `MTG_BP_VERIFY_WATCH` (`_PLAN`, `_N`) | 166246-166317, 167213-167235 | none | Delete |
| `MTG_BP_VERIFY_STATE_SWAP` | 166193-166245, 167211-167212, `dbg_state` | one checkpoint | Delete |
| `MTG_BP_SCRATCH_KEEP` | 167125-167134, 167281-167295 | none | Delete: a lifetime test for a contract now stated at 166809-166823 |
| `MTG_BP_DERIVE_HIST`, `_DUMP` | 166931-167066 | none | Delete |
| `MTG_ORACLE_DERIVE_CENSUS` | 165202-165221 and `ManaOracle.cpp:8443` | none | Delete, or document it |
| `MTG_SOLVEKEY_CENSUS` | 163398-163457, 163756-163781 | one | Delete: its own comment gives the final answer (163409-163418) |
| `MTG_BP_REENUM_CENSUS` | 165059-165178, 165287-165357, 166876, 167477 | Hydras | Delete when that work is closed. It copies the key builder and omits the Revelation wave, so it already misreports Blood Sun |
| `MTG_BP_DERIVE_ISOLATE_IN` | 166150-166158 | one checkpoint | Delete: an experiment |
| `MTG_BP_DERIVE_SLOW_MS`, `MTG_BP_DERIVE_STATS`, `MTG_BP_ENUM_VERIFY` | | several | Keep |

- **Play:** byte-identical at the defaults. **Risk** low. **Effort** S-M. Several pieces are inside the hit and store paths, so removal also makes those readable.

### TurnSolver_cpp_12x-5. Every key build compares the whole table of job switches -- inefficiency, medium
- **Read.** `BpEnumBuildKey` detects a changed job by comparing all switch bytes (`memcmp`, 164591). The merged report counted 1,229 slots, so that is about 1.2 KB read per lookup, and
  the file says lookups run to tens of millions. `ManaPayment.cpp:19117-19121` mixes the same table into a payment digest; its comment still says "~590 slots".
- The table changes in few places outside tests: `BatchRunner.cpp` 1079-1092 and 2548, `heurarm::Clear`, and `DecisionProviders.cpp:88109-88111`.
- **Change.** Keep a 64-bit hash beside the table, updated by one `heurarm::Assign()` / `Set()`, and fold that. Do not simply drop the fold: the Elves site changes one switch in the middle of a game.
- **Hazard.** About 220 test files mention the table, and many may write it directly. Make it private first so that a missed write fails to compile.
- **Play:** byte-identical apart from key values. **Risk** medium. **Effort** M. Gain not measured: profile one breakpoint-heavy deck first.

### TurnSolver_cpp_12x-6. Two verifiers change the counters they should leave alone -- bug, low (diagnostics)
- **Read.** Re-deriving a list moves thread-wide counters that the caller reads afterwards, which is why most check sites save and restore `BpChannels`. Two do not:
  the library check at 166656-166659, and `MTG_BP_CANON_FRONT_VERIFY` at 167480-167483. The second also does not set `t_bp_enum_verifying`, so nested lookups verify too.
- So a run with either flag on may play differently from the run it checks (inferred).
- **Change.** One `RederiveQuietly(state, pre)` that sets the flag, saves the channels, derives and restores. It replaces hand-written copies at 166201, 166302, 166442, 166459, 166656, 166700, 166778, 167226, 167241 and 167482.
- **Removes** about 40 lines. **Play:** none. **Risk** low. **Effort** S. Do it after finding 4, which deletes some of these sites.

### TurnSolver_cpp_12x-7. The combo-off block in `EnumerateMainPlans` should be its own function -- refactor, medium
- **Read.** 162858-163254 is about 400 of the function's 485 lines, all for human play. "Does this plan carry a hand go-off" is written out three times (163021, 163080, and in another form at 162941).
- **Hand-copied pin list.** The trial saves and restores 13 scripted values by name (163111-163140). The resume code (97771-97787) handles more: also the Champion, Incinerator and
  damage-reflection cursors and the bounce pin. I found no visible effect, but each new pin has to be added to every list by hand.
- An unexpected exception would skip the restore, since only `HumanMainPriorityBoundary` is caught (163127).
- **Dead line.** `best = cand;` at 163155 has no reader when nothing was verified, and the loop never visits an index twice.
- **Change.** `ApplyComboOffGate(state, is_pre_combat, plans)`; `IsHandGoOff(plan)`; one `ScriptedPins` struct with `Capture()` / `Restore()`, used by the trial, the resume and the snapshot code.
- **Removes** about 50 lines. **Play:** byte-identical. **Risk** low. **Effort** M.

### TurnSolver_cpp_12x-8. Split `BpDeriveContinuationList` (880 lines) -- refactor, medium
It holds four separate jobs:
1. derive the list (165201-165413);
2. the "new cards only" filter (165446-165785);
3. ranking and condemnation marking (165794-165900);
4. packing the lazy list (165945-166057).

- **Change.** Move the filter into a small struct `NewOnlyFilter` with `Keep(plan)` and its counters. The lazy and plain loops (165722-165752 and 165753-165784) then share the trace text and the seven
  counter updates, which are identical today. Move the packing to `PackLazyList(derived, lz, sel)`.
- **Known item, new sites.** The dead-code page already lists condemnation drop modes 1-3 for removal. In this function they are 165229-165236, 165806-165900 and 165943, about 105 lines.
- Counter handling at 165242 and 165415, and in `UntapLoopKillPlans` (165053-165055), is plain `++` / `--`; use a small scope object so an exception cannot leave it raised.
- **Play:** byte-identical. **Risk** low-medium. **Effort** M.

### TurnSolver_cpp_12x-9. The filter repeats work for each plan -- inefficiency, low
- **Read.** For every plan, `keep()` scans the hand to find which copy of the land was played, with a card lookup each (`land_pick_index`, 165534-165550), even for plans with no action. `name_is_new` (165462) compares full strings and
  rescans the list of new cards for each hand card. After "uses a new card" is known, the loop still checks the remaining actions.
- **Change.** Before the loop, build the names of the new cards once. Cache the hand slot per land name; a list has only a few. Return as soon as `uses_new` is set: it outranks the other reasons, so trace and counters do not change.
- **Touches** about 20 lines. **Play:** byte-identical. **Risk** low. **Effort** S. Lists reached tens of thousands of plans in the project's own notes; the gain is not measured.

### TurnSolver_cpp_12x-10. Turn the legality check into a table -- refactor, low
- **Counted.** `if (!live(...))` with its own message appears 15 times, 13 of them with the identical "to activate" wording. Most blocks then test one card parameter and return one more sentence.
- **Change.** Rows of `{names, has_ability(params), message}` for tap-token, life, land-search, steal, tap-gain, ping, team pump, self-ping, tap-draw, animate and transform. Keep the special verbs by hand.
- `ap` is used once (167853), so `(void)ap;` at 168297 can go.
- **Removes** about 90 lines. Do it with finding 1, so the "is the source there" rule exists once. **Play:** none. **Risk** low. **Effort** S.

### TurnSolver_cpp_12x-11. Garbled arrow in the viewer's history text -- bug, low
- **Read, bytes checked.** Line 167716 contains a doubly encoded arrow, so the label shows stray characters. The neighbouring labels use `\xE2\x86\x92`.
- It is used for land-pump, unblockable-pump and per-subtype pump abilities: Merfolk Sovereign, Silvergill Douser, Rogue's Passage, Rishadan Dockhand, Tidal Warrior, The Black Gate.
- **Change.** One string. **Play:** none. **Effort** S. Check that no saved reference stores this text before changing it.

### TurnSolver_cpp_12x-12. Comments that describe code that is gone, or contradict each other -- docs, low

| Lines | Problem |
|---|---|
| 164571-164576 | Says the per-game clear does not touch these caches. It does (135755-135757) |
| 164490-164502 | Says this cache is "never epoch- or game-cleared" and calls that a latent key defect. The next paragraph reports 54,845 checked hits with no difference, and the game clear exists |
| 165481-165519 | 39 lines, mostly on the `MTG_BP_NEW_ONLY_MANA` rule. No code reads that flag; the last paragraph says it was retired |
| 164526-164569, 164749-164765 | Long retractions of earlier measurements of two flags that finding 12-5 already proposes to delete |
| 5492 | Names `BpDemoteCondemnedPlans`, which does not exist |

- `BpEnumBuildKey` is 485 lines, of which 289 are whole-line comments (**counted**). Move the measurement history to `breakpoint-condemnation-status.md` and keep one or two lines per fold.
- **Removes** about 200 lines. **Play:** none. **Effort** S.

### TurnSolver_cpp_12x-13. `EnumerateBreakpointPlansRef` exists for one debug print -- dead code, low
- **Counted.** Its only caller is the site-9 trace (14585). It carries a lifetime contract, and a thread-local copy of a whole list that is never freed (164466).
- **Change.** Use `EnumerateBreakpointPlans` in the trace and delete the function. Several comments name it as the contract's home (166810, 166821, 167355); move that text to `BpEnumEntryFor`.
- **Removes** about 30 lines with the header text. **Play:** none. **Risk** low. **Effort** S.

## Checked and healthy
- **Wave limit of 60** (163328): if it were reached, the loop would stop without reporting a truncation. Waves are drawn from package lists, so I expect it never binds, but I did not prove it. Setting `truncated` when `more` is still true would cost one line.
- **Group tranches** (163361-163392) report every early stop and restore their modes. `bound_limit` keeps its last value, but it is read only in tranche mode.
- **`BuildBreakpointKey`, first half** (163499-163600): each fold is conditional on a live value and says why. No missing field found.
- **The tutor-pin alias** (166721-166805) rests on a counted read, not on an argument, and has a verifier.
- **Store rules** (167082-167156): interrupted, budget-cut and unstorable lists are never stored, in both entry points.
- **Do nothing.** The filter can empty a list. The wave walker's comments describe a separate "empty" slot; I did not follow it into the walker.

## Coverage
- **Stretches the first reader left open, in file order:** 162805-163600, 164152-164416, `BpEnumBuildKey`, `BpDeriveContinuationList`, the store path of `BpEnumEntryFor`, `BpCanonFront`,
  `LineSummaryOfPlan`, `BoardActivationIllegalReason`, most of `CheckLineExact`, then 172241-174450. About 9,800 lines by my estimate.
- **Read closely for this report:** 162805-163600 and 164152-166400, 166644-168385, 168560-168770, and 170770-170888 for context. About 5,700 lines, comments included.
- **Not read, for my colleague:** `CheckLineExact` from 168770 on (apart from the piece above), and everything from 172241.
- **Not done:** no replay of the lines in finding 1; no profile for findings 5 and 9; no history search. Deck facts come from documents, because the snapshot has no `decks/` folder.
