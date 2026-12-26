# Duel attack-hold search: where it spends, what it buys, and how to prune it

Status: A/B READY (2026-12-26, branch `wip/duel-ahprune`). The search is ON by USER ruling; the prunes below are
built DEFAULT OFF and wait on the A/B in section 6 and the USER's agreement.

## 1. USER ruling (verbatim, 2026-12-26, D-6)

> "I think we want a search for this pretty much regardless. Then the question is just how much we prune this.
> Obviously attacking in all situations with all creatures is a terrible idea in 1v1, but there likely are a number of
> cases where we can determine "just attack" or "just hold" is the right move and we should prune those."

Commit `61dc2f1a3` makes `MTG_DUEL_ATTACK_HOLD` default ON (`EnvOn(..., true)`; `=0` restores the standing attack
exemption). It is a completeness change: it adds branches only, so it needs no A/B to adopt. Its GT moves are accepted
as a play change.

## 2. The lever, as built

On a duel side (`GameState::duel_hex_search`), `AppendSubdecisionAxes` (TurnSolver.cpp, "DUEL: ATTACK vs HOLD TO
BLOCK") takes every plan of a pre-combat enumeration that is not projected to win this turn and has no combat pins. It
applies the plan, takes the natural declaration (`DeclareAttackerIndices`), and keeps each declared creature `q` for
which `dueldef::MayHoldToBlock` holds. Interchangeable attackers are grouped into classes (name, power, remaining
toughness, counters, attachments, token-ness; at most four classes). Every hold-count vector becomes a variant carrying
hold codes on its combat suffix. Variants are appended after every base plan, fewest held first (budget-staged). The
base plan, which includes the natural attack and "do nothing more", is never removed.

The fan runs at EVERY searched pre-combat enumeration of a duel side: the decision's own turn, every later turn of
that side inside the search window, AND every turn of the horizon rollouts. `SimulateToEnd` is not a greedy policy
playout here: it solves each simulated turn with `SolveWithLookahead` (`s_fd_leaf_depth`, default 1), which enumerates
plans, so the fan runs there too (`g_rollout_nest > 0`). The probe (3b) puts half of all hold variants in rollouts.
Only the true greedy runners (`TurnSolver::Solve` under a `GreedyPermit`) never see it.

## 3. Measurements

### 3a. The census (stage3_stack, a7036f467): what it really measured

`build/scratch/duel/stage3_stack/manifest.json` put side B's levers in a top-level `"b_flags"` key. `BatchRunner`
reads `b_flags` only inside the `"duel"` object (`BatchRunner.cpp`, `dj.contains("b_flags")`), and an unknown
top-level key is not rejected. **So in the AH and DR arms only seat A had the lever; seat B played its env default
(OFF).** The per-deck "both seats" numbers therefore compare "this deck flagged in seat A, unflagged in seat B" against
base. The A/B in section 6 puts `b_flags` inside `"duel"`.

With that caveat, here is what the census shows (200 paired deals, base vs AH):

* **156 of 200 games are byte-identical** (both sides' digests equal). The hold changed nothing in 78% of games.
* **44 games diverge.** Their FIRST divergent decision (`build/scratch/ahprune/firstdiv.py`, trace step streams
  compared with job names and score brackets stripped):
  * 4: an attack declaration where AH held a creature that base sent (EE__Cyclone__00 r6, MBurn__Stompy__06 r2,
    MBurn__Stompy__08 r3, Merfolk__Stompy__02 r2);
  * 5: a declaration or cast where AH attacked MORE, or attacked instead of casting;
  * 35: a non-combat decision (land drop, cast choice, a T1 land in 7 games). Here the hold variants changed the
    search's valuation of later turns (holds at later window turns), or they changed what a finite budget reached.
* **9 flips** (winner changed): MBurn gained 2 (both first-diverge at an observed root hold: MBurn__Stompy__06 and
  __08). Merfolk gained 3 and lost 2, Stompy gained 2 and lost 1, Cyclone gained 1 and EE gained 1; all of those
  first-diverge at a non-combat decision. Per deck, net change is within one game.
* **CPU**: 1.17x overall (AH 111,418 s vs base 95,000 s side-CPU over 200 games): EE 1.26x, Stompy 1.38x, Merfolk
  1.21x, MBurn 1.22x, Cyclone 1.01x. Since only seat A carried the lever, the both-seat cost is likely higher.

### 3b. The trace (MTG_DUEL_AH_TRACE, print only) and the 36-game probe

**The trace.** One `[ah]` line per `AIEngine::DeclareAttackers` outside a rollout on a duel side:

`[ah] job=<batch job> real=<0|1> seed=S T<turn> me= life= opp_life= held=[name{kill= surv= stop= dmg= threat=}...]
atk=[...] mine=[...] opp=[...] c0=calls/plans/holdable/variants/us c1=... c2=... shape=[8] pruned=[chump,safe,..]
root_units hold=U/N base=U/N`

c0/c1/c2 = the fan at the root turn / a later window turn / inside a rollout (calls, plans seen, plans with a holdable
class, hold variants appended, microseconds in the fan). `shape` counts root-turn holdable classes by
`kill*4 + (threat>=life)*2 + (dmg>=stop)`. `root_units` bills `budget->Used()` around each candidate's `SimulateToEnd`
at the outermost `SolveWithLookahead` to hold or base candidates (the FullSearchLine path is not billed). The counters
are thread-local per game seed and print (then reset) on that thread's next declaration.

`job=` was added because arms share seeds (`6057a8d23`). **`real=` was added after the probe (`c1d768da9`):** the probe
printed 14,958 lines for 36 games, about 30x the real declarations, because scratch engines (forecasts, window
scorers) also call `DeclareAttackers` on copies outside rollouts. `DuelRunner` now sets `dueldef::t_ah_real` around a
side's real turn (`RunDuel` and the split `Half`); `ab_report.py` counts and lists only `real=1` declarations, and
sums the fan counters over every line (a scratch line carries fan work too). Checked on two probe games rerun at `c1d768da9`
(`build/scratch/ahprune/realchk/`): exactly one `real=1` line per side-turn (25 of 542 lines), and both games' digests
equal the probe's (the marker is print only). 3 of those 25 real declarations held a creature. So the probe's "held"
list below is qualitative only; the A/B's control arm gives the real count.

**The probe** (`build/scratch/ahprune/probe/`, binary `6057a8d23` Release, 2 lane threads, report in `report.txt`): AH
and SAFE arms, 18 deals (MBurn/Stompy/Merfolk pairings, deals 00-02, both seats; census seeds +100000).

* **SAFE vs AH: 0 flips, 16 of 18 games byte-identical** (both digests). Mean rounds 5.06 -> 5.11. The two divergent
  games both first-diverge at a cast choice of the Merfolk side (Vodalian Hexcatcher vs Silvergill Adept on round 2;
  Kumena's Speaker vs Tide Shaper, then no attack, on round 3), not at a declaration: the pruned holds changed a
  later-turn valuation or what the budget reached. One gives MBurn a win a round later (Merfolk survived round 3);
  the other keeps winner and round.
* **CPU: SAFE 1.010x AH** (14,908 s vs 14,754 s side-CPU). SAFE removed 3,115,076 hold classes, but play is
  budget-bound: every decision spends its unit budget, so removed work is re-spent elsewhere, not saved. A prune here
  is judged on work removed and on quality, never on wall (CLAUDE.md, COLLAPSE WASTED SEARCH). Per-game CPU is noisy
  on the shared box (identical games differ by up to 50%).
* **Where the fan runs (AH arm, every line summed):**

  | context | fan runs | plans seen | plans with a holdable class | hold variants | variants per plan | fan time |
  |---|---:|---:|---:|---:|---:|---:|
  | root turn | 104,000 | 4,945,466 | 2,314,571 (47%) | 4,095,186 (10% of all) | 0.83 | 293 s |
  | window turn | 441,287 | 20,329,656 | 8,983,873 (44%) | 16,075,805 (39%) | 0.79 | 1,037 s |
  | rollout | 366,495 | 20,344,088 | 10,494,780 (52%) | 21,006,631 (51%) | 1.03 | 964 s |

  **90% of hold variants are on later window turns and inside rollouts**, not on the turn being decided. Where the fan
  runs it roughly doubles the plan list (0.8-1.0 extra variants per plan). The fan's own construction (a state copy
  plus `ApplyPlanDirect` per plan, plus `DeclareAttackerIndices` and the class keys) is 2,294 s, **15.6% of the AH
  arm's side-CPU**. That figure includes the trace's own `HoldShapeOf` per holdable creature, which an untraced run
  does not compute, so the real share is lower; the census's untraced 1.175x is the upper bound for the whole lever.
* **At the lookahead root, hold candidates take 35.6% of the candidate units** (3.17M of 8.90M units; 1.88M hold
  candidates vs 2.99M base). Hold variants are appended after every base plan, but they are not starved: a third of
  the root's spend goes to them.
* **Root-turn holdable classes by shape** (2,966,043):

  | kill | threat>=life | dmg>=stop | classes | share |
  |---:|---:|---:|---:|---:|
  | 1 | 0 | 1 | 1,473,435 | 49.7% |
  | 0 | 0 | 1 | 529,052 | 17.8% |
  | 1 | 1 | 1 | 516,938 | 17.4% |
  | 0 | 1 | 0 | 164,149 | 5.5% |
  | 0 | 1 | 1 | 132,205 | 4.5% |
  | 1 | 1 | 0 | 86,497 | 2.9% |
  | 1 | 0 | 0 | 42,499 | 1.4% |
  | 0 | 0 | 0 | 21,268 | 0.7% |

  **71.5% of the holdable classes can kill a defender creature by blocking** (typically a 2/3 Swiftspear or a 2/2
  lord against 1/1 mana elves), so CHUMP and SAFE, which only touch `kill=0`, can reach at most 18.6% of the root's
  classes (`kill=0`, no lethal crack-back). In 30.3% of classes the visible crack-back is lethal (`threat >= life`).
* **Held declarations (qualitative; old binary, scratch lines included):** 321 lines held a creature. The recurring
  patterns: Swiftspears or mana elves kept home against 1/1s at high life (kill=1, no danger: a deterrent hold), and
  creatures held at low life against a lethal crack-back (Merfolk at 2 life against two 5/5 Craterhoofs: kill=0,
  stop=5, threat=10 -- exactly THREAT_FIRST's case).

## 4. Candidate prunes and their classification

### 4a. Sound folds already in the lever (default ON, no flag)

Each of these removes only variants that cannot differ from their base plan in any legal continuation.

* **S1. No defender creature could attack next turn (the cost pre-check, `defender_may_attack`).** A hold differs from
  the attack only in that the held creature is untapped on the defender's turn, and that matters only if it blocks.
  It can block only an attacking creature (CR 509.1a). If the defender controls no creature with positive power that
  is not a Defender, and no plan can give it one (`deck_may_gift_creature`), no block happens. So every hold variant
  plays out exactly as its base plan. The check is on the pre-apply board. The per-plan test S2 re-checks on the
  post-apply board.
* **S2. `q` cannot legally block any defender creature that could attack (`MayHoldToBlock`).** Same argument, per
  creature: `ctrlblock::CanBlock` applies every per-pair blocking restriction on the board (flying/reach, landwalk and
  "can't be blocked", fear, power-gated evasion, the lord-type restriction, and `q`'s own "can't block"). With no
  legal block, the held `q` sits untapped through the defender's turn and does nothing that the tapped `q` would not.
  Caveat (shared with the whole fan): the test reads the board after the plan's pre-combat actions. A creature or
  effect that appears later (main 2, the defender's own turn) could change legality. Since the fan never ADDS a line
  the base cannot reach (the base attack stays), being sound here only needs the converse: a creature S2 drops can
  never block anything. That holds as long as the evasion persists into the defender's turn. Landwalk depends on our
  lands, which only grow; flying depends on printed and anthem keywords. This is the lever's standing approximation,
  not something a prune introduces.
* **S3. A plan projected to win this turn (`wins_this_turn`) gets no holds.** If the game ends in our combat there is
  no defender turn to block in.
* **S4. A plan whose combat is already pinned gets no holds** (the Stuffy/reflection fans own that combat suffix).
* **S5. Interchangeable attackers are folded by COUNT** (identity class: name, power, remaining toughness, counters,
  attachment count, token-ness). Holding Swiftspear #1 or Swiftspear #2 produces boards that differ only in card
  numbers.

### 4b. Further sound candidates examined (none adds measurable value on the small set)

* **Menace (a lone holder cannot block it).** Not sound as a board test. A second blocker can appear after the fan
  decides: a main-2 cast, a flash creature, an Opalescence-animated enchantment, Aether Vial on the defender's turn.
  None of the small set's creatures has menace anyway.
* **"Can't attack" on the defender's creature (Pacifism-style auras, attack locks).** Sound, since an attack
  restriction persists into its turn. But no card in the five small-set lists imposes one on the opponent's creatures.
  Worth adding with the first deck that does.
* **Vigilance attackers.** Attacking does not tap them, but the attack can still get them killed in combat, so the
  hold is not identical. Not sound.
* **"Holding more creatures of a class than there are attackers it can block."** Not sound: double blocks kill bigger
  attackers (`BestGang`).
* **The game's round cap** (our last round: no defender turn follows). Sound, but it fires at most once per game, at
  round 15. Not worth the code.

**Conclusion: the provable folds are already in the lever.** Everything left that removes hold variants needs a
judgement about value. That is section 4c, and it is lossy by definition.

### 4c. Heuristic prunes (DEFAULT OFF, built)

All four are heurarm slots (so a manifest's `flags` / `duel.b_flags` sets them per side) read through `EnvOn(...)`
DEFAULT OFF. Each RESTRICTS or ORDERS the hold variants only: the base plans, which include the natural attack and
"do nothing more", are never touched, and the search still branches over every variant that remains (no greedy pick).
They share one per-creature description, `dueldef::HoldShapeOf(state_after_plan, q)`:

| field | meaning |
|---|---|
| `kill` | `q` blocking alone kills some defender creature it can legally block (`OneOnOne`'s `a_dies`) |
| `survive` | `q` survives some such block |
| `stop` | the most damage one block by `q` keeps off us |
| `dmg` | `q`'s unblocked damage this turn (what the hold gives up) |
| `threat` | the summed unblocked damage of every defender creature with power > 0 that is not a Defender (the visible crack-back) |
| `life` | our life |

`kAhSafeMargin = 3` stands in for what the board does not show: a burn spell, a haste creature, a pump.

* **`MTG_DUEL_AH_PRUNE_CHUMP` ("just attack": a chump nobody needs).** Drops `q`'s class when `!kill && !survive &&
  threat + 3 < life`. Heuristic: a creature that dies to every block it can make, and kills nothing, has only one use
  at home, which is to absorb a hit we can afford to take. Risk: the visible board understates the crack-back (a
  pump spell, Rancor, an Overrun-style finisher, a flash creature), or the trade of life for tempo matters over more
  than one turn (a race we lose by exactly the chumped damage). The margin covers one burn spell's worth.
* **`MTG_DUEL_AH_PRUNE_SAFE` (CHUMP plus walls).** Drops the class when `!kill && threat + 3 < life`, whatever the
  block does to `q`. Heuristic: out of danger, a block that kills nothing only saves life we do not need. Risk:
  CHUMP's, plus a wall that would have blanked a key attacker for many turns (a 1/3 against a 2/2 lord), where the
  life it saves compounds.
* **`MTG_DUEL_AH_THREAT_FIRST` ("just hold", an ORDER).** A variant whose held creatures' summed `stop` brings a
  lethal visible crack-back (`threat >= life`) below our life is scored just BEFORE its base plan instead of after all
  base plans. Nothing is removed. At a finite budget the hold is reached first, and an equal-turn tie goes to it.
  Risk: the summed `stop` is an upper bound (two blockers may want the same attacker); and an ordering that favours
  holds can cost a race the attack would win a turn earlier, if the budget never reaches the attack's line. It is
  inert at unlimited budget except for tie-breaks.
* **`MTG_DUEL_AH_ROOT_ONLY` (cost lever).** The fan runs only on the root turn of the outermost solve (`ah_ctx() ==
  kAhRoot`), not on later turns inside the search window and not in rollouts. Heuristic: the root decision is the
  one that is played; later-turn holds only refine its valuation. Risk: lossy at EVERY budget, including unlimited;
  a line whose value depends on holding next turn too (a two-turn race) is valued as if we must attack then. Under
  the 2026-10-06 completeness rule it could only be adopted with data plus the USER's agreement (the 2026-12-22
  refinement), or reshaped as a wave (later-turn holds admitted after the root's).

## 5. Unit tests

`test/unit/test_duel_sweep_s4.cpp` (all pass at `6057a8d23`, 5,846/5,846 in the full suite at `4c88cb928`):

* "Duel sweep 17: MTG_DUEL_ATTACK_HOLD searches keeping home a creature that can block the crack-back": now checks
  the default (ON) and an explicit `=0` arm.
* "Attack-hold prunes: the hold's shape": a chump that saves us (Swiftspear vs a 5/5 at 3 life: !kill, !survive,
  stop 5), a wall (Sea Gate Oracle: survive, stop 1), a trade (vs Llanowar Elves: kill).
* "Attack-hold prunes: CHUMP and SAFE restrict the hold fan only, and only out of danger": every fixture has a hold
  with the prunes off; CHUMP removes the 20-life chump and keeps the base-plan count; keeps the in-danger chump, the
  wall and the trade; the margin edge (life 8 keeps, life 9 prunes, against 5 power); SAFE also removes the wall and
  keeps the in-danger chump and the trade.
* "Attack-hold prunes: THREAT_FIRST ...": the same holds and bases, the hold now before its base plan; out of danger
  the order is unchanged.
* "Attack-hold prunes: ROOT_ONLY ...": with no search frame open the fan still runs, and the searched line still keeps
  the blocker home.

## 6. The A/B (the parent's big job)

* Manifest: `build/scratch/ahprune/ab/manifest_ab.json`, 1,000 jobs: arms AH (control: the USER-ruled default),
  CHUMP, SAFE, TFIRST, ROOT, each x 200 games (the small set's 10 unordered pairings x 10 deals x both seats). Fresh
  seeds: the census's +200000 (side A 9700001.., side B 9710001..), game_index +200. The 36-game probe used +100000,
  so the A/B is held out from it. Both sides carry each arm's levers (`flags` for A, `duel.b_flags` for B).
  `manifest_ab_with_off.json` adds an OFF arm (1,200 jobs).
* Generator: `build/scratch/ahprune/make_ab.py OUT_DIR [--with-off]`.
* Runner: `nohup setsid bash build/scratch/ahprune/run_ab.sh /workspaces/MagicDeckTester/.claude/worktrees/duel-ahprune
  > /dev/null 2>&1 < /dev/null &`. A 2-turn dry run first (`ab/dry.DONE`), then the batch under both box locks at
  `nproc` threads with `MTG_DUEL_AH_TRACE=1` (`ab/batch.DONE`, `--resume`).
* Binary: the worktree's `build/Release/mtg` at `c1d768da9` or later (it must carry the `real=` marker), or
  `build/PGO/mtg` when its stamp matches `HEAD:src` (byte-identical games).
* Cost: the probe's AH arm averaged ~820 s side-CPU per game on MBurn/Stompy/Merfolk with both seats flagged (the
  census, seat A only, all five decks: ~557 s; EE and Cyclone games are the long ones). Budget-bound play makes the
  prune arms cost about the same as AH. Estimate **~200-240 CPU-h for the 1,000 jobs, about 9-11 h on 24 threads**
  plus the tail; the OFF arm adds ~200 games at about the census base's ~475 s (~26 CPU-h).
* Report: `python3 build/scratch/ahprune/ab_report.py build/scratch/ahprune/ab` (per arm vs AH: per-deck wins of 80 (each deck plays 4 pairings x 10 deals x 2 seats),
  flips by winner, mean rounds, CPU; then the control's census and every real declaration that held).

## 7. Recommendations and open questions

Adoption of any prune is the USER's decision after the A/B. These are the recommendations going into it.

* **Run the 1,000-job A/B without the OFF arm.** The USER ruled the search ON, so OFF is not a candidate; it would only
  re-measure the lever's both-seat cost against no search (the census measured seat A only, 1.175x). Add it
  (`manifest_ab_with_off.json`) only if that cost number is wanted.
* **SAFE: the most promising "just attack" prune.** On the probe it changed no winner and 16 of 18 games were
  byte-identical, while removing 3.1M hold classes (out of danger, a block that kills nothing). Adopt only if every
  deck's aggregate is net <= 0 vs AH on the 200 held-out deals, the games it slows recover at d8 b0 (or under DPE),
  and the USER agrees. A loss must be confirmed on a second seed set, and the root cause may be the OPPONENT's side
  (both probe divergences were Merfolk cast choices).
* **CHUMP:** a strict subset of SAFE (it keeps walls). Worth keeping in the A/B as the low-risk fallback if SAFE's wall
  removals cost anything.
* **THREAT_FIRST:** an order, removes nothing, so its only effect is under a binding budget and on ties. The lethal
  crack-back case is 30% of root classes, so it has room to matter. Adopt on a net <= 0 A/B with the USER's agreement.
* **ROOT_ONLY: the big work cut (90% of hold variants are on window turns and in rollouts), and the riskiest.** It is
  lossy at every budget, so under the completeness rule it can ship as a gate only with data AND the USER's agreement
  (the 2026-12-22 refinement). If the A/B shows it neutral, the preferred shape is a WAVE: root-turn holds first,
  window and rollout holds admitted only once the root's base and hold candidates are spent. Built that way it is
  inert at unlimited budget.
* **Where the remaining volume is: `kill=1` holds (71.5% of root classes).** CHUMP and SAFE cannot touch them. The
  common case is a deterrent hold: a Swiftspear or a lord kept home against 1/1 mana elves at high life. A "just
  attack" rule for it (for example `kill=1` with `threat + margin < life` and the killable defender creatures all
  power <= 1) is the next candidate, to be designed from the A/B control's real held declarations, not from the
  probe's (which include scratch-engine lines).
* **A sound cost cut to try first (no A/B needed): build the hold variants lazily.** The fan's construction (a copy and
  `ApplyPlanDirect` per plan at every enumeration) costs up to 15.6% of side-CPU in the probe (trace included).
  Variants are appended after every base plan, so materialising them only when the search reaches the tail (the
  `pb_lazy` pattern) produces identical lists and removes the construction wherever the budget stops first. It is
  a pure speedup. It should leave play byte-identical; check that, since any budget units billed inside the
  construction (or a memo keyed on the list) would move play, and then it is accepted as a play change.

Open questions for the USER: none yet. The prune adoptions wait on the A/B numbers.
