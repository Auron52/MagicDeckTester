# DRAFT cleanup-discard bucket policies: Cipher, Firebreathing, Green Stompy, Enchanted Evening

**Status: DRAFT, 2026-12-27. USER review pending. Discard buckets are USER-owned; every rule here needs the USER's
review.** Nothing is built. No engine run was made for this draft (the box's engine slot was taken). The evidence comes
from each deck's ledger, its baseline profile's `card_scores`, and the USER's own mulligan bottoms in `references/`.

Panglacial Ramp was in the original brief. It is **not covered here** (USER 2026-12-27): the session that owns that
deck drafts its buckets.

Why: USER 2026-12-27, *"Let's continue picking up any deck that is really costly in the suite that has a discard
policy and no mulligan profile ... I would like to start cutting costs early here so that the mulligan profile is not
a huge holdup."* These decks' providers (`CipherProvider`, `FirebreathingProvider`, `GreenStompyProvider`,
`EnchantedEveningProvider`) do not override `CleanupDiscardCandidates`, so today they shed by the generic rule: highest
mana value first, and never a land. Once approved, the same buckets drive the test-only bucket bottoming
(`MTG_BOTTOM_VIA_DISCARD`, `docs/design/bucket-bottoming-test-lever.md`): bottoming N cards means discarding down to
7-N with an empty board.

Doctrine (analyze-deck 5i), and the format of `discard-bucket-drafts-curses-pw-triple.md`:
* The keep set is built quota-first.
* Permanent quotas are netted against our board.
* Threats are the catch-all.
* Enablers sit behind a threat floor.
* The overflow is shed by distance-to-playable.
* The policy is BUCKETS, never a full order (USER 2026-12-27). Inside a bucket, cards tie by the engine's existing
  ranking unless the bucket names a preference.

Every rule reads visible information only: our hand, board and graveyard, and the opponent's public board and life.
None reads library order or the opponent's spawn schedule (USER: no gates on hidden opponent information).

Terms:
* **Sources** = our lands on the battlefield plus our mana permanents. A land Aura counts +1, an untapper counts +1,
  and a rock counts its yield.
* **Distance** of a spell = missing colours (board + hand coverage) + max(0, MV - (sources + 1)).
* A **ladder** lists the bucket slots from most protected to least. A discard or a bottom sheds from the BOTTOM of the
  ladder up.
* **Pre-game** = the bottoming state: empty battlefield, turn 1, no land played. Every board-reading rule is checked
  against it below.

---

## Firebreathing

List (60): 4 Inferno Titan, 4 Inferno of the Star Mounts, 2 Akroma, Angel of Fury, 2 Skyship Stalker, 1 Moltensteel
Dragon, 4 Lightning Bolt, 1 Comet Storm, 2 Temur Battle Rage, 4 Pyroclasm, 3 Braid of Fire, 3 Extraplanar Lens,
4 Wayfarer's Bauble, 22 Snow-Covered Mountain, 4 Myriad Landscape.

**Classification.** Real discards are **rare**, rollout discards **matter**, and bottoming is the volume.
* The ledger's 400-game discard evidence pass shows **0 real cleanup sheds** (`real=0`).
* A 10-game budgeted probe found **90 rollout sheds** (`rollout=90`): 8-card hands, nearly all land-light
  (`low-land=89`). So index 0 of this policy shapes what the search believes, even in games where the real game never
  discards.
* No put-back or scry ranking reads this policy.
* The suite cost (1.85x Hinata on the old bar, which counted mulligans) is mostly bottoming trials. The USER has
  deferred the mulligan profile (ledger 2026-12-24), so the bucket bottoming is this deck's only near-term saving.
* **1v1:** Pyroclasm becomes a real card, and Bolt becomes removal as well as reach.

**What the generic rule does wrong here.** It sheds Akroma (8), then the 6-drops (Titan, Star Mounts, Moltensteel),
while keeping Pyroclasm, which is dead in goldfish. That is the "most expensive = most expendable" inversion.

**Evidence: the USER's own bottoms** (`references/Firebreathing`, 4 games with a bottom). The ladder below reproduces
all four:

| ref | kept hand before the bottom | USER bottomed |
|---|---|---|
| s10 gi9 | 4 Snow-Covered Mountain, Wayfarer's Bauble, Akroma, Lightning Bolt | Lightning Bolt |
| s2 gi1 | Mountain, 2 Myriad Landscape, Skyship Stalker, Extraplanar Lens, 2 Lightning Bolt | Lightning Bolt |
| s9 gi8 | 3 Mountain, Myriad Landscape, Inferno Titan, Wayfarer's Bauble, Pyroclasm | Pyroclasm, Wayfarer's Bauble |
| s8 gi7 | 3 Mountain, Skyship Stalker, Inferno Titan, 2 Lightning Bolt | Bolt, Bolt, Inferno Titan |

### Buckets and quotas
1. **DEAD (no slot).**
   * Pyroclasm, always in goldfish. Opponent spawn creatures never attack or block, nothing here watches their deaths,
     and it can only kill our own face-down Akroma.
   * A second Inferno of the Star Mounts or Akroma while a copy with the same name is on our battlefield. These are
     legends, and a recast does nothing for a passive opponent.
2. **LANDS.** Board + hand up to 6 (the 6-drops). At least one is always kept in hand, because every extra {R} is +1
   damage through firebreathing. The first four slots are core; the 5th and 6th rank behind the threat floor (see the
   ladder).
   * Myriad Landscape counts as a land. Snow-Covered Mountain is preferred among surplus lands only for an Extraplanar
     Lens (below).
3. **ACCELERANT.** One kept while sources < 6. A second ranks lower on the ladder. Preference order:
   1. Wayfarer's Bauble (profile card score +0.17, the only positive accelerant).
   2. Braid of Fire, while turn <= 3. Its upkeep {R} grows each turn, and it is spent in upkeep on Bolt, Comet Storm,
      Battle Rage, haste, unmorph or pumps that last the turn. Cast late, it pays almost nothing before the game ends.
   3. Extraplanar Lens, only with a Snow-Covered Mountain on the board or in hand to imprint. It doubles only lands
      with the imprinted name, so it needs at least 3 Snow-Covered Mountains in board + hand.
4. **THREATS.** The catch-all. A **floor of 2**. Value rank, best first (an AGENT DRAFT for the USER to amend):
   1. Moltensteel Dragon. {4} plus 4 life casts it, and its pumps can be paid in life (card score +0.97). Its distance
      uses MV 4.
   2. Inferno of the Star Mounts (haste; 20 damage at power 20).
   3. Inferno Titan (3 damage on entering and 3 on each attack, but no haste).
   4. Skyship Stalker (4 mana, haste for {R}).
   5. Akroma. Its distance uses 6, the face-up cost: a face-down 2/2 is not the threat.

   Distance demotes in classes. A threat at distance >= 2 ranks behind every threat at distance <= 1 (the USER's s8
   bottom kept Stalker over Titan at 3 lands).
5. **FINISHERS** (behind the floor): 1 Temur Battle Rage (double strike doubles every pump), then 1 Comet Storm.
6. **REACH:** Lightning Bolt. It is kept only after everything above: in every reference the USER bottomed a Bolt
   before a land, a Bauble or a threat.

### Ladder (most protected first)
1. Land 1.
2. Land 2.
3. Threat 1.
4. Land 3.
5. Threat 2.
6. Land 4.
7. Accelerant 1.
8. Temur Battle Rage 1.
9. Comet Storm.
10. Land 5.
11. Threats 3+.
12. Accelerant 2.
13. Lightning Bolt 1.
14. Land 6+.
15. Bolts 2+.
16. Accelerants 3+, Battle Rage 2.
17. DEAD.

**Shed order** = the ladder read from the bottom. Inside the surplus-accelerant tier:
1. Braid of Fire from turn 4 on.
2. Lens with no Snow-Covered Mountain to imprint.
3. Bauble once board lands >= 5.

### State promotions (visible only)
* **Lethal reach:** when the burn in hand (Bolt 3 each, Comet Storm X at our sources) plus next turn's attack (our
  untapped creatures' power) is at least the opponent's life, the burn moves to the top. This reads the hand, so the
  rule is **not prefix-stable**: re-rank after each shed (`CleanupDiscardShedStable` false).
* **Battle Rage** moves above Threat 2 while a firebreathing creature is on our battlefield.

### Pre-game (bottoming)
* Inert: the legend-duplicate rule, the Battle Rage promotion and lethal reach.
* Live: Pyroclasm DEAD, and Braid's turn test (turn 1 passes).
* Each quota is measured against the hand alone. Lens counts the Snow-Covered Mountains in hand.

### Examples
* The four reference bottoms above: the ladder gives the USER's pick in each.
* *Bottom 2:* Mountain, Mountain, Braid of Fire, Pyroclasm, Lightning Bolt, Inferno Titan, Akroma. Keep 5: two lands,
  Titan, Akroma, and Braid (accelerant 1, turn 1).
  Bottom: **Pyroclasm, then Lightning Bolt**.
* *Rollout cleanup, T4, 8 cards:*
  * Board: 3 lands and a Braid.
  * Hand: Mountain, Bauble, Lens, Titan, Star Mounts, Bolt, Bolt, Comet Storm.
  * Shed: **Bolt** (Bolt 2+). Next would be the Lens: Lens and Bauble both hold accelerant slots behind the
    finishers, and Lens sheds first among them at fewer than 3 Snow-Covered Mountains.

Classification by params, not names: `damage_all_creatures` (Pyroclasm); `land_search_activation_*` on an artifact
(Bauble); `lens_imprint_land`; `cumulative_upkeep_add_red`; `grants_temp_double_strike`; `multikicker_cost` with X
damage (Comet Storm); `damage` with `targeting: any` (Bolt); a creature with `firebreathing_cost` (threat).

---

## Cipher

List (60): 4 Hidden Strings, 4 Stolen Identity, 4 Hands of Binding, 4 Last Thoughts, 4 Invisible Stalker,
4 Silhana Ledgewalker, 4 Sentinel Tower, 4 Aetherflux Reservoir, 4 Ponder, 4 Wild Growth, 3 Island, 1 Forest,
4 Simic Growth Chamber, 2 Breeding Pool, 4 Botanical Sanctum, 4 Misty Rainforest, 2 Scalding Tarn. (Venomthrope
left the list, USER 2026-12-24.)

**Classification.** Discarding matters **moderately**: this is the one deck of the four that really sheds.
* Evidence pass (400 games, d3 b10): 53 real cleanup sheds, about 0.13 a game. The generic rule was optimal in 49, and
  15 were whole-hand ties. Mean regret was 0.0755 turns a shed, so at most about 0.01 turns a game. The re-run on the
  60-card list gave STATUS_QUO_OK (43 of 46 optimal).
* So the bar is **non-inferiority**. The value is doctrine, rollout fidelity, and bottoming: a d3 game that mulligans
  to five costs up to 444 CPU-s in bottoming trials.
* No put-back ranking reads this policy. Ponder's disposition is searched separately.
* **1v1:** Hands of Binding becomes a real tempo card, and the encode carriers can be blocked or removed.

**How the deck kills.** Sentinel Tower deals 1 + (earlier instants and sorceries this turn) per cast, and cipher copies
count. Hidden Strings untaps two lands, so it is a free spell. Stolen Identity copying a Tower makes more Towers. The
profile's card scores back the shape: Hidden Strings +0.32 / +0.27 (both copies good), Ponder +0.49, Wild Growth +0.32;
a second Tower -0.41, a second Reservoir -0.38, Stolen Identity -0.09 / -0.36, Hands of Binding -0.47 / -0.63, a
second Growth Chamber -0.64.

### Buckets and quotas
1. **DEAD (no slot):** Hands of Binding while the opponent controls no creature (it cannot be cast). This rule is
   **mid-game only**; see Pre-game.
2. **MANA.** Lands to 4 in board + hand, raised to 6 only while a Stolen Identity is kept.
   * Colour: the first land should give blue (Hidden Strings, Last Thoughts, Stalker, Ponder and Stolen Identity are
     all blue); the second covers green.
   * Fetches count as either colour. A Growth Chamber counts **only beside another non-Chamber land** (board or hand):
     alone it returns itself, so it is a blank (the Dragons / Minotaur Karoo caveat; ledger finding: 5.2% of hands are
     Chamber-only).
   * Wild Growth: 1, counted as a source.
3. **CARRIER:** 1 evasive creature, net of board, then a second if there is room. Invisible Stalker and Silhana
   Ledgewalker are equal here (neither is ever blocked), so prefer the one whose colour is covered.
4. **PAYOFF:** 1, net of board. Sentinel Tower > Aetherflux Reservoir.
5. **DIG:** Ponder 1 (cheap Tower fodder, and it digs for the missing piece).
6. **CIPHER SPELLS:** a floor of 1, then more. Preference order:
   1. Hidden Strings.
   2. Last Thoughts.
   3. Stolen Identity (distance demotes it; promoted below).
   4. Hands of Binding.

### Ladder (most protected first)
1. Land 1 (blue).
2. Land 2 (the other colour).
3. Carrier 1.
4. Payoff 1.
5. Cipher 1.
6. Ponder 1.
7. Source 3 (land or Wild Growth).
8. Cipher 2.
9. Source 4.
10. Carrier 2.
11. Ciphers 3+.
12. Ponders 2+.
13. Payoff 2 (a second Tower before a Reservoir).
14. Lands 5-6 (only with a Stolen Identity kept).
15. Surplus lands.
16. DEAD.

Overflow shed first, from that ladder:
1. DEAD Hands of Binding.
2. Surplus lands: a stranded Chamber, then basics that add no needed colour, then duals and fetches.
3. A second payoff (Reservoir before Tower).
4. Hands of Binding (live).
5. Stolen Identity at distance >= 3.
6. Further Ponders.
7. Then up the ladder.

### State promotions (visible only)
* **Stolen Identity** moves ahead of Last Thoughts when it is castable this turn or next (land drop counted only for a
  land in hand) **and** a Tower is on our battlefield. Copying a Tower doubles every later trigger. This is the
  ledger's own flagged doubt.
* **Payoff on board:** with a Tower out, the payoff slot is filled, so a second Tower in hand ranks with Payoff 2.

### Pre-game (bottoming)
* **Hands of Binding's DEAD rule must be guarded pre-game.** Opponent spawns arrive on scheduled turns
  (`PopulateOpponentSpawns`, 8 of 10 games), so the empty opponent board at the mulligan says nothing, and the
  schedule is hidden information. Pre-game (turn 1, nothing on either battlefield), Hands of Binding ranks as the
  lowest live cipher spell, not DEAD.
* Inert: the Stolen Identity promotion. Live: everything else (the Chamber caveat reads the hand).

### Examples
* *Bottom 1:* Island, Botanical Sanctum, Invisible Stalker, Sentinel Tower, Hidden Strings, Stolen Identity, Hands of
  Binding.
  Bottom: **Hands of Binding** (live cipher, last preference; Stolen Identity is cipher 2 at distance 3).
* *Bottom 2:* Island, Simic Growth Chamber, Simic Growth Chamber, Silhana Ledgewalker, Sentinel Tower, Aetherflux
  Reservoir, Ponder. Keep: Island, Chamber, Ledgewalker, Tower, Ponder.
  Bottom: **Aetherflux Reservoir, then Chamber #2**.
* *Cleanup, T4:*
  * Board: 4 lands, Tower, Stalker carrying Hidden Strings. The opponent has no creature.
  * Hand (8): Hands of Binding, Stolen Identity, Last Thoughts, Hidden Strings, Ponder, Island, Breeding Pool,
    Reservoir.
  * Shed: **Hands of Binding** (dead). The generic rule would shed Stolen Identity, which the promotion now protects
    (castable next turn, Tower out).

Classification by params: `cipher` (spell); `instant_sorcery_cast_count_damage` / `pay_life_damage` (payoff);
`etb_untap_lands` (Hidden Strings); `tap_freeze_opponent_creature` (Hands); a token-copy cipher (Stolen Identity);
`etb_bounce_land` (Chamber); `is_land_aura` (Wild Growth); `cast_reorder` (Ponder); a creature (carrier).

---

## Green Stompy

List (60): 4 Arbor Elf, 2 Utopia Sprawl, 3 Wild Growth, 1 Exploration, 4 Gigantosaurus, 4 Primalcrux,
2 Primordial Hydra, 1 Silvos, Rogue Elemental, 2 Leatherback Baloth, 2 Thrun, the Last Troll, 2 Kalonian Tusker,
4 Kitchen Finks, 2 Indrik Stomphowler, 1 Forgotten Ancient, 1 Garruk, Caller of Beasts, 2 Rancor,
2 Lightning Greaves, 1 Overwhelming Stampede, 19 Forest, 1 Mosswort Bridge.

**Classification.** Discarding matters **low** in goldfish; the policy is **mostly pre-profile bottoming**.
* The analyzer's discard stage returned STATUS_QUO_OK. The hand refills only through Garruk's +1, so the cleanup
  rarely binds.
* Ledger 5f: "The tail is the mulligan bottoming search": bottoming trials are 98.9-99.9% of units in the worst
  regression games. The mulligan profile waits on the USER's references (USER 2026-12-22).
* Mosswort Bridge's hideaway pick is its own ranking and does not read this policy.
* **1v1:** blockers make Rancor's trample, Overwhelming Stampede and the regenerators matter, and Indrik gets real
  targets.

**What the generic rule does wrong here.** It sheds Primalcrux (6), Silvos and Garruk (6), then Gigantosaurus (5): the
best threats first.

### Buckets and quotas
1. **DEAD (no slot):** a second Thrun, Silvos or Garruk while a copy with the same name is ours (legends).
2. **LANDS:** board + hand to 5 (Gigantosaurus is {G}{G}{G}{G}{G}); keep 2 in hand while the board has fewer than 3.
   Colour is never an issue: every land makes {G}. Among surplus lands a Forest sheds before Mosswort Bridge (the
   free play is easy at 10 power), unless the hand holds no other Forest for Arbor Elf or Utopia Sprawl.
3. **ACCELERANTS:** up to 2 while sources < 6, preferring Arbor Elf > Wild Growth > Utopia Sprawl (card scores +0.54,
   +0.32, +0.24). Arbor Elf untaps a Forest, so with a land Aura on it, it gives 2-3 mana.
4. **THREATS.** The catch-all. A **floor of 2**. Value rank, best first (an AGENT DRAFT for the USER to amend):
   1. Gigantosaurus.
   2. Primalcrux (at least 6/6, more with green permanents out; USER 2026-12-20: *"It should always be at least a 6/6
      and typically bigger"*).
   3. Primordial Hydra.
   4. Silvos.
   5. Leatherback Baloth.
   6. Thrun.
   7. Garruk (his -3 puts a fatty from hand for free).
   8. Kalonian Tusker.
   9. Kitchen Finks.
   10. Indrik Stomphowler.
   11. Forgotten Ancient.

   Distance demotes in classes, as for Firebreathing.
   * Indrik is low because its ETB must destroy one of OUR artifacts or enchantments whenever we have one; the
     opponent never has any.
   * Forgotten Ancient is a 0/3 that grows slowly in goldfish (card score -0.16).
5. **ENABLERS** (behind the floor): 1 Lightning Greaves (net of board) while a 5+ MV threat is kept, then 1 Rancor. A
   second Greaves is overflow (Equip {0}, so one moves). Overwhelming Stampede ranks after Rancor.
6. **EXPLORATION:** kept only while the hand holds 2+ lands beyond this turn's drop and board lands < 5. Otherwise it
   is overflow, shed first among live cards. USER 2026-12-20, on Indrik's target: *"I would always drop Exploration
   first since we already have 5 mana and the curve tops out at 6"*.

### Ladder (most protected first)
1. Land 1.
2. Land 2.
3. Accelerant 1.
4. Threat 1.
5. Land 3.
6. Threat 2.
7. Accelerant 2.
8. Land 4.
9. Enabler 1 (Greaves / Rancor).
10. Threats 3+.
11. Land 5.
12. Exploration (when it qualifies).
13. Enabler 2, Stampede.
14. Surplus accelerants.
15. Surplus lands.
16. A second Greaves.
17. Exploration (when it does not qualify).
18. DEAD.

### State promotions (visible only)
* **Haste:** Greaves moves just behind Threat 1 while a 5+ MV threat is castable next turn and no haste source is on
  our battlefield (Gigantosaurus with haste is 10 damage at once).
* **Stampede:** it moves above Threats 3+ while we control 2+ creatures that can attack next turn.
* **Indrik:** it falls to the bottom of the threats while our battlefield holds Lightning Greaves or a land Aura on a
  needed source (its ETB would destroy one). With only Rancor or Exploration out it keeps its rank (Rancor returns;
  Exploration is the USER's first target).

### Pre-game (bottoming)
* Inert: the legend rule, the haste promotion, Stampede, Indrik's board test. Greaves still needs a kept 5+ MV threat
  (that reads the hand).
* Live: the Exploration test (it reads lands in hand).

### Examples
* *Bottom 1:* Forest, Forest, Arbor Elf, Gigantosaurus, Gigantosaurus, Rancor, Indrik Stomphowler.
  Bottom: **Indrik Stomphowler** (Threats 3+, rank 10).
* *Bottom 2:* Forest x4, Exploration, Primalcrux, Kitchen Finks. Keep: three Forests, Primalcrux, Finks.
  Bottom: **Exploration, then Forest #4**. Exploration qualifies (4 lands in hand), but its slot (12) is below
  Land 4 (slot 8), so it goes first.
* *Bottom 1:* Forest, Forest, Forest, Utopia Sprawl, Lightning Greaves, Lightning Greaves, Kalonian Tusker.
  Bottom: **Greaves #2**.

Classification by params: `pt_equals_devotion_color`, `enters_with_x_plus_counters` and plain creatures (threats);
`etb_destroy_artifact_enchantment` (Indrik); `is_land_aura` / `mana_requires_land_subtype` (accelerants);
`static_extra_land_drops` (Exploration); equipment haste (Greaves); `resolve_team_pump_greatest_power` (Stampede);
`to_graveyard_from_battlefield_return_to_hand` (Rancor).

---

## Enchanted Evening

**This deck is PARKED** (USER rulings 26 / 27, 2026-11-26; `Enchanted Evening.modes.json` sets `goldfish: false`). It
has no regression rows and no bottoming cost in the suite today. The USER: *"Enchanted Evening should only use the new
mode and 1v1 once they is built."* Its value here is as the **1v1 / control bottoming stopgap** the USER described
for 1v1 (bucket-bottoming-test-lever.md, "1v1 / control").

A USER-amended draft already exists: `docs/design/enchanted-evening-discard-buckets.md` (2026-11-26, AI draft with
USER answers, NOT built). **That document stays the policy.** This section only records what has changed since and
how it behaves pre-game. Do not re-derive it.

### Corrections to the 2026-11-26 draft
* **The list counts in that draft are wrong.** It lists 1 Parallax Wave, 4 Idyllic Tutor and 2 Oblivion Ring. The
  real list (`decks/Enchanted Evening/Enchanted Evening.cod`, unchanged since it was parked; the lock design doc
  agrees) has **4 Parallax Wave, 2 Idyllic Tutor, 1 Oblivion Ring**.
  * Effect: the LOCK bucket's "1 of each" now leaves up to three spare Waves per hand-plus-board. The draft says
    nothing about them (see question EE-1). Default until answered: a second Wave goes in BEATDOWN (a 4/4 under
    Opalescence, which is the beatdown amendment's line); a third or later is DEAD.
  * The tutor and O-Ring changes change no rule.
* **Lock credit is not on the shared branch** (it stays on `backup/2026-11-26/ee-analysis-lock`). The type statics are,
  so lands still die under EE + Opalescence. The LOCKED shed (lands first) therefore remains correct card behaviour.

### Pre-game (bottoming)
* LOCKED regime: inert. Nothing is on the battlefield.
* PRE-LOCK quotas: measured against the hand alone.
  * The LOCK slots, the tutor stand-ins and the Presence slot filler all read the hand, so they work as designed.
  * MANA's "5 total with 2 white" reads the hand.
  * Exploration's "3+ kept lands in hand" test reads the hand.
* BEATDOWN's conditions read the board ("EE not ours and an Opalescence ours"). Pre-game, read "an Opalescence ours"
  as "an Opalescence kept in hand". Otherwise a second Opalescence falls to DEAD at every mulligan.
* ANSWER (1 of Calming Verse / Force of Vigor, Verse preferred): unchanged pre-game.

### Example (pre-game)
* *Bottom 1:* Temple Garden, Forest, Utopia Sprawl, Opalescence, Parallax Wave, Parallax Wave, Idyllic Tutor.
  * LOCK: Opalescence and Wave 1. Idyllic Tutor stands in for the missing Enchanted Evening.
  * MANA: 2 lands + Sprawl.
  * Wave 2 goes to BEATDOWN (under the EE-1 default).
  * Bottom: **Parallax Wave #2**. BEATDOWN overflow is the first live card to go, since nothing is DEAD.

---

## Open questions for the USER (play intent only you can supply)

**Firebreathing**
* F-1. Threat rank: Moltensteel Dragon > Inferno of the Star Mounts > Inferno Titan > Skyship Stalker > Akroma? (an
  agent draft from goldfish speed and the profile's card scores).
* F-2. Accelerants: keep one (Bauble > Braid while turn <= 3 > Lens), and a second only after the 5th land? The
  profile scores Braid -0.31 and Lens -0.48. Your s1 / s3 / s7 keeps held Braid. Is Braid better than Bauble in a
  hand with a firebreather?
* F-3. Lightning Bolt: your four bottoms always dropped Bolt before a land, a Bauble or a threat. Should Bolt also go
  before a third threat and a 5th land (the draft), with the lethal-reach promotion as the only exception?

**Cipher**
* C-1. The second payoff: a second Sentinel Tower before Aetherflux Reservoir (draft)? And does Reservoir count as a
  payoff at all in goldfish, given that it wins only at 51+ life? Your cast order puts it first, which is about
  sequencing, not value.
* C-2. Stolen Identity above Last Thoughts when it is castable and a Tower is out (the ledger's flagged doubt). Right?
* C-3. Ponder 1 above the third land (card score +0.49; a second Growth Chamber scores -0.64)?

**Green Stompy**
* G-1. Threat rank: Gigantosaurus > Primalcrux > Primordial Hydra > Silvos > Leatherback Baloth > Thrun > Garruk >
  Kalonian Tusker > Kitchen Finks > Indrik > Forgotten Ancient?
* G-2. Should the threat floor of 2 force one early drop (MV <= 3: Tusker, Baloth, Finks) alongside a fatty when both
  are held? The draft does not; distance alone decides.
* G-3. First enabler: Lightning Greaves (while a 5+ drop is kept) before Rancor?

**Enchanted Evening**
* EE-1. Spare Parallax Waves (the list has 4; the 11-26 draft assumed 1): is a second Wave BEATDOWN (the default) or
  extra lock reach (5 more exile counters), and is a third ever kept?
* EE-2. Should EE's buckets be built now, as the 1v1 / control bottoming stopgap, or wait until the control mode
  exists? The deck is parked and costs nothing in the suite today. Default: wait.

---

## Implementation notes (for after approval)
* One `CleanupDiscardCandidates` override per provider. Each goes behind a `MTG_<DECK>_BUCKET_DISCARD` flag, DEFAULT
  OFF until the USER approves. Each names every hand card and returns through `CleanupDiscardRankingWithOrder`, so
  staged and required pieces stay protected.
* Prefix stability: Firebreathing's lethal-reach promotion and Cipher's Chamber caveat read the hand, so those two
  providers declare `CleanupDiscardShedStable() = false`. Green Stompy's Exploration test also reads the hand
  (unstable). Enchanted Evening was already per-shed in its draft.
* Validation per 5i: rule-vs-searched labels on Cipher, the only deck with real sheds. Firebreathing and Green Stompy
  get the `MTG_SHED_WORST` bound for the rollout cleanup. Then the four-arm bottoming comparison from
  bucket-bottoming-test-lever.md (clairvoyant, blind, bucket, confounded) in Standard and 2HG.
