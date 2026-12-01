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

(pending)

## Provisional deferrals (awaiting USER sign-off)

(pending)

## Approved deferrals

(none yet)
