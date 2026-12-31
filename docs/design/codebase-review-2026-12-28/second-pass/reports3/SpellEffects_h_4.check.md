# Check of SpellEffects_h_4x.md and SpellEffects_h_4y.md

Read-only. Nothing was compiled or run. Line numbers are `src/core/SpellEffects.h` in the snapshot unless another file is named. Deck facts were
recounted from the deck files in the shrines-rb worktree against `cards.json`.

**Result:** no finding is refuted. Of 23, 18 are confirmed and 5 need a correction. The two reports overlap three times: 4x-1 = 4y-1, 4x-2 = 4y-6, and the first row of
4y-7 = part of 4x-9. None of the findings is already in `out/merged-*.md`, except where a report itself says it extends an earlier item.
No current deck was found where any of the latent bugs changes a game.

| Finding | Verdict | In one line |
|---|---|---|
| 4x-1, 4y-1 | confirmed | one job; use a default-true flag; the gain is probably small |
| 4x-2, 4y-6 | confirmed | one job; more places to edit than either list; keep the `preping` key |
| 4x-3 | corrected | the TurnSolver copy differs in two ways, not one |
| 4x-4 | confirmed | the open question is answered: no Treasure deck has an artifact-enters watcher |
| 4x-5 | confirmed | three real differences; the three decks hold none of the affected cards |
| 4x-6 | confirmed | also missing in the executor's own death pass; fix both together |
| 4x-7 | corrected | 14 call sites, not 11; two behaviours to keep when sharing |
| 4x-8 | confirmed | same code apart from the watcher block |
| 4x-9 | confirmed | all three comments are misplaced |
| 4x-10 | confirmed | but needs nine or more distinct champion picks; comment only |
| 4x-11 | confirmed | all six rows hold |
| 4y-2 | confirmed | 13 fields against 10 |
| 4y-3 | corrected | the defect is real; the example does not reach the cap |
| 4y-4 | corrected | about 36 sites, but only 13 or so fit the proposed helper |
| 4y-5 | confirmed | counts hold |
| 4y-7 | confirmed | all nine rows hold |
| 4y-8 | confirmed | nine cards |
| 4y-9 | confirmed | exact equivalence |
| 4y-10 | corrected | one listed loop is not a find-by-number loop |
| 4y-11 | confirmed | no deck reaches a limit |
| 4y-12 | confirmed | exact for the only deck that has the loop |

## Corrections and additions

### 4x-1 and 4y-1. Ping sweeps
- Read: `PingDorkFinish` 48093 and `PingDorkEndSweep` 48083 have no deck flag; `CounterPingFinish` 47941 has one. The four cards and two decks (Boars, Creature Burn) are right.
- The flag must default to **true**. `test_boars_zhurtaa.cpp:186-246` calls both functions, and `deck_has_tap_ping` defaults to false (`GameState.h:2370`).
- "Medium" is not shown. The walk does a cached lookup per own untapped creature, twice per turn, beside combat code that walks the board many times. Call it low to medium.

### 4x-2 and 4y-6. Browbeat wording
- Read: 48178 returns on a take, so only the withdrawal is left. The labels at `main.cpp:1665` and `TurnSolver.cpp:170264` are wrong.
- Neither list is complete. Add `TurnSolver.cpp:170256-170267` (the comment, the "no pre-ping" label and the axis title "<card> pre-ping"), `GameState.h:263` and `2366`,
  `Permanent.h:395`, `DecisionProviders.cpp:3478`, `AIEngine.cpp:7824`, `TurnSolver.h:1311`, `scripts/audit_viewer_decisions.py:556` and `tools/play/DECISIONS.md:84`.
- Change only the display text. Leave the sub key `preping+0/1` at `TurnSolver.cpp:170266` alone, because it is part of the line signature.
- Searched: no `.js` or `.html` file in `tools/play` contains "pre-ping" or "preping", and no reference contains the old label.

### 4x-3. Steal bodies
- Read: the repeated key work is real. With no `linked` list, `LandfallTargetFoldKey` walks the board for every body that passes the cheap refusals (14146-14152).
- "It differs in one way" is wrong. `TurnSolver.cpp:19821-19826` also leaves out the subtype test (`PermCountsAsSubtype`) that the resolver makes at 45803. This is harmless,
  because equal keys mean the same name and subtypes. A shared picker still has to take the subtype, or state why it is not needed.

### 4x-4. Token makers
- Recounted: `doubles_tokens` is on three cards (Doubling Season, Parallel Lives, Primal Vigor). Only Doubling Season is in a deck, Fungus. The report says "those two cards are only in
  Fungus"; Parallel Lives is in no deck. The conclusion stands.
- The report's open question: Treasure makers are in Pirates, Mirrorwing Dragon, Coin Flip and Maze's End. By a parameter-name search, none of those lists has an artifact-enters
  watcher. Pirates' watchers read Pirates and the chosen type; Goblin Tomb Raider counts artifacts statically.

### 4x-5. Destroy effect
- Read side by side, 47539-47569 against 24893-24933: the three differences are as described.
- Hydras, Beasts and Treefolk hold no Rancor, Exploration, Oblivion Ring, Saproling Burst or Illusions of Grandeur.

### 4x-6. Counter ping and Massacre Wurm
- Read: `CounterPingKillAt` calls only `OnCreatureDies`. `FireOppCreatureDies` is not called anywhere in `GameEngine.cpp`, so the executor's general death pass misses it too (core_rest-7).
  Fix both worlds in the same change.

### 4x-7. Put bodies
- The count of 11 misses three calls: 67536 (it uses `state_`), and 6690 and 60875 (split over two lines). The total is 14.
- `PutCardOntoBattlefield` does not run the legend rule. `DeployCreatureFromHand` (44569) and Finale (44796) do, so the callers must keep it.
- The shared put also honours `enters_tapped`, which these copies ignore. Only three creatures have that parameter: Diregraf Ghoul and Dread Wanderer (Zombies) and Geralf's Messenger (Black Drain).
  None is in a deck that reaches these functions, so play stays the same for current lists.

### 4x-10. Awakener list
- Read: `EnumerateReanimateCodes` does cut at 16, and nothing reports it.
- Counted: Red Elementals has eight Elemental creature names that can be eligible, and one of them is Nova Chaser. That gives seven options plus Nova's picks plus the decline. Passing 16
  needs at least nine distinct champion picks on the board, and the provider's prune (`DecisionProviders.cpp:3585`) cuts them to one when a spent, doomed attacker exists.
- So write the limit in the comment, with a `TRACE` if wanted. Do not plan a wider pin.

### 4y-2. End-of-turn reset
- Read all three loops. The missing fields are `temp_vigilance`, `temp_attack_despite_defender` and the self-linked `islandize_target`. The cards that set them are in Boars, Beasts, Walls and
  Merfolk Turns; Soulstoke is only in Red Elementals and Landfall Elementals.

### 4y-3. "Put nothing" can be lost
- The defect is real: `expand` stops at 0x7FFF and 58234 returns before the decline at 58235.
- The example is too large. Landfall Elementals has 10 Elemental creature names, so a Harbinger step has at most about 11 tutor picks with the decline, not 15. With two Reefs that is
  11 x 4 x 4 = 176 per step and 30,976 for two steps, which is **under** 32,767. With three Reefs it is 11 x 5 x 8 = 440 per step and 193,600 for two, which is over.
- The deck still has only one Soulstoke, so it cannot make two steps. Its provider also narrows the tutor list (`DecisionProviders.cpp:52840`).
- Red Elementals has only two Nova Chasers, so champion picks do not reach the cap either.
- The outer cap at 37640 can also cut the "flip nothing" entries. Keep room for the overall do-nothing entry there too, not only a counter.

### 4y-4. Mana-source test
- My recount finds 40 places. Two are the helpers and two (70481, 70631) are different tests, leaving 36; the report's 36 includes the helpers. The scale is right.
- The proposed one-line replacement fits fewer sites than the report suggests:
  - about 10 have no sickness test: 33288, `SpellEffects.cpp:4868, 7145`, `AIEngine.cpp:1822, 8549`, `KeepModel.cpp:204`, `TurnSolver.cpp:14427, 61177, 68559`, `ManaPayment.cpp:17139`.
    The report says "four or so". These can call the existing `IsBaselineManaSource` today;
  - about 11 keep `is_land` and `is_dork` apart and use both, so one yes/no helper does not replace them: 59790, `DecisionProviders.cpp:16096, 17069, 17210`,
    `ManaPayment.cpp:8746, 8792, 9001`, `TurnSolver.cpp:21632, 25630, 46056, 171502`;
  - about 13 have the common form and suit `IsLiveManaSource`.
- Expect about 30 lines saved, not 60. Start with the `IsBaselineManaSource` group. The comment at 52886-52895 ("There is no IsManaSource helper") is also out of date.

### 4y-8. Out-of-date comments
- Counted: nine cards have `etb_choose_color`. The switch is also named in `docs/design/snow-payment-solver-cost.md:276`, and the audit comment at 58891-58895 describes `=0`.
  Update both if the switch goes.

### 4y-10. Small repeats
- 58309 does not search by number. It looks for the first live put source (`EotPutSourceLive`). Drop it from that row.
- 48144 matches the number without the controller. A shared helper that also tests the controller is still equivalent there, because the source is our own creature.
- The colour `switch` is equivalent to `ManaPool::Add` for the six real colours, which is all `GrantedManaColorOf` (52960) returns.

## Not checked
- Timing of anything, and whether any limit is reached in real games.
- The script counts of set-and-restore structs in 4x (69 structs, 588 lines). A rough recount gave 72.
- Every line of the "new sites" lists; I sampled them.
