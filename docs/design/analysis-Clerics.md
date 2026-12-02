# Analysis ledger — Clerics

Deck: `decks/Clerics/Clerics.cod` (60, mono-white Cleric lifegain; no sideboard).
Started 2026-12-01 on branch `phase-1-2-deck-analyzer` (base d4045acb1). Box: 12-thread / ~10 GB
(the slow box: one heavy build/batch at a time under `flock build/.heavy.lock`).

Status: **Stage 2 (implementation) in progress.**

## Stage 1 — coverage (2026-12-01)

Already implemented (shared with CritterLifegain / Lifegain decks): Mother of Runes, Soul Warden,
Plains, Orzhov Basilica, Soul's Attendant, Voice of the Blessed, Speaker of the Heavens, Auriok
Champion, Heliod Sun-Crowned, Cavern of Souls.

Missing (9): Fiend Hunter, Master Apothecary, Battletide Alchemist, Leonin Relic-Warder, Soltari
Visionary, Glowrider, Well of Lost Dreams, Ancestor's Prophet, Westvale Abbey (// Ormendahl, Profane
Prince).

Deck-specific gaps in ALREADY-implemented cards (their notes were written for other lists):
- **Cavern of Souls** — modelled as "any creature" for its type choice ("exact for a tribal list whose
  creatures share the named type"). NOT exact here: Heliod, Sun-Crowned is a God (not a Cleric), so
  Cavern-named-Cleric coloured mana cannot pay Heliod's {W}. Every other creature in the list (and
  Westvale's token) is a Cleric. Gap: model the chosen creature type.
- **Speaker of the Heavens** — the `tap_token_min_life_above_start` gate "is read on the state the plan
  starts from ... inert here: the list has no main-phase lifegain". Clerics HAS main-phase lifegain:
  Ancestor's Prophet's activation (+10), Soul Warden/Attendant/Champion triggers on every creature
  cast, Westvale's token. Gap: Speaker must be able to activate after a same-main lifegain.
- Speaker's restricted post-combat main is opened by `ColossusHammerProvider`; Clerics needs its own
  provider that carries it (Stage 4a).

## Mechanism groups (research fan-out)

| group | cards | notes |
|---|---|---|
| A | Master Apothecary, Battletide Alchemist, Soltari Visionary, Glowrider | prevention (inert?), shadow + damage trigger, Thalia-style tax (hits our own Well) |
| B | Fiend Hunter, Leonin Relic-Warder | ETB "may exile target" until LTB (Brutal Cathar precedent) |
| C | Ancestor's Prophet + Speaker same-main gate | tap-five-untapped-<type> cost (Captivating Vampire precedent) |
| D | Well of Lost Dreams | whenever you gain life, may pay X <= gained, draw X |
| E | Westvale Abbey // Ormendahl | token land ability + sac-five transform, untap |
| F | Cavern of Souls | chosen creature type |

## Cards done + tier

Integrator #1 (2026-12-02):

| card / gap | tier | what the engine does now |
|---|---|---|
| Master Apothecary | 1 (+ deferral) | 2/2 Human Cleric body. Activated prevention not modelled (PROVISIONAL, below). |
| Battletide Alchemist | 1 (+ deferral) | 3/4 Kithkin Cleric body. Prevention replacement not modelled (PROVISIONAL, below). |
| Soltari Visionary | 2 (+ deferral) | 2/2 Soltari Cleric; `Keyword::Shadow` added as an INERT evasion tag (nothing blocks). Enchantment-destroy damage trigger not modelled (PROVISIONAL, below). |
| Glowrider | 1 | `noncreature_spell_tax 1` (Thalia's symmetric tax): Well of Lost Dreams costs {5} per Glowrider. NOTE for Stage 4a: this param alone routes a deck to the `soldiers` provider flag -- the Clerics provider must route above it. |
| Cavern of Souls (gap) | 2 | `colored_creature_chosen_type`: the type is chosen at every entry route (provider pick; generic = dominant subtype = **Cleric**), stored on the permanent unless every creature card carries it (identity fold -> mono-tribal decks unchanged). Coloured mana then pays only creature spells of that type in every payer (greedy, backtracker, flow oracle, payment oracle, exact order walk, mana cache key); the batch prepay declines a batch holding an off-type creature. **Heliod can no longer be paid with Cavern colour.** Human play: `creature_type` menu when the choice is live; old references replay with `--legacy-cavern-type`. |
| Fiend Hunter | 2/3 | O-Ring linked-exile machinery + `etb_exile_until_leaves_types ["Creature"]` + `etb_exile_until_leaves_optional`. Search: base = decline, one pinned variant per identity class of legal target (both sides), per matching hand card, per devotion-gated God not yet a creature. Human: dig "(may exile until leaves)". |
| Leonin Relic-Warder | 2/3 | Same, filter Artifact/Enchantment (legal here: Well, Heliod). No target pruned; exiling the Well is weakly dominated in Clerics -- a candidate Clerics-provider restriction (USER-owned prune), not taken. |

Engine fixes riding Group B (correctness, all decks): an opponent spawn exiled by the O-Ring resolver is a TOKEN and
ceases to exist (it used to be parked and returned); the resolver now runs the leave refreshes (devotion, type statics,
reconfigure, orphaned Auras, Athreos, permanent-left flag).

## Provisional deferrals (awaiting USER sign-off)

- **Master Apothecary** -- "Tap an untapped Cleric you control: prevent the next 2 damage ..." not modelled: the only
  damage in this engine is OUR combat damage to the passive opponent; preventing it is never better, and the tap cost
  only removes an attacker / a tap-cost Cleric. "Never activate" loses nothing.
- **Battletide Alchemist** -- "you may prevent X of that damage" not modelled: the only damage to a player is ours to
  the opponent; declining is exact play.
- **Soltari Visionary** -- "Whenever this deals damage to a player, destroy target enchantment that player controls"
  not modelled: the opponent never controls an enchantment here, so the trigger never has a target (CR 603.3d).
- **Fiend Hunter / Leonin Relic-Warder (PARTIAL)** -- the ETB/LTB stack race (the source leaving before its ETB
  resolves makes the exile permanent) is not modelled; Relic-Warder never targets itself (not an artifact/enchantment).

## Approved deferrals

(none yet)
