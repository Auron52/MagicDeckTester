# Discard-bucket drafts, batch A (2026-12-25): 8 control decks

**These are AGENT DRAFTS for the USER to review. Discard buckets are USER-owned: nothing here is built or adopted.**
Each file proposes:
* buckets in keep priority, with the full shed order (one bucket per position; every in-bucket order is a full list);
* the reasoning for each bucket;
* deck-specific exceptions;
* the engine sites the rule reaches;
* open USER questions, each with the default the draft takes.

Card facts are from `cards.json` on `wip/ctl-premerge` (most of these cards are not on `feature/control-mode` yet).
Three cards are not in it: Teferi, Dig Through Time and Maze of Ith. Their facts come from `logs/control-decks/<Deck>/`.

## Shared mechanism (all 8)

* **No provider names any of these decks today.** Each would play on `GenericProvider`'s max-MV shed. For almost every
  deck here that sheds the finisher or the engine first. Each rule belongs in the per-deck provider that the cast-order
  drafts already propose (`<Deck>Provider`, inherited by `<Deck>Duel : DuelBase<...>`). It would sit behind
  `MTG_<DECK>_BUCKET_DISCARD`, **default OFF until the USER approves** (the EE precedent).
* **Routing hazard (Crucible, Boros Control):** the cast-order drafts found, by reading code without running it, that
  these may route to AntiLifegainProvider through the `anti` signature (tutors / fetches). They would then inherit
  ANOTHER deck's USER buckets. Check `--cast-order-report` before building.
* **Sites:**
  * The **cleanup** (`CleanupDiscardCandidates` / `CleanupDiscardShedOrder`) is the site in every deck.
  * Through `PutBackRanking` (default = the shed order), the same order also ORDERS the searched loot fans: Atemsis's
    loot and Flow of Knowledge.
  * Through `ActivationDiscardCandidates` (default = the cleanup ranking mapped onto names), it orders the outlet
    discard axes: Madness's Jaya, Plargg and Chandra +1.
  * An opponent's owner-picks discard would read it too, once duel hidden information (W3) is wired.
* **Not reached:**
  * Force of Will's pitch exile and Foil's pitch pair: both are searched over every legal set, with no provider order.
  * Random and caster-picks discard (Hymn, Mind Twist, Thoughtseize, Inquisition).
  * Self-discard costs (cycling, transmute, islandcycling, grandeur).
* **Every quota counts the battlefield as well as the hand** (the bucket doctrine). Late in a game the land quota is
  filled by lands in play, so the hand keeps spells.
* **A common question for every deck (asked in each file):** return ONE index (the stated order decides; the house
  precedent, which skips the executor's trial fan) or the whole lowest bucket (the executor's searched cleanup trials
  each)? **Default: one index.** The loot and outlet sites stay searched either way.

## Per deck: the one thing that matters most

| Deck | Regimes / modes | Key point | First shed (goldfish / duel) |
|---|---|---|---|
| [Counterspells](Counterspells.md) | duel table + goldfish table (moot if plan Q2 makes it duel-only) | Draw-go: in the duel the cleanup is a real, frequent decision. Core of 3 counters (full counter order given) ahead of the Gearhulk clock and the 5th land. | dead counters / surplus lands |
| [Atemsis](Atemsis.md) | REVEAL (Atemsis ours) vs DIG | Atemsis's six-mana-value reveal makes a **one-card-per-mana-value-class** set the top bucket. A duplicate inside a class is the first shed at the loot, at Flow and at the cleanup. Commit // Memory is promoted into the graveyard to unlock Memory (in the duel only under Narset, whose draw cap turns Memory into a one-sided wheel). This supersedes plan Q5's "no special bucket" default. | dead counters that are not a class representative / duplicates |
| [Crucible](Crucible.md) | PERMISSION (Crucible or Icetill ours) vs BUILD | Under a permission **a land in the graveyard is still a land drop**, so lands are the first discard. The duel keeps one insurance land. Full land keep orders (goldfish and duel) plus Field of the Dead's distinct-name tie-break. | Toxic Deluge, Maze / lands under a permission |
| [Boros Control](Boros%20Control.md) | duel + goldfish | Duel: Scepter + Orim's Chant lock pair first, then one sweeper, a finisher, burn. Jokulhaups kept only when a walker or Assemble is ours, or Boros Charm is held with it. Goldfish: the sweepers / Chant / Everybody Lives! are dead; Assemble is kept last. | Everybody Lives!, Chant, sweepers / surplus |
| [Swamps](Swamps.md) | duel + goldfish | **Every Swamp pumps Korlash / Nightmare / Lashwrithe**, so further lands rank ABOVE second-line spells. A spare Korlash is protected as grandeur fuel. **Worldfire ({6}{R}{R}{R}) is uncastable in this mono-black list** and is always shed first. | Worldfire |
| [Isochron](Isochron.md) | duel + goldfish | Scepter + imprint is the engine: Chant in the duel (lock), Helix in goldfish (clock). Muddle's transmute (to MV 2) makes it a live Scepter / Helix tutor even in goldfish. Reflecting Pool never satisfies a colour alone. | Memory Lapse, Dawn Charm, Counterspell, Chant / surplus |
| [Madness](Madness.md) | one order, every site | **Discarding is the plan.** The USER's Vampires rule carries over: payable Fiery Temper, Squee (it returns at upkeep), payable Violent Eruption first, then spare legends (Jaya, Plargg, Squee and Chandra are all legendary). Chandra's +1 prefers a red card. | payable Temper / Squee |
| [Blue Lifegain](Blue%20Lifegain.md) | goldfish table + duel changes | The hand IS the life engine (Ivory Tower, Journal), and Reliquary Tower / Venser's Journal remove the cleanup entirely. Never discard a Reliquary Tower before one is out. Surplus Land Tax basics are the natural fodder. Scroll Rack (activation deferred), Nodes and Foil are dead in goldfish. | Scroll Rack / surplus basics |

## Questions that need the USER, collected (details and defaults in each file)

* **Counterspells:** counter order; counter core size (3); graveyard-rebuy tie-break (off); goldfish table (only if not
  duel-only).
* **Atemsis:** class buckets as the backbone (replacing the plan Q5 default); the Commit // Memory promotion and its
  Narset condition; never-cast class representatives in goldfish; REVEAL protection 2 + 1; Teferi over Narset in the
  duel.
* **Crucible:** lands first under a permission; one duel insurance land; the land keep orders; Field's distinct-name
  tie-break; goldfish discard spells dead (pending plan Q6); Profane Tutor as a permission stand-in.
* **Boros Control:** lock pair first; sweeper order + Pyroclasm exception; Jokulhaups condition; goldfish dead list
  (pending plan Q10); Assemble last in goldfish.
* **Swamps:** **Worldfire: placeholder or intended?** Lands above second-line spells; spare Korlash protected; duel
  disruption core of 2; goldfish discard spells dead (pending Q6).
* **Isochron:** lock pair above everything but 4 lands; Muddle over Enlightened Tutor as the stand-in; Copy Artifact
  as the second engine; land quota 5.
* **Madness:** the Vampires free-discard rule carried over as an order; whether to also RESTRICT the outlet fan to the
  free discards (needs an A/B first); one backup Jaya in the duel; a duel burn floor; unpayable madness kept longer
  than Magma Jet.
* **Blue Lifegain:** the engine shed order; surplus basics first; Nodes in the duel; Scroll Rack dead until built;
  whether a future pitch-order hook should read this order.
* **All 8:** one index vs a searched bucket at the cleanup (default one index).

## Next steps once the USER answers

1. Build each rule in its deck provider behind its flag (default per the USER's answer).
2. Validate it like any discard policy (`docs/design/per-deck-discard-analysis-phase.md`): searched-label regret where
   real cleanups occur. For duel-only behaviour, a paired duel A/B on the small set.
