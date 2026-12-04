# Keep Mana d0 / leaf-quality evaluation -- HANDOFF (2026-12-04, agent 1 stopped at ~320K context)

Brief: `logs/keepmana/d0eval-brief.md` (read it first; CPU now **5 threads, `taskset -c 1-5`**, parent keeps core 0;
never push; nobody else edits src/ any more).

## USER quotes (verbatim, from the brief)
- *"We might want to evaluate whether the depth 0 problems are breaking anything for rollouts. If they are we might
  need to do a bit of work there."*
- *"Essentially I'm not worried about depth 0 much in particular, but I am concerned about having really low quality
  leaves."*
- The duplicate-legend gate is a USER ruling (2026-08-29 / 2026-11-18): report with evidence, do not change it.

## Method notes (read before re-running anything)
- Binary: frozen `build/scratch/keepmana/mullab/mtg` (8638e11df). Probe binary
  `/workspaces/MagicDeckTester2/build/wt/keepmana-d0eval/Release/mtg` (worktree
  `.claude/worktrees/keepmana-d0eval`, detached at 25d043b6e, built OK). With probe flags OFF it is
  digest-identical to the frozen binary on every arm (checked: all 10 base jobs' digests equal the main batch's).
- Every run uses `MTG_BOTTOM_ROLLOUTS=0` on ALL arms (heuristic bottom -> identical kept hands across depths; it
  changes kept hands vs shipped play, so these averages are not comparable with 5b's).
- Seeds: train 2002 (60 games) + 3003 (40 games) = 100 paired games per arm.
- Batch per-game results need `--game-log-dir <dir>` (NOT `--log-dir`; my first 1100-game batch lost its per-game
  data for that reason -- only aggregates survive in `build/scratch/kmd0/main/out.txt`).
- `MTG_NONCONV_TRACE_SEED`'s `[traj] committed_win` is USELESS on the shipped path (full-depth commit-the-line leaves
  committed_win unset = 9). The right instrument is **`MTG_FD_TRACE=1`**: `[fd] T<t> line win=W searched_depth=sd
  verified=v` per real decision. W beyond t+sd-1 is the d0 playout's value of the committed line's leaf.
- Tools (all in `logs/keepmana/tools/`): `traj.py` (single-game processes, 5 workers on cores 1-5, extra env args),
  `fd_an.py OUTDIR TAG REF_WINS [-v]` (leaf classification), `cmp_arms.py LOGDIR REF JOB...` (paired; `CMPV=-v` lists
  games), `endstate.py`, `showgame.py`, `walk.py` (claude-play walker; d0 frames carry no ai_choice -- not useful).
- Never `pkill -f <pattern>` (it killed my own shell); kill by PID.

## Findings so far (numbers + paths)

### A. Depth / budget ladder, 100 paired games (aggregates: `build/scratch/kmd0/main/out.txt`; per-game .wins for
d0, d1b0, d3b10, d5b20, d8b0: `build/scratch/kmd0/rerun/base/wins/`)
| arm | s2002 (60) | s3003 (40) | pooled | slower than d8b0 (games, all by exactly 1 turn) |
|---|---|---|---|---|
| d0 | 7.917 | 7.725 | 7.840 | 85 (unwon 40) |
| d1 b0 | 6.517 | 6.275 | 6.420 | 18 |
| d3 b10 (shipped d3) | 6.400 | 6.250 | 6.340 | 11 (s2002 gi 6,11,12,28,30,37,59; s3003 gi 13,19,22,36) |
| d3 b0 | 6.333 | 6.150 | 6.260 | per-game pending (traj2 d3b0) |
| d5 b20 (shipped d5) | 6.350 | 6.225 | 6.300 | 7 (s2002 gi 6,11,12,30; s3003 gi 19,22,36) |
| d5 b0 | 6.300 | 6.150 | 6.240 | aggregate only |
| d8 b0 (reference) | 6.283 | 6.150 | 6.230 | -- (NO arm is faster than d8b0 in any game) |
Reading: one searched ply on top of the d0 leaf (d1b0) already recovers 1.42 of d0's 1.61-turn gap. At UNLIMITED
budget, horizon 3 with d0 leaves is 0.03 turns from d8 (d3b0 6.26 vs 6.23) and horizon 5 is 0.01. The shipped
budgets cost more than the leaves: d3 b10 vs b0 = +0.08, d5 b20 vs b0 = +0.06. So the leaf/horizon share of the
shipped d3 gap (0.11) is ~0.03 and of the d5 gap (0.07) ~0.01; the rest is budget starvation (to confirm per game).

### B. Leaf fidelity (the headline), `MTG_FD_TRACE`, `build/scratch/kmd0/traj2/` (single-game reruns reproduce the
batch per-game win turns exactly). Each decision's committed value classified vs R = this game's realised win turn
(reachable from the position, so a LOWER bound on leaf error) and vs min(R, d8b0) (an UPPER bound once the game has
diverged). "in_window" = the win lies inside the searched horizon (exact, not a leaf value).
| arm / seed | in_window | leaf exact | leaf late 1 | leaf late 2+ | leaf no-win, win exists | leaf no-win, game unwon |
|---|---|---|---|---|---|---|
| d3b10 s2002 vs R | 58 | 178 | 19 | 0 | 16 | 16 |
| d3b10 s2002 vs d8 | 58 | 145 | 52 | 0 | 16 | 16 |
| d3b10 s3003 vs R | 39 | 122 | 16 | 0 | 2 | 8 |
| d3b10 s3003 vs d8 | 39 | 102 | 36 | 0 | 2 | 8 |
| d5b20 s2002 vs R | 58 | 148 | 13 | 0 | 9 | 16 |
| d5b20 s2002 vs d8 | 58 | 126 | 35 | 0 | 9 | 16 |
| d5b20 s3003 vs R | 39 | 99 | 13 | 0 | 0 | 8 |
| d5b20 s3003 vs d8 | 39 | 83 | 29 | 0 | 0 | 8 |
| d1b0 s2002 vs R | 56 | 267 | 23 | 1 | 9 | 32 |
| d1b0 s2002 vs d8 | 56 | 198 | 85 | 8 | 25 | 16 |
| d1b0 s3003 vs R | 39 | 172 | 26 | 1 | 4 | 8 |
| d1b0 s3003 vs d8 | 39 | 143 | 55 | 1 | 4 | 8 |
Meaning: the leaf (d0 playout of the committed line) is exact against realised searched play in ~85% of
leaf-valued decisions with a win, late by one turn in ~10%, NEVER optimistic, almost never 2+ late. The "no-win
while a win exists" leaves are concentrated in T8-edge games (s2002 gi 8, 16, 21 realise T8; gi 28 realises T8,
d8 = T7): the d0 playout from a T1-T4 leaf fails to reach a T8 kill. Note the shipped b10 search reaches only
searched_depth 1-3 at early turns (`searched_depth by turn` in fd_an output), so early decisions lean on leaves.
"Plan flips": not measured directly; the outcome-level answer is section A (leaf/horizon ~0.03 turns at d3, ~0.01
at d5).

### C. What d0 fails to do (the main mechanism, verified by `MTG_SOLVE_PROJ_TRACE=<turn>`)
- **Generic `EvalCard` prices every non-haste creature at 0 from turn 6 on** (`ExpectedAttacks` =
  clamp(6 - turn + 1, 1, 5), minus one for no haste; TurnSolver.cpp ~18809 / ~19097), and **never credits
  Emrakul's cast-trigger extra turn** (no `cast_trigger_extra_turns` term in EvalCard or in the greedy lethal
  projection). Greedy ranks by eval and breaks ties by smallest subset mask, so from T6 on it skips Emrakul /
  Ulamog / Kozilek / Omnath whenever any other positive-eval spell exists. Example: d0 seed 2012 gi10 T8 -- 27
  banked colourless + 10 lands, Emrakul (13 with Eye) in hand: `{Awakening}` e100 beats `{Awakening, Emrakul}`
  e100 on the mask tie; Emrakul#e0, Eye-tutor#e0, Kruphix#e0. Game unwon (d8: T6).
- d0 unwon end states (300 d0 games, `build/scratch/kmd0/d0logs/base`, `endstate.py`): 111 unwon; 79 of them hold
  an Eldrazi in hand at the end of T8, 87 have >= 6 lands -> the deck had the mana, the policy did not cast.
- **The duplicate-legend gate is NOT the problem**: d0 with `MTG_PRUNE_DUP_LEGEND=0` = 7.673 vs 7.700 (300 games,
  -0.027). And it does not apply to leaves at all: inside searched play `g_searched_play` is true, so the rollout
  playout DOES offer the second Emrakul (DecisionProviders.cpp ~4013). The brief's premise "a leaf is valued
  without the loop" is wrong on that count; what the leaf lacks is the VALUE of casting Emrakul (above).
- Bottom-of-list notes: Eye of Ugin has no mana ability, and the static keep rule counts it as a land (d0 gi5
  kept a 6 with Misty + Eye as its only lands) -- a keep-rule matter, not d0 play.

### D. Information-adding probe (uncommitted, worktree `.claude/worktrees/keepmana-d0eval`, diff in
`src/ai/DecisionProviders.{h,cpp}`, KeepManaProvider only, both DEFAULT OFF):
`MTG_KM_XTURN_LETHAL` (HasExtraLethalModel/ExtraLethalDamage: an extra-turn cast adds one more full attack of our
board + the cast bodies to the win projection) and `MTG_KM_XTURN_VALUE` (ComboCardValue for an extra-turn creature:
(board power + own power) x extra turns x DMG + own power x remaining attacks). Results, both flags on, 100 paired
games (`build/scratch/kmd0/rerun/probe/wins/`, compared copies in `build/scratch/kmd0/rerun/cmp/`):
| arm | base | probe | per-game |
|---|---|---|---|
| d0 | 7.840 | 7.590 (-0.25) | 23 faster, 0 slower |
| d1 b0 | 6.420 | 6.430 (+0.01) | 3 faster, 4 slower (s2002 gi28; s3003 gi4, 30, 37) |
| d3 b10 | 6.340 | 6.330 (-0.01) | 2 faster (s2002 gi6, s3003 gi13), 1 slower (s3003 gi4 6->7) |
| d5 b20 | 6.300 | 6.300 (0.00) | 1 faster (s2002 gi6), 1 slower (s3003 gi4 6->7) |
So fixing d0's biggest blind spot moves d0 a quarter turn and searched play by ~0. Slower games NOT yet explained
(s3003 gi4 at d3b10/d5b20, plus the d1b0 movers).

## Provisional verdict
**Partly / mostly no.** d0 is weak as a standalone player (7.84 vs 6.23; its blind spot is valuation of the
Eldrazi payoffs late, not the duplicate-legend gate), but its leaves are good enough for the search: leaf values
are exact or one turn late ~95% of the time, never optimistic, and at unlimited budget horizon 3 lands within 0.03
turns of d8 (horizon 5 within 0.01). The searched-play loss at the shipped settings is mainly BUDGET (d3: 0.08 of
0.11; d5: 0.06 of 0.07), pending the per-game split. The information-adding probe that fixes the blind spot gains
0.25 turns at d0 and ~0 at d3/d5.

## What remains, in order
1. Wait for `build/scratch/kmd0/traj2/CHAIN_DONE` (d3b0 trajectories, `d3b0_s2002/_s3003.tsv` give d3b0
   per-game win turns). Then attribute each of the 11 d3b10-slower games: d3b0 == d8b0 -> budget starvation;
   d3b0 slower -> horizon/leaf (then check with `fd_an.py -v` what the leaf said at the deciding turn).
2. For the 7 d5b20-slower games, run single games at `--depth 5 --budget-ms 0` (`--seed <base+gi> --game-index gi
   --games 1`; s2002 gi30 took ~13 min at d5b0) to split budget vs horizon.
3. Explain the probe's slower game s3003 gi4 (seed 3007, d3b10 and d5b20 6->7) and the d1b0 movers: diff the
   game logs (`--log-dir`) base vs probe; if it is the projection over-claiming the extra-turn kill, say so.
4. Optional: d3b0 / d5b0 probe arms (does the probe close the 0.03 leaf/horizon share at unlimited budget?).
5. Write the report + the ledger section (below, PROVISIONAL now) with every slower game explained. Proposed
   fixes to rank: (a) the extra-turn credit (info-adding; d0 -0.25, searched ~0) -- low payoff for searched play;
   (b) budget, not leaves, is where the searched loss is (budget is a settings question; USER said not to propose
   big play-budget cuts, raising is the user's call); (c) generic late-turn creature value (`ExpectedAttacks`
   horizon fixed at turn 6, ignores max_turns) is a cross-deck generic issue -- only via provider hook here.
   Nothing touches the duplicate-legend gate (USER-owned; evidence says it does not matter: -0.027 at d0, and
   leaves already offer the duplicate).

## Running jobs
- `build/scratch/kmd0/traj2/chain.sh` (d3b0 trajectories, 5 single-game procs on cores 1-5). DONE marker
  `build/scratch/kmd0/traj2/CHAIN_DONE`. Nothing else of mine is running.

## Probes built
- Worktree `.claude/worktrees/keepmana-d0eval` (detached 25d043b6e), uncommitted diff in
  `src/ai/DecisionProviders.h` and `src/ai/DecisionProviders.cpp` (KeepManaProvider: HasExtraLethalModel,
  ExtraLethalDamage, ComboCardValue behind `MTG_KM_XTURN_LETHAL` / `MTG_KM_XTURN_VALUE`, EnvOn, default off).
  Built binary `/workspaces/MagicDeckTester2/build/wt/keepmana-d0eval/Release/mtg`. Leave the worktree in place.
