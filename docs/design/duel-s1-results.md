# Duel S1: first experiment results, cost anatomy, and how to make 1v1 affordable

Status: 2026-12-04. Branch `wip/duel-s1`. Plan: `docs/design/duel-s1-plan.md`. Spec:
`docs/design/true-1v1-scoping.md` (branch `wip/true-1v1-scoping`) section 3.1. Driver: `scripts/duel_compare.py`
(`make` / `report`; the report logic is `scripts/duel_report.py`). Raw report: `logs/duel/exp1-report.md`.

The USER, 2026-12-04, verbatim (the full set is in `logs/duel/duel-s1-handoff.md`):

> "For 1v1 we need to be careful about adding lossy heuristics but at the same time try to find ways to get a fully
> accurate result without it being extremely slow. [...] We'll need to find an option that is performant enough
> (though it won't be fast) while being relatively accurate. This is definitely a tricky task."

> "it would be nice to have a mode that can work for control decks that doesn't require expensive 1v1 games in the
> mulligan profile."

## 0. Summary

RESULTS_SUMMARY

## 1. What ran

* ONE pooled `mtg --batch` on 24 threads (`build/scratch/duel/exp1`): 13 gauntlet decks x 100 pairs (50 per EE
  parity, sampling seed 20261204) drawn from the control-mode cache (v2 arm (d), `ee-v2-d-results.json`: EE's 200
  control games x each deck's 10 opposite-parity baseline seeds). Arms A, B, Bnb, Bnr on all 1,300 pairs; Brule on
  the first 50 pairs of each deck (650). Plus the 458 solo goldfish games the pairs are made of (EE's control games
  with the S0 job spec; each deck's baseline games with the baseline job spec), one job per game.
* Side A = Enchanted Evening at its shipped setting (d5 b20, default route, no keep table: its mulligan plays out
  every bottom). Side B = the gauntlet deck at its baseline setting (its value_play depth, the baseline budget).
  max_turns 15; a pair is an EE WIN iff EE wins by round 12 (control mode's horizon).
* Arms: A = control mode made explicit (no blocks, the gauntlet's effects reach EE as damage only, both sides lose
  only to the other side's damage); B = the two-way S1 duel (searched blocks, full channel); Bnb = B without the
  gauntlet's blocks; Bnr = B without the gauntlet's removal / bounce / tap on EE; Brule = B with RulePlan blocks.
* Gates passed first: unit suite 4421/4421 + Duel* 8/8; goldfish identity vs the frozen v4 binary (12 jobs, 62 games
  identical); fixtures (every game resolves, every loser at <= 0, blocks searched, destroy / exile messages, two copies
  of each job in one batch identical).

RESULTS_BODY
