# Duel threat tiers and goldfish-heuristic audit: DRAFT for USER review (2026-12-19)

Status: **DRAFT ONLY.** No engine code was changed, nothing was run, nothing is committed. Card facts come from
`src/cards/data/cards.json` (oracle text and parameters) only. Decklists come from `decks/<Deck>/<Deck>.cod`. The
design this builds on is `docs/design/duel-heuristic-prunes.md` (items 1-4 and Q1-Q3, the copy in
`build/scratch/duel/dvfix_wt`). The opponent set and results come from `logs/duel/k16-extension/report419.txt`.

## 0. Conventions used in every section

**Tiers** are declared by the deck that OWNS the permanents (design item 1). One declaration serves every deck that
faces it. **T0** = answer now if anything can reach it. **T1** = the key threats. **T2** = real value. **T3** = filler.
Anything untagged falls through to the generic `DuelBase::RemovalValue` (nonland, then mana value, then untapped).

**Copy tags** (design item 2): **RED** = REDUNDANT (one copy does the job; the duplicate and coverage rules apply);
**ADD** = ADDITIVE (each copy adds value; no duplicate discount).

**Conditions** must be cheap state reads and use public information only: the battlefield, graveyards, exile, fade
and +1/+1 counters, life totals, hand SIZE, our own hand, and the printed decklist minus the cards already seen
(`OpponentProfile::decklist`). No condition reads the opponent's hidden hand.

**Reachability is the consumer's job, not the tier's.** Protection, hexproof, shroud, indestructible and type limits
decide legality. The tier only orders what is legal. Where a fact about reach changes the advice, I note it.

**Consumers of a tier list** (where the ORDER lands):
* `DuelBase::OpponentTargetOrder` and `BestOpposing`, the searched targets of an opposing ETB removal (O-Ring,
  Skyclave Apparition, Terastodon's ETB, the Ulamog cast triggers) and the unpinned pick beyond the horizon.
* EE's Force of Vigor set menu (`DestroyUpToArtEnchTargetOptions`) and its Parallax Wave menus (the WP10b response
  windows; the end-step sweep when counters are fewer than creatures).
* The opponents' targeted spells (Swords to Plowshares, Unexpectedly Absent, Fiery Justice, Apex Altisaur's fight).
* Design item 3b: counter choices (Hexcatcher, Mausoleum Wanderer, Remand, Counterspell, Drown in the Loch, Sink into
  Stupor), Mill's Surgical Extraction, and our own sacrifice choices (annihilator), which read our own tier REVERSED.

**Rule labels.** Every rule is **ORDER** or **PRUNE**. A PRUNE that is a sound dominance or identity fold says
"(sound fold)": by CLAUDE.md ("collapse wasted search") it needs validation, not a quality A/B. Every other PRUNE
needs data and, eventually, USER approval (USER Q3, 2026-12-19). **CHEAP** = it can be tested directly. **EXPENSIVE** =
the draft needs USER approval before any testing.

**Cost calibration** (measured from `build/scratch/duel/k16_extension/batch.err`, K8 arm, 15 deals per opponent,
core-seconds per deal, both sides): Stompy 414, Anti-Lifegain 765, Merfolk 773, Spirits 1,010, Cyclone 1,749,
Mill 1,790, Critter Lifegain 3,174. So 100 paired deals (200 games) cost about 23 core-h (Stompy) to 176 core-h
(Critter Lifegain).

**Test shape for every rule:** paired deals: the same seeds, EE at K8, the opponent at K8, only the rule differs.
1. A **fire census** first, on about 20 deals: how often the rule changes the option set or its order.
2. Then the A/B, sized from the census. Only deals where the rule fires can flip.
3. Root-cause every flip at d8 b0, per the adoption bar.

At 20 deals per opponent the K8-vs-K16 report's 95% intervals were about +/-14 to 20 pp, so 100 or more paired deals
are the floor for a one-matchup claim.

---

## 1. Enchanted Evening (the protagonist): its OWN tier list

This is what an opponent should hit first. It matters because the opponents' targeted removal, counters and Surgical
Extraction all consume it. EE's results at K8 (wins of 20) against the drafted opponents: Merfolk 3, Stompy 5,
Anti-Lifegain 5, Critter Lifegain 8, Spirits 9, Cyclone 16.

**Two card facts dominate EE's list:**
* **Sterling Grove:** "Other enchantments you control have shroud." Under Enchanted Evening every EE permanent is an
  enchantment, so while EE controls one Grove, the Grove is EE's ONLY targetable permanent. Two Groves shroud each
  other, so nothing of EE's is targetable. Grove's sacrifice ({1}: tutor an enchantment to the top) can also answer a
  targeted spell in response.
* **Opalescence** animates only OTHER non-Aura enchantments. One Opalescence is not a creature, so creature-only
  removal (Swords, Fatal Push, Drown in the Loch, burn, Apex Altisaur) cannot touch it. The Wave (4/4) and Enchanted
  Evening (5/5) can be hit.

| Tier | Card | Tag | Condition (state read) | Why (cards.json) |
|---|---|---|---|---|
| T0 (cond.) | Sterling Grove, the ONLY one EE controls | RED | Exactly one Grove on EE's battlefield, AND the remover has a second targeted answer it can see (on its battlefield, or its own hand). Lower it when EE has an untapped source for the {1} sacrifice in response. | The shield: removing it exposes every other EE permanent. With no follow-up it is just a Grove, and EE gets a tutor in response. |
| T1 | Opalescence | RED | Highest whenever it pairs with a second piece on board (EE: lands die as 0/0; Wave: the end-step exile loop). | The hub of every lock pairing and of EE's attack force. |
| T1 | Enchanted Evening | RED | Highest with Opalescence also on board, since lands and tokens on both sides then die. | 5/5 under Opalescence; with Opalescence, the land lock. |
| T1 | Parallax Wave | RED | Value goes up with fade counters, AND with each card exiled with it that the REMOVER owns (they return when the Wave leaves). | `DefenderPermanentValue` already uses 8 + 4 per fade counter. |
| T1 (cond.) | Oblivion Ring | - | Worth the tier of the card it holds, to that card's owner. Below T3 when it holds nothing of the remover's. | "When this enchantment leaves the battlefield, return the exiled card." |
| T2 | Enchantress's Presence | ADD | Higher when EE holds 2 or more enchantments in hand (EE's own hand is EE's to read, so this applies only when EE ranks its own permanents). | It draws per enchantment spell, per copy. |
| T2 | Sterling Grove (a second copy, or when shroud is moot) | RED | - | The tutor role. |
| T3 | Wild Growth, Utopia Sprawl | ADD | T2 while EE has 3 or fewer mana sources and its lock pieces (4-5 MV) are uncast. | Mana. Auras are never animated by Opalescence. |
| T3 | Exploration | - | - | An extra land drop. |
| T3 | Nonbasic lands (Temple Garden, Sunpetal Grove; uncracked fetches) | - | Relevant only for land destruction before the lock (White Orchid Phantom). | Temple Garden and Sunpetal Grove are the duals. |

**Spell tiers** (for counters and Surgical; same order): Enchanted Evening, Opalescence, Parallax Wave > Enchantress's
Presence > Calming Verse, Force of Vigor > Idyllic Tutor, Oblivion Ring > Sterling Grove > mana Auras > Exploration.
A lock piece EE already has on the battlefield is worth less to counter or extract (marginal value, design item 3b).

### EE rules

* **E1. ORDER: declare the tiers above.** Generalise `IsLockOrComboPiece` and `DefenderPermanentValue` into one
  `ThreatTier(state, perm)` on EE's duel class. That is the existing Opal/EE 30, Presence 18, Grove 18, Wave 8+4f,
  plus the conditional Grove-shield and O-Ring/Wave linked-card terms. The opponents read it through `DuelBase`
  (design item 1).
* **E2. ORDER: annihilator sacrifices take EE's tier reversed.** Emrakul has annihilator 6; Ulamog, the Infinite Gyre
  has annihilator 4. This is EE's own choice. I did not find which hook makes it today, and it should be checked
  before building.
* **E3. PRUNE (adjust a goldfish prune; a widening, not a narrowing): lift "no second Sterling Grove"** (audit row 6)
  when the opponent profile shows targeted removal. CHEAP: EE vs Spirits, Critter Lifegain and Anti-Lifegain, 60
  paired deals each after the census. Needs a new profile bit ("targeted removal of nonland permanents"). Today's
  `exile_removal` would miss Swords-style destroy and Sink into Stupor.

### EE goldfish-heuristic audit

| # | Heuristic (hook / lever) | Goldfish effect | Duel verdict | Detail |
|---|---|---|---|---|
| 1 | Calming Verse KEEP withdrawn with no opposing enchantment (`CalmingVerseVariants`) | sound fold | AS-IS | It reads the board. In a duel opposing enchantments exist (every permanent under EE), and the fold stops firing by itself. |
| 2 | Calming Verse SWEEP-SELF never offered (USER rule) | prune | AS-IS | Destroying our own Wave or O-Ring returns the OPPONENT's exiled cards. That is worse in a duel, not better. |
| 3 | Force of Vigor empty set withdrawn | sound fold | AS-IS | - |
| 4 | Force of Vigor never targets our own permanents (USER S13) | prune | AS-IS | One duel edge: a Wave holding our OWN saved permanents returns them when it fades anyway, so the edge is empty. |
| 5 | Wave + Opalescence end-step sweep (`WaveOpalSweepRule`, `DuelAlwaysSweepsCreatures`) | USER rule | AS-IS, plus an ORDER | When the counters are fewer than the opposing creatures (no self-exile loop), spend them in the opponent's tier order, not battlefield order. |
| 6 | Grove prune (A): no plan puts a second Grove onto the battlefield (`PlanListAdmit`) | prune | ADJUST (E3) | Goldfish premise: the second Grove adds nothing. In a duel, two Groves shroud each other and so make EE's whole board untargetable. |
| 7 | Tutor prune (B): missing lock pieces, then one mana Aura, then Presence (`TutorCandidates`) | prune | ADJUST | The duel tutor arms (`t_ee_tutor`: O-Ring, a second Wave; default 0) gate "ahead" on "opposing power >= 3". Replace that test with "an opposing permanent at T0/T1 in its owner's tiers is on the battlefield". Add a second Grove under the E3 condition. |
| 8 | Utopia Sprawl colour fan {W, G} (`EtbChoiceCandidates`) | sound fold | AS-IS | - |
| 9 | Duel cast-order draft (`t_ee_cast_draft`) | ORDER, ON in duels (USER Q1 2026-12-22 adopted it; "generic" = control arm) | n/a | Not a goldfish rule. |
| 10 | Discard buckets | none built | n/a | `docs/design/enchanted-evening-discard-buckets.md` is a proposal awaiting the USER. Its keep priority matches the tiers above. |
| 11 | Mulligan / keep table (profile) | USER-owned | n/a | Out of scope; mentioned only because the duel keys its own mulligan. |

### Consumers of EE's list on the opponent side (what each opponent hits)

* **Spirits:** Skyclave Apparition: a nonland, nontoken permanent of MV 4 or less, so Enchanted Evening (5) is out of
  reach. Under a Grove the only legal target is the Grove. White Orchid Phantom: a nonbasic land.
* **Critter Lifegain:** Unexpectedly Absent (any nonland permanent); Ajani's 0 (mass).
* **Anti-Lifegain:** Swords to Plowshares. Under an active enabler, the exiled creature's power is DAMAGE to EE, so
  Enchanted Evening (5/5) is both the top tier and the most damage. Fiery Justice; Reverent Silence (mass, timing only).
* **Stompy:** Terastodon ("up to three target NONCREATURE permanents"). Under Opalescence that means Opalescence
  itself, EE's Auras and EE's lands. Each one destroyed gives EE a 3/3 Elephant, so see ST4.
* **Cyclone:** the Ulamog cast triggers (exile two / destroy one) and Remand on EE's spells.
* **Merfolk:** Sink into Stupor; Hexcatcher's tax counter on EE's spells.
* **Mill (not drafted as a section):** `MillProvider::SurgicalTargetCandidates` is an existing ONE-option PRUNE.
  Its tiers: a four-of with one copy exposed, then by MV. Against EE it already lands on four-of lock pieces, with ties
  going to Enchanted Evening (MV 5). **ADJUST (ORDER first):** rank by EE's spell tier, prefer a piece EE does NOT
  already have on the battlefield, and keep the copy count as the tie-break. Widening the one-option pick to two would
  be a PRUNE change, CHEAP to test (Mill vs EE, 60 paired deals).

---

## 2. Unpredictable Cyclone (EE wins 16/20 at K8)

This is the USER's own example. Reach facts:
* **Emrakul, the Aeons Torn** has "protection from spells that are one or more colors". Force of Vigor (a green
  instant) cannot target it. Oblivion Ring's trigger and Parallax Wave's ability are abilities, not spells, so they
  can.
* **Both Ulamogs are indestructible.** Force of Vigor's destroy does nothing to them; only exile (O-Ring, Wave) works.
* A Wave exile is temporary. The Eldrazi returns when the Wave leaves, without its cast trigger but with annihilator.

| Tier | Card | Tag | Condition | Why |
|---|---|---|---|---|
| T0 | Emrakul, the Aeons Torn (on the battlefield) | ADD | Answer before its attack (EE's begin-combat Wave window already exists for Emrakul). | 15/15 flying, annihilator 6. |
| T0 | Ulamog, the Infinite Gyre | ADD | - | 10/10, annihilator 4. |
| T1 | Ulamog, the Ceaseless Hunger | ADD | Below the two above: its attack exiles 20 cards of EE's library, a two-to-three-attack clock. | 10/10 indestructible. |
| T1 (cond.) | Unpredictable Cyclone | RED | T1 while Eldrazi remain in Cyclone's library (6 printed, minus those seen) AND Cyclone's hand size is 1 or more. Coverage (design item 2): with two Cyclones out, full value only if EE's answers cover both. Calming Verse covers all of them; one Force covers two. | The engine: a cycled creature turns into a free Eldrazi cast. |
| T2 | Curator of Mysteries | ADD | - | 4/4 flier; scry on each cycle, which sets up the walk. |
| T3 | Street Wraith, lands (Myriad Landscape) | - | - | 3/4; swampwalk is dead (EE has no Swamps). |

### Cyclone rules
* **CY1. ORDER:** the tiers above, through `CycloneDuel::ThreatTier`. `IsLockOrComboPiece` already names only Cyclone.
* **CY2. PRUNE (sound fold): Force of Vigor sets drop any target its destroy cannot affect** (an indestructible
  permanent). {Ulamog, X} reaches the same state as {X}. This is generic: Heliod, and Voice of the Blessed at 10+
  counters. The one exception is a permanent that cares about being TARGETED (Phantasmal Image's sacrifice); exclude
  those. CHEAP: validation only (identity on the matchups without indestructibles, plus a unit test).
* **CY3. PRUNE: while an Eldrazi is on Cyclone's battlefield, EE's Oblivion Ring targets only Eldrazi.** O-Ring is
  EE's one permanent exile and the Eldrazi are T0. The tempo exception (O-Ring the Cyclone to stop the next Eldrazi
  while a Wave holds this one) is why this needs data. CHEAP but LOW priority: EE already wins 16/20 here, so there
  is little headroom. 60 paired deals.

### Cyclone goldfish-heuristic audit
| # | Heuristic | Goldfish | Duel verdict | Detail |
|---|---|---|---|---|
| 1 | Searched cycle seeds, ORDER only (`SearchedCycleSources`) | order | AS-IS | Self-contained combo play. |
| 2 | Playout dig gate and pick (`ShouldConsiderDig`, `SelectDigSource`) | playout | AS-IS | Beyond the horizon only. |
| 3 | Take-dominance fold (`FreeCastTakeDominated`) | sound fold | AS-IS, CHECK | Its premise counts whether the Ulamogs' mandatory targets "can be the opponent's". Under EE's Grove + Enchanted Evening, EE's only targetable permanent is the Grove (or none, with two Groves). Confirm the count uses LEGAL (non-shrouded) opposing targets, or the fold can force an Ulamog to exile Cyclone's own permanents. |
| 4 | Remand riders: free-cast Ulamog prune (USER Q6), self-Remand MV <= 1, Remand on Remand, inert-only | prunes | AS-IS for self-Remand | In a duel Remand's main job is the opponent's spells. That runs through the WP10d counter menu, not these hooks. Whether to hold {1}{U} up on EE's turn is a new duel decision that no goldfish rule covers. |
| 5 | Scalding Tarn / Myriad / Lounge fetch rules | prunes | AS-IS | The duel's ruled fetch prune (`RuledFetchPrune`) handles life. EE does not pressure life early. |
| 6 | Long-Term Plans rule (a missing Cyclone, else Emrakul) | prune | AS-IS | - |
| 7 | Scored cantrip order, put-back, Ponder, scry pins | order | AS-IS | Self-contained. |
| 8 | Toxic Deluge `goldfish_inert` (never cast) | card gap | INAPPLICABLE premise | Against EE under Opalescence, Deluge is Cyclone's only sweeper (X = 4 or 5 kills the animated board). It stays uncastable until WP13 implements the card. This is a card gap, not a heuristic. Flagged. |
| 9 | Bucketed cleanup discard: second Eldrazi over Remand; Deluge "dead" | USER buckets | ADJUST (proposal) | Against a lock deck (`relies_on_art_ench`), Remand has real value as tempo against the lock pieces. Proposal: Remand's keep need rises vs that bit. USER-owned. |
| 10 | Drafted cast order (default off), Ponder-first (off) | off | n/a | - |
| 11 | `LeafKillOnlyNoM2OptIn` | leaf | CHECK | The goldfish leaf skips main 2. In a duel, holding mana through main 2 for Remand is real; check the leaf does not price that away. |

---

## 3. Merfolk (EE wins 3/20 at K8: EE's worst creature matchup; average round 5.1)

Reach facts:
* Lord of Atlantis and Master of the Pearl Trident grant islandwalk. EE's lands carry no Island type (Temple Garden
  is Forest Plains; Sunpetal Grove has no type), so islandwalk is OFF unless Merfolk makes an EE land an Island.
  Spreading Seas ("Enchanted land is an Island") and a kicked Tide Shaper ("as long as this creature remains") do that.
* Phantasmal Image: any targeting sacrifices it. Since WP6 (`SacrificeTargetedImageCopy` at the Wave, O-Ring and
  Force resolutions) it is gone for good, while a Wave-exiled real lord comes back when the Wave leaves.

| Tier | Card | Tag | Condition | Why |
|---|---|---|---|---|
| T0 (cond.) | Lord of Atlantis, Master of the Pearl Trident | ADD | When EE controls an Island: the whole team is unblockable. | +1/+1 and islandwalk. |
| T0 (cond.) | The Island-maker: Spreading Seas on an EE land; a kicked Tide Shaper | - | When an islandwalk lord is on the battlefield. Seas is a Force of Vigor target; removing either one switches islandwalk off for every lord at once. | The lords' evasion hangs on it. |
| T1 | Lord of Atlantis, Master of the Pearl Trident, Merfolk Mistbinder, Vodalian Hexcatcher | ADD | Hexcatcher is top among them while EE holds noncreature spells (always) and Merfolk has a spare Merfolk to sacrifice. | +1/+1 lords. Hexcatcher also tax-counters every EE spell. |
| T1 tie-break | Phantasmal Image copying a lord | ADD | Prefer it over a real lord for a TEMPORARY exile (the Wave). | Targeting kills it for good. |
| T2 | Aether Vial | RED | T1 at 2+ charge counters (the lords' mana value; the hand itself is hidden, so the counters are the read). | Artifact: a Force of Vigor target. Instant-speed deployment, so lords arrive after EE's sorcery-speed answers. |
| T2 | Silvergill Adept, Kumena's Speaker, Tide Shaper (unkicked), Cosi's Trickster | ADD | - | Bodies the lords pump. |
| T3 | Lands | - | - | - |

### Merfolk rules
* **MER1. ORDER:** the tiers above.
* **MER2. ORDER (the conditional pair):** with an islandwalk lord out and EE controlling an Island, the Island-maker
  and those lords go to T0. This is a cheap read: `LandHasSubtypeNow(Island)` on EE's lands, plus a lord on board.
* **MER3. PRUNE: while any Merfolk lord (or an Image copying one) is on the battlefield, EE's O-Ring and Wave
  activations outside the full sweep target lords, Images-of-lords and the Island-maker only.** CHEAP: Merfolk is the
  cheapest heavy matchup (773 core-s per deal) and EE's worst one. Census on 20 deals, then 100 paired deals, about
  43 core-h.
* **MER4. ORDER (Merfolk's own side; makes the opponent better): islandize-target order** (`KickedIslandizeTargets`,
  Spreading Seas host). Rank first an EE land enchanted by Utopia Sprawl ("Enchant Forest": an Island-only land is
  no longer a legal host, so the Aura should fall off), then EE's dual (its W source). CHECK FIRST that the engine
  drops an Aura whose host loses the Forest type (CR 303.4d / 704.5m). The Sprawl card note covers host selection,
  not loss of type.

### Merfolk goldfish-heuristic audit
| # | Heuristic | Goldfish | Duel verdict | Detail |
|---|---|---|---|---|
| 1 | Spreading Seas blue-mana source rank (`ManaSourceRank`) | order | AS-IS | - |
| 2 | Silvergill first, Image last (`CastOrderRank`, `MTG_MERFOLK_CAST_ORDER`) | order | AS-IS | Image last also lets it see EE's animated bodies as copy targets. |
| 3 | Sink into Stupor spell mode pruned (`OffersSpellBounceTarget`) | prune | ALREADY HANDLED (check) | Goldfish premise ("casts no spells") is false. The WP10d responder menu offers Sink's spell mode in the after-cast window, and a main-phase cast never has an EE spell on the stack. Confirm the hook is not consulted on the WP10d path. |
| 4 | Kicked Tide Shaper: one opposing land, none once an Island exists | prune | ALREADY HANDLED | `MerfolkDuel` restores every land (identity-folded). MER4 adds the order. |
| 5 | Image copies a 2/2 Merfolk lord first (`CopyCreatureCandidates`) | order | AS-IS | Opposing creatures stay searchable behind the lords. |
| 6 | Discard buckets (USER 2026-11-01: one one-drop, three lords/Image, three or four sources) | USER buckets | AS-IS | Nothing in them assumes a passive opponent. |

---

## 4. Spirits (EE wins 9/20 at K8; the matchup K16 lost most on, -20 pp)

Reach facts:
* **Drogskol Captain** gives OTHER Spirits +1/+1 and hexproof. While one Captain is out, every other Spirit (Lingering
  Souls and Millicent tokens included, and a Metallic Mimic naming Spirit) is untargetable by EE. The Captain itself
  is not. Two Captains give each other hexproof, so then no Spirit is targetable.
  **MODEL GAP:** the hexproof grant is NOT modelled on `feature/control-mode` (its cards.json note says "PROVISIONAL
  ... not modelled"). The fix is WIP on `wip/duel-drogskol` (`4ae9c33e1`, not landed). SPI1 means nothing until it
  lands, and today's Spirits duels over-state EE's reach.
* Geist of Saint Traft has hexproof itself.
* Aether Vial is an artifact, not a Spirit: always a Force of Vigor target.

| Tier | Card | Tag | Condition | Why |
|---|---|---|---|---|
| T0 (cond.) | Drogskol Captain, when exactly one is on the battlefield | ADD (pump), RED (shield) | The remover has a follow-up answer for what it exposes (coverage), or the Captain's pump alone is T1-worthy. | Removing it exposes every other Spirit. |
| T1 | Supreme Phantom, Patrician Geist | ADD | - | +1/+1 lords (Patrician: flashback discount too). |
| T1 | Millicent, Restless Revenant | - | - | 4/4 flier, token engine. Owner's own value list puts it first (`SpiritsThreatValue` 900). |
| T1 (cond.) | Spirit of the Labyrinth | - | T1 when EE controls Enchantress's Presence (or two or more): each player draws at most one card per turn. | It shuts off Presence's draws (`each_player_draw_cap_per_turn`). |
| T1 (cond.) | Mausoleum Wanderer | - | T1 when EE holds Force of Vigor, Calming Verse or Idyllic Tutor (EE's own hand) and Wanderer's power exceeds EE's spare mana. | Sacrifice: counter an instant or sorcery unless its controller pays X = its power. |
| T2 | Aether Vial | RED | - | A Force target; instant-speed Spirits. |
| T2 | Shacklegeist, White Orchid Phantom, Usher of the Fallen, Metallic Mimic | ADD | - | Bodies; Shacklegeist taps EE's attacker or blocker. |
| T3 | Skyclave Apparition (after its ETB) | - | - | Removing it gives EE an X/X Illusion token, not the exiled card back. Low value to remove. |
| T3 | Lingering Souls tokens | ADD | They die as 0/0 under Enchanted Evening + Opalescence. | - |
| untargetable | Geist of Saint Traft | - | - | Hexproof. |

### Spirits rules
* **SPI1. ORDER:** a single Captain goes to T0. Depends on the `wip/duel-drogskol` landing.
* **SPI2. ORDER:** the Labyrinth and Wanderer conditional lifts.
* **SPI3. PRUNE (Spirits' side): Skyclave Apparition's ETB never takes a T3 EE target (an Aura, Exploration) while a
  T1/T2 EE permanent is legal** (Opalescence, Parallax Wave, Presence, O-Ring; under a Grove, only the Grove is
  legal anyway). CHEAP: Spirits vs EE, 60 paired deals (about 34 core-h). It changes the opponent's play, so it is
  judged by EE's loss rate.
* **SPI4. PRUNE: EE's O-Ring takes the lone Captain while one is targetable and its pump or shield is live.** CHEAP
  but blocked on the Drogskol model fix.

### Spirits goldfish-heuristic audit
| # | Heuristic | Goldfish | Duel verdict | Detail |
|---|---|---|---|---|
| 1 | W/U/B Strand fetch rule, width kept (`FetchCandidates`, `OnPlayFetchWidth`) | prune | AS-IS | - |
| 2 | White Orchid Phantom on our own nonbasic only while a basic is left | sound prune | AS-IS | Its opposing use (EE's Temple Garden, Sunpetal Grove) is the real duel target. Check it is offered. |
| 3 | Lord value for the greedy chooser (`ComboCardValue`, `MTG_SPIRITS_LORD_VALUE`) | playout | AS-IS | It is also the owner-side seed for these tiers. |
| 4 | USER cast order (Vial first ... Skyclave late) | USER order | ADJUST (proposal) | Against `relies_on_art_ench`, Skyclave is Spirits' only answer to Opalescence and the Wave. Its rank should rise while a T1/T2 EE target is legal. USER-owned. |
| 5 | USER discard buckets: Skyclave is the FIRST threat shed (`SpiritsThreatValue` 600) | USER buckets | ADJUST (proposal) | Same reason: keep one Skyclave against that bit. USER-owned. |
| 6 | Boast-only post-combat main | prune | ALREADY HANDLED | `SpiritsDuel` R2-60 opens the full menu in a real duel. |
| 7 | Fetch hold declined (USER Q4) | prune | AS-IS | - |
| 8 | Scarce-colour line hold | order | AS-IS | - |

---

## 5. Critter Lifegain (EE wins 8/20 at K8; the most expensive matchup, 3,174 core-s per deal)

Reach facts:
* Heliod, Sun-Crowned is indestructible: exile only (O-Ring, Wave).
* Voice of the Blessed becomes indestructible at ten counters.
* Ajani, Strength of the Pride's 0 ("at least 15 life more than your starting life total": exile Ajani and each
  artifact and creature your opponents control) exiles EE's whole animated board.

| Tier | Card | Tag | Condition | Why |
|---|---|---|---|---|
| T0 (cond.) | Ajani, Strength of the Pride | - | CL's life >= 34, or life + (its creature count + 1) >= 35 (the +1 next turn reaches the 0). | The 0 is a one-sided wipe of EE's animated board. |
| T1 | Archangel of Thune | ADD | - | Flying lifelink; each life-gain event pumps the whole team. |
| T1 (cond.) | Serra Ascendant | ADD | CL's life >= 30 (it is a 6/6 flier with lifelink), or >= 27 with a watcher out. | - |
| T1 (cond.) | Heliod, Sun-Crowned | RED (legend) | T1 when CL has 2 or more creatures and {1}{W} open. Exile only. | Lifelink grant; a counter per gain. |
| T1 (cond.) | Ranger-Captain of Eos | - | PHASE: high in a window on CL's turn (then its sacrifice only locks CL's own turn). Low on EE's own turn: CL sacrifices it in response, and EE (all noncreature spells) is locked for the rest of that turn. | "Your opponents can't cast noncreature spells this turn." |
| T2 | Voice of the Blessed | ADD | T1 at 7-9 counters, before indestructible at 10 (while destroy still works). | - |
| T2 | Ajani's Pridemate, Ocelot Pride, Daxos | ADD | Ocelot Pride T1 when CL controls 9+ permanents (the city's blessing doubles its tokens). | - |
| T3 | Soul Warden, Soul's Attendant, Auriok Champion | ADD | T2 while a T1 payoff (Thune, Pridemate, Voice) is on board. | The gain engine. |

### Critter Lifegain rules
* **CL1. ORDER:** the tiers above.
* **CL2. ORDER (phase):** Ranger-Captain's tier is window-dependent, the same shape as the USER's Striking Sliver
  example.
* **CL3. PRUNE (sound fold):** CY2's indestructible fold covers Heliod and Voice at 10+.
* Unexpectedly Absent is CL's consumer of EE's list (E1). No new prune proposed: CL's matchup is the most expensive to
  test, so any CL prune is EXPENSIVE by cost.

### Critter Lifegain goldfish-heuristic audit
| # | Heuristic | Goldfish | Duel verdict | Detail |
|---|---|---|---|---|
| 1 | Legend keep: most loyalty (`LegendKeepIndex`) | order | AS-IS | - |
| 2 | USER discard buckets: MANA / ENABLERS / CREATURES | USER buckets | ADJUST (proposal) | Unexpectedly Absent sits in "the rest", but it is the deck's only answer to Opalescence, the Wave and Enchanted Evening. Keep one against `relies_on_art_ench`. USER-owned. |
| 3 | Cast Ajani + activate same turn | widening | AS-IS | - |
| 4 | USER total cast order, with the flip; Unexpectedly Absent last | USER order | AS-IS | UA's timing in a duel is the response-window question (its duel class casts it main-phase only). That is not an order change. |
| 5 | Single-main deck: every cast is main 1 (`MainPhaseOverride`) | prune | ADJUST | It is "play-inert" against the goldfish only. In a duel, a post-combat cast (after EE's blocks and Wave use are seen) is a real line: the Spirits R2-60 precedent. A widening; test as a play change. |
| 6 | Heliod placement searched | order | AS-IS | - |
| 7 | Lifelink grant target | ranked | ALREADY HANDLED | R2-64 searches it in a real duel. |
| 8 | Unexpectedly Absent never cast | prune | ALREADY HANDLED | R2-37 (USER Q3) opens the opposing target. |
| 9 | Heliod's +1/+1 counter target (`LifegainCounterTarget`) | single pick | OWED | Already listed as owed in the duel class. |

---

## 6. Anti-Lifegain (EE wins 5/20 at K8)

AL kills only by turning life it GIVES EE into loss: Aria of Flame's 10, and the free alt costs of Invigorate (3),
Skyshroud Cutter (5) and Reverent Silence (6). EE gains no life of its own.

| Tier | Card | Tag | Condition | Why |
|---|---|---|---|---|
| T0 (cond.) | The enabler: Tainted Remedy, or Plague Drone | RED (one group; `InterchangeableRequiredGroup` already says so) | T0 when exactly ONE enabler is on AL's battlefield. With two, coverage (design item 2) applies: full value only if EE's answers reach both. Calming Verse kills every Remedy, but a Drone only under Enchanted Evening. Force of Vigor reaches a Drone only under Enchanted Evening. | Without an enabler every AL gift heals EE. |
| T1 | Aria of Flame | ADD | Up with each verse counter (the next spell deals counters + 1). | Payoff; it pings even without an enabler. |
| T2 | Plague Drone body (a 3/3 flier), Skyshroud Cutter | ADD | - | - |
| T2 (cond.) | Birds of Paradise, Ignoble Hierarch | ADD | T2 while AL has 3 or fewer mana sources and no enabler yet. | Mana. Exalted on the Hierarch. |

### Anti-Lifegain rules
* **AL1. ORDER:** the tiers above.
* **AL2. PRUNE: with exactly one enabler on AL's battlefield and EE able to reach it, every Force of Vigor option set
  must include it.** The exception that needs data: an Aria at high verse counters can kill alone. CHEAP: AL vs EE,
  census, then 100 paired deals (about 43 core-h).
* **AL3. ORDER (AL's side): Swords to Plowshares' target under an active enabler** is EE's highest-power creature.
  That coincides with EE's T1 (Enchanted Evening 5/5, Wave 4/4). No conflict; the order just reads EE's tier.

### Anti-Lifegain goldfish-heuristic audit
| # | Heuristic | Goldfish | Duel verdict | Detail |
|---|---|---|---|---|
| 1 | Aria ETB priced by conversion (`ArchetypeCardValue`) | order | AS-IS | Healing a real opponent is worse than healing a goldfish, so the rule is more right in a duel. |
| 2 | Idyllic / Enlightened Tutor: Remedy while no enabler, else Aria (one option) | prune | ADJUST (small) | Against an opponent with enchantment removal (EE: 4 Force, 3 Verse, O-Ring), a second enabler is insurance. Offer Remedy beside Aria when the only enabler is an enchantment and the profile shows enchantment removal (the profile has `enchantment_sweepers`; check it counts Calming Verse, whose param differs). |
| 3 | Fetch: top pick only (`FetchSearchCandidates`; pending USER review) | prune | AS-IS | The duel's ruled fetch prune covers life. |
| 4 | Alt-payload gates (`CanAutoFireAltPayload`, `ShouldEmitRiskyAltPayload`) | greedy/prune | AS-IS + ALREADY HANDLED | Reverent Silence as removal is R2-46. The greedy "unbacked gift" restraint is more right in a duel. |
| 5 | Remedy / Drone interchangeable required group | order | ADJUST (with 2 and 6) | "You only need one at a time" assumes the enabler is never removed. Against enchantment removal, diversify: a Drone beside a Remedy dodges Calming Verse and Force (until Enchanted Evening lands). |
| 6 | USER discard buckets: keep 1 enabler + mana, maximise payoffs | USER buckets | ADJUST (proposal) | As 5: a second enabler of the OTHER type vs enchantment removal. USER-owned. |
| 7 | Grove of the Burnwillows drip only with an enabler (`OpponentLifegainUseful`) | rule | AS-IS | - |
| 8 | Exalted: a 0-power dork never attacks beside a real attacker (`ShouldAttackWith`) | rule | AS-IS | Against blockers this is even more right. |
| 9 | NC land-drop tempo bonus | order | AS-IS | - |
| 10 | AL order, main-phase split, condemnation (all default OFF) | off | n/a | - |

---

## 7. Stompy Surprise (EE wins 5/20 at K8; the cheapest matchup, 414 core-s per deal)

Reach and interaction facts:
* **Worldspine Wurm:** "When this creature dies, create three 5/5 green Wurm creature tokens with trample." Destroy is
  a bad answer (15 power of tramplers stays), EXCEPT under Enchanted Evening + Opalescence. There the tokens are
  enchantments with base P/T = MV 0 and die at once.
* **Vaultborn Tyrant:** dies -> a token copy (MV 7, so a 7/7 under Opalescence). Destroy is a bad answer.
* **Elderscale Wurm:** "As long as you have 7 or more life, damage that would reduce your life total to less than 7
  reduces it to 7 instead." EE's only win is combat damage, so this stops EE's clock cold.
* Under Enchanted Evening + Opalescence every Stompy permanent is P/T = MV: elves 1/1, Archdruid 3/3, Worldspine
  11/11, Hornet Queen 7/7, and the Queen's insect tokens 0/0 (they die).

| Tier | Card | Tag | Condition | Why |
|---|---|---|---|---|
| T0 (cond.) | Elderscale Wurm | - | Stompy's life <= 7 + EE's on-board power, i.e. EE is racing. Otherwise T1 (7/7 trample). | The life floor at 7. |
| T1 | Ghalta, Worldspine Wurm, Apex Altisaur, Terastodon, Vaultborn Tyrant (the fatties on board) | ADD | By power. Worldspine and Vaultborn are EXILE-ONLY answers unless EE and Opalescence are both out (see ST2). | - |
| T1 (cond.) | Elvish Archdruid, Priest of Titania | ADD | T1 while no fatty is out and Stompy has 4 or fewer mana sources: they are the mana for Natural Order and the hard casts. Archdruid is also an Elf lord. | - |
| T1 (cond.) | Call of the Wild | ADD | T1 when Stompy has 4+ mana sources (one activation a turn turns Worldly Tutor's top card into a free fatty). | Enchantment: a Force of Vigor target. |
| T2 | Hornet Queen and tokens | ADD | Tokens die under Enchanted Evening + Opalescence. | Deathtouch flying blockers vs EE's animated beaters. |
| T2 | Llanowar Elves, Elvish Mystic, Fyndhorn Elves, Sol Ring | ADD | T1 on turns 1-3 (no fatty). | Mana. |
| T3 | World War Hulk (a saga between chapters), Craterhoof after its ETB | - | - | Their value is the trigger; once resolved, a body. |

### Stompy rules
* **ST1. ORDER:** the tiers above, including the Elderscale race condition.
* **ST2. PRUNE: a DESTROY answer (Force of Vigor under Enchanted Evening) never targets Worldspine Wurm or a
  nontoken Vaultborn Tyrant unless EE controls both Enchanted Evening and Opalescence.** CHEAP but rare. Census first:
  if it fires in under ~5% of 60 deals, record it as low-value and drop it.
* **ST3. PRUNE (adjust an existing Stompy prune): the tutor "decided pick alone when the lethality calculation is
  certain" must not treat a swing as certain against a real defender.** The calculation is "does that swing close the
  opponent's CURRENT life" with no blockers (its own comment). Against EE the swing meets animated blockers and a
  Wave. In a duel, emit the contenders whenever the opponent has an untapped creature or a Wave with counters. This
  is the same reasoning that turned `UseLethalShortCircuit` off in `DuelBase`. CHEAP: Stompy vs EE, 100 paired deals,
  about 23 core-h.
* **ST4. PRUNE (Stompy's side): Terastodon's ETB on EE's permanents is restricted to Opalescence and Enchanted
  Evening** (a non-animated lock piece). Each EE permanent destroyed gives EE a 3/3 Elephant, so an Aura or a land is
  a gift. Its goldfish use (destroying Stompy's OWN lands for Elephants) stays. CHEAP, rare; fold into ST3's A/B as
  a second arm.

### Stompy goldfish-heuristic audit
| # | Heuristic | Goldfish | Duel verdict | Detail |
|---|---|---|---|---|
| 1 | Board-lethal short-circuit | prune | ALREADY HANDLED | `DuelBase::UseLethalShortCircuit` is false. |
| 2 | Tutor contenders by earliest lethal; one option when certain (USER-authored) | order + prune | ADJUST (ST3) | Also: the threat pool is "the team pump + power-6+ bodies". Against EE, add **Terastodon while Opalescence is on EE's battlefield** (it can destroy Opalescence, which de-animates EE's whole army) and **Hornet Queen against an opponent with animated attackers**. Proposal; the tutor ranking is USER-authored. |
| 3 | Refill body (Vaultborn) vs exile removal | rule | ALREADY HANDLED | R2-63 / USER ruling 7. |
| 4 | USER discard buckets: threats are spares, enablers precious | USER buckets | AS-IS | Nothing assumes a passive opponent. |
| 5 | USER total cast order with searched slots; top-resolve reset | USER order | AS-IS | - |
| 6 | Craterhoof tutor-top lethality at d0 (`HasExtraLethalModel`) | playout | ADJUST (low) | The same no-blocker lethality as ST3, beyond the horizon only. Allowed (greedy playout), but it over-promises against EE. |

---

## 8. Not drafted, and why

* **The burn decks** (1 Drop Burn, Burn, Modern RW Burn: EE wins 1-4/20) win with instants and a few cheap bodies.
  Their tier list would be short (Eidolon-style repeaters first), and their losses are races, not targeting. Their
  CONSUMER side (which EE creature to burn) reads E1.
* **Galadriel (EE wins 2/20)** is almost all lands (32 Temples, Rumble Arena, Saprazzan Skerry, Zhalfirin Void) plus
  Galadriel and Sol Ring. A tier list is one line: Galadriel first.
* **Mill (EE wins 7/20)** has two permanents (Hedron Crab, Ruin Crab; both ADD, Ruin first because it needs no target
  choice). It is covered as a CONSUMER of EE's list in section 1.
* Slivers is not in the duel opponent set, so the USER's Striking/Galerider Sliver example has no deck here. CL2
  (Ranger-Captain) and MER2 (islandwalk) are the same conditional and phase shape.

## 9. What I would test first, and why

1. **MER2 + MER3 (Merfolk: islandwalk lords, the Island-maker, O-Ring and Wave restricted to lords).** EE's worst
   creature matchup (3/20), the second-cheapest to test (773 core-s per deal), and the rule fires often (four lord
   names, 16 copies in 60 cards). PRUNE, CHEAP.
2. **ST3 (+ ST4 as a second arm): Stompy's tutor certainty against a real defender.** It fixes a goldfish premise
   (no blockers) that `DuelBase` already rejected for the lethal short-circuit. It is the cheapest matchup (414
   core-s per deal), and EE is 5/20 there. PRUNE adjustment, CHEAP.
3. **AL2: Force of Vigor must take a lone enabler.** AL's whole kill hangs on one RED group. PRUNE, CHEAP (765 core-s
   per deal).
4. **E3: lift "no second Sterling Grove" against targeted-removal opponents.** One goldfish premise, a widening that
   makes EE's board untargetable. It helps against Spirits, Critter Lifegain, Anti-Lifegain and Cyclone at once.
   CHEAP; needs one new profile bit.
5. **CY2 / CL3: the indestructible Force fold.** A sound fold: validation only, and it is generic infrastructure for
   the tier work.

E1 (the tier declarations themselves, ORDER) is the infrastructure under all of these. I would build it once in
`DuelBase` (read the opponent provider's `ThreatTier` the way `DeriveOpponentProfile` reads it), then land rules 1-5
on top of it. SPI1/SPI4 (Spirits' Captain) would be first on value, but they wait for the `wip/duel-drogskol` model
fix.

## 10. Questions only the USER can answer (defaults in force meanwhile)

* **Q-A. Ajani's threshold reading.** "At least 15 life more than your starting life total": CL starts at 20, so 35.
  I put Ajani at T0 from 34, or when one more +1 reaches 35. Is that how you would play against it, or should Ajani be
  T0 from the moment it lands? Default: the 34 threshold.
* **Q-B. Sterling Grove as a removal target.** Grove can be sacrificed in response for a tutor. I rated "kill the only
  Grove" T0 only when the remover has follow-up targeted removal and EE has no untapped mana. Does that match how you
  would attack EE? Default: as drafted.
* **Q-C. Merfolk's Spreading Seas on a Sprawl land.** Do you count "islandize the land with Utopia Sprawl" as a real
  play (the Aura falls off)? MER4 depends on it, and on the engine dropping the Aura.
* **Q-D. Who owns the opponents' tier lists?** These rules change how the OPPONENTS play (SPI3, ST3, ST4, AL3, MER4).
  Are those decks' opponent-side rules yours to approve per deck, like a cast order, or is approval of the tier list
  enough? Default: treated as per-deck USER-owned.

### USER answers to section 10 (2026-12-19 evening, verbatim) and the resulting amendments

* **Q-A (Ajani):** *"That might make some sense. If we have the combo or are near landing it, though, we might want to
  prioritize Ajani as the threat we cannot remove easily. However, note that Ajani is removable with Enchanted Evening
  out. (either Calming Verse or Force of Vigor)"*
  **Amendment.** Ajani's row becomes: T0 when CL's life >= 34 (or one more +1 reaches 35), OR when EE has the combo
  (Enchanted Evening + Opalescence) on the battlefield or is near it (one piece on the battlefield and the other in
  EE's own hand, or both in hand with the mana to cast them next turn). Its 0 exiles every artifact and creature EE
  controls, which under Opalescence is EE's whole board. **Reach fact the draft missed:** under Enchanted Evening every
  permanent is an enchantment, Ajani included, so Force of Vigor (destroy) and Calming Verse (destroy all other
  enchantments) reach it, not only Oblivion Ring. The same fact widens EE's reach to every opposing nonland permanent
  for Force and Verse; indestructible ones (Heliod, Voice at 10+) still need exile.
* **Q-B (Sterling Grove):** *"That makes sense, except I don't understand what the dropped means in this context.
  Sterling Grove should be something to target here."*
  **Amendment.** The lone Grove stays in EE's tier list as a top (T0) target. (The agent had proposed dropping the row
  because, while EE controls exactly one Grove, it is the only legal target for an opponent's nonland targeted removal,
  so the tier cannot change WHICH target is picked. It still matters where the list is read for anything else: the
  order in which the opponent's search tries "remove the Grove" plans, the pick beyond the horizon, counter choices
  on a Grove spell, and Surgical Extraction.)
* **Q-C (Merfolk islandizing a Sprawl land):** *"A land with Utopia Sprawl is often a good target for merfolk because
  it provides extra value beyond making colours more difficult."*
  **Amendment.** MER4 stands as drafted: an EE land enchanted by Utopia Sprawl first, then EE's W dual. The engine
  check is done: an islandized land drops its "Enchant Forest" Aura (`src/duel/DuelChannel.cpp`, MsgKind::Island,
  `SweepOrphanedAuras`, CR 305.7 / 704.5m).
* **Q-D (who approves opponent-side rules):** *"Let's approve deck by deck."*
  So every opponent-side rule (SPI3, ST3, ST4, AL3, MER4, ...) is approved per deck, like a cast order: tested, then
  brought to the USER with its numbers, one deck at a time.

### Measured 2026-12-20: Stompy ST3, and a correction to ST4

* **ST3** (`MTG_DUEL_STOMPY_ST3`, wip/duel-stompy-st3 `4e61f5d95`, default off): 100 paired EE-vs-Stompy K8 deals. EE
  38/100 in both arms, 0 flips, play changed in 2 deals (same winner and round), CPU +3%. Fired 555,392 times, almost
  all inside the search's lookahead; in the real games Stompy cast a tutor 127 times, 28 of them facing an EE blocker or
  Wave, and the widened list picked the same card as the shortcut except once (e119_g20). Findings:
  `logs/duel/stompy-st3/findings.md`. ST3 adjusts a USER-authored rule: the decision is the USER's.
* **ST4 is void as drafted.** In autonomous play Stompy's Terastodon only ever targets its OWNER's permanents (no duel
  code offers opposing targets), so "restrict Terastodon's ETB on EE's permanents" changes nothing, and section 1's
  "Consumers: Stompy (Terastodon)" line is wrong. Letting Terastodon hit Opalescence would be a NEW capability (a
  completeness question for the duel's opponent targeting), not a prune.

### USER ruling on ST3 (2026-12-20, verbatim) and the adopted shape

* *"Yes, with 1v1 we do need different heuristics for things like the stompy "lethal" case. That isn't to say we
  don't go for it in a good number of cases, though."*
* *"Because we need to consider all removal, counterspells etc., not even just Parallax Wave."*
* *"Another big one that would cause all kind of havoc for this rule would be an active Ensnaring Bridge. With that out
  you likely cannot attack at all with Craterhoof or pumped creatures."* / *"Yes, it is not in there yet, but I will
  add a future deck that does play it."*

Adopted (wip/duel-stompy-st3, no lever; `StompyDuel::TutorKillContested`). The tutor's certain-lethal read keeps its
single-pick collapse only when nothing can stop the swing. It falls back to the ordinary contender list (lethal pick
first, so the search still takes the kill whenever it holds up) when the opponent has:
* a blocker: an untapped creature or animated permanent for this turn's swing, any of them for a later swing;
* a Parallax Wave holding a fade counter;
* interaction in its list (`OpponentProfile::has_interaction`: counterspells, removal of any kind incl. damage that can
  hit a creature, bounce, tuck, sweepers, flash creatures) that it can still use: always for a later swing (it gets a
  turn and a draw first), and for this turn's swing only while it holds a card.

**OWED with the Ensnaring Bridge deck:** no card in `cards.json` restricts attacks today. Whoever implements Ensnaring
Bridge (or Moat, Propaganda, Ghostly Prison ...) must make it contest this read AND feed the tutor's swing formula
(a Bridge makes the pumped swing un-attackable, so the "lethal" pick may not even be the best contender).
