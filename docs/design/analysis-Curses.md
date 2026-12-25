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
| 2 integrate | int-a1 done (bba93623e..819a5b7e6); int-b land wipes done on wip/curses-landwipe-20261224-claude 21a1f423b, cherry-picked as 6d99fd030; int-a2: land-wipe wiring ec3b1255a, Misfortunes + Bloodletting (see the per-card rows) |
| 2c-ter viewer / 2d review / 2d-bis audit | all 10 cards (table below); audit_viewer_decisions --no-sweep, provider_audit --check run by int-a2 |
| 3 coverage clean | done (int-a2): missing = [], every card `full`; audit_card_costs rc 0 (14/14 match) |
| 4 baseline profile / 4a provider | pending |
| 4-bis / 5j suite | OWED: cost bar 0.65x Hinata excl. bottoming (USER 12-24). FIRST READ (5f, 2026-12-25, snapshot 2c46341d9, one pooled batch, d5 b20 = the no-profile play shape, seed 2002, **20 games per deck**, contended box): Curses excl. bottoming **4.48 s CPU/game vs Hinata 26.6 s (b20, same batch) = 0.17x** (wall 5.21 vs 31.5 s = 0.17x); bottoming = 86% of Curses' cost (4 mulligan games of 20). Small heavy-tailed sample: confirm on the suite's pooled cost run. Details `logs/curses/perf-5f.md` |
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
| Curse of Misfortunes | 3 | done (int-a2) | `upkeep_curse_tutor`: snapshot beside Emeria's, shared `PerformUpkeepCurseTutor` (UpkeepTail + SimulateEndAndStartNextTurn); WHICH Curse / decline searched on the EMERIA upkeep pin + BoundaryFan digit (ordinals after Emeria's; executor crossing node included); names legal on resolution; lowest-numbered copy; decline = no search, no shuffle; MTG_CURSE_TUTOR_FOLDS (default on) same-upkeep order fold proven by CursesProvider by name; provider ORDER only (Bloodletting > Thirst > Pierced > Death's Hold) |
| Curse of Bloodletting | 3 | done (int-a2) | `enchanted_player_damage_multiplier` 2: `dmgscale` (SpellEffects.h) at DealPermanentAbilityDamage's face branch (Bolt, every Curse upkeep hit), DealEachOpponentAbilityDamage, ResolveCombatDamage (both shapes); 2HG head 2 = `kXBurnHead2` (Bolt target, Curse damage); Bolt target searched (CursesProvider SearchesFixedBurnTargets + PrunesOwnFixedBurnTargets; PrunesPassiveBurnTargets NOT overridden -- free-turn lock); lethal projections / no-win certificate / no-win leaf grade read `dmgscale::LethalThreshold`; all gated on `deck_has_player_curses` |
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
* CAST ORDER (USER-owned, PROVISIONAL default in CursesProvider::CastOrderRank, one table since ec3b1255a): Curses 17
  < Bolt / Diabolic Tutor / Brainspoil / Toxic Deluge 20 < Jokulhaups 40 < Kodama's Reach 45 < Wildfire 50 < Birds 55.
  Utopia Sprawl is 45 ONLY while a land wipe is in hand; otherwise it keeps Generic's ramp tier 5 (cast first onto an
  untapped Forest, so its colour fixes this main's Curses / Bolt). Open alternative for the USER: Jokulhaups FIRST
  (order-neutral vs the Curses / Bolt, which survive / are paid from its float) would let Sprawl keep tier 5 always.
* Curse of Misfortunes: "search, find nothing, shuffle" (CR 701.19b) is not offered, decline is (engine
  tutor_optional convention). (The 4th-simultaneous-trigger item is FIXED, int-a3: the shared Emeria pin is an int32
  with 7 ordinals, so every trigger is searched -- 2d review finding 3.)
* Curse of Bloodletting: a Bloodletting cast earlier in the SAME plan as a Bolt is not credited by the plan-level
  lethal projection (the board multiplier cannot see it); rollouts apply the real doubling, so only the greedy ordering
  under-ranks it. Damage sites this pool never reaches (other decks' burn) do not scale. 2HG combat damage takes the
  attacker's best head (the engine does not model which head is attacked; Birds has 0 power).
* 2HG Bolt head fold in CursesProvider (FoldsBurnHeadsByDamageMultiplier, under MTG_CURSES_PRUNE): only the head with
  more Bloodlettings (head 1 on a tie) -- an identity on a tie, a dominance otherwise (proof at the definition).
  Since int-a3 (2d review finding 1) it folds the ENUMERATION list only (the cast-time legality list keeps both
  heads) and is off while a Bloodletting in hand, or a tutor / transmute with one in the library, could change a
  head's multiplier within the turn.
* Toxic Deluge: CursesProvider opts in only while an opponent creature is on the battlefield.
* Self-curse prune and Brainspoil own-creature prune: ON in CursesProvider (MTG_CURSES_PRUNE, default on), off in
  human / unpruned play.
* Free-turn rule: NO new wipe fairness veto added (USER's design).

## Viewer decisions (2c-ter)

| card | choice | bucket | wiring |
|---|---|---|---|
| Curse of Thirst / Pierced Heart / Death's Hold / Misfortunes / Bloodletting | which player it enchants | A (`target`, players only) | `ResolveCurseEnchantedPlayer` at both cast resolutions; legal = opponent, 2HG head 2, you |
| Curse of the Pierced Heart | "or a planeswalker" | none | no planeswalker in goldfish (PROVISIONAL inert) |
| Curse of Thirst / Death's Hold / Bloodletting | upkeep damage, -1/-1 static, doubling | none | no choice (Bloodletting: several doublers multiply in any order) |
| Curse of Misfortunes | upkeep: which legal Curse, or decline | A (`tutor`) | `PerformUpkeepCurseTutor` -> `g_play_tutor_chooser`; every legal name, unfolded; -1 = decline |
| Lightning Bolt (2HG, Curses) | opposing head 2 as a face target | A (`target`) | `FixedBurnCandidates` adds `kXBurnHead2` <-> `ChosenTarget{0,2}`; label "Opponent head 2 (face)" |
| Brainspoil | destroy target unenchanted creature; transmute | A (`target`; transmute = the existing Channel/tutor route) | int-a1 |
| Kodama's Reach | which basics, which onto the battlefield | A (`tutor_etb`, sequential picks) | `PerformLandSearch` |
| Savage Lands | colour on tap | none (mana solver) | -- |
| Jokulhaups | none (untargeted; float automatic) | none | -- |
| Wildfire | our four lands | A (`sacrifice` x4) | `ChooseEachPlayerSacLandVictims` |

Registered in `tools/play/DECISIONS.md`; `scripts/audit_viewer_decisions.py` manifest: `upkeep_curse_tutor` -> `tutor`,
`enchanted_player_damage_multiplier` -> no choice beyond the cast.

## Approved deferrals

(none)
