# Dragonstorm: duel stage 1 -> 2 (2027-01-02)

Branch `wip/idea-s2-dragonstorm`, based on `wip/ctl-int13ke` (9e201dfc89). Written by an idea agent under
`logs/duel/ideas/STAGE2-BRIEF.md` / `IDEAS-BRIEF.md`: this was inference only (no builds, no games). The code is
syntax-checked through the lane (section 4 gives the result) and has not been built or run. The parent integrates it.

Deck: `decks/Dragonstorm/Dragonstorm.cod`. It is mono-red. Rituals (Rite of Flame, Desperate Ritual, Pyretic Ritual,
Seething Song, Irencrag Feat), Lotus Bloom, Ruby Medallion, storage lands (Mercadian Bazaar, Dwarven Hold) and
Sandstone Needle power Dragonstorm, Apex of Power and hard-cast Dragons (Scourge of Valkas x3, Lathliss, Utvara x2,
Kolaghan, Karrthus). It has no sideboard and no interaction of its own: everything this deck does in a duel is a race
against what the other side does to it.

"The set" here is the combined 10: EE, Stompy Surprise, Merfolk, Unpredictable Cyclone, Midrange Burn (MBurn), plus
Delver Counterspell, 8 Rack, Dragonstorm, Mill and White Knights.

## 0. Summary

**Coded (commit `ec40b7d1a6`, plus the fixes in section 4):**
- **S1, storm counts every caster** (CR 702.40a). Before this, a spell the opponent cast on our turn never reached our
  storm count. The exchange's casts are now counted, and a storm spell's count is fixed when it is cast.
  `MTG_DUEL_STORM_ANY_CASTER`, default ON, as a rules fix.
- **S2, a countered Dragonstorm still puts its copies' Dragons** (CR 707.10). Before this, countering Dragonstorm
  stopped every Dragon. `MTG_STORM_COPIES_SURVIVE_COUNTER`, default ON, as a rules fix.
- **The `DragonstormDuel` provider**: the combo pieces (DS-P1), this deck's own threat tiers (DS-P2) and the
  early-land thresholds (DS-P3). Nothing in it restricts or orders our own options. `MTG_DUEL_DSTORM_DECLARE`,
  default ON: these are declarations the opponent reads and orders only (the StompyDuel / DragonsDuel precedent).
- Unit test: `test/unit/test_duel_dragonstorm_stage2.cpp`.

**Top findings not coded** (ranked in section 6):
1. Scourge of Valkas's "any target" always goes to the face, for every ETB pinger. A cross-deck engine item.
2. The active side cannot use a mana ability or an instant ritual in response. It cannot sacrifice Lotus Bloom to
   Force of Vigor, or ritual to pay Spell Pierce's {2}. A cross-deck engine item.
3. The opponent's beyond-horizon counter rule counters only mana value 4+. Together with S2, the forecasts now
   misjudge what countering does against storm. A cross-deck item for the counter decks' owner.

**Defaults to check against the brief.** The IDEAS-BRIEF says default ON only for a lossless reuse or sound fold. The
set-11 FIX-BRIEF says `EnvOn(..., true)` for a sound fix. I followed the FIX-BRIEF for S1 and S2 (rules corrections;
leaving them off keeps a known rules bug in every storm duel) and for the provider's declarations (orders only). The
parent should flip them if it reads the brief the other way: each is one `EnvOn` default.

## 1. Card table

Verdicts: **M** modelled / **P** partial / **X** missing / **W** wrong (before this branch). "Opp models" = what the
OTHER side must know about the card (its forecast of our turn, its provider, blocks, removal and counter targets).

| Card (n) | Duel behaviour goldfish never exercised | Opp models | Verdict | Where |
|---|---|---|---|---|
| Dragonstorm (4) | Storm counts every spell cast this turn by either player, including the opponent's responses on our turn. The copies are not cast, so a counter on the original costs one Dragon. Its search + shuffle feeds Cosi's Trickster and makes Archive Trap free | A counter target (mana value 9). Since S2, countering it costs us only ONE Dragon, and the counter should go on the chain instead | was **W** (count: opponent spells missing; a counter stopped every Dragon). **M** after S1 + S2. Individual copies can't be countered (stated approximation) | `EffectHandler.cpp` tutor_to_battlefield; `TurnSolver.cpp` apply_one; `GameEngine.cpp` ResolveStack countered branches; `SpellEffects.h` ResolveStormCopiesOfCountered; `DuelExchange.cpp` NoteExchangeCast |
| Scourge of Valkas (3) | "Any target": it can kill a lord, Delver, Lavamancer, Pack Rat, or hit Chandra. A 4/4 flying blocker. The pings are damage (Elderscale Wurm's floor applies). Each ping is a trigger the opponent may answer | A removal target (T1, DS-P2). A flyer in the block search | **X** (always goes to the face, `SpellEffects.h:17807` FireEtbWatchers step 2). **W**: dealt as life loss, so Elderscale's floor is skipped. **P**: triggers resolve inline, with no window | cross-deck X-DS1 (section 5) |
| Dragonlord Kolaghan (1) | "Whenever an opponent casts a creature or planeswalker spell with the same name as a card in their graveyard, that player loses 10 life." Live against every creature deck (Merfolk lords, Stompy elves, Knights, Delver, Pack Rat, Crabs) | Their provider should avoid recasting a dead creature's name while Kolaghan is out | **X** (no param; its note says "inert") | cross-deck X-DS4 |
| Karrthus (1) | "Gain control of all Dragons": live only against an opposing Dragon. In the set, that is a Phantasmal Image copying one of ours, or a Mutavault (all creature types) animated at that moment. "Untap all Dragons" is deferred | - | **X**, negligible (no Dragon in the other 9 lists; Image copies are rare) | record only |
| Utvara Hellkite (2) | A 6/6 per attacking Dragon; the tokens block | T0 while another Dragon is out (DS-P2). The block search | **M** | attack_per_matching_creates_tokens |
| Lathliss (1) | 5/5 tokens; team firebreathing | T1 (DS-P2) | **M** | etb_other_subtype_creates_tokens |
| Apex of Power (4) | Countered: no exile, no mana. The exiled seven are public | A counter target (mana value 10) | **M** (the resolution-only branch is skipped on every counter path) | `EffectHandler.cpp:861`, apply_one |
| Irencrag Feat (1) | "You can cast only one more spell this turn" binds only us. The opponent's responses neither break it nor spend it | - | **M** by construction (`casts_remaining_this_turn` is touched only at our own cast sites). S1 deliberately leaves it alone | `AIEngine.cpp:16188`; `NoteExchangeCast` |
| Desperate / Pyretic Ritual, Seething Song (12, instants) | Instant speed: cast in response to Spell Pierce's or Hexcatcher's tax to pay it, or in response to a counter on a ritual to keep the chain alive | A counter target (the chain breaker) | **X** (the active side's answer menu has counters, regeneration and hexproof only: `OpponentResponses.cpp:5174`) | cross-deck X-DS2 |
| Rite of Flame (4) | Counts Rites in EACH graveyard (the opponent never plays one) | - | **M** | ritual_float_gy_self_bonus |
| Lotus Bloom (4) | Suspend is public (time counters). The off-suspend cast is a counterable spell. On the battlefield, sacrifice it for mana in response to Force of Vigor, Terastodon or an O-Ring | A combo piece (DS-P1) and a threat (T1, DS-P2). A suspended Bloom cannot be targeted | **M** on the wire (`DuelWire.cpp:604`). **P**: the opponent's real-state PublicView lacks `suspended`. **X**: the off-suspend cast has no stack (in our favour). **X**: no sacrifice in response | `SpellEffects.h:40457` CastOffSuspend; cross-deck X-DS2 |
| Ruby Medallion (3) | A target for Force of Vigor, O-Ring, Terastodon and Ulamog's cast trigger | A combo piece (DS-P1), T1 (DS-P2) | **M** | reduces_spell_color |
| Mercadian Bazaar (4) / Dwarven Hold (1) | Nonbasic (Price of Progress). Islandized by Spreading Seas or Tide Shaper, the land makes one {U} and its counters are stranded. Land destruction (Terastodon, Ulamog, the EE sweep) | Storage counters are public (wire `storage_counters`). T3 with counters (DS-P2) | **M** (islandize: `PermanentManaYield` `SpellEffects.h:49419`) | - |
| Sandstone Needle (4) | Nonbasic; depletion counters are public | T3 with counters left (DS-P2) | **M** (the `counters` list crosses the wire) | - |
| Unclaimed Territory (2) | Nonbasic; its coloured mana is creature-only | - | **M** | colored_creature_only |
| Mountain (9) | Basic (no Price of Progress) | - | **M** | - |

**Hidden information: what the opponent must model to see a combo turn coming.** The opponent's forecast of our turn
runs our whole engine on a sampled hand: `ScratchForecast` (`DuelSplit.inc:890`) attaches the model of our provider, and
`PlayForecast` (`DuelRunner.cpp:4723`) plays a real GameEngine + TurnSolver turn. So rituals, floating mana, Lotus Bloom
and the storage lands are all in it. It is not a land-count estimate. The public inputs are all on the wire:
- our hand size;
- Lotus Bloom's suspend with its arrival turn;
- storage and depletion counters;
- Ruby Medallion;
- our storm count, as `spells_cast`, and now `exch_casts`.

The hidden part is the K-sampled hand (`DeterminiseSample`). The USER's references put the go-off turn at a median of
7 cards in hand (after the draw), at turns 3-5, with Lotus Bloom arriving on turn 4 in 14 of 39 games. So "Bloom arrives
next upkeep and they hold 6+ cards" is the public tell, and the forecast samples already see it. What the opponent did
NOT have was a combo-piece declaration (DS-P1 adds it) or threat tiers for our permanents (DS-P2 adds them).

## 2. Pairing table (the other 9)

"Engine" is the verdict on this branch (after S1/S2).

| Opponent | What matters | Engine |
|---|---|---|
| **Delver Counterspell** | Counterspell / Dismiss / Memory Lapse / Cryptic / Sublime on any ritual or payoff. Spell Pierce's {2} tax on noncreature spells. Baral's cost cut + loot. Delver as a 3/2 flying blocker. S1: their response spells now raise our storm count. S2: a counter on Dragonstorm costs one Dragon | Counters on rituals are modelled (`CounterOptions`, `OpponentResponses.cpp:2046`). Tax is paid from untapped and floating mana only; a ritual in response to pay it is missing (X-DS2). Sublime's ability-counter mode has nothing to target (no storm trigger object): provisional, moot after S2. The forecast counters only mana value 4+ (X-DS3) |
| **8 Rack** | Thoughtseize / Inquisition / Raven's Crime / Wrench Mind / Liliana +1 on our hidden hand (Inquisition takes rituals, Medallion, Bloom). The Rack / Shrieking Affliction punish the empty hand after a chain. Ensnaring Bridge. Dismember / Liliana -2 on a Dragon | Hidden-hand discard: modelled (H1-H6, default ON; the "not offered" notes are stale). Our choice for Raven's Crime / Wrench Mind is a fixed order (`DuelChannel.h:1601`), not the deck's buckets (USER question Q2). Bridge reads 8 Rack's hand size as 0 on our side (an 8 Rack item, `bridge_duel_hand_count`). The pings get around Bridge |
| **Enchanted Evening** | Force of Vigor on Lotus Bloom or Medallion, including pitched in response during our combo turn. Parallax Wave exiling our hasty attackers. O-Ring. The Evening + Calming Verse sweep takes our lands. EE attacks with an animated Wave every turn (USER 12-24) | FoV modelled (`EnchantedEveningDuel.cpp:815`). We cannot sacrifice Bloom in response (X-DS2). Wave in the block windows is modelled; Wave on an attacking Dragon after attacks is modelled only for "creatures that pump the attack" (`EnchantedEveningDuel.cpp:1349`), so hasty Karrthus / Kolaghan attackers may not be considered. No Wave response to Scourge pings (they have no window) |
| **Unpredictable Cyclone** | Remand on Dragonstorm (S2: the copies still resolve; Remand returns the original only). Toxic Deluge on its own turn. Emrakul / Curator as flying blockers. Ulamog's cast trigger exiles Medallion or lands | Remand modelled; S2 applies to it. Deluge only on its own turn (sorcery). Fine |
| **Midrange Burn** | A race. Price of Progress against our nonbasics (up to 11 in the list; typically 3-5 on the battlefield by turn 4). Bolt / Skewer / Magma Jet on a hard-cast Scourge. Chandra -3. Lifegain is not in their list. Swiftspear / Lavamancer / Chandra as Scourge ping targets | Price of Progress at instant speed is modelled (`OpponentResponses.cpp:1208`). Burn on our creatures is one action per window (two Bolts cannot combine on a 4/4: partial, their item). The basics-vs-burn USER rule has no row for us (no fetches; storage lands are "regular nonbasics whenever convenient") |
| **Merfolk** | Vodalian Hexcatcher (counter a noncreature spell unless we pay {1}; flashed or Vialed in response). Sink into Stupor on Dragonstorm or a Dragon. Spreading Seas / kicked Tide Shaper islandize a storage land (and open islandwalk). Phantasmal Image copying a Dragon (and then Karrthus steals it). Cosi's Trickster grows on our Dragonstorm shuffle | Hexcatcher modelled (`:2204`), including the rollout's prediction, which S2 covers (apply_one's `hex_countered`). Sink modelled (the S2 copies apply). Islandize of a storage land modelled. Trickster only on the Vial response path (partial) |
| **Stompy Surprise** | Terastodon on Medallion, Bloom or our lands (we get 3/3s). Hornet Queen deathtouch flyers. Apex Altisaur fights our Dragons. Elderscale Wurm's life floor at 7 against our pings. Vaultborn Tyrant lifegain | Terastodon modelled. With DS-P1, `ComboWithinLandReach` turns true against us, so Terastodon's land-destruction reading is live (the USER's item 8 intent). Elderscale's floor against pings is wrong (pings are life loss; X-DS1) |
| **Mill** | Counterspell / Drown in the Loch (Drown reads our graveyard, which grows during the chain). Archive Trap free after our Dragonstorm search. Surgical Extraction on Rite of Flame or Dragons. Fatal Push on Dragon tokens. Tasha's / Fractured Sanity mill our Dragons | Drown modelled (`:1826`). Archive Trap is never offered on our turn; the search carries to their turn (partial, Mill's M1). Surgical cannot see our graveyard (Mill's item). Fine otherwise |
| **White Knights** | Swords to Plowshares / Unexpectedly Absent on a Dragon (only on their turn today). Basri lifelink. Knights recast after a death (Kolaghan). First strike / flyers vs our Dragons | Their removal is not offered on our turn, so a hasty Dragon is never answered before it attacks (partial, a White Knights W-item). Kolaghan inert (X-DS4) |

Nothing in the other nine lists punishes our chain directly (no "whenever an opponent casts", no one-spell-per-turn
lock). Thalia / Ranger-Captain are in Soldiers, the alternate for White Knights. If Soldiers replaces White Knights, it
adds a noncreature tax on every ritual and a Dragonstorm lock, and those need their own rows.

## 3. The duel provider (`src/ai/duel/DragonstormDuel.{h,cpp}`)

It inherits `DragonstormProvider` unchanged: the USER's ritual order, the Lathliss-first put order, the payoff prunes,
Irencrag's closer rule, the go-off dominance and the cleanup-discard buckets all carry into the duel as they are. What
it adds:

- **DS-P1 `IsLockOrComboPiece`**: Dragonstorm, Lotus Bloom, Ruby Medallion. It feeds the opponent's profile
  (`lock_piece_names`, `relies_on_art_ench`), which is read by:
  - EE's answer density (`EeHandEval.cpp:489`), Cyclone's (`CycloneDuel.cpp:207`) and DeckPrunes' key-noncreature
    reading (`:308`). Force of Vigor / O-Ring value against us goes up.
  - `ComboWithinLandReach` (`DeckPrunes.h:231`). With Bloom's mana value 0 this is true whenever a Bloom is not out,
    which makes Terastodon's land-destruction reading live against a ritual deck ("Terastodon should also be
    considered if it stops the opponent from going off").

  This follows the DragonsDuel / BreachingDragonstormDuel precedent.
- **DS-P2 `ThreatTier`**: the opponent's removal ORDER, behind the USER-adopted `MTG_DUEL_THREAT_ORDER`. An order only:
  every target stays searched.

  | Tier | Permanents |
  |---|---|
  | T0 | Utvara beside another Dragon (the board doubles each attack) |
  | T1 | Scourge (+50) > Lathliss (+40) > Utvara alone (+30) > Kolaghan / Karrthus (+20) > another Dragon (+10); Lotus Bloom (+5) > Ruby Medallion (+4) |
  | T2 | Dragon tokens, by power |
  | T3 | a storage land with counters (10 per counter); a Sandstone Needle with depletion counters left (+15) |
  | untagged | the rest |

  Public information only (names, counters, battlefield), read off projections through `duelprov::BaseName`.
- **DS-P3 `EarlyLandThresholds` {4, 6}**: it matters only when `MTG_DUEL_EARLY_LAND` is on (default OFF for every
  deck). Every land of this list is combo mana. Storage lands bank one counter a turn from the turn after they are
  played, and Needle makes two. The USER's references go off at turns 3-5 and never hold a land. USER question Q1.

**Heuristics proposed up front** (the stage-3 "suggest some up front" step). None is coded; each would be
`EnvOn(..., false)` until data and the USER's agreement.
- **H-DS1. Bait lines against counters.** Perf: none. Quality: real.
  - The goldfish payoff prunes (`MTG_PAYOFF_PRUNE_*`; a ritual is only cast toward a payoff) come into the duel
    through inheritance, and they are sound against a passive opponent.
  - Against Delver, Mill or Cyclone, a ritual or Apex cast as BAIT (to draw a counter, then go off next turn or later
    in the same turn) is a real line the prune removes. It is lossy in the duel.
  - Proposal: a duel-side relaxation against opponents with `has_interaction` and counters in the list, admitting
    one "bait" cast per turn.
  - Needs: reviewer evidence first (checklist 5.1). Until then the inherited prune stands (it is the goldfish default).
- **H-DS2. Redundancy over the kill.** Quality.
  - Against a counter deck, prefer going off with storm above the lethal minimum when it costs nothing. The USER's
    references take the surplus for free in 18/33 games but never plan it.
  - This is an ORDER over equal-outcome lines (a tiebreak: more storm left after lethal), not a prune.
  - Needs: the S2 fix first (with S2, one counter costs one Dragon), then a look at the first Delver games.
- **H-DS3. Put order when the put is not lethal.** Quality.
  - The goldfish put order maximises pings (Lathliss, Scourges, then the rest). When the storm put cannot kill
    (lifegain, a counter took the original, Wave up), the Dragons left on the board decide the race. Put Kolaghan /
    Karrthus (haste) and Utvara (tokens) ahead of extra Scourges once the pings cannot reach lethal.
  - An ORDER on `TutorCandidates`. It must be checked against the viewer's `dragon` multi-pick, which shows the same
    order.
- **H-DS4. Sandbag rituals until the go-off turn.** Perf. The USER never cast a ritual before the combo turn in 33/33
  Dragonstorm games. The goldfish payoff prune already gives this; in the duel, check that nothing else (a "do
  something" bias, the idle-pass rule) pushes a lone ritual out. "Do nothing more" is never pruned; this is only about
  not ADDING pressure to cast a wasted ritual.

## 4. What is coded (commits)

| Commit | Item | Flag (default) | Soundness |
|---|---|---|---|
| `ec40b7d1a6` | S1: `GameState::duel_exch_casts_this_turn` (int16 in duel_fc_src's padding), `StormCount()`, `duel::exch::NoteExchangeCast` called in `Exchange::Act` for both sides and at the four other response-cast sites (`DuelHold.cpp` Walk::ApplyInner and the end-step rule, `DuelRunner.cpp` the active side's one-level answer and the playout counter; commit in section 4a), `StackEntry::storm_count` (in the pad after `cast_copy`) stamped at `CastSpellFromHand` / `PushFreeCast`, apply_one's `storm_at_cast`, wire carriage (`PublicExport::exch_casts`, StackEntry `"storm"`), reset at both turn starts, folded value-gated beside `duel_fc_src` (Dominance + TurnSolver's 4 key builders), `MTG_FCD_GS` list. The DragonstormProvider projection reads `StormCount` | `MTG_DUEL_STORM_ANY_CASTER` (ON) | rules fix; byte-identical outside a duel (the field is 0 and the stamp equals `spells_cast_this_turn`) |
| `ec40b7d1a6` | S2: `ResolveStormCopiesOfCountered` (`SpellEffects.h`) in GameEngine's after-cast countered branch, the forecast counter replay (`t_fc_cast_record`), the control injection, and apply_one's `remand_countered` (the real window + Hexcatcher prediction, not our own Remand chain) | `MTG_STORM_COPIES_SURVIVE_COUNTER` (ON) | rules fix; goldfish never counters (byte-identical) |
| `ec40b7d1a6` | DragonstormDuel DS-P1 / DS-P2 / DS-P3 | `MTG_DUEL_DSTORM_DECLARE` (ON) for P1+P2; P3 only under `MTG_DUEL_EARLY_LAND` (OFF) | declarations / orders |
| `ec40b7d1a6` | Unit test `test/unit/test_duel_dragonstorm_stage2.cpp` (registered in CMakeLists.txt) | - | - |

**S1, why a new field rather than raising `spells_cast_this_turn`.** About 40 readers treat `spells_cast_this_turn` as
"have I cast yet" (`== 0` go-off openings, the fold at `TurnSolver.cpp:124703`, the cast-detection deltas at
`AIEngine.cpp:11790`, `TurnSolver.cpp:94345`). An opponent's Bolt in our upkeep would silently flip those for every
deck. Irencrag's budget must also stay ours alone. The separate field is read only through `StormCount`.

**S1, why a snapshot at the cast.** A response to Dragonstorm itself (the Counterspell that counters it) must not
count (CR 702.40a: "spells cast before it"). The executor resolves off the stack entry, so the count rides the entry.
The rollout resolves inline in apply_one, so a local holds it. An unstamped entry (-1) falls back to the live count.

**S2, stated approximations.**
- The copies resolve AFTER the counter decision rather than before it. The Dragon count is identical, since a counter
  on any object of the storm stack removes one Dragon; only the information the opponent has when it counters
  differs.
- A counter aimed at an individual copy is not offered.
- The copies' puts go through the same `PerformTutorToBattlefield` (provider order, then shuffle), so the ping cascade
  and the lethal projection see them.

**Integrator notes.**
- Confirm `sizeof(StackEntry) == 424` (`DuelWire.cpp:913`) and `sizeof(GameState) == 2264` (`Dominance.h`) at the first
  compile. Both new fields were placed in padding; the lane probe result is below.
- `FcDiagMembers.inc` is "generated"; the new member is appended by hand at the end of `MTG_FCD_GS`.

**Syntax check** (lane, 1 slot, `build/scratch/idea-s2-dragonstorm/syntax.py`): see section 4a.

### 4a. Syntax-check result

PENDING at the time of writing (the lane queue had ~20 tickets ahead). Filled in below when it lands.

## 5. Cross-deck items (need an owner beyond this deck)

- **X-DS1. ETB "any target" pings.** Scourge's `dragon_ping_on_enter` and the shared `etb_damage_any` both collapse to
  the face and deal life loss.
  - Proposal: a provider hook `EtbPingTargetCandidates` (the W1-2 E1 `TapPingTargetCandidates` shape), searched only
    where it can matter: a single hard-cast Dragon's pings, or a wave whose pings cannot reach lethal (when face pings
    are lethal this turn, the face is dominant: a sound fold).
  - Damage instead of life loss, so Elderscale's floor and damage prevention apply.
  - Owner: the engine / duel-core owner. Decks it touches: Dragonstorm, Dragons, Goblins (Siege-Gang), Minotaurs,
    every `etb_damage_any` card.
  - Stage-2 impact here: moderate. Dragonstorm's combo usually kills from the face. The ping matters on the
    hard-cast-Scourge lines (6 of 39 references) against Merfolk lords, Delver, Lavamancer and Pack Rat.
- **X-DS2. The active side's mana abilities and instants in response.** Three gaps:
  - sacrifice Lotus Bloom in response to Force of Vigor / Terastodon / O-Ring (the mana floats for the rest of the
    phase, so on our main phase it continues the chain);
  - cast an instant ritual in response to Spell Pierce / Hexcatcher to pay the tax;
  - cast an instant ritual in response to a counter on a ritual.

  The active side's answer menu (`OpponentResponses.cpp:5174` `AnswerOptions`) offers counters, regeneration and
  hexproof only. A mana ability is not answerable (`Option::answerable = false`), so adding it to the menu needs no new
  exchange level. This belongs with the control-response architecture (`duel-control-response-architecture.md`,
  answers). Elves, Cyclone (Lotus Petal?) and any ritual deck share it.
- **X-DS3. The counter decks' model of storm.** Beyond the horizon, the opponent's forecast counters only mana value 4+
  (`OpponentResponses.cpp:5665-5703`), so it always aims at Dragonstorm / Apex / Irencrag and never at a ritual.
  After S2, countering Dragonstorm at storm N removes 1 of N Dragons, and the strong counter is on the ritual whose mana
  the line cannot replace. Delver / Mill / Cyclone's counter priority (Delver's D1 / DC-5 "per-opponent counter
  priority") should get a storm row: against a storm spell, rank the chain's mana bottleneck ahead of the payoff when
  the payoff's storm count is 3+. The in-window exchange search already evaluates each counter by forecasting our
  continuation, so this matters for the beyond-horizon rule and the ORDER of counter options. Owner: the Delver agent
  (D1).
- **X-DS4. Opposing cast watchers on projections (Dragonlord Kolaghan).**
  - "Whenever an opponent casts ..." triggers on OUR permanent fire in the OPPONENT's process, where our Kolaghan is a
    definition-less projection ("<name> (opp)").
  - Proposal: a param (`opp_cast_same_name_in_gy_loses_life: 10`) and a reader in `FireOnCastTriggers` that scans the
    other controller's projections by `BaseName`. Both worlds go through that chokepoint.
  - It needs a projection-definition lookup the duel does not have today. Also owed: the P24 `colors_cast_this_turn`
    writer (Veil of Summer), which is deferred to "the duel layer records the other side's casts" and could sit next
    to `NoteExchangeCast` (it is the same event).
  - Owner: duel-core. Low value here (1 Kolaghan, usually arriving on the kill turn). Soldiers' Esper Sentinel /
    Thalia would be the same watcher class if Soldiers joins.
- **X-DS5. Lotus Bloom's off-suspend cast has no stack** (`CastOffSuspend`, "There is no stack here"), so it cannot be
  countered. This is a rules gap in our favour: Bloom arriving at upkeep is a spell the opponent may counter. Any
  suspend deck (MBurn's suspended burn, if any) shares it. Owner: duel-core, low priority.
- **X-DS6. `PublicView` lacks `suspended`.** The opponent's forecasts see our suspended Bloom (via the export), but its
  real-state provider does not. Harmless today: no provider reads it. Add it when one does.

## 6. What remains, in order

1. Fill in section 4a; fix anything the syntax check finds.
2. Parent: integrate `ec40b7d1a6` and build. Run the new unit test and the existing Dragonstorm tests
   (`test_dragonstorm_*`): goldfish byte-identity is expected.
3. Stage 2 sanity for Dragonstorm (CPU, after the current 5 reach stage 3): the 9 pairings x both seats x a few deals,
   then the agent review with the checklist below.
4. X-DS2 (mana abilities / instants in response), with the control-response owner.
5. X-DS1 (ETB ping target axis), with the engine owner.
6. X-DS3 (the counter decks' storm row), with the Delver agent.
7. H-DS1..H-DS4 per review evidence. X-DS4..X-DS6 when an owner takes them.

## 7. Review checklist (first games of each pairing)

Global, every pairing:
- Storm count at Dragonstorm's resolution equals our spells plus the opponent's spells cast this turn before it.
  Trace: the put count (max_puts) against the log's cast lines.
- Whether a countered Dragonstorm put `storm - 1` Dragons (look for the "storm copies still resolve" event).
- We never cast a lone ritual on a non-go-off turn. Go-off turn and hand size versus the USER references (median T4,
  7 cards).
- Lotus Bloom suspended on turn 1 whenever it is in the opener (14/14 in the references).

Per pairing:
- **Delver**: which spell their counters hit (ritual vs Dragonstorm vs Apex). Whether we go off into open blue mana or
  wait. Spell Pierce tax: did we keep {2} floating (can we?). Memory Lapse on Dragonstorm then recast: the storm count
  resets to this turn's casts. H-DS1 evidence: a game lost where a bait line would have won.
- **8 Rack**: which cards their discard takes (Dragonstorm / Bloom / Medallion first?). Our Raven's Crime / Wrench
  Mind discards (the fixed order, Q2). The Rack damage after a failed chain. Bridge: the pings still kill through it.
- **EE**: Force of Vigor on Medallion / Bloom during our combo turn, and whether we would have sacrificed Bloom in
  response (X-DS2). Parallax Wave on our hasty Dragons after attacks (EE's Wave window is "creatures that pump the
  attack" only). The Evening sweep's timing versus our storage lands.
- **Cyclone**: Remand on Dragonstorm (S2: copies resolve, the original returns to hand). Remand on Apex. The race
  speed versus Cyclone's Emrakul turn.
- **MBurn**: Price of Progress damage against our nonbasic count; did we play a Mountain over a storage land when the
  storage land would not be used by the kill turn (no rule says to: search). Burn on a hard-cast Scourge. The life
  race: the combo at low life.
- **Merfolk**: the Hexcatcher tax on rituals and on Dragonstorm (we must keep {1}). Sink into Stupor on Dragonstorm
  (S2). Spreading Seas on a charged Bazaar (counters stranded). Image copying a Dragon.
- **Stompy**: Terastodon on our lands or Medallion (DS-P1 makes the land reading live). Elderscale's floor against
  pings (X-DS1: wrong today, pings go through the floor). Hornet Queen blockers versus our attack.
- **Mill**: Archive Trap after our Dragonstorm search (free on their next turn). Drown's X from our graveyard during
  the chain. Milled Dragons shrinking the put.
- **White Knights**: Swords on a hasty Dragon only on their turn. Whether a Knights recast after a death happens
  while Kolaghan is out (X-DS4: it should cost them 10).

**Fixture scenarios worth unit tests** (beyond the ones coded):
1. *Storm through a response* (S1 end to end): our turn, storm 2, we cast Dragonstorm; Merfolk's Hexcatcher (flash
   cast = `cast_def`) counters it unless we pay {1}; we pay. Expect: 3 Dragons put (ours 3 incl. Dragonstorm; the
   Hexcatcher cast came AFTER Dragonstorm, so it does not count). Variant: the opponent casts Lightning Bolt in our
   upkeep: storm +1 at Dragonstorm's resolution.
2. *Counterspell on Dragonstorm at storm 4* (S2 executor path): GameEngine ResolveStack with a `t_priority` stub that
   sets `site.countered`. Expect 3 Dragons and Dragonstorm in the graveyard. The apply_one twin uses the Hexcatcher
   prediction (`hex_countered`) with an unpayable {1}: 3 Dragons.
3. *Force of Vigor on Lotus Bloom mid-combo* (X-DS2, once built): expect the answer "sacrifice Bloom for three red"
   on the menu, and the chain continuing with the floated mana.
4. *Memory Lapse on Dragonstorm, recast the same turn*: the recast's storm counts every cast this turn (the first
   cast included, CR 702.40a), and the copies of the first cast still resolved.

## 8. USER questions (each with the default taken)

- **Q1. Dragonstorm's early-land thresholds {4, 6}** (DS-P3; used only when the early-land prune is on, default OFF for
  all decks). Always make the land drop below 4 lands, below 6 unless a land-drop punisher, hold freely from 6. Why:
  every land is combo mana (storage lands bank a counter a turn from the turn after they enter, Needle makes two), and
  the USER's references never hold a land. Default taken: {4, 6} coded; inert until the prune is adopted. (Under the
  01-02 ruling these should count MANA, not lands; the mana-counting rewrite is another agent's, s12fix-manaland. For
  this deck, storage counters make "mana" and "lands" diverge by turn 4.)
- **Q2. Our discard choices against 8 Rack's owner-choice discard (Raven's Crime, Wrench Mind, Liliana's +1).** Today
  they use a fixed order (`DuelChannel.h:1601`), not this deck's discard buckets. The USER owns the discard buckets,
  which are also the keep model (12-26 doctrine). Proposed duel order for Dragonstorm: keep Dragonstorm and enough
  rituals for storm 3, then Lotus Bloom / Medallion. Shed extra Dragons first (hard-cast Dragons are the backup plan
  in 6/39 references), then excess lands past 5, then the 4th+ ritual. Default taken: none coded (the fixed order
  stands) until the USER rules; the goldfish cleanup buckets are unchanged.
