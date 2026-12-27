# Confusion: cast-order draft (2026-12-25, agent draft, USER to review)

**Status: (D) no order exists.** No provider names this deck. Card facts: `cards.json` on `wip/ctl-premerge` for Karn, the
Great Creator, Mycosynth Lattice, Utopia Sprawl, Wild Growth, Enlightened Tutor, Ranger of Eos, Cultivate, the lands,
Pithing Needle, Ratchet Bomb and Ancient Den. The research drafts `logs/control-decks/Confusion/*.json` (README-C main
deck, README-D sideboard) cover the rest.

List (60): 4 Confusion in the Ranks, 3 Glitterfang, 4 Norin the Wary, 3 Genesis Chamber, 1 Mycosynth Lattice, 4 Utopia
Sprawl, 2 Wild Growth, 4 Enlightened Tutor, 4 Fleeting Effigy, 4 Reinforced Ronin, 2 Cultivate, 1 Ranger of Eos, 2 Karn, the
Great Creator, 22 lands. Sideboard (13), all artifacts, so all of it is Karn's −2 wish pool (README-D CF-SB-1 default): 2
Mycosynth Lattice, 1 Genesis Chamber, Pithing Needle, Ratchet Bomb, The Stone Brain, Treasure Vault, Ancient Den, Great
Furnace, Relic of Progenitus, The Great Henge, Cityscape Leveler, Portal to Phyrexia.

**Mechanism proposed.** This follows the EE precedent: one (name, position) table in a new `ConfusionProvider`, behind
`MTG_CONFUSION_CAST_ORDER`, **default OFF until the USER approves**; `CastOrderTotalByName()` true; ability rows through
`CastOrderActionRank`; inherited by `ConfusionDuel : DuelBase<ConfusionProvider>`. The wishable sideboard cards get
positions too, because a Karn −2 puts them in hand. **Routing hazard:** Enlightened Tutor, Ranger of Eos (`tutor_to_hand`),
Cultivate (`land_search`) and the fetchlands are the inputs that misrouted other lists to `AntiLifegainProvider`. Batch 5 was
not in the `wip/ctl-routing` scan. Check `--cast-order-report`.

**The rule that drives the order: what enters, in which order, decides what is stolen.** Confusion in the Ranks triggers on
every artifact, creature or enchantment entering on EITHER side. The entrant's controller then must swap it for a permanent
another player controls that shares a card type (README-C §2). So within one main:
* **Genesis Chamber goes before the creatures.** Each nontoken creature then also makes a Myr, an artifact-creature
  entrant and a second swap.
* **Confusion goes before the creatures it converts into steals.**
* **The best fodder goes first**, because the first swap takes the best target:
  * Norin comes back to us at the next end step after any later cast (a second entering, so a second swap);
  * Glitterfang comes back to our hand at every end step;
  * Effigy and Ronin come back only at their controller's end step, so the opponent keeps them through its turn.

## Proposed order (own turn)

| Pos | Item | Main (goldfish / duel) | Why |
|---:|---|---|---|
| 1 | Reinforced Ronin: channel {1}{R}, discard (ability) | m1 / m1 | The deck's only own-turn draw (principle 1, "draw first"). A Forest it finds can host Sprawl, and a land can be the drop. |
| 2 | Land drop (a fetch is cracked on play; Boros Garrison returns a land; a wished Great Furnace, Ancient Den or Treasure Vault) | m1 / m1 | Before the Auras, which need a host (Utopia Sprawl: a Forest). Under Confusion + Lattice the drop is itself an artifact entrant and steals (README-C §2). At depth > 0 the drop timing is folded (`fold_land`). |
| 3 | Utopia Sprawl | m1 / m1 | Ramp first. On an untapped Forest it pays for itself from next turn. Under Confusion it is an enchantment entrant: against EE it swaps for their best enchantment (README-C F1, the deck's best free trade). |
| 4 | Wild Growth | m1 / m1 | As 3, any land host, {G} only. |
| 5 | Cultivate | m1 / m1 | Ramp with a shuffle; it goes before Enlightened Tutor (30), which puts a card on top. |
| 6 | Karn, the Great Creator | m1 / m1 | A planeswalker, so it never triggers Confusion. Its static shuts off the opponent's artifact abilities (all of their permanents, under Lattice). It goes before Chamber and Lattice so that a −2 wish of either can be cast in the same main. |
| 7 | Karn −2: wish an artifact from the sideboard or a face-up exiled artifact (ability) | m1 / m1 | Immediately after Karn (USER: abilities are rows). It finds Lattice, Chamber, an artifact land or a toolbox card. |
| 8 | Karn +1: animate a noncreature artifact (ability) | m1 / m1 | Exclusive with 7 (one loyalty ability a turn). It animates Chamber (2/2) or Lattice (6/6) to attack. Animation is not an entering, so Confusion does not trigger. |
| 9 | Pithing Needle (wished) | m1 / m1 | Cheap disruption, before our deployment. Under Confusion it is an artifact entrant (a swap for an opposing artifact, if one exists). |
| 10 | Relic of Progenitus (wished) | m1 / m1 | As 9. |
| 11 | The Stone Brain (wished) | m1 / m1 | It is cast, then activated as a sorcery (13), so the named card is gone before we commit. |
| 12 | Ratchet Bomb (wished) | m1 / m1 | It sits before the cheap permanents of ours that a detonation at 1 would also destroy. |
| 13 | The Stone Brain: {2},{T}, exile: name a card (ability) | m1 / m1 | Immediately after its source. Sorcery speed. |
| 14 | Ratchet Bomb: {T}, sacrifice: detonate (ability) | m1 / m1 | Before our own 1-drops (Glitterfang, Norin, Effigy, Ronin, Sprawl and Wild Growth are all MV 1), so that it can clear the opponent's 1s without hitting ours cast later this turn. |
| 15 | Genesis Chamber | m1 / m1 | Before every creature, so each nontoken creature makes a Myr. Before Confusion as well: cast after Confusion, Chamber would have to swap for an opposing artifact if one exists (Q2). |
| 16 | Confusion in the Ranks | m1 / m1 | The engine, before the creatures it turns into steals. On entering it must swap itself for an opposing enchantment, if one exists. That is nearly free: it works the same for either controller (README-C). |
| 17 | Mycosynth Lattice | m1 / m1 | After Confusion: as an artifact entrant under Lattice, everything shares the artifact type, so Lattice can swap for ANY permanent (Lattice is global, so who controls it barely matters). The search must price the symmetry: every land the opponent plays afterwards is an entrant that can take our Karn or Confusion. |
| 18 | Portal to Phyrexia (wished) | m1 / m1 | Its ETB edict (three creatures, the opponent's choice) goes before our creature swaps, so that a Glitterfang we hand over is not among the three. |
| 19 | Ranger of Eos | m1 / m1 | A nontoken creature, so it makes a Myr and a swap. Its ETB fetches up to two creatures of MV 1 or less, so it goes before the 1-drops it fetches. It shuffles, before the tutor-to-top. |
| 20 | The Great Henge (wished) | m1 / m1 | It costs {X} less, X = our greatest power, so it goes after the biggest creature we cast first (Ranger) and before the 1-drops. Each of those then draws a card and gets a +1/+1 counter. |
| 21 | Norin the Wary | m1 / m1 | The first 1-drop. After Norin, every later cast this turn (and our own attack) exiles it, and it returns at the next end step: a second entering, so another Myr and another swap. When Norin is swapped away, the exile brings it home to its owner (us). |
| 22 | Glitterfang | m1 / m1 | The best steal fodder. It returns to OUR hand at every end step, so each swap it makes is permanent and costs {R}. Haste; in goldfish, a 1-damage attacker. |
| 23 | Fleeting Effigy | m1 / m1 | Pressure: a hasty 2/2. As fodder it is worse than Glitterfang, since the opponent keeps it through its own turn. |
| 24 | Reinforced Ronin (cast) | m1 / m1 | As 23 (an artifact creature, so it also swaps for an artifact). |
| 25 | Cityscape Leveler (wished; cast trigger: destroy up to one nonland permanent) | m1 / m1 | The 8-drop: it destroys a permanent on cast and gives that permanent's controller a Powerstone. It is late because it costs everything. |
| 26 | Cityscape Leveler: unearth {8} (graveyard ability) | m1 / m1 | After the hand cast. |
| 27 | Treasure Vault: {X}{X},{T}, sacrifice: X Treasures (ability) | m1 / m1 | A mana sink. Each Treasure is an artifact entrant, so a Confusion swap each (README-D). It is late because it uses up spare mana. |
| 28 | Relic of Progenitus: {T}: target player exiles a card from their graveyard (ability) | m1 / m1 | Late on our own turn: it starves a graveyard (Grim Lavamancer) without spending the Relic. |
| 29 | Relic of Progenitus: {1}, exile: exile all graveyards, draw (ability) | m1 / m1 | After 28, since it uses up the Relic. It is an answer best held for the opponent's turn (README-D E7). |
| 30 | Enlightened Tutor | m1 / (EOT) | After every shuffle this turn (fetch 2, Cultivate 5, Ranger 19). It puts Confusion, Chamber or Lattice on top. Its better homes are the existing upkeep tutor window (drawn the same turn) and the opponent's end step. |
| 31 | Ratchet Bomb: {T}: charge counter (ability) | m1 / m1 | The tick is last: it only sets next turn's number. |
| 32 | Fleeting Effigy: {2}{R}: +2/+0 (ability, combat) | combat | The firebreathing mana sink, used in combat after everything else has been cast. |

## Goldfish vs duel

* **Duel is the real mode** (README-C §5). Every position above was chosen for the duel.
* **Goldfish:** README-C CF-C1 recommends **duel-only** (`decks/Confusion/Confusion.modes.json` `{"goldfish": false}`, the
  EE precedent). In goldfish the four Confusions are dead except on the Lattice and artifact-land lines, and Karn's static
  faces nothing. What remains is a hasty-recursion plus Myr shell. If the USER keeps goldfish, the same order works there:
  Chamber goes before the creatures, Norin goes first among the 1-drops (an extra Myr at the end step), and Ronin's channel
  is the one draw.

## Main 1 vs main 2

**Main 1 for everything, in both modes.**
* Glitterfang, Effigy and Ronin have haste and attack the turn they are cast.
* A swap before combat removes a blocker. The stolen creature is summoning-sick under us (CR 302.6), so it cannot attack
  this turn either way.
* Norin cast in main 1 is exiled by our own attack and comes back at the end step (another entering).
* Karn +1 animates something that can attack this turn.
* Nothing here gains from main 2. `DeckUsesSecondMain` is false for this list (X-1).

## Held up for the opponent's turn (outside this order)

Little. The deck has no counters.
* **Enlightened Tutor** at the opponent's end step.
* **Relic's exile-all** in response to a graveyard play: there is no trigger-response window (README-D E7).
* **Norin's returns.** Norin often returns on the OPPONENT's end step (any spell they cast exiles it), so the creature it
  takes attacks on our turn. That is automatic and not a held cast.

WP-C6 matters only for the tutor here. **The duel prerequisite is S3**, the duel control-change core (README-C §3). Until it
exists every exchange logs "unsupported" and Confusion does nothing in a duel, so no duel measurement of this order is
possible before S3.

## Not yet implemented (positions provisional)

Confusion in the Ranks (S1, S2, S3), Norin the Wary (S5), Genesis Chamber (S6), Glitterfang, Fleeting Effigy, Reinforced
Ronin (S4, channel), and the wishable The Stone Brain, Treasure Vault, Great Furnace, Relic, The Great Henge, Cityscape
Leveler, Portal to Phyrexia. On `wip/ctl-premerge`: Karn, Lattice, Utopia Sprawl, Pithing Needle, Ratchet Bomb. Already in
cards.json: Wild Growth, Enlightened Tutor, Ranger of Eos, Cultivate, the lands.

## Questions for the USER (each with the default this draft takes)

1. **Duel-only (README-C CF-C1)?** This decides whether the goldfish column is used at all. **Default: duel-only**, as
   README-C recommends.
2. **Genesis Chamber before Confusion** (15 before 16). Cast after Confusion, Chamber must swap for an opposing artifact if
   one exists (Merfolk's or Stompy's Aether Vial, Sol Ring). That trade is sometimes good, and the order would make it
   unreachable within one main. **Default: Chamber first.** In the duel the trade stays reachable across turns.
3. **Norin first among the 1-drops, then Glitterfang, then Effigy and Ronin** (21-24). This rests on Norin's re-entry (a
   second swap a turn) and Glitterfang's guaranteed return. **Default: as listed.**
4. **Ronin's channel ahead of the land drop** (1 before 2): draw first. The alternative is land first (the X-5 exception),
   which gains little here because the lands carry no ETB value except under Lattice. **Default: channel first.**
5. **Karn's −2 listed above +1** (7 above 8). The two are exclusive each turn, so the order only makes the list total and
   the search picks one. **Default: as listed.**
6. **Sideboard card positions** (9-14, 18, 20, 25-29, 31). They count only if the side zone is Karn's wish toolbox (README-D
   CF-SB-1, default yes). **Default: as listed, provisional until those cards exist.**
