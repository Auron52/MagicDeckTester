# Boros Control: cast-order draft (2026-12-24, agent draft, USER to review)

**Status: (D) no order exists.**

**Routing risk (code read, not run).** Arid Mesa's `fetch_land_types` sets the `anti` signature
(`DecisionProviders.cpp` ~31869). Boros Charm alone sets `modern_rw_burn`, which needs Searing Blaze's Burn marker
alongside it and does not have one here. So the deck may route to **AntiLifegainProvider** (the misroute class).
Verify with `--cast-order-report`.

**Mechanism:** an own `BorosControlProvider`, plus `BorosControlDuel`, with the EE full-table shape:
* rank = 10 x position;
* `CastOrderTotalByName`;
* ability rows and per-MODE rows through `CastOrderActionRank` (the Dragonstorm precedent: one card, different cast
  parameters, different rank);
* `FixesTrickBeforeSweeperOrder` for the indestructible-before-sweeper edge (the Loran's Escape precedent).

**Spine of the order:**
1. lock / indestructible effects;
2. sweepers;
3. our own permanents and token makers;
4. instants last.

Instants are this deck's held cards in a duel, so on our own turn they only spend what is left.

## Proposed order (own turn)

| Pos | Item | Main (gf / duel) | Why |
|---:|---|---|---|
| 1 | Orim's Chant (unkicked, targeting the opponent) | never / m1 | **Duel:** the opponent cannot cast spells for the rest of our turn, so no counter (Merfolk), Remand (Cyclone) or instant burn answers anything after it. It goes first. Kicked on our own turn it would stop our own attacks too. In goldfish it does nothing (the opponent casts nothing). |
| 2 | Sol Ring | m1 / m1 | The rock comes early so its mana is available. Before Jokulhaups only if its mana is spent first (Jokulhaups float all-or-none is a settled fold). |
| 3 | Isochron Scepter: activation, Scepter ALREADY on the battlefield (ability) | m1 / m1 | Use it before a sweeper that kills it (Jokulhaups; Farewell's artifact mode). An imprinted Boros Charm can supply position 4. |
| 4 | Boros Charm (indestructible mode) | - / m1 | Before the sweepers, which makes Jokulhaups or Wrath one-sided for our lands, Scepter and tokens. In goldfish it is never needed. |
| 5 | Pyroclasm | never / m1 | Sweepers go before our own creatures and tokens. The cheapest first: 2 damage clears the elves, Merfolk without lords and Swiftspear, and may make Wrath unnecessary. |
| 6 | Wrath of God | never / m1 | Sweeper. Main 1 so that our surviving or new permanents act after it. |
| 7 | Day of Judgment | never / m1 | as 6 (the same card without "can't be regenerated") |
| 8 | Farewell | never / m1 | Mode mask searched. Before we cast Assemble or Scepter this turn, which its enchantment and artifact modes would exile. |
| 9 | Jokulhaups | never / m1 | The last sweeper: after it our lands are gone, so later casts use floated mana. Planeswalkers and enchantments survive it, so they are cast after it from the float. |
| 10 | Isochron Scepter (cast + searched imprint) | m1 / m2 | After the sweepers that kill artifacts. Before the instants, which must still be in hand to imprint. |
| 11 | Isochron Scepter: activation, Scepter cast THIS turn (ability) | m1 / m2 | Right after the cast: artifacts have no summoning sickness. |
| 12 | Ajani Vengeant | m1 / m2 | A planeswalker goes after the sweepers. |
| 13 | Ajani Vengeant: loyalty ability (ability) | m1 / m2 | Immediately after the cast. -2 (3 to any target, gain 3) is the goldfish clock. +1 freezes a tapped land or creature in a duel. |
| 14 | Elspeth, Sun's Champion | m1 / m2 | After the sweepers (her +1 tokens would die to them). |
| 15 | Elspeth: loyalty ability (ability) | m1 / m2 | Immediately after the cast. -3 is itself a sweeper of power-4+ creatures (Stompy's fatties). |
| 16 | Assemble the Legion | m1 / m2 | It triggers at our upkeep, so the cast turn's phase does not matter. It goes after Farewell. |
| 17 | Magma Jet | m1 / held | Instants are last: in a duel they are held for the opponent's turn (USER removal timing: *"as late as possible, but before the target does something negative to us"*). In goldfish they are the burn to the face. Jet goes first among them for the scry. |
| 18 | Lightning Bolt | m1 / held | as 17 |
| 19 | Lightning Helix | m1 / held | as 17 |
| 20 | Boros Charm (4 damage to the player or a planeswalker) | m1 / held | as 17. Its double-strike mode on a token is a main-1 pre-combat cast at the same position. |
| 21 | Unexpectedly Absent | - / held | Instant removal. Response-first in a duel. |
| 22 | Everybody Lives! | never / resp. | A response card (it counters lethal burn and fizzles targeted removal). It gives every creature indestructible, so it is NOT a one-sided-sweeper enabler. Listed so the list is total. |

## Goldfish vs duel

* **Goldfish:** only the following ever cast: Sol Ring, Scepter (imprint Bolt, Helix or Boros Charm) and its
  activation, Ajani (-2), Elspeth (+1), Assemble, and the burn to the face. The sweepers, Chant and Everybody Lives!
  never productively cast. The plan's "goldfish NeverCast for sweepers" prune is listed as needing data first.
* **Duel:** positions 1-9 activate. Sorcery-speed permanents move to **main 2**, keeping instant mana up through our
  own combat. Burn is held for the opponent's turn (Stompy's dorks at the draw step, Merfolk's lords, Swiftspear). The
  Scepter-Chant lock is an opponent-turn activation (DrawStep), outside this order.

## Not yet implemented (positions provisional)

* **W0a:** Rugged Prairie.
* **W1:** Ajani Vengeant (W1-2), Assemble the Legion (W1-4).
* **P2:** Wrath of God, Day of Judgment, Jokulhaups, Elspeth (-3). Farewell (P2 + P4).
* **P3:** Everybody Lives!
* **P11:** Orim's Chant.
* **P12 / P13:** Isochron Scepter.
* **Implemented:** Sol Ring, Pyroclasm, Lightning Bolt, Lightning Helix, Magma Jet, Unexpectedly Absent, Boros Charm,
  lands.

## Questions for the USER

1. **Duel: Orim's Chant first on our own turn**, against decks with instant-speed answers. **Default: yes.** The
   search still decides whether to cast it.
2. **Jokulhaups before the planeswalkers and Assemble**, paying for them with floated mana. The alternative is to cast
   them first, since they survive either way; casting them after keeps Elspeth's +1 tokens alive. **Default:
   Jokulhaups first.**
3. **Instants after every sorcery-speed cast on our own turn** (burn is the leftover-mana sink and is otherwise held).
   **Default: yes.**
4. **Split Scepter's activation** into two rows: an already-out Scepter activates before the sweepers, and one cast
   this turn activates right after its cast. **Default: yes** (the EE Grove lead / cast-this-turn precedent).
