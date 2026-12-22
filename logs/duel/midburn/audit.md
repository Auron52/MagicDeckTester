# Midrange Burn in 1v1 duels: stage 1 -> 2 audit (2026-12-22)

Branch `wip/duel-midburn` (from `origin/wip/duel-int` 33d43e73f). Cards read from `src/cards/data/cards.json` only.
Citations are `src/` paths at the audit base (line numbers drift after the fixes below). Verdicts: WORKS / PARTIAL /
MISSING / BROKEN. "FIXED" = implemented on this branch (see findings.md).

Opponents: Enchanted Evening (EE: Opalescence bodies, Parallax Wave, O-Ring, Force of Vigor, Calming Verse; shocks +
fetches), Stompy Surprise (elves, Hornet Queen, Terastodon, Craterhoof, Apex Altisaur), Merfolk (lords, Vial, Hexcatcher,
Sink into Stupor, Spreading Seas, Tide Shaper), Unpredictable Cyclone (Remand, Toxic Deluge, Emrakul/Ulamogs, shocks).

## Provider shape

`MidrangeBurnDuel` (`ai/duel/MidrangeBurnDuel.h`) was an empty `DuelBase<MidrangeBurnProvider>`. That is mostly right:
the goldfish provider already answers `SearchesFixedBurnTargets` true (`ai/DecisionProviders.h:1888`) and prunes only OUR
OWN single-target burn targets (`DecisionProviders.cpp:69890`), so BurnDuel's R2-40 overrides are already inherited. The
passive-spawn prune is inert in duels (`opponent_spawns` is nulled by `PrepareDuelState`, `DuelChannel.cpp:2842`;
consumer gated at `SpellEffects.h:21207`). No Burn-by-typeid check misses Midrange Burn (`DuelProviders.cpp:195`, `:229`).
`OpponentProfile::pressures_life` is true for Midrange Burn (about 27 cheap-burn/creature cards, `DuelProviders.cpp:116-131`,
`:280-315`), so the opponents' fetch prune and WP-L levers see a life-pressure deck.

## (a) Chandra, Torch of Defiance as a planeswalker

| Item | Verdict | Where / mechanism |
|---|---|---|
| Cast + loyalty abilities on our turn | WORKS | One `ActivateLoyalty` action per legal ability (`ai/TurnSolver.cpp:51639-51655`), one per walker per turn (`kDupLoyalty :24028`, `SpellEffects.h:19275`); ability + target keyed in the plan signature (`:89942`), so SEARCHED. +1 exile: decline + each payable cast (`:51948-51982`, `ResolveChandraExileCast SpellEffects.h:8842`); the 2 damage crosses as a Life message. +1 mana `:19840`. -3: one action per creature incl. opposing projections (`:52088-52099`), kill crosses as Dies. |
| +1 exile peeks the real library top | PARTIAL (clairvoyant) | `TurnSolver.cpp:51956-51972`: choosing between the two +1s sees the card. Own-deck clairvoyance; not a duel-only defect. |
| -7 emblem target | PARTIAL | `SpellCastEmblemTarget` defaults to the opponent's face (`DecisionProvider.h:2566-2572`, "opponent bodies are passive"): a goldfish premise; the emblem can never hit a creature in a duel. Rare (needs three +1 turns). OPEN. |
| Projected loyalty | **BROKEN -> FIXED** | `Snapshot` never copied `loyalty` (`DuelChannel.cpp:225-395`): "Chandra (opp)" had loyalty 0, so ONE damage there erased the projection and Diff's Destroy killed the real Chandra whatever her loyalty. |
| Loyalty loss crossing | **MISSING -> FIXED** | No Loyalty message (`DuelChannel.h:120`); damage short of lethal never reached the owner. |
| Attacking a planeswalker | **MISSING -> FIXED** | No defender choice anywhere (`ai/Combat.cpp:82` `DeclareAttackerIndices`, `:925` all unblocked damage to `players[opp].life`); `ctrlblock` blocks per attacker only. R2-33 / WP19a, never landed. Stompy, Merfolk and EE's Opalescence bodies could never attack Chandra; Midrange Burn's own search treated her as safe. |
| Blocks defending Chandra | PARTIAL -> lever | The defender's block search (`SearchBlocks DuelChannel.cpp:1239`) runs the real combat on probes, so walker damage now shows; `DefenderLeaf` (`:1080`) has no walker term. Added behind `MTG_DUEL_PW_LEAF` (default OFF, USER question). |
| Evaluation of a walker | PARTIAL | No board/leaf term reads loyalty. The opponent values removing her through the counterfactual forecasts (`develop`/`develop_alt`, `DuelRunner.cpp:3073-3106`): removing the projection reads the forecast without her. Our own Chandra is valued only through her abilities in rollouts. The race lookahead's notional enemy combat (`LookaheadOpponentCombat DuelChannel.cpp:2588`) always attacks the player, so Burn's own turn does not foresee attacks on Chandra. OPEN (evaluation). |
| General 704.5i | PARTIAL | Loyalty death is checked only after a cost (`SpellEffects.h:19934`), in `DealPermanentAbilityDamage` (`:20992`) and the Incinerator trigger (`:8782`); the stack `DirectDamage` path lowers loyalty with no death check (`core/EffectHandler.cpp:1005-1011`). Combat and the Loyalty message now check it. The stack path is OPEN (no opposing walker in this set; our own burn at our own walker is pruned). |
| Other duel walkers | note | Angels (Serra), Beasts/Hydras (Garruk, Nissa), Critter/Heliod (Ajani), Five Colour (Jared, Bolas, Oko) share every fix above. Separate open gaps: Ajani's 0 never enumerated (R2-36), Serra's -6 gated on a passive opponent (`TurnSolver.cpp:51932`), Oko's +1 own targets only (`:52108`), Bolas -2 cross-side control change aborts (`ai/Blocking.cpp:369-372` ctrlblock "forced block plan is illegal"; `Diff` logs `unsupported: control change`, `DuelChannel.cpp:721-725`). |

## (b) Chandra's Incinerator

WORKS on our turn: cost reduction reads `noncombat_damage_received_this_turn[opp]` (`ManaPayment.cpp:5202`), raised by
`RecordNoncombatDamageToPlayer` (`SpellEffects.h:8705`) at every damage site, plan affordability adds it
(`TurnSolver.cpp:13607`). Trigger targets = every creature / walker the damaged player controls incl. projections
(`DecisionProviders.cpp:70555-70568`), one plan variant per target per trigger (`TurnSolver.cpp:108736-108792`), keyed in
the signature (`:32813`): SEARCHED; kills cross as Dies. Trample: the projection keeps it, ctrlblock assigns it.
GAP (OPEN, low): our burn / Lavamancer cast on the OPPONENT's turn resolves in their state, where Incinerator is a
definition-less projection, so its trigger never fires there.

## (c) Grim Lavamancer

Own turn WORKS: one action per (fuel, target), targets restricted to the opponent (face + their creatures / walkers,
`DecisionProviders.cpp:69975`), keyed in the signature (`TurnSolver.cpp:89929`): searched. Opponent's turn PARTIAL
(`ai/duel/OpponentResponses.cpp:638-688`): offered after attackers, after blockers and at the end step; face only at the
end step; a creature only if 2 kills it now (`CreatureTargets :297-339`), so a split kill (Lavamancer + Bolt on a 3-4
toughness lord / elf / Opalescence body) is dropped; not offered at AfterCast, so it cannot respond to removal aimed at
it (Sink into Stupor, a Wave, Deluge). OPEN (completeness: AfterCast when the spell threatens the source; heuristic:
the kill-only prune).

## (d) Price of Progress

Own turn WORKS: `ResolveNonbasicLandDamage` (`SpellEffects.h:32566`) counts each player's nonbasics by controller;
projected lands keep their real card, so EE's Temple Garden / Sunpetal Grove / fetches, Merfolk's Botanical Sanctum /
Unclaimed Territory / Secluded Courtyard / Waterlogged Grove and Cyclone's shocks / Tarn / Bluffs / Landscape / Lounge
count, and our Fiery Islets hurt us. The static plan value counts only the opponent's half (`TurnSolver.cpp:17967`,
`:48501`; ordering only). Opponent's turn MISSING: `IsInstantBurn` (`OpponentResponses.cpp:62-70`) needs `damage > 0` and a
target, so PoP is never offered at instant speed (end-step PoP). OPEN.

## (e) Searing Blaze

Own turn WORKS: `FixedBurnCandidates` Multi pairs each creature with its controller (`SpellEffects.h:21139`); landfall
from `LandEnteredUnderControlThisTurn` (`:6873`). The plan dedup used to collapse "Blaze on creature A" vs "on B" to one
plan (a greedy pick in the window) -- FIXED here by cherry-picking 5c05854bf (key the {opponent, their creature} pin).
Opponent's turn MISSING (Multi excluded, `OpponentResponses.h:50`; 1+1 without landfall). LOW.

## (f) Face vs creature

SEARCHED: every opposing creature / walker is a pin for every fixed burn spell (`SpellEffects.h:21148-21158`), non-face
pins keyed in the signature; Chandra's -3 per creature; Incinerator trigger per target; Lavamancer per target. No greedy
pick in the window. The only one-option picks left: Rift Bolt's suspend cast (below) and Chandra's emblem (above).

## (g) The rest of the list

| Card | Verdict | Notes |
|---|---|---|
| Rift Bolt suspend | BROKEN (OPEN) | `CastOffSuspend` -> `PrepareFixedBurnPin(state, ..., "", pin)` (`SpellEffects.h:32764`) takes `legal.front()` = the face (`:21314`): the upkeep cast's target is never searched. Needs an upkeep decision root (no machinery for a searched own-upkeep choice exists). The hard-cast Rift Bolt is searched. |
| Magma Jet | own turn WORKS (searched scry pin); off-turn **PARTIAL -> FIXED** | the response's pay never applied `cast_scry` (`OpponentResponses.cpp:546-557`); now scries via the provider's burn scry. |
| Skewer spectacle | WORKS | `opponent_lost_life_this_turn` set at every damage site incl. combat. |
| Fiery Islet | WORKS | pain priced by WP-L (`DuelChannel.cpp:2846`), sac-draw at the opponent's end step (`OpponentResponses.cpp:1591-1621`). |
| Light Up the Stage | own turn WORKS; off-turn the staged cards are not read by the response menus (LOW, OPEN). |
| Fireblast | **BROKEN -> FIXED** | `FireblastMountains` (`SpellEffects.h:32591`) and `SacLandOrder` (`OpponentResponses.cpp:365`) used the printed subtype: a Mountain under Merfolk's Spreading Seas / Tide Shaper still paid. Now `LandHasSubtypeNow`. Off-turn Fireblast WORKS (face only when lethal). |
| Chain Lightning | MISSING (LOW) | the opponent's {R}{R} copy is never offered (`SpellEffects.h:32536`); only Cyclone (Steam Vents, Blood Crypt, Seething Song) could pay. |
| Swiftspear | own turn WORKS; prowess from responder casts MISSING (`FireProwess` touches the active player only, `SpellEffects.h:65538`); no active-side instants after blocks (G6, structural). |
| Instant speed on their turn | PARTIAL | Windows AfterAttackers / AfterBlockers / EndStep (`OpponentResponses.cpp:1700`); each option SEARCHED (`SearchResponse DuelRunner.cpp:2392-2457`, pass always offered). Gaps: ONE action per window (no Bolt + Lavamancer at one end step, G5, structural), no upkeep window, PoP / Blaze / staged cards not offered. The own-turn search gives a held instant no value (G9). |

## (h) What the opponents need

| Opponent | Has | Gap |
|---|---|---|
| EE | Wave on Swiftspear / Incinerator / Lavamancer (own turn + response windows), O-Ring on Chandra (searched OR pin), life pricing via race lookahead; `pressures_life` true | Opalescence bodies attacking Chandra: **FIXED** (fan). EE's own life vs burn: WP-L tie lever OFF (USER). |
| Stompy | searched blocks, race lookahead; Terastodon opposing targets on wip/duel-terastodon | attacking Chandra **FIXED**; Hornet Queen fliers vs Chandra via the fan. |
| Merfolk | Sink into Stupor bounces Chandra; Hexcatcher / Wanderer tax counters vs burn; Seas on our Mountains | attacking Chandra **FIXED**; Seas vs Fireblast **FIXED**. |
| Cyclone | Deluge vs our creatures (searched X), Remand vs burn, race forecast | Deluge power read rates a Swiftspear-only board "dead" (feeds only default-OFF levers); life-blind Tarn doctrine on the legacy route (`DecisionProviders.cpp:27306`) -- USER's "life-blind heuristics get a duel variant" applies. |

## Goldfish heuristics this provider inherits (USER: "don't take the goldfish heuristics at face value")

| Hook | Premise | Duel verdict |
|---|---|---|
| `CleanupDiscardShedOrder` / `CleanupDiscardCandidates` resize(1) (`DecisionProviders.cpp:70031-70238`, MTG_MIDRANGE_BUCKET_DISCARD) | burn is face damage only; our creatures are never blocked; our life never matters; one pick (no fan) | **Does not hold.** Lever `MTG_MIDBURN_DUEL_GENERIC_DISCARD` (default OFF): duel uses the generic searched ranking. USER question. |
| Burn scry PICK / ORDER prune (`DecisionProviders.cpp:2567-2708`) | judge a card by curve and castability; no removal need | Partly: no "we need removal" term against creature decks. Proposal only (H8-family). |
| `CastOrderRank` / `OrderOpaqueCastsByRank` (`:70506`) | ordering | holds (order only). |
| `OffersPaidFireblastCast` (`:69997`) | mana upper bound | holds (sound). |
| Fireblast pair fold (`:69910`) | identical basic Mountains | holds once the islandize check is current-type (FIXED). |
| Lavamancer fuel fold / target prune | no graveyard reader; opponent-only targets | holds. |
| `LegendKeepIndex` (`:70538`) | legend rule keep | holds. |
| Chandra emblem face-only (`DecisionProvider.h:2566`) | opponent bodies passive | **does not hold** (OPEN). |
| `TakeFreeCast` (suspend) | life vs Eidolon | holds. |
