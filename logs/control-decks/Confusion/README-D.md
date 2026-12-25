# Confusion -- sideboard research (agent D): reachability, tiers, engine-fix items, USER questions

Scope: the Confusion sideboard cards The Stone Brain, Treasure Vault, Great Furnace, Relic of Progenitus,
The Great Henge, Cityscape Leveler, Portal to Phyrexia. The other sideboard entries (2 Mycosynth Lattice,
Genesis Chamber, Pithing Needle, Ratchet Bomb, Ancient Den) are other agents' cards or already exist:
Ancient Den is in cards.json; Lattice, Needle and Ratchet Bomb are on `wip/ctl-premerge`.

## 1. Reachability: the sideboard IS reachable (Karn, the Great Creator -2)

Evidence, from every main-deck card's oracle text:
- **Karn, the Great Creator** (2 copies, main deck), -2: *"You may reveal an artifact card you own from outside
  the game or choose a face-up artifact card you own in exile. Put that card into your hand."* This is a wish
  restricted to ARTIFACT cards.
- No other main-deck card reaches outside the game. Enlightened Tutor and Ranger of Eos search the library;
  Cultivate searches for basic lands; Genesis Chamber, Confusion in the Ranks and Mycosynth Lattice do not
  fetch. Mycosynth Lattice makes PERMANENTS artifacts, not sideboard cards, so it does not widen the wish.
- Every one of the 13 sideboard cards is an artifact card, so the whole side zone is the -2 pool. All 7 of
  mine are artifacts (Scryfall type lines): Legendary Artifact, Artifact Land x2, Artifact, Legendary
  Artifact, Artifact Creature, Artifact.
- Engine (premerge, `wip/ctl-premerge`): `KarnWishPins` (core/SpellEffects.h ~74929) offers each sideboard
  card whose cards.json DEFINITION `HasType(Artifact)`, plus own face-up exiled artifact cards ("EX:" pins).
  `ResolveKarnWish` moves the card to hand with no shuffle and consumes the singleton. DeckLoader fills
  `Player::sideboard` from the `.cod` `side` zone (DeckLoader.cpp:139). `scripts/analyze_deck.py` lists Karn
  in the wish detector with `types: ["Artifact"]` (line 232, both trees).
- **Consequence:** a sideboard card with NO cards.json entry silently drops out of the wish pool
  (`LookupCached` returns null). All 7 drafts must land for the toolbox to be complete.

So all 7 cards are drafted (one JSON each in this directory).

## 2. Tiers

| Card | Tier | Mechanic(s) | Draft |
|---|---|---|---|
| Great Furnace | 1 | Data only: the Ancient Den shape (Artifact+Land, basic_land, produces R) | great-furnace.json |
| Treasure Vault | 2 | Artifact land + new PermAbilityMode `{X}{X},{T}, sac: X Treasures` (Gorilla Shaman X fan, Haven land-sac cost) | treasure-vault.json |
| Relic of Progenitus | 2 (+E2 in the duel) | Two PermAbilityModes: tap, target player exiles one card of THEIR choice; `{1}`, exile self: exile all graveyards + draw (Crypt pin, Farewell body, exile-as-cost) | relic-of-progenitus.json |
| The Great Henge | 2 | Greatest-power generic reduction (Blasphemous Act shape + `GreatestPowerAmongOwnCreatures`), GG mana rock + life on tap (`tap_self_damage` mirror), nontoken-enters counter + draw (Surrak + Packleader) | the-great-henge.json |
| Cityscape Leveler | 2/3 | "Up to one nonland" destroy on cast AND on attack, a Powerstone token for the target's controller (new token, restricted mana, gift token in the duel), existing unearth | cityscape-leveler.json |
| The Stone Brain | 3 | Exile-as-cost sorcery activation; name chosen on resolution (Pithing Needle name apparatus); Extirpate over the opponent's graveyard + hand + library with a draw per hand exile (cross-side in the duel, Thoughtseize reveal hook) | the-stone-brain.json |
| Portal to Phyrexia | 3 | ETB: opponent sacrifices 3 creatures of THEIR choice (Fleshbag rule in goldfish, the annihilator defender hook in the duel). Upkeep: mandatory reanimation from ANY graveyard under our control, plus the Phyrexian subtype (Emeria route + reanimate_any_graveyard) | portal-to-phyrexia.json |

Nothing here is Tier 4, and nothing is deferred. One shared duel gap (E7) is recorded as PROVISIONAL, as
the Tormod's Crypt draft did.

### Goldfish vs duel, one line each
- **Great Furnace / Treasure Vault:** goldfish, a land (Vault: an X-Treasure bank). Duel with Confusion: playing
  the land swaps it for the opponent's best land or artifact, and each Vault Treasure is a separate Confusion
  steal (with Lattice on the battlefield, X Treasures steal X permanents of our choice).
- **Relic:** goldfish, a `{1}` cantrip that also feeds Karn's exile half (Relic itself and our exiled artifact
  cards become "EX:" pins). Duel: starves Grim Lavamancer and answers graveyard decks.
- **The Great Henge:** goldfish, a card engine off the deck's re-entering creatures (Effigy, Ronin,
  Glitterfang, Norin). Duel: the same plus 2 life per tap; Confusion makes casting it into an opposing
  artifact a giveaway.
- **Cityscape Leveler:** goldfish, an 8/8 trampler (its triggers only find our own permanents or decline).
  Unearth, then Karn's -2 returns the exiled card. Duel: repeatable removal; the opponent gets Powerstones,
  which our Karn's static blocks.
- **The Stone Brain:** goldfish, dead (a dominance prune in goldfish only), or a 2/2 via Karn +1. Duel: names
  and removes the opponent's key card.
- **Portal to Phyrexia:** goldfish, mostly a 9/9 for Karn +1, plus reanimation of our own channelled Ronins.
  Duel: a one-sided triple edict, then it steals their creatures every upkeep.

## 3. Engine-fix items (shared infrastructure, for the integrator)

- **E1. Token creation must run the enter cascade.** `CreateTreasureTokens` (core/SpellEffects.h ~43288)
  pushes tokens straight onto the battlefield, so Confusion in the Ranks ("whenever an artifact ... enters")
  never sees them. The new `CreatePowerstoneToken` needs the same. Gate on a per-game artifact-enter-watcher
  stamp so Gold Rush / Corsair Captain decks stay byte-identical. Consumers: Treasure Vault, Cityscape
  Leveler, Confusion in the Ranks.
- **E2. Duel: the opponent's graveyard is not projected.** `DuelChannel.cpp:454` erases `players[1].graveyard`
  projections, and the code comment at core/SpellEffects.h ~51079 calls the "PublicView graveyard + a steal
  message" a disclosed W3 deferral. It needs a public graveyard projection plus cross-side messages: owner
  exiles one card of its choice (Relic a), exile all graveyards (Relic b), exile by name (The Stone Brain),
  move card to our battlefield under our control (Portal; also Reanimate). Without E2 every
  opponent-graveyard clause is a silent no-op in the duel.
- **E3. Exile-as-cost for permanent abilities.** Relic (b) and The Stone Brain exile themselves as a COST.
  Route this through a new `PermAbilityExilesSelf` branch, NOT `SacrificeSourceAsCost`, so the card lands in
  exile face up and Karn's exile half can return it.
- **E4. Powerstone token + restricted mana + gift.** A new token def with `mana_not_for_nonartifact_spells`
  (pays artifact spells and ANY activated ability) in `RestrictedManaUsable`, with a restricted float
  reserve. In the duel it is created for the opponent through the Terastodon Elephant gift route
  (DuelView.h:112).
- **E5. Life gain on tapping a NONLAND mana source** (`tap_self_lifegain`, The Great Henge). It mirrors
  `tap_self_damage` (71 sites, land paths today) and needs a `PayRollback` entry.
- **E6. The defender's searched edict, generalised.** Make the annihilator hook (`t_annihilator` /
  `DefenderSacClasses` / `SearchAnnihilator`) callable outside combat, creatures-only, with n = 3, for
  Portal's ETB. The opponent's choice must be searched by the opponent.
- **E7 (PROVISIONAL, shared). Duel trigger-response window.** There is no window to respond to a trigger:
  Relic (b) in response to an Emrakul/Ulamog shuffle, removal in response to Leveler's attack trigger. This
  is the same gap the Tormod's Crypt draft records.
- **E8. Karn +1 targeting our own MV-0 artifact land** (Great Furnace, Treasure Vault, Ancient Den) kills
  it. "+1 with no target" strictly dominates that, so a provider may drop it as a sound prune (Karn draft
  integrator).
- **E9. Confusion in the Ranks semantics** (main-deck draft, not mine; listed because every card here depends
  on it):
  - "Shares a card type" must use ALL the entrant's card types, so an artifact land can target lands
    (ruling).
  - The target choice is mandatory when a legal one exists.
  - When the entrant's controller is the opponent (a Powerstone or Treasure they receive), THEY choose the
    target. That is the opponent's process in the duel, a fixed rule in goldfish.
  - Our simultaneous triggers are ordered by us and searched: Portal's edict vs the exchange, a Henge draw
    vs the exchange, Genesis Chamber.

## 4. USER questions (each with the default taken; nothing blocks on them)

1. **CF-SB-1 (the Confusion twin of AD-1): is the Confusion side zone Karn's wish toolbox?** Every one of its
   13 cards is an artifact. It even repeats main-deck cards (2 Mycosynth Lattice, Genesis Chamber), which
   looks like a toolbox, not a games-2/3 board.
   **Default taken:** (a) toolbox. Every side card is reachable by Karn -2 in every game, goldfish
   included, each a singleton used up when fetched; no between-game sideboarding is modelled. This is the
   Living Wish precedent and what premerge's `KarnWishPins` does. Under (b) none of the 7 cards drafted here
   ever plays.
2. **CF-SB-2: what may The Stone Brain name in the duel?** The ruling lets a player name any card. The AI does
   not see the opponent's hand or library.
   **Default taken:** candidates are every name in the opponent's known decklist (OpponentProfile, the same
   source the Pithing Needle draft uses), provider-ordered by threat, never dropped.
   **Alternative:** only names already seen in public zones this game. That is more conservative and much
   weaker, since the AI would rarely know the key card in advance.

No other genuine question: the card facts are all from Scryfall oracle text and rulings, and every other
choice is settled by a standing rule. Searched choices stay searched; the opponent's choices are the
opponent's; "do nothing" is always offered; prunes used here are sound dominances only (the self-target
Relic prune, X = 0 Vault, The Stone Brain in goldfish, Karn +1 on a 0/0).

## 5. Status

Drafts written: great-furnace.json, treasure-vault.json, relic-of-progenitus.json, the-great-henge.json,
cityscape-leveler.json, the-stone-brain.json, portal-to-phyrexia.json (all valid JSON). No code, cards.json
or references edited. Nothing committed. Scryfall rate-limited this machine late in the run (HTTP 429, shared
IP). All 7 cards' oracle text and rulings had already been fetched. Main-deck creature stats used for The
Great Henge come from the one successful fetch (Reinforced Ronin 2/2) and the card names. Re-verify Fleeting
Effigy / Glitterfang / Norin the Wary power from cards.json once the main-deck agent adds them (it only
changes the Henge's typical cost estimate, not the draft).
