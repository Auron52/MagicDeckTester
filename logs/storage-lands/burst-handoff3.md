# Storage Lands burst -- handoff 3 (2026-12-04)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/sl-burst2`, branch `wip/storage-lands-burst-resume`
(pushed; see `git log -1` for the WIP commit on top of 8c97f2669). Push ONLY this wip branch; never
phase-1-2-deck-analyzer; never accept GT. Previous handoff: `logs/storage-lands/burst-handoff2.md` (read it too).

## STATE: implemented, UNBUILT, UNTESTED
The WIP commit has never been compiled. My build queued behind another agent's ~1 h build on the heavy lock and I
stopped it at the coordinator's request (no build ran). Expect compile errors to fix first.

## Implemented (where)
1. **Refund deleted (no lever):** `StoragePartialBurstOn`/`MTG_STORAGE_PARTIAL_BURST`, `StorageRefundWastedFloat`,
   `StorageRebase`, `StorageKeyBurst` (SpellEffects.h; CrossManaBoundary cleaned), `Permanent::storage_phase_base`,
   `GameState::storage_base_lib`, the StorageRebase calls (GameEngine.cpp DrawStep, TurnSolver.cpp
   SimulateUpkeepAfterArrivals), the key folds (TurnSolver.cpp FoldPhysicalCards + BuildSimKeyBase x2), Dominance.h
   size notes, the refund unit tests. ALSO deleted the backtracker's `MTG_STORAGE_BACKTRACK_FULL_BURST=0` per-spell
   partial (SpellEffects.cpp ~5650; doc note updated in docs/design/dragonstorm-ruby-apex-storage-mana-2026-11-17.md).
   `grep -rn "StoragePartialBurstOn\|StorageRebase\|storage_phase_base\|storage_base_lib" src test` should be empty.
2. **Provider hook:** `enum class StorageAmount { All, PlanExact }` + `virtual StorageAmount
   StorageActivationAmount(const GameState&) const { return All; }` in src/ai/DecisionProvider.h (explicit default All).
   Overrides in src/ai/DecisionProviders.h: StorageLandsProvider -> PlanExact; DragonstormProvider -> All;
   WorldfireProvider -> All (see decision below). USER quotes in the code comments.
3. **Exact amount engine (src/ai/ManaPayment.cpp, before "STORAGE FIT"; declared in ManaPayment.h):**
   `StorageAmountExact(s)`, `StorageChargedBefore(bf, active)` (card#, counters of untapped charged storage lands),
   `StorageLineRestAfter(paid)` (g_line_unpaid_cost net of `paid` when the hold carries it -- LineRestAfter's test --
   else the whole hold), `StorageTrimToBill(s, before, keep)`: after the payment, floating units of a burst land's
   colour beyond `keep`'s per-colour demand (own pips + hybrid/phyrexian/twobrid sides + prepay_wild_true.gfund) and
   beyond `keep`'s total MV go back onto the lands this payment burst (largest pre-count first), never more than
   each removed. Snow units protected.
   Call sites: end of `TapForCostSharedCore` (snapshot at top after the oracle return, nest==1, !t_float_only,
   PlanExact only; trim with keep = StorageLineRestAfter(cost_in) before `return ok`), and end of
   `TurnSolver::BatchPrepayMainCasts` (before the final FlushDamageEvents; before = StorageChargedBefore(bf_snap,
   active); keep = combined + StorageLineRestAfter(combined)).
4. **Selection order (both payers, both amounts; the `partial` gate is gone):** `StorageFitAfter` (ManaPayment.cpp)
   now scores with taps / loss / next-turn conc / raw via `settled_score` (a scratch StorageTrimToBill under
   PlanExact; avail check stays on the UNTRIMMED board, line check unchanged); retries 2+ storage-land payments with
   nothing floating. Prepay STORAGE_FIT subset order (TurnSolver.cpp ~75150): under PlanExact the surplus
   (sum - need_lb) stays on released lands largest first, under All none. NOTE: the order now also applies under All
   (Dragonstorm/Worldfire WHICH-land choice may move) -- watch in census.
5. **Burst site comment** ManaPayment.cpp ~775 updated; cards.json bracket notes of the 4 storage lands: PARTIAL BURST
   sentence replaced by AMOUNT; "(float past the line is refunded)" removed.
6. **Tests (test/unit/test_storage_lands.cpp, block "2026-12-04 USER ruling D1 (re-ruled)")**: provider answers; Hold 4
   bill 3 -> 1 left (exact); Dragonstorm removes all (1 R floats); line hold GGG keeps 2 float, Grove 5 -> 2; three
   {G} casts from Grove 5 remove exactly 3 both worlds (exact) vs 0 left under All; multi-land Bazaar 3 + Hold 5 for
   {15} over 8 R -> Hold keeps 1; 1-counter held / 4-counter held; StorageSelectKey examples; {4,3,2,1}->3 and
   {4,2,1}->4 per-cast AND prepay both worlds; prepay 5-land Emrakul exact 20 -> 7; 2HG Fall X=2 both heads off Hold 6
   + Mountain -> Hold keeps 2 (if the payer taps Hold alone it would be 1 with Mountain untapped -- adjust if so);
   Fall face+creature now loops over StorageLandsProvider (prune ON) and GenericProvider (prune OFF).
7. **Ledger** docs/design/analysis-Storage Lands.md: new "### D1 exact amount (2026-12-04)" section (design,
   completeness note, known limit). Results NOT yet recorded.

## Design decisions (mine)
- Amount settled at the ACTIVATING payment from the line hold (not at the boundary, no library gate). Tap still floats
  everything during the payment; only mana neither this payment nor the line's rest can use is put back immediately.
- Conservative trim (keeps the rest's whole MV and its colour demand) so the line cannot be stranded.
- Completeness consequence (USER-ruled): under PlanExact, "burst extra in case a mid-line draw needs it" is unfindable;
  Storage Lands has no mid-turn draw spell. Known limit: battlefield activations with mana costs are not in the line
  hold (none in Storage Lands).
- **Worldfire = All**, flagged as a USER question: its only storage lands are 3 Mercadian Bazaar (Saprazzan Skerry is a
  DEPLETION land, not storage). The Bazaar turn is normally the Worldfire turn (9 mana, mid-turn digs reveal what the
  float can pay, and Worldfire exiles every permanent so leftover counters are worthless) -> Dragonstorm's shape;
  unclear for a setup turn tapping a Bazaar for a cantrip, where exact would bank the rest.

## Remaining, in order
1. Build: `cd /workspaces/MagicDeckTester/.claude/worktrees/sl-burst2 && MTG_BUILD_JOBS=4 flock
   /workspaces/MagicDeckTester/build/.heavy.lock ./build.sh release -- --target mtg mtg-test > logs/storage-lands/build3.log 2>&1`
   (`free -g` first; wait if the lock is held). Fix compile errors.
2. Storage tests: `build/Release/mtg-test -tc="*storage*,*Fall*,*fall*"`; then the full suite:
   `bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots 2 --cap-gb 2 -- bash scripts/unit_par.sh build/Release/mtg-test 2`.
   Also check test_dragonstorm/test_worldfire storage tests (selection order now applies under All).
3. Census: `cd /workspaces/MagicDeckTester/build/scratch/sl-burst && cp <worktree>/build/Release/mtg mtg.new3 && mkdir -p new3/wins`
   then ONE pooled batch: `bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots 2 --cap-gb 4 -- ./mtg.new3 --batch manifest.json
   --threads 2 --game-log-dir new3/wins > new3/batch.log 2> new3/batch.err` (or `--threads 0` under
   `flock /workspaces/MagicDeckTester/build/.heavy.lock`; ~112 job-min total). Run from the worktree cwd as the base
   was (decks/ paths are relative). Compare: `python3 cmp.py base new3` (base = origin 86685e82e, matched GT).
4. Every SLOWER searched game: `d8/run1.sh <arm> <seed=base+gi> <gi>` -- edit run1.sh's binary to mtg.$arm (mtg.base /
   mtg.new3) and its deck path for Dragonstorm/Worldfire games; d8 b0, both arms.
5. `python3 scripts/ref_bench.py --deck Storage_Lands --threads 2` (baseline human 6.1 / search 6.1, one shortfall s6,
   addressed on another branch).
6. Ledger results (census table, d8 b0 verdicts), commit, push wip branch only.

## USER rulings (verbatim)
- Selection (2026-11-29): "Hmm... Good point. I guess it is correct to keep as many as well can storing for the turn.
  In that situation you mentioned tapping the 4 leaves us with 1, 3, 2 for next turn vs 5 0 0 by tapping both. Hence
  tapping fewer storage lands is preferable. However, if we had 4, 3, 2, 1 I would tap the 3 because you want to tap as
  few as possible on a subsequent turn. That means that having a 5-mana producing land would be preferable. So, the
  top priority is required colours, followed by tapping as few as possible, followed by retaining higher storage
  counter count."
- D1 re-ruling (2026-12-04): "Unspent storage mana: that is kind of weird and not how it works in real games. You need
  to choose the amount and that should just be based on what you need to cast. In this deck that is easy to do as part
  of one plan."
- (2026-12-04): "In Dragonstorm you would just bring out all of it assuming that you either win or need a lot of mana."
- (2026-12-04): "I'm particularly thinking about apex of power for dragonstorm. I guess we could hold it if we are just
  casting dragonstorm itself, though in that case I would probably just hold back a ritual instead. Actually I guess
  you wouldn't for the storm, so that is a consideration, but just using all of the storage mana is fine for
  dragonstorm. The spell almost always wins and apex always uses a lot of extra mana."
- D2-D5 and old D1: in the ledger.

## Coordinator brief constraints
Never `timeout`, `pgrep -f`, `pkill -f`, raw cmake. Builds/big batches under the heavy lock (10 GB / 12 threads box);
small runs via box_lane --slots 2. No greedy pick in the search window; delete, don't lever; user-owned decisions are
surfaced. 250K handoff rule. Subagents don't push the shared branch; never accept GT.

## Running jobs
None (my queued build and waiters were stopped; nothing of mine holds or waits on the lock).
