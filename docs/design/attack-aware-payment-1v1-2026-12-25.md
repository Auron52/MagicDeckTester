# Attack-aware payment in 1v1: the payer offers, the attack step chooses (deferred, 2026-12-25)

## Context

Before combat, the payer sometimes taps a creature that would have attacked when a non-attacking source could have paid
instead. Measured on 18,000 goldfish games (`logs/partial-line/attack-tap-report.md` on `wip/partial-line-measure-20261225`):
917 substitutable taps, concentrated in the Elf decks.

The goldfish fix is a within-turn optimisation in the line payer, adding no search branch: among the payments that
realise the turn's plan identically, take the one that keeps the intended attackers untapped. In goldfish the intended
attackers come from the engine's own attack policy. Work: `wip/attack-pay-20261225`, report
`logs/line-payer/attack-pay-report.md`.

## USER rulings (2026-12-25), verbatim

* "best way to pay turn with plan X is not something that should add branches."
* "Yes, and even in the case where the search does inform the mana system the mana system itself is not adding the
  branches. The search is seeing what it might need and letting the mana system know. The mana system NEVER adds
  branches."
* "Similarily in 1v1 the search chooses what attacks and not. We may have to get that information from the search to
  inform us. In goldfishing the decision is simpler because there is no evasion and such, but in a real game perhaps the
  bird would be the right decision for the attack because of the flying."
* "We'll have to figure out how that fits in with the current 1v1 design. I think preferable would be more like a
  priority from 1v1. I suppose that does create an extra branch, but it's not the end of the world if it happens in the
  search attack step. Realistically it does need to consider what it wants to attack with. This might actually be a case
  where the payer should specify what it can leave untapped and then let the search choose what it wants to keep. I
  suppose that idea is close to the mana system branching, but this is an actual distinguished plan for the attack phase
  and hence fair game."

* USER, same day: "Yes, and the good part about leaving this to the attack phase part of the search is that frequently
  we would attack with neither Ignoble or Birds and be able to prune that heuristically. In those cases the search would
  be indifferent and the mana system can choose whichever it desires."

## The 1v1 shape (not built)

1. **The payer offers.** While paying plan X, the payer reports what it can leave untapped. This is the frontier of
   attacker sets it can keep while X still realises identically: every cast and activation of the turn, in both mains,
   where an attacker without vigilance is tapped for main 2.
2. **The attack step chooses.** The search's attack step picks among the offered sets, or takes a priority from the 1v1
   search (evasion, blockers, an attack trigger). Any branch here belongs to the attack-phase plan, not to the mana
   system.
3. **Indifference frees the payer.** When the attack step's (heuristically pruned) choice keeps none of the
   contested creatures, for example neither Ignoble Hierarch nor Birds attacks, the search is indifferent, and the
   payer pays as it likes. The offer only constrains payment when a creature the attack step wants could otherwise be
   tapped. Most turns therefore cost nothing extra.
4. **Goldfish is the degenerate case.** The engine's attack policy is the chooser, with no extra branch.

## Open: fitting it into the 1v1 design

* **Where the branch lives.** The duel work on `feature/control-mode` already searches attacks. In
  `docs/design/duel-provider.md` §B.2, "Searched attack holds (`MayDeclineAttack`)" admits decline branches, and an
  existing fan searches attacker subsets (`TurnSolver.cpp:108220-108278`, `Combat.cpp:61` on that branch), with
  identical bodies folded by identity class. That fan is where the offer would be consumed. Its candidate
  creatures would come from the payer's keepable set, instead of from whatever main 1 happened to leave untapped.
  The blocking design (`control-mode-blocking.md`) covers the defender's side.
* **Ordering of payment and attacks.** Main-1 payments are made before attacks are declared, so the plan must carry its
  intended attack set (or priority) into main 1, or main 1's payment must keep the offer open until the attack step.
  Decide this with the 1v1 design.

## Status (2026-12-26)

* **Goldfish form landed** (batch 6, `5066130b0`): the attack release (`MTG_LINE_PAYER_ATTACK`, TurnSolver.cpp "THE
  ATTACK RELEASE"). The engine's attack policy (`DeclareAttackerIndices` on the end board, payer-tapped creatures
  untapped) is the chooser; the plan is re-paid holding those attackers and kept only when the end board is identical
  but for tapped state and the opponent ends strictly lower. It stands down for human play, 1v1 rules and NC hidden
  information, so the 1v1 offer above is still owed.
* **Not in the beyond-horizon rollouts** (USER 2026-12-26: *"I think the attack fix could be skipped in the
  playouts"*): `MTG_LINE_PAYER_ATTACK_ROLLOUT` defaults OFF. Measured: play equal within noise, release CPU +4.0% vs
  +8.5% on the mana-creature decks.
