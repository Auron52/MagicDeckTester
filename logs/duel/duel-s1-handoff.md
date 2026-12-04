# Duel S1 handoff (2026-12-04; third agent's checkpoint, ~12:30 UTC)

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

## Remaining, in order
1. Read exp1's report; write `docs/design/duel-s1-results.md` ((a) cost incl. the [duel-cost] breakdown, (b) per deck,
   (c) predictability + the cheap-score proposal, blocks searched vs rule, the lossless cost cuts and model options).
2. Commit + push `wip/duel-s1` only.
3. Next engineering step (plan 6.1): a race-aware objective for each side's own search (the opponent's clock from
   its projected board as a leaf constraint), then re-run exp1's manifest (reproducible: `duel_compare.py make`
   with the same sample seed).

## Open question for the USER (nothing waits on it)
* Scoping doc Q1 (blocks: searched vs RulePlan as a standing greedy exemption); exp1's Brule arm gives the numbers.
