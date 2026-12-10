# Duel replay viewer: handoff (second agent, 2026-12-10 ~08:15 UTC, parent session 9343bb0f)

Worktree `.claude/worktrees/duel-replay`, branch `wip/duel-replay` (pushed, tip after this file), rebased onto
origin/feature/control-mode. The parent LANDED 389b3af6d + a5a346376 on feature/control-mode as `1236ccbee`; the
primary viewer serves `/duel-replay`.

## USER messages (VERBATIM)

* 2026-12-09: "Another thing I think is necessary before I play games against the engine is a replay viewer that shows
  one card played at a time for 1v1. I would like to evaluate the play of each player before I play against them as we
  need that feedback first."
* 2026-12-09: "The speed should be configurable in case it runs too slowly of course."
* 2026-12-10: "I would like to view a representative sample (maybe 5 games each) of Enchanted Evening vs each matchup we
  can run to start."

Parent rulings: set1 = 21 decks x 5 = 105, Breaching out, uniform random from gauntlet_v2/full_manifest.json, fixed
recorded RNG seed (20261210), no win/loss picking; binary = feature/control-mode + logging-only commits; traced set on
the small lane first (BOX.lock = cand11 A/B until ~10:00 UTC), identity arms after. Do NOT push feature/control-mode
(the parent lands it); never phase-1-2-deck-analyzer.

## Done (this agent; all pushed on wip/duel-replay)

* `34b6ad128` ForeignSig UB fix (optional<int> to %d -> value_or(0)); instrumentation only.
* `6886a8a90`, `e1f82df96` roottrace (`src/ai/RootTrace.h`): the outermost SolveWithLookahead on an armed thread records
  its committed pass's candidates (log only, disables no prune); DuelRunner `DrainSearch` -> `[search]` why lines,
  budgeted roots only.
* `05e44cd5d`, `6d4f3c56b`, `5b965ea0e`, `389b3af6d` viewer/checker/recorder display fixes: grouped [search] lines,
  "no cast" for an empty plan, exile overlap, live-zone precedence (battlefield > exile > graveyard > hand while the
  defender's hidden zones wait for SYNC).
* `ea2a87a38`, `3971aa5d5` `duel_replay.py sample` + index skips half-written files.
* `4968d805f` CI fix (viewer_reference_backup_check copies duel_replay.js). Windows CI green on 4968d805f, 6d4f3c56b,
  5b965ea0e (later commits touch no CI path).
* `a5a346376` duel-references s.10: set1 results.
* **set1** (`build/scratch/duel/replays/set1/`): 105/105 replays, indexed (`index.json`, commit stamp e1f82df96 = the
  generating src; binary `replays/bin/mtg`), checker 105/105 consistent, server check passes. EE 56-49; per-deck W-L in
  duel-references s.10.

## Running: the identity arms (started 08:00 UTC)

* Script `build/scratch/duel/replays/run_set1_ident.sh`, PID **2947805** (its two lane wrappers 2947809 = N, 2947810 = O;
  each `box_lane.sh --slots 2 -- ... --threads 2`). Chain parent `chain_set1.sh` PID 2841148.
* N = new binary (`replays/bin/mtg`), no trace, no log: `set1/N.out`, `set1/N.err`, game logs `set1/ident/new_plain/`.
* O = cand11 binary (`build/scratch/duel/cand11/bin/mtg`, built from 6b3f7afb3, src tree identical to
  feature/control-mode fb4e7cf17): `set1/O.out`, `set1/O.err`, game logs `set1/ident/old_plain/`.
* Manifest for both: `set1/manifest_plain.json` (= manifest.json minus `"log": true`). Input hashes:
  `set1/inputs_ident.sha256`, `set1/inputs_R.sha256`.
* Marker: `set1/ident.DONE` ("N=<rc> O=<rc>"). The script then runs the comparison itself into `set1/ident.txt`:
  `python3 /workspaces/MagicDeckTester/build/scratch/duel/replays/ident.py set1/R.err set1/N.err set1/O.err`
  (per (job, gi): a_seed b_seed a_play parity winner round a_life b_life a_digest b_digest msgs blocks units must be
  equal; prints `DIFF ...` lines, then `duels=105 decks=21 differences=N`; exit 1 on any difference).
  Expect differences=0. N.B. R's binary includes the [search] budgeted filter; N is the same binary, so R vs N tests
  trace+log on/off and R/N vs O tests the replay commits against the pre-change engine.
* If the arms show a difference: the recorder must be play-identical, so root-cause it (first suspect: anything in
  roottrace/ReplayRec that touches state or the work meter; `units` differing alone = work accounting).

## Remaining, in order

1. Read `set1/ident.txt` when `set1/ident.DONE` appears; record the identity numbers in duel-references s.10
   (replace "Identity: proved with the set1 digests below" with the numbers), commit, push wip/duel-replay.
2. **EE's own-turn search in the why panel.** EE decides through `TurnSolver::FullSearchLine` / `FullSearchLineHybrid`
   (the `[fd]` path in AIEngine, ~src/ai/TurnSolver.cpp:129774 / 131928); SolveWithLookahead is only its fallback, so
   EE's turns show no `[search]` line today (the opponents' do). Same pattern as roottrace: arm on the OUTERMOST
   FullSearchLine* (g_current_full_search_root_state == nullptr on entry, see FullSearchRootScope), record the
   committed pass's root options with their line win turn / leaf, drain into the why. Logging only, cheap; needs a
   TurnSolver.cpp rebuild (lane, `--target mtg`, ~1 h on a loaded box) and the identity proof again.
3. **Regenerate set1 on the non-clairvoyant engine once it lands** (same `sample` picks: `set1/manifest.json`, rng seed
   20261210), with step 2's instrument if it is in by then; one pooled batch (BOX.lock if free, else the lane), index,
   checker, identity arms.
4. Optional: the recorder's live-zone precedence lives in the viewer (liveBoard) and the checker; DuelRunner's Board()
   only dedupes exile. Moving the full rule into Board() would make the JSON self-consistent.

## Open questions (defaults taken)

* set1 ran on the small lane, not BOX.lock (parent's instruction; the lock was the cand11 A/B's).
* `[search]` shows budgeted roots only; unbudgeted outermost solves on a side thread are playouts/forecasts (smoke: 782
  vs 3 decisions). Default: hidden.
