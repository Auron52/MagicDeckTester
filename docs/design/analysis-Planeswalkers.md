# Planeswalkers -- per-deck analysis ledger

Deck: `decks/Planeswalkers/Planeswalkers.cod` (USER, 2026-12-24, "the overnight deck"). 60 cards, 5 colours:
14 new planeswalkers + Oko / Garruk Primal Hunter / Gideon Ally of Zendikar (already implemented), 4 Doubling
Season, 4 Birds, 4 Oath of Nissa, 2 Oath of Liliana, 4 Interplanar Beacon, Vivid lands, Reflecting Pool,
Selesnya Sanctuary, basics. Branch `wip/planeswalkers-20261224-claude`.

Sideboard (Elspeth, Nissa VoZ, Ugin the Spirit Dragon): **unreachable** -- no mainboard card fetches from outside
the game (`analyze_deck.py --coverage-only`: `sideboard.reachable = false`). Not scanned, not implemented
(Ugin is sideboard-only). Oracle text for every card: `logs/planeswalkers/scryfall_oracle.txt` (Scryfall, 2026-12-24).

## Stage status

| stage | status |
|---|---|
| 1 coverage | done: 21 missing (below); sideboard unreachable |
| 2/3 implement + review | done (batches A, B1, B2, C1, C2, D); batch E (2026-12-26): USER rulings 12-17, list correction Dragon-God -> Nicol Bolas, Planeswalker (re-reviewed); batch F (2026-12-26): USER rulings 5 / 6 (gate extended, window lever, Bolas +3 at our land) |
| 4 baseline profile | parent schedules it on the batch E head (the LIST changed in batch E -- any profile from before it is for the Dragon-God list and stale); see Running jobs |
| 4a provider | `PlaneswalkersProvider` (batch A, below); routed FIRST |
| 4-bis / 5j suite | parent session plans the cost gate |
| 5 verify | pending |

## Goldfish facts the models rest on

* Opponent: passive (never attacks/blocks/casts), 20 life (2HG: 30 team), a REAL library + hand from the
  opponent-deck pool (two lands + two nonlands after the opening hurdles), plays its leftmost land each turn,
  scheduled spawn creatures (`PopulateOpponentSpawns`, pattern gi%10) that never attack or block.
* `won_by_effect` (GameState) + `OpponentHasLost` is the ONE win predicate both worlds read -- any "loses the
  game" effect sets it.
* FREE TURNS (`core/FreeTurns.h`, `docs/design/opponent-lockdown-free-turns.md`): a deck that can strip ALL of the
  opponent's lands or ALL of its nonland hand cards may earn a free turn; gated on the deck trait
  `GoldFishRunner::DeckMayLockOpponent` whose audit list must be COMPLETE.
* Doubling Season (Scryfall ruling 2024-11-08): "Planeswalkers will enter with double the normal number of
  loyalty counters. However, if you activate an ability whose cost has you put loyalty counters on a planeswalker,
  the number you put on isn't doubled." N Seasons -> x2^N (`DoublerShift`). **Engine gap found:** both enter
  sites (`EffectHandler.cpp` ~148, `TurnSolver.cpp` ~91550) set `loyalty = loyalty_start` with no doubling.
* "Target player" abilities: USER rule (2026-10-22, Hedron Crab 2026-12-20) -- the ENGINE enumerates BOTH
  players; only a provider prunes (here `PlaneswalkersProvider`, comment naming when the prune stops being sound).
* Dominated-ability precedent: Oko's -5 is NOT ENUMERATED (user-approved) because its only legal targets make it
  worse than not activating. The same reasoning is applied below and is PROVISIONAL until the USER signs it off.

## Per-card model (the spec the implementation follows)

Legend: **impl** = implement faithfully; **inert** = clause has no reachable goldfish effect (bracket-noted with
WHY); **not-enum (PROVISIONAL)** = ability is never better than not activating vs the passive opponent, so it is
not enumerated autonomously (Oko -5 precedent); needs USER sign-off.

| card | clause | model |
|---|---|---|
| Doubling Season (existing) | enters-with loyalty doubled | **impl** at both enter sites + every reader of `loyalty_start` that predicts entry loyalty (cast-variant table `SearchesWalkerCastActivation`, `cast_loyalty`). + costs NOT doubled. |
| Vivid Grove/Crag/Marsh/Meadow | all | **done** (JSON, Vivid Creek model; charge counters already doubler-aware in LandPlay.cpp) |
| Interplanar Beacon | {T}: {C} | impl |
| | {1},{T}: two mana of different colours, planeswalker spells only | impl (restricted filter mana; Cavern-of-Souls `colored_creature_only` precedent for spend restrictions) |
| | cast a planeswalker spell -> gain 1 life | impl (life matters: Sorin -9) |
| Oath of Nissa {G} legendary ench | ETB look at top 3, may take a creature/land/planeswalker, rest bottom any order | impl (reuse ETB dig `etb_dig_*`, viewer `dig`) |
| | spend mana as though any colour to cast planeswalker spells | impl (mana-solver rule; no search branch) |
| Oath of Liliana {2}{B} legendary ench | ETB each opponent sacrifices a creature of their choice | impl if cheap (opponent spawn dies; inert otherwise) |
| | each end step, if a planeswalker entered under your control this turn, create a 2/2 black Zombie | impl (per-turn "walker entered" bit, end-step trigger, both worlds; token doubled by DS) |
| Ajani Vengeant L3 | +1 target permanent doesn't untap | inert (a legal target that makes it a no-op always exists: Ajani himself / an opponent permanent) -> loyalty-only |
| | -2 3 dmg any target + gain 3 | impl: target-player axis (both players, provider prunes to opponent); creature targets not enumerated (inert: spawns never block) |
| | -7 destroy all lands target player controls | impl (target-player axis); feeds FREE TURNS audit |
| Chandra Nalaar L6 | +1 1 dmg target player/planeswalker | impl (target-player axis) |
| | -X X dmg target creature | impl (batch C2): ENUMERATED at opponent creatures, X in 1..lethal (over-lethal folded); own human-only |
| | -8 10 dmg target player + each creature they control | impl (target-player axis; their spawns take 10) |
| Ral Zarek L4 | +1 tap target permanent, untap another target permanent | impl: the useful half is untapping one OWN tapped mana permanent so the same main can use it again. Which source = mana allocation -> mana-solver choice, NOT a search branch (USER 2026-12-16 rule). Tap half inert (opponent permanent / Ral himself). |
| | -2 3 dmg any target | impl (as Ajani -2 without the life) |
| | -7 flip five coins, extra turn per heads | impl (reuse extra-turn + coin machinery: Stitch in Time / Nexus of Fate params) |
| Vraska the Unseen L5 | +1 destroy creatures that deal combat dmg to her | inert -> loyalty-only |
| | -3 destroy target nonland permanent | impl (batch C2): ENUMERATED at opponent nonland permanents (identity-folded); own human-only |
| | -7 three 1/1 black Assassins "combat dmg to a player -> that player loses the game" | impl (token + trigger -> won_by_effect; doubled by DS) |
| Karn Liberated L6 | +4 target player exiles a card from their hand | impl (target-player axis; opponent's choice of card; feeds Kaya -5 and FREE TURNS) |
| | -3 exile target permanent | impl (batch C1): ENUMERATED at every opponent permanent (identity-folded) under the free-turn lens; own permanents human-only (PROVISIONAL) |
| | -14 restart the game | Tier 4 (PROVISIONAL deferral, batch C1 `restart_game_unmodelled`): a restart resets the opponent to 20 life, never earlier win; never enumerated, never resolves |
| Nissa, Voice of Zendikar L3 | +1 0/1 green Plant | impl |
| | -2 +1/+1 counter on each creature you control | impl (PutPlusCounters, doubled by DS) |
| | -7 gain X life, draw X, X = lands you control | impl |
| Kaya, Orzhov Usurper L3 | +1 exile up to two target cards from a single graveyard; gain 2 if a creature card | impl (graveyard choice: opponent's (feeds -5) / ours) |
| | -1 exile target nonland permanent MV<=1 | impl (batch C1): ENUMERATED at every legal opponent permanent under the free-turn lens; own human-only (PROVISIONAL) |
| | -5 dmg to target player = cards they own in exile; gain that much | impl (target-player axis) |
| Narset, Parter of Veils L5 | static: opponents draw max one per turn | inert (batch C2: the opponent draws exactly one a turn; nothing in the list makes it draw more) |
| | -2 look at top 4, may take a noncreature nonland card, rest bottom random order | impl (batch C2): shared look-take dig, searched pick axis, BottomInRandomOrder |
| Teferi, Time Raveler L4 | static: opponents sorcery speed | inert |
| | +1 sorceries have flash until your next turn | inert (deck has no sorceries) -> loyalty-only with printed text (batch C2) |
| | -3 return up to one target artifact/creature/enchantment to owner's hand; draw a card | impl (batch C2): draw always; target = none, every own non-token class, every OPPONENT class (free-turn lens -- the spec's "opponent spawn bounce identical to none" fold is WRONG under the lock trait); own token folded (dominated by none) |
| Sorin, Grim Nemesis L6 | +1 reveal top card, put in hand; each opponent loses life = its MV | impl |
| | -X X dmg target creature/planeswalker + gain X | impl (batch C2): ENUMERATED at opponent creatures/walkers, every X in 1..loyalty; own human-only |
| | -9 N 1/1 black Vampire Knight lifelink tokens, N = highest life total among all players | impl (doubled by DS) |
| Elspeth, Sun's Champion L4 | +1 three 1/1 white Soldiers | impl |
| | -3 destroy all creatures power >= 4 | impl (batch C2): ENUMERATED (one action) when an opponent creature has power >= 4 (spawn patterns 7/8); else human-only |
| | -7 emblem: creatures +2/+2 and flying | impl (Gideon's `emblem_team_pump`, amount 2; flying inert vs no blockers) |
| Jace, the Mind Sculptor L3 | +2 look at top card of target player's library, may bottom it | impl (target-player axis; self = a scry-1 keep/bottom choice) |
| | 0 draw three, put two back in any order | impl (Brainstorm `put_back_from_hand` machinery) |
| | -1 return target creature to owner's hand | impl (batch C1): ENUMERATED at every opponent creature under the free-turn lens; own human-only (PROVISIONAL) |
| | -12 exile target player's library; they shuffle hand into library | impl (target-player axis) |
| Liliana of the Veil L3 | +1 each player discards a card | impl (our discard = existing discard decision; opponent discards its choice -- the cleanup rule, USER-approved 2026-12-26, ruling 12) |
| | -2 target player sacrifices a creature | impl (batch C1, target-player axis; the opponent picks its lowest toughness; provider prunes self) |
| | -6 piles | impl (batch C1; batch E): split variants deduplicated by outcome; the opponent keeps a MIXED pile (a land AND a creature), else more lands, then more nonlands (USER ruling 13); self target NOT OFFERED, human play included (USER ruling 14) |
| Nicol Bolas, Planeswalker L5 (batch E: replaces Dragon-God in the list, USER ruling 17) | +3 destroy target noncreature permanent | impl: ENUMERATED at opponent noncreature permanent classes (lock trait IN); own targets human-only (PROVISIONAL); stale pin fizzles |
| | -2 gain control of target creature | impl: ENUMERATED at every opponent creature class, no value gate (lock trait OUT: creatures only) |
| | -9 7 damage; that player discards seven, then sacrifices seven permanents | impl: opponent only (own player / walkers not offered, PROVISIONAL); discards by the cleanup rule; keeps a mix (land + creature) then lands (ruling 13's rule); DS cast + -9 variant; lock trait IN + hand list |
| Nicol Bolas, Dragon-God L4 (NOT in the list since batch E; kept as a card for a later screen) | static: has all loyalty abilities of all other planeswalkers on the battlefield | impl (THE deck's engine: borrowed abilities enumerated on Bolas; still one activation per turn per walker; self-references resolve on Bolas) |
| | +1 draw a card; each opponent exiles a card from hand or a permanent | impl |
| | -3 destroy target creature or planeswalker | not-enum (PROVISIONAL) |
| | -8 each opponent without a legendary creature or planeswalker loses the game | impl -> won_by_effect (the DS line: Bolas enters at 8 and -8s the turn he lands) |

## Batch A -- foundation (2026-12-24, wip/planeswalkers-20261224-claude)

| item | status |
|---|---|
| Doubling Season x walker entry loyalty | **implemented + unit-tested**. `EntryLoyalty` / `PutEntryLoyalty` (SpellEffects.h): `loyalty_start << DoublerShift(counters)`, at BOTH enter sites (EffectHandler::EnterBattlefield, TurnSolver apply_one non-creature branch) and the cast-variant can-pay test (`SearchesWalkerCastActivation` table). The `+N` cost in ApplyLoyaltyAbility is untouched (undoubled, ruling). `Counter{Loyalty}` mirror set in step. Other `loyalty_start` readers only test walker-ness. **Inert for every committed deck**: the only list holding a counter doubler (Doubling Season / Primal Vigor) AND a walker is Planeswalkers. (Primal Vigor's `doubles_counters` is known-too-broad -- it would double loyalty too; it is in no deck and already carries a FIX-BEFORE-PLAY note.) |
| Interplanar Beacon | **partial**: `{T}: {C}` (unrestricted) + `cast_planeswalker_gain_life` (FireOnCastTriggers, both worlds, controller-checked, through GainLife) implemented + unit-tested. **The fed mode `{1},{T}` (two different colours, planeswalker spells only) is NOT yet modelled -- PROVISIONAL, owed by the follow-up (design below).** It is mana-NEUTRAL against the free mode (feeder unit + Beacon {C} = two units either way), so the gap is colour fixing for walker spells only, and it vanishes whenever an Oath of Nissa is in play. |
| Oath of Nissa | **implemented + unit-tested**. ETB dig: `etb_dig_count 3` + `etb_dig_subtypes [Creature, Land, Planeswalker]` (CardMatchesTypeName learned `Planeswalker` as a TYPE); fired for a NONCREATURE entrant in the shared own-ETB cascade (`FireOwnEtbTriggersBody`, both worlds; creatures keep their dedicated sites). Searched pick axis + human `dig` decision reused (bucket A). Static: `walker_spells_any_color_mana` -> `WalkerAnyColorCost` applied LAST in `EffectiveSpellCostImpl` (coloured pips -> generic, MV unchanged; a mana-solver rule, no search branch). Same-turn "Oath then walker": the flat gate credits it (`SameTurnWalkerAnyColorCredit`) and the payable-order rescue domain (`SpellReducerOrderDomain`) includes the Oath, so the rescue can find the Oath-first order when the rank order does not pay -- rescue-only, the cast ORDER is unchanged (USER-owned). |
| Oath of Liliana | **implemented + unit-tested**. ETB edict `etb_each_opponent_sacrifices_creature` (ResolveTargetPlayerSacrificeCreature on the opponent, once per head). End step: `Player::walker_entered_this_turn` (set in PutEntryLoyalty, reset for BOTH players at both untap sites, folded into the sim key and Dominance when set) + `PerformEndStepWalkerZombies` beside PerformEndStepLifegainTokens in both worlds; token via CreateToken (doubled by DS). |
| Target-player axis | **implemented (plumbing); first user is batch B** -- API below. |
| `PlaneswalkersProvider` | **implemented**: derives `DeckProvider`; routed FIRST (above green_stompy/shades/hydras) on `walker_spells_any_color_mana` / `etb_each_opponent_sacrifices_creature` / `endstep_walker_entered_zombie` / `cast_planeswalker_gain_life` (three cards; batch D should OR in Bolas, Dragon-God's new param). Certificate = NotAssessed (reason in code). EtbDigPick policy: name-dedup + order planeswalker > land (<5 lands on bf+hand) > creature; width 3 (= everything a 3-card look can show). `SearchesWalkerCastActivation() = true` (see decisions). |

### Decisions taken (batch A)

* **SearchesWalkerCastActivation = ON** for this provider. It emits "cast walker + activate ability k" CastFromHand
  variants beside the plain cast (no narrowing). Without it the autonomous search cannot activate a walker the turn it
  lands (the CritterLifegain 5d finding) -- in this deck that would forbid the DS-Bolas -8 turn. NOTE for batch B: only
  effects listed in the cast-variant table (TurnSolver.cpp `SearchesWalkerCastActivation` block, ~55170, the `extra`
  ladder) become cast variants; an unlisted effect `continue`s. Each new walker effect must be ADDED there (with its
  ordering score), and a `target_player` ability needs its player axis on the cast variant too (not built yet).
* Oath of Nissa dig: autonomous play always takes a match when one exists ("you may" -- a card in hand is never worse in
  a goldfish); human play may decline.
* Oath of Liliana's edict: implemented (cheap: the Consuming Vapors primitive), not bracket-noted.
* Cast order: **not changed** (USER-owned). The Oath-before-walker sequencing is reached by the payable-order RESCUE only.

### Target-player axis API (for batches B-D)

* cards.json: a loyalty ability entry gets `"target_player": true` (`LoyaltyAbilityParam::target_player`).
* Enumerator (TurnSolver CollectActions, the generic ActivateLoyalty emission): one action per admitted player,
  `Action::player_target` 1 (opponent) first, then 0 (controller). Folded into the plan signature (`p<pt>` in `PW#`),
  the dedup key, ActSig and ActionFoldSig (generic `player_target` folds). Viewer label appends "-> opponent" / "-> you".
* Provider prune: `DecisionProvider::OffersLoyaltyTargetPlayer(state, walker_def, ability_index, player_target)` --
  default true; `PlaneswalkersProvider` overrides it (currently prunes nothing). Never consulted in human play or under
  `MTG_UNPRUNED`. A prune must name, at the override, when it stops being sound.
* Resolution: `ApplyLoyaltyAbility(..., count, player_target)` (new last arg; the rollout passes `a.player_target`); an
  effect reads `target_player_index` (= `LoyaltyTargetPlayerIndex(controller, player_target)`, defined at the top of
  ApplyLoyaltyAbility). Special-cased enumerator branches (`exile_top_cast_or_damage`, elk targets...) emit their own
  actions and do NOT get the axis automatically. Cast+activate variants (ApplyCastLoyaltyActivation) pass no
  player_target -- extend them if a target_player ability should be a cast variant.

### SUPERSEDED (batch B1 built a cost transform instead): Interplanar Beacon's fed mode restricted-mana design (Plan review 2026-12-24)

Recommended model: Cavern-shaped -- `produces [C,W,U,B,R,G]`, `colored_creature_only: true` (so every "not a plain
source" guard stays conservative) + a new selector `colored_mana_planeswalker_only` that swaps the restriction predicate
from "creature spell" to "the paying spell is a planeswalker" (`PayingSpellCard()`; a new `WalkerManaBatchState`
twin of `BigSpellBatchState` for the batch prepay; NO paying spell = NO). Amount-exact; colour approximate (does not
recolour the feeder; can make UU, which the real card cannot). Sites: `CcoColoursUsable` (SpellEffects.h, covers
ProducesForPayment / CcoAuditTap / flow probe / backtracker / ManaPayment spare checks); direct `for_creature` readers
that must call the predicate -- ManaOracle.cpp ~1816 (restricted faces only for creatures) and ~119-130
(OracleCreatureTap: route Beacon units into the restricted reserve `floating_bigspell_mana`, Giada's shape),
`RestrictedFloatUsableNow/MayBeUsable` (walker branch there, NOT in RestrictedManaUsable, which would block the free
{C}), ManaPayment.cpp ~7062-7130 `ExactOrderWalkOnce`, TurnSolver.cpp ~166958 `CheckLine`, ManaOracle.cpp ~4097
refine-memo key (one bit: PayContextDigest does not include the paying spell); ordering-only sites (ManaPayment.cpp
~316, ~3374-3593 CCO line reserve, ~11039, ~11103, TurnSolver.cpp ~81131) should skip Beacon. Batch prepay: decline
(`PP_WALKER_MANA` beside `PP_CCO_TYPE_MIXED`) whenever an untapped Beacon is up and the batch casts a walker, else a
`WalkerManaBatchScope(0)` (Beacon = plain {C}); leftovers must never reach `floating_cco_wild` with creature meaning.
Register the new key in CardDatabase.cpp (~841, ~1982), LandAbilityClasses.h (Mana class) and the land-play signature
(TurnSolver.cpp ~125619). Reflecting Pool would reflect Beacon's colours unrestricted -- check its ruling.

## Batch B1 -- Beacon fed mode, Ajani Vengeant, Chandra Nalaar, Ral Zarek (2026-12-24)

| item | status |
|---|---|
| Interplanar Beacon fed mode | **implemented + unit-tested** -- NOT the Cavern-shaped restricted-mana design above (superseded, reason below). `fed_two_colors_walker_only`: a planeswalker-spell COST TRANSFORM in the mana solver (`BeaconWalkerFixCost`, ManaPayment.cpp, inside `EffectiveSpellCostImpl` after Oath of Nissa): per untapped tappable Beacon, up to two pips of DIFFERENT colours (the two scarcest on the untapped board, ties WUBRG) plus up to (2-k) generic become `{1}` (the feed) + `{C}` (the Beacon's own tap). The `{C}` ties the fix to the Beacon (nothing else in the pool makes `{C}`), so a payment of the transformed bill IS the real fed activation (sound); with the Beacon untapped the transformed bill is never harder than the printed one (complete; proof in the code comment). Flat subset gate: a subset with more transformed walker casts than untapped Beacons has its excess `{C}` relaxed to generic (lenient; apply re-prices). Reflecting Pool reflects WUBRG while a Beacon is out (CR 106.7 ignores costs; Pool mana unrestricted). Land-play signature `bwf`; Blood Sun class Mana; viewer audit INERT. PROVISIONAL note removed from the card. |
| Ajani Vengeant | **implemented + unit-tested**. +1 `loyalty_only` (inert target, bracket-noted); -2 `damage_any_target_gain_life` (target-player axis; creature/walker targets not enumerated autonomously = inert collapse; human play asks any target at resolution); -7 `destroy_all_lands_target_player` (target-player axis, one simultaneous destroy, 2HG = the targeted head) -- ADDED to the FREE TURNS lock-trait audit (`DeckMayLockOpponent`, comment lists it IN; acts on the battlefield only, so `DeckLockNeedsLandStrip`'s certificate still covers it). |
| Chandra Nalaar | **implemented + unit-tested**. +1 `damage_target_player` (axis; walker target not offered -- ours only, dominated; human play players-only chooser); -X `damage_x_target_creature` (delta 0, X = chosen_x - 1 paid at resolution): **not enumerated autonomously, PROVISIONAL (Oko -5 precedent)**; human play offered every X in 0..loyalty when a creature exists; -8 `damage_target_player_and_creatures` (axis; 10 to the player and each creature that player controls). |
| Ral Zarek | **implemented + unit-tested**. +1 `untap_own_mana_permanent`: WHICH permanent is the mana layer's deterministic rule (`ResolveUntapOwnManaPermanent`: tapped own mana permanent that can tap again, ranked mana-per-tap, then colours the hand needs that the untapped board lacks, then flexibility; none tapped -> the Nissa pre-tap fold on an untapped single-colour basic), never a search branch (USER 2026-12-16); site-9 continuation key `kActLoyaltyUntapContinuation` + mark, also for the cast-carried +1. Tap half inert (bracket-noted). Human play may untap any permanent (rule's pick = default). -2 `damage_any_target` (as Ajani -2 without the life). -7 `extra_turns_coin_flips` (5 flips on the deterministic per-card coin tape `FlipCoin`, one queued extra turn per heads); the deck is stamped `deck_has_extra_turn`. |
| Target-player axis on cast variants | **built**: the cast-variant table emits one variant per admitted player for a `target_player` ability (same provider restriction); `ApplyCastLoyaltyActivation(..., player_target)` gets the cast's `player_target` rider. Every B1 ability enumerated autonomously is in the table (DS turn: Chandra -8 / Ral -7 / Ajani -7 on doubled entry loyalty; Ral +1 untapping a land the cast tapped). |
| `PlaneswalkersProvider::OffersLoyaltyTargetPlayer` | **prune added**: the SELF target of the five damage / land-destruction abilities. Sound while the opponent is passive and nothing in the list rewards our own life loss / damage / creature deaths / lands to graveyard (named at the override). Never in human play / `MTG_UNPRUNED`. |

### Decisions taken (batch B1)

* **Beacon fed mode as a cost transform, not restricted mana.** The Cavern-shaped design needed ~15 restricted-mana
  sites (CCO reserve, batch prepay decline, refine-memo key...). The transform is exact for every planeswalker
  payment (sound + complete argument in `BeaconWalkerFixCost`), touches one cost site plus the flat gate, and creates
  no restricted floating mana for any other reader to mishandle. Disclosed limits: a plan whose earlier NON-walker cast
  taps the Beacon for `{C}` re-prices a later walker without the fix (cast order is the provider's / USER's); the
  human viewer offers no separate fed-mode tap (the auto-payer applies the transform).
* **Whitelists NOT extended** (`kSafeLoyalty`, `kReachAuditedLoyaltyEffects`, CardDatabase.cpp): both fail closed
  per CARD (every ability of a walker must be listed), and each B1 walker has an ability that may not be listed --
  Ajani -7 / Chandra -8 self-target touch our lands / animated lands; Ral +1 untaps our land; Ral -7's extra turn draws
  -- so adding the others would change no byte. Left out deliberately.
* **Human play re-asks the target at resolution** for the any-target / player abilities (the Nissa +1 precedent): the
  "-> opponent" / "-> you" plan action is the default, the full rules-legal set is offered. Chandra's walker target is
  not offered in human play (players-only chooser, the Vulshok tap-ping precedent).
* No new viewer decision TYPE (existing `target` / loyalty board click); `audit_viewer_decisions.py` learns the six
  resolution-target effects (`B1_TARGET_LOYALTY_EFFECTS`) and the Beacon INERT param.

### Validation (batch B1)

* Release build rc 0; `mtg-test` built (full target). Planeswalkers batch A + B1 cases: 28/28 (415 assertions) pass.
  Full `mtg-test`: 5429/5431 -- the two failures (`test_cumulative_upkeep.cpp` "Moltensteel can pay life for a
  Firebreathing activation in upkeep", `test_leaf_game_over.cpp` "Leaf game over ... at every depth") fail
  deterministically in isolation and touch nothing B1 changed (no walker, no Beacon, no loyalty effect) -- not
  baselined against fb4b97408 (a second full unit build is ~1.5 h at 2 jobs); flagged for the parent.
* `audit_card_costs.py` rc 0 (866/866); `audit_card_fields.py --update` added the three walkers (only additions; the
  429s kept their old entries) and the offline diff is rc 0 (oracle divergence = bracket notes).
* `audit_viewer_decisions.py --no-sweep`: expected types bounce/dig/legend_keep/target; no unmapped param.
* Sanity: 6 games d3 b20 seed 7 (box lane): no crash; Ajani -2 / +1, Chandra +1 / -8 (on DS-doubled entry
  loyalty, the cast-turn -8), Ral -2 seen. 2 games unwon (one 624 s SLOW-GAME, gi=4: no B1 walker acted -- the
  hand is stuck on batch C/D walkers not yet implemented).

### PROVISIONAL deferrals (batch B1)

* Chandra Nalaar -X not enumerated autonomously (Oko -5 precedent) -- USER sign-off owed.

## Batch B2 -- Nissa, Voice of Zendikar, Elspeth, Sun's Champion, Sorin, Grim Nemesis, Vraska the Unseen (2026-12-24)

| item | status |
|---|---|
| Nissa, Voice of Zendikar | **implemented + unit-tested**. +1 `plant_token_01` (shared CreateToken, DS doubles, summoning-sick); -2 `counter_each_own_creature` (amount 1; every creature we control incl. animated, doubler-aware PutPlusCounters); -7 `gain_draw_per_land` (X = our lands, read once; GainLife then TrickDraw). All enumerated + cast variants. |
| Elspeth, Sun's Champion | **implemented + unit-tested**. +1 `soldier_tokens_11` (amount 3, bulk CreateTokens); -3 `destroy_creatures_power_ge` (amount 4): **not enumerated autonomously, PROVISIONAL** (Oko -5 precedent); human play offered it (one simultaneous destroy over every creature with CombatPowerOf >= 4, both sides); -7 reuses Gideon's `emblem_team_pump` with amount 2 (+2/+2 via ComputeLordBonus). **Flying grant NOT modelled -- bracket-noted inert** (no blocker; no flying reader in the list -- Serra +2 / Dragon Tempest would make it live). |
| Sorin, Grim Nemesis | **implemented + unit-tested**. +1 `reveal_top_to_hand_opp_loses_mv` (ResolveRevealTopOppLosesMv: EnterHand(Reveal), not a draw; printed MV off the definition; life LOSS per opposing head via lifechange; empty library = nothing); -X `damage_x_creature_or_walker_gain_life` (delta 0, X paid at activation like Chandra's -X, `LoyaltyEffectHasXCost`): **not enumerated autonomously, PROVISIONAL**; human play offered X in 0..loyalty (Sorin himself is always a legal target), target asked at resolution; -9 `vampire_knight_tokens_highest_life` (N = max life over all players at resolution; 1/1 black Vampire Knight tokens with the printed Lifelink keyword the combat core reads; bulk CreateTokens, DS doubles). |
| Vraska the Unseen | **implemented + unit-tested**. +1 `loyalty_only` (inert: the opponent never attacks her) with its own printed text (new `LoyaltyAbilityParam::text`); -3 `destroy_target_nonland_permanent`: **not enumerated autonomously, PROVISIONAL**; human play offered it (Vraska herself is always a legal target), target asked at resolution; -7 `assassin_tokens` (amount 3) -> tokens named `1/1 Assassin Token`, a token DEFINITION in cards.json carrying the new `combat_damage_player_loses_game`. |
| Assassin win path | **implemented + unit-tested, both worlds**. Combat.cpp: the one-step and the CR 510.4 two-step damage paths note a connecting carrier (`power > 0`) and `ResolveCombatDamageLosesGame` sets `GameState::won_by_effect` with the combat-damage triggers (not under Abyssal Persecutor's lock). Executor (GameEngine::CombatPhase) and rollout (TurnSolver combat) both call ResolveCombatDamage. **The search sees it**: `PendingAttackDamageImpl` returns at least the opponent's life when a carrier will connect, so BoardLethalAsIs / the lethal cuts (each verified by a real apply + combat through OpponentHasLost) and the ordering scores read the win; FbProbeCombat already reads OpponentLostRaw. |

### Decisions taken (batch B2)

* **New reusable primitives** for batches C/D: `LoyaltyAbilityParam::text` (an ability's printed form for LoyaltyAbilityText when an effect is shared -- use it for Teferi +1 / any other `loyalty_only`); `LoyaltyEffectHasXCost(effect)` (the "-X" cost family: add an effect there and its X rides chosen_x - 1 like Chandra / Sorin); `ResolveDestroyPermanentsTogether` (one simultaneous destroy over m_numbers); `ResolveRevealTopOppLosesMv`; `CardParams::combat_damage_player_loses_game` (any "combat damage to a player -> that player loses" creature or token definition) + the projection's lethal floor.
* **Elspeth -7 reuses `emblem_team_pump`** (amount 2) rather than a new effect: every reader (enumerator, cast-variant table, ComputeLordBonus, the sim key) already handles it; the printed text comes from `text`.
* **Whitelists NOT extended** (`kSafeLoyalty`, `kReachAuditedLoyaltyEffects`): every B2 walker has an ability that may not be listed (Nissa -7 / Sorin +1 move library cards to hand; the token makers add bodies). Fail-closed lists, so leaving them out changes no byte.
* **No new viewer decision type**: Sorin -X and Vraska -3 ride the existing `target` board click (g_play_loyalty_chooser through ApplyLoyaltyAbility's human_target over the full legal set); Sorin -X's X rides main_phase plan variants. `audit_viewer_decisions.py` learns both effects (B1_TARGET_LOYALTY_EFFECTS) and the Assassin token's INERT param.
* **Sorin -X is PROVISIONALLY dominated, with a named caveat for batch D**: its only goldfish value is the X life, which matters only as the N of a LATER -9. Sorin's own -9 needs the loyalty the -X spends, but **Nicol Bolas, Dragon-God borrowing Sorin's -9** (batch D) could convert Sorin's loyalty into life that Bolas's borrowed -9 counts. Revisit when Bolas lands.

### PROVISIONAL deferrals (batch B2) -- USER sign-off owed

* Elspeth, Sun's Champion -3, Sorin, Grim Nemesis -X, Vraska the Unseen -3: not enumerated autonomously (Oko -5 precedent); offered in human play.
* Elspeth -7's flying grant not modelled (inert: no blocker, no flying reader in the list).
* Vraska +1 loyalty-only (inert: the opponent never attacks).

### Validation (batch B2)

* Release build rc 0; `audit_card_costs.py` rc 0 (870 costs match Scryfall); `audit_card_fields.py --update` + offline diff: the four B2 walkers added to `scryfall_reference.json` (360 pre-existing cards hit HTTP 429 and kept their stored entries; no entry dropped); offline diff rc 0, the only new divergences are the four B2 oracle texts, low similarity because of the appended bracket notes (as for B1); `audit_viewer_decisions.py --no-sweep`: no new advisory (only the pre-existing Oko +1 `target`); `analyze_deck.py --coverage-only`: the four B2 walkers no longer missing, gaps [].
* Scenarios (new, both PASS at d3 b50): `planeswalkers_vraska_assassins_win.json` (T7 win with the opponent at 14 life, i.e. by the Assassins' combat damage), `planeswalkers_sorin_vampire_knights.json` (T7).
* Unit tests: `mtg-test` built (rc 0); Planeswalkers A + B1 + B2 = 34/34 cases, 644 assertions pass; the full suite 5440/5442, the 2 failures being the known pre-existing ones (Moltensteel Firebreathing in upkeep; Leaf game over). Release `mtg` rebuilt at the final commit (rc 0).
* Sanity (d3 b20, seed 11, 8 games): 7/7 finished games won T6-T8; Nissa +1/-2 and Elspeth +1 seen in play; no Sorin / Vraska activations in that sample. Game 0 (seed 11) ran past 18 min and was killed (own probe). It is NOT a B2 effect: the same game seed 11 was the 624 s game of the B1 sanity run (`mtg-b1`, before B2). `MTG_DECISION_PROGRESS` shows the time is in the pre-keep-table BOTTOMING playouts: a single turn-6 decision took 26-56 s (226K-450K units) at `--budget-ms 20`. Tractability is a deck-cost item for after batch D (3x cost gate), not a B2 defect.

## Batch C1 -- Karn Liberated, Kaya, Orzhov Usurper, Jace, the Mind Sculptor, Liliana of the Veil (2026-12-24)

| item | status |
|---|---|
| Karn Liberated | **implemented + unit-tested**. +4 `target_player_exiles_hand_card` (target_player): the opponent picks by `OpponentChoiceHandIndex` (= the USER 2a cleanup rule, `CleanupShedIndex`; AGENT DEFAULT, Q1); at us one variant per distinct hand name (human: dig role `exile_from_hand`); the card goes to exile under its own number. -3 `exile_target_permanent`: enumerated at every OPPONENT permanent (identity fold `HeadOfNumber#RemovalSelfTargetFoldKey`), own human-only; `FadeExilePermanent`. -14 `restart_game_unmodelled`: **PROVISIONAL Tier-4 deferral** -- never enumerated, never resolves. |
| Kaya, Orzhov Usurper | **implemented + unit-tested**. +1 `exile_from_single_graveyard_gain_if_creature` (amount 2): player_target = WHOSE graveyard, chosen_x = 1 + count; sound folds only (tokens are not cards; only the creature bit and the owned-exile count are ever read): opponent at the max count (+ the one-card count when every card is a creature), ours one creature card, "no target" only when nothing else exists; human: dig role `exile_from_graveyard` per card. -1 `exile_target_nonland_permanent_mv_le` (amount 1): enumerated at legal opponent permanents, own human-only. -5 `damage_target_player_owned_exile_gain`: N = `OwnedExileCount` (number band ownership; tokens never count), N ability damage + N life; provider prunes self. |
| Jace, the Mind Sculptor | **implemented + unit-tested**. +2 `look_top_target_player_may_bottom`: keep / bottom searched (chosen_x 1/2; one disposition under two cards); human: the `scry` dialog (g_play_top_chooser, LookKind::Scry). Provider: self always; the OPPONENT only while `freeturn::RuleArmed` (otherwise it equals our keep line). 0 `draw_put_back_from_hand` (amount 3): TrickDraw(3) + ResolvePutBackFromHand(2), and it is a source on the SEARCHED put-back axis (`LoyaltyPutBackAbility`: tutor barrier, the fan loop, `PutBackAxisWidthUncapped` window = amount+1, k = 2; `PutBackExactWidth` falls back to the upper bound). -1 `bounce_target_creature`: enumerated at opponent creatures (a spawn token ceases to exist), own human-only. -12 `exile_library_shuffle_hand_in`: library -> exile, non-staged hand -> library, `ShuffleAfterSearch` on the target's ordinal; an empty result sets `opponent_decked` under `ProjectsEmptyLibraryLoss`; provider prunes self. |
| Liliana of the Veil | **implemented + unit-tested**. +1 `each_player_discards_one`: ours one variant per distinct hand name (pin -> `PinnedDiscardIndex`, else `ChooseNonCleanupDiscardIndex`, the human `discard` decision); the opponent by `OpponentChoiceHandIndex` through `DiscardCardFromHand` (watchers fire); 2HG head 2 discards too. -2 `target_player_sacrifices_creature`: `ResolveTargetPlayerSacrificeCreature` (the opponent its lowest toughness); provider prunes self. -6 `separate_piles_target_player_sacrifices`: modelled at opponent head 1 -- every (lands, nonlands) split of pile A is a variant (chosen_x = 1 + lA*64 + nA), deduplicated by OUTCOME (the kept (lands, nonlands) counts -- a fold that treats the opponent's permanents of one kind as interchangeable: the passive opponent never casts, so only its land count and creature presence are read; disclosed); the opponent keeps more lands, then more nonlands, then pile A (AGENT DEFAULT, Q2); self = sacrifice nothing (Q3); provider prunes self. |
| Option generator | `C1LoyaltyOptions` (TurnSolver.cpp, before CollectActions): ONE option list read by the on-board emission AND the cast-variant table (pins ride `tutor_target` = `EncodeCastLoyaltyPin`, decoded in `ApplyCastLoyaltyActivation`). ev = ordering score only. Kaya -5 / Jace 0 / Jace -12 use the generic target-player emission with ordering scores. |

### Decisions taken (batch C1)

* **The free-turn lens reopens opponent-side removal.** The lock needs (no land OR no nonland in hand) AND no creature, so exiling / bouncing / edicting an opponent creature or land is not automatically dominated. Karn -3, Kaya -1, Jace -1 (permanent targets) and Liliana -2 are enumerated against the opponent; this overrides this ledger's earlier "not-enum (PROVISIONAL)" rows for them. Own-side permanent targets stay human-only (PROVISIONAL; pure loss in this list).
* **Opponent choice for effect-forced hand loss = the USER 2a cleanup rule** (`opponentdeck::CleanupShedIndex`, by kind when the free-turn hurdles are armed, else oldest-first). `docs/design/opponent-lockdown-free-turns.md` has no ruling on an effect-forced pick; this is the documented passive default. Q1.
* **Free-turn trait audit** (`GoldFishRunner::DeckMayLockOpponent`, comment updated): IN Karn -3, Karn +4, Liliana +1, Jace -12, Liliana -6; OUT (with reasons) Kaya -1, Jace -1, Liliana -2 (creature-only, the steal_tap_count reason), Kaya +1, Kaya -5, Jace +2 (strip nothing). `DeckLockNeedsLandStrip` is now false for any deck with Karn +4 / Liliana +1 / Jace -12 (they take opponent hand cards -- Planeswalkers loses the certificate). `DeckTouchesOpponentZones` gains Jace +2 / -12 (opponent library read card by card).
* **Dominance / sim key**: Kaya +1 / -5 set `GyR_AllNames` (TypeCounts counts creature tokens and has no noncreature total; GraveyardSize counts only our number band). With every graveyard name folded, the opponent's owned-exile count is implied by the folded zones, so exile needs no fold; our own owned-exile count matters only to a self-targeted -5 (pruned).
* **Jace 0 on the put-back axis**: KNOWN LIMIT -- a plan holding both a Brainstorm-type card and Jace 0 varies only the first source in plan order (the axis's own one-per-variant rule). No Brainstorm in this list.
* **Whitelists NOT extended** (`kSafeLoyalty`, `kReachAuditedLoyaltyEffects`): fail-closed lists; every C1 walker moves cards between zones or touches the opponent, so leaving them out changes no byte.
* **Viewer**: no new decision TYPE. New dig roles `exile_from_hand` / `exile_from_graveyard` with notes (main.cpp `WriteDigDecisionJson`); `audit_viewer_decisions.py` learns every C1 effect (target / sacrifice / discard / dig / scry / main_phase).

### PROVISIONAL deferrals (batch C1) -- USER sign-off owed

* Karn Liberated -14 (restart the game): not modelled (Tier 4).
* Karn -3, Kaya -1, Jace -1 at OUR OWN permanents: human play only.
* Liliana -6 targeting us in human play resolves as "sacrifice nothing" (the human cannot make a worse split); -6 reads opponent head 1 only in 2HG.

### USER questions (batch C1; the default taken in brackets) -- ALL ANSWERED 2026-12-26 (renumbered 12-16; see Batch E)

* Q1. Effect-forced opponent discard / hand exile (Karn +4, Liliana +1): which card does the opponent give up? [the USER 2a cleanup rule: the more common kind over hand+field, a tie sheds a land; oldest-first when free turns are off]
* Q2. Liliana -6: which pile does the opponent keep? [more lands, then more nonland permanents, then pile A -- the lock-relevant pile]
* Q3. Liliana -6 at us (human play only): fine to resolve as "sacrifice nothing"? [yes]
* Q4 (ACTED ON in batch C2, see below). The free-turn lens reopens the earlier not-enumerated abilities: **Chandra Nalaar -X, Sorin -X and Vraska -3** against opponent creatures (or any nonland permanent for Vraska) are no longer dominated when the deck can lock -- recommend enumerating them OPPONENT-side only (identity-folded), own-side staying human-only; **Elspeth -3** hits only power >= 4 opponent creatures (spawns are 0/1), so it stays dominated -- recommend leaving it. NOT changed in this batch. [no change until the USER rules]
* Q5. Jace +2 at the opponent is pruned unless the free-turn rule is armed. [prune as stated]

### What batch D (Nicol Bolas, Dragon-God) must know

* Bolas borrows abilities by (walker def, ability index); every C1 ability's options come from `C1LoyaltyOptions(state, wdef, li, ...)` and every C1 resolver keys on the EFFECT string, so a borrowed C1 ability needs Bolas to pass the LENDER's definition to `C1LoyaltyOptions` and to `OffersLoyaltyTargetPlayer`, and the loyalty paid from Bolas.
* Karn -14 (restart) is never enumerated; Jace -12 / Kaya -5 / Liliana -6 are high-cost lines Bolas at 8 (DS) can reach the turn he lands.
* The cast-variant pin codec (`EncodeCastLoyaltyPin` / `DecodeCastLoyaltyPin`, "LP|target|x|name") is the route for any targeted cast + activate variant.

### Validation (batch C1)

* Release build rc 0 (2 jobs); `mtg-test` built rc 0. `test/unit/test_planeswalkers_batch_c1.cpp` (11 cases): card data; Karn +4 both players and owned exile; Karn -3 opponent-only identity-folded enumeration, -14 never enumerated / never resolves; Kaya +1 exile + life and its option list; Kaya -1 legality; Kaya -5 on owned exile; Jace +2 bottom, Jace 0 hand/library counts, Jace -1 to the owner's hand; Jace -12; Liliana +1 pinned discard + opponent discard, -2, -6 kept pile and outcome-deduplicated splits; provider prunes; trait / zone / graveyard-reader audits. Planeswalkers A + B1 + B2 + C1 and every walker-named case: 172/172 cases, 10489 assertions pass. Full suite: 5451/5453, the 2 failures being the known pre-existing ones (Moltensteel Firebreathing in upkeep; Leaf game over). Release `mtg` rebuilt at the final source (rc 0).
* `audit_card_costs.py` rc 0 (874 costs match Scryfall); `audit_card_fields.py --update` (Jace / Liliana re-fetched after an HTTP 429 with a two-card `--cards` file; the update merges) + offline diff rc 0: the four C1 walkers added to `scryfall_reference.json` (36 insertions, no entry dropped), the only new divergences their oracle texts (bracket notes); `audit_viewer_decisions.py --no-sweep`: no new advisory (only the pre-existing Oko +1 `target`); `analyze_deck.py --coverage-only`: the four C1 walkers `full`, missing now Narset, Teferi, Nicol Bolas.
* Sanity (d3 b20, seed 21, 8 games, box_lane 2 slots): 7/8 won (T6 x3, T7 x3, T8), 1 unwon by T8 (seed 22: Kaya +1 x2, Jace 0, Kaya -5 on T8 -- no defect seen); C1 abilities in play: Kaya +1 / -5, Jace 0 (put-back REVEAL logged) / -1 at an opponent creature, Liliana -2 / +1 (named discards). Six games ran 35-1067 s -- the known pre-keep-table bottoming cost (B1/B2 notes), not a C1 effect.

## Batch C2 -- Narset, Parter of Veils, Teferi, Time Raveler + the free-turn-lens cleanup (2026-12-24)

| item | status |
|---|---|
| Narset, Parter of Veils | **implemented + unit-tested**. Static INERT (bracket note: the passive opponent draws exactly one card a turn at its draw step and nothing in the list makes it draw more -- checked: no forced / symmetric draw, `DeckTouchesOpponentZones` holds no draw effect). -2 `dig_noncreature_nonland_bottom_random` (amount 4): the shared `PerformLookTakeDig` (Oath of Nissa / Recruitment Officer body) with the new `NoncreatureNonland` sentinel in `CardMatchesTypeName` (printed card); the rest go to the bottom through `BottomInRandomOrder` -- the engine's established keyed lockstep order (Garruk's Harbinger), identical in every world. **Pick SEARCHED**: the plan-level ETB-dig axis (`etbdig_choice` -> `g_scripted_etbdig_choice`) recognises the on-board activation and the cast + activate variant (`LoyaltyLookTakeDigAbility`, plan trait `kTrDig`), width = EVERY legal pick (the Officer rule, not the provider's width 3), provider `EtbDigCandidates` an ORDER only (RequiredHeuristic::EtbDigPick; `CarriesEtbDig` now also sees this loyalty dig). Human play: the `dig` decision (-1 = "you may" decline). |
| Teferi, Time Raveler | **implemented + unit-tested**. Static INERT (the opponent never casts). +1 `loyalty_only` with its printed text (inert: the list holds no sorcery -- every nonland card is a permanent -- and a goldfish gains nothing from instant-speed casting). -3 `bounce_up_to_one_art_cre_ench_draw`: the draw always; options from `C1LoyaltyOptions` (shared with the cast-variant table): none (chosen_x 1), every OWN non-token artifact / creature / enchantment class (Oath re-buy, Doubling Season / Birds recast, animated Gideon), every OPPONENT class (a spawn ceases to exist). Fold: an own TOKEN bounce is dominated by "none" (it ceases to exist, the rest is identical; sound while nothing rewards a token leaving -- checked). Human play: "return nothing" + one targeted action asked at resolution over every artifact / creature / enchantment, tokens included. A stale pin returns nothing and still draws. |
| Chandra Nalaar -X | **now ENUMERATED** at every OPPONENT creature identity class (`HeadOfNumber#RemovalSelfTargetFoldKey`), X in 1..min(lethal, loyalty), lethal = `CombatToughnessOf` - damage marked (>= 1). Folds: X > lethal -> lethal (SOUND: the same opponent board, only more of Chandra's loyalty spent, and nothing in the list rewards lower loyalty); X = 0 dropped (SOUND: no damage, dominated by not activating). Sub-lethal X KEPT (marked damage can combine with a later damage source the same turn). Own creatures human-only. Cast variant via the shared option list (X bounded by EntryLoyalty). Resolver honours the pin (`LoyaltyPinnedTargetIndex`). |
| Sorin, Grim Nemesis -X | **now ENUMERATED** at every OPPONENT creature / planeswalker class with EVERY X in 1..loyalty -- no over-lethal fold, because each extra X is one more life (the -9's N; a Bolas-borrowed -9 in batch D) for one less loyalty, a real trade. X = 0 dropped (no damage, no life). Own targets human-only. Branching: up to loyalty x classes (DS Sorin enters at 12) -- watch it in the cost gate. |
| Vraska the Unseen -3 | **now ENUMERATED** at every OPPONENT nonland permanent class (the spawns); own targets human-only. |
| Elspeth, Sun's Champion -3 | **now ENUMERATED** (one action, no target) whenever an OPPONENT creature has power >= 4 -- C1's claim "spawns never reach power 4" was wrong: `PopulateOpponentSpawns` patterns 7 and 8 schedule a 4/4 and a 6/6 on turn 3. With no such opponent creature it destroys only ours (or nothing): human play only then (the own-side rule). |
| Hand-entry continuation | `LoyaltyEffectPutsInHand` (Sorin +1, Nissa -7, Jace 0, Narset -2, Teferi -3): `PlanOpensBreakpoint` marks site 10 for these activations (on board and cast-carried), so the continuation that casts the new card this main is SEARCHED (bp_choice variants) rather than the unmarked front pick. The B2 / C1 three were unmarked before (a no-greedy completeness hole of the Niv tap-draw kind) -- fixed here as part of the consistency pass. |

### Decisions taken (batch C2)

* **Q4 of batch C1 acted on per the parent brief** (USER sign-off on the own-side human-only rule still owed): Chandra -X, Sorin -X, Vraska -3 are searched against OPPONENT targets; Elspeth -3 is enumerated when an opponent creature has power >= 4. Every "PROVISIONAL not-enum" row for them is dropped; the own-side human-only part stays PROVISIONAL.
* **The spec row for Teferi -3 said "opponent spawn bounce identical to none (sound fold)"** -- wrong under the lock trait (removing an opponent creature is what a free turn needs), so opponent targets are enumerated (C1's lens).
* **Narset's dig axis is varied only when it is the plan's only dig source**; beside an Oath of Nissa cast / Officer dig the existing one-dig-per-variant rule varies that one and Narset takes the ranked default. KNOWN LIMIT: a cast variant carrying the -2 resolves at its cast's position, so a dig cast AFTER it in cast order lets Narset consume the pin sized for that cast (clamped: a duplicate variant, never an illegal pick).
* **Free-turn trait audit** (`DeckMayLockOpponent` comment): all C2 effects OUT (creatures / nonland permanents / our own library only); Teferi -3 could ADD an opponent hand card only by bouncing an opponent CARD, unreachable (the opponent never casts; its nonland permanents are spawn tokens). `DeckLockNeedsLandStrip` unchanged (already false for this deck).
* **Whitelists NOT extended** (`kSafeLoyalty`, `kReachAuditedLoyaltyEffects`): fail-closed per card; Narset / Teferi move cards between zones.
* **Viewer**: no new decision type. Narset -2 = the existing `dig`; Teferi -3 = `main_phase` ("return nothing" vs targeted) + the `target` board click (`B1_TARGET_LOYALTY_EFFECTS`); `LoyaltyChoiceSuffix` "-- return nothing"; apply-log suffixes for Teferi -3 and the X abilities.

### PROVISIONAL deferrals (batch C2) -- USER sign-off owed

* Own-side targets of Chandra -X, Sorin -X, Vraska -3, Teferi -3's own TOKENS, and Elspeth -3 with no opponent power->=4 creature: human play only (pure loss in this list).

### Validation (batch C2)

* Release build rc 0 (2 jobs). `audit_card_costs.py` rc 0 (876 costs match Scryfall); `audit_card_fields.py --update`
  with a two-card `--cards` JSON (Narset, Teferi added to `scryfall_reference.json`, 18 insertions) + offline diff rc 0
  (new divergences = the two oracle texts' bracket notes); `audit_viewer_decisions.py --no-sweep`: no new advisory (only
  the pre-existing Oko +1 `target`); `analyze_deck.py --coverage-only`: Narset / Teferi `full`, only Nicol Bolas missing.
* Sanity (d3 b20, seed 31, 8 games, box lane 2 slots -> MTG_RSS_CAP_GB=12): 5/5 finished games won (T6 x3, T7 x2); seen
  in play: Teferi -3 on his cast turn (the drawn Nissa cast the same main -- the site-10 continuation), Teferi +1,
  Teferi -3 "-- return nothing", Narset -2 twice, Elspeth +1, Chandra +1, Vraska -7. The run was then ABORTED by the RSS
  cap (12.5 GB with three bottoming-heavy games in flight: gi 2, 4, 7) -- run sanity with a bigger cap.
* **Unit tests (run by the batch D agent from the parent's copy `build/scratch/claude-planeswalkers/mtg-test-c2`, built at 9b54513c3):** Planeswalkers filter 196/196 cases, 10962 assertions pass; full suite 5461 cases, 5459 pass, 2 fail = the two known pre-existing ("Moltensteel can pay life for a Firebreathing activation in upkeep", "Leaf game over: ...").
* **COST (for the parent's cost gate):** seed 38 gi 7 (hand Teferi + Narset + Chandra after a mulligan to 5, spawn
  pattern 7), pre-keep-table bottoming playouts, MTG_DECISION_PROGRESS: the C1 binary (same cards.json, so Narset -2 /
  Teferi -3 resolve as nothing there) finished the game in 171 s / 2.20 M units; the C2 binary spent 645 s / 5.71 M
  units on its first 225 decisions and was killed (own probe). First 60 decisions: C2 1.26 M units vs C1 0.33 M (3.8x);
  with MTG_BP_HAND_ENTRY=0 on both, 0.99 M vs 0.33 M -- the hand-entry continuation marks are ~1/4 of the increase, the
  rest is the new searched options (Narset's pick axis, Teferi -3 targets, Chandra -X at the 4/4, their cast variants).
  All are completeness items (no lossy cut was taken); a sound collapse candidate left for the cost work: Chandra -X
  SUB-LETHAL X is wasted unless another creature-damage source can act the same turn (not taken: the condition is
  deck-content dependent).

### What batch D (Nicol Bolas, Dragon-God) must know

* `C1LoyaltyOptions` now takes the walker's `loyalty` (the X range of Chandra / Sorin -X): a borrowed -X must pass BOLAS's loyalty, the lender's definition and ability index.
* Narset -2 borrowed by Bolas: `LoyaltyLookTakeDigAbility` keys on (act.card_name's definition, loyalty_ability) -- a borrowed ability on Bolas needs the axis recognition (and `kTrDig`) to resolve the LENDER's ability, or the dig pick falls back to the ranked default.
* Sorin -X life feeds a borrowed Sorin -9 (that is why no over-lethal fold was taken).

## Batch D -- Nicol Bolas, Dragon-God (2026-12-24)

| item | status |
|---|---|
| Static: borrowed loyalty abilities | **implemented + unit-tested**. Param `has_other_walkers_loyalty_abilities`. Evaluated LIVE off the battlefield at every enumeration and again at activation (layer 6). ENCODING: a borrowed ability rides `Action::loyalty_ability` as `kLoyaltyBorrowFlag (1<<30) \| LoyaltyLenderKey(lender name) << 4 \| the lender's ability index` (`SpellEffects.h`, "BORROWED LOYALTY ABILITIES"). Every plan signature / dedup / sim / fold key that already mixes `loyalty_ability` therefore folds WHICH lender and WHICH ability with no new field. Two copies of one lender emit the same code (identity fold). `LoyaltyLenderKey` = FNV-1a folded to 22 bits; a key two lender names share maps to nullptr (fail closed), and a unit test asserts the loaded database has no collision. Resolution and every option list read the LENDER's definition through `LoyaltyAbilityOf` (C1LoyaltyOptions, the provider's `OffersLoyaltyTargetPlayer`, the animate params, `LoyaltyLookTakeDigAbility` / `LoyaltyPutBackAbility` for the dig / put-back axes). Cost and any -X are paid from BOLAS's loyalty; it is Bolas's one activation per turn (the lender keeps its own); self-references mean Bolas (a borrowed Gideon +1 animates Bolas as a 5/5: the lender's animate P/T is carried as a layer-7b delta in `temp_power_bonus` / `temp_tough_bonus`, the Allosaurus Shepherd precedent). A bare bounds-checked index read sees a code as out of range, i.e. "not this effect" (fail closed). Only a walker with the param ever emits a code, so every other deck is byte-identical. |
| Routes | on-board enumerator and cast-variant table both loop over `LoyaltyAbilityRefs` (own abilities, then each lender's, one lender per definition, in name order); the cast-variant table offers DS Bolas -8 on his cast turn and a cast Bolas borrowing an on-board walker's ability; site 9 (post-entry activation): the activation key carries `BorrowedLenderSetSig << 40`, so a lender entering mid-plan arms the searched continuation; the provider prune (`PlaneswalkersProvider::OffersLoyaltyTargetPlayer`) is keyed on the lender's definition and index; human play: the label names the source (`"Nicol Bolas, Dragon-God: Karn Liberated's +4: ..."`), as do the apply log, the plan summary and the viewer choose dialog. |
| +1 `draw_then_opponents_exile_hand_or_permanent` | **implemented + unit-tested**. One real draw (`TrickDraw`), then each opponent head exiles a card of ITS choice (`ResolveEachOpponentExilesHandOrPermanent`): with the free-turn rule armed, the KIND the cleanup would shed (`opponentdeck::CleanupShedsLand`, refactored out of `CleanupShedIndex`), oldest hand card of that kind, else oldest permanent of that kind (creature tokens are not the nonland kind), else the cleanup's hand fallback, else any permanent; otherwise its oldest hand card, else its oldest permanent. Free-turn trait audit: IN for `DeckMayLockOpponent` and in `DeckLockNeedsLandStrip`'s touches list. |
| -3 `destroy_target_creature_or_planeswalker` | **implemented + unit-tested**. Enumerated at every OPPONENT creature / planeswalker identity class (C1LoyaltyOptions; the cast-variant table too); own targets human play only (PROVISIONAL). One destroy event (indestructible stays). |
| -8 `opponents_without_legend_creature_or_walker_lose` | **implemented + unit-tested**. Sets `won_by_effect` (the ONE win predicate every reader in both worlds uses), respects Abyssal Persecutor's lock (`PlayerCantWin`). 2HG: each head is checked, and one head losing is the team's loss (CR 810.8a). A legendary creature / planeswalker the opponent controls blocks it. |
| Legend rule | applies (legendary supertype; the shared legend-rule path). |
| Provider routing | `PlaneswalkersProvider` routing adds `has_other_walkers_loyalty_abilities`. |

### Decisions taken (batch D)

* **Encoding over a new Action field**: the lender rides `loyalty_ability` (see the table), so no key, signature or log needed a new member and none can forget it. Every reader that resolves an ability goes through `LoyaltyAbilityOf`; the other bounds-checked index reads fail closed (BlackDrain / Critter provider heuristics see a borrowed code as "not this effect", harmless: they key on effects this deck's lenders do not have).
* **Lender presence is checked at activation** (`BorrowedLenderOnBattlefield`); activation and resolution are atomic in `ApplyLoyaltyAbility`, so an ability whose own effect removes the lender still finishes.
* **Lenders**: every other planeswalker on the battlefield (any controller), one per definition (identity fold), in name order; another borrower lends nothing (its printed abilities are its own; the legend rule keeps one Bolas per controller).
* **Borrowed Gideon +1 is not a cast variant**: on his cast turn Bolas is summoning sick, so animating him buys nothing that turn (it is offered on board from the next turn; the animate is a layer-7b delta, sound).
* **Borrowed damage abilities** use the lender's definition for the event's source label ("Chandra Nalaar's +1"); nothing in this list reads the damage source's identity, so it is a log-only difference.
* **Mana ceiling (B1 gap fixed here)**: the scan that disarms the mana ceiling now also counts Ral Zarek's `untap_own_mana_permanent` (it did not, so a plan that untaps a land with Ral +1 could be cut by the ceiling, a lossy prune). Moves play for this deck only.
* **Free-turn trait audit** (`GoldFishRunner.cpp`): +1 IN (`DeckMayLockOpponent`'s loyalty list and `DeckLockNeedsLandStrip`'s touches list: it can strip an opponent permanent), -3 OUT (creatures / walkers only), -8 OUT (a win), the static adds nothing by itself (it lends abilities already audited).
* **Whitelists NOT extended** (`kSafeLoyalty`, `kReachAuditedLoyaltyEffects` / params): fail closed per key, so the new param and the three effects are excluded automatically.

### PROVISIONAL deferrals (batch D) -- USER sign-off owed

* -3 against OUR OWN creatures / planeswalkers: human play only (the own-side rule of batches C1 / C2).

### USER questions (batch D; the default taken in brackets) -- MOOT 2026-12-26 (ruling 17: Dragon-God is not in the list; see Batch E)

* +1's opponent choice: what does the passive opponent exile? [Free-turn rule armed: the kind the cleanup would shed, hand card first, then a permanent of that kind, creature tokens last. Otherwise: its oldest hand card, else its oldest permanent.]

### Validation (batch D)

* Release build rc 0 (2 jobs) at a67f558bd. `audit_card_costs.py` rc 0 (877 costs match Scryfall); `audit_card_fields.py --update` with a one-card `--cards` JSON (Bolas added to `scryfall_reference.json`, 1101 cards) + offline diff rc 0 (the only new divergence is the oracle text's bracket note); `audit_viewer_decisions.py decks/Planeswalkers/Planeswalkers.cod --no-sweep`: no new advisory (only the pre-existing Oko +1 `target`); `analyze_deck.py --coverage-only`: **34/34 `full`, nothing missing**.
* Unit: `test_planeswalkers_batch_d.cpp` 11 cases / 259 assertions pass. They were run early from a mini runner (that TU + doctest main, linked against the freshly built `libmtg-core.a`) while the full `mtg-test` built.
* **OWED: the full unit suite at batch D.** The detached rebuild of `mtg-test` (432 TUs, 2 jobs, slow beside the cantrips A/B) writes its rc to `/workspaces/MagicDeckTester/build/scratch/claude-planeswalkers/d-unit-build.done` (log `d-unit-build.log`). The parent session runs the suite from that marker: `cd <worktree> && bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots 2 --cap-gb 6 -- build/Release/mtg-test`. Expected: only the two known pre-existing failures ("Moltensteel can pay life ...", "Leaf game over: ..."). The C2 baseline is 5461 cases, 5459 passing; D adds 11 cases.
* Scenario `planeswalkers_bolas_ds_minus8.json`: PASS (win T6: DS Bolas cast + -8 the same turn).
* Scenario `planeswalkers_bolas_borrows_chandra.json`: PASS (win T6: Chandra +1 plus Bolas activating CHANDRA's +1, opponent at 2). It discriminates: the C2 binary, where Bolas borrows nothing, wins T7 and FAILS it.
* Root-menu probe (Bolas L4 + Gideon AoZ + Chandra Nalaar on board, `expect_menu` dump): 96 plans. Bolas offers his own +1 and every borrowed ability, labelled `"Nicol Bolas, Dragon-God: Gideon, Ally of Zendikar's +1: ..."`. Chandra's +1 keeps the target-player axis, the provider prunes the self target, and the idle pass "(nothing)" is present.
* Sanity (d3 b20, seed 41, 1 thread, box lane 1 slot cap 8 GB): 5/5 finished games won (T5, T6 x2, T7 x2). Game gi 3 won T5 with **Bolas cast + -8** in real play. Probe stopped by me at ~11 min (gi 5 still running, single thread, pre-keep-table bottoming); per-game 44-250 s.

## Known unit-test failures are pre-existing at the base (orchestrator, 2026-12-25)

Every full `mtg-test` run on this branch (Linux and Windows CI) fails exactly two cases: "Moltensteel can pay life
for a Firebreathing activation in upkeep" and "Leaf game over: a depth-0 leafless frame ...". Neither touches a
loyalty, Beacon, Oath or doubler path (the branch's diff changes no `OpponentHasLost` / `won_by_effect` / leaf /
firebreath code). The shared branch's own Windows CI FAILED at our base fe9575704 (run 51564034031) and went green
at d462dbb24 / a995b08f1, so they are base-commit failures already fixed upstream; they disappear on rebase.
Windows CI for C1 (run 51667218549): 5449/5451, the same two.

## Cost findings for the suite/cost gate (orchestrator summary)

* With no keep table yet, MULLIGAN BOTTOMING playouts dominate some games: seed 11 took 624 s (B1) / >18 min (B2)
  at d3 b20; C1's 8-game probe ranged 35-1067 s per game.
* C2's new searched options (Narset's dig pick axis, Teferi -3 / Chandra -X targets and their cast variants, the
  hand-entry marks) cost 3.8x units on seed 38 gi7 vs the C1 binary (marks alone ~1/4 of it); no lossy cut taken.
  The sub-lethal Chandra X collapse is now fold F4 (section Search cost 5f).
* The CLI default (unlimited budget) at d3 is very slow on this deck (batch A).

## Search cost 5f -- sound loyalty-menu folds F1-F5 (cost subagent, 2026-12-25)

Code: `PlaneswalkersProvider::CollectedActionAllowed` (src/ai/DecisionProviders.cpp, end of file; full soundness
argument in its comment block), flag `MTG_PW_LOYALTY_FOLDS` (EnvOn, **default ON**, `=0` = the unfolded menu; human play
and `MTG_UNPRUNED` keep the full set). All five are SOUND (identity or dominance); none is a lossy narrowing, so none
needs a USER A/B. The engine is untouched (the X > lethal / X = 0 Chandra folds stay in `C1LoyaltyOptions`).

* **F1 identity:** a borrowed loyalty-only ability (Ajani +1, Vraska +1, Teferi +1) beside another loyalty-only ability
  of the same delta on the borrower -> one representative.
* **F2 identity:** a borrowed Vraska -3 at a creature / planeswalker when Bolas's own -3 destroys exactly that.
* **F3 dominance:** a borrowed Ral -2 at the opponent when Ajani -2 (same cost, same damage, plus 3 life) is offered.
* **F4 dominance (the C2 ledger's open collapse):** sub-lethal Chandra -X (own or borrowed) with no other creature-damage
  source present this turn (another unactivated walker of ours, or a hand card, with Chandra/Sorin -X or a non-lethal
  Chandra -8; any borrower counts). A finisher that arrives later acts at a later root (hand-entry continuation keeps
  every walker activation; main 2) where Chandra is still offered. SOUND WHILE the list has no burn / fight / pinger,
  the opponent never blocks, and Ajani -2 / Ral -2 are never enumerated at creatures autonomously.
* **F5 dominance:** on Bolas, options that only make one OPPONENT TOKEN leave (own -3, borrowed Vraska -3 / Karn -3 /
  Kaya -1 / Jace -1 / exactly-lethal Chandra -X) differ only in loyalty: keep the cheapest (ties: first in
  `LoyaltyAbilityRefs` order); all drop beside a borrowed Sorin -X that kills it for no more loyalty.

**Rejected as LOSSY, not shipped (no flag added):** Sorin -X over-lethal X (the life feeds Sorin -9's N: a real
trade); Teferi -3 at our own Birds / Deathrite (hand size interacts with Liliana +1); plan-level combined-damage folds
(would need a new plan-level hook).

**Unit tests:** `test/unit/test_planeswalkers_cost_folds.cpp` (registered in mtg-test). Run via a mini runner linked
against the scratch libmtg-core with the fold object (all seven Planeswalkers test TUs): **72 cases / 1585 assertions,
all pass.** The worktree `build/Release` was NOT rebuilt (the Stage 4 chain uses that binary): the fold binary
`build/scratch/claude-planeswalkers/cost/obj/mtg-fold` is HEAD's libmtg-core.a with DecisionProviders.cpp.o replaced
(Release flags) and relinked; its engine-fp / flag registry are stale (generated headers untouched). **Owed:** a real
`./build.sh` + full `mtg-test` after Stage 4 lands.

**Root-menu probes** (scenario `expect_menu`, plan counts; scratch `cost/menu{A,B,C,D}.json`):

| board | base | folds OFF | folds ON |
|---|---|---|---|
| A Chandra L6, Sorin L6, Bolas L5 vs opp 6/6 + 1/1 tokens | 2868 | 2868 | 2616 (-8.8%) |
| B Chandra L5, Teferi L4, Narset L5 vs opp 4/4 | 192 | 192 | 144 (-25%) |
| C Bolas L5, Jace L3, Vraska L5, Karn L6 vs opp 1/1 + 2/2 tokens | 2272 | 2272 | 1504 (-33.8%) |
| D Bolas L5, Ajani L3, Ral L4, Teferi L4 | 312 | 312 | 258 (-17.3%) |

Folds OFF reproduces the base exactly; the idle row (`cast: (nothing)`) is present in every folded menu.

**Game A/B** (one manifest, 10 games, d5 b20 max_turns 8, seed 2512250+gi, game_index gi, no profile; arm A = HEAD
`build/Release/mtg` (md5 3d3a7066), arm B = mtg-fold; two 1-thread box-lane processes, since a per-job arm would need a
HeuristicArm.h change and a full rebuild): **10/10 digests identical.** Units differ only in gi3 (-181), gi5 (+1613),
gi7 (-1502), gi9 (-1211): the folds fire but never change a decision in these games. Totals A 78,812,014 / B
78,810,733 units (B/A = 0.99998). In goldfish the opponent rarely has creature targets and Bolas rarely sits beside 2+
walkers, so the folds remove real work only on multi-walker boards; they are kept for soundness and census legibility
(USER 2026-10-01), not wall.

**Cost per game at play settings (d5 b20, same 10 games, units; wall is contended and not quoted):** total 7.88M
units/game; bottoming (`[dprog] bot`) 5.59M = **71%**; **excl. bottoming 2.29M units/game** (of which `real` decisions
0.82M). Avg win turn 6.2 (all 10 won by T8). The **0.65x-Hinata bar (USER 12-24) is OWED** -- not measurable on this
box (contended, no same-batch Hinata arm).

**TOP COST LEAD (engine, not done here):** `[rollout-stats] slack0_turns off: extra-turn deck: n=4937 units=27,165,320
share=0.34` -- a third of all units are in turns where the kill-only leaf identity (`MTG_LEAF_KILL_ONLY`) cannot arm.
The label is misleading: Ral Zarek -7 makes the deck an "extra-turn deck", and `deck_free_turn_hand_intact`
(`deck_has_free_turn && DeckLockNeedsLandStrip`) is false because Karn +4 / Liliana +1 / Bolas +1 strip hand cards, so
`freeturn::FreeTurnMayFollow(state)` is always true. A sound per-state certificate "no free/extra turn is reachable
this turn" (e.g. no Ral at >= 7 reachable loyalty, no lock piece castable) in src/ai/FreeTurns.h would let kill-only and
the other NextTurnMayShareRound-gated turn-edge prunes arm. Engine change, full rebuild, needs its own A/B as a play
change.

## Batch E -- USER rulings 12-17 + the list correction (2026-12-26)

### USER rulings 2026-12-26 (verbatim; the ledger's Q1-Q5 + the Bolas +1 question, renumbered 12-17)

* 12 (Karn +4 / Liliana +1 opponent discard choice = the cleanup rule, by kind, tie sheds a land): USER: "12. That makes sense."
* 13 (Liliana -6: which pile does the opponent keep? default: more lands, then more nonland permanents): USER: "13. They should aim to keep a mix if possible. If not, they should keep more lands as you said. (to avoid a lock)"
* 14 (Liliana -6 aimed at us in human play resolves as "sacrifice nothing"): USER: "14. That seems a bit silly, but if you did that in human play you should let the human choose. I won't be bothered much if you leave this out, though."
* 15 (Chandra Nalaar -X, Sorin -X, Vraska -3 vs opponent permanents: enumerate opponent-side now the deck can lock?): USER: "15. How does the deck lock? Bolas and other effects to destroy lands? Removing their hand? I would normally prune those because they are insignificant compared to using the ultimate, but I guess we can detect if we are getting close and use them on that turn."
* 16 (Jace +2 at the opponent pruned unless the free-turn rule is armed): USER: "16. Yeah, it seems better to prune, though I agree that keeping them locked out is worth trying if they are locked or getting locked this turn."
* 17 (Nicol Bolas, Dragon-God +1: what does the passive opponent exile?): USER: "17. I just looked at the physical list and apparently it should be Nicol Bolas, Planeswalker in the list right now. I think I was considering Dragon-God, but we can look at that later in a screen." and "(the rest of the planeswalker deck is the same)"

### What changed, per ruling

| ruling | change |
|---|---|
| 17 list | `decks/Planeswalkers/Planeswalkers.cod`: `Nicol Bolas, Dragon-God` -> `Nicol Bolas, Planeswalker` (1). Nothing else. Dragon-God stays implemented in cards.json (a later screen); its free-turn audit rows stay (they audit EFFECTS). **The Dragon-God +1 question is MOOT for this list.** |
| 17 re-review | **Nicol Bolas, Planeswalker re-reviewed for today's engine** (his entry dated from 2026-08-16, before the real opponent hand and free turns). +3 `destroy_target_noncreature_permanent`: was AUTO-RESOLVED (first opponent noncreature, else an own token / land); now SEARCHED at every opponent noncreature permanent identity class (C1LoyaltyOptions; on board and as a cast variant), own targets human play only (PROVISIONAL, Karn -3 precedent), a stale pin fizzles (CR 608.2b). -2 `gain_control_target_creature`: was ONE action at the best-power opponent creature behind value gates (power > 0, a swing inside the horizon) -- an in-window greedy pick; now every opponent creature identity class, 0-power spawns included (taking a creature is lock-relevant). -9 `damage_target_player_discard_sacrifice` (7): the riders were "inert vs a hand-less opponent (user-approved)" -- a premise false since 2026-11-17; now 7 damage, then the opponent discards seven (each by the cleanup rule), then sacrifices seven, keeping a MIX (one land + one creature) when it keeps two or more and has both, then lands, creatures, others. Opponent only; our own player / walkers NOT OFFERED (PROVISIONAL, the ruling-14 option). DS: enters at 10, the cast + -9 variant is in the cast-variant table. 2HG: head 1 (the -6 convention, disclosed). |
| 12 | Already the implemented default (`OpponentChoiceHandIndex` = `opponentdeck::CleanupShedIndex`); now **USER-approved**. Bolas -9's discards use it too. |
| 13 | `SeparatePilesOpponentKeepsA` (SpellEffects.h, ONE rule for resolver + enumerator dedup). **"Mix" = a pile holding at least one LAND and at least one CREATURE.** Why creature, not "nonland permanent": the lock (FreeTurns.h `LockHolds`) is (no land on the battlefield OR no nonland card in HAND) AND no creature; a kept creature alone keeps the lock off however the hand ends, while a noncreature nonland permanent is read by nothing in the lock. (The passive opponent never casts, so its nonland permanents are its creature spawns and both readings agree in practice.) Rule: the mixed pile when exactly one is mixed; else more lands, then more nonland permanents, then pile A. Split encoding unchanged (lA*64+nA); the nonland permanents are ordered creatures first so pile A's creature count is min(nA, C); the outcome dedup keys on kept (lands, nonlands, creatures). Our split stays searched. Bolas -9's sacrifice choice reads the same definition. |
| 14 | **Left out** (the cheaper correct option): C1LoyaltyOptions emits no self option for -6 in any mode, human play included; the resolver's self branch is a guarded no-op that only a hand-typed line could reach. No "sacrifice nothing" choice is offered. |
| 15 / 16 | **The lock-close gate** (`PlaneswalkersProvider`, MTG_PW_LOCK_CLOSE_GATE, DEFAULT ON): Chandra -X, Sorin -X and Vraska -3 at an OPPONENT permanent (own or borrowed, on board or cast-carried; `CollectedActionAllowed`) and Jace +2 at the opponent (`OffersLoyaltyTargetPlayer`) are offered only when `freeturn::LockReachableThisTurn` (src/core/FreeTurns.h) is TRUE. Provider prune only; the engine still enumerates them (unit-tested). |

### The predicate `freeturn::LockReachableThisTurn` (src/core/FreeTurns.h)

FALSE only when no line of the rest of this turn can end the opponent's coming regular turn with the lock holding; TRUE
whenever that cannot be proven (an UPPER BOUND on what our turn can strip -- the sound direction for the USER's prune).
FALSE when: (0) the rule cannot credit a lock (not armed, no real opponent, decked, lost); (1) some head stays unlocked --
it still holds a sure land and a plain nonland after any k of our hand-stripping activations (the reachable-lock
certificate's argument, counted), or it can be stripped neither of every battlefield land nor of every nonland hand card;
(2) the creature-removal capacity is below the opposing creatures. Capacities are summed over every activation still
available this turn: our unactivated walkers on the battlefield, plus walkers cast this turn from HAND OR LIBRARY (library
counted as fully reachable), at most n_cast of them within the mana bound M = untapped mana + floating + 2 (land drop) + 2
per Ral +1, each at the largest Doubling Season entry loyalty that mana allows; Oath of Liliana's edict per copy in any zone
(re-buy). Over-counts on purpose: one activation is counted in all three capacities; the opponent's draw, land drop and a
spawn due are ignored. FAIL-CLOSED (TRUE) on: an unclassified loyalty effect, an ability-borrowing walker, a nonland
non-walker card other than Doubling Season / Oath of Nissa / Oath of Liliana / a haste-free mana creature, a lock-trait strip
param, a queued extra turn, or an extra-turn ability that could act this turn (Ral -7). Not memoised (card numbers are
deck-local; a cross-game fingerprint would not be safe). **Not wired into `FreeTurnMayFollow`** (the 5f kill-only lead): that
is a play change for the engine's turn-edge prunes and needs its own A/B -- left as the next cost item.

DISCLOSED (USER-ruled lossy prune): on a not-close turn the gate also drops these abilities' value for a lock on a LATER
turn, and Sorin -X's life (the N of his own -9 -- batch C2 / 5f kept every Sorin X for exactly that trade).

### How does the deck lock? (the USER's question in ruling 15, answered from the code)

The lock (FreeTurns.h `LockHolds`, checked at the END of each opponent turn): every opponent head has (NO LAND on the
battlefield OR NO NONLAND CARD in hand) AND the opposing side has NO CREATURE (a spawn due next turn counts only while the
opponent controls a land). The pieces in this list (with Nicol Bolas, Planeswalker):

* Strip the opponent's LANDS: Ajani Vengeant -7 (every land of the target player); Karn Liberated -3 (exile one permanent);
  Nicol Bolas +3 (destroy one noncreature permanent) and -9 (it sacrifices seven permanents); Liliana of the Veil -6 removes
  lands too but under ruling 13 the opponent always keeps a pile with a land, so -6 never takes the last land.
* Strip its NONLAND HAND: Bolas -9 (discards seven = its whole hand on our turn); Jace -12 (its hand is shuffled into its
  library after the library is exiled); Karn +4 and Liliana +1 (one card each -- but the opponent picks by the cleanup rule,
  shedding the MORE COMMON kind over hand + battlefield, so with lands in play it sheds hand LANDS first: these feed the land
  route more than the hand route).
* Remove its CREATURES (the spawns): Chandra -X / -8, Sorin -X, Vraska -3, Jace -1, Kaya -1, Karn -3, Liliana -2 / -6, Teferi
  -3, Elspeth -3 (power >= 4 only), Bolas -2 (steal) / -9, Oath of Liliana's ETB edict. With the land route the spawn land
  requirement also stops NEW spawns.

Realistic lines: (1) **Bolas -9** -- Bolas cast under Doubling Season (enters at 10: Season 5 mana then Bolas 8) or two
turns of +3 (5 -> 8 -> 11). The opponent is left with no hand and at most a few permanents; at its next end step it either
drew a land and played it (no nonland in hand) or drew a nonland (no land): locked unless a creature survives or a spawn
lands. Sustained by Bolas +3 / Karn -3 on its new land and Liliana +1 / Karn +4 on its new card each turn. (2) **Ajani -7**
once the opponent's hand holds no land (it has played them; Karn +4 / Liliana +1 shed hand lands by the kind rule) --
Ajani at 7: two Seasons (enters at 12), or one Season and a +1. (3) **Jace -12** (two Seasons: enters at 12) -- its library
becomes its former hand, mostly a deck-out clock (opponent_decked when it empties). The single-card strippers alone almost
never lock: the opponent holds two lands and two nonlands after the opening hurdles and plays a land every turn.

### Free-turn trait audit (GoldFishRunner.cpp)

* `DeckMayLockOpponent`: IN `destroy_target_noncreature_permanent` (Bolas +3: a single-target land removal, USER 2b),
  IN `damage_target_player_discard_sacrifice` (Bolas -9); OUT `gain_control_target_creature` (creature only). Comment rows
  added with reasons; the Dragon-God rows stay (effects, not the list).
* `DeckLockNeedsLandStrip` (hand-touching list): + Bolas -9 (discards the hand). +3 stays out (battlefield only).
* `DeckTouchesOpponentZones`: unchanged (Bolas reads no opponent library).
* **FIVE COLOUR (a suite deck) RUNS BOLAS, PLANESWALKER and is now a LOCK-TRAIT deck.** The old +3 had been destroying the
  opponent's lands since 2026-11-17 (an audit hole). Consequences for Five Colour: hurdles, the by-kind cleanup and the
  spawn land requirement arm; `DeckLockNeedsLandStrip` is false (-9), so the turn-edge prunes stand down at every node (the
  certificate cannot apply) -- expect its smoke/regression GT to move and its search cost to rise. Its +3 / -2 menus also
  change (searched targets; the -2 now offers 0-power spawns). The per-state certificate extension (no hand-stripping
  ability reachable THIS turn -- for Five Colour: only a Bolas already at >= 9) is the natural fix; it is the same work as
  wiring the predicate into `FreeTurnMayFollow`, a play change with its own A/B (NOT done here).

### PROVISIONAL deferrals (batch E)

* Bolas, Planeswalker +3 at OUR OWN permanents: human play only (Karn -3 precedent). **Batch F (USER ruling 6): except
  our own land / land Aura when no opponent target exists and the +3 makes the ultimate payable next turn.**
* Bolas, Planeswalker -9 at our own player / walkers: not offered, human play included (the ruling-14 option, applied by
  analogy -- discarding / sacrificing our own seven is a pure loss). **SIGNED OFF by the USER 2026-12-26 (ruling 6).**
* Bolas -9 and Liliana -6 in 2HG act on the first head only (no head axis). **SIGNED OFF by the USER 2026-12-26 (ruling 6).**

### Validation (batch E)

All in the small-job lane. **Deviation from the brief:** `--slots 2 --cap-gb 4`, not `--cap-gb 10` -- the lane admits a
2-slot job only with 2 x cap + 2 GB free, and beside the Cantrips run only ~11-12 GB was available, so a 10 GB (box-lowered
to 8 GB) request waited indefinitely. A lower per-slot cap is the more conservative setting; every build/run fit under it.

* Release `mtg` + `mtg-test` built (2 jobs), rc 0. No new warnings in the touched files.
* **Full `mtg-test`: 5489 cases, 5487 pass, 2 fail = the two known pre-existing ones** ("Moltensteel can pay life for a
  Firebreathing activation in upkeep", "Leaf game over: ..."). Two of my own test defects were found and fixed on the way:
  the -9 case dereferenced Bolas after state-based actions had removed him at loyalty 0 (a segfault that aborted the run),
  and the cost-fold fixture's fail-closed trick (a Dragon-God in our library) stopped working because the bound correctly
  SKIPS a walker it cannot cast with no lands -- the fixture now uses an unclassified nonland (Lightning Bolt), which fails
  closed at any mana.
* Scenarios (`mtg --scenario`): `planeswalkers_bolaspw_ds_minus9` (NEW: win T6 needs the cast + -9 at the doubled entry
  loyalty) PASS; `planeswalkers_bolas_borrows_chandra`, `_bolas_ds_minus8` (Dragon-God, card-level), `_sorin_vampire_knights`,
  `_vraska_assassins_win` PASS; Five Colour's `fivecolour_domain_widen`, `_haste_dork_mana`, `_script_attack_pin` PASS.
* `audit_viewer_decisions.py --no-sweep`: identical to batch D (34 defs; the one Oko advisory).
* Sanity batch, 8 games d3 b20 (seeds 2612260-7, `mtg --batch`, 1 thread): games 0-6 all WON (T6, T6, T7, T6, T6, T6, T5);
  game 7 was aborted by MY OWN lane RSS cap (`MTG_RSS_CAP_GB=4`, 4.06 GB) -- a lane-safety setting, not an engine failure,
  but note it beside the Stage 4 OOMs at caps 12/15 (memory is a known Planeswalkers item). Units/game 17K-18.4M (the large
  ones mulligan/bottoming-heavy). Per-unit speed 8.6K-9.2K units/s on the long games vs batch D's 6.6K-10.1K at the same
  d3 b20 on the old list: the predicate adds no visible per-unit cost (wall is contended and not otherwise quoted).
  `--batch` writes no per-game logs, so Bolas plays in natural games are evidenced by the scenario + units, not this batch
  (one 8-drop copy in 60 cards rarely resolves in 8 games).
* NOT run here (parent's): Stage 4, smoke/regression. **Five Colour's GT is expected to move** (lock trait + Bolas menus).

## Batch F -- USER rulings 5 / 6 (2026-12-26): the lock-close gate extended, the window lever, Bolas +3 at our land

### The questions and the USER rulings (verbatim, 2026-12-26)

* Q5 (asked): "Extend the 'only when the lock could close this turn' prune (today: Chandra -X, Sorin -X, Vraska -3 at
  opponent permanents, Jace +2 at the opponent) to Karn -3, Kaya -1, Jace -1, Liliana -2, Teferi -3, Elspeth -3 and Bolas -2?"
  USER: "5. I think it makes sense except that Bolas steals the creature which gives us an attacker, Karn can hit any
  permanent so we should only bound it if we are far off from locking them. Teferi draws a card and shouldn't be bounded
  for that reason. The rest seem to fit the criteria. We might want to make it slightly less aggressive than locking this
  turn, locking next turn is possibly okay, but we could test both options."
* Q6 (asked): "Sign off: Bolas +3 never destroys our own permanents unless a human chooses; Bolas -9 never at us; in 2HG
  Bolas -9 and Liliana -6 hit the first opponent."
  USER: "6. Hmm +3 is a bit tricky because if we don't have the targets we cannot activate it. It might be worth considering
  the +3 to destroy a land or sprawl if that is the last one required to ultimate next turn. The rest are fine."
* Ruling 6 refinements (USER, same day, relayed verbatim): "For 6. Bolas' +3 I would try to prune that heuristically just
  a little. For example picking a land or other permanent we don't need first. Choosing an option that produces fewer
  colours if we have to choose." and "An extra Oath of Nissa is probablly the first target." and "I guess extra in this
  context could mean that we are casting one or have an extra one in hand. That actually might suggest a case where we
  want to cast it late." and "Having it in hand might not be enough, though. Casting it in the plan would be an option
  that would make it more of an obvious choice."

### What changed

| ruling | change |
|---|---|
| 5, the gate | `PlaneswalkersProvider` (MTG_PW_LOCK_CLOSE_GATE, still DEFAULT ON) now also gates **Kaya, Orzhov Usurper -1** and **Jace, the Mind Sculptor -1** at an OPPONENT permanent (`CollectedActionAllowed`, own or borrowed, on board or cast-carried), **Liliana of the Veil -2** at the opponent (`OffersLoyaltyTargetPlayer`) and **Elspeth, Sun's Champion -3** (no target; the engine enumerates it only when an opponent creature has power >= 4, and its only gain is that removal). Provider prune only; the engine still enumerates every one (unit-tested). **NOT gated** (the USER's exceptions): Nicol Bolas, Planeswalker -2 (the steal is an attacker), Teferi, Time Raveler -3 (it draws a card). |
| 5, the window | **`MTG_PW_LOCK_CLOSE_WINDOW`** (an integer; unset / <= 1 -> 1, >= 2 -> 2; DEFAULT **1**): 1 = the gated abilities need the lock reachable THIS turn (`freeturn::LockReachableThisTurn`, batch E); 2 = by the end of the opponent's turn after our NEXT turn (`freeturn::LockReachableByNextTurn`, new). Applies to all nine gated abilities (the batch E four + the four above) except Karn. Default stays 1 until the A/B below (the USER: "we could test both options"). |
| 5, Karn | **Karn Liberated -3** at an opponent permanent (land or nonland) is offered whenever `LockReachableByNextTurn` is TRUE, **regardless of the window lever**, i.e. bounded only when the lock is not reachable this turn or next. This reading of "far off" was **APPROVED by the USER 2026-12-26** (below). |
| 6, Bolas +3 | With **NO opponent noncreature permanent** (so +3 is otherwise not activatable), +3 may target one of our OWN noncreature permanents, **only when this +3 makes the ultimate payable next turn**: loyalty < 9 and loyalty + 3 >= 9 (9 = the ultimate's cost, read off the card's largest minus). The engine models Doubling Season as never doubling a + loyalty COST (SpellEffects.h borrowed-cost note), so +3 adds exactly 3 (loyalty 6, 7 or 8). Mechanism: a new provider hook `DecisionProvider::OwnPermanentLoyaltyTargets` (DEFAULT empty = none), consulted by `C1LoyaltyOptions` only when no opponent target was emitted, with one representative per own identity class (Bolas's own name excluded); it returns the admitted classes in search order and the engine emits exactly those (searched). **The Planeswalkers provider's order + light prune (the refinements):** "needed colours" = the coloured pips of the walkers in our HAND (none while another Oath of Nissa stays); a candidate is UNSAFE when without it no other mana source of ours makes a needed colour. **The "extra" Oath of Nissa** (the USER's final reading): the on-board Oath is the FIRST class only when the SAME PLAN also casts an Oath of Nissa from hand AFTER the +3 (the legend rule takes a copy anyway). **That case cannot arise in today's plan structure** (below: casts precede every loyalty activation inside a plan, and these options are emitted per activation before plans are composed), so no "first" tier is implemented; a copy merely held in hand changes nothing ("Having it in hand might not be enough"), and the on-board Oath is ranked by the general rule. Tiers: **0** a permanent we don't need: an Oath of Nissa whose any-colour mana no held walker needs (or with no walker card left in hand or library), or a land / land Aura whose colours other sources still cover; **1** any other land / land Aura; **2** any other nonland permanent (Doubling Season, a needed Oath, Oath of Liliana, another walker). Order: safe, tier, FEWER colours produced, battlefield order. **The cut: the best TWO safe classes**; a tier-2 class only when no tier-0/1 class is safe; when none is safe, the single best (cheapest to lose) -- so one option always stays when the activation is allowed. **Legend rule:** Oath of Nissa is legendary and `EffectHandler::Resolve` runs `EnforceLegendRule` at resolution, so two copies never coexist on our battlefield -- hence "extra" = a copy in hand. **CAST-ORDER RULE "Oath of Nissa cast after Bolas +3 when the +3 targets our other Oath" -- APPROVED by the USER 2026-12-26.** NOT implementable as plan ordering today: a plan runs all its hand casts first and its board activations (every loyalty activation) in the TRAILING pass after them (`TurnSolver::OrderTrailingActivations`; no hook puts a cast after an activation inside one plan), so a single plan holding both would cast the Oath first, the legend rule would remove a copy, and the +3's pin would go stale (CR 608.2b: it destroys nothing). The right sequence is still FINDABLE with no new branch: the +3 at one root and the Oath cast at a later root (a breakpoint continuation, main 2, or next turn). No solver change made (as instructed). MTG_UNPRUNED lifts the loyalty test and the cut (every class). **The list has no land Aura** (no Utopia Sprawl), so the Aura branch is there for "sprawl" only. **Five Colour** (also runs Bolas, Planeswalker) is NOT affected: it is not routed to `PlaneswalkersProvider` (unit-tested) and the generic hook returns none. |
| 6, the rest | **SIGNED OFF** by the USER ("The rest are fine."): Bolas -9 is never offered at us (human play included); in 2HG Bolas -9 and Liliana -6 act on the first opponent head. These leave the batch E PROVISIONAL list. |

### `freeturn::LockReachableByNextTurn` (src/core/FreeTurns.h) -- how the next turn is bounded

`LockReachableThisTurn(s) || LockReachableUncached(s, 2)`. The batch E bound was refactored into `LockReachableUncached(s,
turns)`; `turns == 1` is the batch E bound unchanged, and every `turns == 2` term is >= its one-turn value, so window 2 is
a superset of window 1 (the OR makes that exact). Same contract: FALSE only when no line of the rest of this turn plus our
next turn can end the opponent's following turn locked; TRUE whenever that cannot be proven; fails closed on exactly the
same cards. The second turn is bounded by:

* every walker of ours on the battlefield activates AGAIN next turn, at its loyalty after this turn's best + (one that has
  activated this turn: at its current loyalty); both activations are counted in every capacity;
* every walker castable this turn or next (hand or library) is counted with BOTH activations (entry loyalty, the
  Doubling Season shift as before, then entry + its best +); each must fit one turn's mana (the larger of this turn's
  bound and next turn's), the number cast is bounded by both turns' mana together;
* next turn's mana = every mana permanent of ours, TAPPED included (it untaps), + 2 for this turn's land drop + 2 for next
  turn's + 2 per Ral Zarek +1 (a Ral that already activated this turn counts next turn) + 2 per haste-free mana creature
  in hand / library;
* Oath of Liliana: one edict per copy per turn (a Teferi -3 re-buy + recast each turn);
* the opponent's draws, land drops and spawns are ignored (an over-count of the lock), except that the counted certificate
  ("it keeps a sure land and a plain nonland") needs one sure land MORE (its first turn's land drop takes one; the sure
  land left at the start of its second turn is played AFTER our next turn, so nothing of ours can remove it), and both the
  certificate and the hand route credit its two cleanups with max(0, hand + 2 - 7) discards (the lock is read after
  cleanup: GameEngine runs EndOfTurnCleanup, then NoteOpponentTurnEnd).

Not memoised (as batch E). Not wired into `FreeTurnMayFollow` (still the separate 5f item).

### The window A/B (PLANNED, NOT RUN -- the box is busy and this deck has OOM history)

One pooled `mtg --batch` manifest, **arms innermost** (each game appears as `window=1` then `window=2` back to back, same
seed, same `game_index`), on **held-out seeds** (not the smoke/regression/overnight seeds; e.g. a fresh base 26122700+),
the deck's shipped settings (play depth / budget from the profile once Stage 4 lands; the profile attached), the only
difference `MTG_PW_LOCK_CLOSE_WINDOW=1` vs `=2` (per-job env in the manifest). Size: start at 200 games per arm and extend
in the SAME manifest shape if the paired delta's se is above ~0.03 turns. Read: paired avg win turn (rounds metric),
win rate, units/game (window 2 enumerates more, so its cost per game rises), and the per-game digest diff count. Bar (the
NO-GREEDY / lossy-lever rule): window 2 is adopted only if it is net <= 0 on the paired aggregate; the USER decides. Run
under `MTG_RSS_CAP_GB` and the heavy lock, one big process, after Stage 4.

### Validation (batch F)

All in the small-job lane (`--slots 2 --cap-gb 4`, builds at 2 jobs). No batch, no A/B (the box is busy; deck has OOM history).

* Release `mtg` + `mtg-analyze` + `mtg-test` built, rc 0; no new warnings in the touched files.
* New `test/unit/test_planeswalkers_batch_f.cpp` (9 cases): lever parse/default/override; `LockReachableByNextTurn`
  (not armed, far, close, a walker's next activation after its + -- Ajani 6 -> 7 -- and FALSE once it activated, a GENUINE
  next-turn lock (7 tapped lands + Season + Bolas in hand), fail-closed); Kaya -1 / Jace -1 / Liliana -2 / Elspeth -3
  offered only when close (and still enumerated by the engine); the window lever opening Jace -1 / Liliana -2 on a
  next-turn lock and staying closed when far; Karn -3 by the two-turn predicate at window 2 (far: closed) and window 1
  (next turn: open); Bolas -2 / Teferi -3 ungated; Bolas +3 own targets (loyalty 6-8 only, none at 5 / 9, opponent target
  wins, raw engine none, Five Colour not routed / hook empty), the order + cut (fewer colours, needed colour protected,
  all-unsafe keeps one, Doubling Season only when alone), Oath of Nissa by the general rule (a copy in hand changes nothing).
* Planeswalker-named unit cases: 31/31 pass (1497 assertions). One of my own fixture defects fixed on the way (the bare
  "close" state had a 1/1 and no remover, so condition (2) correctly made it FALSE).
* **Full `mtg-test`: 5498 cases, 5496 pass, 2 fail = the two known pre-existing ones** ("Leaf game over: ...", "Moltensteel
  can pay life for a Firebreathing activation in upkeep").
* Scenarios: all five `planeswalkers_*` and all three `fivecolour_*` PASS.
* Play change (USER-ruled lossy prune extended; DEFAULT window 1): Planeswalkers' play moves; Five Colour's does not (not
  routed to this provider; the FreeTurns.h refactor keeps the one-turn bound byte-for-byte). Smoke/regression not run here.

### USER rulings on the batch F questions (verbatim, 2026-12-26)

USER: "Yes, that makes sense for Karn. Yes, the extra Oath of NIssa should be cast after using +3."

1. **Karn -3 "far off"** = `LockReachableByNextTurn` FALSE, fixed regardless of the window lever: **APPROVED**.
2. **Cast-order rule "Oath of Nissa cast after Bolas +3 when the +3 targets our other Oath"**: **APPROVED**. Realised
   ACROSS ROOTS today (the +3 at one root, the Oath cast at a later root; inside one plan casts precede every loyalty
   activation), no solver change in batch F.

### Still open (batch F)

* **DONE (batch G, see below) -- was: APPROVED, OWED -- the Oath-after-+3 order is a FIXED within-plan order.** USER (2026-12-26):
  "2. I would allow it in one step. Essentially extra Oath of Nissa go after Bolas' ability whereas the first goes
  before." So: when our battlefield already holds an Oath of Nissa (the cast one is "extra"), a plan's Oath of Nissa cast
  from hand runs AFTER Nicol Bolas, Planeswalker's loyalty activation in that plan; with no Oath on our battlefield (the
  first), the cast stays where it is now, before the activations. NOT two branched orders. With it, the on-board Oath is
  the FIRST Bolas +3 own-target class in a plan that casts the extra Oath. Needs a solver hook (a provider-declared cast
  that runs after a named trailing activation). Unit-test both cases; report how often it fires in a pooled batch and its
  cost in units.
* (Not a question yet.) **The window (1 = this turn, 2 = by next turn)** for the other gated abilities: default stays 1 until the A/B above runs
  (after Stage 4); it becomes a USER decision when the A/B is in.

## Batch G -- the extra Oath of Nissa after Bolas' ability, in one plan (2026-12-26)

USER (verbatim, 2026-12-26): "2. I would allow it in one step. Essentially extra Oath of Nissa go after Bolas' ability
whereas the first goes before."

### What changed

* **New provider hook pair** `DecisionProvider::DefersCastsPastActivations()` / `CastFollowsActivation(s, cast, act)`
  (default false / false). Asked by `ApplyPlanDirect` -- the ONE applier since one-applier step 4, so search, rollout,
  d0 runner and executor apply the same order by construction (there is no AIEngine twin left to keep in lockstep) --
  once per top-level plan, on the board the plan's cast section starts from, for every (hand cast, trailing
  `ActivateLoyalty`) pair. Never in human play. Every other deck pays one virtual call per apply.
* **The hold.** `arm_cast_action` now records which plan action is being cast; `apply_one` HOLDS a cast the provider
  placed after an activation (right after its partition-truncation return, so a truncated section's cast stays uncast
  as before), moves its line-order note, and the trailing pass releases it right after the anchor's `ActivateLoyalty`
  (the Chandra nested-cast route: `arm_cast_action` + `apply_one`). A hold whose activation never ran is cast at the end
  of the main trailing pass. The prepaid mana (BatchPrepayMainCasts still sees the cast) waits in the float; the loyalty
  activations in between cost no mana.
* **PlaneswalkersProvider**: `CastFollowsActivation` is true when the cast is an Oath of Nissa
  (`walker_spells_any_color_mana`), an Oath of Nissa of ours is on the battlefield (this copy is the extra one) and `act`
  is a Nicol Bolas, Planeswalker activation of ours (any of his abilities, the ruling's "Bolas' ability"). With no Oath on
  board the cast is the first Oath and stays in the cast section, before the activations, so its any-colour mana still
  serves the walkers the plan casts.
* **Bolas +3 target order**: with a copy of the on-board Oath IN HAND, the on-board Oath class is PREPENDED (searched
  first) ahead of the general rule's classes, which all stay. The options are emitted per activation before plans are
  composed, so "a plan that casts the extra Oath" is approximated by "a copy is in hand". This only ADDS an option: plans
  with and without the cast are both composed and scored. (Batch F's test "a copy merely held changes nothing" is
  replaced by this rule.)
* **Lever** `MTG_PW_EXTRA_OATH_LATE` (default ON; =0 restores the cast-section order and the general target rule), a
  per-job `heurarm` slot (`PW_EXTRA_OATH_LATE`) so both arms share one pooled batch. Diagnostic
  `MTG_PW_EXTRA_OATH_TRACE=1` prints `[cast-after-act] job=.. T.. real=0|1 <card>` at each release (real = the executor's
  committed apply).

### Validation (batch G)

* Unit: `Planeswalkers batch F: the extra Oath of Nissa is cast after Bolas' +3; the first Oath before the activations`
  (extra: executed line order is activate Bolas then cast Oath, the cast noted once; Bolas 9; the old Oath gone, the new
  one on the battlefield, one Oath total. First: the cast precedes the activation. Five Colour's provider and the generic
  one defer nothing) and the amended Oath target-order case (the copy in hand prepends the on-board Oath). PW/Bolas-named
  cases: 39/39 pass. Full mtg-test: 5499 cases, 5497 pass, the 2 known pre-existing failures (Leaf game over; Moltensteel
  Firebreathing in upkeep). Scenarios planeswalkers_* (5) and fivecolour_* (3): all PASS.
* Pooled A/B (one `mtg --batch`, arms innermost by the per-job lever, held-out seeds 26122800+i, d3 b20, 10 paired games):
  ZERO releases (search or real, `MTG_PW_EXTRA_OATH_TRACE=1`), 0/10 digests differ, units identical (41,443,130 both).
  The situation is rare (Bolas costs 8); the window A/B will carry the trace for a larger sample. (A first run of this
  A/B used a binary whose objects had raced the edits -- discarded; the numbers above are the rebuilt binary's.)

## Batch H -- duplicates: the extra Oath replaces the on-board one late; duplicate walkers after the first copy (2026-12-27)

### USER rulings (verbatim, 2026-12-27)

On the extra Oath of Nissa (the user's item 17 of the 2026-12-27 question list; not batch E's ruling 17):

> 17. I guess +3 but realistically we just always cast duplicates there in my opinion. Essentially we do most of the
> casting with the existing Oath and then replace it later in the line whether or not Bolas chooses to take advantage.
> This is important to allow because our main purpose in casting the Oath is usually to get the card, rather than for
> Bolas Fuel. (and he might have opponent targets as well)

On duplicate walkers:

> Second copy of a walker that's already on our board is not dead, you are correct. Duplicates should be played after the
> first ones have used their ability. Even better if there is a Doubling Season out as we may be able to ultimate with the
> new one. However, they typically aren't high value compared to other non-dead cards unless we have the ability to use
> their ultimate upon landing.

> (duplicate walkers still likely beat unnecessary lands and that kind of thing, because at least they do something)

> But there aren't that many duplicate walkers in the deck anyway. It is just Ral, Teferi, Oko and Ajani.

> Usually when you are replacing a walker with a new one from hand you want to use the most impactful ability you can,
> often a minus ability of some sort. This is because their counters don't matter anymore.

(List check, `decks/Planeswalkers/Planeswalkers.cod`: Ajani Vengeant 2, Ral Zarek 2, Oko, Thief of Crowns 2, Teferi, Time
Raveler 2 -- every other walker is a single copy. The implementation is generic: any walker we already control.)

### What changed

* **Extra Oath of Nissa (`MTG_PW_OATH_REPLACE_LATE`, DEFAULT ON, per-job heurarm slot; needs `MTG_PW_EXTRA_OATH_LATE`).**
  The batch-G hold now waits for Nicol Bolas, Planeswalker's **+3** only (`destroy_target_noncreature_permanent`), not any
  Bolas ability. A plan with no +3 (no Bolas, or Bolas using -2 / nothing) casts the extra Oath **last in its cast section**
  -- after every walker cast the on-board Oath's any-colour mana serves, before the trailing loyalty activations. Route: a
  new provider hook `CastGoesLastInCastSection` on the SAME hold (ApplyPlanDirect's `post_act_casts`, released as the cast
  section closes), not a `CastOrderRank` change. Why: the hold is one applier for search, rollout, d0 runner and executor,
  it changes only the position of one cast inside an already-composed plan, and it does not touch the cast order's other
  consumers (breakpoint condemnation ranges, the payable-order rescue, the opaque-ordering branch, which the generic rank
  does not even reach on a dig-card turn). The first Oath (none on board) is never held. The Bolas +3 own-target rule is
  unchanged: the on-board Oath is an ADDED class, ordered first while a copy is in hand; opponent targets stay; nothing
  is forced. `=0` restores batch G exactly (after ANY Bolas activation, else in rank order).
* **Duplicate walker (`MTG_PW_DUP_WALKER_LATE`, DEFAULT ON, per-job heurarm slot).** Three parts under one lever:
  1. *The hold:* `CastFollowsActivation` is true for a planeswalker cast whose name matches the walker the activation
     belongs to (an on-board walker of ours). The cast (with any cast + activate rider, and its searched legend keep) is
     released right after the old copy's trailing activation. The hold machinery now keeps one anchor PER CAST (it was
     one anchor per plan), so an extra Oath anchored on Bolas and a duplicate Ral anchored on Ral can both hold in one plan.
  2. *The order:* new provider hook `OrdersCollectedActions` / `OrderCollectedActions` (after the CollectedActionAllowed
     restriction in CollectActions; the host aborts if the menu's size changes, so it cannot remove anything). With a copy
     of an on-board, not-yet-activated walker in hand (the Oath +3 rule's approximation for "a plan that casts it"), that
     walker's loyalty options are re-scored in tiers by loyalty cost, most negative first (an affordable ultimate, then a
     smaller minus, then the + abilities), the generic scores kept within a tier. eval is the plans' ordering key
     (EnumeratePlans' (wins, value) sort, Solve's comparator beyond the horizon); the rollout prices every line. Oko has no
     minus on the menu (his -5 is unmodelled), so for Oko this orders +1 (Elk) ahead of +2 (Food): the extra loyalty of
     the +2 is the "counters [that] don't matter anymore".
  3. *The playout keep:* `PlaneswalkersProvider::LegendKeepIndex` (beyond the horizon, the d0 runner, entry routes with no
     searched rider -- the search window twins the keep, see below): among walker copies, the one that can still activate
     this turn, then the most loyalty, then the oldest. Without it a rollout that plays the duplicate after the old copy's
     activation would keep the spent old copy and bin the fresh one.
* **Audit (the USER's "most impactful ability" ruling): does anything remove or deprioritise the old copy's minus lines?**
  No removal. The engine emits every affordable ability (only an unpayable cost is skipped; a minus that takes the walker
  to exactly 0 is offered). `OffersLoyaltyTargetPlayer` drops only the SELF target of Ral -2 / Ajani -2 / Ajani -7 (the
  opponent target stays). The lock-close gate covers none of Ral's, Teferi's, Oko's or Ajani's abilities (Teferi -3 is
  explicitly outside it, batch F ruling 5). The cost folds F1-F5 touch only borrowed abilities (Dragon-God, not in the
  list) and Chandra -X. No "prefer +" or "don't go to 0" preference exists for these four, so the order rule above was the
  only missing piece; no completeness fix was needed.

### The legend rule here (engine facts, checked 2026-12-27)

* `EnforceLegendRule` (SpellEffects.h) runs as the new copy resolves (EffectHandler::Resolve and the inline cast) and
  keeps the copy `LegendKeepPick` names: the searched pin (`Action::legend_keep`: 1 = keep the oldest, the NEW copy dies;
  2 = keep the newest, the OLD copy dies), else the turn's searched keep, else the provider's `LegendKeepIndex` (the
  playout policy; the base rule keeps the oldest).
* **The choice is searched.** CollectActions' LEGEND-KEEP pass twins every legendary cast beside a same-name permanent of
  ours (both answers on the menu, `g_searched_play` only), including each walker cast + activate variant. The age-only
  fold F-E1 (`LegendKeepOldDominates`) applies to vanilla creatures only, so walkers keep both twins. Unit-tested.
* The new copy is a new object (CR 400.7): `loyalty_activated_this_turn` is per permanent, so after the old copy has used
  its ability the kept new copy can still activate the same turn. Under Doubling Season the new Ral enters at 8 and the
  cast + -7 variant (keep newest) is on the menu after the old copy's activation. Unit-tested.
* The walker duplicate is NOT pruned by `OfferDuplicateLegendCast` (that prune is for enter-inert templates only).

### Not changed, for the USER (information, not a question)

* The Bolas +3 at our own on-board Oath is still gated by batch F ruling 6's condition (b): offered only when the +3 makes
  the ultimate payable next turn. With the extra Oath being cast in the same plan the destroyed Oath costs nothing (the
  legend rule would bin a copy anyway), so the gate now hides a free +3 in plans that recast the Oath; and with an opponent
  noncreature permanent present the own target is never asked (the opponent target dominates it). Ruling 17's "(and he
  might have opponent targets as well)" is read as "do not make the Oath wait for Bolas", which is what was built.

### Validation (batch H)

* Unit: `test/unit/test_planeswalkers_dupes.cpp` (7 cases): the duplicate Ral is cast after the old Ral's -2 and the
  NEW copy survives fresh (loyalty 4, not activated); the keep is twinned (legend_keep 1 and 2 on the menu); lever off ->
  the cast goes first and the old copy never activates. Doubling Season: the cast + -7 variant (keep newest) is on the
  menu and runs after the old copy's -2 (the new Ral pays 7 of its 8). Impact order for Ral, Teferi, Oko and Ajani with a
  copy in hand: menu size unchanged, every more-negative option scores above every less-negative one, lever off = the
  generic scores; Ajani at 7: -7 > -2 > +1. Playout keep: the copy that can still activate, then loyalty, then oldest;
  Oath copies keep the oldest. Ruling 17: the +3 is the only Bolas anchor, a plan with Bolas -2 casts the Oath in the
  cast section (before the -2; batch-G arm after it); with no Bolas the Oath is cast after Teferi, whose {W}{U} only the
  on-board Oath pays. PW/Bolas/Oath-named cases (`-tc=*Planeswalker*,*Bolas*,*Oath*`): **59/59 pass** (2089 assertions).
  Scenarios: all five `planeswalkers_*` and all three `fivecolour_*` **PASS**.
* Full unit suite (batch H head 1db90b698 src, freshly built `mtg-test`): **5507 cases, 5505 passed, 2 failed** = exactly
  the two known pre-existing failures ("Moltensteel can pay life for a Firebreathing activation in upkeep", "Leaf game
  over: a depth-0 leafless frame ..."). Log: `logs/planeswalkers/pw-dupes-unit-full.log` (worktree).
* Windows CI: run 52110462320 (1db90b698) failed to BUILD on `test_planeswalkers_batch_f.cpp` (base-branch batch F/G:
  local `GameState far` -- `far` is an empty macro in MSVC's minwindef.h). Fixed in 970a01d34 (renamed `far_s`); run
  52124823632 builds and fails only the same two known pre-existing unit cases as Linux (5503/5505).
  `wip/planeswalkers-20261224-claude` still carries the bug: cherry-pick 970a01d34.
* Pooled A/B (ONE `mtg --batch`, arms innermost by per-job heurarm flags: `on` / `oathoff`
  (`MTG_PW_OATH_REPLACE_LATE=0`) / `dupoff` (`MTG_PW_DUP_WALKER_LATE=0`); held-out seeds 27122700+i; d3 b20, max 8 turns
  -- the shape of every earlier PW sanity run and of batch G's A/B, since the deck has no profile yet; small lane 2 slots,
  cap 8 GB; `MTG_PW_EXTRA_OATH_TRACE=1`). **Apparatus note: `MTG_BOTTOM_ROLLOUTS=0` on every arm.** A first launch with the
  default clairvoyant bottoming ran ~35 min per mulligan game (pre-keep-table bottoming playouts, ~10M units per game) and
  was stopped by me after 6 games; the heuristic bottom pick is the same on every arm, so the pairing holds. The batch
  stopped at the per-process RSS cap (8 GB) inside `dupoff_gi19` (the lever-OFF arm; the known walker-option memory
  growth), with 62 of 72 games streamed: 21 complete `on`/`oathoff` pairs (gi0-20), 20 `on`/`dupoff` pairs (gi0-18, 20).
  | lever | pairs | digests differ | avg win turn on / off | units on / off |
  |---|---|---|---|---|
  | `MTG_PW_OATH_REPLACE_LATE` | 21 | 4 (gi 3, 11, 12, 13) | 6.8571 / 6.8571 (0.0000) | 19,288,789 / 19,261,104 (1.001x) |
  | `MTG_PW_DUP_WALKER_LATE` | 20 | 3 (gi 1, 2, 17) | 6.8500 / 6.8500 (0.0000) | 17,700,174 / 18,344,263 (0.965x) |
  Every differing pair won on the same turn. Real-play releases (`real=1`) in the `on` arm: 8 extra-Oath section-end
  releases in 6 games (gi 1, 3, 11, 12 x3, 13, 19) and 2 duplicate-walker holds (Oko, gi 2 and 17); no Bolas +3 anchor
  fired in real play (Bolas costs 8). Search-side releases: ~4.8M across the batch (most are the Oath section-end hold).
  Both levers FIRE and neither regresses on this sample; both stay DEFAULT ON (a USER-ruled order). The sample cannot
  resolve a sub-turn effect (every pair tied), as expected for situations this rare.
* Raw files: `build/scratch/claude-planeswalkers/H/` (`dupes_ab.json`, `dupes_ab.out`, `dupes_ab.err`, `games/`; the
  stopped full-bottoming attempt `dupes_ab_full_bottoming_partial.*`).

## Running jobs (orchestrator, 2026-12-25 ~01:45 UTC) -- detached, survive the agent

All under /workspaces/MagicDeckTester/build/scratch/claude-planeswalkers/ (D):
* batch-D `mtg-test` build (started by batch D; ~1 TU/min on the saturated box, 199/432 at ~01:40) -> `D/d-unit-build.done`
  (log `d-unit-build.log`).
* 2026-12-25 ~02:05 UTC: the batch-D `mtg-test` build finished rc=0. The full-suite chain is waiting in box_lane for 14 GB
  free (the Cantrips A/B holds the memory).
* DONE: full unit suite at batch D (head 1487da7ae src): 5472 cases, 5470 passed, 2 failed = exactly the two base-commit
  failures (Moltensteel Firebreathing; Leaf game over). Log `D/d-full-tests.log` (the other `TEST CASE:` lines there are
  diagnostic prints, not failures).
* `D/unittest_chain.sh` (PID 326110, finished): waits for that marker, then runs the FULL unit suite once in the small lane ->
  `D/d-full-tests.done`, log `D/d-full-tests.log`. Expect 5472 cases, only the two base-commit failures above.
* `D/stage4_chain.sh` (PID 326109): `flock build/claude-box.lock` then
  `MTG_RSS_CAP_GB=20 python3 scripts/analyze_deck.py decks/Planeswalkers/Planeswalkers.cod --no-rebuild`
  -> `D/stage4.done` (rc), `D/stage4.json`, `D/stage4.err`; writes decks/Planeswalkers/Planeswalkers.profile.json in
  the worktree (commit it). Uses build/Release/mtg built at a67f558bd's src (= HEAD src; verified no src newer).
  Note: no keep table yet, so mulligan bottoming playouts make some games very slow; the cost diagnostic (400 games at
  play settings) may take hours.

## Implementation batches (serial; one integrator at a time on this branch)

* **A -- foundation:** DS entry loyalty; Interplanar Beacon; Oath of Nissa; Oath of Liliana; the shared
  target-player axis for loyalty abilities; `PlaneswalkersProvider` + routing.
* **B:** Ajani Vengeant, Chandra Nalaar, Ral Zarek, Nissa VoZ, Elspeth, Sorin.
* **C:** Vraska, Karn, Kaya, Narset, Teferi, Jace, Liliana of the Veil.
* **D:** Nicol Bolas, Dragon-God (borrowed abilities) -- last, so every walker it can borrow exists.

## Log

* 2026-12-24 Stage 1 coverage; Vivid lands committed (92517ee81).
* 2026-12-24 Batch C1 (Karn Liberated, Kaya, Jace TMS, Liliana of the Veil) implemented + unit-tested (8ebe7811a, 98a239132, 87834b8f0 + ledger).
* 2026-12-24 Batch C2 (Narset, Teferi; Chandra -X / Sorin -X / Vraska -3 / Elspeth -3 on the free-turn lens).
* 2026-12-25 Batch D (Nicol Bolas, Dragon-God: borrowed abilities, +1 / -3 / -8) implemented + unit-tested (a67f558bd, 806758caa + ledger).

### Full unit suite at batch D (parent session, 2026-12-25 ~02:40 UTC)
Binary: worktree `build/Release/mtg-test` from the batch-D build (d-unit-build.done rc=0). Run on 1 box-lane slot
(the queued 2-slot chain was replaced: it needed 14 GB free). Result: **5472 cases, 5470 passed, 2 failed** -- exactly
the two known pre-existing failures ("Moltensteel can pay life for a Firebreathing activation in upkeep",
test_cumulative_upkeep.cpp:193; "Leaf game over: a depth-0 leafless frame ...", test_leaf_game_over.cpp:58), both red
on the shared branch at our base and fixed upstream. Log: build/scratch/claude-planeswalkers/d-full-tests.log.
Stage 4 profile still queued on build/claude-box.lock (stage4_chain.sh).
* 2026-12-25 5f cost folds F1-F5 (d36b2bda2, cd6283447 + ledger): menus -9..-34% on multi-walker boards; 10-game A/B
  digest-identical; cost excl. bottoming 2.29M units/game at d5 b20; bottoming 71%; kill-only lead (34% of units).
* 2026-12-26 Batch E (USER rulings 12-17): list Dragon-God -> Nicol Bolas, Planeswalker; Bolas PW re-review (+3 / -2
  searched, -9 faithful); Liliana -6 mixed keep, no self target; lock-close predicate + provider gate (MTG_PW_LOCK_CLOSE_GATE,
  default on); Five Colour now lock-trait (GT expected to move). Commits 1fb6bfe15, a49a691dc, b7046b156 + this ledger.
  Full mtg-test 5487/5489 (the two known failures).
