# Analysis ledger -- Storage Lands

Deck: `decks/Storage Lands/Storage Lands.cod` (60 cards, R/G). Started 2026-11-28.
Worktree: `.claude/worktrees/storage-lands`, branch `wip/storage-lands`, based on origin
`c24ed0f05` (`HEAD:src` a45c79657).

Plan (as read from the list): ramp on storage lands (Dwarven Hold, Mercadian Bazaar, Hollow Trees,
Rushwood Grove), depletion lands (Sandstone Needle, Hickory Woodlot), Gemstone Mine, Tinder Farm,
Lotus Bloom, rituals (Seething Song, Irencrag Feat) and extra land drops (Exploration,
Burgeoning); finish with Crackle with Power (5X face), Fall of the Titans (X to up to two targets,
surge) or Emrakul, the Aeons Torn (15 mana; extra turn on cast; 15 flying). Maze of Ith and
Drop of Honey are defensive cards; in the goldfish they are near-dead (see Stage 1 notes).

Sideboard: no wish effect, so `sideboard.reachable: false` (correctly unscanned).

## Stage 1 -- coverage (2026-11-28)

Missing (6): Rushwood Grove, Hollow Trees, Drop of Honey, Maze of Ith, Fall of the Titans,
Tinder Farm. Every other card `full` (Emrakul, Burgeoning, Exploration, Crackle, Lotus Bloom,
Irencrag Feat, Seething Song, Dwarven Hold, Mercadian Bazaar, Sandstone Needle, Hickory Woodlot,
Gemstone Mine, Stomping Ground, Forest). No fetchlands (fetch-hold review not required).

| card | proposed tier | notes |
|---|---|---|
| Rushwood Grove | 1 | green Mercadian Bazaar (`storage_land`, `storage_charge_mode: tap`, produces G) |
| Hollow Trees | 1 | green Dwarven Hold (`storage_land`, `storage_charge_mode: upkeep_if_tapped`, produces G) |
| Tinder Farm | 1-2 | enters tapped; {T}: G; {T}, sac: {R}{W} -- check for an existing sac-for-two land param |
| Fall of the Titans | 2-3 | {X}{X}{R} instant, X damage to each of up to two targets; SURGE {X}{R} (no surge in the engine yet) |
| Drop of Honey | 3 | {G} enchantment: upkeep destroy the least-power creature (either side; ties = your choice); sacrifice it when no creatures are on the battlefield. Opponent spawns exist in 8/10 games; it can also kill our own Emrakul. |
| Maze of Ith | 1-2 | land, no mana; "untap target attacking creature, prevent its combat damage" -- the passive opponent never attacks, so the only legal targets are our own attackers, and using it is strictly dominated |

## Stage 2 -- implementation (2026-11-28, Stage-2 integrator)

Oracle text and `mana_cost` for all six came from Scryfall (`logs/storage-lands/scryfall/`), pasted verbatim.

| card | tier | template + params | engine | viewer |
|---|---|---|---|---|
| Rushwood Grove | 1 | basic_land; `produces` [G], `enters_tapped`, `storage_land`, `storage_charge_mode: tap` | none: the storage path is colour-generic (every burst site reads `produces` through EffectiveProducesFor / PermanentManaYield; the only red-keyed storage line is WorldfireProvider's, not this deck's) | A: the storage hold decision (as Mercadian Bazaar) |
| Hollow Trees | 1 | basic_land; `produces` [G], `enters_tapped`, `storage_land`, `storage_charge_mode: upkeep_if_tapped` | none (as above) | A: the pre-draw `storage_hold` decision (as Dwarven Hold) |
| Tinder Farm | 2 | basic_land; `produces` [G], `enters_tapped`, `sac_for_mana_amount` 2, `sac_for_mana_color` **"RW"** (new: a MULTI-LETTER pin = one mana of each letter) | `AddColorToPool` splits a multi-letter pin over its letters; `CreditFixedColorSac` credits -1 {G} (the replaced tap) +1 {R} +1 {W}; the subset colour widening and the human pre-tap faces take every letter. One-letter / empty pins unchanged | A: the crack is the Dwarven Ruins SacForMana plan action |
| Maze of Ith | 1 | custom, no params (a land with no mana ability, like a fetchland without the fetch) | none | none (ability omitted, see deferral D2) |
| Drop of Honey | 3 | custom enchantment; `upkeep_destroy_least_power_creature`, `sacrifice_when_no_creatures` (both new) | `PerformUpkeepDestroyLeastPower` (both upkeeps, after the Overlord sacrifice) over every creature, ours included, by CombatPowerOf, identical tied spawns folded, the death through OnCreatureDies (Emrakul's graveyard shuffle fires); `DropOfHoneyStateCheck` after the destroy, at the end of every resolution (EffectHandler::Resolve and apply_one's drains + its instant/sorcery tail), and at the untap step before spawns; deck stamp `GameState::deck_has_least_power_destroy` (+0 bytes) | A: a tie between DISTINCT creatures is the Reaper board click (`g_play_loyalty_chooser`) |
| Fall of the Titans | 3 | direct_damage; `damage` 0, `targeting` any, `surge_cost` "{X}{R}", `x_damage_max_targets` 2 (both new); keyword `Surge` (new inert tag) | SURGE: `EffectiveSpellCostImpl` takes the surge cost as the alternate base once `spells_cast_this_turn > 0`; `CastXPips` / `CastBaseCost` at every {X} cost site (enumerator, apply_one, executor CastSpellFromHand, SeqWalkFixedOrder, the order lower bound); the enumerator also emits surge-priced variants (`Action::surge_pending`) before any cast when another non-land card is in hand; `SubsetHasUnenabledSurge` keeps one only beside another hand cast ranked strictly earlier; Generic `CastOrderRank` 21 for a surge card. UP TO TWO: `IsXCountTargetSpell` / `XCountTargetCap` put a fixed-N X burn on the Crackle declared-count path (2HG's second head first; executor stack entry, rollout resolver, human target chooser with N as the ceiling, the viewer's `crackle` count sub) | A: X = plan variant (`chosen_x`, every X in human play); targets = the Crackle `target` decision, up to two |

Shared-code fix found on the way (human play only): main.cpp's Crackle target legal set read 2HG's second head
(`CRACKLE_OPP_FACE2`, -3) as a battlefield index (`s.battlefield[-3]`); it is now offered as "Opponent (second head)".

2c-bis (second main): none of the six is second-main relevant (surge is enabled by any earlier spell, not by combat;
no combat resource).

Unit tests: `test/unit/test_storage_lands.cpp` -- green storage burst + idle charge, Tinder Farm pin / crack / the
Helix line, Drop of Honey's upkeep order (spawns first, our Emrakul last, then the shuffle and the sacrifice), its
executor-vs-rollout lockstep, its empty-board sacrifice (both worlds) and the burn-kill check, surge cost semantics,
Fall alone at the printed cost, the Seething Song -> surge line (rollout and executor), and the 2HG second head.

### Provider (Stage 4a)

`StorageLandsProvider : DeckProvider`, an EMPTY derivation (play-neutral). Before it the deck rode **Generic**
(probed with the pre-change binary: `provider=Generic`). Signature `storage_lands`, routed FIRST in
`DetectDecisionProvider`: Drop of Honey's two params OR Fall's `surge_cost` / `x_damage_max_targets` OR a
multi-letter sac pin (Tinder Farm) OR a GREEN storage land (Rushwood Grove / Hollow Trees) -- four cards, none of
them carried by any other deck (the red storage lands are shared with Dragonstorm / Worldfire and are not terms).
`Certificate()`: NotAssessed (what a proof must bound is in the class). Pinned in `test_pirates_provider.cpp`'s
routing table.

### PROVISIONAL deferrals (USER sign-off owed; taken provisionally, nothing blocks on them)

- **D1 -- storage "remove ANY NUMBER" is all-or-nothing (Rushwood Grove, Hollow Trees; also the existing Mercadian
  Bazaar / Dwarven Hold).** The engine's storage tap releases EVERY counter (ManaPayment.cpp: the per-spell partial
  burst was removed for executor/planner fidelity, docs/design/dragonstorm-plan-execution-fidelity-bug.md); the only
  way to bank counters is to leave the land untapped. "Burst 2 of 5 now, keep 3 for next turn" is NOT offered. For a
  deck built on storage lands this is a real line, not an inert one, and fixing it is shared-engine work that would
  move Dragonstorm / Worldfire play. NOTE: the existing Bazaar / Dwarven Hold bracket notes still describe a PARTIAL
  burst; they are stale (the code bursts all) -- not edited here, flagged for whoever owns those cards.
- **D2 -- Maze of Ith's ability omitted (sound fold).** It targets only an ATTACKING creature; the goldfish opponent
  never attacks, so every target is one of our attackers, and it prevents that creature's combat damage. Untapping
  buys nothing here (Emrakul has no tap ability; nothing attacks into it). Strictly dominated in this list.
- **D3 -- Drop of Honey's distinct-tie pick is a fixed rule, not a searched axis.** Opponent's creature first, then
  the newest. Unreachable in this pool (spawns are N/N, Emrakul is 15/15); a deck where it can fire must make it a
  searched pin first.
- **D4 -- Fall of the Titans' second target in a one-head game is face-only.** In 2HG the second head is modelled
  (2X to the team pool). In a one-head game the autonomous search does not offer hitting an opponent creature as
  the second target (goldfish creatures never block; it matters only through Drop of Honey's empty-board sacrifice).
  Human play can pick it (the Crackle target decision, up to two).
- **D5 -- surge "or a teammate":** no teammate exists in this simulator (2HG here = two opposing heads), so "you"
  is the whole condition. Inert.

## Approved deferrals

(none yet)
