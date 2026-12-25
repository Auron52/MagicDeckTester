# Curses -- per-deck analysis ledger

Deck: `decks/Curses/Curses.cod` (USER, 2026-12-24). 60 cards, Jund (B/R/G). Branch `wip/curses-20261224-claude`
(worktree `.claude/worktrees/curses-20261224-claude`, based on `6e02b7a85`).

List: Curse of Bloodletting 2, Curse of Death's Hold 1, Curse of Misfortunes 4, Curse of the Pierced Heart 1,
Curse of Thirst 4, Brainspoil 2, Kodama's Reach 4, Jokulhaups 4, Savage Lands 4, Wildfire 1 (all NEW); Lightning
Bolt 3, Birds of Paradise 4, Utopia Sprawl 4, Toxic Deluge 1, Diabolic Tutor 1, Overgrown Tomb 3, Blood Crypt 1,
Stomping Ground 2, Bloodstained Mire 3, Wooded Foothills 3, Mountain 2, Swamp 2, Forest 4 (already implemented).

Sideboard: none (`sideboard.reachable = false`). Oracle text of every new card: `logs/curses/scryfall_oracle.txt`
(Scryfall, 2026-12-24).

Plan of the deck: ramp (Birds, Sprawl, Kodama's Reach), put Curses on the opponent (Misfortunes tutors another
differently-named Curse onto the battlefield each of our upkeeps; Thirst deals damage = Curses attached at the
opponent's upkeep; Bloodletting doubles damage to the cursed player), and Jokulhaups / Wildfire wipe lands while
the Curses (enchanting a PLAYER) survive.

## Stage status

| stage | status |
|---|---|
| 1 coverage | done: 10 missing (the 10 new cards above); sideboard none; fetch-hold review owed (Mire, Foothills) |
| 2a-2c research | done (6 research agents, drafts in `logs/curses/drafts/`, gitignored scaffolding) |
| 2 integrate | int-a1 done (bba93623e..819a5b7e6); int-b land wipes done on wip/curses-landwipe-20261224-claude 21a1f423b, cherry-picked as 6d99fd030; int-a2 (wiring + Misfortunes + Bloodletting) in progress |
| 2c-ter viewer / 2d review / 2d-bis audit | per-card done for 8 cards; whole-deck pass pending |
| 3 coverage clean | pending |
| 4 baseline profile / 4a provider | pending |
| 4-bis / 5j suite | OWED: cost bar 0.65x Hinata excl. bottoming (USER 12-24); not measurable on the saturated box |
| 5 verify | pending |

## Goldfish facts the models rest on

* Passive opponent, 20 life (2HG: 30 team life, 2 heads); real library + hand from the opponent-deck pool; its turn
  is simulated at the END of ours (`core/OpponentDeck.h`): draw + leftmost land + scheduled spawns. Precedent for
  an opponent-upkeep trigger: Mogis (`mogis_opponent_upkeep`).
* FREE TURNS (`MTG_FREE_TURNS`, DEFAULT ON since 2026-11-22; `docs/design/opponent-lockdown-free-turns.md`): an
  opponent with (no lands OR no nonland hand cards) AND no creatures at the end of its turn gives us a free turn;
  gated on the deck lock trait `GoldFishRunner::DeckMayLockOpponent`. Jokulhaups / Wildfire strip opponent lands,
  so a land wipe is NOT pure downside in goldfish here.
* Target / enchant player: USER rule -- enumerate BOTH players; a provider prunes "yourself" only where provably
  never right.

## Per-card status

| card | tier | status | notes |
|---|---|---|---|
| Curse of Thirst | 3 | done f3f5c0f6e | new player-Curse model: plain Enchantment (never is_aura) + `enchant_player`; `Permanent::enchanted_player` 0 us / 1 opp (2HG head 1) / 2 head 2; opponent-upkeep trigger after Mogis in both worlds; damage via `DealCurseDamage` |
| Curse of the Pierced Heart | 3 | done f3f5c0f6e | "or a planeswalker" inert (PROVISIONAL) |
| Curse of Death's Hold | 3 | done f3f5c0f6e | static -1/-1 in lord bonus + the two SBA fast paths (gated `deck_has_curse_pt`) |
| Curse of Misfortunes | 3 | int-a2 | upkeep curse tutor, searched per-trigger choice decided at the turn boundary; fold MTG_CURSE_TUTOR_FOLDS |
| Curse of Bloodletting | 3 | int-a2 | damage doubling choke `DealPermanentAbilityDamage` + combat + lethal thresholds |
| Brainspoil | 2 | done f3f5c0f6e | removal + `destroy_target_unenchanted`; transmute reused; own-creature prune in provider |
| Kodama's Reach | 1 | done bba93623e | Cultivate shape |
| Savage Lands | 1 | done bba93623e | Seaside Citadel shape |
| Jokulhaups | 2 | done 6d99fd030 | simultaneous destroy; doomed untapped lands float first (mana solver colour) |
| Wildfire | 3 | done 6d99fd030 | own-4 searched menu on chosen_x (`#WF`), opp heads sac oldest 4, 4 dmg sweep once; viewer `sacrifice` x4 |

Free turns: both wipes in `DeckMayLockOpponent`. Land drop after a wipe: `deck_has_land_wipe` in `LandOrderMatters`.

## Out-of-scope bugs found (not fixed here; other decks' play)

* Mogis / Klothys deal no damage in the Gods deck: `dmgev::DealDamageEvent` is a no-op unless the deck arms the
  damage-event model (Gods does not); `test_gods_timing.cpp` hides it by setting `dmg_events_armed = true`. Same
  class as the Keranos fix of 2026-12-23. Mogis kills are also credited a turn late in the rollout (kill-credit
  condition only covers cumulative-upkeep decks).

## Provisional deferrals / defaults (USER sign-off owed)

* Curse of the Pierced Heart: "or a planeswalker that player controls" -- inert (the goldfish opponent never has a
  planeswalker).
* Brainspoil / Jokulhaups "can't be regenerated" -- inert (the engine has no regeneration).
* Kodama's Reach "up to two" -- the search always takes the maximum, as Cultivate (human may stop early).
* Jokulhaups/Wildfire: untapped Birds not floated before the wipe; 2HG teammate's own sacrifices not modelled;
  sequential per-land sacrifice triggers inert.
* CAST ORDER (USER-owned, PROVISIONAL default in CursesProvider::CastOrderRank): Curses (rank 17) before Bolt;
  Jokulhaups 40, land Aura / land-putting spell 45, Wildfire 50, mana creature 55.
* Toxic Deluge: CursesProvider opts in only while an opponent creature is on the battlefield.
* Self-curse prune and Brainspoil own-creature prune: ON in CursesProvider (MTG_CURSES_PRUNE, default on), off in
  human / unpruned play.
* Free-turn rule: NO new wipe fairness veto added (USER's design).

## Viewer decisions (2c-ter)

(pending)

## Approved deferrals

(none)
