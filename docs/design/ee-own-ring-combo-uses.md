# Enchanted Evening: using our own Oblivion Ring / Parallax Wave under the combo (deferred)

Status: DEFERRED (recorded 2026-12-18). Not built. Self-contained.

## The USER ruling (2026-12-18, verbatim)

Asked whether EE could ever want to destroy its own Oblivion Ring or Parallax Wave in a duel (raised by the Force of
Vigor own-target fix):

> We never want to permanent destroy these cards. However, I could see a rare case where the opponent creature has an
> ETB effect that is detrimental and we want to keep having it leave and enter under the combo or, as an example,
> remove the Oblivion Ring and bring it back so it can target something more important or even protect a more
> important enchantment from a sweeper by exiling our own card. Generally you wouldn't want to do the last at sorcery
> speed, but it makes sense to do with the combo in response to a sweeper.

## What it settles

* **Permanent destruction of our own Oblivion Ring / Parallax Wave is never wanted.** The Force of Vigor own-target
  prune (`EnchantedEveningProvider::DestroyUpToArtEnchTargetOptions`, applied in the after-cast duel menu
  `ForceMenuOptions`, landed `68e259575` on `feature/control-mode`) is confirmed as-is. Human play keeps every set.

## The wanted uses (all are LEAVE-AND-RETURN under the Parallax Wave + Opalescence combo, never a destroy)

1. **Recurring an opponent creature's ETB.** An opposing creature whose ETB is detrimental to its controller (our
   opponent) is made to leave and re-enter repeatedly under the combo. Reading CONFIRMED by the USER 2026-12-19
   (verbatim): *"Yes, this is something that hurts the owner who is our opponent, so we can take advantage of recurring
   the drawback, especially in a "lose life" case like the one you mentioned. That is perfect becase we can end the
   game just using our combo."* So a lose-life drawback ETB makes the combo a win condition on its own.
2. **Re-targeting Oblivion Ring.** Blink our own Oblivion Ring (a creature under Opalescence, so the Wave can exile it):
   its exiled card returns, and the Ring re-enters and exiles something more important.
3. **Protecting a more important enchantment from a sweeper** by having our Oblivion Ring exile our OWN card (it returns
   when the Ring leaves, e.g. when the sweeper takes the Ring). At sorcery speed this is generally wrong; with the combo,
   in response to a sweeper, it makes sense.

## What exists today (code read 2026-12-18; verify before building)

* The duel after-cast window already lets a Parallax Wave exile our threatened permanents in response to a sweeper
  (`src/ai/duel/EnchantedEveningDuel.cpp` header, option (3); USER 2026-12-12 "Parallax Wave can guard other
  enchantments"). That covers protection by the WAVE itself.
* Oblivion Ring's ETB target is a SEARCHED axis when it is CAST (TurnSolver's Oblivion Ring post-pass;
  `DecisionProvider::EtbExileNonlandTargets`, base = every legal target, EE does not override it), so a sorcery-speed
  Ring on our own card is already findable.
* **Likely gap:** when the Ring RE-ENTERS from a Wave blink inside a duel response window, its new target is probably
  the unpinned `EtbExileNonlandTargetPick` ladder (opponent permanent first), i.e. not searched. If so, uses 2 and 3
  are unfindable in the response window, and use 1 depends on whether the window offers blinking the opposing creature
  repeatedly. Confirm by reading the blink/re-entry path in `EnchantedEveningDuel.cpp` and `DuelRunner.cpp` before
  designing anything.

## If built

* Make the re-entered Ring's target a searched choice in the response window (restrict/order only; pass stays; the
  NO-GREEDY and DO-NOTHING-MORE rules apply).
* These are rare lines: validate as a play change (units, the 23-game identity, the paired K8 EE A/B with a trace scan
  showing the new options actually chosen), not by a default-off lever.

**USER 2026-12-20:** *"I don't think we even need to consider Oblivion Ring on our own permanents except in response to a
sweeper using the combo as discussed before."* So the only own-permanent Ring target worth offering is the
sweeper-response exile; the other parked uses are not to be built.
