# Duel attack-hold search: where it spends, what it buys, and how to prune it

Status: IN PROGRESS (2026-12-26, branch `wip/duel-ahprune`). The search is ON by USER ruling; the prunes below are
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

The fan runs at EVERY searched pre-combat enumeration of a duel side: the decision's own turn, and every later turn of
that side inside the search window. Greedy playouts (`TurnSolver::Solve`) do not enumerate plans, so the fan does not
run beyond the horizon.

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

### 3b. The trace (MTG_DUEL_AH_TRACE, print only)

TBD (filled from the probe and from the A/B's control arm).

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

TBD

## 5. Unit tests

TBD

## 6. The A/B (the parent's big job)

TBD

## 7. Recommendations and open questions

TBD
