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
| 2/3 implement + review | in progress (batches A-D below) |
| 4 baseline profile | pending |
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
| | -X X dmg target creature | not-enum (PROVISIONAL) |
| | -8 10 dmg target player + each creature they control | impl (target-player axis; their spawns take 10) |
| Ral Zarek L4 | +1 tap target permanent, untap another target permanent | impl: the useful half is untapping one OWN tapped mana permanent so the same main can use it again. Which source = mana allocation -> mana-solver choice, NOT a search branch (USER 2026-12-16 rule). Tap half inert (opponent permanent / Ral himself). |
| | -2 3 dmg any target | impl (as Ajani -2 without the life) |
| | -7 flip five coins, extra turn per heads | impl (reuse extra-turn + coin machinery: Stitch in Time / Nexus of Fate params) |
| Vraska the Unseen L5 | +1 destroy creatures that deal combat dmg to her | inert -> loyalty-only |
| | -3 destroy target nonland permanent | not-enum (PROVISIONAL) |
| | -7 three 1/1 black Assassins "combat dmg to a player -> that player loses the game" | impl (token + trigger -> won_by_effect; doubled by DS) |
| Karn Liberated L6 | +4 target player exiles a card from their hand | impl (target-player axis; opponent's choice of card; feeds Kaya -5 and FREE TURNS) |
| | -3 exile target permanent | not-enum (PROVISIONAL) |
| | -14 restart the game | Tier 4 (PROVISIONAL deferral): a restart resets the opponent to 20 life, never earlier win |
| Nissa, Voice of Zendikar L3 | +1 0/1 green Plant | impl |
| | -2 +1/+1 counter on each creature you control | impl (PutPlusCounters, doubled by DS) |
| | -7 gain X life, draw X, X = lands you control | impl |
| Kaya, Orzhov Usurper L3 | +1 exile up to two target cards from a single graveyard; gain 2 if a creature card | impl (graveyard choice: opponent's (feeds -5) / ours) |
| | -1 exile target nonland permanent MV<=1 | not-enum (PROVISIONAL) |
| | -5 dmg to target player = cards they own in exile; gain that much | impl (target-player axis) |
| Narset, Parter of Veils L5 | static: opponents draw max one per turn | inert |
| | -2 look at top 4, may take a noncreature nonland card, rest bottom random order | impl (dig) |
| Teferi, Time Raveler L4 | static: opponents sorcery speed | inert |
| | +1 sorceries have flash until your next turn | inert (deck has no sorceries) -> loyalty-only |
| | -3 return up to one target artifact/creature/enchantment to owner's hand; draw a card | impl: draw always; target = none, or an own non-token artifact/creature/enchantment (Oath of Nissa replay); token bounce dominated by none, opponent spawn bounce identical to none (sound folds) |
| Sorin, Grim Nemesis L6 | +1 reveal top card, put in hand; each opponent loses life = its MV | impl |
| | -X X dmg target creature/planeswalker + gain X | not-enum (PROVISIONAL) |
| | -9 N 1/1 black Vampire Knight lifelink tokens, N = highest life total among all players | impl (doubled by DS) |
| Elspeth, Sun's Champion L4 | +1 three 1/1 white Soldiers | impl |
| | -3 destroy all creatures power >= 4 | not-enum (PROVISIONAL); human play may still offer it |
| | -7 emblem: creatures +2/+2 and flying | impl (Gideon's `emblem_team_pump`, amount 2; flying inert vs no blockers) |
| Jace, the Mind Sculptor L3 | +2 look at top card of target player's library, may bottom it | impl (target-player axis; self = a scry-1 keep/bottom choice) |
| | 0 draw three, put two back in any order | impl (Brainstorm `put_back_from_hand` machinery) |
| | -1 return target creature to owner's hand | not-enum (PROVISIONAL) |
| | -12 exile target player's library; they shuffle hand into library | impl (target-player axis) |
| Liliana of the Veil L3 | +1 each player discards a card | impl (our discard = existing discard decision; opponent discards its choice) |
| | -2 target player sacrifices a creature | not-enum (PROVISIONAL) |
| | -6 piles | not-enum (PROVISIONAL): kills her (6 from 6) for half the opponent's lands |
| Nicol Bolas, Dragon-God L4 | static: has all loyalty abilities of all other planeswalkers on the battlefield | impl (THE deck's engine: borrowed abilities enumerated on Bolas; still one activation per turn per walker; self-references resolve on Bolas) |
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

### Owed: Interplanar Beacon's fed mode (design, from a read-only Plan review 2026-12-24)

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

## Implementation batches (serial; one integrator at a time on this branch)

* **A -- foundation:** DS entry loyalty; Interplanar Beacon; Oath of Nissa; Oath of Liliana; the shared
  target-player axis for loyalty abilities; `PlaneswalkersProvider` + routing.
* **B:** Ajani Vengeant, Chandra Nalaar, Ral Zarek, Nissa VoZ, Elspeth, Sorin.
* **C:** Vraska, Karn, Kaya, Narset, Teferi, Jace, Liliana of the Veil.
* **D:** Nicol Bolas, Dragon-God (borrowed abilities) -- last, so every walker it can borrow exists.

## Log

* 2026-12-24 Stage 1 coverage; Vivid lands committed (92517ee81).
