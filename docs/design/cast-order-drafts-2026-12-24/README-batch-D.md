# Cast-order drafts, batch D (2026-12-24): Wizards, Pinger, Humility, Reduce Cost Sorceries

These are agent drafts for USER review. Cast order is USER-owned, so nothing here is adopted. Each file gives a full
one-card-per-position list, the reason for each slot, the provisional (unimplemented) cards, and the open questions with
defaults.

* **[Wizards](Wizards.md):** the enablers go first. Archmage of Echoes comes before Stonybrook Banneret (a range: it walks
  behind Banneret only when the set is otherwise unpayable), then Banneret, then Naban. After them come the looks in
  depth order (Seer, Sage, then the drawers Visionary, Sea Gate Oracle, Channeler), and Thassa's Oracle is last so that
  devotion is maximal.
* **[Pinger](Pinger.md):** Spitfire before Niv, Niv before Curiosity. Greaves is cast last and equipped last: its shroud
  would make a later Collar equip or Curiosity on the same creature illegal. The deck routes to `CreatureBurnProvider`
  today and needs its own provider.
* **[Humility](Humility.md):** **Routing hazard.** The deck routes to `EnchantedEveningProvider`, whose tutor list can
  never fetch a Curse, Humility or Living Plane. In the order, Humility and then Living Plane come last, because together
  (or with Plane's land summoning sickness) they shut off our own land mana.
* **[Reduce Cost Sorceries](Reduce%20Cost%20Sorceries.md):** Anvil goes before every sorcery. Timely Reinforcements
  comes after the life payments and before Debt / Approach. Approach of the Second Sun is last, after every shuffle that
  turn. The deck routes to `AntiLifegainProvider` (a misroute) and needs its own provider.

**Cross-deck finding and question.**
* **The finding.** None of the four decks plays a post-combat main. `DeckUsesSecondMain` is false for all of them, and
  the duel copies that flag (`main.cpp` ~10720). So every cast is main 1, in goldfish and in the duel. Control decks
  normally deploy after combat (keep blockers, hide information), so the m1/m2 columns in these drafts are advisory
  only.
* **The question.** Should these decks (or every duel side) get a searched main 2 in the duel, through a deck trait or
  per-side duel config, measured by a duel A/B? Default: **no change now**. Every order here is written to stay valid
  either way.
