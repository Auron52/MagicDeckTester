# Phyrexian Obliterator: damage-dealt trigger (deferred)

**Status:** deferred, approved by the USER 2026-12-04: *"Obliterator is less of an issue to skip the
trigger for now, though we will want it in other modes."*

## The card

Phyrexian Obliterator {B}{B}{B}{B}, 5/5 Trample. "Whenever a source deals damage to this creature,
that source's controller sacrifices that many permanents of their choice."

## What is modelled today

- The 5/5 body, its four {B} pips (devotion to black), and attacking.
- Trample is parsed but inert: `Combat.cpp` has no blocker path, so no engine site reads
  `Keyword::Trample`.
- The damage-dealt trigger is NOT modelled. Its cards.json bracket note says so.

## Why it is inert in goldfish

The trigger fires only when a source deals damage to Obliterator. In goldfish play nothing does
this:
- The passive opponent never blocks, attacks or casts, and its spawned creatures never act.
- No card in the only deck that holds Obliterator (Black Drain) damages a creature:
  - Massacre Wurm, Liliana of the Dark Realms' -X/-X and Toxic Deluge are toughness changes, not
    damage.
  - The deck's removal destroys rather than damages.

## When it is needed ("other modes")

- **An interactive opponent (Phase 2).** A blocker, a burn spell, or a fight aimed at Obliterator.
  This is the main case: the opponent sacrifices permanents to the damage it deals.
- **A deck that pairs Obliterator with its own damage source.** For example Blasphemous Act, Pyroclasm
  or a fight spell. Our own sweeper would make US sacrifice permanents, which the search must see.

## How to build it

Add a new `reflect_dealt_damage` kind ("source controller sacrifices N permanents") on
`core/DamageReflection.h`. That is the shared site where damage dealt to a creature is reflected.

The sacrifice is a choice for the sacrificing player:
- For our own sacrifices, the search must branch over which permanents go, and the viewer must
  surface it as a `sacrifice` decision.
- For an opponent's sacrifices, the choice belongs to the opponent model.

Wire both the executor and the rollout through the same site. Add unit tests for:
- a damage sweeper hitting our own Obliterator;
- 2HG, where "that source's controller" is one player.
