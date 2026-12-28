# TurnSolver.cpp 130838-145375, second half of the unread part

All line numbers are `src/ai/TurnSolver.cpp` in the snapshot unless another file is named.
READ = I read the code. COUNTED = I searched the whole snapshot. INFERRED = reasoned from the code, not proved by a game.
Nothing was compiled or run.

The two items to act on first are 1 (a crash, one-line fix) and 2 (choices the search can miss at any budget).
Most of the size to be won is in `BoundaryFan`, the class that tries every combination of choices made between the end
of our turn and the next turn's first plan (3), and in the research switches parsed from a file path (4).

## Findings

### TurnSolver_cpp_10y-1. Bug: the Shrine choice sizes start at 0, which can divide by zero (high)

- Where: 145039, 144404-144527, 144570, 144592, 144634, 144885, 145317-145321; `src/core/SpellEffects.h` 65783-65801.
- READ. Line 145039 is `int shr_sizes_[kShrineMaxOrdinals] = {};   // set by ResetShrine (the constructor calls it)`.
  The constructor does not call it. `ResetShrine` has two callers, 144592 (incomplete dredge) and 144634 (digit used up).
- After the first crossing, `Cross` fills only the sizes of the choices it saw. The other entries of the 24 stay 0.
- `PackShrinePin` has a wide form that evaluates `(kShrineWideTag - sizes[j]) / sizes[j]` for j = 23 down to 0. A size
  of 0 is an integer division by zero, which kills the process on x86.
- It is reached when the first crossing has 11 or more real Shrine choices, or a menu above 64. The code comment says
  the wide form needs two Paradox Hazes and six Shrines with the trigger prune off, so it is rare. The narrow form
  works because its ranks are 0.
- `test/unit/test_shrines_rest.cpp:474-483` fills the sizes with 1 by hand, so it cannot catch this.
- Change: call `ResetShrine()` in the constructor. Add a test that packs a wide pin through a `BoundaryFan`.
- Size 1-2 lines plus the test. Play: unchanged, apart from the crash. Risk: none. Effort: S.

### TurnSolver_cpp_10y-2. A choice's menu size is taken from the LAST inner crossing, so later options can be skipped (high)

- Where: `Cross`, 145282-145365; the counters it feeds, 144600-144744.
- READ. Each crossing overwrites the learned size for suspended tutor, land search, Defense of the Heart, Emeria, grace,
  crossing lands, face-up, Klothys and Keranos, and for the upkeep tutor when no Shrine choice is live.
- An outer choice advances only after all inner ones are used up. By then its size is whatever the last inner option
  showed. If that option gave a shorter menu, or ended the crossing before the choice came up (size 0), the remaining
  outer options are never tried, at any budget.
- The code has met this twice and fixed each case alone, by keeping a maximum: tutor with Shrine (145303-145305) and
  Horn (145310-145315). The legend-keep menu is learned the same way and has no such fix.
- INFERRED: two choices must interact, for example a land put onto the battlefield that decides whether the upkeep
  tutor is payable. I did not find a shipped deck that does this; deck files are not in the snapshot.
- Change: for every choice, keep the largest size and count seen since that choice last advanced. A size that is too
  large only repeats a crossing, because the pick is clamped. Best done inside the shared counter type of finding 3.
- First step: a debug counter that fires when a size shrinks while the outer choice still has options. That shows
  whether any suite deck is affected.
- Size about 30 lines, or none extra with finding 3. Play: can change on decks with two interacting choices. It adds
  crossings, never removes them. Risk: low to medium. Effort: S for the counter, M for the fix.

### TurnSolver_cpp_10y-3. `BoundaryFan` writes the same counter seven times by hand (high)

- Where: class 144399-145066 and `Cross` 145184-145375, about 860 lines.
- READ. Seven multi-step counters in `NextImpl` have the same shape: 144622-144635 (Shrine), 144638-144651 (crossing
  lands), 144666-144680 (suspended tutor), 144681-144695 (land search), 144696-144711 (Defense of the Heart),
  144712-144727 (Emeria), 144728-144744 (grace). Six single-step ones follow another shared shape (144600-144617, 144661).
- Every choice is listed again in: its reset, its packer, its pin, `Stamp` (144749), `Record` (144823), `RecordOnState`
  (144844, 18 positional parameters, one caller at 158960), `BoundaryChoice` and `RecordBoundaryChoice` (158876-158911),
  the 17-term `Copies()` (144530), `Cross` (145186) and `CanFoldUpkeepOffer` (144977-144994). A new choice that misses
  one list is silently wrong. Finding 1 is a slip of exactly this kind.
- `Cross` saves, sets and restores about 15 thread-local probe pointers by hand. Only the upkeep one uses a guard (145210).
- A nested fan clears only the Shrine probe (145195, "never a parent fan's probe"). The other probes keep pointing at
  the parent when the nested fan lacks that choice, and the early return at 145186-145188 leaves all of them set. The
  comment at 144987 says nesting can happen. I did not verify that it happens in play.
- Change, in this order:
  1. `struct Odometer<N>` with ranks, sizes, count, `Advance()`, `Reset()` and `Learn(probe)` (largest size kept).
  2. `ProbeScope<T>` guard, always set, to null when the choice is absent.
  3. One `CrossingPins` struct used by `Stamp`, `Record`, `RecordOnState` and `BoundaryChoice`.
- Already reported and not repeated here: the constructor's ten bools, and the eight copies of the executor's crossing node.
- Size: about -250 to -350 lines (estimate). Play: none if step 1 first keeps today's "last size" rule; do finding 2 as
  a separate commit. Risk: medium. Effort: M to L.

### TurnSolver_cpp_10y-4. Research switches are parsed out of the deck's file path (high)

- Where: `p18::Knobs()`, 142336-142617; called per decision at 154340 and again at 155512 and 155528.
- COUNTED: 75 fields, 67 `k.find("_...")` tests and 10 numeric tag reads on `valuearm::t_deck_key`, which is the path of
  the deck's value file (`src/ai/AIEngine.cpp:4024`). It runs only when a sampled gate is on.
- Problems found by reading:
  - `_pcr` sets both `pcr` (142397, chain-predicted reach) and `cr` (142482, leafless-walk credit). They feed different
    code (154495 and 154868), so neither can be measured alone.
  - Tags match by substring. `_pllr`, `_pllw`, `_pllt`, `_pllf` and `_pllg` also set `ll` (142565). Line 154507 already
    needs an extra `!p18_llw` test for that. `_pzrt` also sets `pzr`.
  - Only the first occurrence of a numeric tag is read, so `_pfd..._pf20` loses the `_pf` value. The comment at 142375
    records an earlier accident of this kind.
  - A folder whose name happens to contain a tag would change play without a message.
- COUNTED: no test or script uses these suffixes. `docs/design/sparse-heuristic-ladder.md:70-74` gives the status:
  mode 3 shipped, mode 4 selected by `"ladder": "sparse"`, modes 1 and 2 research, mode 5 a screen arm.
  `docs/design/ladder-window-edge-followups.md:24` says 4 and 5 ship on no deck, so the documents need a check against
  the deck files.
- Other places that read a tag from the path: 138472 `_xrgw`, 142240 `asp`, 142366 `_xptc`, 148442, 153259 `_pdw0`,
  153530 `_pbc`, 154320, 154376 `_pwe0`, 154538 `_pwe1`, 155099 `oraclek`, 155279 `_pab`.
- Change: one named constant struct per kept mode. Move any arm still being tested to the per-job arm fields that
  already exist (`valuearm::t_arm`). Then delete the tags and the branches of closed screens.
- Size: about -230 lines here, more in the consumers at 153000-156500. Play: none for shipped modes if each preset equals
  today's parsed result; assert that in a unit test before deleting. Risk: medium. Effort: M.
- Needs: the owner of the P18 work must say which arms are closed. I did not check every arm's verdict in the documents.

### TurnSolver_cpp_10y-5. The miracle choice always runs twice, even when no miracle is offered (medium)

- Where: 144440, 144659, 144778; `LibraryContainsMiracle` at 127268; `src/core/GameEngine.cpp:1285-1328`.
- READ. Every other choice has a scope test (not a human game, not a narrowed playout, not inside breakpoint
  enumeration, not an echo-folded state) and learns its size from the crossing. Miracle is
  `miracle_ = LibraryContainsMiracle(pre);` and always takes a second rank. So while a miracle card is anywhere in the
  library, every boundary is crossed twice, although usually no miracle is drawn.
- COUNTED: Temporal Mastery is the only card with `miracle_cost`, so only decks with that card pay.
- `LibraryContainsMiracle` also looks up a card definition for each library card on every fan.
- Change: `ResolvePendingMiracle` knows whether a payable offer came up. Report it through a probe, as Klothys does, and
  skip the second rank when nothing was offered. This is an identity fold, so it can default on.
- Before adding the shared scope test as well, check whether the narrowed playouts rely on the second rank. I did not.
- Size about 15 lines. Play: same answers at unlimited budget; budgeted play may move because work is saved.
  Risk: low. Effort: S.

### TurnSolver_cpp_10y-6. Four fixed limits take the provider's first choice in silence (medium)

- READ. New sites of the known pattern in `merged-bugs.md` (the echo cap at 116561 and the 32-option land clamp are
  already there):

| Limit | Where | Past the limit |
|---|---|---|
| `kGraceMaxOrdinals = 3` | SpellEffects.h:47159 | "a 4th+ copy takes its front" |
| `kUpkeepReanimateMaxOrdinals = 3` | SpellEffects.h:47311 | same |
| `kLandSearchPinOrdinals = 5` | used at 144681 | same |
| `kSuspendTutorPinOrdinals = 2` | used at 144666 | same |

- The Shrine choice does the opposite and aborts, because "a silent front-pick there would be a greedy decision inside
  the window" (SpellEffects.h:65770). Crossing lands (12) count overflows only under a census flag.
- Change: count each overflow always and print it with the other end-of-run warnings. Widen the ones that are hit.
- Size about 20 lines. Play: none for the counters. Risk: none. Effort: S.

### TurnSolver_cpp_10y-7. Hint entries are stored at unlimited budget, where they are never read (medium)

- Where: store 141874-141876, 12 store calls at 151182-152569; read 149223-149262.
- READ. `FSLineStoreWin` stores a second entry beside each win. The reader takes it only if the twin's cost is above a
  share of the REMAINING budget, so at an unlimited budget it never does (the comment at 149219 says so).
- Each entry costs `sizeof(FSLineEntry) + 64` bytes of the shared memory pool. In long unlimited searches the pool
  can refuse entries that would be useful.
- Change: skip the store when the budget is unlimited, unless `MTG_OF_WAVE_PROBE` is on. The reader is structurally
  budget-only, which satisfies the rule on unbudgeted-only changes; say so in the comment.
- Size about 5 lines. Play: none unless the pool was refusing entries, and then only better. Risk: low; first check the
  twin probe near 152598, which I did not read. Effort: S.

### TurnSolver_cpp_10y-8. Four maps in the line cache are not counted against the memory cap (medium)

- Where: 140966-140973; filled at 149417-149429.
- READ. `dvs_dirty`, `dvs_dirty_hard`, `dvs_clean_tail` and `dvs_apply_skip` are not charged to the byte pool. In the first of the two passes
  they grow with the number of dirty nodes. The process cap still applies, but the pool's own numbers are too low.
- Every one of about 20 `FSLineCache` objects also carries the four empty maps.
- Change: charge them as the main map is charged, and hold them behind one pointer made only in mode 1.
- Size about 25 lines. Play: none unless the pool is full. Risk: low. Effort: S. Growth was not measured.

### TurnSolver_cpp_10y-9. Shared counters are written on hot paths with statistics off (medium)

- READ. New sites of the known shared-atomic pattern: 142880, 142886, 142892 (`IdHintFind`, each lookup), 140398
  (`g_flo_seen_canon`), 145095 (`deadfanfold::g_folds`), and the counters printed at 143396-143412.
- The reporter at 142865-142873 also prints `[id-hint-game]` on every exit, with no flag.
- Change: count only when the matching statistics flag is on, or use a thread-local total merged at exit.
- Size about 20 lines. Play: none. Risk: none. Effort: S.

### TurnSolver_cpp_10y-10. Small repeated blocks (medium)

| Repeated code | Sites | Replace with |
|---|---|---|
| `k.h1 ^ (k.h2 * 0x9E3779B97F4A7C15)` | 13 (COUNTED): 13132, 133157, 140422, 140428, 140434, 140440, 140448, 140464, 140498, 140518, 146721, 159146, 174387 | one `Key64(k)` |
| "is this choice in scope" (four conditions) | 13: 143860, 143878, 143897, 143976, 143990, 144047, 144066, 144091, 144441, 144445, 144456, 144479, 144903 | `CrossingAxisInScope(state)` |
| Save flag and witness, mute, build key, restore | 140442-140449, 140456-140463, 140484-140497 | one guard |
| Struct that sets and restores one bool | 141030, 141939, 141949, 141996, 142022, 142791 | one template |
| Klothys and Keranos battlefield scan | 144444-144465 | one scan that finds all sources |

- READ. One fan scans the battlefield up to about ten times to find its choices. One scan that fills a small mask
  replaces them.
- Size about -80 lines. Play: none; compare each of the 13 scope tests before folding, since a few may differ on
  purpose. Risk: low. Effort: S to M.

### TurnSolver_cpp_10y-11. Combo-off shortcut: a sort for one candidate, and two unused instruments (low)

- Where: `edfco`, 143060-143255.
- READ. The candidates are collected and stable-sorted, but the loop ends in an unconditional `break` (143250), so only
  the first is ever tried. Use a single pass that keeps the best, and the first on ties.
- COUNTED: `MTG_EDF_CO_AUDIT` appears in no document, script or test. `MTG_EDF_CO_SCOPE_PROBE` appears in one document.
  Both can go once their owner agrees.
- Keep the ROOT and LOOK defaults: the code records them as the user's decision.
- Size about -40 lines. Play: none. Risk: low. Effort: S.

### TurnSolver_cpp_10y-12. Settled switches and finished instruments (low)

- Default ON, no test or script sets them (COUNTED): `MTG_WINLESS_CERT`, `_DEVELOP`, `_SEED`, `_CASTSEED`,
  `MTG_LABEL_GOFF`, `MTG_LABEL_LADDER_DEDUP`, `MTG_LABEL_EDGE_TAIL`, `MTG_M2_EMPTY_FAST`, `MTG_FS_STRICT_CUT`,
  `MTG_FS_STRICT_CUT_O1`, `MTG_PROBE_INCLUSIVE_CUT`, `MTG_DEAD_TAIL_FAN_SKIP`, `MTG_HEAVY_FAN_GATE`, `MTG_FSL_OF_WAVE`,
  `MTG_PROVISIONAL_NOWIN`. Fix each to ON and delete the other branch, one family per commit.
- Default OFF instruments: `MTG_ORDER_ORACLE` (142912-142944, results at 142804-142805), `MTG_P16_ORACLE` and `_ARM`
  (142179-142241), `MTG_TT_PROBE` (139359-139421), `MTG_UPKEEP_OFFER_STATS` (145156-145182). About 230 lines.
- `MTG_P17_LEAFLESS_NOHINT` (142837-142842, `src/ai/HeuristicArm.h:898`): COUNTED, no document, test or script.
  Probably a dead experiment; ask its author, as it may be an unmeasured one.
- KEEP. Tests use `MTG_FS_NOWIN_CACHE`, `MTG_DEAD_FAN_FOLD`, `MTG_DEAD_CROSS_UNITS`, `MTG_DEAD_CROSS_UNIT_W`,
  `MTG_FOLD_LAND_ORDER_SEEN`, `MTG_DEV_SEQ_HEXIT_TAINT` and `MTG_BOUNDARY_PRIORITY_FOLD` (override).
  `MTG_FS_HORIZON_EXIT` is the switch for an open bug.
- Play: none. Risk: low. Effort: M.

### TurnSolver_cpp_10y-13. Comments that contradict the code (low)

| Where | Problem |
|---|---|
| 141676-141679 | Says the chosen share is 0.005. The code (141817) uses 0.0005 |
| 141059-141066 | Says the certificate also runs at unlimited budget. 141089-141095 and the code limit it to label search. Also says every suite case has a budget, but budget-0 rows now exist |
| 141474 | Says "same scoping as the certificate". It uses a different test |
| 140319-140330 | "DEFAULT OFF" history above a flag that is on |
| 140786-140963 | `charged_kb`, `delta_kb`, `FslPoolAcquire(long long kb)` hold BYTES. Rename |
| 142714-142717 | Describes a counter that is gone |
| 142786 | Names `MTG_ESC_BEAM`, which 142751-142752 says no longer selects the beam. Two scripts still mention it; check they do not set a dead flag |
| 143428-143431, 143612-143614 | Comment sits above unrelated code |
| 143803-143810 | Says the fan is for echo only |
| 145070-145075 | Two overlapping comments |

- Play: none. Effort: S.

### TurnSolver_cpp_10y-14. The cast-seed sort compares a number that is always 0 (low)

- Where: 141585-141593, 141600-141609.
- READ and COUNTED. It compares `m_number` of the card DEFINITION. `Card.h:557` says that number is assigned at deck
  setup, and nothing in `src/cards` sets it. So the sort does nothing and hand order decides, against the comment at 141548.
- 141598 also counts land drops as `1 + bonus_land_drops_this_turn` instead of using `LandDropsAvailable()`.
- Change: sort by a real key (mana value, then name) or delete the sort. Use the shared land-drop function.
- Label search only: a wrong seed misses a shortcut and cannot invent a win. Size about 10 lines. Play: none in games.
  Effort: S.

### TurnSolver_cpp_10y-15. Small clean-ups (low)

- 144659, 144662, 144676, 144691, 144708, 144723, 144740 and 144746 call `Next()` from inside `NextImpl()`, so the
  crossing counter (144557-144563) counts such a crossing twice. Call `NextImpl()`. Diagnostics only.
- 139200 compares the string "Snow-Covered Island"; use a card property. 139217 has the literal `upper < 5` for the
  cheapest turn spell; derive it from the deck.
- 139243 and 139289 read `EnvOn("MTG_ET_CHAIN_STATS")` uncached on every trial. Make it a static.
- 141295-141416: `DumpCounters(tag)` ignores its tag, and two structs plus a forward declaration wrap one function.
  `MTG_WINLESS_STATS_EVERY` prints zeros unless `MTG_WINLESS_STATS` is also on.
- About -30 lines. Play: none. Effort: S.

## Healthy, leave alone

- `BuildDedupKey`: the fields are gated by value and tagged by slot. I found no forgotten state in the part I read.
- The dead-tail skip, dead-fan fold and dead-crossing price are argued soundly and do nothing at unlimited budget.
- `EscBeamCutsHere` admits everything at unlimited budget. `SeenOffers` compares the full state, not only a hash.
- `FSLineCache` move handling, `ReplaySearchedM2Latent`, `LocalFslMemoHit` and `EtChainClearPerGame` are fine.

## Coverage

- The first reviewer left about 10,720 lines unread in this range: 130838-131113, 131486-131866, 132001-132129,
  132317-132541, 133054-133109, 133313-134343, 135375-138560, 139152-139519, 140088-144088, 144309-145375.
- My half, about 5,436 lines, read in full: 139152-139519, 140088-144088, 144309-145375.
- Not read by me: the first half (130838 to 138560), left to the colleague.
- Outside the range I read only what a finding needed: callers near 127260, 145545, 147745, 149215, 149400, 154333 and
  158860, `SpellEffects.h` around 4806 and 65725-65835, and `GameEngine.cpp` 1235-1330.
- The merged pages were searched by keyword, not read in full, so a small overlap is possible.
- Deck files are not in the snapshot, so I could not check which decks reach findings 1, 2, 4 and 6.
- Line savings are estimates. No timing or memory was measured.
