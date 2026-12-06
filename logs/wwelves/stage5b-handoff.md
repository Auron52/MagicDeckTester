# Wellwisher Elves -- Stage 5b handoff (2026-12-06)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/wellwisher-elves`, branch `wip/wellwisher-elves`.
Earlier state: `logs/wwelves/stage5-handoff.md` (its steps 1 and 2 were this agent's scope; step 3, the Wirewood Lodge
dead-variant waste, belongs to another agent). Ledger: `docs/design/analysis-Wellwisher Elves.md`, "Open USER decisions"
item 3 and section "5e -- the 11 oracle-faster games". Scratch: `/workspaces/MagicDeckTester/build/scratch/wwelves/s5b/`
(manifests, .out/.err, per-game traces; index in `logs/wwelves/s5b/README.txt`). Pair games with
`python3 logs/wwelves/s5/pairdiff.py <err> <armA> <armB> <block>`.

## Done (commits)
* 3f11f478a: two cast-order levers, both DEFAULT OFF; the 5e ledger section; USER-decision item 3. Pushed to
  wip/wellwisher-elves. Windows CI is green (run 47603792344).
* decks/Elves byte-identity with both levers at their default: all four Stage 2 identity digests are unchanged
  (acacb890084a8e24 / 063e9738b94a570b / c46e1ab5aa398ae5 / 20d896ebed1629c9).

## 5e verdict
* The 11 oracle-faster games are a COVERAGE gap. 10 of the 11 are still slow at d8 b0 on the shipped order; only 2HG gi
  82 recovers. FD_ORACLE shows no fd-diverge. With a Priest of Titania or Elvish Archdruid live, every Elf shares the
  dork-growth tier (CastOrderRank 9), so hand order decides. The kicked Warcaller, or a dearer Elf, then taps the dork
  before the cheap Elves have grown it.
* `MTG_ELVES_SINK_LAST` lives in the shared ElvesBaseProvider::CastOrderActionRank: a kicked multikicker / squad cast
  ranks 11, after every creature.
* `MTG_WWELVES_FEEDER_CHEAP_FIRST` lives in WellwisherElvesProvider::ArrangeCastOrder and is list-specific: the casts
  feeding a live scaled dork go cheapest first. In the shared base it cut 5 decks/Elves lines that d8 b0 does not
  recover (std 9411001+60 and +1287; 2HG 9412001+287, +666, +879), through Concordant Crossroads and Leaf-Crowned
  Visionary, neither of which is in this list.
* The 11 games: sink-last recovers 6, cheap-first 2, and both together 9. Results are the same at d5 b20 and d8 b0. The
  residual games (std 199, 2HG 36) need the Wirewood Lodge burst sequencing, so no rule is proposed for them.
* Held-out A/B (fresh seeds std 9411001 / 2HG 9412001, d5 b20, paired):
  * Both on, Wellwisher Elves: std 3000 games 21 faster / 0 slower (4.6247 -> 4.6177); 2HG 1500 games 17 / 0
    (5.0153 -> 5.0040). Units +0.3% / +0.1%.
  * Sink-last alone: 5/0 std, 4/0 2HG.
  * Cheap-first alone: 16/0 std, 13/0 2HG.
  * No slower Wellwisher game in any arm, so no d8 b0 recovery is owed.
* decks/Elves with sink-last alone (its value_play d6): std 2000 games 3 faster / 0 slower; 2HG 1000 games 9 / 1. The
  slower game (2HG 9412001+752) recovers at d8 b0 (T4).

## Remaining
1. 5g miner, left running. Its PID is 3839766 under flock. It runs `bash scripts/mine_heuristics.sh` with GAMES=300,
   SEEDS="2002 3003", MTG_RSS_CAP_GB=16, on the build/Release binary as of 3f11f478a (levers off = shipped play).
   * Dump: `logs/heuristics/Wellwisher Elves.ewins.jsonl`
   * Report: `build/scratch/wwelves/s5b/miner.out`; log: `miner.err`
   * DONE marker: `build/scratch/wwelves/s5b/miner.done`. It counts as done only when newer than `miner.start`: a stale
     rc=126 from a failed first launch was overwritten.
   * Wait with `while kill -0 3839766; do sleep 60; done`. It may take hours: it was near game 221/300 of seed 2002,
     and seed 3003 is still to run.
   * When it finishes, read the ORDER / INCLUSION rules against 5e. We expect "cheap Elf before Priest-paid / dearer
     Elf" and "Elf before kicked Warcaller" pairs. Record the rules in the ledger, and A/B any rule that is new (5e
     step 6).
2. The final report to the coordinator. Push only wip/wellwisher-elves.

## Open USER decisions
1. Cast order (5e): recommend BOTH levers ON for this list and sink-last ON for decks/Elves. Both are shipped default
   OFF; neither is adopted.
2. From the earlier handoff: the provisional deferrals; the inherited Elves policies as this list's default (scaling
   sink and tap order, both recommended ON); and the discard draft classification (measured inert).

## USER rulings (VERBATIM)
* "There might be some logic in common with the other elf deck. I'll let you figure out how best to reuse that. Maybe it
  would be preferable to have some shared baseline code rather than just inheriting one from the other. That way it would
  be obvious if you are changing both. The shared baseline could either be a parent class they share or shared functions,
  whatever you find more useful."
* "The approximate idea of the discard heuristic is probably okay, but we will likely need to make some tweaks, at the
  minimum for new cards."
* (Name) "Wellwisher Elves"; the deck owner likes lifegain, so at least one or two lifegain cards are likely to stay.
