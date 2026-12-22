# DPE: divergence-point evaluation for 1v1 duel A/Bs

USER 2026-12-22 (answering the proposal, `docs/design/duel-open-questions-2026-12-22.md` section E): *"Q1. That seems
worth a try."* Measurement tooling only: nothing changes play unless a batch duel job carries a `"dpe"` block.

## Why

A whole-game paired duel A/B is noisy: once one decision differs, every later draw and decision differs too, so a flip
mostly measures churn after the change acted (160 pairs gave about +-4.6 pp). DPE removes the variance before the first
divergence, samples the hidden information M times per divergence with common random numbers (CRN), and attributes the
effect to the decision the change made.

## Method

1. **Locate.** Both arms of every pair run with `"dpe": {"trace": true}`: one `[dpe-ht]` line per half-turn START with a
   position digest (`dpe::PositionDigest`: both sides' zones in order, life, poison, counters, and each side's
   action-log digest, the one the A/B compares to call games identical), plus `ht=END`. The first index whose digests
   differ is `i`; the divergent half-turn is `h = i - 1` (`i = 0`: the arms differ already in the mulligan, "setup", not
   evaluated). Identical sequences = identical games (value 0).
2. **Continue.** One job per (pair, m = 1..M): arm X's job with `"dpe": {"half": h, "redraw": m, "decider", "keep_top",
   "arm": <arm Y's job>}`. The job plays X's game to the start of `h` (the games are deterministic, so this IS the
   recorded prefix: the `[dpe]` line's `pre=` digests must equal each other and the locate run's), re-draws, lets X play
   `h`, then plays on; then Y's game the same way with the SAME re-draw, switching to the continuation's levers (default
   X's; `"cont"` names another) at the start of `h + 1`.
3. **Re-draw** (`src/duel/DuelDpe.cpp`), at the start of `h`, of what the DECIDER (the side whose levers differ) cannot
   know: its own library's unknown positions (known positions, the known bottom and the placed bottom block's membership
   stay, as `Library::ShuffleUnseen` keeps them) except its top `keep_top` cards (1 when it takes `h` with a draw step:
   the card it sees before the divergent decision), and the other side's hidden hand cards and every library card not
   publicly known. Each pool is put in card-number order before the seeded shuffle, so the sample depends only on WHICH
   cards are hidden and the seed: both arms (equal states at the snapshot) get the same sample and it never leaks the
   real order. `redraw = 0` = no re-draw (the recorded game).
4. **Shortcut.** When Y's position at the start of `h + 1` equals X's (the re-drawn world made both arms play the same
   half-turn), Y stops and takes X's result: the same position played on with the same levers. `"shortcut": false`
   plays it out (a check of that assumption: the engines' internal caches differ between the two prefixes).
5. **Value** of a divergence = mean over m of (Y win - X win) for the decider's deck. The effect = the mean over
   divergent pairs, 95% CI over pairs (normal); per game = that x the fraction of pairs that diverge.

Seat swap: `locate --seat-swap` adds each pair with the decks' seats exchanged (`__sw`; the decider follows the levers).
Recovery (the adoption bar's d8 b0 check): `recovery` writes the worse arm from the same snapshots with its decider at
`dec_depth` / `dec_budget_ms` for the divergent half-turn only, continuing on the other arm's levers.

## Interface

`scripts/duel_dpe.py locate | plan | run | report | recovery` (its docstring). `run` holds BOTH box locks
(`build/scratch/claude_box.lock`, `build/scratch/control-mode/BOX.lock`) and writes `<stage>/batch.DONE`.
Engine: `duel::DpeCtl` (DuelRunner.h), the duel `"dpe"` block (BatchRunner.cpp `Job::Dpe`), `[dpe-ht]` / `[dpe]` lines.

## Limits (known, stated)

* The snapshot granularity is the HALF-TURN, the only point where both side threads are idle. A divergence inside a
  half-turn is evaluated from the start of that half-turn: the re-draw keeps the decider's draw (`keep_top`) but a
  cantrip before the divergent action draws from the re-drawn library, and the other side may respond differently on a
  re-drawn hand, so the arms do not always re-diverge (those continuations score 0 under CRN: the estimate is the
  lever's value over that half-turn, diluted, not biased).
* The other side's re-drawn hand is a uniform sample of its hidden cards: its earlier play is not used to infer it.
* Face-down morph identities are not re-sampled (none of the 1v1 small set plays morphs).
* Levers switched at `h + 1`: the per-job flags, the value arm and the duel switches read during play (`DpeLevers` in
  DuelRunner.cpp). A continuation differing in structure (deck, seed, nc, race, blocks, depth, budget) is refused.
* In-process duels only (not `"proc": "split"`).
* Cost: every continuation replays its prefix (no in-memory snapshot of the side engines); the prefix is the cheap,
  early part of the game, and the shared mulligan is computed once per process.

## Checkpoint

See `logs/duel/dpe/` (summaries) and `build/scratch/duel/dpe/` (runs). Branch `wip/duel-dpe`.
