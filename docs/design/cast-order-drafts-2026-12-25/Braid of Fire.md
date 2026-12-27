# Braid of Fire: cast-order draft (2026-12-25, agent draft, USER to review)

**Status: (D) no order exists.** No provider names this deck. This draft refines the order already proposed in
`logs/control-decks/Braid of Fire/README-A.md` (Q2). It adds the land, ability and mode rows the USER asked for
(*"We should include abilities in the list"*), and it moves Enlightened Tutor and the draws (reasons below). Card facts:
`cards.json` on `wip/ctl-premerge` for Paradox Haze, Semblance Anvil, Muddle the Mixture, Enlightened Tutor, Lightning
Bolt, Reliquary Tower and Raugrin Triome; the research drafts `logs/control-decks/Braid of Fire/*.json` for the rest.

List (60, no creatures): 4 Braid of Fire, 3 Paradox Haze, 4 Starstorm, 3 Comet Storm, 2 Expansion // Explosion, 3 Impulse,
4 Sphinx's Revelation, 1 Drown in Dreams, 2 Cyclonic Rift, 1 Muddle the Mixture, 3 Enlightened Tutor, 4 Lightning Bolt,
1 Semblance Anvil, 25 lands (8 fetchlands, 4 Raugrin Triome, Karn's Bastion, Reliquary Tower, shocks, checklands, basics).

**Mechanism proposed.** This follows the EE duel precedent (`wip/duel-castorder`):
* one table of (name, position), rank = 10 x position, in a new `BraidOfFireProvider`, behind `MTG_BRAID_CAST_ORDER`,
  **default OFF until the USER approves**;
* `CastOrderTotalByName()` true; ability and mode rows go through `CastOrderActionRank`;
* `BraidOfFireDuel : DuelBase<BraidOfFireProvider>` inherits the table.

**Routing hazard.** Enlightened Tutor (`tutor_to_top`) and the fetchlands are the inputs that sent Crucible and Reduce Cost
Sorceries to `AntiLifegainProvider` (`anti`). This list was added after the `wip/ctl-routing` static scan of the sixteen
lists, so its routing is unchecked. Check `--cast-order-report` before building.

**What this order covers, and the P21 upkeep plan.** The order ranks what the search has already chosen to cast in a
main phase. It also serves as the canonical order of README-A's P21 own-upkeep instant plan, where Braid's {R} must be
spent (CR 500.4: the pool empties before the draw step). Until P21 exists, every Braid is blank and the deck is a pile of
X spells cast off lands (README-A). The order does not decide WHEN an instant is cast: upkeep, our main phase, or the
opponent's turn.

## Proposed order (own turn, and the canonical order inside an upkeep plan)

| Pos | Item | Main (goldfish / duel) | Why |
|---:|---|---|---|
| 1 | Land drop (a fetchland is cracked on play; Karn's Bastion, Reliquary Tower and Raugrin Triome are plain drops) | m1 / m1 | The fetch's **shuffle** has to come before Enlightened Tutor's top placement (6) and before Impulse looks at the top four (9). Otherwise a later crack buries the tutored card. Triome enters tapped, so playing it later gains nothing. This departs from principle 1 ("draw first"); see Q1 and X-5. At depth > 0 the search folds the drop timing (`fold_land`), so this mostly fixes the d0 / playout order. |
| 2 | Muddle the Mixture: transmute {1}{U}{U} (ability, sorcery speed) | m1 / m1 | It finds a mana-value-2 card: Braid of Fire, Impulse or Cyclonic Rift. It goes before Braid so that a transmuted Braid can be cast in the same main. It also shuffles, so it goes before the tutor-to-top. Expansion // Explosion is MV 6 off the stack (`split_combined_mana_value`), so it is not a transmute target. |
| 3 | Braid of Fire | m1 / m1 | The engine: it gains an age counter at the start of every upkeep step from the next one on, so a Braid cast this turn matters as much as anything else cast with it. When the deck has exactly 3 mana and holds Braid and Anvil, a rank-greedy d0 playout casts the first one affordable. Braid ahead keeps the clock running. |
| 4 | Paradox Haze (on ourselves) | m1 / m1 | It doubles Braid's counters and pools (each upkeep step has its own pool: k, then k+1). Copies stack: each Haze adds its own extra step. It sits after Braid because it does nothing alone. |
| 5 | Semblance Anvil | m1 / m1 | It goes before every instant it discounts. Its imprint is a searched variant. Imprinting an instant makes every X spell {2} cheaper after X, which means X + 2. One edge case: an Anvil that imprints a spare Braid or Haze discounts enchantments instead, and Anvil ahead of 3-4 would then be cheaper. That line is rare, so it is left to the search across turns and the order keeps README-A's engine-first shape. |
| 6 | Enlightened Tutor | m1 / (EOT) | It puts Braid, Haze or Anvil on top. It goes after every shuffle this turn (1, 2) and before every draw below, so the tutored card can be drawn **this turn** by a cycle, Impulse or Revelation. Its best homes are elsewhere: the existing upkeep tutor-to-top window (it is drawn the same turn) and, in a duel, the opponent's end step. |
| 7 | Raugrin Triome: cycling {3} (ability) | m1 / m1 | A cheap fixed draw, after the tutor so that it can pick the tutored card up. In goldfish its main home is the upkeep plan, paid with Braid mana. |
| 8 | Starstorm: cycling {3} (ability) | m1 / m1 | As 7. In goldfish Starstorm is a cycler: the sweeper hits nothing (no creatures on either side). |
| 9 | Impulse | m1 / (EOT) | Looks at four and takes one. It goes after the tutor (it sees the tutored card) and before the X draws, which then spend what is left. |
| 10 | Sphinx's Revelation | m1 / (EOT) | An X draw (its life gain is inert in goldfish and live in the duel). The draws come before the burn (enabler before payoff), so the burn at 13-16 can use what they find. |
| 11 | Drown in Dreams (draw-X mode on ourselves; the mill mode on the opponent) | m1 / (EOT) | The same role as Revelation, ranked after it: for {X}{2}{U} it draws X without the life. The mill mode as a deck-out finisher is README-B Q2; its placement does not change what is searched. |
| 12 | Karn's Bastion: {4},{T}: proliferate (ability) | m1 / m1 | Adds an age counter to every Braid, which means +1 {R} in every later upkeep step (+2 a turn under Haze). It goes before the X burn so the burn takes what is left. In the upkeep plan it belongs in the FIRST step of a Haze turn, where the counter also feeds step 2 (see "Upkeep playout order" below). |
| 13 | Explosion (Expansion // Explosion, X face) | m1 / m1 | X to any target, and target player draws X. Its draw makes it the first of the X sinks: a Bolt it draws can still be cast if X leaves {R}. |
| 14 | Lightning Bolt | m1 / m1 | Fixed cost, 3 damage. It sits before Comet Storm so that Comet's X takes the rest. It is after Explosion so that a Bolt Explosion draws is castable. |
| 15 | Comet Storm | m1 / m1 | The pure X sink: X damage to any target, and to one more target per kick. It never kicks in one-head goldfish (a sound fold). In 2HG, K = 1 hits the second head. |
| 16 | Cyclonic Rift (overloaded, {6}{U}) | (dead) / m1 | Goldfish: dead (the passive opponent has no nonland permanents). Duel: removal comes after the burn because the deck has no attackers to clear for. The overload is a mode row of its own. Its classic home is the opponent's end step. |
| 17 | Cyclonic Rift (single target, {1}{U}) | (dead) / m1 | As 16. |
| 18 | Starstorm (cast, X) | (dead) / m1 | Duel: a one-sided instant sweeper (we have no creatures, except under an opposing Opalescence). It is last on our own turn because its value is on the opponent's turn, after attackers. |
| 19 | Expansion (copy face, rider) | (rider) | It copies an instant or sorcery of mana value 4 or less on the stack (Lightning Bolt, Impulse, Rift; Comet Storm or Revelation only at X <= 2 or X <= 1). It rides its host spell, so its position only makes the list total. In a duel it also copies the opponent's burn or counterspell (a response). |
| 20 | Muddle the Mixture (counter, rider) | (rider) | A hard counter for instants and sorceries. It is never an own-turn cast: in goldfish it has no target, and in a duel it is a response. Its position only makes the list total. |

### Upkeep playout order (beyond the horizon only; the permitted greedy)

README-A proposed: Explosion at the face, then Comet Storm at the face, then Revelation, Impulse, Starstorm cycling and
Karn's Bastion; otherwise hold. The draft below changes two things. Bastion goes first in a non-final step, because its
counter pays again in every later step. Unspent {R} is lost at the end of the step, so it is never held. One item per
position:
1. Lethal burn: Explosion, Comet Storm or Lightning Bolt, when this step's pool plus the untapped lands kill.
2. Karn's Bastion, when the pool plus lands pay {4} and Braid stays on the battlefield.
3. Impulse.
4. Sphinx's Revelation.
5. Raugrin Triome cycling.
6. Starstorm cycling.
7. Explosion at the face.
8. Comet Storm at the face.
9. Lightning Bolt at the face.
(Q3.)

## Goldfish vs duel

* **Goldfish: the order above applies as written.** The deck has a goldfish kill, X burn out of the upkeep pools plus the
  lands. README-A estimates it at around T5-T6 with Haze and T6-T7 without, unmeasured. So it stays goldfish-enabled.
  Rift, Starstorm's cast and Muddle's counter are dead (faithfully).
* **Duel:** the same table. Removal (Bolt, Comet's extra targets, Starstorm, Rift) is live. Revelation's life matters
  against Burn.

## Main 1 vs main 2

The deck has no creatures and nothing combat-dependent. **Every own-turn cast is main 1 in both modes** (README-A Q3, a
deck-level fold). Main 2 would only keep mana open through our own combat step, and we have no combat. `DeckUsesSecondMain`
is false for this list (X-1), so main 2 is not even searched.

## Held up for the opponent's turn (outside this order)

A cast order cannot hold mana. In a duel, almost every instant here belongs off our main phase:
* **The opponent's turn:** Muddle (counter), Expansion (copy or counter), Bolt and Comet Storm (removal or face),
  Starstorm (after attackers), Rift overload (end step), Impulse, Revelation and Drown (end step).
* **Our own upkeep (P21):** everything Braid's {R} pays for.

Holding versus deploying is WP-C6 (`docs/design/duel-hold-vs-deploy.md`, H0-H6) plus the end-step own-instant window. Two
prerequisites are specific to this deck:
* **SC1 extended** (README-A shared core 2): `IsInstantBurn` and `IsInstantDraw` reject every `has_x` card. Until that is
  fixed, Comet Storm, Explosion, Starstorm, Revelation and Drown are never cast off-turn, whatever WP-C6 decides.
* **P21** (the own-upkeep plan).

## Not yet implemented (positions provisional)

Braid of Fire (P21, E-BR1), Starstorm, Comet Storm, Expansion // Explosion (split faces, P12 copy producer), Impulse,
Sphinx's Revelation, Drown in Dreams, Cyclonic Rift (overload face), Karn's Bastion, and the lands Glacial Fortress and
Raugrin Triome (data). Implemented on `wip/ctl-premerge`: Paradox Haze, Semblance Anvil, Muddle the Mixture, Enlightened
Tutor, Lightning Bolt, Reliquary Tower.

## Questions for the USER (each with the default this draft takes)

1. **Land drop first** (position 1), a departure from principle 1 ("draw first"). The reason: a fetch crack after
   Enlightened Tutor or Impulse would shuffle away what they set up, and every own-turn draw here is an instant whose
   better home is the upkeep or the opponent's turn. This is the X-5 exception (lands with an ETB or shuffle effect).
   **Default: land first.**
2. **Enlightened Tutor before the draws** (6), so that a tutored Haze or Anvil can be drawn this turn by a cycle, Impulse or
   Revelation. README-A had Tutor ahead of Impulse but behind the engine; this keeps that and adds the two cycling rows
   after it. The alternative is draws first and the tutor last, which buys nothing in this deck: there is no other
   top-of-library effect to protect. **Default: tutor before the draws.**
3. **Upkeep playout order** (beyond the horizon only): Bastion before any non-lethal burn, and never hold floating {R}.
   README-A's version put Bastion last. **Default: the revised order above.**
4. **Main 1 for everything, both modes** (README-A Q3). **Default: yes.**
5. **Cyclonic Rift: overloaded ranked above single target** (16 above 17). They are rarely both affordable. When they are,
   the overload is the stronger play. **Default: overload first.**
