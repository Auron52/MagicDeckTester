# Crucible: discard buckets (AGENT DRAFT for USER review, 2026-12-25)

**Status: proposal only. Nothing is built or adopted.** Discard buckets are USER-owned. Card facts are from `cards.json`
on `wip/ctl-premerge`. Maze of Ith is not in it yet, so its facts come from `logs/control-decks/Crucible/maze-of-ith.json`
(*"{T}: Untap target attacking creature. Prevent all combat damage that would be dealt to and dealt by that creature this
turn."*; it has no mana ability). The plan comes from
`wip/castorder-a:docs/design/cast-order-drafts-2026-12-24/Crucible.md`.

List (60), 30 spells: 3 Crucible of Worlds, 4 Exploration, 4 Icetill Explorer, 1 Azusa, 1 Thalia and The Gitrog Monster,
2 Sylvan Scrying, 4 Crop Rotation, 3 Profane Tutor, 2 Inquisition of Kozilek, 2 Thoughtseize, 2 Toxic Deluge, 1 Maelstrom
Pulse, 1 Abrupt Decay.
30 lands: 4 Verdant Catacombs, 4 Windswept Heath, 4 Overgrown Tomb, 1 Temple Garden, 1 Indatha Triome, 1 Golgari Rot
Farm, 1 Forest, 1 Swamp, 1 Urborg, 1 Yavimaya, 2 Ancient Tomb, 2 Field of the Dead, 4 Wasteland, 1 Strip Mine, 1 Maze
of Ith, 1 Karakas.

## 1. The deck's plan, and why it discards

* **A land engine.** Crucible of Worlds and Icetill Explorer let us play lands from the graveyard
  (`play_lands_from_graveyard`). Exploration, Azusa, Icetill and Gitrog add extra drops. Field of the Dead makes 2/2
  Zombies once we control seven differently named lands. In a duel, Strip Mine / Wasteland replayed every turn through
  Crucible is the mana-denial lock.
* **A land in our graveyard is a land in hand** while a permission (Crucible or Icetill) is ours: every distinct
  graveyard land name is a land-drop option, played through the same drop body (cast-order draft). Discarding a land
  then costs almost nothing. It becomes public, and it is stranded if the permission leaves.
* **No discard outlet in the list.** Indatha Triome's cycling discards itself; Crop Rotation SACRIFICES a land (a
  separate hook, `SacrificeLandCandidates`); Icetill's landfall mills (no choice). The decision is the cleanup.
* **Goldfish:** Toxic Deluge is `goldfish_inert` (USER 2026-10-27). Strip Mine / Wasteland can only hit our own lands.
  Maze of Ith has nothing to untap and makes no mana. Thoughtseize / Inquisition strip the passive opponent's dealt
  hand, which matters only for the free-turn fairness question (plan Q6). The goldfish win is Field of the Dead's
  Zombies plus the creatures (Icetill 2/4, Gitrog 4/4).

## 2. Engine discard sites this applies to

| Site | Hook | What the buckets do there |
|---|---|---|
| Cleanup (hand over 7) | `CleanupDiscardCandidates` / `CleanupDiscardShedOrder` | Decide the shed. |
| Owner-picks forced discard by an opponent | the discarding side's cleanup ranking | Same order (W3 duel wiring). |
| Crop Rotation's sacrifice, Gitrog's attack sacrifice | `SacrificeLandCandidates` / the fling pin | **Not this rule** (battlefield, not hand). |

**Routing hazard.** The cast-order draft found (by reading code, not running it) that Sylvan Scrying / Profane Tutor
(`tutor_to_hand`) plus the fetches trip the `anti` signature, so the deck may route to **AntiLifegainProvider**. If it
does, it inherits Anti-Lifegain's USER-authored cleanup buckets, a rule written for another deck. Check
`--cast-order-report` before building anything. The rule belongs in the proposed `CrucibleProvider` (+ `CrucibleDuel`),
behind `MTG_CRUCIBLE_BUCKET_DISCARD`, **default OFF until the USER approves**.

## 3. Two regimes

**PERMISSION regime:** a Crucible of Worlds or an Icetill Explorer is ours on the battlefield.
**BUILD regime:** neither is.

### 3a. PERMISSION regime: shed order, most expendable first

1. **Goldfish DEAD:** Toxic Deluge, then Maze of Ith.
2. **LANDS, all of them.** Each one stays a land drop from the graveyard. Within lands, shed in the LAND SHED ORDER
   (3c). **Duel exception (Q2): keep one land in hand** as insurance against the permission being removed (Crucible
   is an artifact, Icetill a 2/4 creature).
3. **Surplus permissions:** a 2nd Crucible, then a 2nd Icetill (a 2nd Icetill is still an extra drop and a body, so it
   goes after the Crucible).
4. **Surplus drop enablers** beyond the drops our lands can use (see the land quota in 3b).
5. Then the BUILD-regime shed order from step 3 on.

### 3b. BUILD regime: keep order (highest first)

| # | Bucket | Members | Quota (hand + battlefield) |
|---:|---|---|---|
| K1 | PERMISSION | Crucible of Worlds, then Icetill Explorer; a Profane Tutor stands in when neither is held (the EE "tutors fill empty slots" precedent) | 1 |
| K2 | MANA | lands (LAND KEEP ORDER, 3c), with at least one {B} and one {G} source among them | up to 4, then up to (land drops available next turn + 1) |
| K3 | DROPS | kept in this order, best first: Azusa (+2), Exploration (+1 for {G}), Thalia and The Gitrog Monster, Icetill Explorer (as an enabler once a Crucible fills K1) | 1 |
| K4 | THREAT (goldfish) | Field of the Dead (also counted in K2 if it is the land kept) | 1 |
| K5 | INTERACTION (duel) | Thoughtseize, Inquisition of Kozilek (only while the opponent holds 1+ card), Abrupt Decay, Maelstrom Pulse, Toxic Deluge | 2, in this order |
| K6 | LAND SEARCH | Sylvan Scrying, Crop Rotation | 1 |
| K7 | TUTOR | Profane Tutor beyond the K1 stand-in | 1 |
| K8 | OVERFLOW | extra drop enablers, extra interaction, lands beyond K2 | shed first |

**Shed order, most expendable first:** goldfish DEAD (Toxic Deluge; Maze of Ith; Thoughtseize; Inquisition of
Kozilek) -> K8 (lands beyond K2 first, by the LAND SHED ORDER) -> K7 -> K6 (Sylvan Scrying before Crop Rotation, the
instant) -> K5 overflow -> K4 -> K3 -> K2 -> K1.

The **land quota grows with extra drops**: with Exploration out we play two lands a turn, with Azusa three. Holding
fewer lands than next turn's drops wastes the enabler.

### 3c. Land orders

**LAND KEEP ORDER** (BUILD regime, best first, one name per position), goldfish:
1. Overgrown Tomb
2. Verdant Catacombs
3. Windswept Heath
4. Field of the Dead
5. Temple Garden
6. Indatha Triome
7. Golgari Rot Farm
8. Swamp
9. Forest
10. Urborg, Tomb of Yawgmoth
11. Yavimaya, Cradle of Growth
12. Ancient Tomb
13. Karakas
14. Wasteland
15. Strip Mine
16. Maze of Ith

Duel (best first): 1 Overgrown Tomb, 2 Verdant Catacombs, 3 Windswept Heath, 4 Strip Mine, 5 Wasteland, 6 Temple
Garden, 7 Indatha Triome, 8 Maze of Ith, 9 Field of the Dead, 10 Golgari Rot Farm, 11 Swamp, 12 Forest, 13 Urborg, Tomb
of Yawgmoth, 14 Yavimaya, Cradle of Growth, 15 Ancient Tomb, 16 Karakas. The changes from goldfish: Strip Mine and
Wasteland move up (the lock), Maze of Ith moves up (it blanks an attacker each turn), and Field of the Dead moves down.

**LAND SHED ORDER** is the reverse of the keep order, with one rule on top: **while a Field of the Dead is ours or
kept, a land whose NAME is already on our battlefield (or already kept earlier in this pass) sheds before every new
name** (Field counts distinct names).

## 4. Deck-specific exceptions

* **Never leave no {B} or no {G} source** among the lands kept plus those on the battlefield while a card of that colour
  is kept. A fetch counts for both (Verdant: Swamp or Forest), and so does Overgrown Tomb.
* **Thoughtseize / Inquisition are dead once the opponent's hand is empty** (a public count), in both modes.
* **Profane Tutor already suspended** is not in hand. Only hand copies are ranked.
* **PERMISSION regime in the duel:** a land discarded is public information and is exposed to graveyard exile. No
  small-set opponent has graveyard hate today. That is why Q2's default is one insurance land, not more.

## 5. Open USER questions (each with the default the draft takes)

1. **Lands first under a permission** (3a step 2): every land is the first non-dead shed while a Crucible or Icetill is
   ours. **Default: yes.**
2. **Duel insurance land**: keep one land in hand under a permission, in case the permission is removed. **Default: one.**
3. **Land keep order** (3c), including the duel moves (Strip / Wasteland up, Maze to 8, Field down). **Default: as
   listed.**
4. **Field of the Dead's distinct-name rule** as the first land tie-break while a Field is ours or kept. **Default: on.**
5. **Discard spells in the goldfish**: dead (shed right after Deluge and Maze), pending plan Q6's free-turn fairness
   ruling. **Default: dead.**
6. **Profane Tutor as a stand-in for a missing permission** (K1). **Default: yes.**
7. **One index or a searched bucket at the cleanup?** **Default: one index.**
