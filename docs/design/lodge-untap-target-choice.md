# Wirewood Lodge: which Elf the untap targets (deferred, 2026-12-06)

Wirewood Lodge: `{G}, {T}: Untap target Elf.` The engine models it two ways (see
`enumerated-but-unplayable-activations.md` §1):

1. **The mana burst inside a payment** (`MTG_UNTAP_BURST`): untap a scaled mana dork (Priest of
   Titania, Elvish Archdruid) that has already tapped, so it taps again for its full count.
2. **The trailing main-phase action** (`Action::Kind::UntapCreature`, applied after the plan's casts).
   It has ONE target, chosen automatically: the tapped Elf with the highest mana yield. There are no
   target variants.

So the target choice is fixed, not searched. What that costs, by case:

| Case | Matters in | Status |
|---|---|---|
| Untap a scaled dork so it taps for mana again | goldfish and 1v1 | covered (the burst, plus the trailing untap's highest-yield target) |
| Untap a creature so it can **attack** | goldfish and 1v1 | USER 2026-12-06: the mana engine should make sure the untapped creature can either attack or tap for mana again. A cast-order agent (wip/elves-castorder) is checking whether it already does; the result goes here. |
| Untap Imperious Perfect for a second Elf token in one turn | goldfish | **to be SUPPORTED** (USER 2026-12-06: *"That's a good point on the Perfect with Wirewood lodge. That is likely a case we should actually support."*); branch `wip/wwelves-perfectlodge`. Perfect's mana yield is 0, so the auto-target never picks it today. |
| Untap **Wellwisher** for a second life tap | **1v1 only** | deferred until 1v1 play. USER 2026-12-06, verbatim: *"I guess for things like Wellwisher Elves we might want to have the option to untap Wellwisher, but we wouldn't need this until 1v1 play."* In a goldfish game life scores nothing (the Wellwisher life-tap fold drops the activation from autonomous search), so the option would be pure branching. |

## When picked up

- Search the untap target among the tapped Elves, instead of auto-targeting the highest yield.
  Collapse targets with identical outcomes, e.g. two tapped Llanowar Elves with the same state.
- In goldfish play, the Wellwisher target stays folded away with the life tap itself. Enable it under
  1v1 / control-mode scoring, where life is part of the evaluation.
- Pin each case with a fixture: an attack-only untap, a Perfect second token, and a Wellwisher second
  life tap (1v1).
