# Curses -- per-deck analysis ledger

Deck: `decks/Curses/Curses.cod` -- the USER's PHYSICAL list of 2026-12-26 (it replaced the 2026-12-24 list, which the
USER found out of date; that one is `decks/Curses/Curses-old.cod` in the primary checkout and was never a shipped
version). 60 cards, Jund (B/R/G). Branch `wip/curses-20261224-claude` (worktree `.claude/worktrees/curses-20261224-claude`,
based on `6e02b7a85`). This is the deck's FIRST version; any later list change (e.g. a screen) is a new version (USER).

List (main, 60): Cruel Reality 1, Curse of Bloodletting 2, Curse of Fool's Wisdom 1, Curse of Misfortunes 4, Curse of
Thirst 4, Brainspoil 3, Kodama's Reach 4, Jokulhaups 4, Savage Lands 4, Wildfire 1, Lightning Bolt 3, Birds of Paradise
4, Utopia Sprawl 4, Toxic Deluge 1, Overgrown Tomb 3, Blood Crypt 1, Stomping Ground 2, Bloodstained Mire 2, Wooded
Foothills 4, Mountain 2, Swamp 2, Forest 4.

Change from the 2026-12-24 list (MAIN): Curse of Death's Hold 1 -> Curse of Fool's Wisdom 1 (NEW card); Curse of the
Pierced Heart 1 -> Cruel Reality 1 (NEW card); Brainspoil 2 -> 3; Diabolic Tutor 1 -> 0; Bloodstained Mire 3 -> 2;
Wooded Foothills 3 -> 4.

Sideboard: Diabolic Tutor 1 (`<zone name="side">`; the loader puts it in `deck.sideboard`, never the library; no wish
in the list, so it is unreachable) -- USER: it "will stay out for now". Oracle text: `logs/curses/scryfall_oracle.txt`
(Scryfall, 2026-12-24); Cruel Reality and Curse of Fool's Wisdom re-fetched from Scryfall 2026-12-26 (quoted in
test_curses.cpp's header).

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
| 4 baseline profile / 4a provider | 4a done (CursesProvider routed first; provider_audit --check fails only on pre-existing Landfall/Selesnya flags). Stage 4 RUNNING since 02:54 UTC 12-25: `analyze_deck.py --no-rebuild --no-cost-diagnostic` under box_lane on CPUs 30,31 (mtg-analyze PID 346171, binary = the 2c46341d9 build), card scores 800/1000 at 08:05; out `build/scratch/claude-curses/stage4.{json,err,done}`; writes `decks/Curses/Curses.profile.json` (commit it when done). Cost diagnostic (stage 7) skipped -- OWED |
| 4-bis / 5j suite | OWED: cost bar 0.65x Hinata excl. bottoming (USER 12-24). FIRST READ (5f, 2026-12-25, snapshot 2c46341d9, one pooled batch, d5 b20 = the no-profile play shape, seed 2002, **20 games per deck**, contended box): Curses excl. bottoming **4.48 s CPU/game vs Hinata 26.6 s (b20, same batch) = 0.17x** (wall 5.21 vs 31.5 s = 0.17x); bottoming = 86% of Curses' cost (4 mulligan games of 20). Small heavy-tailed sample: confirm on the suite's pooled cost run. Details `logs/curses/perf-5f.md` |
| 5 verify | 2d adversarial review done (`logs/curses/review-2d.md`): 2 bugs + the 4th-Misfortunes greedy, all fixed (27240ad0b, 9d443ea5e, 63a1fd86e; Emeria byte-identity shown on 1560 games, 7 digests). 5f first read done. 5a nonconv/fd-diverge, 5b multi-depth, 5c2 leaf tie-break, 5d claude-play sweep, 5e/5g, 5h sweep, 5i discard buckets: NOT RUN (box saturated) |
| NEW LIST (2026-12-26) | Cruel Reality + Curse of Fool's Wisdom implemented (cards.json, both worlds, tests -- per-card rows below); cast order re-ranked (below); audit_card_costs --deck rc 0 (14/14 match); audit_card_fields: the snapshot lacks the two new cards (UNFETCHED; fields checked against a direct Scryfall fetch instead of refreshing the whole snapshot). Stage 4 baseline profile for the new list: OWED (the coordinator schedules it). TESTS (2026-12-26, new list, Release build in the lane): mtg-curses-test 51/51 (2464 assertions; 7 new cases), mtg-curses-landwipe-test 53/53 (7447); all 10 `test/scenarios/curses_*.json` PASS unchanged; FULL mtg-test 5577/5577 (4,071,325 assertions, 0 failed). Both patches applied without modification. analyze_deck --coverage-only on the new list: missing = [], 22/22 main-zone cards `full`; sideboard (Diabolic Tutor) unreachable and not scanned (no mainboard card fetches from outside the game). |
| CI (Windows) | runs 51711906989 / 51722739956 FAILED: 4 new assertions in test_landfall / test_cyclone_sound_folds (unstamped `deck_has_land_wipe` default TRUE) -- fixed a1ef0c560 (local 39/39); test_cantrips + test_pirates_provider failures are PRE-EXISTING on the base branch (run 51598822414). Verdict on a1ef0c560: run 51752443940, pending |

## USER rulings (verbatim)

2026-12-25, on the land wipes (binding):
- "As a side note Jokulhaups has actual lock potential, though it doesn't lock an opponent with lands in hand."
- "It is the kind that is probably pure downside, except if you already have curses working on board, especially Curse of Misfortunes."
- "Yes, it isn't always worth it to do this in goldfishing, so it is fine to skip playing it. This will still underestimate the power of Jokulhaups which usually ends the game when Curse of Misfortunes is out, but will at least give it some upside."
- "And yes, Wildfire is a poor man's version of Jokulhaups. Worth considering in the same places if it would fully wipe the opponent's board."

2026-12-26, on Q10 (cast order) and Q11 (deferrals) -- status after each:
- Q10: "10. Please separate this into one item per line. I do think that Jokulhaups should be first, though, with lands second (if possible, otherwise before Jokulhaups) and Utopia Sprawl immediately following those two because it can me mana-neutral if used early." -- **IMPLEMENTED** (see "Cast order" below).
- Q10 follow-up: "Yes, that makes sense, though we should make the order full with one item per line. I don't like unlisted orders because they act different based on hand order. Can you make that a rule for any orders that are drafted?" -- **IMPLEMENTED for Curses** (every nonland card has its own rank; a unit test asserts it for the decklist; CastOrderTotalByName breaks any tie by name). The cross-deck rule ("any orders that are drafted") is for the orchestrator to record in the repo docs.
- Q11 float: "11. We should float mana for our line for sure." -- **IMPLEMENTED**: doomed untapped mana creatures (Birds) now float before Jokulhaups / Wildfire, like the lands already did (below).
- Q11 Misfortunes: "I don't think declining is worth it for Curse of Misfortunes as long as we have a curse to add. (you cannot add duplicates so it is possible to run out, though most of the time they die first)" -- **IMPLEMENTED** as a CursesProvider prune, default ON (below).
- Q11 Bloodletting: "I don't understand the Bloodletting comment" -- explained below; then: "I agree that we should make sure to count bolt as 6 if we can land a Bloodletting." -- **IMPLEMENTED** (below).
- Q11 other deferrals (Pierced Heart planeswalker clause inert; "can't be regenerated" inert; Kodama's Reach always takes two; 2HG teammate sacrifices not modelled) -- **SIGNED OFF (USER 2026-12-26, by not objecting when listed).**
- List: "Unfortunately I think I just realized that the deck is out of date. I'll update you." -- **DONE** (the new list, below).

2026-12-26, the new list (binding):
- "I put an updated Curses.cod in place of the original in the main worktree, with the other renamed. It is pretty similar except a couple of minor land differences and the biggest change is two of the curses being swapped." -- **DONE**: the list is copied in; Cruel Reality and Curse of Fool's Wisdom implemented; cast order re-ranked.
- "Right, the tutor change also seems like it was something I was considering for a modification. Since it isn't in the physical list it will stay out for now." -- **DONE**: Diabolic Tutor is sideboard-only (unreachable); the rank test asserts it is not in the main zone.
- "What I mean is that the physical list has 3 Brainspoil, so our first version of the list will have exactly that. In the future if we screen it this may change in a newer version." -- **DONE**: 3 Brainspoil; a future screen's list is a new version.
- "Realistically Grim Tutor would probably be better in that place anyway." -- **RECORDED** as a future screening candidate (below), NOT in the first version.

## Future screening candidates (not in the first version)

* **Grim Tutor in Diabolic Tutor's slot** (USER 2026-12-26: "Realistically Grim Tutor would probably be better in that
  place anyway."). Measuring a tutor fairly needs a better control model or the 1v1 duel mode: against the passive
  goldfish a tutor's value is mostly speed to the Curse lock, and the goldfish under-credits that lock (the Jokulhaups /
  Wildfire bracket notes below), so a goldfish screen would under-value it. Any list that comes out of a screen is a
  new version (`decks/Curses/v<N>-<slug>/` archiving, references moved with it).

## Cast order (USER 2026-12-26; one card per line, lowest rank first) -- re-ranked for the 2026-12-26 list

`CursesProvider::CastOrderRank` / `CursesListCastRank` (DecisionProviders.cpp). Every nonland card of the main zone (13
names) has its own rank, asserted by test_curses.cpp ("every nonland card of the decklist has a distinct explicit
cast-order rank", which loads the decklist, checks the 60-card main and that Diabolic Tutor is not in it). A card
outside the list (the old list's Pierced Heart / Death's Hold: rank 17; Diabolic Tutor: Generic) falls back, ties broken
by name.

1. Jokulhaups (1) -- USER: first; the Curses survive it and every later cast is paid from its float.
2. *[land drop]* -- USER: second if possible. Not a rank: the searched land-position axis (`Plan::land_slot`; Jokulhaups is a `PutsLandfallWatcher`, `deck_has_land_wipe` opens `LandOrderMatters`) offers both "land first" (before Jokulhaups) and "land right after Jokulhaups"; ordering only, both stay searchable.
3. Utopia Sprawl (2) -- USER: right after those two (mana-neutral early).
4. Curse of Bloodletting (10) -- before every damage spell, so it doubles this main's Bolt.
5. Curse of Thirst (11) -- the Curses enchant a player and have no enter trigger, so order among them is free; fixed in the Misfortunes front order.
6. Cruel Reality (12) -- NEW (Pierced Heart's old slot); same reason, Misfortunes front order.
7. Curse of Fool's Wisdom (13) -- NEW (Death's Hold's old slot); same reason, Misfortunes front order.
8. Curse of Misfortunes (14) -- last Curse (it adds nothing this turn).
9. Lightning Bolt (20) -- after Bloodletting (doubled); first targeted spell (cheapest).
10. Brainspoil (21) -- targeted removal before mass removal, so its target is still there.
11. Toxic Deluge (22) -- mass removal after the targeted spells.
12. Kodama's Reach (45) -- after Jokulhaups (its land survives), before Wildfire (one more land to choose the victims from).
13. Wildfire (50) -- AGENT CHOICE, surfaced: unlike Jokulhaups it sacrifices four CHOSEN lands, so a land / Sprawl host / Reach land put before it is kept by the pick (same board) and its mana can help pay -- weak dominance, so it stays after them rather than first.
14. Birds of Paradise (55) -- after both wipes: cast this turn it is summoning-sick and would die.

Curse of Misfortunes' tutor ORDER (the beyond-horizon pick and the fan's first branch; the search decides in the window),
also full: Bloodletting > Thirst > Cruel Reality > Curse of Fool's Wisdom > Misfortunes (never legal while its own name
is attached). AGENT ORDER: Bloodletting doubles every later hit; beside it Thirst already deals 6+ a turn; Cruel Reality
is 5 life (or a spawn) a turn; Fool's Wisdom 2 a turn.


## The Curses-working gate on the land wipes (W5; int-a4, 2026-12-25)

A LOSSY narrowing, USER-ruled DEFAULT ON (rulings above). CursesProvider::OffersCastNow -> `CursesWipeGateRefuses`
(DecisionProviders.cpp, beside OffersCastNow), after the sound W1 fold:
* **Jokulhaups** (`MTG_CURSES_JOKULHAUPS_GATE`, default on; heurarm slot): offered only while a Curse of Thirst, a Curse
  of the Pierced Heart (the damage Curses), a Cruel Reality or a Curse of Fool's Wisdom (2026-12-26 list: they take the
  opponent's life every turn -- AGENT DEFAULT, surfaced as a USER question) or a Curse of Misfortunes that we control
  enchants an opposing player (any 2HG head). Curse of Bloodletting does NOT count alone (it deals no damage; beside a damage Curse that Curse already opens
  the gate, and alone it doubles only a later Bolt, which after the wipe has lost our mana too); Death's Hold does not
  count. "Already on board": the Curse must be on the battlefield in the state the cast is collected from, so casting a
  Curse and then Jokulhaups in the SAME main is not offered (nine-plus mana).
* **Wildfire** (`MTG_CURSES_WILDFIRE_GATE`, default on; heurarm slot; independent of the Jokulhaups switch): the same
  Curse condition AND a full wipe of the opponent: every opposing head on four lands or fewer (exactly the
  `OpponentHeadsLandSacrificeVictims` set) and every opposing nonland creature dies to the 4 damage by the engine's live
  values (marked damage + 4 >= `LethalToughness`, which includes Death's Hold's -1/-1; not indestructible; not protected).
* Off in human play, under `MTG_UNPRUNED`, and under `MTG_CURSES_PRUNE=0`. The search still branches over every admitted
  option; the idle pass is untouched.
* **Every world consults it consistently:** OffersCastNow is read at TurnSolver's single CollectActions choke point
  (TurnSolver.cpp ~50341; the DecisionProvider.h contract: "search, breakpoint continuations, rollouts and d0 re-solves
  inherit them"), so the in-window search, the beyond-horizon playout, the d0 runner and the bottoming trials all see the
  same gate. No other cast enumerator reads NeverCast / OffersCastNow (grep, 2026-12-25).
* Bracket notes added to both cards' `oracle_text` (the goldfish undervalues them; offered only under the gate).

**Lock tests (test_curses_landwipe.cpp, through BOTH worlds' real opponent turn: TurnSolver's
SimulateEndAndStartNextTurn and GameEngine via AdvanceToFirstMainForTest; free turns forced on, hurdles off).** Both
behave as the USER described; no gap found:
* (a) after a Jokulhaups, an opponent holding a land replays it (leftmost land) and, holding a nonland, is NOT locked:
  the round advances (turn 3 -> 4), no free turn.
* (b) no land in hand and no creature: a FREE turn (turn_number stays 3, `in_free_turn`); a land drawn on top breaks it.
* Nuance (the USER's 2026-11-21 free-turn rule, not a gap): a LANDS-ONLY hand replays a land but holds no nonland, so it
  IS locked (HeadLocked = no land OR no nonland card). The flood hurdle deals >= 2 nonlands and the passive opponent never
  casts them, so in a real game this needs the cleanup to have shed them.
* Wildfire: a full wipe (4 lands, a 2/2) locks a land-less hand; a fifth land keeps the round moving.

**Unit / fixture results.** At 63a1fd86e (the binaries built before, never run): mtg-curses-test 40/40 cases (1842
assertions), mtg-curses-landwipe-test 43/43 (6312). At int-a4 (be1a8dea3 source): mtg-curses-test 40/40 (1842),
mtg-curses-landwipe-test 50/50 (7303; +4 lock, +3 gate cases); all 10 `test/scenarios/curses_*.json` fixtures pass.

**Information batch (the USER asked for it as information; the default stays ON, the USER's call).** One pooled
`mtg --batch`, box lane 2 slots / `--threads 2`, contended box; Curses d5 b20 (no profile), held-out seeds
7810001..7810100 (`seed = 7810001+k`, `game_index = k`), 100 PAIRED games, arms adjacent per game via per-job heurarm
`flags` (ON = both gates true, OFF = both `false`). Binary = be1a8dea3 source. Scratch:
`build/scratch/claude-curses/int-a4/ab/` (manifest.json, ab.out, ab.err, analyze.py).

| arm | wins | avg win turn | units | CPU s | CPU s excl. bottoming |
|---|---|---|---|---|---|
| gates ON (default) | 96 | 6.0600 | 32.6M | 2,641 | 474 |
| both gates =0 | 96 | 6.0900 | 70.9M | 4,611 | 674 |

* Net **-3 game-turns with the gate ON** (5 games faster: gi9 4 vs 5, gi27 6/7, gi35 7/8, gi49 6/7, gi56 6/7; 2 slower:
  gi6 6 vs 5, gi24 6 vs 5); win count equal. Units **0.46x**, CPU excluding bottoming **0.70x**; the biggest single saving
  is a mulligan game (gi29: 3.0M vs 31.8M units, 372 s vs 2,077 s wall) -- the no-Curse Jokulhaups lines the 5f perf
  read found at the overrun ceiling in bottoming trials.
* Slower games, read from replays (`spot/`): in BOTH, the OFF arm won by a Jokulhaups cast with Curse of Misfortunes
  already attached (gi6 T5: Misfortunes since T4; gi24 T5: Misfortunes + Thirst) -- a line the gate ADMITS. The arms
  diverge at TURN 1 (gi6: Foothills + Bolt vs Swamp; gi24: Mire + Sprawl vs Tomb + Sprawl), so a different fetch crack
  shuffles different draws. The only difference between the arms is the gate, so the T1 choice moved because the
  beyond-horizon playouts no longer score no-Curse Jokulhaups lines; neither slower game lost a line at the point of
  play. Not a loss of a real line in either game as far as these two replays show.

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
| Curse of the Pierced Heart | 3 | done f3f5c0f6e; LEFT THE LIST 2026-12-26 (card model and tests kept) | "or a planeswalker" inert |
| Curse of Death's Hold | 3 | done f3f5c0f6e; LEFT THE LIST 2026-12-26 (card model and tests kept; `deck_has_curse_pt` now false for Curses) | static -1/-1 in lord bonus + the two SBA fast paths (gated `deck_has_curse_pt`) |
| Cruel Reality | 3 | done (new list, 2026-12-26) | `enchanted_upkeep_sac_creature_or_lose_life` 5: `CurseUpkeepSacOrLoseLife` from PerformCurseUpkeepTriggers (both worlds); the passive opponent sacrifices its OLDEST creature (Mogis / annihilator precedent, no decision of ours), per 2HG head (HeadControls; head 2 has none -> always 5); none -> LOSES 5 (life loss: Bloodletting does not double it; opponent_lost_life_this_turn). On us (human / unpruned): first creature = an identical Birds (identity fold, no prompt), else 5. Kill at the opponent's upkeep credited to turn N (rollout already does it for Curse decks). W5 gate, greedy value (5 units or half a unit per creature), Misfortunes order + fold proof |
| Curse of Fool's Wisdom | 3 | done (new list, 2026-12-26) | `enchanted_draw_life_drain` 2: `PerformCurseOpponentDrawTriggers` right after the opponent's draw step in both opponent_turn lambdas (library-size difference per head across EndOfTurnDraw + Howling Mine); opponent loses 2 (life loss), we GainLife 2; per 2HG head; a kill returns from opponent_turn (turn N credit). MADNESS {3}{B} (`madness_cost`): the existing madness model; the only discard in the list is the CLEANUP (cast = the stated dominance fold); `CastFromMadness` now attaches a player Curse via AttachCurseOnEnter (planned head 1: self weakly dominated, head 1 vs 2 an identity for this card; human play asked). W5 gate, greedy value (2 units), Misfortunes order + fold proof |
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

* Curse of the Pierced Heart: "or a planeswalker that player controls" -- inert. SIGNED OFF (USER 2026-12-26); MOOT since the
  card left the list (2026-12-26).
* Curse of Fool's Wisdom (NEW, PROVISIONAL, USER sign-off owed): (1) on US it is not modelled -- our draws do not trigger
  it. Inert in effect: we would lose 2 and gain 2 in one resolution (net 0) and the list has no life-gain / life-loss
  watcher; CursesProvider prunes the self cast anyway. (2) Only the opponent's draw step (and Howling Mine) is hooked;
  forced draws aimed at the opponent are not (no deck pairs one with this card). (3) The cleanup shed ORDER does not
  prefer discarding it to cast it for madness (the shed is the provider's; madness only fires if the shed picks it).
* Cruel Reality (NEW, PROVISIONAL): the passive opponent's sacrifice is its OLDEST creature (a fixed rule, the Mogis /
  annihilator precedent); a real opponent would give up its worst one. On a self-curse our pick is an identity fold
  (every creature we can control is an identical Birds at our upkeep). "Or planeswalker": the opponent never has one.
* Brainspoil / Jokulhaups "can't be regenerated" -- inert (the engine has no regeneration). SIGNED OFF (USER 2026-12-26).
* Kodama's Reach "up to two" -- the search always takes the maximum, as Cultivate (human may stop early). SIGNED OFF
  (USER 2026-12-26).
* Jokulhaups/Wildfire: 2HG teammate's own sacrifices not modelled (SIGNED OFF 2026-12-26); sequential per-land
  sacrifice triggers inert. FLOAT (USER 2026-12-26, "We should float mana for our line for sure"): DONE -- every doomed
  untapped land floated already; now every doomed untapped, non-sick plain mana creature (Birds) floats too
  (`FloatManaCreatureBeforeDeath`, SpellEffects.h; Jokulhaups: all of them, Wildfire: those its 4 damage kills by
  PerformDamageAllCreatures' own lethality test). Colour = the mana solver's rule (the line's owed colour, else the
  payer's commit; a five-colour Birds floats one WILD unit) -- no search branch. Multi-mana or side-effect dorks keep
  the old behaviour (none in the list).
* CAST ORDER: RULED by the USER 2026-12-26 -- see "Cast order" above (full, one card per line).
* Curse of Misfortunes: DECLINE PRUNED while a Curse is addable (USER 2026-12-26). `CursesProvider::CurseTutorPrunesDecline`
  (MTG_CURSES_PRUNE, default on; off in human play / MTG_UNPRUNED; onto the opponent's heads only): the resolver asks it
  when the trigger's menu is non-empty, and the boundary fan then gets no decline digit. Under the same-upkeep order
  fold a trigger's menu also drops the names that would leave a later trigger on that player nothing (the fold offers
  only names after the pick, so "fetch the last name, then nothing" was a decline in disguise): two triggers and four
  names now give exactly the C(4,2) = 6 two-Curse outcomes. With nothing addable the trigger does nothing (no decline
  to keep). "Search, find nothing, shuffle" (CR 701.19b) is still not offered (equivalent to decline here except for the
  shuffle). (The 4th-simultaneous-trigger item is FIXED, int-a3.)
* Curse of Bloodletting -- the explanation the USER asked for: When one plan casts Curse of Bloodletting and then
  Lightning Bolt in the same turn, the real game deals 6 (doubled). The quick lethal check used to rank plans before
  searching them read the doubling from the board as it was at the start of the plan, so it counted that Bolt as 3; the
  searched playout gets 6, so the line was still found, just ranked lower. FIXED (USER 2026-12-26: "count bolt as 6 if
  we can land a Bloodletting"): `SelectionLethalThreshold` (TurnSolver.cpp) multiplies in every Bloodletting the plan
  casts at an opposing head, at both twin projection sites (Solve and EnumeratePlans); sound because the cast order puts
  Bloodletting before every damage spell (asserted in test_curses.cpp), so it only corrects an under-estimate. The
  x-waste no-win certificate now refuses to certify when a Bloodletting is castable at an opposing head (it compared
  against the board threshold; conservative). Damage sites this pool never reaches (other decks' burn) do not scale.
  2HG combat damage takes the attacker's best head (the engine does not model which head is attacked; Birds has 0
  power).
* 2HG Bolt head fold in CursesProvider (FoldsBurnHeadsByDamageMultiplier, under MTG_CURSES_PRUNE): only the head with
  more Bloodlettings (head 1 on a tie) -- an identity on a tie, a dominance otherwise (proof at the definition).
  Since int-a3 (2d review finding 1) it folds the ENUMERATION list only (the cast-time legality list keeps both
  heads) and is off while a Bloodletting in hand, or a tutor / transmute with one in the library, could change a
  head's multiplier within the turn.
* Toxic Deluge: CursesProvider opts in only while an opponent creature is on the battlefield.
* Self-curse prune and Brainspoil own-creature prune: ON in CursesProvider (MTG_CURSES_PRUNE, default on), off in
  human / unpruned play.
* Free-turn rule: NO new wipe fairness veto added (USER's design).
* DISCLOSURE (bracket notes, 2026-12-25): the goldfish UNDERVALUES Jokulhaups and Wildfire. With Curse of Misfortunes out
  Jokulhaups usually ends a real game (USER), and Wildfire is a weaker version of it; the goldfish credits them only via
  the free-turn lock and the spawns they kill. CursesProvider offers them only under the USER-ruled gate (W5 above), so
  every Curses number understates both cards.

## Viewer decisions (2c-ter)

| card | choice | bucket | wiring |
|---|---|---|---|
| Curse of Thirst / Pierced Heart / Death's Hold / Misfortunes / Bloodletting / Cruel Reality / Fool's Wisdom | which player it enchants | A (`target`, players only) | `ResolveCurseEnchantedPlayer` at both cast resolutions and at a madness cast (`CastFromMadness`); legal = opponent, 2HG head 2, you |
| Cruel Reality | the upkeep sacrifice | none | the enchanted player's choice: the passive opponent's oldest creature (fixed rule); on us identical Birds (identity fold) |
| Curse of Fool's Wisdom | madness at the cleanup discard | A (`madness`, existing) | `ResolvePendingMadness` -> `g_play_madness_chooser`; then the enchant-player click |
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
`enchanted_player_damage_multiplier` -> no choice beyond the cast; INERT_PARAMS `enchanted_upkeep_sac_creature_or_lose_life`
and `enchanted_draw_life_drain` (2026-12-26); `madness_cost` already maps to `madness`.

## Approved deferrals

USER 2026-12-26 (by not objecting when listed): Pierced Heart planeswalker clause inert; "can't be regenerated" inert;
Kodama's Reach always takes two; 2HG teammate's own sacrifices not modelled.

## Open questions for the USER (2026-12-26)

* Wildfire's place in the order: the agent kept it AFTER the land drop / Sprawl / Reach (weak dominance, above) instead
  of first like Jokulhaups. Say if you want it first.
* The fixed order inside the Curse block (Bloodletting, Thirst, Cruel Reality, Fool's Wisdom, Misfortunes) and Bolt <
  Brainspoil < Deluge are the agent's picks for previously tied cards; say if you want them elsewhere.
* Do Cruel Reality and Curse of Fool's Wisdom count as "Curses working" for the Jokulhaups / Wildfire gate? Agent default:
  YES (both take the opponent's life every turn, like the damage Curses).
