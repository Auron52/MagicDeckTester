# Duel S1 handoff (2026-12-04 12:40 UTC; THIRD agent stopping at ~240K context -- next agent continues here)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/duel`, branch `wip/duel-s1`. Spec:
`git show wip/true-1v1-scoping:docs/design/true-1v1-scoping.md`. Plan: `docs/design/duel-s1-plan.md` (READ FIRST).
Results doc (when written): `docs/design/duel-s1-results.md`.

## USER words (verbatim, 2026-12-04)
> "Please try your best to come up with good defaults. I'm not so set on any particular idea at this time. I'm
> treating this more as a prototype with the goal being to model the advantage in real play. Unfortunately you are
> absolutely right that control cards on the gauntlet decks side are undermodeled and this itself might be an issue.
> Possible true 1v1 will be the only real option and we may need to build it sooner rather than later even just to
> determine that."

> On the gauntlet replay's cost: "it sounds unreasonable. We need an approach that is less costly so you can do what
> needs to be done, but just cutting accuracy is not good enough. We need an actual solution."

> "maybe we just need 1v1 rather than this gauntlet approach. In theory we could potentially play 1v1 games instead to
> create the card scores for the control mode."

> "Or potentially the control mode is not workable at all, but it would be nice to have a mode that can work for
> control decks that doesn't require expensive 1v1 games in the mulligan profile."

> "I do think now that we need 1v1, though, even if it is used to tune the other mode it seems to be a necessity."

> "All of this work is experimental and for now I give you clearance to stop whatever you wish until we have
> something good working."

> "For 1v1 we need to be careful about adding lossy heuristics but at the same time try to find ways to get a fully
> accurate result without it being extremely slow. That makes it a bit tricky, but all options are on the table to get
> this working. My original idea a few months back was to train a model to play each deck and then train then against
> each other, but given that haven't even been able to make a goldfish-playing model this might be difficult to
> manage. The problem I have is that the only route we have now is non-clairvoyant play that needs to re-search after
> each opponent interaction, but I'm expecting this to have major performance issues. We'll need to find an option
> that is performant enough (though it won't be fast) while being relatively accurate. This is definitely a tricky
> task."

Coordinator's asks with that last quote: instrument where the duel's cost goes (re-solves by cause, units / cpu by
cause, duel vs the two goldfish games, caches warm or cold across re-solves); write down LOSSLESS cuts costed from
that data, then model-based options (a two-sided value leaf fitted on duel outcomes as the search's horizon
evaluation), each marked lossy / lossless. Nothing lossy adopted without the USER.

## Done (commits on wip/duel-s1)
* c2a6ce8dc race leaf chump-aware (the failing `no chump at 20` test): both clocks let the defender put one creature
  in front of the biggest blockable attacker each turn; board before life in the tie-break. Duel* 7/7, full unit
  suite 4421/4421 (`scripts/unit_par.sh`, 24 cores).
* c26a4f9ed B resolves its OWN play settings (it inherited A's), B game_index, one-way life (`a_life`/`b_life`:
  `taken`), blocks-off => attacker's lookahead ctrl_block 0, per-side CPU in `[duel]`, `[duel-cost]` line (FRESH /
  LIVE / SKIPPABLE turns, block search), `scripts/duel_compare.py make|report` + `scripts/duel_report.py` +
  `scripts/true1v1_s0.py` (copied from the scoping branch), arm-A unit test (Duel* 8/8).
* Goldfish identity vs the frozen v4 binary (`build/frozen/control-mode/1097c7d98be3/mtg`): 12/12 jobs, 62 games,
  identical digest / avg / units (`build/scratch/duel/identity/{base,new}`).
* Fixtures (`build/scratch/duel/fixture2/run1`): Stompy vs Goblins 10/10, EE vs Stompy 2/18; every game resolves,
  every loser at <= 0 life, blocks searched (95 / 42), destroy + exile messages, two copies of each job in one batch
  identical 20/20 (determinism across worker threads).
* Mini pipeline run (`build/scratch/duel/exp_mini`, 54 duels): report works end to end.

## RUNNING (started 11:58 UTC)
* Full experiment `build/scratch/duel/exp2`: 5,850 duels (13 decks x 100 pairs; arms A, B, Bnb, Bnr all 1,300,
  Brule 650) + 458 solo games, ONE pooled batch on 24 threads under BOX.lock.
  mtg PID **798623**; DONE marker `build/scratch/duel/exp2/DONE` (batch.out ends `EXIT <rc>`).
  Then: `python3 scripts/duel_compare.py report build/scratch/duel/exp2 --json build/scratch/duel/exp2/rep.json`
  (writes `exp2/report.md`; its first section checks every kept hand against the S0 traces); copy the report to
  `logs/duel/exp2-report.md` and force-add.
* exp1 (11:22-11:57) was KILLED by me (my own run): the duel took its mulligan on the duel state (no passive
  opponent), so a kept hand could differ from the cached game's. Fixed: the mulligan runs on the goldfish state,
  the duel state is prepared after it; `[duel-cost]` prints `hand=` for the check. exp1's partial numbers (444
  duels, stompy): 29.3 s CPU per duel, of which 23.1 s is EE's mulligan; EE solo 56.6 s per game.

## Found so far (mini run, 12 pairs; see the results doc when written)
* A duel costs about the SOLO games, not more (0.7x on the mini): duels end early, and the dominant term of an EE game
  is its MULLIGAN (bottoming playouts: setup ~8 s of ~11 s); LIVE re-solves are rare for EE (0.2 / duel) and free for
  the gauntlet. Caches: the per-game caches (game-line cache, rollout caches, memos) are thread-local and cleared
  only at game start (`TurnSolver::ClearPerGameCaches`), and each side runs on its own thread for the whole duel, so
  they stay warm across re-solves; they are keyed on the full state incl. both players' life and the whole
  battlefield (projections included). The per-decision TT is per call (cold every search) in goldfish too.
* Arm A (control mode made explicit) loses pairs control mode wins: the closed loop. EE's own-turn search is still
  the GOLDFISH objective (passive opponent): it does not use the Wave on the gauntlet's attackers before they kill
  it (EE game 72 vs stompy gi 3: control mode credits a round-3 Wave, E = 3; the duel loses on round 4). Plan
  section 6.1 (race-aware objective) is therefore what the duel needs most; the experiment measures S1 without it.
* EE's own life payments speed the gauntlet's kill in a real duel (burn pairs); arm A now uses one-way life on both
  sides so A isolates the closed loop.

## Measurements so far (exp2, 373 of 5,850 duels at 12:37 UTC, all stompy)
* CPU per duel 32.0 s, of which EE's MULLIGAN (setup, on the goldfish state) 27.3 s = 85%. EE solo game 56.6 s
  (exp1, 197 games). Kept hands: 16/16 checked duel sides equal the S0 trace's opening hand (pairing holds).
* Throughput ~14 duels / min on 24/24 workers: the tail is EE seeds whose mulligan takes 10-20 min wall (solo EE games
  of 0.2-0.3 h). Projection: exp2 finishes ~19:00 UTC (6-7 h). It is MY OWN experiment: the next agent may kill it,
  but it is correct as is; letting it finish is the safe default.

## Remaining, in order
1. Wait for exp2 (PID 798623, marker `build/scratch/duel/exp2/DONE`): a `run_in_background` waiter on
   `kill -0 798623`, never `pgrep -f`. Check the heartbeat stays 24/24 (it has so far).
   exp2 was launched from the third agent's session (a child of its shell): if PID 798623 is gone and there is no
   DONE, relaunch with RESUME (finished games are persisted under `--game-log-dir`):
   `S=/workspaces/MagicDeckTester/build/scratch/duel; $S/run_pooled.sh $S/exp2 /workspaces/MagicDeckTester/build/wt/duel/Release/mtg /workspaces/MagicDeckTester/.claude/worktrees/duel/src/cards/data/cards.json $S/exp2/manifest.json "" --game-log-dir $S/exp2 --resume`
   (keep a copy of the partial `exp2/batch.err` first: the relaunch overwrites it, and the report reads `[duel]` /
   `[duel-cost]` lines from it -- concatenate the old and new stderr for the report).
2. `python3 scripts/duel_compare.py report build/scratch/duel/exp2 --json build/scratch/duel/exp2/rep.json`; copy
   `exp2/report.md` to `logs/duel/exp2-report.md` (force-add). Check its first section: every kept hand "same".
3. Fill `docs/design/duel-s1-results.md` (skeleton committed; placeholders RESULTS_SUMMARY / RESULTS_BODY): section 2 =
   (a) cost tables + the [duel-cost] breakdown, section 3 = (b) per-deck table, A vs cm (the closed loop), B vs cm,
   the ablations, searched vs rule blocks (cost + quality), section 4 = the cost anatomy and cuts (draft in
   `logs/duel/results-cost-section-draft.md`: fill MULL_SHARE / LIVE_SHARE / L1_SAVING / SKIP_SAVING from the
   report's cost table), section 5 = (c) predictability + the cheap score proposal (below), section 6 = next steps.
4. Commit; push `wip/duel-s1` ONLY (never phase-1-2-deck-analyzer / feature/control-mode).
5. Engineering next (each its own change): (i) L1 mulligan sharing across duels of the same seed -- must leave every
   `[duel]` line byte-identical (test: the mini manifest `build/scratch/duel/exp_mini/manifest.json` with the cache on
   and off; watch per-game caches the mulligan leaves warm, since warmth can move a budgeted search); (ii) the
   race-aware objective (plan 6.1); then re-run the same pairs (`duel_compare.py make` is deterministic: same
   sample seed, same pairs).

## The cheap score for mulligan generation (what (c) is meant to produce)
Per candidate EE hand / game g, with NO duel: S_g = mean over the gauntlet decks d of mean over d's cached games of
p(pair), where p is a logistic model on features of EE's SOLO game (its kill round W, which control effects landed and
when, attack power by round, the lock round) and of the cached gauntlet game (K, its board by turn), optionally the
S0 open-loop block replay (W') and control mode's own race_win / K - E margin. Fitted offline on duel outcomes, held
out by EE game. The report prints held-out log loss / Brier / AUC / per-deck bias for each model, and per EE game the
model error net of duel noise with the number of duels per hand a duel estimate would need for the same precision.

## Debug job (small lane, optional)
* `build/scratch/duel/dbg1/manifest.json`: EE game 72 vs stompy gi 3 with `log: true`, arm A and B (the closed-loop
  case: control mode credits a round-3 Wave, E = 3; the duel loses on round 4). Was QUEUED in the small lane at
  12:37 (box_lane PID 786813, output `build/scratch/duel/dbg1/batch.{out,err}`); note this ran with the exp1-era
  binary semantics only if it started before the rebuild at ~11:55 -- re-run it if the log looks off.

## Open question for the USER (nothing waits on it)
* Scoping doc Q1 (blocks: searched vs RulePlan as a standing greedy exemption); exp1's Brule arm gives the numbers.
