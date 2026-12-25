# Esper Curse Control: cast-order draft (2026-12-25, agent draft, USER to review)

**Status: (D) no order exists.** No provider names this deck. Card facts: `cards.json` on `wip/ctl-premerge` for Curse of
Misfortunes, Overwhelming Splendor, Porphyry Nodes, Thoughtseize, Inquisition of Kozilek, Ponder, Brainstorm, Swords to
Plowshares, Memory Lapse and Reflecting Pool. The research drafts `logs/control-decks/Esper Curse Control/*.json` (README-E)
cover Supreme Verdict and the five new curses. Glacial Fortress is in `logs/control-decks/Braid of Fire/`.

List (60, no creatures): 4 Inquisition of Kozilek, 4 Thoughtseize, 3 Supreme Verdict, 2 Porphyry Nodes, 4 Curse of
Misfortunes, 3 Ponder, 4 Brainstorm, 1 Cruel Reality, 1 Curse of Fool's Wisdom, 1 Overwhelming Splendor, 3 Swords to
Plowshares, 4 Memory Lapse, 1 Curse of Unbinding, 1 Curse of Surveillance, 1 Curse of Thirst, 23 lands (12 fetchlands, 3
shocks, Glacial Fortress, Reflecting Pool, basics).

**Mechanism proposed.** This follows the EE precedent: one (name, position) table in a new `EsperCurseProvider`, behind
`MTG_ECC_CAST_ORDER`, **default OFF until the USER approves**; `CastOrderTotalByName()` true; ability, mode and graveyard /
madness rows through `CastOrderActionRank`; inherited by `EsperCurseDuel : DuelBase<EsperCurseProvider>`. **Routing hazard:**
twelve fetchlands, the input that misrouted Crucible and Boros Control to `AntiLifegainProvider` (`anti`). This list was not
in the `wip/ctl-routing` scan. Check `--cast-order-report`.

**Two orders, kept apart.** This file is the CAST order. The order in which Curse of Misfortunes PUTS curses at our upkeep
is a separate provider front, proposed in README-E Q3 (Cruel Reality, Thirst, Unbinding, Fool's Wisdom, Splendor,
Surveillance). That put is a searched choice whose order the USER reviews there. The hard-cast positions below follow the
same ranking, so the two agree.

## Proposed order (own turn)

| Pos | Item | Main (goldfish / duel) | Why |
|---:|---|---|---|
| 1 | Ponder | m1 / m1 | Draw first (principle 1). It looks at three, keeps them in order or shuffles, then draws one. Before Brainstorm, so Brainstorm draws the two cards Ponder left on top. |
| 2 | Brainstorm | m1 / (EOT) | Draw three, put back two. Before the fetch crack (4), so the two cards put back get shuffled away (the Brainstorm + fetch line). In a duel its home is the opponent's end step. |
| 3 | Land drop | m1 / m1 | After the draws (principle 1), so a drawn land can be the drop. WHICH land is the search's choice (Glacial Fortress enters untapped only with a Plains or an Island already in play); the order only places the drop. At depth > 0 the drop timing is folded (`fold_land`). |
| 4 | Fetchland: crack (ability) | m1 / m1 | After Brainstorm, so the shuffle removes the two put-back cards. A crack after Ponder's keep would also shuffle away a top Ponder chose to keep, which is why it is not first. |
| 5 | Inquisition of Kozilek | m1 / m1 | Information before commitments. The restricted pick (mana value 3 or less) goes first, so Thoughtseize keeps the unrestricted pick for what is left. The Crucible precedent. Goldfish: it hits the passive opponent's dealt hand (integration Q6). |
| 6 | Thoughtseize | m1 / m1 | As 5; 2 life. Its self-target line (README-E Q2) discards our own Curse of Fool's Wisdom so that the madness cast at 7 pays {3}{B} instead of {4}{B}{B}. |
| 7 | Curse of Fool's Wisdom (madness cast, {3}{B}) | m1 / m1 | Immediately after the discard that triggers it (the self-Thoughtseize, or a cleanup discard). It is a row of its own, because madness is a cast from exile at a different price. |
| 8 | Supreme Verdict | m1 / m2 if we control a creature that can attack, else m1 | Uncounterable reset, before the spot removal: Swords afterwards answers only an indestructible survivor. Duel: our only creatures are Curse of Unbinding's steals, so with one able to attack, Verdict waits until after combat (Q3). Goldfish: dead unless the opponent has bodies. |
| 9 | Swords to Plowshares | m1 / (combat, EOT) | Spot removal after the sweeper. Its home in a duel is the opponent's turn (an attacker) or our combat (a blocker). |
| 10 | Porphyry Nodes | m1 / m1 | It destroys the least-power creature at our upkeep, and is sacrificed once no creature is on the battlefield. After Verdict and Swords: cast after a sweeper it would just be sacrificed, so the search never pairs them. The order only makes the list total. |
| 11 | Curse of Misfortunes | m1 / m1 | The engine: every one of our upkeeps puts a Curse whose name is not yet on the opponent. It goes ahead of the hard-cast curses: the earlier it lands, the more puts it makes. |
| 12 | Cruel Reality | m1 / m1 | The biggest clock: at the enchanted player's upkeep, an edict, or 5 life if they cannot sacrifice. README-E Q3 puts it first. |
| 13 | Curse of Thirst | m1 / m1 | Damage equal to the Curses attached, so it grows with every later curse. |
| 14 | Curse of Unbinding | m1 / m1 | It steals a creature off their library each turn. Those creatures are our only attackers. |
| 15 | Curse of Fool's Wisdom (hand cast, {4}{B}{B}) | m1 / m1 | Drains 2 per draw the opponent makes (one a turn in goldfish, given a dealt library). |
| 16 | Overwhelming Splendor | m1 / m1 | Duel: their creatures become 1/1 with no abilities, and they lose non-mana activated abilities. In main 1, so that our stolen creatures attack past the shrunken blockers. Goldfish: a 1/1 lock on nothing. |
| 17 | Curse of Surveillance | m1 / m1 | Card draw for us at the opponent's upkeep, equal to the Curses on them. It is last: it adds no clock. |
| 18 | Memory Lapse (rider) | (rider) | `goldfish_inert`, and in a duel a response. Never an own-turn cast. Its position only makes the list total. |

## Goldfish vs duel

* **Goldfish: the order above applies as written.** The deck has a goldfish clock: four Misfortunes put the curses for free
  (README-E "How the deck wins"). A typical shape is Misfortunes on turn 5, then a put every upkeep. It stays
  goldfish-enabled. Dead or near-dead in goldfish: Memory Lapse (`goldfish_inert`), Swords, Verdict and Nodes (no bodies to
  hit), Splendor's creature clause. The discard spells hit the dealt hand.
* **Duel:** classic Esper control. The same table; the discard, removal and counters are live.

## Main 1 vs main 2

* **Goldfish:** main 1 throughout.
* **Duel:** main 1, with one exception: **Supreme Verdict waits for main 2 when we control a creature that can attack** (an
  Unbinding steal). Verdict in main 1 would kill our own attacker before combat. This needs a conditional
  `MainPhaseOverride` (the Atemsis ATM-3 shape) and a searched main 2 (X-1). `DeckUsesSecondMain` is almost certainly false
  for this list, which would make the rule inert today.

## Held up for the opponent's turn (outside this order)

Memory Lapse (always), Swords (their attacker), Brainstorm (end step). This is WP-C6 (`duel-hold-vs-deploy.md`) plus the
end-step own-instant window. Our 5-8 mana curses are the opponent's counter targets, and a Misfortunes PUT is not a cast
(so it cannot be countered). The order cannot express "cast a curse only with Memory Lapse backup". That is a hold
decision.

## Not yet implemented (positions provisional)

Supreme Verdict (data), Cruel Reality, Curse of Thirst, Curse of Surveillance, Curse of Unbinding (the EPU core; Unbinding's
duel half needs WP-C8), Curse of Fool's Wisdom (draw-drain hook, madness player target), Glacial Fortress (data). On
`wip/ctl-premerge`: Misfortunes, Splendor, Nodes, Thoughtseize, Inquisition, Ponder, Brainstorm, Swords, Memory Lapse.

## Questions for the USER (each with the default this draft takes)

1. **Ponder, Brainstorm, land, then the fetch crack** (1-4). This keeps principle 1 ("draw first") and adds the
   Brainstorm-then-shuffle line. The alternative is land first (the X-5 exception), which would put the crack before
   Brainstorm and lose that line. **Default: as listed.**
2. **Inquisition before Thoughtseize** (5, 6). The two picks reach the same pair either way, since the picks are searched.
   This matches the Crucible draft and the X-4 discussion (which concerns random discard; neither card here is random).
   **Default: Inquisition first.**
3. **Supreme Verdict in main 2 while we control an attacker** (8). **Default: yes, conditional on X-1.** Without a searched
   main 2 it is inert.
4. **Hard-cast curse order = README-E Q3's put order** (12-17), with Misfortunes ahead of all of them. **Default: as
   listed; follows your answer to README-E Q3.**
5. **The madness row of Fool's Wisdom right after Thoughtseize** (7), separate from its hand cast (15). **Default: yes.**
