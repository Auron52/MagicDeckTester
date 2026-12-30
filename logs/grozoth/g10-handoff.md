# Grozoth G10 handoff (2026-12-26)

Worktree `/workspaces/MagicDeckTester2/.claude/worktrees/grozoth`, branch `grozoth-analysis` (LOCAL: never push, never
merge; the parent lands). Ledger: `docs/design/analysis-Grozoth.md` section **G10** (digest root causes + the cover
verification are written; completeness, v2 and all numbers still owed). Scratch: `/workspaces/MagicDeckTester2/build/scratch/claude/grozoth/g10/`.
A scratch worktree `.claude/worktrees/grozoth-v2` (branch `grozoth-v2`, LOCAL, superseded: its two commits were
cherry-picked) can be removed with `scripts/safe_worktree_remove.sh` after `python3 scripts/check_references_safe.py`.

## Done (commits on grozoth-analysis, oldest first)
- `fe8e5594f` G10: the multi-land cover is VERIFIED against the finished list (`Plan::ml_cover`, `MultiLandVerifyCover`).
- `5ae1488de` ledger(G10): the three changed Grozoth digests explained; the breadth-cap caveat was a REAL hole.
- `90709512a` G10 v2: multi-land plans over COMPOSABLE lands (`MTG_MULTI_LAND_V2`, heurarm `MULTI_LAND_V2`, default ON
  pending A/B). `CardDefinition::ml_commute_land` (`MlCommuteLandFromJson`, CardDatabase.cpp; the bpput whitelist is now
  shared via `BpPutSafeKeys()`), `TurnSolver::MultiLandComposable`. The two-land order fold stays bpput-non-reader only.
- `9b15b8d2f` G10: the cover needs a COMPLETE enumeration (no group-cap drop, condemnation or truncation anywhere in it,
  sub-lists included; `max_dropped` + deltas that memo hits replay).
- `c30d72ae2` G10: the matching rewrite (continuation land matched by NAME,
  breakpoint variants skipped, scratch fields value/land_tie_key/wins_this_turn/move_tier/bp_wave0... normalised),
  `MTG_ML_DIAG` print-only diagnostics, the composites built + pre-verified in the BODY right before
  `AppendBreakpointVariants` (`MultiLandPrepare`, `t_ml_track`) so the mark sees the bit, the tutor_types /
  tutor_shuffle_after commute keys for Maze's End, and test INFO fixes.

## Key findings so far
- A/B digests (G9): s4004 g03 = land order fold (Forest, Breeding Pool vs Pool, Forest) then a Terastodon target tie on
  battlefield order; same win turn. s4013 g12 = the faster game. Buyback HAS static extra drops, so its units move is
  the lever's, as expected. Decks without static drops were byte-identical (G9 bi).
- Soundness: G9's static cover was NOT sound under breadth caps / tranches (see ledger G10). Three layers now:
  (1) static test, (2) verification that the list holds "mine + Y, then my casts" for every Y (matched by name; bp
  variants never covered), (3) the whole enumeration complete (no breadth drop). The mark/arming lockstep: the mark
  (PlanOpensBreakpoint via MultiLandCoversDropAtRoot) and the arming (MultiLandCoversDrop) both read `ml_cover`;
  AppendBreakpointVariants runs after the pre-verification; a base plan whose bit turns false in the FINAL verification
  opens its breakpoint with no variants and is fanned by the deferred wave phase (bp_wave0 false) -- sound at unlimited
  budget.
- First karoo run of v2 (before the matching rewrite): 4 failures -- the verification never matched because (a) the
  continuation land's entry pin is fanned on the post-X board (shock: -1 at root, 0/1 after a land), (b) bp variants
  carry list indices, (c) scratch fields differ; Maze's End was not composable (tutor_types); the fastland idle plan
  failed the canonical check (land_tie_key/value). All addressed in the uncommitted rewrite.

## Done after the first handoff draft (same agent, continued at the coordinator's request)
- chain4 DONE: v2 A/B (no slower game; Maze's End 1 faster at d3+d5 for +2.3-4.6% units; Blood Sun 0 moved, +0.8%
  units; everyone else byte-identical), identity (198 same; 8 units-only moves, all on decks with static drops), karoo
  132/132, full mtg-test 5543/5543 (c30d72ae2). Cost gate 0.830x units (FAIL vs 0.65x), 2.78x ms. Ledger 5f8002fab.
- c96db7f9c MTG_ML_DROP_UNCOVERED (default ON, sound): A/B no win turn moves, Maze's End -1.2/-1.3% units. karoo
  132/132.
- Re-profile of g17 (see the ledger): enumeration + T&N tuple loop; per-node fix ConstStateScope (UNCOMMITTED until
  its identity check passes: src/ai/DecisionProvider.h, DecisionProviders.cpp, TurnSolver.cpp). Its identity batch:
  `g10/hoist/` (88 Grozoth jobs vs `g10/dropab/`), DONE marker `g10/hoist/DONE`; compare with
  `python3 g10/hoistcmp.py` -- must print differ=0. Then commit it with the ledger paragraphs already appended
  (uncommitted in docs/design/analysis-Grozoth.md).

## Remaining, in order
1. DONE: hoist identity 88/88 (turn, digest, units), wall 0.89x contended -> committed 0c5cbbf1e (with the ledger).
2. UNITS are the gate (0.830x; need ~-22%): a per-turn unit breakdown of the dear Grozoth games (cost batch
   `g10/cost/`: g20 224K units / 9 turns, g04 177K, g09 104K, g07 105K) -- which turn and which decision spends them.
   INSTRUMENT GAP (found 2026-12-27): MTG_DECISION_PROGRESS / MTG_PROFILE only fire on the SolveWithLookahead route
   (AIEngine.cpp ~6147); Grozoth's main phase runs AIEngine::TakeTurn -> TurnSolver::FullSearchLineHybrid, so g20
   with MTG_DECISION_PROGRESS=1 printed nothing (`g10/prof/g20.err`; g20 reproduces: 9 turns, 223,724 units,
   digest 6b1dddf7fa0bc41a, `g10/prof/g20.json`). First add a print-only env-gated [dprog]-style line (turn, phase,
   units = budget.Used(), gamework::t_used delta, ms) at the FullSearchLine call in TakeTurn, then read g20/g04. Repro a game: the cost manifest's job (seed + game_index), RSS cap 4.
   Search-side reductions only (never mulligan/keep policy or play settings; no cost exception proposed).
3. Further per-node wall items from the profile (T&N F4's string Lookup per name, the PowerOnlyBodyFold library
   double-scan per tuple; uncharged bp derivations).
4. v2 item 3 (in-line drops from Exploration / Fastbond, why=8 -- 6543 of g17's refusals) -- the route to Blood Sun.
5. Bounced-land exemption: recorded only. Breakpoint roadmap: LAST.

## Running jobs at handoff
- None. Binaries snapshotted in `g10/`: mtg.v2b (c30d72ae2), mtg.drop (c96db7f9c), mtg.hoist (0c5cbbf1e).

## USER rulings (verbatim, carried from g9-handoff.md; nothing new from the USER in G10)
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
- Coordinator (G10 brief): v2 is PLANNED work ("building and measuring v2 the way to answer 'is it a positive' for
  those decks"), not an open question. Coordinator on Q27: re-pricing that only re-prices a finite budget is allowed;
  lossy routes need an A/B and a USER decision, default OFF. Caches must never change units or a decision.

## Standing brief rules (G10 brief)
- CPU: at most 2 threads for engine runs and builds (`MTG_BUILD_JOBS=2`, `--threads 2`). Every engine run sets
  `MTG_RSS_CAP_GB` (12 batch / 4 single). Probe single games before batches. No timeouts. Long runs detached
  (`setsid nohup`, PID, DONE marker, `run_in_background` waiter on `kill -0`, 2 h cap). Never pgrep/pkill by name; never
  kill a process you did not start. Build only with `./build.sh`. Scratch under `build/scratch/claude/grozoth/g10/`.
- No greedy pick in the search window; "do nothing" stays at every root; a budget may re-price, never make a line
  unfindable at unlimited budget; sound folds default ON; lossy narrowing needs an A/B + USER decision; USER rules
  default ON. Every slower game in an A/B must recover at higher budget. USER-owned decisions surfaced, never decided.
- 250K context handoff (stop 250-350K, never above 400K). Commit locally with ledger updates; never push.
  Commit trailer: `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
