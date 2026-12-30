# Grozoth G13 handoff (2026-12-27)

Worktree `/workspaces/MagicDeckTester2/.claude/worktrees/grozoth`, branch `grozoth-analysis` (LOCAL: never push, never
merge; the parent lands). Ledger: `docs/design/analysis-Grozoth.md`, section **G13**. Scratch:
`/workspaces/MagicDeckTester2/build/scratch/claude/grozoth/g13/`.

## Done
- Step 0 (G12's gate): finished by G12 (`6c3e31cef`, 0.934x +- 0.134 on 100+100); G13 added the tail share + win turns
  (`1241f8c49`): top-5 games' unit share Grozoth 20.6%, Hinata 23.7%; avg win turn 5.110 / 5.340.
- Step 1 (bounce fold on Karoo loop pins): **no hole.** Loop variants carry `bounce_group = 0` explicitly (the
  SELF-LOOP AXIS block); `land_first`'s inherited groups are identical plans after the pin overwrite. g04 verify
  (`MTG_BOUNCE_FOLD_VERIFY=1 MTG_BOUNCE_STATS=1`, `g12/mtg.ttf`, 1 thread, RSS cap 4): `fold verify ok=420 bad=0`,
  digest bfaab536d590718e unchanged. Ledger G13 section written. No deck moves.
- Step 2 (transmute fold landing checks): identity run on PD + Coin Flip SMOKE rows (d3/d5/2hg; d0 skipped: no search
  window), fold ON vs `MTG_TRANSMUTE_TWIN_FOLD_VERIFY=1` (verify declines nothing, so its play = fold-OFF play), two
  1-thread processes, `g12/mtg.ttf`, manifest `g13/tt.json`, script `g13/tt.sh`, out `g13/tt/{on,ver}.{log,err}`,
  per-game logs `g13/tt/{on,ver}/`. RESULT: see the "Step 2 result" section at the bottom of this file (appended once the run
  finished). Regression-tier rows of those decks were NOT run (cost: coin flip d5 ~140-225K units/game).

## Step 3 WIP: the graded no-win line (`MTG_NOWIN_LINE`), WRITTEN, NOT COMPILED, NOT RUN
Committed as WIP (see `git log`, message "WIP G13 ... UNCOMPILED"). What is in it:
- `TurnSolver.h`: `SearchLine::nowin_tb` (long long, LLONG_MAX = ungraded = `leafeval::kInvalid`), `#include <limits>`.
- `HeuristicArm.h`: three new slots + names, so per-job manifest flags work and no later wide rebuild is needed:
  `TRANSMUTE_TWIN_FOLD` (now `heurarm::Flag`-read), `NOWIN_LINE` (default ON), `BP_EMPTY_FIRST` (step 4's flag, default
  OFF; reader `BpEmptyFirstOn()` is a `[[maybe_unused]]` stub in TurnSolver.cpp, NOT wired -- it exists so the flag
  registry knows the name; `ValidateHeuristicArmNames` aborts on a slot no source string names).
- `TurnSolver.cpp` (grep `MTG_NOWIN_LINE`):
  * helpers before FSLineTail: `NowinLineOn()`, `GradeBetter(c, b, max_turns)` (both no-win, strictly lower grade),
    `NowinStoreLine()` (a memo stores the refutation alone, never the graded line's phases), the doc block.
  * FSLineWin depth-0 rollout leaf: a no-win under `cutoff >= max_turns` returns `nowin_tb = leafeval::t_tb`.
  * every best-update site got an `else if (GradeBetter(...))` branch that records the child's phases + grade and touches
    NOTHING else (no win_turn, cut, exit, store, idh/oo bookkeeping): FSLineWin main loop, bp-node children, deferred
    waves, group-wave tranche, rev-wave tranche; FSLineTail m2 base loop, both bp-fan loops, m2 fixpoint mode 2, the
    single-main boundary fan (`graded_upd`, exit suppressed), the single-main do-nothing path (keeps a graded sub line).
    The condemned tranche (audit, default off) was left alone.
  * graded memo hits: `nowin_graded_node` (NowinLineOn && cutoff >= max_turns && g_rollout_nest == 0 &&
    GradeNoWinEnabled && LeafCode == 0). At such a node: lc / gamelc no-win hits only when the entry is `graded` and its
    `order_sig` == this state's (`nowin_hit_ok`); inwin and P18f leaf-free no-win hits refused. Stores: lc
    (`FSLineStoreNoWin` got `graded`, `order_sig` params; widen branch copies the grade) and gamelc (graded flag + order;
    widen copies) store the stripped line. `FSLineEntry::graded` added in the padding after `cut`.
  * `[rollout-stats] nowin_line graded_leaves= memo_replayed= memo_refused=`; and for step 2's "why no step": the
    transmute stats line now splits `base_paid_or_not_one_step` into `(zero_step= paid_step=)` (counted per base Record).
- NOT done: AIEngine needs no change in principle (it commits any non-empty line's current turn; the fallback runs only
  when `m_committed_line` is empty), but verify that at main 2 the committed m2 phase pops (else main 2 still falls back).
  No unit test written yet (template: `test/unit/test_leaf_kill_only.cpp` "Edge m2 no-reach", ArmScope on
  `heurarm::NOWIN_LINE`; build with `./build.sh release -- --target mtg-test`).
- Known risks to check: (a) refused non-exact no-win hits at full cutoff also apply in WINNING decisions before the
  first win of a pass, so units can rise on every heuristic-leaf deck; measure (`memo_refused`); (b) value-leaf decks
  (LeafCode 1) and constant-leaf passes never grade, so they keep the fallback and must be byte-identical -- that is the
  identity census's first check; (c) memory: graded best lines copy phases at interior nodes.

## Remaining, in order
1. Build: `g13/build_nwl.sh` (prepared, NOT launched; `MTG_BUILD_JOBS=2 ./build.sh`, copies `build/Release/mtg` to
   `g13/mtg.nwl`, marker `g13/build_nwl.done`). Wide rebuild. Fix compile errors.
2. Quick checks: g20 (s2022 gi20, d5 b20, `--ignore-play-profile`, RSS cap 4) with `MTG_FD_TRACE=1 MTG_ROLLOUT_STATS=1`:
   the `FALLBACK lookahead` lines should vanish where a pass completed; compare units vs `g11` census (g20 224K).
   g04 (s2006 gi4) ON vs `MTG_NOWIN_LINE=0`.
3. Validate as a play change: scenarios, unit test, identity census (G2 manifest `g2/bi_manifest.json`, 162 jobs; old arm =
   `MTG_NOWIN_LINE=0` via per-job `"flags"` or a second process), held-out A/B on the decks that move (one pooled batch,
   per-job flags), d8 b0 recovery of every slower game, each deck net <= 0. List decks whose GT moves.
4. Step 4: wire `BpEmptyFirstOn()` (G11 route 1: every pending base's EMPTY continuation before any base's ranked bp
   children in the node-hosted loop), default OFF, held-out A/B + d8 b0 recovery; default is the USER's.
5. Step 5: re-measure the gate, one pooled interleaved batch >= 100+100 real games, Hinata in the same batch on the same
   seeds (2002-2101, `g12/gate100.json` shape), report units, ms, se, top-5 share. `scripts/suite_gate.py` here has no
   `--probe` (it is on origin at 0219c12ff); `g12/gate.py` works.
6. Optional (step 2 follow-up): read `zero_step=` vs `paid_step=` on g04 to see whether the 61,046 "no step" bases are
   unpaid-never-reached (a sound pre-apply fold candidate) or paid (legitimately distinct).

## Running jobs at handoff
- NONE. The step-2 identity run finished (`g13/tt/DONE` rc on=0 ver=0).

## Measurements
- Gate (G12, final): Grozoth 63,992 vs Hinata 68,490 real units/game = 0.934 +- 0.134; ms 2.26x (contended); top-5
  share 20.6% / 23.7%.
- g04 bounce verify: ok=420 bad=0, 177,277 units (verify mode), digest unchanged.

## Open questions for the USER (surfaced; not blocking)
- Carried: move the breakpoint roadmap / bounced-land exemption ahead? Default: keep the USER's order (last).
- Carried: unit pricing of post-apply duplicates (la_cand unit + copy + apply, ~8% of g04) -- the USER's.

## USER rulings (verbatim)
From the G12 brief (2026-12-26 / cache):
- "We can't break "the hit charges what a miss would" for the shared cache. That was an intention design decision to
  keep games consistent everywhere."
- "I consider it a bug if we have to open main 2 just to reconsider options."
- "Unless it is truly something relevant to going after combat … it should be either considered by the original line
  or after a breakpoint. We often seem to use the second main as a crutch to fix issues with our line or breakpoint
  handling."
Carried from g11-handoff.md (verbatim there; copied):
- "Are single plans not able to play multiple land drops? That seems kind of suboptimal if they cannot for any decks
  that have cards that allow more than one. If we don't allow this then what is the reasoning and how to we avoid
  issues?"
- "Yeah, I can't see a great reason for the additional breakpoints on additional lands. We could potentially even
  allow additional lands when an exploration or fastbond is played in the line. But yes, the question is whether doing
  it this way is an actual positive. I would initially expect that to be the case since it avoids reconsidering
  cards. It would be great if it actually helped decks like Blood Sun and Maze's End which are difficult cases."
- "But this is a follow-up step." (the broad bounced-land exemption)
- "The 0.65 is preferably wall time, but on this box we should use work units because of contention." (2026-12-26,
  via the G10 brief) -- gate on units, report ms beside them.
- Cost bar shape: "I guess comparing play settings of the deck to play settings on Hinata is the primary thing. They
  don't need to be the same settings, but what we ship for the deck." PRIMARY = Grozoth d5 b20 (no profile) vs Hinata
  shipped (value_play d5 b30), interleaved, real-game cost only; d3 vs d3 secondary.
- THE GOAL: "real-game cost at most 0.65x Hinata. Real game means excluding the new deck's bottoming (mulligan trial)
  cost. Only the USER grants exceptions, and agents never propose one."
- Breakpoint minimisation (LAST): "I would also be curious as to whether we need the ability breakpoints after landing
  or if we should add all of that to the plan at the start. This item can wait until last, but really the only 100%
  required breakpoints are for cards going into hand, particularly those that are unknown. For now we can keep it
  limited to cards going into hand and abilities and then consider whether we want to integrate the ability option.
  If removing the breakpoints is a big help we could even consider then allowing access to tutored cards or the like.
  I'm not sure this is a good idea or needs to be done, but it is an option if there is headroom to be gained.
  Essentially the only breakpoints we can't really avoid are those requiring clairvoyance (potentially ignorable in
  clairvoyant goldfishing) or started by opponent action in 1v1. That said, it might not be worth doing this level of
  breakpoint pruning, because the complexity of putting together plans can be higher."
- Karoo cycle: "I see. I wonder if it makes sense not to count the bounceland cycle as a breakpoint. I think it does
  because the Bounceland is not a new card. It was in the hand originally and ends in the hand. Essentially we should
  be able to use the land drops there just as generators of mana." / "Though I guess we need to be a bit careful to
  ensure we can multi-play those lands. If they were in hand originally and returned we should be able to play them
  again as part of the same plan or this won't work." / "So that would be as true for the regular land you bounced as
  the bounce land you returned as-is." / "Yes, that simplifies things for now. We might want to try allowing replay of
  any bounced land without a breakpoint if skipping that more common breakpoint would be a notable saving. That could
  be particularly helpful for decks that don't have multiple land drops as they wouldn't even need to consider
  replaying."
- Coordinator 2026-12-26 (mid G10): "On v2's default: if v2 is a SOUND cover, meaning nothing is unfindable at
  unlimited budget and the deferred wave still fans any plan that fails the check, then by repo rule it is a sound fold
  and defaults ON. It is not a USER-owned decision. ... It only becomes a USER decision if the A/B shows slower games
  that do not recover at d8 b0 ..., or if v2 turns out to be lossy." Also: "Hand off only once you pass ~250K."
- Coordinator (G10 brief): v2 is PLANNED work, not an open question. Re-pricing that only re-prices a finite budget is
  allowed; lossy routes need an A/B and a USER decision, default OFF. Caches must never change units or a decision.

Added by the G13 brief (coordinator): fixes search-side only; never change mulligan/keep policy or play settings; never
propose a cost exception; gate on units, report ms beside them; don't change unit pricing (open USER question); the
breakpoint roadmap and bounced-land exemption stay LAST.

## Standing brief rules (G13 brief)
- 2 threads total (engine + build; `MTG_BUILD_JOBS=2`); box shared under an 8-thread cap. `MTG_RSS_CAP_GB` on every
  engine run (12 batch / 4 single). No timeouts. Long runs `setsid nohup` + `$!` + DONE marker + a run_in_background
  waiter (kill -0 or marker, 115-min cap, re-arm). Never pgrep/pkill by name; never kill what you did not start. Build
  only with `./build.sh`. Scratch under `g13/` (or `g14/`).
- No greedy pick in the search window; "do nothing" at every root; a budget may re-price, never make a line unfindable at
  unlimited budget; the shared cache keeps hit == miss; sound folds default ON; lossy needs A/B + USER, default OFF.
- References commit-only; rebase only; commit locally, never push. 250K handoff (stop 250-350K, never above 400K).
  Commit trailer: `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.

## Step 2 result (identity run finished)
- Play identical on all 6 smoke jobs (digests, avg win turns, `.wins` byte-identical). Verify 310 ok / 0 MISMATCH.
- PD units unchanged on every row: **PD GT does not move.** **Coin Flip GT units move, play does not**: d5 5,608,920 ->
  5,608,754, 2hg 2,451,752 -> 2,452,487, d3 unchanged. The regression-tier rows were not run.
- Ledger G13 has the table. The fold is ready to land as a sound identity fold, but it moves Coin Flip smoke `.units`
  only, so accept that GT through the normal flow.
