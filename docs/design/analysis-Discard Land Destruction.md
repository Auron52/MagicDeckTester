# Analysis ledger: Discard Land Destruction (2026-12-28, tag discardld)

USER list `decks/Discard Land Destruction/Discard Land Destruction.cod` (from `wip/new-decks-20261228`). Branch
`wip/ctl-discardld` (base origin/feature/control-mode 964e04b20). Research drafts, README and draft-index rows:
`logs/control-decks/Discard Land Destruction/`. USER questions: `docs/design/control-decks-user-questions.md`,
section "Discard Land Destruction" (DLD-0 .. DLD-6). Everything below the card work is INFERENCE (card text + code
reading): no game has been played, no build has run (USER 2026-12-28: CPU work only on the combined branch at the end).

## 0. Status

| Stage | State |
|---|---|
| Stage 1 coverage | 9 missing: Consuming Vapors, Rain of Tears, Victim of Night, Rancid Earth, Sinkhole, Liliana Vess, Helldozer, Hypnotic Specter, Tourach Dread Cantor |
| Stage 2 research | 9 drafts (4 Opus research agents), oracle from Scryfall |
| Implementation | all 9 cards, 4 Opus implementation agents on `wip/ctl-discardld-{a,b,c,d}`, cherry-picked here; Parallax Wave protection fix added at integration |
| Unit tests | `test_ctl_discardld_{a,b,c,d}.cpp` (11 + 17 + 12 + 10 cases), `test_ctl_routing.cpp` row; WRITTEN, NOT YET COMPILED OR RUN |
| Syntax check | every touched TU passed `g++ -fsyntax-only` per branch; on the merged tree: DecisionProviders.cpp, DuelProviders.cpp, DiscardLandDestructionDuel.cpp, GoldFishRunner.cpp, EffectHandler.cpp, AIEngine.cpp, TurnSolver.cpp, test_ctl_routing.cpp, test_ctl_discardld_c.cpp, test_ctl_discardld_b.cpp, Blocking.cpp, EnchantedEveningDuel.cpp all OK (syntax only: no link, templates not instantiated) |
| Routing | own provider `DiscardLandDestructionProvider` + `DiscardLandDestructionDuel` |
| Build / unit run / goldfish identity / duel sanity | DEFERRED to the parent's one combined build (section 8) |

## 1. Deck plan

**Mono-black disruption: deny mana, strip the hand, win with evasive or undercosted threats.** 22 Swamp +
2 Dimir Aqueduct + Strip Mine (25 lands) + 4 Dark Ritual.

- **Turn 1 (Ritual):** Swamp, Dark Ritual into Hypnotic Specter (the classic T1 Specter), or Hymn to Tourach, or
  Ritual + Sinkhole + (Tourach unkicked). Without Ritual: Tourach unkicked (2/1, pro-white).
- **Turns 2-4: mana denial.** Sinkhole (BB), Rain of Tears / Rancid Earth (1BB), Strip Mine, and from turn 6 Helldozer
  (6/5; BBB+T per land, untapping on a nonbasic). Four LD spells + Strip Mine against a 20-22-land opponent is about
  one land per turn on turns 2-5 when drawn: the target is to keep the opponent below its key cost (EE's 4-5 drops,
  Cyclone's 5-mana Cyclone, Stompy's Natural Order at 4) while the clock runs.
- **Hand attack.** 4 Hymn (2 random), Mind Twist (X random; the late mana sink), Specter (1 random per hit), kicked
  Tourach (2 random), Liliana Vess +1 (their choice). Tourach grows +1/+1 per card the opponent discards, from ANY
  source (our discard, their cleanup discard, cycling, Street Wraith, madness).
- **Threats.** Specter 2/2 flier, Tourach (pro-white: Oblivion Ring / Parallax Wave can't touch it; EE's white
  removal is all it has), Helldozer 6/5. Liliana Vess: +1 discard engine, -2 tutor any card to the top (the missing
  Sinkhole / Hymn / Helldozer), -8 reanimate every creature card from both graveyards (Specters, Tourachs, and the
  opponent's Craterhoof / Emrakul... note Emrakul shuffles back on reaching a graveyard, so it is rarely there).
- **Removal.** Victim of Night (instant; can't hit Zombies: our Helldozer is safe, opposing Zombies none in the small
  set), Go for the Throat (instant, nonartifact), Consuming Vapors (edict + life = toughness, rebound: two edicts).
- **Card advantage.** Phyrexian Arena (careful vs Burn: 1 life / turn).
- **Rancid Earth at threshold** (7+ cards in OUR graveyard at resolution): destroy the land AND 1 damage to each
  creature and each player. Kills X/1 elves (Stompy's 12 dorks), Merfolk without a lord, Swiftspear; also our unkicked
  Tourach (2/1 without counters). Graveyard fuel: every resolved sorcery / instant, Strip Mine, dead creatures,
  our own cleanup discards.

**Why the order "Tourach before discard" matters:** Tourach's counter trigger needs Tourach on the battlefield when the
discard happens. Tourach (kicked, two random) then Hymn (two random) = a 6/5 on turn 4-5.

**Why owner-choice discard before random discard (Liliana +1 before Hymn):** the opponent sheds its WORST card,
which concentrates the hand's quality for the random hits that follow. Worked example, hand {G, G, B, B}: +1 first
(they drop B), then Hymn takes 2 of {G, G, B}: E[good cards lost] = 4/3. Hymn first: E = 1, then +1 takes a good
card only if both B were already gone (1/6): 7/6. This is NOT X-4's "random before chosen": X-4's "chosen" is OUR
pick (Thoughtseize), which takes their best card; Liliana's +1 is THEIR pick.

## 2. Routing design

- **Own provider, not Swamps'.** Swamps shares only Hymn, Mind Twist, Go for the Throat and Phyrexian Arena; its plan
  (Swamp-count threats Korlash / Nightmare / Lashwrithe, Toxic Deluge / Mutilate sweepers, Worldfire) is a different
  deck, and its future cast order / buckets would misplay LD and the Specters.
- **Signature (names, the ControlDeckProvider convention):** any of Rancid Earth, Helldozer, Sinkhole, Rain of Tears,
  Tourach Dread Cantor. Checked: no decklist under `decks/` (shipping and archived) nor on `wip/new-decks-20261228`
  holds any of them. Hymn, Mind Twist, Hypnotic Specter, Liliana Vess, Victim of Night and Consuming Vapors are
  deliberately NOT terms (generic black staples). Placed after Red Land Destruction's term.
- `test/unit/test_ctl_routing.cpp`: CtlDecks row with the five terms + the embedded 60-card mainboard (the cut test
  removes each term in turn; the "no other decklist reaches a control provider" walk then covers every other list).
  `AllDecisionProviderInstances` and the duel class map both grow by one (test_duel_provider's equality holds).
- `SearchesWalkerCastActivation() == true` on the provider: a completeness opt-in (cast Liliana AND activate the same
  turn); a new deck has no ground truth to move. Only adds lines.

## 3. Provider drafts (USER-OWNED; asked as DLD-0 .. DLD-4; nothing implemented, the deck plays the generic tiers)

### 3.1 Cast order (DLD-0) -- full list, one item per position

Main column per X-1 ("in 1v1, cast in main 1 only when it impacts combat").

| # | Item | Main | Why |
|---|---|---|---|
| 0 | land drop (Swamp over Aqueduct vs a nonbasic punisher: DuelBase's basics rule) | m1 only if a main-1 cast needs it | |
| 1 | Dark Ritual | with its consumer | mana precedes the spell it pays for |
| 2 | Tourach, Dread Cantor (kick searched) | m2 | on the battlefield before every discard this turn |
| 3 | Liliana Vess (cast) | m2 | before the discards so the +1 can lead |
| 4 | Liliana Vess +1 at the opponent | m2 | owner-choice before random (section 1) |
| 5 | Hymn to Tourach | m2 (m1 when its reveal-by-discard changes this turn's attack: never in the small set, so m2) | |
| 6 | Sinkhole | m2 | after the discards: a discarded land in their hand changes which land is the bottleneck |
| 7 | Rain of Tears | m2 | |
| 8 | Strip Mine (activation, own turn) | m2 | after the spells that need its mana |
| 9 | Rancid Earth | m1 at threshold when the sweep clears a blocker / kills a blocker-to-be; else m2 | spent after Sinkhole / Rain so it is kept for threshold |
| 10 | Hypnotic Specter | m2 | |
| 11 | Helldozer (cast) | m2 | |
| 12 | Helldozer activation | m1 when the target is nonbasic (it untaps and can still attack); else the opponent's upkeep (off-turn) | |
| 13 | Victim of Night | m1 / combat when it removes a blocker; else the opponent's turn | instant |
| 14 | Go for the Throat | same as 13 | |
| 15 | Consuming Vapors | m1 when the edict removes the only blocker; else m2 | |
| 16 | Phyrexian Arena | m2 | |
| 17 | Mind Twist | m2 | the X sink last: every cheaper card first, X = what is left |
| 18 | Liliana Vess -2 | m2 | only when no +1 is worth more |

Exceptions drafted: **E1** vs a nonbasic punisher (Price of Progress), Aqueduct is played only when it does not leave
a second nonbasic on the battlefield. **E2** Rancid Earth before Sinkhole when we are at threshold and an X/1 is on the
opponent's side (the sweep is the point). Default: the generic tiers. Lever (when built): `MTG_DLD_CAST_ORDER`.

### 3.2 Land-destruction target ORDER per opponent (DLD-1; an X-6 extension, a provider ORDER, nothing removed)

The target stays SEARCHED (one cast / activation variant per land identity class). The default today is the shared
order already in the base provider (the opponent's only source of a colour, a nonbasic utility land, untapped, the
rest; fetches last). Per-opponent refinements:

- **Enchanted Evening:** 1 a Forest carrying Utopia Sprawl / Wild Growth (the aura dies with it: 2 mana and a card),
  2 their only white source (Temple Garden, Sunpetal Grove, Plains; W is in Opalescence, Wave, Evening), 3 any other
  Temple Garden, 4 untapped Forest, 5 an uncracked fetch last (the engine cannot crack it in response: gap G2).
- **Stompy:** all 13 lands are basic Forests (+ Turntimber Symbiosis's land face, nonbasic). Turntimber first for
  Helldozer (untap), else untapped Forest. LD is weak here (12 mana elves): Rancid Earth's threshold sweep and the
  removal are the real plays.
- **Merfolk:** 1 their only green source (Botanical Sanctum, Waterlogged Grove, Unclaimed Territory naming Merfolk:
  Kumena's Speaker / Mistbinder need G), 2 Unclaimed Territory, 3 Secluded Courtyard, 4 other nonbasics, 5 Island.
  Aether Vial keeps deploying regardless: LD matters less than the removal.
- **Unpredictable Cyclone:** 1 their only red source (Mountain, Steam Vents, Blood Crypt, Cascade Bluffs, Xander's
  Lounge: Cyclone is {3}{R}{R}, Seething Song {2}{R}), 2 an uncracked Myriad Landscape (two lands later), 3 Steam
  Vents / Watery Grave, 4 Island; Scalding Tarn last.
- **Midrange Burn:** 1 Fiery Islet (nonbasic: Helldozer untaps; also its draw ability), 2 untapped Mountain. LD is
  the lowest-value spell here (their curve is 1-2 mana).

### 3.3 Discard ordering (DLD-2)

Every discard in the deck except Liliana's +1 is RANDOM (Hymn, Mind Twist, Specter, kicked Tourach): there is no
target order to give. What remains: (a) the cast order of random vs owner-choice (section 1: owner-choice first);
(b) Liliana's +1 TARGET (searched; self target withheld by `OffersDiscardSelfTarget` unless our hand is empty and
the discard is free -- default kept plain: opponent only); (c) the opponent's own choice is modelled by ITS provider's
discard ranking (gap G9).

### 3.4 Our own discard buckets (DLD-3; cleanup discard and mulligan bottom)

Quotas filled first, net of board; sub-buckets fungible upward; within a bucket shed by distance-to-playable.

| Bucket | Quota | Cards (sub-buckets, best first) |
|---|---|---|
| Lands | 4 (net of lands on the battlefield) | Swamp > Dimir Aqueduct > Strip Mine (Strip Mine is also LD: kept by the LD bucket when that one is short) |
| Fast mana | 1 | Dark Ritual |
| Threat | 2 | Hypnotic Specter > Tourach > Helldozer (Helldozer drops below once 6 lands are out of reach) |
| Hand attack | 1 | Hymn > Liliana Vess > Mind Twist |
| Mana denial | 2 | Sinkhole > Rain of Tears > Rancid Earth (Rancid Earth moves to first at 5+ graveyard cards) > Strip Mine |
| Removal (scaled per opponent: 2 vs Stompy / Merfolk / Burn, 1 vs Cyclone, 0-1 vs EE) | 1-2 | Victim of Night > Go for the Throat > Consuming Vapors |
| Card advantage | 0 (1 vs a slow opponent: EE, Cyclone) | Phyrexian Arena |

Diminishing returns per bucket: the 3rd LD spell and the 3rd Hymn are worth less than the first removal against a
creature deck.

### 3.5 Mulligan (DLD-4; USER doctrine 2026-12-26: through the buckets, no hand-written keep rule)

Bottom = the bucket shed above. Keep = bucket fill of the 7 vs the expected fill after a mulligan (the stopgap), with
interaction values scaled per opponent as in 3.4. Expected outcomes: keep 2-4 lands with any two of {Ritual + 3-drop,
Hymn, LD, Specter/Tourach}; ship 0-1 landers without Ritual and 5+ landers without a threat or Hymn.

## 4. Matchups (the duel small set) -- inference

Read with the gap list in section 5: until the hidden-hand route lands, every DISCARD effect is a no-op in the duel,
so the deck plays as "LD + three threats + removal", much weaker than its real self.

- **Enchanted Evening (enchantress; Opalescence beaters under Parallax Wave; 21 lands, 13 nonbasic + 8 mana auras on
  Forests).** Our best matchup on paper. LD on an aura'd Forest is a 2-for-1 and strands their 4-5-drops (Evening,
  Opalescence WW); discard strips Evening / Opalescence / Wave. Tourach is immune to O-Ring and Wave (protection from
  white), so EE has no answer to it short of Calming Verse (enchantments only) or Opalescence blockers. Force of Vigor
  kills our Arena. Risk: Opalescence turns their enchantments into creatures that out-size Specter; Victim / GftT /
  Vapors answer those. Expected: favoured, strongly once hidden-hand lands.
- **Stompy Surprise (elf ramp; 13 Forests + 12 dorks into Natural Order / Craterhoof / fatties).** LD is weak (dorks
  replace lands); Rancid Earth at threshold wipes every elf (all X/1) and is the key card; Victim kills a fatty
  (Ghalta, Worldspine Wurm is not a Zombie); Vapors' edict hits their smallest creature (they choose). Hymn on Natural
  Order / Craterhoof is strong (duel: no-op today). Expected: unfavoured, close to even with threshold.
- **Merfolk (lords + Vial; Spreading Seas; Hexcatcher; Sink into Stupor).** Spreading Seas on our Swamp makes it an
  Island: our {B}{B}{B} costs suffer (mono-black) AND their islandwalk lords become unblockable through it. Removal is
  the plan (lords first); Rancid Earth's sweep only kills lord-less 1-toughness Merfolk. Vial makes LD weak. Hexcatcher
  can counter our LD / discard. Expected: unfavoured.
- **Unpredictable Cyclone (Cyclone + cyclers into free Emrakul / Ulamog; Brainstorm, Remand, Toxic Deluge).** Their
  plan needs 5 mana (Cyclone) or Seething Song: LD on red sources is strong; Hymn on Cyclone is strong (Hymn on Emrakul
  shuffles their graveyard back: modelled). Street Wraith cycling feeds Tourach (+1/+1 per cycle). Toxic Deluge kills
  our board; Remand our LD. Expected: favoured if LD lands early.
- **Midrange Burn (18 Mountain + 4 Fiery Islet; Bolt/Chain/Rift Bolt, Swiftspear, Chandra, Price of Progress).**
  Our creatures die to Bolt; LD is low value; Hymn is a 2-for-1 against a hand of burn (duel no-op today); Phyrexian
  Arena and Rancid Earth's self-damage cost life; Price of Progress hits our Aqueducts / Strip Mine (DuelBase's basics
  rule already prefers Swamps). Vapors' life gain matters. Expected: unfavoured.

## 5. Engine gaps found (none is a USER decision; ranked by impact on this deck)

1. **G1 Hidden hand (duel).** Every discard effect is a no-op in a duel: the duel side's state holds no opponent hand
   (`origin/wip/duel-hiddenhand` H1-H6 is the fix; unbuilt). Cards are registered with `IsOpponentDiscardCard` so that
   route picks them up with no further change. Also: Tourach's kicked cast is folded (empty hand) in duels until then.
2. **G2 Fetch in response to LD (duel).** The opponent cannot crack a targeted fetchland (EE 8, Cyclone 4 Tarn + 3
   Myriad) in response; LD on an uncracked fetch over-values LD. Mitigated by ordering fetches last (3.2).
3. **G3 Walker value.** No leaf term values Liliana's loyalty; our blockers defend her only under `MTG_DUEL_PW_LEAF`
   (USER-owned, default OFF).
4. **G4 No hand term beyond the forecast horizon** (8 Rack G4): even with G1 closed, a stripped hand is credited only
   over the forecast's develop turns (H3 hand counterfactual).
5. **G5 Tourach projection:** the opponent's FUTURE discards (cleanup, cycling) are not credited in our lookahead, and
   discards the responder makes by casting its own instants (e.g. Frantic Search) do not cross. Real game unaffected.
6. **G6 Owner-choice model** (LDF-OWNER-DISCARD): the opponent's pick for Liliana's +1 is modelled by a generic
   ranking in our lookahead.
7. **G7 Spreading Seas on our Swamp (checked by reading, no gap):** the duel projection stamps `deck_has_islandize` from a projected Seas (`DuelChannel.cpp:853`, sticky over the wire `DuelProc.cpp:189`), so our mana walk sees the Island type change; a game read in the combined run should still confirm the lost {B}.
8. **G8 Win% objective:** LD/discard value is inevitability, best read on win% (`MTG_DUEL_WINPROB`, USER-owned,
   default OFF).
9. Inert in this deck / disclosed: white Auras can still target Tourach and white NONcombat damage to it is not
   prevented (no such card in the small set); Specter's noncombat damage trigger not wired (nothing here deals it);
   Liliana -8 enters creatures one at a time (no "another creature enters" watcher here); a cascaded Vapors would
   rebound (no cascade in the pool); rebound trigger cannot be ordered against other upkeep triggers.
10. Pre-existing, found while reading (other decks): Roiling Terrain reads the opponent's graveyard land count but sets
   no graveyard-reader bit (Red Land Destruction's search keys can merge states that differ there); the
   each-creature-and-player damage helper charges our side once in 2HG; Parallax Wave ignored protection (FIXED here,
   `FadeExileTargetLegal`: now also refuses Progenitus' protection from everything).

## 6. Changes that move OTHER decks (play changes, all default ON, correctness)

- Protection in combat (CanBlock / combat damage / blocker planner): Auriok Champion (Critter Lifegain, Lifegain Heliod
  Combo), Goblin Piledriver (Goblins), Progenitus (Five Colour, Confusion) -- duels only (goldfish has no blockers).
- O-Ring and Parallax Wave can no longer target a protection-from-white (or -everything) creature: EE's duels vs
  Progenitus decks.
- `OpponentProfile::hand_disruption` counts discard cards: EE's land-drop exception now fires vs Swamps, Crucible,
  Esper Curse Control, Reduce Cost Sorceries and this deck.
- Strip Mine / Wasteland are now offered off-turn in duels: Crucible, Red Land Destruction.
- Rancid Earth joins `IsCreatureSweeper` (duel opponents hold back creatures vs this deck).
- Goldfish: every new path is gated on the new params; expected byte-identical for every other deck (to verify, 8).

## 7. Open USER questions

DLD-0 .. DLD-6 in `docs/design/control-decks-user-questions.md`.

## 8. Validation DEFERRED to the parent's combined build (USER 2026-12-28: no per-agent builds or games)

1. Build + full unit suite (`mtg-test`): the four new test files (`-tc='DLD*'`, `-tc='Discard LD*'`) and
   `test_ctl_routing`, `test_duel_provider`, `test_duel_wp22`, `test_ctl_w1_3` (Rend Flesh assertion updated).
2. Goldfish byte-identity spot-check, old binary (`build/wt/ctl-int10/Release/mtg`, same `HEAD:src` as 964e04b20) vs
   new: two suite decks sharing touched code -- Swamps (Hymn / Mind Twist: the random-discard refactor, the discard
   watcher, the owner-choice factoring) and Red Land Destruction or Crucible (P1a/P1b LD route, Strip Mine) -- plus
   one Portal to Phyrexia deck (edict body factoring) and one Rift Bolt deck (suspend stream shared with rebound).
3. Duel sanity: this deck vs Enchanted Evening, Stompy, Merfolk, Cyclone, Midrange Burn (2 games each is enough to see
   Sinkhole / Rancid Earth / Helldozer / Strip Mine / Victim / Vapors (+ rebound) / Liliana -2 cast); read the logs
   for: LD targets (searched, order), Rancid threshold sweep, Helldozer untap + second activation and off-turn use,
   Vapors rebound at the upkeep, Tourach immune to O-Ring / Wave vs EE, Specter / Hymn no-ops (G1).
4. Link errors (duplicate / missing out-of-line definitions) cannot show in a syntax check: the combined build is the first link.

## 9. Integration notes: overlap with `wip/ctl-8rack` (f2eb6caa0, pushed 2026-12-28, also unbuilt)

Both branches implement the shared shapes under the SAME names, as briefed, so the integrator must keep ONE body of
each (textual conflicts in `OpponentDiscard.h`, `SpellEffects.h`, `DecisionProvider.h`, `CardDatabase.h/.cpp`,
`TurnSolver.cpp`, `GoldFishRunner.cpp`, `test_ctl_routing.cpp`, `CMakeLists.txt`):

| Symbol | discardld (this branch) | 8 Rack | Resolution |
|---|---|---|---|
| `oppdiscard::OwnerChoiceDiscard` | `(state, controller, who, n, src, ...)` + `OwnerChoiceDiscardNames`; factored out of Syphon Mind; our self-target pin | `(state, controller, who, n, bool unless_artifact, ...)` + `OwnerChoiceDiscardHook` | keep 8 Rack's (it carries Wrench Mind's artifact alternative); port our callers (Liliana Vess +1 in `ApplyLoyaltyAbility`, SpellEffects.cpp resolver) with `unless_artifact=false`; keep our self-pin handling |
| `IsOpponentDiscardCard` | + `LoyaltyDiscardsOpponent` (Vess `target_player_discards_owner_choice`, LotV `each_player_discards`), Specter, Tourach | + owner-choice spell param, LotV | union of both |
| `SacrificeCreaturesChosenBy` | `(state, controller, victim, n, self_pin, src)`, factored out of Portal (returns LKI toughness for Vapors) | generalised from `ResolveEachOpponentSacrificesCreaturesEtb` | one body; Vapors needs the last-known-toughness return |
| `DecisionProvider::OffersEdictSelfTarget(const GameState&, const CardDefinition&)` | out-of-line; admits the self target when life gain meets a live death trigger, or a death/sacrifice payoff | inline `return false` | same signature; the DEFAULT is the USER's (DLD-5 = 8 Rack's -2/-6 question); until ruled, either is defensible: ours only adds options in states where self-sacrifice can be correct |
| `target_player_sacrifices_creature` | spell param (Consuming Vapors) | loyalty effect string (LotV -2) | both live (different carriers) |
| `ControlDeckProvider` / `test_ctl_routing` rows | Discard Land Destruction term after RLD | 8 Rack term | keep both rows; names disjoint |

Also expect `wip/duel-hiddenhand` (b9683ab3a) to touch `ResolveTargetedDiscard` / `ResolveEachOtherPlayerDiscards`:
our Hymn path now opens `CoreRealHandScope` around the random half (agent b) -- when hidden-hand lands, keep ONE scope
(its H5/H6 scope) so the two do not nest.
