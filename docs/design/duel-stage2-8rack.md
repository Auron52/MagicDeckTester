# Duel Stage 2: 8 Rack against the combined 10

Branch `wip/idea-s2-8rack`, cut from `wip/ctl-int13ke` 9e201dfc89. Written 2027-01-02 under
`logs/duel/ideas/STAGE2-BRIEF.md` and `IDEAS-BRIEF.md`. That means inference only: no build, no game, no batch. The
code below has been through `g++ -fsyntax-only` and nothing else.

Read with: `docs/design/analysis-8 Rack.md` (the deck plan, 8R-0..8R-6, gaps G1-G9, the current-5 matchups),
`logs/duel/duel-hiddenhand.md` (H1-H6), `docs/design/duel-next-set-proposal.md` 8 Rack section (R1-R5),
`logs/control-decks/8rack-handoff.md` (the S1 packages, all integrated by int13ke).

The combined 10: EE, Stompy Surprise, Merfolk, Unpredictable Cyclone, Midrange Burn, Delver Counterspell, **8 Rack**,
Dragonstorm, Mill, White Knights.

**Status words:** *modelled* = the 1v1 behaviour is right as far as reading shows; *partial* = it works, with a named
hole; *missing* = not there; *wrong* = it does the wrong thing today.

## 1. Summary

- **Code on this branch (all new behaviour default OFF, per IDEAS-BRIEF):** B1 Ensnaring Bridge's cap in the
  opponent's process, B2 hand-zone classification for The Rack / Affliction, B3 Wrench Mind's artifact alternative for
  the real owner, B4 the opponent's owner-choice model uses a generic provider, P1 the 8 Rack duel provider's pick
  tables (all nine opponents), lock pieces and early-land thresholds. One unit file:
  `test/unit/test_8rack_stage2.cpp`.
- **The biggest defect found (fixed behind B1):** in a duel, the opponent's real process read 8 Rack's hand as EMPTY
  for Ensnaring Bridge, so every creature with power 1 or more was refused as an attacker in the real game, the
  opponent's forecast, and the human's attack ask, whatever 8 Rack actually held. It favours 8 Rack, so it flatters
  every 8 Rack result measured so far.
- **The hidden-hand audit (section 5):** non-clairvoyance holds with NC on (the default). Three real defects, none
  clairvoyant: the real Thoughtseize pick is valued on K=1 (USER floor is K>=8); the real hand used for the pick is the
  turn-start copy, never refreshed after an in-turn response; after an owner-choice discard our state keeps the model's
  card, not the one the owner shed. All three are cross-deck. **Round 2 (section 6b) codes all three, default ON**
  (A1 `MTG_DUEL_PICK_K`, A2 `MTG_DUEL_REAL_HAND_REFRESH`, A3-sync `MTG_DUEL_OWNER_SYNC`).
- **Integration defaults (set by the coordinator, 2027-01-02):** B1, B3, B4 and the lock pieces go ON; the pick-order
  tables stay OFF (discard orders are USER-owned).

## 2. Card table (main deck; the sideboard is game 1 only, see Q8)

| Card | 1v1 status | What is there / what is not | Code |
|---|---|---|---|
| Swamp | modelled | | |
| Urborg, Tomb of Yawgmoth | modelled | Lands-are-Swamps static in each process. Its effect on the opponent's lands matters to none of the 9 (no swampwalk). | land-type static, `CardDatabase.cpp` |
| Mutavault | partial | Animate + attack on our turn: yes. Animate to BLOCK in the opponent's turn: not offered (G5). Price of Progress counts it (E3). | `LandAbilityClasses.h` `land_animate`; duel off-turn windows `OffTurnResponses.inc` (no Mutavault row) |
| Dakmor Salvage | modelled | Dredge back (the 8R-2 bucket 0 discard); enters tapped. Against Mill it is a dredge-back target after a mill, which the engine handles as any dredge. | `ContPinScope.h` dredge pins; `TurnSolver.cpp:54219` |
| Thoughtseize | partial | H4 root key `>@hand` with no pick; H5 real pick over the real hand (RealHandScope). Holes: the real pick is valued on K=1 (A1); the real hand is stale after an in-turn response (A2). | `TurnSolver.cpp` nck::RootKey, `AIEngine.cpp` BlindChooseOutcome, `DuelHooks.h:164` CoreRealHandScope |
| Inquisition of Kozilek | partial | As Thoughtseize (MV <= 3 filter). | same |
| Raven's Crime | partial | Owner-choice discard, retrace (discard a land as cost) modelled. The owner's real choice is not mirrored back into our state (A3). B4 fixes which provider models the owner. | `OpponentDiscard.h` OwnerChoiceDiscard, `DuelZoneWire.cpp` DiffZones kind 2 / ApplyZoneMsg DiscardOwner |
| Wrench Mind | **wrong -> fixed behind B3** | Owner discards two unless it discards an artifact. The real owner always discarded two (GAP `wrench_mind_owner_alt`: no wire field). B3 carries the choice. | `OpponentDiscard.h` kOwnerDiscardArtAlt; `DuelZoneWire.cpp` |
| Liliana of the Veil | partial | +1 each player discards (ours searched, theirs owner choice, same holes as Raven's Crime). -2 edict: they choose; our own side pruned (USER 12-28 self-target prune ON). Loyalty is not priced by the leaf (`MTG_DUEL_PW_LEAF` OFF, USER-owned); the projected opponent attack never attacks a walker (G4a), so our lookahead thinks she is safe. Sublime Epiphany countering her activation: missing. | `OpponentDiscard.h` each-player discard; `DuelChannel.cpp` LookaheadOpponentCombat |
| Pack Rat | partial | Token copy by discarding a card. One activation per end-step window; no "after attackers" activation row; Toxic Deluge / Fatal Push / Swords answer it as any creature. | `OffTurnResponses.inc`, `TurnSolver.cpp` copy-self token |
| The Rack | partial | Fires at the victim's upkeep in the victim's process (EpuResolvesHere); in search copies in-state. In OUR lookahead the opponent's hand count is frozen at today's count (no draws, no casts): FC-HAND, section 6 item 3. | `SpellEffects.h:44089` PkuHandCount, `TurnSolver.cpp:96613` |
| Shrieking Affliction | partial | As The Rack (3 life if the hand is 1 or fewer). | same |
| Ensnaring Bridge | **wrong -> fixed behind B1** | Cap = cards in its controller's hand, read from `players[controller].hand`. In the OPPONENT's process that is the projection of 8 Rack, whose hand was never sent: cap 0, everything with power >= 1 refused. Missing from the damage estimates `OpponentVisibleDamageThisTurn` / `BeginCombatProjectedDamage` (R1/S3, not coded). Tokens created attacking bypass it (CR 508.4): correct by construction, to check in review. | `SpellEffects.h` BridgeForbidsAttack (~44611); callers `Combat.cpp` DeclareAttackerIndices, `AIEngine.cpp` DeclareAttackers, `TurnSolver.cpp:16945`, `DuelRunner.cpp:5084`, `DuelChannel.cpp:2627` |
| Dismember | modelled | Phyrexian payment variants fanned; offered in response windows. | `PushSpell` Phyrexian fan |

## 3. Pairing table (what matters, and whether the engine handles it)

Legend: OK = handled; B1..B4/P1 = fixed on this branch behind a flag; A1..A8 = section 6 remaining item.

| Opponent | Interactions that matter | Handled? |
|---|---|---|
| **EE** | Force of Vigor (free) kills two of Rack / Bridge / Affliction; Calming Verse wipes our enchantments; Opalescence turns their enchantments into attackers Bridge must stop; Parallax Wave exiles Rats; enchantress draws keep its hand full, so The Rack is weak. | FoV targeting our lock pieces needs `IsLockOrComboPiece` (P1, flag OFF: until on, EE's FoV density counts none of ours). Bridge vs animated enchantments: wrong in EE's process until B1. Rack vs a growing hand: A3 FC-HAND. |
| **Stompy Surprise** | Elves empty its hand fast (Rack strong late); Terastodon destroys Bridge; Hornet Queen 1/1 flyers get past Bridge when our hand is 1+; Natural Order off one discard; Sol Ring for Wrench Mind. | Bridge: B1. Sol Ring alternative: B3. Pick order (Natural Order, Hoof, Terastodon first): P1. |
| **Merfolk** | Aether Vial (E2: first pick while it has <=1 land); a Vial put in response to Thoughtseize changes the real hand; islandwalk is not stopped by Bridge (Bridge caps power, walk is evasion; both apply); Sink into Stupor bounces Bridge; Spreading Seas on Urborg / Mutavault. | E2: P1. Vial-in-response: **A2 (stale real hand)**. Vial for Wrench Mind: B3. Bridge: B1. |
| **Unpredictable Cyclone** | Eldrazi are blanks in hand but each blocks 1 Rack damage; Ulamog's cast trigger exiles Bridge; Remand our lock pieces; Toxic Deluge kills Rats; Brainstorm / Ponder resize the hand mid-turn. | Pick order: P1 (the pick stays searched). Brainstorm in response: A2. Rack clock: A3. |
| **Midrange Burn** | Burn goes face, Bridge irrelevant; Price of Progress punishes Mutavault + Urborg (E3: third pick once we hold 2 nonbasics); Chandra attacks us while G4a means Burn's projected attack never hits Liliana; discards feed Grim Lavamancer. Burn dumps its hand, so Rack is strong. | E3: P1. Walker attacks: **A5 (G4a, cross-deck)**. Lavamancer fuel: OK (discards go to their graveyard). |
| **Delver Counterspell** | Counters (Counterspell, Memory Lapse, Dismiss, Spell Pierce, Cryptic) stop lock pieces; Sublime Epiphany counters a Rack trigger or a Liliana activation and bounces; Gearhulk flash; Delver flips into a 3/2 flyer (E4: first pick while it has <=1 land); Sapphire Medallion for Wrench Mind; a counter cast from hand in our turn stales the real hand. | Pick order + E4: P1. Medallion: B3. Ability counter: **A8 (cross-deck)**. Stale hand: A2. Bridge vs Delver: B1. |
| **Dragonstorm** | Storm copies of Dragonstorm fetch Scourge of Valkas, whose ETB damage ignores Bridge; Lotus Bloom suspended in exile is out of reach of discard; Ruby Medallion for Wrench Mind; it holds its hand until the combo (Rack weak early, strong after). Hard-cast dragons (4+ power flyers) are held by Bridge. | Pick order (Dragonstorm, Apex, Bloom, Song...): P1. Medallion: B3. Bridge vs hasty Kolaghan: B1. Rack vs combo-turn hand dump: A3. |
| **Mill** | Crabs mill off landfall (0-power, Bridge irrelevant); Drown in the Loch counts our graveyard (which discard and Dakmor both grow); Surgical Extraction on Dakmor; Fatal Push on Rats; Tasha's. Mill keeps counters in hand. | Pick order: P1. Dakmor vs Surgical: OK as any graveyard target. Counter from hand: A2. Decking as a loss: OK (core). |
| **White Knights** | Adeline and Hero make tokens ATTACKING, which Bridge cannot stop (CR 508.4); Unexpectedly Absent answers Bridge / Rack / Liliana; Swords on Rats; Vial (E2) and Sol Ring for Wrench Mind; Knight Exemplar makes others indestructible (Liliana's edict still works: sacrifice). | Pick order (Adeline, Hero, Absent first): P1. Vial / Sol Ring: B3. Bridge: B1; the token bypass needs a review check (R-WK-1). |

## 4. The 8 Rack duel provider (restrict / order only)

`src/ai/duel/EightRackDuel.{h,cpp}`. Nothing here removes an option or picks one: the search still branches over every
distinct card in the target's hand, and "do nothing more" is untouched.

- **OrderHandDiscardPicks (8R-1, USER-owned ORDER; `MTG_8RACK_PICK_ORDER`, DEFAULT OFF).** The base order (highest
  MV, then name) runs first so unknown names keep a deterministic place. With the flag on and the target not
  ourselves, `eightrack::OrderPicksByTable` reorders by the opponent's table. The table is chosen by the largest
  overlap with the opponent's public decklist (`Opp().decklist`), else with the candidate names. Each table is a FULL
  list, one card per position (USER 12-20). Exceptions:
  - E2: the target controls <=1 land -> Aether Vial first.
  - E4: the target controls <=1 land -> Delver of Secrets first.
  - E3: we control >=2 nonbasic lands -> Price of Progress third.
  - Names not in the table go last, in incoming order.
  The five current tables are 8R-1 from the analysis doc. The four new ones (USER question Q2):
  - **Delver:** Cryptic Command, Counterspell, Sublime Epiphany, Delver of Secrets, Torrential Gearhulk, Memory
    Lapse, Dismiss, Fact or Fiction, Baral, Spell Pierce, Sapphire Medallion.
  - **Dragonstorm:** Dragonstorm, Apex of Power, Lotus Bloom, Seething Song, Ruby Medallion, Irencrag Feat, Desperate
    Ritual, Pyretic Ritual, Rite of Flame, Scourge of Valkas, Utvara Hellkite, Dragonlord Kolaghan, Lathliss,
    Karrthus.
  - **Mill:** Ruin Crab, Hedron Crab, Tasha's Hideous Laughter, Fractured Sanity, Drown in the Loch, Counterspell,
    Archive Trap, Glimpse the Unthinkable, Visions of Beyond, Fatal Push, Surgical Extraction.
  - **White Knights:** Adeline, Hero of Bladehold, Unexpectedly Absent, Silverblade Paladin, Knight Exemplar,
    Benalish Marshal, Aether Vial, Basri, Swords to Plowshares, Accorder Paladin, Worthy Knight, Kinsbaile Cavalier,
    Dauntless Bodyguard, Venerable Knight, Sol Ring.
- **IsLockOrComboPiece (`MTG_8RACK_LOCK_PIECES`, DEFAULT OFF, recommended ON).** Ensnaring Bridge, The Rack,
  Shrieking Affliction. This is a classification, read by the OPPONENT's engine through `OpponentProfile::
  lock_piece_names`: EE's Force of Vigor density (weight 4), Stompy's `TeraLockPiece`, `key_noncreature`. It changes
  the opponent's play, which is why it is a flag and not silent.
- **EarlyLandThresholds {3, 4}** (MANA, per USER; inert while the shared early-land prune is off; USER Q3). 8 Rack's
  curve tops at 3 (Liliana, Bridge is 3) and it wants a 4th for Rack + discard in one turn.
- **Cast order, own-discard buckets, mulligan:** unchanged from the analysis doc's 8R-0, 8R-2, 8R-3 drafts, still
  USER-owned and unadopted. The provider does not add a cast order.

## 5. Hidden-hand discard audit (read, not run)

Path read: `ArmCrossSide` -> `FillZoneView` / `Project` -> `nck::RootKey` -> `RealHandScope` ->
`BlindChooseOutcome` -> `OwnerChoiceDiscard` -> `DiffZones` / `ApplyZoneMsg`.

1. **Chance node over samples.** Each K world gets its own hand from `ResampleOpponentHidden` / `DeterminiseSample`.
   The root key for Thoughtseize / Inquisition is `>@hand` with no pick (H4), plus a whiff cast, so the pick is made
   inside each world over that world's hand. Correct shape (a max inside the chance node).
2. **Opponent hand count.** `hand_n` is exact (public), sent every view, and `Project` fills `players[1].hand` to it.
   Correct.
3. **Random discard over the real hand.** Canonical order, seeded from `shuffle_salt`; with no reveal the hand is
   resampled afterwards. Correct. Caveat: a search path that runs without `g_shuffle_eval` on a revealed hand could
   predict the random outcome. No current 8 Rack card does random discard; note it for a future Hymn / DLD deck.
4. **Non-clairvoyance.** With NC on (default) the sample keeps known cards, conditions on the keep
   (`MTG_DUEL_NC_KEEPCOND`, ON since int11) and samples the rest from the unseen pool. The real hand is installed only
   under `g_duel_life_real` at an executor resolution; a reveal keeps it, otherwise it is resampled. I found no read of
   the real hand outside that scope. With NC OFF the forecast's `det_hand` is a shuffle that ignores reveals, so H2's
   alignment falls back: not clairvoyant, just weaker.
5. **Defects (not clairvoyance; A1, A2, A3-sync coded in round 2, section 6b):**
   - **A1, K=1 real pick.** `BlindChooseOutcome` forces K=1 when `t_nowin_tiebreak` is set, and the duel pick sets
     it. The real Thoughtseize pick is therefore valued on ONE world, against the USER's K>=8 floor. Fix: K worlds,
     graded no-win aggregation. Cost: n distinct picks x K searches (+ H3 replays); needs a measurement against the
     60 s cap before it is turned on.
   - **A2, stale real hand.** `t_opp_real_hand` is the turn-start copy (`DuelRunner.cpp` 8275-8286; DuelSplit YBrief)
     and is never refreshed after the opponent responds in our turn (a Vial put, Brainstorm, a counter cast from hand,
     a Force of Vigor pitch). Result: `LDF-DISCARD-MISSING` or a phantom pick. Hits Merfolk, Cyclone, Delver, EE, Mill.
   - **A3-sync, owner-choice mirror.** After Raven's Crime / Wrench Mind / Liliana +1, our state sheds the MODEL's
     card while the owner sheds its own choice, so our belief and H3's counterfactual stay wrong for the rest of the
     turn. Fix: a synchronous owner query like `t_defender_pick`.
   - **B4 (fixed, flag OFF): wrong provider for the owner model.** `ChooseNonCleanupDiscardIndex` modelled the
     opponent's owner choice with OUR provider (8 Rack's buckets, required pieces, card scores).
   - **B3 (fixed, flag OFF): Wrench Mind's alternative never reached the owner.**

## 6. What is coded (this branch)

All default OFF (IDEAS-BRIEF). Recommendation at integration in brackets.

| Item | Flag | What | Recommend |
|---|---|---|---|
| B1 | `MTG_DUEL_BRIDGE_HAND_COUNT` | `ZoneSendsOwnOf` (DuelZoneWire.cpp): Bridge makes its owner SEND its hand zone. `ArmCrossSide` ORs that into `duel_send_zones` from our own deck. The opponent's process then has 8 Rack's true hand count (and a sample of the cards), so `BridgeForbidsAttack` reads the real cap in the real game, the forecast and the human ask. Side effects: H2/H3 alignment now runs in the opponent's process; its leaf-burn term sees the real count. | ON (a correctness fix; it will move 8 Rack results DOWN) |
| B2 | none (under `MTG_DUEL_HIDDEN_HAND`, ON) | `ZoneReadsOf` adds the hand bit for The Rack / Affliction. Identity for every current deck (8 Rack's discard spells already set it); the unit test proves the bits. | as is |
| B3 | `MTG_DUEL_OWNER_ART_ALT` | `OwnerChoiceDiscard` records `n | kOwnerDiscardArtAlt` when the owner takes the artifact; `DiffZones` sends `DiscardOwner{number 1}`; `ApplyZoneMsg` discards one artifact (the provider's top pick if it is an artifact, else the first), falling back to N cards if none. | ON |
| B4 | `MTG_DUEL_OWNER_MODEL_GENERIC` | For the projected opponent (controller 1, hand zone received) the discard model uses the generic provider with no required pieces / card scores and full protection scope. | ON |
| P1 | `MTG_8RACK_PICK_ORDER`, `MTG_8RACK_LOCK_PIECES` | Section 4. | order: USER (Q2); lock pieces: ON |

Commits: 4975718868 (code + tests + this doc), then the test fix and this line. All changed TUs (DuelZoneWire.cpp, DuelChannel.cpp, EightRackDuel.cpp -- which includes SpellEffects.h / OpponentDiscard.h -- and test_8rack_stage2.cpp) are `-fsyntax-only` clean through the lane.

Unit tests (`test/unit/test_8rack_stage2.cpp`, registered in `CMakeLists.txt`): B2 bits; B1 lever off = no stamp,
`BridgeForbidsAttack` with a 0-card vs 2-card projected hand, `FillZoneView` hand_n; B3 DiffZones carries the alt bit,
ApplyZoneMsg with and without Sol Ring; P1 tables are real cards with no duplicates, Cyclone order, E2 / E3 / E4, lock
pieces. Not compiled past `-fsyntax-only`, not run.

## 6b. Round 2: A2, A3-sync, A1 (coded, default ON: correctness / the USER's K floor)

| Item | Flag (default) | What | Code | Test |
|---|---|---|---|---|
| A2 | `MTG_DUEL_REAL_HAND_REFRESH` (ON) | Before `RealHandScope` installs the real hand, `PruneDepartedRealHand` drops every card of the turn-start copy whose number is now on the battlefield, on the stack as a non-copy spell, in exile or in a graveyard of the real state (the owner responded from hand: a Vial put, a counter, Brainstorm, a Force pitch). A card cannot be in two zones, so the test is exact, and it reads public zones only. | `DuelZoneWire.cpp` PruneDepartedRealHand / RealHandScope ctor | 2 cases: the four departure zones + a copy that must not count; the scope installs `{Silvergill}`, not `{Lord, Silvergill}`, and the hidden multiset stays intact |
| A3-sync | `MTG_DUEL_OWNER_SYNC` (ON) | At the real resolution of an owner-choice discard (Raven's Crime, Wrench Mind, Liliana +1, Syphon Mind), when the driver installed the OWNER's discard policy (`oppdiscard::t_owner_policy`: its provider, required pieces, card scores, protection scope, copied from its state on the driver thread), the resolution opens the real-hand scope, discards the owner's own pick from its real hand (the unless-artifact branch with `MTG_DUEL_OWNER_ART_ALT`), and closes it: exact Discard ops (kind 1) instead of DiscardOwner, the rest re-sampled. Both states agree for the rest of the turn. Installed in-process for an engine owner only; a human owner and the process split keep the DiscardOwner route (residual, below). | `OpponentDiscard.h` OwnerPolicy / OwnerSyncedDiscard; `DuelRunner.cpp` install beside `t_opp_real_hand` + the thread-context copy | Raven's Crime discards a REAL card with an exact op and sheds it from the copy; Wrench Mind with Sol Ring (1 card when B3 is on, 2 real cards otherwise); no policy = the old model route on the sample |
| A1 | `MTG_DUEL_PICK_K` (ON) | `BlindChooseOutcome` no longer forces K=1 for the duel hidden-hand pick: it takes the side's K (`nck::t_k`, default 8, cap 16). The revealed hand is known, so every sample view keeps it; worlds differ only in what is hidden (libraries, forecast k). The no-win tie-break aggregates over all K samples: `nck::RankSumCost` (per sample, each option's rank by its graded tie-break, summed), not sample 0 alone. The pick order is otherwise `nck::Pick`'s: samples won first (win%), then summed win turn, later death, the rank sum, the option order. | `AIEngine.cpp` BlindChooseOutcome; `NcK.h` RankSumCost | rank sum = the old rank on one sample; a 3-sample case with won / dead sentinels |

**A1 cost per real pick (estimate, not measured).** Let D = distinct eligible names in the revealed hand after the
identity fold (`MTG_DUEL_OUTCOME_DUP_FOLD`; typically 3-6), B = the side's decision budget per search (the hidden-hand
manifests use `budget_ms` 20). Each option on each sample runs `FullSearchLineHybrid`, plus a `SolveWithLookahead` with
a fresh budget when it finds no win (the usual case for a discard at turns 1-3). So:

- before: D x 1 x 2 x B = 5 x 2 x 20 ms = **0.2 s**;
- with K=8: D x 8 x 2 x B = 5 x 8 x 2 x 20 ms = **1.6 s** (D=6: 1.9 s; K escalated to 16: 3.8 s).

That is within the ~5 s median target only if a turn holds one such pick, and far from the 60 s ceiling. What can
break the estimate: a search overrunning its budget (the forecast replays and H3 counterfactuals inside each lookahead
are charged to it, but overrun is possible), and `BlindValueFrom`'s fresh no-win budget doubling B. If the measurement
comes back high, `MTG_DUEL_OUTCOME_POOL` (default OFF) already caps the n x K searches in one pool; use it rather than
cut K (USER: never fewer worlds as a speed lever).

**The repro to measure it:** one job of the `build/scratch/bigq/hiddenhand_on` shape with 8 Rack as side A against
Stompy (`nc` on, `a_nc_k` 8, `budget_ms` 20, `a_turn_budget_ms` 100, `log` true; e.g. seed 10300001 / game_index 7300),
run twice, `MTG_DUEL_PICK_K=0` and `=1`, both with `MTG_BLIND_TRACE=1` and `MTG_PGO=0`. Read the `[blind-outcome] ...
K=` lines at the Thoughtseize / Inquisition resolutions (n, K, pick) and the per-move wall in the game log; the delta
between the arms at those moves is the cost. Pick a seed where 8 Rack casts a discard spell on turn 1-2 (most keeps
hold one: 7 of 60 cards are Thoughtseize / Inquisition).

**Residuals (not coded):**
- A2: cards the owner DREW in response (Brainstorm in our turn) are in its real hand but not in our copy; only the
  owner's process knows them. Needs the synchronous owner query (the A7 shape).
- A3-sync: the process split and a human owner keep the DiscardOwner route (and its one-turn staleness). The split
  needs the owner query over the wire (`t_defender_pick`'s precedent).
- A2 assumes a response cast into the real state carries the owner card's projection number; a window that
  materialises a response under another number is not pruned (fails safe: the old behaviour). Check in review (R-A2).

## 7. What remains, in order

1. ~~A1~~, ~~A2~~, ~~A3-sync~~: coded in round 2 (6b). Next: measure A1 with the repro above.
2. **A3, FC-HAND: the Rack clock beyond the next upkeep.** Add `ForecastTurn::hand_end`; at the end of the
   `LookaheadOpponentCombat` wrapper, size `players[1].hand` to it. **Pitfall:** H3 compares the hand to `det_hand`
   every round, so a naive resize creates bogus destination 6/7 counterfactual replays. Either diff against the
   previous round's expected hand (`hand_end[k-2]`), or keep a separate GameState delta that only `PkuHandCount`
   reads. The second is smaller and cannot disturb H3.
3. **A4, Bridge in the damage estimates** (`OpponentVisibleDamageThisTurn`, `BeginCombatProjectedDamage`; R1/S3).
   Today these over-count the opponent's attack under our Bridge, so our lookahead fears damage that cannot come.
4. **A5, G4a: the projected opponent attack can attack our planeswalker** (cross-deck: Midrange Burn's Chandra,
   White Knights' Basri are the same code).
5. **A6, Pack Rat / Mutavault off-turn windows:** a second end-step activation, an after-attackers row, Mutavault
   animate-to-block (G5).
6. **A7, owner-choice synchronous query for the split / human owner and for in-response draws** (A3-sync covers the
   in-process engine owner; cross-deck with LDF-OWNER-DISCARD).
7. **A8, Sublime Epiphany's ability counter** (counter a Rack trigger / Liliana activation; cross-deck, Delver owner).

## 8. Cross-deck items

| Item | Coded here? | Owner |
|---|---|---|
| B1 hand-zone send for an own-hand reader | yes | hidden-hand / zone-wire owner to review (the `ZoneSendsOwnOf` hook is general: any future own-hand-count card adds a line) |
| B3 DiscardOwner alt bit | yes | zone-wire owner (wire format change: bit 0x4000 in the recorded count; `number` field of DiscardOwner) |
| B4 owner model provider | yes | SpellEffects / discard owner |
| A1 K>=8 real pick | yes (round 2) | hidden-hand owner to review; speed owner to measure (repro in 6b) |
| A2 stale real hand | yes (round 2) | hidden-hand owner to review |
| A3-sync owner choice in-process | yes (round 2) | hidden-hand owner to review (owner-policy copy in DuelRunner) |
| A3 FC-HAND | no | forecast owner |
| A5 walker attacks (G4a) | no | projected-combat owner (Burn, White Knights care too) |
| A7 owner query | no | hidden-hand owner |
| A8 ability counters | no | Delver / response owner |

## 9. Review checklist, per pairing

For each pairing, read a few games' logs for these (game 1, no sideboard):

- **R-A2:** a response cast from hand in our turn (a counter, a Vial put) appears in our real state under the owner
  card's projection number (A2's prune keys on it).
- **All:** the opponent's declared attackers under our Bridge match `power <= our hand size` (needs B1 on; with it
  off, expect NO attacks at all, which is the defect). Each Thoughtseize's real pick is in the real hand
  (no `LDF-DISCARD-MISSING`). Rack / Affliction damage at their upkeep equals max(0, 3 - hand) / 3 if hand <= 1.
- **EE:** FoV aimed at a Rack / Bridge when we have one (needs lock pieces on); do we hold Bridge until Calming Verse
  is seen or unlikely; Opalescence creatures stopped by Bridge only when power > our hand.
- **Stompy:** do we pick Natural Order over an elf; Bridge with Terastodon in their deck; Wrench Mind with Sol Ring
  out: they lose Sol Ring only (B3 on).
- **Merfolk:** early Vial pick (E2); a Vial put in response to our discard: is the pick re-chosen or missing (A2);
  islandwalkers vs Bridge.
- **Cyclone:** do we take Cyclone / Long-Term Plans over Eldrazi; does the Rack count include the Eldrazi blanks.
- **Midrange Burn:** Price of Progress picked third when we hold Mutavault + Urborg (E3); Chandra attacking and
  our Liliana left unprotected (G4a); our life total vs their burn in hand.
- **Delver:** counter-first picks; Delver first early (E4); Medallion for Wrench Mind (B3).
- **Dragonstorm:** Dragonstorm / Apex picked; no pick aimed at a suspended Lotus Bloom; Ruby Medallion for Wrench Mind.
- **Mill:** Crabs first; Drown in the Loch's count including our discarded cards; Surgical on Dakmor.
- **White Knights (R-WK-1):** Adeline / Hero tokens attack under our Bridge even when our hand is 0 (CR 508.4);
  Unexpectedly Absent aimed at Bridge / Rack; Swords on Rats.

## 10. Fixture scenarios (2-3)

- **F1 Bridge cap in the opponent's process.** 8 Rack controls Ensnaring Bridge and holds 1 card; the opponent
  (Stompy) has a 1/1 elf and a 3/3. With B1 on: the 1/1 may attack, the 3/3 may not. With B1 off: neither (the
  defect). Check in the opponent's real state and in its forecast.
- **F2 Vial in response to Thoughtseize.** Merfolk with Aether Vial on 2 and Lord of Atlantis + Silvergill Adept in
  hand; 8 Rack casts Thoughtseize, Merfolk Vials in the Lord. The resolution's pick must come from the CURRENT hand
  (Silvergill), not the turn-start copy. With A2 on: no Lord among the pick options, no LDF-DISCARD-MISSING. With
  `MTG_DUEL_REAL_HAND_REFRESH=0`: the old phantom Lord.
- **F2b Raven's Crime, owner sync.** 8 Rack casts Raven's Crime into a 3-card Merfolk hand; with A3-sync on, the log's
  "the owner's choice" card must be the card Merfolk's own state loses at the turn's Apply (one Discard op, no
  DiscardOwner), and 8 Rack's graveyard view of Merfolk must match Merfolk's graveyard for the rest of the turn.
- **F3 Wrench Mind vs Medallion.** Delver holds Sapphire Medallion + two instants. With B3 on, Delver may discard
  the Medallion alone; both processes must agree on the one card discarded.
- (Extra, when A3 lands) **F4 Rack vs a dumped hand:** Burn at 3 cards casts two spells in its turn; the lookahead must
  credit 2 Rack damage at the next upkeep, not 0.

## 11. USER questions (each has a default; nothing waits on them)

- **Q1 (8R-0..8R-6 carried forward from the analysis doc).** Cast order, pick tables for the current 5, own-discard
  buckets, mulligan, self-target offer (8R-4), Bridge hand-size policy, game-1 scope. Default: the analysis doc's
  drafts stay unadopted; the provider does not use the cast order.
- **Q2 The four new pick tables** (section 4: Delver, Dragonstorm, Mill, White Knights). Default: drafted as listed,
  `MTG_8RACK_PICK_ORDER` OFF until you approve them with the first five.
- **Q3 Early-land thresholds {3, 4} mana** (8R-S4). Default: {3, 4}; inert while the shared prune is off.
- **Q4 B1 (Bridge cap in the opponent's process) default ON at integration?** It is a correctness fix and will make
  8 Rack's numbers worse (the opponent will attack). Default: recommend ON; OFF on this branch per IDEAS-BRIEF.
- **Q5 K for the real reveal-and-pick (A1).** Coded at the side's K (8; up to 16 under escalation), default ON.
  Estimated 1.6 s per pick (6b); not measured. Default: stays ON; if measured high, pool the searches
  (`MTG_DUEL_OUTCOME_POOL`) rather than lower K.
- **Q6 Lock-piece classification ON?** It makes EE's Force of Vigor and Stompy's Terastodon value our Rack / Bridge /
  Affliction. Default: ON at integration (a classification, not a prune).
- **Q7 Sublime Epiphany / Stifle-type ability counters (A8):** a cross-deck item; default: Delver's owner takes it.
- **Q8 Sideboard:** 8 Rack's sideboard (Surgical, Duress, Leyline of the Void, Darkblast) is ignored; game 1 only.
  Default: game 1 only until sideboarding exists for the duel.
