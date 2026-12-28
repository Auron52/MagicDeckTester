# Open USER questions: control-deck integration and 1v1 duel work (consolidated 2026-12-25)

One place for every open question that needs the USER. Questions are grouped by deck, then by cross-deck control
items, then by duel architecture (W3), then by the duel small set. Answer by ID (for example "X-1: yes for
Counterspells and Atemsis only"). Every item has a default already in force. Nothing is waiting on an answer:
agents keep working on the defaults (CLAUDE.md "NEVER BLOCK ON A QUESTION").

**What is in.** Only real questions: a USER-owned decision whose data is in, an ambiguity, a card or deck fact only the
USER knows, or a design fork no rule settles. Status, items still being measured, and items a CLAUDE.md rule or a
recorded ruling already decides are in the appendices, labelled as information.

**Sources merged (and deduplicated).**
- `docs/design/control-decks-checkpoint.md`
- `docs/design/control-decks-integration-plan.md` §8 (cited as "plan Q#")
- `docs/design/analysis-Counterspells.md` (cited as "ledger Q#")
- `logs/control-decks/USER-RULINGS.md`, every `logs/control-decks/*handoff*.md`, `premerge-notes.md`, and the per-card
  research drafts `logs/control-decks/<Deck>/*.json`
- the cast-order drafts on `wip/castorder-a` (da428e64d), `-b` (3cf0b1626), `-c` (f68a88939) and `-d` (4a0de6da1),
  under `docs/design/cast-order-drafts-2026-12-24/`
- the W3 design docs `duel-control-response-architecture.md` §13, `duel-stack-priority.md` §5 and
  `duel-hold-vs-deploy.md` §8
- `docs/design/duel-claude-handoff.md`, `duel-handoff.md`, `duel-small-set-stages.md`,
  `duel-open-questions-2026-12-22.md`, and `logs/duel/claude-play-sweep-2/SUMMARY.md`

**Applies to every cast-order item (the "-0" question of each deck).**
- **Your 10-14 ruling:** a generic cast order is never good. An agent drafts a per-deck order and you review it.
- **The drafts are documents only.** No code exists. Until you approve, every one of these 16 decks plays the generic
  tiers. The provider routing is being fixed on `wip/ctl-routing`, but that fix is not integrated yet.
- **No draft has been measured.** Every argument in them comes from card text and code reading.
- **The lists follow your 12-20 rule** ("full list, one item per position"): every draft has distinct positions.
- **Two drafts share a position, and will be split per that rule** (no answer needed unless you want a specific
  position):
  - Boros Control #20 holds both the Boros Charm 4-damage mode and its double-strike mode.
  - Madness #6 holds both Plargg and Augusta.
- **Main-1/main-2 columns are advisory today** on decks whose `DeckUsesSecondMain` is false. See X-1.

---

## Top 10: answers that unblock the most work

1. **X-1: Searched main 2 for the new control decks in the duel.** Five drafts' main-2 rules (Counterspells,
   Atemsis, Swamps, Boros, plus the m2 rows of Isochron, Madness and Blue Lifegain) are inert without it.
2. **X-2: Which new decks are duel-only.** This decides the validation route (goldfish suite vs duel) for AD,
   Counterspells, Humility, RLD and Isochron, and whether their goldfish cast-order columns matter.
3. **X-3: A standing duel census tier.** This is the regression route for every duel-only deck. Without it, those
   decks have no standing ground truth.
4. **X-9: E7 (searched hand cycling) vs your 2026-09-29 dig ruling.** Landing W1-1 (`wip/ctl-w1`) needs this
   answered. The temporary selector `MTG_HAND_CYCLE_SEARCH` is deleted once you rule.
5. **CS-0, CS-4 and CS-5: the Counterspells cast order, Cryptic's counter-own-spell mode, and the draw-the-opponent
   modes.** Counterspells is the first deck whose cards are fully in (I1, `wip/counterspells-cards` d79a583d9).
6. **CR-0: the Crucible cast order.** The plan named Counterspells and Crucible as the first two orders to settle.
7. **X-10: How the opponent makes choices for us** (the Fact or Fiction split, Intuition, Gifts Ungiven, Linessa's
   Grandeur, Syphon Mind). `wip/ctl-p8` and `wip/w3-modal` both land on this model.
8. **R-1 and R-2: the counter-war route, and your tax-counter prune.** These decide the shape of R4/R5, the step that
   moves every deck with counters.
9. **AD-1: Karn's sideboard as a wish toolbox.** This decides whether 10 cards exist at all in Artifact Destruction
   (`wip/ctl-p16` built the toolbox).
10. **D-1, D-2 and D-4: duel levers whose A/B data is in** (`MTG_DUEL_LIFE_TIE`, `MTG_DUEL_HEX_TAX_ORDER`, and the
    Terastodon menu cap). These are cheap to decide, and the census runs can then carry the chosen defaults.

---

## Per-deck questions

### Arcane (`wip/castorder-c`, `Arcane.md`)

**ARC-0. Approve the cast order and the splice rule?**
- **Order:**
  - 0 land drop
  - 1 Sol Ring
  - 2 Utopia Sprawl
  - 3 Wild Growth
  - 4 Pyromancer Ascension (range: back to after #7)
  - 5 Reach Through Mists
  - 6 Peer Through Depths
  - 7 Eerie Procession
  - 8 Kodama's Reach
  - 9 Psychic Puppetry
  - 10 Rend Flesh
  - 11 Wear Away
  - 12 Glacial Ray (either main)
  - 13 Ire of Kaminari (either main)
  - 14 Evermind (splice-only, never cast)
- **Hooks:**
  - `OrderOpaqueCastsByRank` = true. Without it the cantrips make almost every cast set order-opaque, and the order
    barely applies.
  - The splice rule: a host spell is cast before the standalone cast of any card spliced onto it. This is legality,
    and it outranks every slot.
  - Copies of one card keep plan order.
- **Default:** the generic order. The lever is "default ON after approval".
- **Recommendation:** approve.

**ARC-1. Pyromancer Ascension before the cantrips (#4), with a range back to after #7?**
- The alternative is to cast it after the draws.
- **Default:** before, with the range.
- **Recommendation:** approve. Ascension only counts instants and sorceries cast after it is on the battlefield, so
  casting it after the cantrips throws those quest-counter chances away. The range keeps lines that cannot otherwise
  be paid.

**ARC-2. Psychic Puppetry early (#9), as a mana spell?**
- Untapping a land that carries both Utopia Sprawl and Wild Growth gives up to 3 mana. That puts it ahead of the
  removal and burn.
- The alternative is late, as a tap-down.
- **Default:** early.
- **Recommendation:** approve. In goldfish the tap-down has no target that matters, and the mana enables the turn.

### Artifact Destruction (`wip/castorder-c`, `Artifact Destruction.md`; cards: `wip/ctl-p1a`, `wip/ctl-p1b`, `wip/ctl-p16`)

**AD-0. Approve the cast order?**
- **Order:**
  - 0 land drop
  - 1 Liquimetal Torque
  - 2 Birds of Paradise
  - 3 Liquimetal Coating
  - 4 Gorilla Shaman
  - 5 Copy Artifact
  - 6 Karn, the Great Creator
  - 7–14 Karn's wish cards: Mycosynth Lattice, Isochron Scepter, Sculpting Steel, Pithing Needle, Ratchet Bomb,
    Tormod's Crypt, Sword of Sinew and Steel, Sylvok Replica (these positions exist only if AD-1 = toolbox)
  - 15 Smash
  - 16 Battle Display (Embereth Shieldbreaker's adventure)
  - 17 Shattering Spree
  - 18 Ancient Grudge (its flashback rides this slot)
  - 19 Shattering Pulse
  - 20 Embereth Shieldbreaker (creature, from hand or exile)
  - 21 Trygon Predator
  - 22 Muddle the Mixture (counter, nominal)
- **Main phase:** every cast is m1.
- **Hooks:** `OrderOpaqueCastsByRank` is needed because Smash draws.
- **Default:** the generic order.
- **Recommendation:** approve (subject to AD-1).

**AD-1. Karn, the Great Creator −2 and the side zone (plan Q4).**
- **Card:** −2 reads "You may reveal an artifact card you own from outside the game … put it into your hand."
- **What the side zone holds:** 10 artifacts in the `.cod`: 2 Mycosynth Lattice, Sword of Sinew and Steel, Pithing
  Needle, Ratchet Bomb, Isochron Scepter, Tormod's Crypt, 2 Sculpting Steel, Sylvok Replica.
- **Choice:**
  - (a) It is Karn's wish toolbox: reachable in every game, including goldfish, each card a singleton that is used up
    when fetched (the Living Wish precedent).
  - (b) It is a real games-2/3 sideboard: not reachable in game 1.
- **Default:** (a). This is what `wip/ctl-p16` built.
- **Why it matters:** Sculpting Steel and the Sword are reachable only through Karn, so under (b) they never play.
- **Recommendation:** (a). It is the only reading that gives those 10 cards a role, and it matches how wish decks are
  built.

**AD-2. Copy Artifact before the removal**, so it can copy the opponent's Sol Ring or Vial before we destroy it?
- **Default:** yes.
- **Recommendation:** approve. Copy first loses nothing, because the removal still resolves afterwards.

**AD-3. Smash first among the removal spells, for its draw?**
- The alternative is mana-value or name order.
- **Default:** yes.
- **Recommendation:** approve. This is the draw-first principle.

**AD-4. Removal target order, as a provider ORDER that removes nothing.**
- **Order:** Aether Vial > opposing mana artifact > artifact creature > a land that Liquimetal Coating has made an
  artifact (using the LD order in X-6) > a Coated enchantment.
- **Trygon Predator's trigger:** the same order, plus enchantments.
- **Default:** as written.
- **Recommendation:** approve. It is an order only, so the search still sees every target.

(Duel-only status: see X-2.)

### Atemsis (`wip/castorder-a`, `Atemsis.md`; research `logs/control-decks/Atemsis/`)

**ATM-0. Approve the cast order and the attack-turn rule?**
- **Order:**
  - 1 Sol Ring
  - 2 Myriad Landscape fetch (it shuffles, so it comes before every top-setter)
  - 3 Lórien Revealed islandcycling
  - 4 land drop (Island, or Mystic Sanctuary with its top-set, or the Jwari / Silundi land faces)
  - 5 Ponder
  - 6 Atemsis loot
  - 7 Slip Through Space
  - 8 Archmage's Charm, draw mode
  - 9 Sapphire Medallion
  - 10 Teferi, Mage of Zhalfir
  - 11 Narset
  - 12 Narset −2
  - 13 Silundi Vision
  - 14 Cryptic Command, draw+tap or draw+bounce
  - 15 Flow of Knowledge
  - 16 Lórien Revealed cast
  - 17 Treasure Cruise (delve never exiles Commit // Memory; a searched pin)
  - 18 Dig Through Time
  - 19 Atemsis cast
  - 20 Commit, tucking a blocker (duel, main 1 only)
  - 21 Memory, always last
  - 22–25 nominal (response-only): Counterspell, Memory Lapse, Jwari Disruption, Dismiss
- **Attack-turn rule:** on a turn an untapped, non-sick Atemsis can attack, every cast not needed before combat goes to
  main 2.
  - Slip Through Space, Cryptic tap/bounce, Commit on a blocker and (in the duel) Teferi stay main 1.
  - This needs a conditional `MainPhaseOverride`.
- **Mechanism:** a new `AtemsisProvider`, inherited by `AtemsisDuel`.
- **Default:** the generic order.
- **Recommendation:** approve.

**ATM-1. Land drop (#4) before Ponder** (a departure from principle 1, "draw first").
- See X-5; answer the two decks together.
- **Default:** land first.
- **Recommendation:** approve. Flow of Knowledge counts Islands, and Mystic Sanctuary's top-set must come before the
  draws that would pick the card up.

**ATM-2. Duel: Teferi before every big spell of the turn.**
- Only the cantrips, Archmage's Charm and Medallion go ahead of him. Once he is out, the opponent can act only at
  sorcery speed, so nothing cast later can be countered.
- **Default:** yes.
- **Recommendation:** approve.

**ATM-3. Atemsis attack turn: hold every non-essential cast to main 2**, so the hand keeps six distinct mana values at
combat damage.
- **Depends on X-1.** Without a searched main 2 this rule is inert.
- **Default:** yes.
- **Recommendation:** approve.

**ATM-4. Memory always last**, after every other cast and after delve, because it shuffles the hand and graveyard away?
- **Default:** yes.
- **Recommendation:** approve.

**ATM-5. Discard buckets for Atemsis (USER-owned; plan Q5).**
- **(a) Commit // Memory as a PREFERRED discard** for Flow of Knowledge and the Atemsis loot ({2}{U},{T}: draw two,
  then discard). Memory has aftermath ("cast only from your graveyard"), so discarding it enables it.
- **(b) Keep mana-value diversity for Atemsis's reveal** (it wins on six different mana values). Loot and cleanup
  discards would drop a duplicate mana value before a singleton.
- Both would be ORDER-only hints: the `tap_post_draw_discard` axis still branches over every card.
- **Default:** no special bucket; the searched discard fan decides. (b) exists as a written proposal in
  `logs/control-decks/Atemsis/atemsis-all-seeing.json` (`cpp_changes[7]`).
- **Recommendation:** adopt both as ORDER hints. Neither removes a line, and both match how the deck wins.

### Blue Lifegain (`wip/castorder-b`, `Blue Lifegain.md`)

**BL-0. Approve the cast order?**
- **Order:**
  - 0 land drop (a Karoo goes after the other lands are tapped; not dropping a land, to keep Land Tax live, is a
    searched line)
  - 1 Aetherflux Reservoir
  - 2 Copy Artifact
  - 3 Alhammarret's Archive
  - 4 Well of Lost Dreams
  - 5 Fabricate
  - 6 Trinket Mage (m2)
  - 7 The One Ring (either main)
  - 8 Venser's Journal (m2)
  - 9 Ivory Tower (m2)
  - 10 Scroll Rack (m2)
  - 11 Land Tax (m2)
  - 12 Paradox Haze (m2)
  - 13 Porphyry Nodes (m2; must follow Trinket Mage, or it is sacrificed on an empty board)
  - 14 Foil (nominal)
  - 15 Ancestral Vision (nominal)
- **Exception C1:** Copy Artifact goes right after the artifact it copies, when that artifact is cast in the same main.
- **Default:** the generic order. The lever is `MTG_BLUE_LIFEGAIN_CAST_ORDER`, with its default set by you.
- **Recommendation:** approve.

**BL-1. Ancestral Vision: sideboard or main deck?** (A deck fact.)
- `decks/Blue Lifegain/*.cod` lists 2 Ancestral Vision in `<zone name="side">`.
- The integration plan counted it as a deck card, so it is being implemented anyway on `wip/ctl-w1-3`. That costs
  nothing if it stays in the sideboard.
- **Choice:**
  - (a) sideboard; it stays out of play;
  - (b) meant for the main 60, in which case: replacing which cards?
- **Default:** (a), with position 15 nominal.
- **Recommendation:** (a), unless you meant it for the main deck.

**BL-2. Fabricate after the engine artifacts** (Reservoir, Copy Artifact, Archive, Well), not first under draw-first?
- Fabricate's pick is chosen, so casting it first gives no information, and casting it later gains life off the
  Reservoir.
- **Default:** as drafted.
- **Recommendation:** approve.

### Boros Control (`wip/castorder-a`, `Boros Control.md`)

**BC-0. Approve the cast order?**
- **Order** (goldfish / duel):
  - 1 Orim's Chant, unkicked, on the opponent (never / m1)
  - 2 Sol Ring
  - 3 Isochron Scepter activation, Scepter already on the battlefield
  - 4 Boros Charm, indestructible mode (duel)
  - 5 Pyroclasm
  - 6 Wrath of God
  - 7 Day of Judgment
  - 8 Farewell (mode mask searched)
  - 9 Jokulhaups (5–9: never in goldfish, m1 in the duel)
  - 10 Isochron Scepter cast, with a searched imprint
  - 11 Scepter activation, Scepter cast this turn
  - 12 Ajani Vengeant
  - 13 Ajani loyalty ability
  - 14 Elspeth, Sun's Champion
  - 15 Elspeth loyalty ability
  - 16 Assemble the Legion
  - 17 Magma Jet
  - 18 Lightning Bolt
  - 19 Lightning Helix
  - 20 Boros Charm, 4 damage (its double-strike mode gets its own position, per the 12-20 rule)
  - 21 Unexpectedly Absent
  - 22 Everybody Lives! (response only)
- **Spine:** lock and indestructible effects, then sweepers, then our permanents, then instants. It uses
  `FixesTrickBeforeSweeperOrder`, the Loran's Escape precedent.
- **Default:** the generic order. Until routing lands, the deck is misrouted to `AntiLifegainProvider`.
- **Recommendation:** approve.

**BC-1. Orim's Chant first in our own turn, in the duel.** This is the same question as ISO-3; see X-7.

**BC-2. Jokulhaups before the planeswalkers and Assemble the Legion**, paying for them with floated mana?
- The alternative is to cast the walkers and Assemble first, since they survive Jokulhaups either way. Casting them
  after keeps Elspeth's +1 tokens alive.
- **Default:** Jokulhaups first.
- **Recommendation:** approve.

**BC-3. Instants after every sorcery-speed cast on our own turn?** Burn is the leftover-mana sink, and is otherwise
held.
- **Default:** yes.
- **Recommendation:** approve.

**BC-4. Split Isochron Scepter's activation into two rows?**
- An already-out Scepter activates at #3, before the sweepers that would kill it.
- A Scepter cast this turn activates at #11.
- **Default:** yes (the EE Grove precedent).
- **Recommendation:** approve.

### Counterspells (`wip/castorder-a`, `Counterspells.md`; ledger `docs/design/analysis-Counterspells.md`; cards: I1 `wip/counterspells-cards` d79a583d9)

**CS-0. Approve the cast order? (ledger Q6)**
- **Order:**
  - 1 land drop (Island, or Mystic Sanctuary with its top-set)
  - 2 Miscalculation cycling
  - 3 Archmage's Charm, draw mode
  - 4 Sapphire Medallion
  - 5 Fact or Fiction
  - 6 Cryptic Command, draw+bounce or draw+tap (main 1 on a Gearhulk attack turn)
  - 7 Snapcaster Mage (m2)
  - 8 Snapcaster's flashback cast (m2)
  - 9 Torrential Gearhulk, with its searched recast (m2)
  - 10 Sublime Epiphany (m2)
  - 11–16 counter riders only, nominal: Dismiss, Counterspell, Memory Lapse, Spell Snare, Miscalculation cast, Force
    of Will (last, so it keeps its pitch fodder)
- **What it cannot do:** a cast order does not decide holding versus deploying. That is WP-C6 (`wip/w3-hold`).
- **Default:** the generic order, which puts Medallions early.
- **Recommendation:** approve.

**CS-1. Land drop before the draws.** See X-5.
- At depth > 0, `fold_land` already folds the drop timing, so this mainly fixes the depth-0 and playout order.
- **Default:** land first.
- **Recommendation:** approve.

**CS-2. Draws that Medallion cannot discount go before Medallion; Medallion goes before every discounted spell.**
- The undiscounted draws are Miscalculation cycling and Archmage's Charm.
- The alternative is Medallion always first.
- **Default:** those two draws first.
- **Recommendation:** approve.

**CS-3. Duel: every own-turn cast in main 2**, except Cryptic's tap-before-combat line.
- **Depends on X-1.**
- **Default:** yes.
- **Recommendation:** approve.

**CS-4. Cryptic Command's "counter target spell" mode aimed at our OWN spell (plan Q10, ledger Q2).**
- **The line:** it is legal. The only line it adds is "counter my own instant so that a later Torrential Gearhulk can
  recast it free".
- **Default:** OMITTED, marked PROVISIONAL, on I1 (`deferrals[0]`, via the Remand self-target rider
  `Action::remand_by`).
- **The rule:** under your 2026-12-22 prune rule, removing lines needs data plus your agreement. So the
  rule-consistent default would be to offer it.
- **Choice:**
  - (a) offer it, and measure an "omit" lever later if the census shows waste;
  - (b) agree to the omission now.
- **Recommendation:** (a).

**CS-5. Draw-the-opponent modes, offered only when they deck the opponent? (plan Q11, ledger Q3, W3 R10)**
- **Cards:** Archmage's Charm ("target player draws two cards") and Sublime Epiphany ("target player draws a card").
- **History:** I1 followed the Stroke of Genius prune and offered the opponent target only when the draw decks them.
  That Stroke prune is itself an open question in `docs/design/analysis-Accomplished Alchemist.md`: its opponent
  branch takes only the minimal lethal X, which drops non-lethal multi-turn deck-outs.
- **Current state:** `wip/w3-modal` (86a9a4cd4) follows the completeness rule. The engine always offers it, and the
  decking-only restriction becomes a default-OFF lever (R10). Humans see both modes either way.
- **Choice:**
  - (a) keep "offer always", and adopt the R10 restriction only with data;
  - (b) agree to the decking-only restriction now;
  - Also: should the Accomplished Alchemist Stroke prune follow the same answer?
- **Recommendation:** (a), and the same answer for Stroke for consistency. A mill-the-opponent line over several turns
  is real against a 60-card duel library.

**CS-6. Torrential Gearhulk (plan Q9, ledger Q7; a fact about how you play it).**
- **Question:** do you ever flash it in only as a blocker or end-step threat, and decline the recast?
- **Default:** both options are offered either way. Your answer only informs a later provider ORDER.
- **Recommendation:** answer when convenient; low priority.

(The tax-counter prune is R-2. Fact or Fiction's split is X-10. The Sublime Epiphany partial is in X-11. Duel-only
status is X-2.)

### Crucible (`wip/castorder-a`, `Crucible.md`; cards: `wip/ctl-p6`, `wip/ctl-p1b`)

**CR-0. Approve the cast order?**
- **Order:**
  - 1 Inquisition of Kozilek (range: falls behind the land drop when the drop pays for it)
  - 2 Thoughtseize (same range)
  - 3 Toxic Deluge (duel only; before any of our creatures enters)
  - 4 Sylvan Scrying
  - 5 Strip Mine activation
  - 6 Wasteland activation (5 and 6 come before the drop that replays them through Crucible)
  - 7 Verdant Catacombs crack
  - 8 Windswept Heath crack (duel timing per `DuelLandTimingFold`)
  - 9 Crucible of Worlds (range: falls behind the land drop when its mana is needed)
  - 10 first land drop (engine-owned; falls to position 0 when its mana pays for #1–#9)
  - 11 Exploration
  - 12 Azusa
  - 13 Icetill Explorer
  - 14 Thalia and The Gitrog Monster
  - 15 Crop Rotation
  - 16 Maelstrom Pulse (either main)
  - 17 Abrupt Decay (or held)
  - 18 Profane Tutor, suspended (m2)
  - 19 Indatha Triome cycling
  - 20 Karakas activation
  - 21 Maze of Ith (nominal)
- **Extra land drops** are searched continuations and are never ranked.
- **Default:** the generic order. Until routing lands, the deck is misrouted to `AntiLifegainProvider`.
- **Recommendation:** approve.

**CR-1. Discard before the land drop**, when lands already in play can pay for it?
- The alternative is the land always first.
- **Default:** discard first, with the fallback range.
- **Recommendation:** approve. The discard sees their hand before we commit the land.

**CR-2. Strip Mine / Wasteland in our own main, before the drop**, so Crucible replays it the same turn (the lock)?
- The alternative is the opponent's upkeep, which gives no extra information.
- **Default:** our own main, before the drop.
- **Recommendation:** approve.

**CR-3. Drop enablers cheapest first** (Exploration, Azusa, Icetill Explorer, Gitrog), all ahead of the extra drops?
- **Default:** yes.
- **Recommendation:** approve.

**CR-4. Profane Tutor last**, suspended with leftover mana?
- **Default:** yes.
- **Recommendation:** approve.

(The LD target order is X-6. The discard-lock fairness rule is X-8.)

### Discard Land Destruction (`wip/ctl-discardld`, ledger `docs/design/analysis-Discard Land Destruction.md`; research `logs/control-decks/Discard Land Destruction/`)

Added by the USER 2026-12-28. All nine missing cards are implemented on `wip/ctl-discardld` (unbuilt: the combined
build validates them). Everything below comes from card text and code reading; nothing is measured. Until hidden-hand
(`wip/duel-hiddenhand`) lands, every DISCARD effect of this deck is a no-op in the duel (ledger gap G1): that is engine
completeness, not a question.

**DLD-0. Approve the cast order?** (Full list, one item per position; main column per X-1.)
- **Order:**
  - 0 land drop (Swamp over Aqueduct against a nonbasic punisher: DuelBase's basics rule, your 12-26 ruling)
  - 1 Dark Ritual (with the spell it pays for)
  - 2 Tourach, Dread Cantor (kicked or not: searched) (m2)
  - 3 Liliana Vess, cast (m2)
  - 4 Liliana Vess +1 at the opponent (m2)
  - 5 Hymn to Tourach (m2)
  - 6 Sinkhole (m2)
  - 7 Rain of Tears (m2)
  - 8 Strip Mine activation on our turn (m2)
  - 9 Rancid Earth (m1 at threshold when the sweep kills a blocker; else m2)
  - 10 Hypnotic Specter (m2)
  - 11 Helldozer, cast (m2)
  - 12 Helldozer activation (m1 on a nonbasic: it untaps and can still attack; else on the opponent's upkeep)
  - 13 Victim of Night (m1 / combat when it removes a blocker; else the opponent's turn)
  - 14 Go for the Throat (same as 13)
  - 15 Consuming Vapors (m1 when the edict removes the only blocker; else m2)
  - 16 Phyrexian Arena (m2)
  - 17 Mind Twist (m2; the X sink, last)
  - 18 Liliana Vess -2 (m2)
- **Why Tourach first:** its +1/+1 trigger needs it on the battlefield when the opponent discards. Kicked Tourach then
  Hymn is a 6/5.
- **Why Liliana's +1 before Hymn (owner choice before random):** the opponent sheds its worst card first, so the random
  hits that follow land on a better hand. With a hand of two good and two bad cards, +1 then Hymn takes 4/3 good cards
  on average; Hymn then +1 takes 7/6. This is not X-4's case: X-4's "chosen" is OUR pick (Thoughtseize).
- **Why discard before LD:** a land the opponent discards changes which of its lands is the bottleneck.
- **Exceptions:** E1: vs a nonbasic punisher, Aqueduct only when it leaves no second nonbasic in play. E2: Rancid Earth
  before Sinkhole when at threshold with an opposing X/1 in play (the research agent's alternative was a searched range
  for Rancid Earth; I drafted a fixed position plus E2 to keep your one-item-per-position rule).
- **Default:** the generic tiers. Lever when built: `MTG_DLD_CAST_ORDER`.
- **Recommendation:** approve.

**DLD-1. Approve the land-destruction target ORDER per small-set opponent?** (A provider ORDER under X-6; the target
stays searched; nothing is removed.)
- **EE:** 1 a Forest carrying Utopia Sprawl / Wild Growth (the aura dies with it), 2 their only white source, 3 another
  Temple Garden, 4 untapped Forest, 5 an uncracked fetch last.
- **Stompy:** Turntimber Symbiosis's land face first (nonbasic: Helldozer untaps), then untapped Forest.
- **Merfolk:** 1 their only green source, 2 Unclaimed Territory, 3 Secluded Courtyard, 4 other nonbasics, 5 Island.
- **Cyclone:** 1 their only red source, 2 an uncracked Myriad Landscape, 3 Steam Vents / Watery Grave, 4 Island,
  5 Scalding Tarn.
- **Midrange Burn:** 1 Fiery Islet, 2 untapped Mountain.
- **Fetches last** because the engine cannot crack a fetch in response (ledger gap G2): an LD on one over-values the LD.
- **Default:** the shared base order (X-6's RLD version).
- **Recommendation:** approve, after X-6.

**DLD-2. Liliana Vess's +1 target: opponent only, or also ourselves when our hand is empty?**
- The self target is legal and free when our hand is empty, but gains nothing over targeting the opponent except in
  rare cases (no madness or discard payoff in the list).
- **Default:** opponent only (the existing `OffersDiscardSelfTarget` restriction, false).
- **Recommendation:** keep the default.

**DLD-3. Approve our own discard buckets (cleanup discard and mulligan bottom)?**
- **Quotas, in fill order** (sub-buckets fungible upward; within a bucket shed by distance to playable):
  - Lands 4, net of lands in play: Swamp > Dimir Aqueduct > Strip Mine.
  - Fast mana 1: Dark Ritual.
  - Threat 2: Hypnotic Specter > Tourach > Helldozer.
  - Hand attack 1: Hymn > Liliana Vess > Mind Twist.
  - Mana denial 2: Sinkhole > Rain of Tears > Rancid Earth (first at 5+ graveyard cards) > Strip Mine.
  - Removal 1-2, scaled per opponent (2 vs Stompy / Merfolk / Burn, 1 vs Cyclone, 0-1 vs EE): Victim of Night > Go for
    the Throat > Consuming Vapors.
  - Card advantage 0 (1 vs EE / Cyclone): Phyrexian Arena.
- Diminishing returns: the third LD spell or third Hymn is worth less than the first removal against a creature deck.
- **Default:** the generic cleanup ranking.
- **Recommendation:** approve.

**DLD-4. Mulligan through those buckets (your 12-26 doctrine)?**
- Bottom = the bucket shed. Keep = the 7's bucket fill against the expected fill after a mulligan (the stopgap), with
  the per-opponent interaction values from DLD-3.
- Expected: keep 2-4 lands with any two of {Ritual + a 3-drop, Hymn, LD, Specter / Tourach}; ship 0-1 landers without
  Ritual and 5+ landers with no threat or Hymn.
- **Default:** the generic keep logic. No keep table (the deck is not in the goldfish suite).
- **Recommendation:** approve.

**DLD-5. Consuming Vapors's self target: when may the search sacrifice OUR creature?** (`OffersEdictSelfTarget`; the
same question as 8 Rack's Liliana of the Veil -2.)
- Implemented default: the self target is offered only when the "always worse" premise fails: we gain life and a death
  trigger is live, or we control a creature with a death / sacrifice payoff. Off in goldfish. None of this deck's
  creatures has such a payoff, so in practice: opponent only.
- **Default:** as implemented.
- **Recommendation:** keep it; rule once for both decks.

**DLD-6. Goldfish-disabled or not?** (X-2.)
- Unlike 8 Rack, the deck has a real goldfish game: the passive opponent holds a dealt hand (Hymn, Specter and Tourach
  discard from it; Tourach grows) and plays lands (LD earns the free-turn lock), and Specter / Tourach / Helldozer
  attack.
- **Default:** not goldfish-disabled; not in the goldfish suite either (no GT rows, no value leaf, no keep table:
  control decks are duel-validated).
- **Recommendation:** duel-only validation, no `modes.json` marker, unless you want it out of goldfish entirely.

### Gorgons (`wip/ctl-gorgons`; ledger `docs/design/analysis-Gorgons.md`; research `logs/control-decks/Gorgons/`)

New deck, 2026-12-28. All ten cards are implemented and unit tests are written, but nothing is built or measured yet:
the parent's combined run does that. So none of these provider drafts has numbers yet. Each is a default to approve
or amend, and stays OFF until you approve it. Adoption still needs a measurement after that.

**GOR-0. Approve the cast order?** (sequencing within one main phase; every line stays searched)
- **Order:**
  - 1 land drop
  - 2 Exploration (before the second land, so its extra drop is available this turn)
  - 3 Kodama's Reach when Exploration has an unused drop (the basic it puts in hand can be played at once)
  - 4 second land drop (Exploration; a Dimir Aqueduct here bounces a land already tapped for mana)
  - 5 Utopia Sprawl (on an untapped Forest, before that Forest is tapped)
  - 6 Birds of Paradise
  - 7 Kodama's Reach (otherwise)
  - 8 Urza's Incubator (before any Gorgon spell)
  - 9 Gaze of Granite (before we add our own permanents to the board it wipes)
  - 10 Pharika's Mender (its returned card may be castable this turn)
  - 11 Reaper of the Wilds
  - 12 Keepsake Gorgon
  - 13 Vraska the Unseen
  - 14 Visara the Dreadful
  - 15 Hythonia the Cruel
  - 16 Xathrid Gorgon
  - 17 Damia, Sage of Stone
  - 18 Sisters of Stone Death
- Activations (Monstrosity, Visara, Xathrid, Sisters, Reaper) are not in the order: their timing is searched.
- **Default:** the generic order. A lever `MTG_GORGONS_ORDER` would be added, default OFF until approved.
- **Recommendation:** approve. Damia goes late because her refill wants an empty hand at our next upkeep.

**GOR-1. Main 1 or main 2?** (X-1: "in 1v1, cast in main 1 only when it impacts combat")
- **Main 1:** Gaze of Granite and Vraska -3, when they remove a blocker before we attack. Sisters' {G} is activated in
  main 1 by construction (no beginning-of-combat window). Birds, Sprawl, Exploration, Reach and land drops only when the
  mana enables a main-1 play listed here.
- **Main 2:** every creature spell (none has haste), Incubator, Kodama's Reach otherwise, Vraska's +1/-7, Mender.
- **Default:** X-1 as written. **Recommendation:** approve.

**GOR-2. Discard buckets** (quotas filled first, net of board; sub-buckets fungible upward; within a bucket shed by
distance-to-playable; diminishing returns)
- **B1 Lands:** quota 6, counting lands on the battlefield plus lands in hand; Terramorphic counts as its basic.
  Colours: one B source and one G source before any third copy of a colour. A third B source counts while Visara is
  held (BBB).
- **B2 Mana accelerants:** quota 2, net of the board's Birds and Sprawls. Fill order: Utopia Sprawl, Birds, Kodama's
  Reach, Urza's Incubator (only while two or more Gorgons are in hand), Exploration (only with two or more lands in hand).
- **B3 Removal:** quota 2, scaled per opponent (GOR-4). Fill order: Keepsake Gorgon, Visara, Vraska, Hythonia, Gaze of
  Granite, Xathrid Gorgon.
- **B4 Value / threat:** quota 1. Fill order: Damia (a refill makes any later discard cheap), Reaper, Mender (only with
  a creature or enchantment in our graveyard), Sisters.
- **B5 Excess:** everything over quota. Shed the highest-MV card first, i.e. the one furthest from castable.
- **Default:** generic cleanup discard. A lever `MTG_GORGONS_BUCKET_DISCARD` would be added, default OFF until approved.
- **Recommendation:** approve.

**GOR-3. Mulligan via the buckets** (USER 2026-12-26: no mulligan-only rules)
- **Bottom:** the bucket shed order from GOR-2.
- **Keep:** if the hand's bucket fill is at least the expected fill after a mulligan (the stopgap). In practice that
  means 2-5 lands, with a B2 card counting as half a land for the top end, and at least one card that can be cast by T4.
- **Default:** the current generic keep. **Recommendation:** approve the bucket route as the stopgap.

**GOR-4. Interaction scaling per opponent** (the B3 quota)
- Stompy and Merfolk (creature decks): 3.
- Enchanted Evening: 2, with Vraska and Gaze first because they hit enchantments.
- Midrange Burn: 2.
- Unpredictable Cyclone: 2, with Visara, then Vraska, then Keepsake first: they answer Emrakul through protection from
  colored spells, and Gaze and Hythonia's wipe are poor against one huge threat.
- **Default:** 2 for every opponent. **Recommendation:** approve.

**GOR-5. Goldfish-disabled?**
- **Options:** a `decks/Gorgons/Gorgons.modes.json` with `goldfish:false`, as Enchanted Evening has, or no marker, as
  the 15 other control decks have.
- **Default:** no marker.
- **Recommendation:** no marker. The deck does goldfish, slowly, through fat deathtouch beaters.

**GOR-6. Urza's Incubator creature type.**
- The engine fixes it to the controller's dominant creature subtype, so here it is Gorgon (21 cards; Bird 3, Wizard 3).
  It is a game constant: executor and rollout agree, and it is in the sim key.
- Another choice buys nothing. Bird would save 0 (Birds costs {G}, and Incubator reduces generic mana only). Wizard
  reduces Damia only, and Damia is a Gorgon.
- **Default:** Gorgon, not searched (a sound fold). **Recommendation:** confirm.

**GOR-7. Vraska: search the cast-turn +1, and value her loyalty when blocking?**
- **Cast-turn +1:** today `MTG_WALKER_CAST_ACTIVATE` is OFF, so casting Vraska and using a loyalty ability in the same
  main phase is not searched in main 1; it can only happen from a later main's loyalty menu. The cast-variant table
  already lists the +1, so turning the flag on makes it searched. A default-off flag that gates a searched capability
  is the "delete, don't lever" shape, so the cross-deck answer may be to delete the flag.
- **Blocking:** with `MTG_DUEL_PW_LEAF` OFF, our block search gives Vraska's loyalty no value and never chump-blocks to
  protect her.
- **Default:** both OFF (unchanged). **Recommendation:** opt Gorgons into the cast-turn +1 (a capability, not a
  heuristic). Decide `MTG_DUEL_PW_LEAF` cross-deck, after the parent's duel run shows whether Vraska dies to attacks.

**GOR-8. Reaper's scry inside the search: leave it unbranched?**
- The real game and the blind next-upkeep scry use the chooser. Inside the search it uses the engine's standard scry
  heuristic, like every other scry trigger.
- **Default:** unbranched. **Recommendation:** keep, consistent with the other scries.

**GOR-9. Sign off the PROVISIONAL deferrals** (each is bracket-noted in cards.json)
- (a) Reaper: hexproof is not offered against the opponent's ACTIVATED abilities on its own turn. No card gets a
  priority window there yet (duel gap G1).
- (b) Visara and Xathrid: our own creatures are not offered as off-turn targets. This matters only for killing our own
  creature in response (e.g. one stolen or under a Wave).
- (c) Xathrid: under Humility the granted defender is always lost, whatever the timestamps. Proliferate does not add
  petrification counters. An already petrified creature is not re-offered.
- (d) Gaze: the cheapest-X fold is computed on the board at cast time.
- (e) Keepsake: the target is fixed at activation instead of when the trigger goes on the stack, so the opponent has
  no window between activation and trigger.
- (f) Hythonia: the tap-first variants exist only in our main phases.
- (g) Sisters: {G} is activated in main 1, not at beginning of combat. Tokens, Image copies and lent cards exiled on
  the responder path are not linked. With more than 10 candidate blockers no {B}{G} subset is offered.
- **Default:** provisional, as implemented. **Recommendation:** approve (a) until G1 lands, and (b), (c), (d), (f).
  Fix (e) and (g) if the duel run shows them mattering.

**GOR-10. Versus Merfolk, prefer non-Island lands?**
- Lord of Atlantis gives islandwalk, and our only Island makes their team unblockable.
- **Proposal:** a provider ORDER (not a prune). Against an opponent whose deck grants islandwalk, Terramorphic and
  Kodama's Reach fetch Swamp/Forest before the Island, and the land drop plays a non-Island first, unless the Island is
  the only blue source we need for Damia.
- **Default:** none (the search picks). **Recommendation:** approve as an order.

### Grandeur (`wip/castorder-c`, `Grandeur.md`; cards: `wip/ctl-p7`, `wip/ctl-p8`, `wip/ctl-p10`)

**GR-0. Approve the cast order?**
- **Order:**
  - 0 land drop
  - 1 Sol Ring
  - 2 Birds of Paradise
  - 3 Intuition
  - 4 Gifts Ungiven
  - 5 Buried Alive
  - 6 Reanimate
  - 7 Animate Dead
  - 8 Dance of the Dead
  - 9 Unburial Rites (its flashback rides this slot)
  - 10 Oriss, Samite Guardian
  - 11 Linessa, Zephyr Mage
  - 12 Soul of Innistrad
  - 13 Pack Hunt
  - 14 Creeping Renaissance (its flashback rides this slot)
- **Main phase:** all m1.
- **P7's reanimation casts:** they need a cast-order position, which P7 surfaced as yours. Positions 6–9 are that
  answer.
- **Default:** the generic order.
- **Recommendation:** approve.

**GR-1. Intuition and Gifts Ungiven before Buried Alive?**
- They come first for information, and the cards they bin may make Buried Alive unnecessary.
- The alternative is Buried Alive first.
- **Default:** Intuition and Gifts first.
- **Recommendation:** approve.

**GR-2. Dance of the Dead last among the cheap reanimation spells?**
- Its creature enters tapped and does not untap without paying {1}{B}.
- The alternative is plain mana-value and name order.
- **Default:** last.
- **Recommendation:** approve.

(The opponent's pick for Intuition and Gifts, and Linessa's Grandeur returns, are X-10.)

### Humility (`wip/castorder-d`, `Humility.md`; cards: `wip/ctl-p14`, `wip/ctl-p15`)

**HUM-0. Approve the cast order?**
- **Order:**
  - 1 land drop
  - 2 Utopia Sprawl
  - 3 Wild Growth
  - 4 Idyllic Tutor (it shuffles)
  - 5 Enchantress's Presence
  - 6 Enlightened Tutor
  - 7 Sterling Grove
  - 8 Oblivion Ring
  - 9 Curse of Death's Hold
  - 10 Curse of Misfortunes
  - 11 Overwhelming Splendor
  - 12 Humility
  - 13 Living Plane
- **Main phase:** all m1.
- **Default:** the generic order. The lever is `MTG_HUMILITY_ORDER`, default OFF until approved.
- **Routing:** the deck is misrouted to `EnchantedEveningProvider` until `wip/ctl-routing` lands. That provider's tutor
  list can never fetch a Curse, Humility or Living Plane.
- **Recommendation:** approve.

**HUM-1. Does your EE ruling carry over: mana Auras before Enchantress's Presence?**
- **Your EE ruling:** *"the land enchantments do need to be first"*.
- **The alternative:** Presence first whenever the set still pays, so every Aura draws a card.
- **Default:** the Auras first, as ruled for EE.
- **Recommendation:** confirm the carry-over. It is the same cards in the same role.

**HUM-2. Humility together with Living Plane.**
- Together they make every land a 1/1 creature with no abilities, so no land makes mana, ours included.
- **Question:** is that symmetric lock (with our 1/1 lands attacking) ever something you want? Or is one card always
  wrong while the other is out?
- **Default:** both are offered and ordered last; the search decides whether to cast.
- **Recommendation:** keep the default, unless you know the deck never wants both. Then a provider prune ("never cast
  the second while the first is out") would be yours to approve.

**HUM-3. Curses on ourselves: prune to the opponent only?**
- **Cards** (all "Enchant player"):
  - Curse of Death's Hold: the enchanted player's creatures get −1/−1.
  - Curse of Misfortunes: fetches more Curses onto the same player.
  - Overwhelming Splendor: the enchanted player's creatures lose all abilities and become 0/1; that player can only
    activate mana and loyalty abilities.
- **Evidence:** none measured. The list has no creature cards, and on ourselves each Curse can only hurt: it kills our
  Living Plane lands and shuts off Sterling Grove's activation.
- **Default:** both players offered, opponent ordered first. `wip/ctl-p14` has the prune default OFF ("a USER call",
  `DecisionProvider.h:5740`).
- **Recommendation:** agree to the prune for all three Curses in the Humility provider. A dominance argument exists
  ("opponent never worse"), so this could also be classed as a sound fold.

(Duel-only status is X-2. The searched main 2 is X-1.)

### Indestructible Control (`wip/ctl-indestructible`; ledger `docs/design/analysis-Indestructible Control.md`; research `logs/control-decks/Indestructible Control/`)

Added 2026-12-28. Every item is a draft: none is coded, and the deck plays the Generic surface through its own (empty)
`IndestructibleControlProvider` until you rule. No item has been measured (USER 2026-12-28: no per-agent games).

**IC-0. Approve the cast order?** (full list, one item per position; duel)
- **Order:**
  - 1 Sol Ring
  - 2 Boros Signet
  - 3 Talisman of Creativity
  - 4 Coldsteel Heart
  - 5 Armageddon (its FLOAT variant pays what follows)
  - 6 Ruination
  - 7 Supreme Verdict
  - 8 Austere Command (mode pair searched; ORDER in IC-4)
  - 9 Farewell (mode mask searched)
  - 10 Tezzeret, Betrayer of Flesh (cast)
  - 11 Tezzeret loyalty ability
  - 12 Elspeth, Sun's Champion (cast)
  - 13 Elspeth loyalty ability
  - 14 Memory Lapse (response only)
  - 15 Spell Pierce (response only)
  - 16 Force Spike (response only)
- **Spine:** rocks first, because their mana survives the land wipe and casting them with land mana spends mana the wipe
  would destroy anyway; then the land wipes (the BC-2 Jokulhaups precedent: the FLOAT variant pays for the walkers after
  the wipe); then the creature sweepers; then the walkers, so Elspeth's tokens and a Tezzeret 4/4 made after a Verdict
  live. Armageddon before Ruination: Armageddon makes Ruination redundant that turn (both are never cast together in
  practice; the order only matters for the budgeted search's first try).
- **Default:** the generic order.
- **Recommendation:** approve.

**IC-1. Main 1 vs main 2 (X-1: "cast in main 1 only when it impacts combat").**
- **Draft:** every cast in main 2, except (a) Tezzeret when its -2 targets a Citadel / Bridge we controlled since the
  turn began (the 4/4 can attack this turn) and (b) Supreme Verdict / Austere Command when we attack with nothing (a
  pre-combat sweep never helps our own attack; it only matters when the opponent's untapped blockers would eat our
  Soldiers -- then main 1 to clear them, which kills our attackers too, so in practice main 2).
- **Default:** the searched main 2 of X-1 with the owed "as late as possible" prune.
- **Recommendation:** approve (a); (b) needs nothing beyond X-1's general prune.

**IC-2. Discard buckets (duel; your bucket doctrine).** Quotas count hand + battlefield; only overflow is sheddable;
sub-buckets fungible upward; inside an over-full bucket shed by distance-to-playable. Also orders Tezzeret +1's
searched discard (ordering only).

| # | Bucket | Members | Quota (hand + battlefield) |
|---:|---|---|---|
| K1 | MANA-1 | lands + rocks (indestructible lands first, then rocks, then basics) | up to 4 |
| K2 | SWEEPER | Supreme Verdict, Austere Command, Farewell (in that order) | 1 in hand |
| K3 | THREAT | Elspeth, Tezzeret (battlefield counts; Elspeth first once we control 6 sources) | 1 |
| K4 | COUNTER | Memory Lapse, Spell Pierce, Force Spike (order per opponent: IC-7) | 1 in hand |
| K5 | LAND WIPE | Ruination when the opponent controls 3+ nonbasic lands, else Armageddon | 1 in hand |
| K6 | MANA-2 | lands + rocks | up to 6 while a 6-drop (Elspeth, Austere, Farewell) is held, else 5 |
| K7 | SECOND SWEEPER / THREAT | the next of K2 / K3 | no cap |
| K8 | COUNTER OVERFLOW | counters beyond K4; Force Spike after our turn 4 | no cap |
| K9 | SURPLUS | mana beyond K6; Ruination with the opponent's nonbasics gone; a 2nd Armageddon | shed first |
- **Opponent scaling** (your interaction-value model): Spell Pierce = 0 against Stompy and Merfolk creature spells (it
  still counts for Natural Order / Aether Vial / Spreading Seas, so K8 not K9); Ruination = 0 against Stompy (13
  Forests); Armageddon low against Midrange Burn.
- **Default:** generic shed (max-MV first -- which sheds Elspeth / Austere / Farewell first, the reverse of what the
  deck wants).
- **Recommendation:** approve behind a default-OFF flag until you approve, then measure.

**IC-3. Mulligan via the buckets (your 2026-12-26 doctrine: no mulligan-only rules).** Keep when the hand's bucket
fill (K1 at 3+ sources with 2+ lands, plus one of K2-K5) is at least the expected fill after a mulligan; bottom = the
bucket shed. Interaction values scaled per opponent as in IC-2.
- **Default:** the generic keep.
- **Recommendation:** approve with IC-2.

**IC-4. Austere Command mode-pair ORDER (ordering only; every pair stays searched).** Full list, one per position:
1 creatures <=3 + creatures >=4; 2 enchantments + creatures <=3; 3 enchantments + creatures >=4; 4 artifacts +
creatures <=3; 5 artifacts + creatures >=4; 6 artifacts + enchantments.
- **Per opponent:** against Enchanted Evening move pair 2 to the top (under Enchanted Evening their whole board is
  enchantments); against Merfolk move pair 4 up to 2nd (Aether Vial + the fish).
- **Engine note:** no provider hook orders modal plans yet (IC-G7). An approved order needs a small
  `DecisionProvider` ordering hook in the P4 emission.
- **Default:** P4's order (by mask: artifacts + enchantments first -- the worst pair for this deck).
- **Recommendation:** approve, with the hook.

**IC-5. A premise-checked Armageddon prune? (lossy; your 12-22 prune rule: data + your agreement).** Withhold
Armageddon when, after the wipe (counting this turn's FLOAT), our untapped surviving mana next turn is below the
opponent's surviving mana (their mana creatures and rocks), or when we have no threat on board and none castable within
a turn with the surviving mana.
- **Default:** none (the search decides; the land-wipe value comes from the W3-LDF forecast, IC-G3).
- **Recommendation:** none until the first duel logs show whether the search casts Armageddon well; then a held-out
  A/B if it misfires.

**IC-6. Basics against Burn vs our own Armageddon.** Your ruling: "against burn we should be using basics whenever
possible (as long as it doesn't mess up our mana)". Midrange Burn runs 2 Price of Progress; our 8 nonbasics
(4 Citadel, 4 Bridges) are also the 8 lands that survive our own Armageddon.
- **Proposal:** against Burn play basics first (your ruling) and keep Armageddon low (IC-2 already does), i.e. the deck
  plays fair against Burn; an exception only when Armageddon is the line (then the indestructible lands first).
- **Default:** your ruling as written (basics first, every time).
- **Recommendation:** the proposal.

**IC-7. Counter order per opponent (ordering only).**
- Default order: 1 Memory Lapse, 2 Spell Pierce, 3 Force Spike.
- Against Stompy and Merfolk: 1 Memory Lapse, 2 Force Spike, 3 Spell Pierce (mostly creature spells).
- Against Midrange Burn: 1 Force Spike, 2 Spell Pierce, 3 Memory Lapse (a re-cast 1-mana burn spell costs them little).
- Against Cyclone / Enchanted Evening: 1 Spell Pierce on the 4-drop (Cyclone, Enchanted Evening, Opalescence), 2 Memory
  Lapse, 3 Force Spike.
- **Default:** the shared tax-answer behaviour (Counterspells R-2 open).
- **Recommendation:** approve.

**IC-8. Build Tezzeret's static?** "The first activated ability of an artifact you activate each turn costs {2} less."
In this list only Boros Signet's {1} can use it: with Tezzeret out, one Signet activation a turn is free (+1 mana a
turn). Not modelled (a once-per-turn generic reduction inside the shared mana payer, both worlds).
- **Default:** not built (every Signet activation pays {1}; disclosed in the card note).
- **Recommendation:** build it (small, real mana).

**IC-9. Tezzeret -2 on an opposing artifact in the duel?** Real lines: animate Stompy's Sol Ring or Merfolk's Aether
Vial, then Supreme Verdict / Austere destroys it. Not offered (Karn, the Great Creator's precedent: an opposing
animation is not carried across the duel channel).
- **Default:** not offered.
- **Recommendation:** defer behind the W3 control-change work (C8), then build.

### Isochron (`wip/castorder-b`, `Isochron.md`; cards: `wip/ctl-p11`, `wip/ctl-p12`, `wip/ctl-p13`)

**ISO-0. Approve the cast order and the goldfish imprint order?**
- **Cast order:**
  - 0 land drop (Azorius Chancery after the other lands are tapped)
  - 1 Muddle the Mixture, transmute
  - 2 Orim's Chant
  - 3 Boomerang (its own-turn line is re-buying our own Scepter)
  - 4 Isochron Scepter (either main; before every hand-cast instant)
  - 5 Copy Artifact
  - 6 Unexpectedly Absent
  - 7 Lightning Helix (m2)
  - 8 Enlightened Tutor (m2)
  - 9 Dawn Charm (m2)
  - 10–12 nominal counters: Muddle cast, Counterspell, Memory Lapse
  - Activations come after the casts: Scepter copies, then Triome cycling.
- **Goldfish imprint order** (an ORDER only; every name plus "decline" stays offered, via a provider hook such as
  `ImprintCandidateOrder`): Helix, Unexpectedly Absent, Boomerang, Enlightened Tutor, Counterspell, Memory Lapse,
  Muddle, Orim's Chant, Dawn Charm.
- **Default:** the generic order. The lever is `MTG_ISOCHRON_CAST_ORDER`.
- **Recommendation:** approve.

**ISO-1. The duel imprint order, with the "first name not already imprinted" rule.**
- **Order:** Orim's Chant, Helix, Counterspell, Memory Lapse, Muddle, Unexpectedly Absent, Boomerang, Dawn Charm,
  Enlightened Tutor.
- **A second Scepter** (or a Copy Artifact copy) takes the first name not already imprinted on a Scepter we control.
- **Default:** as drafted.
- **Recommendation:** approve. It is an order only.

**ISO-2. Should the duel imprint order vary by opponent?** For example, Helix first against Midrange Burn.
- **Default:** one duel order for all five small-set opponents.
- **Recommendation:** keep one order for now. Add per-opponent orders only if a duel A/B shows a gain.

**ISO-3. Orim's Chant first in our own main.** See X-7.

### Madness (`wip/castorder-b`, `Madness.md`; cards: `wip/ctl-p18`)

**MAD-0. Approve the cast order?**
- **Order:**
  - 0 land drop (Rakdos Carnarium after the other lands are tapped)
  - 1 Mind Stone
  - 2 Monument to Endurance
  - 3 Rings of Brighthearth
  - 4 Lightning Greaves
  - 5 Imperial Recruiter (it shuffles, so it comes before Magma Jet's scry)
  - 6 Plargg, Dean of Chaos
  - 7 Jaya Ballard
  - 8 Squee
  - 9 Chandra Ablaze
  - 10 Magma Jet (m2)
  - 11 Lightning Bolt (m2)
  - 12 Fiery Temper, hard-cast (m2)
  - 13 Violent Eruption, hard-cast (m2)
- **Activations:** after the casts. Madness casts sit outside the order.
- **Default:** the generic order. The lever is `MTG_MADNESS_CAST_ORDER`.
- **Recommendation:** approve.

**MAD-1. Hard-cast Fiery Temper and Violent Eruption after Bolt and Jet?** A plan that hard-casts burn then spends the
cards that have no madness first.
- **Default:** yes.
- **Recommendation:** approve.

**MAD-2. Squee as the last creature**, rather than grouped with the discard outlets? A cast from hand is mostly a duel
blocker play.
- **Default:** as drafted.
- **Recommendation:** approve.

**MAD-3. Plargg // Augusta: do you ever cast Augusta? (plan Q8, P18 Q1; a fact about how you play it)**
- **Card:** the back face, Augusta, Dean of Order, costs {2}{W}. The only white source in the list is a Treasure from
  Monument to Endurance.
- **Choice:**
  - (a) Model Augusta. The engine's MDFC support is land-back only, so this needs creature-back MDFC support: a
    cast-face variant, two statics, and the attack untap/tap trigger.
  - (b) Plargg front face only.
- **State:** the research draft assumed (a). What `wip/ctl-p18` built is (b), disclosed as deferral 5.
- **Recommendation:** (b), unless you do cast Augusta. A Treasure-only white source makes the line very rare.

### Pinger (`wip/castorder-d`, `Pinger.md`; cards: `wip/ctl-w1-2`)

**PIN-0. Approve the cast order?**
- **Order:**
  - 1 land drop
  - 2 Izzet Signet
  - 3 Mind Stone
  - 4 Goblin Fireslinger
  - 5 Razorfin Hunter
  - 6 Goblin Sharpshooter
  - 7 Vulshok Sorcerer (4–7 by mana value, then name)
  - 8 Chandra's Spitfire
  - 9 Master of Cruelties
  - 10 Niv-Mizzet, the Firemind
  - 11 Curiosity
  - 12 Basilisk Collar
  - 13 Gorgon's Head
  - 14 Lightning Greaves (cast and equipped last, because shroud would block later Collar equips and Curiosity)
- **Main phase:** all m1.
- **Default:** the generic order. The lever is `MTG_PINGER_ORDER`, default OFF until approved.
- **Routing:** misrouted to `CreatureBurnProvider` until routing lands.
- **Recommendation:** approve.

**PIN-1. Equip-target and Curiosity-host orders** (provider ORDER only; both stay searched).
- **Collar / Gorgon's Head targets:** Sharpshooter, Vulshok, Razorfin, Niv-Mizzet, Master, Spitfire, Fireslinger
  (last, because it pings players only).
- **Curiosity hosts:** Niv-Mizzet, Sharpshooter, Vulshok, Razorfin, Fireslinger, Spitfire, Master (last, because it
  deals no combat damage when unblocked).
- **Default:** as listed.
- **Recommendation:** approve.

**PIN-2. Master of Cruelties in the duel (a fact about how you play it).**
- **Question:** do you hold it back as a blocker more often than you attack alone with it?
- **Default:** no preference; the search decides.
- **Recommendation:** low priority. The answer would only inform a later hold preference.

### Red Land Destruction (`wip/castorder-c`, `Red Land Destruction.md`; cards: `wip/ctl-p1a`, `wip/ctl-p1b`, LD forecast `wip/w3-ldf`)

**RLD-0. Approve the cast order?**
- **Order:**
  - 0 land drop
  - 1 Shrine of Burning Rage
  - 2 Chandra, Torch of Defiance
  - 3 Pyroclasm
  - 4 Jaya, Fiery Negotiator
  - 5 Deus of Calamity
  - 6 Molten Rain
  - 7 Pillage
  - 8 Stone Rain
  - 9 Ruination
  - 10 Roiling Terrain
  - 11 Lightning Bolt (either main)
- **Main phase:** the rest are m1, advisory only.
- **Default:** the generic order.
- **Recommendation:** approve.

**RLD-1. Shrine first, even ahead of Chandra?**
- It costs 2 colourless, and Chandra's own cast then adds a charge counter to it.
- **Default:** yes.
- **Recommendation:** approve.

**RLD-2. Pyroclasm before Jaya, or Jaya first?**
- Pyroclasm first protects a Monk token from Jaya's +1. Jaya first puts her −1 look before the sweep.
- **Default:** Pyroclasm first.
- **Drafter's note:** if loyalty activations always run after the casts, the Pyroclasm-first order only protects a
  Monk made on a later turn.
- **Recommendation:** Pyroclasm first.

(The LD target order is X-6.)

### Reduce Cost Sorceries (`wip/castorder-d`, `Reduce Cost Sorceries.md`; cards: `wip/ctl-p13`, `wip/ctl-p20`)

**RCS-0. Approve the cast order?**
- **Order:**
  - 1 land drop (fetches crack on play)
  - 2 Thoughtseize
  - 3 Utopia Sprawl
  - 4 Semblance Anvil
  - 5 Search for Tomorrow
  - 6 Toxic Deluge
  - 7 Farewell
  - 8 Syphon Mind
  - 9 Promise of Power
  - 10 Grim Tutor
  - 11 Increasing Ambition (its flashback rides this slot)
  - 12 Diabolic Revelation
  - 13 Enlightened Tutor
  - 14 Mind Twist
  - 15 Timely Reinforcements (after every life payment, before Debt and Approach)
  - 16 Debt to the Deathless
  - 17 Approach of the Second Sun (last, after every shuffle that turn)
- **Main phase:** all m1.
- **Default:** the generic order. The lever is `MTG_RCS_ORDER`, default OFF until approved.
- **Routing:** misrouted to `AntiLifegainProvider` until routing lands.
- **Recommendation:** approve, subject to X-4 (Thoughtseize #2 vs Mind Twist #14).

**RCS-1. Draws (Syphon Mind, Promise of Power) before the tutors?**
- This gives up the line "Enlightened Tutor to the top, then draw it this turn" (one copy).
- **Default:** draws first.
- **Recommendation:** approve.

**RCS-2. Semblance Anvil imprint order** (ORDER only; all names stay searched).
- **Order:** Toxic Deluge, Farewell (a copy beyond the first), Timely Reinforcements, Mind Twist, Syphon Mind,
  Thoughtseize, Search for Tomorrow, Promise of Power, Diabolic Revelation, Debt to the Deathless, Grim Tutor,
  Increasing Ambition, Approach, then a second Semblance Anvil last.
- **Folded out:** Utopia Sprawl and Enlightened Tutor, by a sound fold (each shares a card type with nothing else in
  the list).
- **Drafter's note:** in the duel, Farewell and Deluge are live, so you may want them later in this list there.
- **Default:** as listed, in both modes.
- **Recommendation:** approve for goldfish. For the duel, move Deluge and Farewell after the draw spells: they are
  answers worth keeping.

### Swamps (`wip/castorder-b`, `Swamps.md`; research `logs/control-decks/Swamps/`)

**SW-0. Approve the cast order and the exceptions E1/E2?**
- **Order:**
  - 0 land drop
  - 1 Sol Ring
  - 2 Hymn to Tourach
  - 3 Mind Twist
  - 4 Inquisition of Kozilek
  - 5 Thoughtseize
  - 6 Toxic Deluge
  - 7 Mutilate
  - 8 Go for the Throat
  - 9 Consuming Corruption
  - 10 Phyrexian Arena (m2)
  - 11 Sorin the Mirthless
  - 12 Ob Nixilis Reignited
  - 13 Korlash
  - 14 Lashwrithe
  - 15 Loxodon Warhammer
  - 16 Nightmare (11–16 either main)
  - 17 Worldfire (never castable; see SW-1)
- **Activations:** Korlash grandeur, then the walkers' +1, then the walkers' minus abilities, then equips.
- **E1:** Korlash grandeur goes before a Witch's Cottage drop.
- **E2:** a walker's +1 draw goes before the land drop when the drop is unused. The exception within E2: with an
  untapped Cottage and a creature card in our graveyard, the land goes first.
- **Default:** the generic order. The lever is `MTG_SWAMPS_CAST_ORDER`.
- **Recommendation:** approve, subject to X-4 and X-1.

**SW-1. Worldfire ({6}{R}{R}{R}) can never be cast. Is it a placeholder, and if so, for which card?** (A card fact.)
- The only mana sources in the list are Swamps, Witch's Cottage and Sol Ring, so no red mana exists.
- `decks/Swamps/*.cod` lists 1 Worldfire in the main zone.
- **Default:** keep it as listed, last in the order; it is dead in every game.
- **Recommendation:** tell us the intended card. A dead slot skews every Swamps measurement.

**SW-2. Phyrexian Arena in main 2; Korlash, Lashwrithe and Nightmare in either main (searched)?**
- The alternative is everything in main 1.
- **Depends on X-1.**
- **Default:** as drafted.
- **Recommendation:** approve.

**SW-3. Swamps' duel mulligan policy (plan Q7).**
- **Problem:** a goldfish-generated keep table or value leaf scores Hymn to Tourach and Mind Twist as blanks, because
  the goldfish opponent has no hand worth stripping.
- **Choice:**
  - (a) generate the keep table from duels;
  - (b) hand-write a keep policy;
  - (c) goldfish generation anyway.
- **Default:** no keep-table generation for Swamps until you choose.
- **Recommendation:** (a), once the duel route has a generator. Until then, no table. (Your 12-11 deferral of duel
  keep policy for EE suggests this waits; say so if it does.)

(The discard order across decks is X-4. Discard-lock fairness is X-8.)

### Wizards (`wip/castorder-d`, `Wizards.md`; cards: `wip/ctl-w1`)

**WIZ-0. Approve the cast order?**
- **Order:**
  - 1 land drop
  - 2 Aether Vial
  - 3 Archmage of Echoes (range: 3 to after #4)
  - 4 Stonybrook Banneret
  - 5 Naban, Dean of Iteration
  - 6 Faerie Seer
  - 7 Sage of Epityr
  - 8 Serum Visionary
  - 9 Sea Gate Oracle
  - 10 Aether Channeler
  - 11 Triskaidekaphile
  - 12 Azami, Lady of Scrolls
  - 13 Harbinger of the Seas
  - 14 Patron Wizard
  - 15 Vedalken AEthermage
  - 16 Step Through
  - 17 Thassa's Oracle (last, for maximum devotion)
- **Main phase:** all m1.
- **Default:** the generic order. The lever is `MTG_WIZARDS_ORDER`, default OFF until approved. The range uses a
  per-deck range opt-in; the global `MTG_ORDER_RANGE` stays off.
- **Recommendation:** approve.

**WIZ-1. Archmage of Echoes before Stonybrook Banneret, with a range?**
- Archmage goes first whenever the set still pays: it copies Banneret, and the token Banneret gives a second {1} off
  each later Wizard. Otherwise Archmage goes behind Banneret.
- The alternative is plain Banneret first.
- **Default:** yes.
- **Recommendation:** approve.

**WIZ-2. Vedalken AEthermage: do you ever hard-cast it in your own main phase, or only flash it or wizardcycle it?**
(A fact about how you play it.)
- **Default:** the own-turn cast is offered at #15; no hold preference until the H-stages.
- **Recommendation:** low priority.

---

### Delver Counterspell (`wip/ctl-delver`; ledger `docs/design/analysis-Delver Counterspell.md`, added 2026-12-28)

The Counterspells sibling with Delver of Secrets, Baral and Spell Pierce (all three implemented on `wip/ctl-delver`).
Routed to its OWN provider `DelverCounterspell` (signature Delver of Secrets / Baral, checked before Counterspells,
whose signature cards it shares). Every item has a default in force; nothing waits on an answer.

**DC-0. Approve the cast order?** (full text and reasoning: ledger DC-0)
- **Order:** 1 land drop (Island; Mystic Sanctuary only when it enters untapped with an instant to rebuy; Island vs
  Midrange Burn) · 2 Delver of Secrets · 3 Baral · 4 Sapphire Medallion · 5 Cryptic tap-all + draw (only before a
  lethal / big attack) · 6 Cryptic bounce + draw (same condition) · 7 Torrential Gearhulk (m2) · 8 Sublime Epiphany
  (m2) · 9 Fact or Fiction · 10-13 counters nominal: Dismiss, Counterspell, Memory Lapse, Spell Pierce.
- **Why Baral before Medallion:** both take 1 generic off the same counters (Dismiss, Memory Lapse, FoF, Cryptic,
  Sublime; neither reduces Counterspell or Spell Pierce); Baral also blocks (1/3) and loots on every counter.
- **Default:** the generic tiers. **Recommendation:** approve; keep it separate from Counterspells' CS-0.

**DC-1. Main 1 vs main 2 (X-1).** Main 2 for Delver, Baral, Medallion, Gearhulk, Sublime, FoF; main 1 (beginning of
combat) only for Cryptic's tap / bounce modes and a bounce that removes a lethal-blocking creature.
- **Default:** today's deck-level second-main setting. **Recommendation:** approve (depends on X-1, like CS-3).

**DC-2. Discard buckets (duel; cleanup AND Baral's loot discard).** Quotas count hand + battlefield, keep priority
first: K1 lands to 4 · K2 2 counters · K3 one clock (Delver/Aberration or Gearhulk; in hand Gearhulk once we control 5+
lands, else Delver) · K4 a 3rd counter · K5 lands to 6 while a Gearhulk/Sublime is held, else 5 · K6 one FoF · K7 one
Baral while none is ours · K8 counter overflow · K9 2nd Gearhulk, Sublime, 2nd Delver · K10 one Medallion while we
control <= 3 lands · K11 surplus (extra lands / Medallions / a 2nd Baral while one lives / a 2nd FoF) shed first.
Counter order: Counterspell > Cryptic > Memory Lapse > Dismiss > Spell Pierce; against Merfolk and Burn Memory Lapse
drops below Spell Pierce; against Cyclone and EE the counter core is 3 (K2 = 3).
- **Default:** the generic max-MV shed (it sheds Gearhulk and Sublime FIRST, the reverse of what the deck wants).
- **Recommendation:** approve behind a default-OFF flag until approved, one index per call, then measure in a duel A/B.

**DC-3. With an unflipped Delver in play, order Mystic Sanctuary's top-set instant-first (Counterspell first) ahead of
"decline"?** Flip odds from an unknown top are ~40% per upkeep (24 instants / 60; 64% within two upkeeps, 78% within
three); a Sanctuary put makes the next flip certain at the cost of redrawing a seen card. ORDER only (nothing removed).
- **Default:** no order. **Recommendation:** approve.

**DC-4. Baral's counter-loot: provider orders "draw" first (decline only when our library holds <= 2 cards), and the
discard by the DC-2 shed order.** Both stay searched.
- **Default:** decline first, generic cleanup ranking for the discard. **Recommendation:** approve with DC-2.

**DC-5. Counter-targeting ORDER hints per opponent** (no prune; full table in the ledger): EE -> Enchanted Evening /
Opalescence (together they make our Islands 0/0 creatures: a land wipe), Parallax Wave; Stompy -> Natural Order,
Craterhoof / Terastodon (destroys up to 3 of our Islands), Call / Hulk / Worldly Tutor, never mana elves; Merfolk ->
Aether Vial T1-2, Lord of Atlantis / Master of the Pearl Trident (islandwalk makes every other Merfolk unblockable
against our all-Island mana); Cyclone -> Unpredictable Cyclone above all (Emrakul cast through it can't be countered);
Burn -> Chandra, lethal Fireblast / Skewer, Spell Pierce when they are tapped low.
- **Default:** the menus' native order. **Recommendation:** approve as order hints; measure later.

**DC-6. Mulligans from the DC-2 buckets (your 12-26 stopgap).** Bottom = the DC-2 shed; keep = bucket fill vs the
expected fill after a mulligan, with diminishing returns (2nd/3rd land near-mandatory, 5th worth little; 1st/2nd
counter high, 4th low; 1st Delver high; 1st Baral only); counters scaled up vs Cyclone/EE, down vs Merfolk/Burn; Delver
up vs Cyclone/EE, down vs Merfolk/Burn.
- **Default:** the generic keep. **Recommendation:** adopt with DC-2, duel-only.

**DC-7. Delver's reveal is folded:** never reveal a non-instant/sorcery top (only leaks information); always reveal an
instant/sorcery top (the unmodelled costs: the opponent learns our next draw; the 3/2 flier is a flier-removal target).
- The second half is NOT strictly sound in the duel (the opponent's NC search learns our next draw), so under your
  12-22 prune rule it needs your agreement. **Choice:** (a) agree to the fold; (b) a searched upkeep digit (Herald's
  Horn's route), a small change on the integration branch.
- **Default:** the fold, as built. **Recommendation:** (a).

**DC-8 (information + question). Goldfish half of Baral's loot is deferred:** countering our own spell in goldfish
never takes the optional rummage (legal; a new searched pin on the self-target rider would be needed in both worlds).
- **Default:** deferred, treating the deck as duel-only (X-2). **Recommendation:** keep deferred unless the deck is made
  goldfish-enabled.

**DC-9 (information).** Baral's "may draw" is decided as the trigger goes on the stack (identical unless the trigger is
answered); Insectile Aberration's battlefield mana value reads 0 instead of 1 (only Ratchet Bomb / Linessa care; none in
the small set); Spell Pierce shares the tax-answer prune (R-2): as our own turn's answer it is offered only when the
responder cannot pay {2}.

## Cross-deck control questions

**X-1. A searched main 2 for the new control decks.**
- **The finding:** `GoldFishRunner::DeckUsesSecondMain` (`src/runner/GoldFishRunner.cpp:59`) is a whitelist keyed on
  card params (spectacle, Browbeat, Pit Fighter and similar). It is false for Wizards, Pinger, Humility and Reduce
  Cost Sorceries, and the duel copies the flag (`main.cpp` ~10720). It is almost certainly false for the other 12
  decks too (not checked one by one).
- **Effect:** every cast happens in main 1, and these rules are inert:
  - CS-3: Counterspells, every own-turn cast in main 2 in the duel;
  - ATM-3: Atemsis's attack-turn hold;
  - SW-2: Swamps' Arena in main 2;
  - Boros's permanents in main 2 in the duel;
  - the m2 rows of Isochron, Madness and Blue Lifegain.
- **Choice:**
  - (a) give these decks a searched main 2 (a deck trait, or a per-side duel config), adopted through a duel A/B;
  - (b) only the decks whose drafts use main 2 (Counterspells, Atemsis, Swamps, Boros, Isochron, Madness, Blue
    Lifegain);
  - (c) no change.
- **Default:** no change. The measurement arm `MTG_FORCE_USES_M2` already exists.
- **Evidence:** none yet.
- **Recommendation:** (b), measured by a duel A/B per deck. Main-1/main-2 placement is yours, and the drafts' main-2
  rules mean nothing without it.
- **ANSWERED (USER 2026-12-26):** "For searched main 2 actually in 1v1 you kind of want to cast only stuff in the first
  main when it actually impacts combat. That is what makes this a little tricky and unfortunately needs significant
  tweaks. The reason is that you want to force the opponent to decide how to handle your combat before giving them any
  other information. If we can do this in a way that doesn't mess up the goldfish play that would be ideal, but it may
  be better to have them both play this way at the end. This is basically an extension of my cast as late as possible
  rule." -> every duel side gets a searched main 2; the owed "as late as possible" provider prune (duel-open-questions
  2026-12-22) removes main-1 timings whose premise check finds no combat impact or other early benefit; goldfish
  unchanged for now (wip/duel-m2-alap).

**X-2. Which new decks are duel-only (plan Q2)?** Duel-only means a goldfish-disabled
`decks/<Name>/<Name>.modes.json` marker, the Enchanted Evening precedent.
- **Candidates:**
  - Artifact Destruction: the goldfish opponent has no artifacts, so every removal spell can only hit our own
    permanents.
  - Counterspells: the counters are inert in goldfish.
  - Humility: a lock deck with no goldfish win path (Living Plane's 1/1 lands only).
  - Red Land Destruction: its land destruction is pointless in goldfish, though Bolt, Chandra and Deus do win.
  - Isochron: the Orim's Chant lock is inert in goldfish.
- **Default:** every deck stays goldfish-enabled until its analysis. AD, Counterspells and Humility are *proposed*
  duel-only.
- **Recommendation:** duel-only for AD, Counterspells and Humility now. Decide RLD and Isochron after a goldfish
  probe shows whether their goldfish games mean anything.
- **ANSWERED (USER 2026-12-26):** "In Artifact Destruction we target the opponent's other permanents by turning them into
  artifacts, so we could technically lock them out. Humility can win by attacking with lands. But yes, there is a reason I
  made these control decks and did not add them to goldfishing. All that said, I have been thinking about whether we want
  to have goldfishing with some of these decks just to create references so that at least we have an idea of whether the
  cards are functional. It's unclear whether this is at all worth it prior to just playing 1v1 games, particularly when
  counterspells are involved, however. I guess I'm leaning toward waiting and you focusing on getting things ready for
  reviewing actual 1v1 games and then playing 1v1 to create references. I'm not sure if the other buys much except some
  earlier feedback." -> the control decks stay out of goldfish (duel-only, EE precedent); no goldfish probe; priority =
  get 1v1 review ready so the USER can play 1v1 references.

**X-3. A standing duel census tier (plan Q1; integration plan §7).**
- **The problem:** duel-only decks cannot get goldfish ground truth, and the suite gate never sees them.
- **Proposal:**
  - Each duel-only deck plays every small-set deck in both seats on fixed seeds, in ONE pooled `mtg --batch`.
  - Fingerprint per pairing: wins, average game length, and a plan-signature digest.
  - It is accepted through an accept flow (never hand-edited), built on `scripts/verify_duel_small_set_census.py`.
  - Its cost is capped like the 3x rule, against a duel yardstick (for example EE vs Stompy).
  - It replaces goldfish ground truth for duel-only decks, and duel-moving fixes are judged on it.
- **Default:** no tier; a duel A/B per change on the small set, as today.
- **Known instrument gap:** the duel digest misses response-window choices (found 12-25, `wip/duel-srace-forecast`).
  It should be closed before a tier relies on the digest.
- **Recommendation:** build it. Without it, nothing standing catches a later break in a duel-only deck, which is the
  same reason a deck must be in the suite before its artifacts.
- **ANSWERED X-3b (USER 2026-12-26):** *"One thing for the differences is that we should use inference to analyze any
  changes in behaviour and think about whether it is a potential regression or not even if there was no change in the
  win status. This is because we won't be able to play a large enough 1v1 set to be sure that it is an improvement,
  though we should still have a decent set. Also, we should have reference games once I have had a chance to generate
  those to compare against."* So triage covers EVERY behaviour-changed game, not only win->loss. Each one gets an
  inference (Opus) verdict: likely regression / improvement / neutral / unclear, with its mechanism. Win->loss games
  are triaged first. Later, the USER's hand-played 1v1 references become a second comparison (the decisions where the
  engine departs from the reference).
- **ANSWERED (USER 2026-12-26):** "It makes sense to be to have pre-existing games to verify and yes, the first step is
  detecting a change in how the deck played. Then we want to determine if it is a good one or bad one, which we would
  primarily do by playing against an old version, mostly looking for regressions where the new version went win -> loss
  and analyzing why that happened. As usual we would keep consistent seeds and such so that difference are more minimal
  and traceable. In the absolutely worst case the user could provide their take, but we should have a good approach for
  handling this situation such that asking the user to weigh in is very very rare." -> build the tier (wip/duel-census-tier).

- **OPEN: tier SIZE (numbers corrected 2026-12-26 after the Cyclone fix).** The tier = 20 ordered pairings of the small
  set x N deals. The first sizing (asked in chat at ~1 CPU-h/game) was inflated by the Cyclone duel slowdown (a nested
  search per put-back option, fixed in f2e19ae78) and by measuring wall time on different seeds, PGO against Release.
  Measured on the same seeds, the current cost is ~1.1x units / ~1.3x CPU of stage 3 (stage 3 averaged ~500 CPU-s/game),
  so ~600-650 CPU-s/game:
  - A: 10 deals = 200 games, ~35 CPU-h (~1.5-2 h on the whole box, ~3 h at today's half share).
  - B: 4 deals = 80 games, ~14 CPU-h.
  - C: 2 deals per change (~7 CPU-h) plus the full 10 occasionally.
  - (The earlier "D: halve the budget" and "E: fix the cost growth first" are dropped: E is done.)
  - Old-vs-new triage replays only the changed games on the old binary, which adds a little on top.
  - **Recommendation now: A (10 deals) per landing batch.** At this cost it fits beside the other big jobs, and 10 deals
    gives the triage far more behaviour changes to judge than 2-4. Default 10 (already the tool's default).
  - The residual 1.1x/1.3x is new searched capability (W3-HOLD's instant-speed reaction axis, scaling with a deck's
    instants: MBurn 14, Merfolk Hexcatcher/Sink/Vial), not a defect (integrator #8, build/scratch/ctl-integrated/i8/).

**X-4. Order of discard spells: random discard before chosen discard, as a general principle?**
- **The drafts disagree:**
  - Swamps: Hymn to Tourach, Mind Twist, Inquisition, Thoughtseize (random first).
  - Crucible: Inquisition, then Thoughtseize.
  - Reduce Cost Sorceries: Thoughtseize #2 and Mind Twist #14 (chosen first). Here Mind Twist is used as a late X
    sink.
- **Swamps evidence:** with a hand whose cards are worth 10/5/1/1, Hymn first removes an expected 15.3 points against
  14.7 for Thoughtseize first. The argument for Thoughtseize first is the reveal.
- **Default:** each draft as written.
- **Recommendation:** rule the principle once: "random before chosen", with an exception for X spells used as mana
  sinks (RCS's Mind Twist). Then the three orders follow from it.

**X-5. Land drop before the draws: a departure from agreed principle 1 ("draw first").**
- **Affected:** Atemsis (ATM-1) and Counterspells (CS-1) put the land first.
- **Reasons:**
  - Mystic Sanctuary's top-set is only reachable if the land comes first.
  - Flow of Knowledge counts Islands.
  - Every land makes {U}, so nothing is lost by dropping first.
  - At depth > 0, `fold_land` already folds the timing. This mainly affects depth 0 and the playout.
- **Default:** land first in both decks.
- **Recommendation:** approve as a stated exception for decks whose lands carry ETB value or count for spells.

**X-6. Land-destruction target order (Crucible, Red Land Destruction, and AD's Coated lands).** This is a provider
ORDER: nothing is removed, and it matters only under small budgets.
- **Plan / Crucible draft:** colour source > utility land > untapped first.
- **RLD draft:**
  - the opponent's only source of a colour they have shown;
  - then any nonbasic, for Molten Rain's extra 2 damage;
  - then untapped over tapped on their turn;
  - an uncracked fetch last.
- **As built:** `wip/ctl-p1b` implemented the order with fetchlands last.
- **Note:** land destruction has duel value only once the LD forecast (`wip/w3-ldf`) lands.
- **Default:** the RLD version (a superset of the Crucible one), applied once LD-F lands.
- **Recommendation:** approve the RLD version for all three decks.

**X-7. Orim's Chant first in our own turn, in the duel, when it targets the opponent (Boros Control BC-1, Isochron
ISO-3).**
- In the duel, against decks with instant-speed answers, Chant first stops the opponent responding to the rest of our
  turn. In Isochron it also goes ahead of Scepter and Copy Artifact.
- The search still decides whether to cast it at all.
- **Default:** yes, in both decks.
- **Recommendation:** approve. (The self-targeted Chant is already folded away as a sound dominance; see Appendix C.)

**X-8. Goldfish fairness for discard locks (plan Q6).**
- **Cards:** Thoughtseize, Inquisition of Kozilek, Hymn to Tourach, Mind Twist and Syphon Mind, in Swamps, Crucible and
  Reduce Cost Sorceries.
- **(a)** When one of these strips the passive opponent's last nonland card, should the free-turn lock be vetoed if the
  stripped hand held a permanent the opponent could have cast? Sire of Insanity is treated this way today
  (`MTG_FREE_TURN_SIRE_FAIR`).
- **(b)** Should one-for-one discard put a deck in the lock trait (`DeckMayLockOpponent`)? The draft also adds the
  discard params to `DeckLockNeedsLandStrip`'s list, so the lock check stays sound.
- **Default:** veto ON, trait IN (`logs/control-decks/Swamps/thoughtseize.json`, `cpp_changes[7]`).
- **Recommendation:** agree to both. Without the veto, goldfish credits free turns a real opponent would not give.

**X-9. E7, searched hand cycling, vs your 2026-09-29 dig ruling (plan Q20; W1-1 handoff Q1).** Two of your positions
conflict here.
- **The 2026-09-29 ruling** (GenericProvider comment, `docs/design/generic-dig-gate.md`): generic decks should not
  search their digs. *"that would be mostly just when using clairvoyance. I believe a non-clairvoyant engine would not
  want to do so (or only very rarely)"*, *"We shouldn't cycle when we have a lot of useful things in hand"*, *"It's
  mostly to find something useful when you have none."*
- **The no-greedy rule (09-30):** the legacy loop picks WHICH cycler with `SelectDigSource` inside the search window.
  That is a greedy pick.
- **The plan's Q20 default:** "the new decks are searched; E7 converts the existing decks". E7 would lift the gate for
  edf, fivecolour, fluctuator, mill and whiteknights.
- **What exists on `wip/ctl-w1`:** the temporary selector `MTG_HAND_CYCLE_SEARCH`.
  - 0 = pre-E7, byte-identical.
  - 1 = E7 as written (d618bc1fd): the gate lifted, every deck's cycling searched.
  - **2 = (b), the default** (43ae137c1): your gate is kept as the provider restriction, and only WHICH cycler is
    searched when the gate opens.
  - Treasure Hunt is carved out either way (your 10-14 ruling, "the deck wants its dig").
- **Choice:**
  - (a) mode 2 (keep the gate; search which cycler);
  - (b) E7, adopted only after a held-out A/B;
  - (c) E7 for duels only.
- **Evidence:** the attribution run (`post2.sh`: which smoke digests mode 2 and E7 each move, and E7's cost on
  Fluctuator) has NOT run yet. This is a question about your ruling, not an adoption question.
- **Recommendation:** (a). It removes the greedy pick and respects your ruling. Revisit E7 only if you now think
  searching the dig itself is right.
- New decks such as Atemsis (Lórien Revealed islandcycling) are searched either way under the no-greedy rule.

- **UPDATE 2026-12-26: the data is in, and the options have changed** (W1-1 #6/#7; `wip/ctl-w1` tip `ff1d24f74`; write-up
  in `docs/design/generic-dig-gate.md` §X-9 on that branch). Mode 2 (keep your gate; search which cycler) costs FLUCTUATOR
  its kill. Fluctuator's kill IS the in-window dig chain (cast Fluctuator, then cycle ~10-30 cards while affordable,
  casting Stinger / Hollow One / Unearth mid-chain). Mode 2 turns that chain into one searched seed per plan section, and
  the rollout cannot express it, so the search stops seeing the T3 kill. Smoke s1001, paired against GT (mode 0):

  | row | GT | mode 2 | mode 3 | mode 2 + item A |
  |---|---|---|---|---|
  | fluctuator d3 b10 (50 g) | 3.4600 | 4.2600 | 3.4600 (GT digest) | 4.2600 (+20% units) |
  | fluctuator d5 b20 (175 g) | 3.5257 | 4.2171 | 3.5257 (GT digest) | 4.2171 (+26% units) |
  | fluctuator 2HG d5 (75 g) | 3.4800 | 4.1333 | 3.4800 (GT digest) | 4.1067 (+42% units) |
  | b0 backstop, 40 games, abandon at 2M units | 0 abandoned | 3 abandoned (FAILS the tier) | GT | d5: 7 of the first 11 abandoned |

  - Mode 2 at d3: 28 games slower, 0 faster. 10x the budget (b100) recovers nothing: games 7/4/21 = 6/5/6 vs GT 3/3/4.
  - **Mode 3** (`MTG_HAND_CYCLE_SEARCH=3`) = mode 2 for every deck, EXCEPT the three whose provider already OFFERS the searched
    dig-while-affordable world (Fluctuator, Auras, Dragons via `DigDecisionSearched`). Those keep their in-window dig loop as a
    searched sibling (no-dig / gate / while-affordable), which is exactly mode 0 for them. All 12 smoke rows of those three decks
    are byte-identical to GT; 5073/5073 unit tests. What it keeps: inside that world, WHICH card to cycle next is the provider's
    ordering (`SelectDigSource`, FluctuatorProvider's), not searched. Your 10-14 ruling covers that shape: "dig-while-affordable
    is okay as a search prune in a provider heuristic if the deck desires it".
  - **Item A** (a structural fix making the cycle chain a searched node, `27237512a` + transposition `ab117b483`) closes a b0
    fixture gap, but recovers nothing at smoke and blows up the unbudgeted backstop. Not for integration as built. The real fix
    would be a memoised chain node (bigger than item A).
  - **New choice:** (a) mode 2: Fluctuator +0.70..+0.80 turns and the backstop fails; (b) **mode 3** (RECOMMENDED); (c) mode 2 +
    item A: worse than (a). Under (b) the b0 fixture gap (`fluctuator_drawn_land_*` at d3/d8 b0) stays open until a memoised
    chain node exists. Default on the branch stays 2 until you rule. Integrating `wip/ctl-w1` with mode 2 would fail the
    Fluctuator backstop rows.
  - **Landing default (parent 2026-12-26):** `wip/ctl-integrated` already carried E7 at mode 2, and smoke ABORTED on its
    scenario sanity check: `fluctuator_drawn_land_after_stinger` and `fluctuator_drawn_land_casts_stinger` failed. So the
    landing ships `MTG_HAND_CYCLE_SEARCH` default **0** (pre-E7, byte-identical to feature/control-mode before this landing;
    eb012f939). This is not a ruling: it keeps current play until you pick (a), (b) or (c). Mode 0 keeps the legacy
    in-window `SelectDigSource` pick (the no-greedy gap E7 removes), which was already present before this landing.

**X-10. How the opponent makes a choice that a card gives them on our behalf (plan Q12, ledger Q4, W3 U4).**
- **Cards:**
  - Fact or Fiction (Counterspells, Atemsis): "an opponent separates those cards into two piles".
  - Intuition (Grandeur): "target opponent chooses one of them; put that card into your hand and the rest into your
    graveyard".
  - Gifts Ungiven (Grandeur): the opponent chooses two for the graveyard.
  - Linessa's Grandeur (minor): "target player returns a creature … then an artifact, an enchantment, and a land"; the
    opponent picks each.
  - Syphon Mind (Reduce Cost Sorceries; minor): the duel opponent's discard is chosen by its own provider ranking, not
    searched.
- **What is built:**
  - `wip/ctl-p8`: W0, one adversarial function `oppchoice::OpponentChooses` (`src/core/OpponentChoice.h`), using
    STATIC public card values (`DecisionProvider::OppChoiceCardValue`, which a deck can override). The search's leaf
    evaluator cannot run inside a resolution without breaking lockstep with rollouts; the swap point is
    `g_outcome_value_fn`.
  - `wip/w3-modal`: the real duel opponent SEARCHES its FoF split. Inside other searches the split is a choice node
    admitted by wave, with the static rule as the order and the default.
  - Linessa uses `GrandeurReturnPrediction` (cheapest-to-replay first).
- **Choice:**
  - (a) accept W0 with static values for FoF, Intuition and Gifts, plus a searched split by the real duel opponent;
  - (b) a simpler static rule: the best card alone in one pile;
  - (c) the exact worst case, about 16x the cost.
  - For Linessa and Syphon Mind: accept the provider predictions, or require a search?
- **Default:** (a); the Linessa and Syphon Mind predictions as built.
- **Recommendation:** (a), with a Grandeur override of `OppChoiceCardValue` that values Soul of Innistrad, Linessa and
  Oriss in the graveyard (the research draft shows a static rule misjudges this deck). Accept the Linessa and Syphon
  Mind predictions for now: they are low impact, and outside our own search window.

**X-11. Card deferrals and partials: sign off, or ask for any to be built now (USER-owned; plan Q13, W1-4
handoff-3).** Each item is disclosed in the card's oracle bracket note. "Owner" is the package that would complete it.

| Deck | Card | What is missing | Default / owner |
|---|---|---|---|
| Counterspells | Sublime Epiphany | "counter target activated ability" exists only at Cyclone's cycling site outside exchanges | PROVISIONAL; complete inside W3 exchanges (design §9), elsewhere once activation priority points exist (G1) |
| Crucible / AD | Tormod's Crypt | cannot answer a graveyard trigger (Emrakul shuffle, Snapcaster ETB) | PROVISIONAL; `wip/w3-trig` adds trigger windows; check at integration |
| RLD, Blue Lifegain, AD | Shrine of Burning Rage, Ratchet Bomb, Tormod's Crypt, Aetherflux Reservoir | no duel instant-speed activation (main phase only, like Karakas) | deferred to the own-side opponent-turn family (`wip/w3-off` covers part) |
| Crucible | Thalia and The Gitrog Monster | "opponents' creatures and nonbasic lands enter tapped" not modelled (duel only) | deferred; needs a replacement check at every duel-opponent entry route |
| Atemsis | Atemsis, All-Seeing | non-combat damage does not trigger the reveal; the duel defender does not price the alt-win threat when blocking | disclosed gaps |
| Boros Control | Everybody Lives! | duel opponent-turn cast deferred; player hexproof not yet read by our face-target enumeration | deferred (P3 / WP10) |
| Madness | Violent Eruption | no searched division of damage: everything goes to the face on every route (shared with Fiery Justice); a duel-only gap | deferred; fix in the shared `damage_divided` model |
| Madness | Plargg, Dean of Chaos | the {4}{R} reveal ability is not offered | deferred (P18) |
| Madness | Rings of Brighthearth | copies only the tap+discard family (not Chandra's loyalty abilities, Mind Stone, equip, Plargg's reveal) | deferred (P18) |
| Madness | Jaya Ballard, Plargg, madness | no instant-speed activation or discard in the opponent's turn | W3 |
| Madness | Chandra Ablaze | −7 not offered on a duel board until P5's graveyard-cast route lands | P5 hook |
| Blue Lifegain | Scroll Rack | deferred entirely | P17 |
| Blue Lifegain | The One Ring, Well of Lost Dreams | partial (P17) | P17 |
| Boros Control | Elspeth, Sun's Champion | −7 flying part to W3 | W3 |
| Grandeur | Soul of Innistrad | body only; its activations deferred | P7 |
| Grandeur | Oriss, Samite Guardian | grandeur lock built; its {T} shield deferred | P10 |
| Wizards | Harbinger of the Seas, Vedalken AEthermage (Sliver ETB), Patron Wizard (duel tax) | partial | W1-1 |
| (existing decks) | regeneration sources (P9) | our own-turn main-phase activation, a non-duel control-mode defender's purchase, new duel windows; Dimir House Guard's sacrifice cost (no params) | deferred (P9 commit message: "USER question") |
| AD (via Lattice) | Mycosynth Lattice | the colourless reader is owed | P15 |

- **Default:** every item stays a disclosed PROVISIONAL partial until its owner package lands.
- **Recommendation:** sign off on the table as it stands.
- **Exception, to fix rather than defer:** Violent Eruption's all-to-face division. A fixed division inside the
  search window is a greedy-shaped pick, so it should be searched before the Madness deck is measured in duels.

---

## Duel response architecture (W3; written, uncompiled; these change duel play broadly)

**R-1. The split route for counter wars (W3 U1, plan Q15).**
- **(a)** Keep the exchange in the responder's process. This adds one nested message (`window_x_op`); X's real
  decisions run in Y's process with X's provider, settings and real hand. It is the smallest step to
  `split == inproc` (about 1 week).
- **(b)** Build the S3 wire first: each process holds a model of the other side, and no hand ever crosses. It is
  cleaner, but 2+ weeks, and it blocks R5.
- **Default:** (a) now (built as R4 on `wip/w3-r45` a85cf0510), (b) later as S3.
- **Recommendation:** (a).

**R-2. Your tax-counter prune, once counter wars exist (W3 U2, plan Q14, ledger Q1).**
- **Cards:** Miscalculation ("counter unless its controller pays {2}") and Jwari Disruption ({1}), plus the existing
  creature taxes.
- **Today:** a tax counter is offered only when the payer cannot pay (`OpponentResponses.cpp`, "THE PRUNES"). The I1
  drafts extend this to hand-cast tax counters.
- **Why it is now lossy:** in a counter war it removes a real line at every budget: Miscalculation first to force a
  {2} payment, then Counterspell on the answer the opponent can no longer afford.
- **Default:** the prune stays (it is yours). `wip/w3-r45` kept it as is, and R5's A/B will report the games it costs.
- **Choice:** delete it in R5, making the payment a searched choice node; or keep it.
- **Recommendation:** delete it in R5. You can answer the principle now; the R5 A/B supplies the numbers.

**R-3. OwnerChoose choices as searched exchange nodes (R9b; W3 U3, plan Q16).**
- **Cards:** Brainstorm's put-back, Long-Term Plans, Curator's scry, Cyclone's free cast.
- **The gap:** these are searched at the real resolution, but inside the window scorer's probes they take the
  provider default, even at unlimited budget.
- **Effect of R9b:** it moves Cyclone, Snow and Mill duel play.
- **State:** `wip/w3-r9` built R9b as a separable commit (0beacbd28), default ON.
- **Default in the design:** build it after R5 as a completeness fix, with its own A/B.
- **Recommendation:** ON after R5, validated by its own A/B (a completeness fix, not a lever).

**R-4. Hold-vs-deploy: within-turn anticipation in the predicted reaction (hold Q1, plan Q17).**
- **The approximation:** in each hidden-hand sample, our predicted reaction knows the opponent's whole next turn. For
  example, it can pass a 2-drop because a 5-drop follows. The root decision is still an average over the K samples;
  only the within-turn sequencing is optimistic, and it is optimistic for every hold candidate alike.
- **Choice:**
  - (a) accept it as a stated approximation, and report how often a chosen plan passes an event and then counters a
    later one;
  - (b) forbid "pass now, counter later in the same turn" in the prediction. That restricts the prediction, not real
    play, but it is lossy at a large budget.
- **Default:** (a).
- **Recommendation:** (a).

**R-5. Response-aware planning, "play-around" (stack Q1; S7, 4-6 weeks).**
- **What it buys:** EE holds {1} against an untapped Hexcatcher, Mill keeps Counterspell mana up, and every deck baits
  before it commits.
- **What it costs:** a new branching factor in every TurnSolver cast node, in both executor and rollout. The CPU
  effect is unknown until measured.
- **The alternative:** stop at a response-blind plan with real exchanges and re-planning. It is cheaper, but no deck
  ever plays around anything.
- **Default:** S7 not started.
- **Recommendation:** build it after S0-S4 and the hold work, as a measured play change with a per-deck A/B and CPU
  report.

**R-6. The viewer's priority stops for you as the human player (stack Q2).**
- **What `wip/w3-r9` built** (viewer commit 988bd0d9d), MTGO-style:
  - Stops ON: when the opponent puts an object on the stack, at the opponent's declare attackers and declare blockers,
    at the opponent's end step, and at your own upkeep.
  - Everything else auto-passes, including **beginning of combat and your draw step**.
  - Auto-pass whenever you have no legal action.
  - A "hold priority" modifier on your own casts.
- **Engine play is unaffected:** an auto-passed point is your pass.
- **Choice:** keep these stops, or add stops (for example beginning of combat, to respond before attacks).
- **Default:** the stops above.
- **Recommendation:** keep them. Add a stop only if you miss one in play.

**R-7. The non-active side's triggers during the active turn (stack Q3, G8).**
- **(a) A whitelist:** dies and leaves triggers that deal damage or create blockers; tap triggers (Deeproot
  Pilgrimage); ward; "whenever an opponent casts". Every other trigger resolves after the turn, as today.
- **(b) The general route:** ask the other side after every event batch, one round trip per batch in the split.
- **Default:** (a).
- **Recommendation:** (a), measured. Go general only if the census shows misses that matter.

**R-8. The active side's own-object fold (stack Q4).**
- **Choice:** keep "respond to my own spell or trigger" folded away, with named exceptions; or offer it at every
  active-side priority point.
- **The exceptions:** Cyclone's cycling, own-trigger pumps, evoke + Fling shapes. Each has a unit test, and a new card
  with such an interaction must add its exception.
- **Cost of offering it everywhere:** it doubles the active side's priority points for almost no gain.
- **Default:** keep the fold, with the named exceptions.
- **Recommendation:** keep the fold.

**R-9. Off-turn instant removal: restrict it to the same windows as burn? (`wip/w3-off` 5bb361763)**
- **The restriction:** the removal window rule mirrors burn's window restriction, which you accepted. For removal (Go
  for the Throat, Abrupt Decay, Swords and similar) it is a NEW lossy narrowing.
- **Default:** ship it as a default-OFF lever, with all targets offered in every window.
- **Choice:** (a) extend your burn-window ruling to removal; (b) keep it OFF until a duel A/B.
- **Recommendation:** (b).

**R-10. Regeneration in the duel: the "never a second shield on one creature" prune (`wip/ctl-p9`,
`OpponentResponses.cpp` ~1221).**
- **The prune:** with one shield up, a second is never offered.
- **When it is lossy:** only when two destructions of the same creature resolve without a priority window between them
  (for example two destroy effects on one resolution, or a double removal stacked above our only window).
- **State:** the prune ships ON in `RegenOptions`, with no lever. The other P9 prunes (after blockers: only for a
  blocker that can die; after a cast: only for a threatened creature) are restrictions argued sound in the code.
- **Choice:** agree to it; or make it a default-OFF lever pending data.
- **Recommendation:** agree. With the W3 exchange giving us a window after each resolution, the lossy case is very
  rare.

---

**R-8. W3-X's provider defaults (`wip/w3-x` 30088b93c; written, syntax-checked, not yet built).** Two are new
restrictions, so they ship **default OFF behind an EnvOn flag** (or become an ORDER) until a duel A/B is in; the
adoption question comes back to you with numbers then. Nothing to answer now.
- Convoke / improvise during combat: only non-creature bodies pay (tapping a creature removes a blocker). Restriction.
- Frantic Search right after an opponent's cast: offered only while a counter is in hand. Restriction.
- Not restrictions (default ON): the opponent X-draw "library + 1" kill option beside the goldfish's lethal X (adds an
  option with duel timing); Sprout Swarm's buyback loop offered as one object beside the single casts.

**R-9. W3-CC's defaults (`wip/w3-cc` 323e575f5; syntax-checked).** Information only:
- A human choosing what to exchange (Confusion) gets the generic `duel_res_choice` frame until a dedicated one exists.
- Existing steals (Archmage's Charm, Kiora, Bolas, Captivating Vampire, Expropriate) now play differently in duels; this
  is a play change validated by the E44 duel A/B. (W3-CC Q1, the DefenderLeaf exchange scoring, is in the Top 10.)

## Duel small set (EE, Stompy, Merfolk, Cyclone, Midrange Burn); levers on `wip/duel-stage3-stack` a7036f467

**D-1. `MTG_DUEL_LIFE_TIE` default (EE against life-pressure opponents).**
- **What it does:** an order-only tie-break. When two lines tie on win turn and leaf grade, it prefers the one that
  keeps more of our life. Nothing is removed.
- **Default:** OFF (`HeuristicArm.h:1166`).
- **Evidence:** WP-L A/B, 300 jobs, 25 paired deals per opponent, EE in seat A. TIE 51/100 vs OFF 51/100: 0 pp, 95%
  CI [−5.57, +5.57]; flips 4/4; CPU 0.97x.
- **Caveat:** it ran against the retired agent-built Burn deck, not Midrange Burn, on a pre-integration binary.
- **Recommendation:** ON. It costs nothing, removes nothing, and matches your Q3 ruling that the life term is a
  mitigation. A re-check against Midrange Burn on the final tip is owed either way.

**D-2. `MTG_DUEL_HEX_TAX_ORDER` default (EE vs Merfolk; Vodalian Hexcatcher).**
- **What it does:** a plan that taps out into a visible Hexcatcher (no {1} left for its tax) is tried after its
  peers. It is an order only.
- **Default:** OFF (`HeuristicArm.h:1180`).
- **Evidence:** WP-A pooled A/B, 535 of 535 jobs.
  - Merfolk, 40 deals: EE 19 vs 18 wins, +2.5 pp for EE, CI [−2.4, +7.4]; 38/40 games identical; flips 1:0; CPU
    1.09x.
  - The other matchups: 5/5 byte-identical each.
  - Note: an older checkpoint credited the +2.5 pp to Merfolk; it is EE's gain.
- **Recommendation:** ON. It is the opponent-side pricing your 12-22 Hexcatcher-threat ruling asked for, and it is
  cheap.

**D-3. `MTG_DUEL_WAVE_LOOP_HOLD` default (opponents attacking into EE's live Parallax Wave + Opalescence loop).**
- **What it does:** an attacker the loop can target stays home; creatures with attack-trigger value still attack.
- **Default:** OFF (`HeuristicArm.h:1181`).
- **Evidence:** same A/B, 40 deals per matchup.
  - Merfolk: EE 15 vs 18, −7.5 pp for EE, CI [−15.8, +0.8].
  - Stompy 20 vs 21; Cyclone 23 vs 24; Midrange Burn 6 vs 6.
  - All 7 flips go toward the opponent (p ≈ 0.016): the opponents play better with it.
  - CPU: Merfolk 1.08x, Stompy 1.25x, **Cyclone 2.95x**. Cyclone's side B costs 10-17x even on byte-identical games
    (deal 09: 8.73M vs 0.68M ms), an unexplained performance defect.
- **Choice:** ON (a stronger, more honest opponent) or OFF.
- **Recommendation:** approve the rule in principle, as with MER4. Keep it OFF until the Cyclone CPU cost is
  root-caused, then switch it ON.

**D-4. Terastodon menu ceiling (Stompy; `MTG_DUEL_TERA_MENU_CAP`).**
- **Choice:** keep 8, or lower it to 6, 4, 3 or 2. A lower cap is a lossy prune at every budget, so it needs your
  agreement.
- **Default:** 8. The state-dependent filter already gives 1 option on a weak board and at most 2 on a board with two
  marginal Plains.
- **Evidence:** matched trial at head 500583301, 20 games (one per ordered pairing), caps 2/3/4/6/8
  (`build/scratch/duel/tera_small_500/lower_comparison.md`).
  - 0 winner changes and 0 state-digest changes vs cap 8.
  - Work units within 0.07%.
  - Focused-fixture menu sizes (min/median/max): cap 2 → 1/1.5/2; cap 4 → 1/4/4; cap 6 → 1/5/6; cap 8 → 1/5/8.
  - Power is weak: only about 6 of the 20 games reach Terastodon. An 18-game held-out Terastodon set is frozen but
    not run (`heldout_prior_tera.json`).
- **Recommendation:** cap 4, confirmed by the held-out set on the final tip. It is the smallest ceiling that keeps one
  option per opposing-target count (0/1/2/3) on a contested board, and it fits your "very small list" direction.

**D-5. Ghalta, Stampede Tyrant (Stompy): "put any number of creature cards from your hand onto the battlefield".**
- **Background:** your 2026-09-17 ruling, "put all is correct in this environment". The card note says that ruling
  lapses once a sweeper-capable opponent exists.
- **Current shape** (`a7036f467`; commits `ce6ccda9a`, `de511f004`, `bb0116d26`, `c0d2ff679`):
  - Put-all is the default.
  - Bounded, name-folded hold-back subsets are searched only against sweeper-capable opponents.
  - This carries through hard casts, Natural Order, Turntimber Symbiosis and Call of the Wild.
- **Options:**
  - (a) keep it as it is;
  - (b) also search hold-back against spot removal, burn, or EE's Wave;
  - (c) additionally give the human a free subset chooser in the viewer.
- **Evidence:** sweep-1 flag F8 (put-all still used against Midrange Burn). No A/B.
- **Recommendation:** (a) for the engine, since only a sweeper punishes a free deploy, plus (c) for human play if it is
  missing. The Ghalta Phantasmal Image copy face is also not offered yet.

**D-6. `MTG_DUEL_ATTACK_HOLD` default (searched hold-back of would-attack creatures that could block next turn).**
- **What it does:** on a duel side, the plan enumerator also SEARCHES keeping home each would-attack creature that
  could block one of the defender's creatures next turn. It only adds branches, budget-staged after every base plan,
  with interchangeable attackers folded by count. It replaces your standing attack exemption inside the window
  (sweep-1 flag 17).
- **Default:** OFF (`HeuristicArm.h`).
- **Evidence:** the final census on `a7036f467`, 2026-12-25. 200 paired deals: 20 ordered pairings x 10 deals, both
  sides flagged.
  - 9 of 200 results flip.
  - Per-deck wins out of 80, base -> AH: EE 19 -> 19, Stompy 60 -> 59, Merfolk 57 -> 57, Cyclone 12 -> 13,
    MBurn 52 -> 52.
  - Average game length is unchanged (within 0.3 rounds per pairing).
  - CPU per game is 1.17x (mean 557 s vs 474 s; both sides, both seats).
- **Reading:** neutral on outcome, 17% more work.
- **Options:** (a) keep OFF; (b) adopt, since it closes an in-window attack shortcut (a completeness gain), and pay
  the 17%.
- **Recommendation:** (b) on completeness grounds, because the no-greedy rule favours searching over the exemption.
  But the exemption is yours, so it is your call. Data: `build/scratch/duel/stage3_stack/arms.py`.
- **ANSWERED (USER 2026-12-26):** "I think we want a search for this pretty much regardless. Then the question is just how
  much we prune this. Obviously attacking in all situations with all creatures is a terrible idea in 1v1, but there
  likely are a number of cases where we can determine \"just attack\" or \"just hold\" is the right move and we should
  prune those." -> default ON; prune design agent (wip/duel-ahprune).

**D-7. `MTG_DUEL_DEATH_RANK` default (a valuation: among no-win lines, alive at the horizon > dies later > dies
earlier).**
- **What it does:** a duel side's rollout that dies on the projected opponent's turn publishes a death-turn score
  instead of "invalid". So among no-win root candidates, a line still alive ranks above one that dies, and a later
  death above an earlier one.
- **Default:** OFF.
- **Evidence:** the same census, 200 paired deals.
  - 2 of 200 results flip.
  - Per-deck wins, base -> DR: EE 19 -> 19, Stompy 60 -> 60, Merfolk 57 -> 57, Cyclone 12 -> 13, MBurn 52 -> 51.
  - CPU 1.00x.
- **Reading:** neutral and free. It mainly changes which losing line is chosen, which wins/losses cannot see.
- **Recommendation:** adopt (ON). It makes the no-win choice meaningful (survive longest) at no measured cost.
- **ANSWERED (USER 2026-12-26):** "Yes, staying on seems to make sense here. We should try to survive as long as possible.
  Though I would look at why this made things worse in a game." -> ON; root-cause MBurnvMerfolk#09 and CyclonevMerfolk#05
  (wip/duel-deathrank).

---

**D-8. Viewer classification of Apex Altisaur's fight parameters (Stompy Surprise; viewer decision audit).**
- **What:** `audit_viewer_decisions.py` (no-sweep, all 68 decks) flags Apex Altisaur's `etb_fight_up_to_one_opp_creature`
  and `enrage_fight_up_to_one_opp_creature` as unclassified choice parameters. They came in with the duel stage-3
  snapshot cc8028ea2. (36 other decks fail the same check on feature/control-mode too: pre-existing.)
- **Choice:** classify both as a **target** decision, like `etb_modal_fight_opp_creature` (the choice includes "none",
  since the fight is "up to one"), or something else.
- **Default:** propose "target"; the manifest stays unchanged until you OK it (the script requires your OK).
- **ANSWERED (USER 2026-12-26):** "Yes, it is like a target decision." Classify both as target (next integrator).

## Appendix A: already answered (excluded; cited)

- **Wizards / Archmage of Echoes legend rule (2026-12-24):** keep the card, as a Wizards provider prune; the engine
  still offers both (`logs/control-decks/USER-RULINGS.md`).
- **Duel 12-22 Q1-Q15, all answered** (`docs/design/duel-open-questions-2026-12-22.md`):
  - Q1: EE cast order adopted; DPE approved.
  - Q2: DUEL-FETCH replaced by the colour NEED-vs-DANGER design.
  - Q3: score by win %.
  - Q4: E1 ON with the Wave/Opalescence amendments.
  - Q5: MER4 ON, plus colour-disruption land hate.
  - Q6: EE land-drop prune P1 ON.
  - Q7: the K A/B approved (12-24: fine to pause or kill).
  - Q8: B1 closed.
  - Q9: Merfolk order M1-M3, with instant-speed windows.
  - Q10: Cyclone C1-C4; Curator/Street Wraith prune built as an OFF lever and measured.
  - Q11: `MTG_STOMPY_NO_TARGET_RANK` ON.
  - Q12: `MTG_DUEL_CYCLE_NEEDS_REPLACER` ON.
  - Q13: all four Deluge levers ON.
  - Q14: `MTG_NCK_VALUE_TIE` ON if its A/B is clean.
  - Q15: Cyclone is not instant-heavy; the hold-Remand line stands.
- **12-22 ~21:08:** the Terastodon Elephant-worth prune is the default-ON provider rule.
- **12-24:** EE attacks with the animated Parallax Wave every turn, unless the opponent has a hexproof creature or a
  punisher.
- **12-18 to 12-20:**
  - Never destroy our own O-Ring or Wave.
  - Threat tiers drafted by the agent; opponent rules approved deck by deck; ST3 adopted; MER3 OFF.
  - K stays 8.
  - Land-drop P2 dropped.
- **12-11 to 12-13:**
  - No hand reads; duels are non-clairvoyant about each side's own library.
  - Always-sweep vs creatures.
  - The two-stage window.
  - The opponent models EE's defence.
  - The Wave model ON.
- **2026-12-22, prune rule:** a prune may remove lines if the data shows it is safe and you agree. Every
  "agree to this prune?" item above is asked under that rule.
- **2026-12-25:** never wait on Windows CI; it is a notification only.

## Appendix B: deferred by you (not open)

- **EE duel keep policy, duel keep tables, and the last-Wave/Opalescence bottomer** (12-11 ~23:00): *"We can leave
  this for now… The keep will be based on the play once we've generated a profile."* SW-3 asks only whether Swamps
  waits under the same deferral.
- **Galadriel hold rule:** future (12-20).
- **Ensnaring Bridge:** owed when your Bridge deck arrives (12-20).

## Appendix C: not questions (for information)

**Decided by a standing rule or a parent ruling, applied at integration.**
- **Sound folds, ON:**
  - Squee's upkeep "may"; Chandra Ablaze −7 "cast all" in goldfish; Atemsis reveal decline.
  - Self-targeted Orim's Chant and self-targeted Oriss grandeur (the opponent target is never worse).
  - The Aether Channeler goldfish bounce restriction (engine-side; not applied in the duel).
- **Searched, not questions:** the Scepter imprint set (all names + decline); Commit's goldfish self-target; new decks'
  cycling (Atemsis / Lórien Revealed, under the no-greedy rule).
- **Caps that become budget prices, inert at unlimited** (the completeness rule):
  - the Naban + Archmage 128 fan cap (done, ecec15e70);
  - the Well of Lost Dreams X menu cap;
  - `kDothPinMaxOrd` (removed by P17).
  - Curse of Misfortunes gets a "find nothing" option.
- **No-greedy picks found by integrators, to be searched before landing** (not questions):
  - Monument to Endurance's mode at the cleanup discard. `wip/ctl-p18` lists it as "USER Q2", but the parent's
    integrator note, under the no-greedy rule, says search it, or prove it beyond the horizon.
  - Chandra −2's second madness trigger.
  - P1b's second combat destroy trigger, and destroy not fanned on plans carrying a Harbinger dig or proliferate.
  - Unpinned modal casts (closed by P5).
  - E32 (Kitesail Larcenist Vial put) and E5b (Vial put in a duel window).
  - Linessa's self-target is a completeness gap to close.
- **"Offer always" defaults under the completeness rule:**
  - CS-5's draw-the-opponent modes (the restriction is a lever).
  - Off-turn removal targets (R-9).
  - The ward "pay whenever able" fold: sound only for sides with no cast-matters effect (prowess, storm, magecraft,
    Archmage copy); elsewhere pay/decline is searched.
- **Approved orders default ON:** the batches disagree on the lever default (B: you set it; C: ON after approval; D:
  OFF until approval). Approval is your decision, and an approved order is adopted.
- **Shared positions are split per your 12-20 rule:** Boros Charm's two modes, and Plargg/Augusta.
- **Provider misrouting** (Humility → EE, RCS/Crucible/Boros → Anti-Lifegain, Pinger → Creature Burn) is a defect
  being fixed on `wip/ctl-routing`. Each new deck gets its own provider.

**Overtaken by events.**
- **Plan Q3 (build out-of-combat regeneration now?):** built on `wip/ctl-p9`. The Dawn Charm deferral alternative is
  moot.
- **Plan Q18 (H0-H4 before S1/S2):** H0-H4 are written on `wip/w3-hold`; S1 trigger windows came with `wip/w3-r3` and
  `wip/w3-trig`.
- **Plan Q19 (active-side priority in its own combat):** `wip/w3-off` built the own-combat after-blockers menu (Abrupt
  Decay, Maze of Ith); the split route is a recorded gap.
- **D4 per-decider pricing:** wired ON in R5 (`wip/w3-r45`).

**Soundness disagreements to resolve with data (they become questions only if they prove lossy).**
- **Jokulhaups "float all-or-none":** the plan calls it a sound fold, ON. The research draft says it is lossy in the
  duel (it never offers "float exactly what the post-wipe casts need" while keeping mana up against a counter).
  `wip/ctl-p2` shipped it as sound. Check it in the duel A/B for countered-Jokulhaups games.
- **Pack Hunt P3 ("always take the maximum count"):** the plan says default-OFF prune; `wip/ctl-w1-3` built it as a
  sound fold. The removed lines look clairvoyant-only (thinning the library for later draws), which your 10-13 ruling
  says are not regressions.
- **Ratchet Bomb's end-step-only tick:** claimed sound in `wip/w3-off`; to check.

**Proposed prunes: not questions until data exists.** Each is default OFF, and needs a held-out A/B plus a d8 b0 / DPE
check before it is put to you:
- goldfish NeverCast for Wrath of God, Day of Judgment, Jokulhaups and Farewell; Farewell P1;
- Consuming Corruption own-target / NeverCast;
- Ob Nixilis −3 own targets;
- Teferi: Atemsis flash only at AfterAttackers / EndStep;
- Treasure Cruise / delve lands-first;
- Silundi Vision: not offering "decline" in the duel;
- Sublime Epiphany P1 and P2;
- Pack Hunt P2;
- Gifts Ungiven size-0 (not pruned; admitted in a late wave);
- Cryptic Command own-basic bounce;
- Crucible "replay a fetch only if a drop remains";
- Jaya Ballard target / discard narrowing;
- Linessa own-creature targets;
- the Everybody Lives! cast restriction;
- the reverted Goblin Sharpshooter self-target engine prune (the self-ping death-untap is one ping for one ping and a
  lost body; reverted to keep the line; a provider prune candidate).
- **Order-only review lists** (they ride with the cast-order approvals): Witch's Cottage Korlash > Nightmare > decline;
  the Counterspells base order in `mystic-sanctuary.json`.

**Still being measured, or unbuilt (status).**
- The `MTG_NCK_VALUE_TIE` A/B (never ran; needs a requeue).
- The K 8/12/16 A/B (resumed 2026-12-25 17:34 at 424/600).
- Horizon stage 2 (206/312; resume #3 queued behind the K A/B, 26 GB cap).
- The Terastodon r6 A/B (requeue).
- NEED-vs-DANGER weight; H4-H9 proposals; `MTG_DUEL_SAC_VALUE_ORDER`.
- The W3 hold levers `MTG_DUEL_HOLD_PAY`, `MTG_DUEL_HOLD_PLAYOUT`, `MTG_DUEL_HOLD_WINDOW_EOT` and
  `MTG_DUEL_HOLD_REACT_UNITS` (uncompiled). The H4 deck hold ORDERS (Merfolk deploy-first, instant-heavy hold-first)
  are yours once H4 is built.
- The E7 attribution run (`post2.sh`).
- The fetched-shock / pain-pay "ON" arm measured −3 pp, flips +1/−4. Those are completeness items, default ON; the
  flips are being root-caused.
- `MTG_DUEL_PW_LEAF` stays OFF (your call); no new data.

**Information.**
- The own-target prune (your 2026-11-29 S13 ruling) removes Smash's "destroy my own Coated land to draw" line and makes
  Wear Away dead in goldfish.
- Porphyry Nodes follows the Oracle text.
- Ob Nixilis's −8 is the first emblem given to an opponent.
- Sweep 2 (`logs/duel/claude-play-sweep-2/SUMMARY.md`: EE 2-2, Merfolk 3-1, Stompy 2-2, Cyclone 0-4, Midrange Burn
  4-0):
  - Its engine misplays are settled by existing rulings or fixed on the stack.
  - Cyclone discarding Remand at cleanup looks inconsistent with the Q15 hold-Remand line; being looked at.
- **Unverified older duel items:** `duel-provider.md` B.5 (12-06) Q3 (the EE duel tutor list: O-Ring / a second Wave)
  and Q7 (opponents' value sidecars in the duel leaf) were never answered explicitly. They appear in no later question
  list and are probably superseded; say if either still matters to you.
