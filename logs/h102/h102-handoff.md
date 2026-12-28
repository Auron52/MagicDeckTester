# h102 handoff (2026-12-28 ~14:30 UTC)

Branch `wip/h102-fix-20261228` (worktree `.claude/worktrees/h102-bisect`), pushed. Report: `logs/h102/report.md`.
Scratch: `/workspaces/MagicDeckTester/build/scratch/h102-bisect/`.

## Done
- Culprit: **25402952e** (Cantrips squash; hunk from d66e6f8d8). It dropped the `DirectDamage` test from the
  CollectActions cast-scry twin post-pass, so every non-burn `cast_scry` (Preordain/Opt draw spells, Loran's
  Escape's base cast) is twinned per scry disposition in every deck. Hinata's Preordain -> 5 casts.
  Evidence: mtg.base (parent) T5 50 s b13668255bdb1fc6; mtg.25402952e still running at 420 s; mtg.new +
  `MTG_CAST_SCRY_SEARCH=0` = base digest byte for byte (Preordain is Hinata's only cast_scry card).
- bd25e4c69 `MTG_CAST_SCRY_OPT_IN` (default ON, heurarm slot `CAST_SCRY_OPT_IN`): non-burn twins only when the
  provider opts in (`DecisionProvider::SearchesNonBurnCastScry`, Cantrips true). h102 at tip: ON -> T5 53 s
  163,618 units b13668255bdb1fc6 (= base); OFF -> T6 4,826 s 680,496 units 050af4c1dc7cbac1 (= 1c03cf1c4).
- 0db4e6d2f `MTG_BP_PRICED_HALT` (default OFF): stop a derivation walk once its priced stop tripped. h102 with
  twins on: same digest/units, 4,644 s vs 4,826 s side by side (-3.8%); refused visits 268M -> 31M. Minor.
- perf (`perf.data`, `perf.halt.data`): 79% WalkOrchardDomain (Forbidden Orchard subset collection inside
  breakpoint derivations), SubsetPayableSequential + line-payer re-runs of failed walks; derivations charge no
  unit, hence wall 90-140x vs units 4x.

## Running / queued (all mine; kill freely)
- **Pooled A/B**: `ab/run_ab.sh` (PID 2497244, setsid) waits on `flock line-payer/bigrun.lock`, held by the
  odometer agent's `build/scratch/odometer/ch/chain.sh` (stage 2 of 3 at 14:15; expect release ~16:30-18:00
  UTC). Then runs `ab/mtg.ab` (= `mtg.fix1`, bd25e4c69 build) on `ab/ab.json`: 6 decks x {fix,nofix} x 300
  games, seed 88101 (held out), d5, budget hinata 30 / others 20, per-job flag `MTG_CAST_SCRY_OPT_IN`,
  `MTG_PGO=0`, `MTG_RSS_CAP_GB=30`, `--threads $(nproc)`, `--game-log-dir ab/gl`. Status `ab/status`,
  DONE marker `ab/DONE`. Decks: hinata, niv, worldfire, donate, stuffy, cantrips (every deck with a non-burn
  cast_scry card).
- **Mini identity check** (lane, 2 slots): `mini/run.sh`, Cantrips + Stuffy 16 games each arm, seed 88901,
  DONE `mini/DONE`, logs `mini/gl`. Expect Cantrips fix == nofix digests (it opts in).

## Remaining, in order
1. When `ab/DONE` exists: `python3 ab/analyze.py ab/gl ab/replay.json` (pairs arms per game: mean turn,
   faster/slower, same-digest count, units ratio; writes a d8 b0 replay manifest for every game where the FIX
   arm is slower). Check `.units` format against the parser (it assumes `gi units` lines).
2. Run `ab/replay.json` (d8 b0, `ignore_play_profile`) as ONE batch (big-run lock if large, else box_lane
   <=2 slots). Each fix-slower game must recover (fix arm at d8 b0 <= nofix play result), else root-cause.
3. Report Cantrips explicitly: it opts in, so the fix should be byte-identical there; if any Cantrips game
   moves, say so (its bucket bottoming / no-trade work is USER-adopted; do not undo it).
4. Stuffy Doll: Loran's Escape's base cast was twinned twice (step 9d + the post-pass) since 25402952e; the
   fix removes the second fan. Report whether Stuffy moved.
5. Fill the A/B section of `logs/h102/report.md`, commit (`git add -f`), push the wip branch only.
6. Open USER decisions to surface (do not decide): (a) adopt `MTG_CAST_SCRY_OPT_IN` default ON (reverts the
   unmeasured engine-wide rollout for Hinata/Niv/Worldfire/Donate/Stuffy) vs keep the twins and give those
   decks a Preordain prune; note the no-greedy rule: without twins Preordain's scry is again the provider's
   single pick at resolution (as it was before 25402952e). (b) whether to A/B `MTG_BP_PRICED_HALT` (byte-
   identical on h102, -3.8% wall) for default ON. (c) The accepted regression GT contains the slow h102 game;
   re-accept after adoption.

## USER rulings (verbatim, from the brief)
- "The mana system NEVER adds branches." "best way to pay turn with plan X is not something that should add branches." "the search informs the mana system."
- NC: "We need to make the tricky payment decision before we reveal the new cards." "Importantly we cannot look at our actual future first."
- Adoption bar (USER 11-24): many decks gain at play settings, and every slower game must recover at `--depth 8 --budget-ms 0`. Clear clairvoyance is excepted; check it with MTG_NC_SEARCH=1. CPU is minimised, never justified by headroom.
- Completeness: a budget may re-price work, but it may not make a line unfindable at unlimited budget.
- Box: one big process at a time under the flock; small jobs via box_lane <=2 slots; never `./build.sh pgo`;
  no `timeout`; no `pkill -f`/`pgrep -f`; never touch `references/`; never push `phase-1-2-deck-analyzer`.
