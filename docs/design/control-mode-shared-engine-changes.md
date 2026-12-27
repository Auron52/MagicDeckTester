# Control-mode changes that touch shared engine files (tagged list)

2026-12-27. **Status: inventory only. Nothing has landed and nothing was built or run to make this list.**

## Purpose

The USER agreed this plan on 2026-12-27 (*"That sounds good as a plan."*, recorded in
`docs/design/control-decks-checkpoint.md`):

> BEFORE the phase-1-2 -> main review, land on phase-1-2 (a) shared rules/engine correctness fixes that also help
> goldfish (e.g. lord-copy CR 611.3c, SurviveReassign block rule, replay-log fixes) and (b) thin default-OFF hooks the
> duel code hangs off. KEEP OUT until later: duel runner, duel providers, control scoring. Maintain the tagged list of
> control-mode changes touching shared engine files; the actual timing is discussed when phase-1-2 nears completion.

This document is that list. It is for the USER and for the agents who will do the landing and the later
reconciliation.

## What was scanned

| item | value |
|---|---|
| merge base (`git merge-base origin/phase-1-2-deck-analyzer origin/feature/control-mode`) | `1c5ab04be` |
| control-mode **src tip** scanned | `origin/wip/ctl-int9` `18efb911a` (integrator #9, 1849 commits past the merge base). Every src commit of `origin/feature/control-mode` (`c40293560`, 1050 commits) and of `origin/land/fcm-20261226` is contained in it. Those two add only docs. |
| pending fix branches on int9 (int10 candidates) | `wip/duel-burnbugs`, `wip/duel-holdtie`, `wip/duel-nckeep`, `wip/duel-landchoice`, `wip/duel-replaylog`, `wip/duel-eeplay`, `wip/duel-combat`, `wip/duel-winprob`, `wip/duel-keeppolicy`, `wip/duel-forecast` (listed separately below) |
| phase-1-2 compared | `origin/phase-1-2-deck-analyzer` as fetched 2026-12-27 (about 1970 commits past the merge base). `git cherry` finds **no** control-mode commit already present on phase-1-2 by patch-id. |
| shared files | Every file under `src/`, `tools/play`, `tools/replay`, `CMakeLists.txt`, `cmake/` and `build.sh` that control-mode changed, **except** the duel/control-only files: `src/duel/*`, `src/ai/duel/*`, `src/core/ControlInject*`, `ControlSched*`, `CtrlPerms.h`, `DuelCensus.h`, `DuelHooks.h`, `DuelResponseHooks.h`, `src/ai/DuelDefenderModel*`, `tools/play/duel*.js`, `tools/replay/duel.html`. That leaves 84 files, and **564 commits** touch them. |
| method | Each commit was tagged from its message, its evidence lines and, where needed, its shared-file diff (git and code reading only). The work was split over five reviewer agents with one common brief, then merged. The tags and the goldfish-effect column are reading-based judgements. "unknown" means nobody could tell without a run. |

Tag counts (primary tag; 49 commits also carry a secondary tag):

| tag | meaning | commits |
|---|---|---|
| `RULES-FIX` | rules/card correctness fix the goldfish can reach | 36 |
| `ENGINE-FIX` | non-rules engine bug fix the goldfish can reach (crash, memory, log, no-greedy completeness) | 51 |
| `HOOK-OFF` | thin hook/field/flag in a shared file, inert unless duel/control is active | 141 |
| `GOLDFISH-PLAY` | deliberate goldfish play/search change that is not a correctness fix: folds, perf, provider rules, and 59 rows of `NEW-CARD` / `NEW-MECHANIC` engine support for the new control-deck cards | 109 |
| `CARD-DATA` | `cards.json` (mostly engine support for new cards) | 83 |
| `DUEL-ONLY-IN-SHARED` | substantial duel/control logic inside a shared file | 59 |
| `TEST` / `TOOLING` | | 39 / 46 |

Goldfish-effect column: 408 identical, 10 moves GT, 64 unknown, 82 n/a.

## Headline findings

1. **The three examples in the USER plan are all goldfish-inert.** None is integrated yet (all are on pending fix
   branches), and each fixes a duel or control path, not a goldfish one:
   * The lord fix (CR 611.3c, `8479aea7f`, `wip/duel-burnbugs`) changes the duel projection's `Snapshot` / `LiveLordPT`
     in `src/duel/DuelChannel.cpp`, plus the twin whitelist in `CardDatabase.cpp`. Its message says *"Duel projections
     only; goldfish never builds "(opp)" cards."*
   * SurviveReassign (`6f6a22689`, same branch) sits in `ai/Blocking.cpp` `RulePlan`, which is read only at
     `ctrl_block != 0` (*"goldfish has ctrl_block 0"*).
   * The replay-log fixes (`c74e253ec`, `d1946c5fb`, `wip/duel-replaylog`) write log-only records gated on the duel
     recorder's replay-detail flag. They are *"never folded into the play digest"*.

   They are worth landing only as part of the hook/blocking surface (see 3). They will not improve goldfish play. The
   control-mode fixes that DO reach goldfish are the ones in the next section. Most of them came from the duel/W-series
   work, where the 1v1 game exposed old goldfish-path defects.
2. **Goldfish-reachable fixes exist and some move GT.** About 25 commits change or can change goldfish play: searched
   choices that were greedy inside the search window, removal and copy rules, Knight Exemplar, Utvara timing, and the
   land-Aura controller. Ten are recorded as moving GT, and the rest are "unknown". Landing them on phase-1-2 is a
   **play change** there: each needs phase-1-2's own smoke/regression and GT accept, and the no-greedy items need the
   `--depth 8 --budget-ms 0` recovery check. Control-mode's GT says nothing about phase-1-2's tree.
3. **The duel engine is not separable from shared files today.**
   * `ai/Blocking.cpp`/`.h` (about 2,750 lines, new) is a control/duel module that lives in `src/ai`.
   * `core/SpellEffects.h` carries about 19.8K lines of control-mode churn, including roughly 30 "duel S1" commits that
     add `Capture*` declaration-time attack-trigger code and priority points behind `duelhook::t_priority`.
   * `ai/TurnSolver.cpp` carries duel `BoundaryFan` reaction axes and waves, Terastodon/Ghalta duel post-passes, and the
     Hexcatcher model.
   * `cc8028ea2` squashes 101 commits into one "duel: linear stage-3 integration snapshot".

   Each of these is gated, so it is inert in goldfish, but "thin default-OFF hooks" undersells it. See the
   DUEL-ONLY-IN-SHARED section.
4. **Conflict risk concentrates in five files.** Their phase-1-2 churn since the merge base:

   | file | phase-1-2 churn (lines) | control-mode churn (lines) |
   |---|---|---|
   | `ai/DecisionProviders.cpp` | 38.6K | 1.5K |
   | `ai/TurnSolver.cpp` | 29.0K | 14.4K |
   | `core/SpellEffects.h` | 10.4K | 19.8K |
   | `ai/AIEngine.cpp` | 7.0K | 1.6K |
   | `ai/ManaPayment.cpp` | 5.7K | 0.3K |

   Cherry-picking into these files means hand-porting, not applying. The new files (`Blocking.*`, `Ward.h`,
   `ModalSpell.h`, `OpponentDiscard.h`, `OpponentChoice.h`, `NcK.h`, `RootTrace.h`, `OwnRound.h`, ...) carry no
   textual conflict.
5. **`cards.json` touches 98 EXISTING cards**, on top of 223 new ones. Most of the edits are blocking-only keys
   (`aura_grants_evasion`, `lord_grants_evasion`, `cant_block`, ...). `IsBlockingOnlyParamKey` keeps the goldfish
   fold/prune whitelists blind to them. The ward keys are opponent-only, and the protection keys are on the inert-fodder
   list (`2d18c0b38`). The keys that DO reach goldfish code, and the overlaps with phase-1-2, are listed in the
   cards.json section.
6. **Struct growth is a goldfish cost even when a hook is inert.** Several hook commits add fields to `GameState`,
   `Plan` (+24 B in several commits, `kPlanDomAssertedSize` 824 -> 848), `Permanent`, `Player` and `Card`. Those
   structs are copied at every search node, so the "byte-identical" hooks still cost goldfish wall time. Measure that
   once on phase-1-2 (with `MTG_PGO=0` on both arms) when the hooks land.

## Landing candidates: goldfish-reachable fixes (RULES-FIX / ENGINE-FIX)

Goldfish column: **moves-GT** = recorded GT/digest movement; **unknown** = reachable, not measured;
**identical** = inert on every current suite deck. Conflict risk comes from the phase-1-2 churn of the files touched
(HIGH = one of the five hot files above).

### A. Fixes that move or may move goldfish play (land as play changes, one batch per theme)

| commits | fix | files | goldfish | conflict | notes / dependencies |
|---|---|---|---|---|---|
| `39d6c680d` | Preordain's cast scry is searched; it was a greedy pick inside the window (no-greedy rule) | TurnSolver, SpellEffects.h | moves-GT (Hinata, Niv, Worldfire) | HIGH | |
| `d618bc1fd` `43ae137c1` `25d4a3077` `eb012f939` `383b26867` | E7: hand cycling is searched inside the window, including which cycler; the executor re-solves after a realised cycle seed | TurnSolver, AIEngine, providers | moves-GT (edf, fivecolour, fluctuator, mill, whiteknights; Cyclone digests) | HIGH | **USER X-9 is open**. int9 ships `MTG_HAND_CYCLE_SEARCH` default 0 (= pre-E7) and the USER picks the mode. Land as one unit. |
| `33c07b51c` `fe84671bd` | Phantasmal Image / Sakashima copy source is searched (it was the highest-power pick), including on an Aether Vial put | TurnSolver, SpellEffects.h | moves-GT (Merfolk, Breaching Dragonstorm) | HIGH | |
| `4d4e229c2` | Shriekmaw / Acidic Slime mandatory ETB destroy target is searched (it was a provider pick) | TurnSolver, providers | moves-GT (Prevent Damage) | HIGH | the commit itself says it still owes an A/B + GT accept |
| `0bc745b7f` `18efb911a` | Fulminator Mage / Curious Farm Animals destroy target is searched and can hit the goldfish's real lands; then the d0/playout greedy no longer sacrifices a self-only outlet for an unscored destroy | TurnSolver, SpellEffects.h | moves-GT (Landfall Elementals, Martyr Lifegain) | HIGH | land BOTH: `18efb911a` repairs the 17 LFE d0 games `0bc745b7f` moved |
| `15e34bff5` `9285a698d` | E37: land-Aura mana (Utopia Sprawl etc.) follows the enchanted land's controller | ManaPayment, SpellEffects.h | moves-GT, then repaired (EDF/Bruna/AA prepay) | HIGH | `15e34bff5` alone broke goldfish prepay. Never land it without `9285a698d`. |
| `521d2a8ed` | triggered draws (Silvergill / Ice-Fang ETB, enter-watchers, Equipment-enter) write a DRAW action | SpellEffects.h | play unchanged, **digest/GT keys move** | HIGH | an accept-only GT move |
| `8cbc7f8d7` | creature removal that destroys runs the dies cascade; exile fires leave triggers (CR 603.6c / 700.4) | SpellEffects.h | unknown (Swords/Path/Push in 6 suite decks) | HIGH | |
| `6e7432a02` | Knight Exemplar's granted indestructible is read by every destroy and lethal-damage SBA; Fatal Push / Reverent Silence honour it (CR 702.12b / 704.3) | SpellEffects.h, Blocking, CardDatabase, cards.json | unknown (Knights) | HIGH | touches Blocking.cpp too. Port the shared-chokepoint part. |
| `e1ffe7cd6` | Utvara Hellkite's tokens are created at declare attackers, not combat damage (CR 603.2); also in `FbNextTurnLethal` | Combat, TurnSolver, SpellEffects.h | unknown (Dragons, Dragonstorm) | HIGH | ungated. The later duel capture commits build on it. |
| `4f0d34795` | Drogskol Captain's lord hexproof (CR 702.11b); several target sites stop excluding OUR own hexproof creatures | SpellEffects.h, CardDatabase, cards.json | unknown (Spirits) | HIGH | changes the existing card Drogskol Captain |
| `3a956b0a8` `61cf99863` `5c9ce4728` `b4f4350cf` `dbd00f897` `ea0660df9` | a copy (Phantasmal Image) moves zones as its printed card (CR 707.2 / 400.7); Image is sacrificed when targeted | SpellEffects.h, TurnSolver, GameEngine | unknown (Merfolk) | HIGH | `3a956b0a8` and `dbd00f897` also carry duel hooks (strip them or land the hooks) |
| `0679de66c` | Vaultborn Tyrant's death token is an artifact; a dying token is not put into the graveyard at that site (CR 111.7) | SpellEffects.h, cards.json | unknown (Stompy Surprise) | HIGH | |
| `0a1a189b0` (part) | an Enchant-Forest Aura falls off a land that is no longer a Forest (CR 303.4d / 704.5m); a Spreading-Seas'd fetch cannot fetch (CR 305.7) | SpellEffects.h, GameState | unknown | HIGH | mixed with the duel `duel_opp_searched` hook: split it |
| `9237b0356` (part) | the shared `TuckPermanentIntoLibrary` fires leave triggers, spawns cease to exist (CR 111.7), and the legacy pick honours hexproof | SpellEffects.h, EffectHandler | unknown | HIGH | mixed with duel tuck variants |
| `953257486` (part) | a colour cost reducer reads the printed colours, not the flashback cost's (CR 202.2 / 601.2f) | ManaPayment, SpellEffects.h | unknown | HIGH | mixed with duel counterspell work and 6 new cards |
| `87363a1d4` | an explicit-order plan no longer strands Silvergill Adept's reveal cost or prepays a refused cast | TurnSolver, AIEngine | unknown (Merfolk) | HIGH | |
| `fa7e28ae4` | three caps that forced greedy picks become prices / multi-digit pins: cleanup discard at 9+ cards (any deck), Garruk's Harbinger dig past 27, Defense of the Heart past 128 | TurnSolver | unknown (Beasts; any deck with an overfull hand) | HIGH | |
| `4b6dd4a90` | an eager per-instance target fan past 4,096 clones per list is priced (it was a memory blow-up) | TurnSolver | unknown (Boars, Sea Creatures); identical below the limit | HIGH | |
| `d8b3aa781` | a re-arm pass cap no longer hides the 6th+ land drop with Azusa / Explorations | TurnSolver | unknown | HIGH | |
| `39638cb25` (part) | the Vial-deploy collapse ignored the ETB look pin and dropped look twins | TurnSolver | unknown (Vial decks) | HIGH | mixed with a duel bounce widening |
| `8aab259d1` | E47: the sim key folds owner != controller and control sickness (CR 302.6), matching dominance | TurnSolver/Dominance | unknown (may move Extra Turns, Five Colour, Sea Creatures, Vampires) | HIGH | |
| `c8b41deb0` | burn whose every target is gone resolves no riders (CR 608.2b) | SpellEffects.h | unknown (needs a vanished target) | HIGH | |
| `137eb4d75` `0e0442dd8` | a line that kills us this turn ranks below other lines at the same win turn (`MTG_OWN_DEATH_RANKS_LAST`, default ON) | TurnSolver, AIEngine | unknown | HIGH | `137eb4d75` also has blind-only NC parts. Tagged ENGINE-FIX by its reviewer; arguably a search-scoring change. |
| `abf97e4bb` (part) | the keep-model `EquivalenceDiscovery` no longer merges a goldfish-inert card that has a live MDFC land face | analyzer/EquivalenceDiscovery | unknown (mulligan buckets) | low | mixed with new cards |
| from squash `cc8028ea2`: originals `4d379a893`, `90e560156`, `83e19220d` | plan signatures key single-target casts (bounce/tuck/destroy/islandize/steal); zero-loyalty planeswalker SBA cleanup + type-statistics SBA after walker removal | TurnSolver, SpellEffects.h | unknown | HIGH | cherry-pick the ORIGINALS from `wip/duel-blaze` / `wip/duel-incinerator-choice`, never the squash |

### B. Crash, loop, memory and log fixes (goldfish identical; low-risk, worth landing early)

| commits | fix | files | conflict |
|---|---|---|---|
| `2257c9f97` | the mana cache key folds the opponent's Manabarbs count (0 in goldfish); the pain-aware descending retry stops when it makes no progress (it was an infinite loop) | DamageEvents.h | medium |
| `e7ce54f6c` (part) | the shared firebreathing probe `FbProbeCombat` re-finds its attackers after combat damage (a stale-index segfault) | Combat.cpp | low (the rest of the commit is ctrl_block blocking) |
| `a949e2188` `8714f7d37` | memory: the idle-pass append keeps the `MTG_PB_LAZY_CANDS` list lazy (one repro: 0.2 -> 23.9 GB in 20 s); the put-bounce fold materialises only when needed | TurnSolver | HIGH (file), small hunks |
| `cf574fbe4` | the London mulligan ends at an empty hand when an external chooser keeps saying mulligan (a viewer infinite loop) | AIEngine, main | HIGH (file), small hunk |
| `9acae530b` | heuristic defaults resolve from the baked source tree, so a worktree binary no longer reads the primary checkout's file | HeuristicDefaults.h, CMake, build.sh | **phase-1-2 already has a same-named test** (`test_heuristic_defaults_path.cpp`); compare before porting |
| `855c49737` `dbc714b3c` `b6df47aa1` | one `OpposingUntargetable` helper (CR 702.11b / 702.18a) at about 25 opposing-target sites | SpellEffects.h, TurnSolver, AIEngine | HIGH; goldfish identical (the goldfish opponent never has hexproof) and a prerequisite for most duel targeting |
| `c6c5766d2` | `ResolutionIsolation`: a blind chooser's trial search no longer leaks queued look-top/ETB triggers into the real game (24 lands in one turn) | AIEngine | HIGH; reachable only under blind search (duel NC or the opt-in goldfish blind mode) |
| `f2e19ae78` | `RevealLogPause` nulls the blind draw-spell chooser during search | GameLogger.h | blind/NC only |
| `eac315cda` | the `walk_bound_audited` whitelist gains `ward_mana`, which restored Hydras' goldfish byte-identity after a W3 branch gave Neverwinter Hydra ward | TurnSolver | land together with the ward card data |

### C. Rules fixes that only matter with the NEW control-deck cards (goldfish identical today)

Each is inert on every current deck, because only new cards set the parameter. Land each with its cards or not at
all:
* ward settled at targeting (`73368b8c3`, `17ed53f05`; CR 702.21a)
* regeneration shield and "can't be regenerated" (`8e7b07609`, `b919465fb`, `c2f948ec9`, `cb2a76e3e`; CR 701.15)
* umbra armor (`07d19c6c2`; CR 702.89a)
* the CR 119.8 life locks (`2e191ee4c`, `ff8909fe6`, `572b30424`, `42cfc6e66`, `2dfb2664d`). This is a mechanical
  refactor of 84 life-change sites, inert while `turn_player_locks == 0`.
* upkeep mana pool and Paradox Haze (`202facbcc`, `378916582`; CR 500.4 / 500.8)
* owner-not-controller leave routes (`13754e45c`; CR 400.3)
* delayed returns at the opponent's end step (`17b9f97ca`)
* split-card MV (`d07c2a602`), kicked MV (`221964a26`), counted landfall (`aca9bc14e`), cumulative upkeep with a
  doubler (`14d68dd36`), Kami prevention (`e63ad5c74`), tap-ping damage source (`8b41d2ed3`), dynamic burn caster
  (`73ea43c1f`), Curse of Misfortunes fail-to-find (`c5f99cd14`)
* the Tooth and Nail entwine cost with reducers (`9ec75331f`; changes an EXISTING card, identical without a reducer)
* the no-greedy fixes on new-card code (`0460f3115`, `3b31de02d`, `ea5c21fb1`, `96cf8e024`, `1adf4e2bd`, `ccc352f46`,
  `24662a141`, `cb8ce7cd2`, `1574f2d25`, `f29251239`, `525fa6495`, `2e001c5ad`, `7bf913e97`, `b80221685`, `a5e15263f`)

### D. Goldfish-play search changes that are not correctness fixes (each needs the normal adoption bar)

* sound folds / perf, default ON:
  * `524f0b7d9` `MTG_STAGEB_CUT`: identical
  * `f8f96df66` lazy per-instance fan: identical
  * `88d65f5a3` deletes the duplicate held-fetch crack-first pass (27 fetch fixtures identical)
  * `871d41c12` `79cd3af7e`: the FIT escalation R calibration is put under the overrun ceiling (budgeted only, unknown)
* Enchanted Evening provider rules (EE is goldfish-disabled):
  * `3bddeb1c1` USER Force of Vigor own-target prune
  * `93576bb61` `7cc3f375b` Calming Verse
  * `d33990dc2` `4ebebdd0c` Utopia Sprawl colour fold
  * `624da94f6` FoV spared-target fold
  * `dcc2f7581` unpinned FoV/Calming Verse in the tail rollout
* USER-owned items touched:
  * the generic cast order: `9607c7f1f` (imprint reducer rank 7), `f856e5fbf` (reanimation tier 21, "USER-owned,
    proposed default")
  * `51188594e` fetchland-last destroy ordering (a USER question)
  * `b3506c46b` E54 own-filler prune (USER Q-B5-13)
  * `9b44ee6c2` own-upkeep window wave 2 (`MTG_UPKEEP_WINDOW_WAVE2` default OFF, USER Q-B5-3)
* `a43a4856e`: 15 empty `DeckProvider`s for the new control decks, routed first by name signatures that no existing
  decklist matches.

## Pending fix branches (int10 candidates, not yet on int9)

| branch | commit | change | shared files | goldfish |
|---|---|---|---|---|
| `wip/duel-burnbugs` | `6f6a22689` | SurviveReassign: ctrl_block `RulePlan` step 5 reassigns blockers to survive a lethal attack | Blocking.cpp/.h | inert (ctrl_block 0) - DUEL-ONLY-IN-SHARED |
| | `1fe27dad7` | a window response that breaks the running plan ends it, and the phase is re-searched | AIEngine, GameEngine | inert (real duel state only) - HOOK-OFF |
| | `8479aea7f` | a projected plain lord's +1/+1 is live (CR 611.3c / 613.1, 704.5g) | CardDatabase.cpp (twin whitelist) + duel/DuelChannel.cpp | inert (duel projections only) - HOOK-OFF / duel |
| `wip/duel-replaylog` | `c74e253ec` `d1946c5fb` | replay log: upkeep, responses, suspend, Grove; draws and damage deduped; NC-K labels; board P/T | GameLogger, GameEngine, SpellEffects.h, AIEngine, TurnSolver, RootTrace.h | log-only, gated on the duel recorder's replay detail; not in the play digest |
| `wip/duel-nckeep` | `4cb55c0fb` `9ce8ff5bb` | NC keep conditioning (`MTG_DUEL_NC_KEEPCOND` OFF), reveal-tracking fixes (`REVEALFIX` ON), the hand mark carried through card rebuilds | AIEngine, Card.h, HandEntry.h, Library.h, Player.h, SpellEffects.h/.cpp, Combat, LandPlay, TurnSolver, EffectHandler | duel only per message; `9ce8ff5bb` adds one field copy at about 10 shared rebuild sites (HOOK-OFF) |
| `wip/duel-combat` | `5d56e832d` | race leaf multi-block / burn reach | SpellEffects.h (18 lines) + duel files | duel only |
| `wip/duel-eeplay` | `d7ad1510f` | EE set6 fixes; adds `Blocking.cpp` lines and a TurnSolver hook | Blocking.cpp, DecisionProvider.h, TurnSolver | duel/EE only (verify the TurnSolver part when porting) |
| `wip/duel-winprob` | `2b27e7218` `f29bb5df1` | win-probability objective (`MTG_DUEL_WINPROB` OFF), K fallback root pass | AIEngine, NcK.h, TurnSolver, BatchRunner | duel only |
| `wip/duel-keeppolicy` | `6501c854f` | EE hand evaluator drives discard/bottom/keep (`MTG_DUEL_EE_HANDEVAL`) | AIEngine (27 lines), DecisionProvider.h | duel/EE provider; check `BottomByProvider` against phase-1-2's `MTG_BOTTOM_VIA_DISCARD` (a known overlap) |
| `wip/duel-holdtie`, `wip/duel-landchoice`, `wip/duel-forecast` | | duel-only files (`src/duel`, `src/ai/duel`) | none (`HeuristicArm.h`/CMake lines only) | duel only |

## Hook surface (what the duel and control code hangs off in shared files)

The 141 HOOK-OFF commits use eight mechanisms. Their inert proofs, in order of how cheaply each can be landed:

1. **Job fields that default to 0:**
   * `GameState::ctrl_inject`, `ctrl_block`, `ctrl_attack`
   * `ctrl_skipped_turns`, read through `core/OwnRound.h` at about 30 provider and TurnSolver clocks (`ed0aeee20`)
   * the `BatchRunner` duel job keys

   The commits report smoke/regression play-changed 0 (`84e204640`, `3997c6fb2`, `ed0aeee20`).
2. **Thread-local hook pointers in `core/DuelHooks.h` (`duelhook::t_*`), null outside a duel side thread:**
   * `t_priority`, which gates the roughly 30 attack-trigger capture / priority-point commits
   * `t_land_life`, `t_vexing_defender`, `t_devil`, `t_real`, `t_defender_pick`, `t_fc_cast_record`,
     `t_offturn_own_cast`, `t_human_attack`
3. **Response windows (`core/DuelResponseHooks.h`)**, called from GameEngine, Combat and AIEngine. The menus are empty by
   default.
4. **`DecisionProvider` virtuals with goldfish-identical defaults:**
   * `ShockPayPinOrder`, `SearchesOpposingEtbTargets`, `OffersPutSubset`, `TeraDefaultOpposingPick`, the Terastodon menu
     select/prune
   * `ThreatOrderTargets(temporary)`, `SweeperLive`, `TutorOffersRefillBody`
5. **State fields only duel code writes:**
   * `GameState`: `duel_leaves`, `duel_life`, `duel_lent`, `duel_send_zones`, `duel_until_mv_*`, `noncreature_cast_lock`,
     `duel_hex_search`, `duel_fc_ctr`
   * `Permanent::maze_shield_eot`, `Card::m_public_known`, `Player::casting`
   * Some of these are folded into sim/dominance keys, but only when nonzero (`257ec0059`, `774bfe15f`, `270508eb2`).
     This is the struct-growth cost in headline 6.
6. **Blind / NC search:**
   * `nclib::BlindCopy`, `BlindOutcomeChooser` at the scry, look-top and put-back sites (`7652f8f98`)
   * `nck::t_filter` at the TurnSolver root, `MTG_BLIND_K`, and NcK.h

   All are gated on the blind salt/chooser. `7652f8f98` also refactors the opt-in goldfish blind search, so it is
   DUEL-ONLY-IN-SHARED.
7. **Recorders that write the log only:**
   * `roottrace::t_sink` and the `FdSolve` recorder (`af59a7a7d`, `17f856642`, `9ac1a015e`)
   * `duelcensus::On()` (`a3f22159a`, `a417f2c3d`)
8. **Default-OFF `EnvOn` levers** (`MTG_MODAL_OPP_DRAW`, `MTG_DUEL_*`, ...).

The hook HEADERS (`DuelHooks.h`, `DuelResponseHooks.h`, `DuelCensus.h`, `CtrlPerms.h`, `ControlInject.h`) are
duel/control-only files, but the shared call sites cannot compile without them. A hooks-only landing has to bring
the headers, either with stubbed or empty implementations or with the `ControlInject.cpp` core. That is a design
decision to make before landing.

## DUEL-ONLY-IN-SHARED: what would have to be split out or kept back

All of these are gated (inert in goldfish), but they are logic, not hooks:

| area | commits | where | what a landing would need |
|---|---|---|---|
| control/duel **blocking** model (rules-correct blocks, evasion, gang blocks, hold-back clock, Parallax Wave answer, regeneration, SurviveReassign) | `6e2afd82e` `3a8c68611` `3997c6fb2` `e7ce54f6c` `67313fcbf` `ac571b911` `a704e5f3b` `457210214` `bea5fdd9a` `7d6da7132` `6db02af08` `0ac9bc53a` `7fcdb22a8` `33a6ec7a0` `5ea8d3e5a` (+ `6f6a22689` pending) | new `ai/Blocking.cpp/.h`; branches in `ai/Combat.cpp` (blocked-damage split, rampage), `DecisionProvider::AttackWith` (HoldBackAttacker) | **simplest to move whole**: Blocking.* is a new file with no phase-1-2 conflict. Land it with `ctrl_block` (default 0) as a unit, or keep it out together with its Combat.cpp/AttackWith call sites. It holds the CR 510.1c damage division, trample/deathtouch and the keyword audit, which goldfish never reaches because the goldfish opponent never blocks. |
| duel attack-trigger **capture + priority points** (S1) | `163b15503` and about 30 follow-ups (`3c97b7050` ... `57bbf1d6d`) | `core/SpellEffects.h` (`Capture*` for about 20 trigger kinds), `core/GameEngine.cpp` attack declaration | tagged HOOK-OFF one by one (each sits behind `duelhook::t_priority`), but together it is about 2K lines of duel logic in the hottest shared file. With no hook, goldfish runs the old live scan. Split it into a duel TU, or land it as one reviewed block. |
| duel **reaction axis / waves** in the plan walk | `693047478` `046c442f3` `e01ddc579` | `ai/TurnSolver.cpp` `BoundaryFan` (about 340 lines) | keep back, or move behind a provider/hook interface. It is live only under the duel lookahead hook. |
| **Terastodon / Ghalta / Call of the Wild** duel post-passes | `7383359d4` `c5be19bc4` `10514588a` `a64872f86` `cf81e9ce2` `3d63ca55c` `8a218ef55` `0bfaa8650` `1673b2b7f` `a76882007` `5b73d8592` `9aa26dab4` `c29c93dd9` `62224e4ce` `ce6ccda9a` `0cf9b656c` `de511f004` `bb0116d26` `c0d2ff679` `e7cd9354d`/`181167b19` `1e7543ae1` | `ai/TurnSolver.cpp`, AIEngine, EffectHandler, SpellEffects.h; new provider virtuals (default no-op) | keep back. `e7cd9354d` changed the goldfish Call of the Wild path and `181167b19` restored it, so land the pair or neither. |
| **duel land/fetch timing**, Vexing Devil defender, Hexcatcher model | `3e0cbae06` `849cf29d9` (superseded) `3ac4da4a9` | TurnSolver, LandPlay, ManaPayment, SpellEffects.h | keep back. **`3ac4da4a9` also changes the shared `PerformWaveOpalSweep` with no duel gate** (the Wave + Opalescence top-up releases linked opposing creatures). Verify it is goldfish-inert before landing anything that includes it. |
| duel **channel effects** in SpellEffects.h (gifts, linked exile, cross-side punishers/triggers, mill, extra turns, Life messages, EE loop sweep, windows) | `7f74373e5` `8b71a024f` `3d1594583` `d86468903` `64f0616a3` `462289f85` | SpellEffects.h, GameEngine, CardDatabase (`duel_cross_side`), DamageEvents.h | keep back with the duel runner |
| **W3-CC control change** core | `73c16b347` | `ApplyControlChange` in SpellEffects.h (duel projection hydrate / `duel_lent` reclaim) | goldfish steal effects use the same function, and the unified writes now clear `skip_next_untap` (Bolas -2, Expropriate). Very likely inert, but it is a goldfish-path rules change. Split the duel half out. |
| **NC / K-sample** root aggregation | `7652f8f98` `79b517020` `64eca3393` `646e1f3ae` | AIEngine, NcK.h | keep back (NcK.h is new; the AIEngine hunks are hot) |
| Force of Vigor spared-target fold | `624da94f6` | TurnSolver post-pass (every deck; EE in practice) + duel menus | split the generic fold from the duel menus |
| control replay opposing permanents | `85ac87a65` | ControlInject + DecisionProviders (prunes lifted under ctrlperm) | keep back with control scoring |
| human-duel window resolutions | `4d66d3311` `8762148e0` | TurnSolver (human play), SpellEffects/EffectHandler | keep back (viewer/duel) |
| Perplex counter rider | `a68e9a7a2` | goldfish Remand rider discard twin + duel `CtrKind::DiscardHand` | new card; land with Perplex or not at all |
| the **101-commit squash** | `cc8028ea2` | TurnSolver, DecisionProviders, SpellEffects.h | never cherry-pick it. Pick the goldfish-reachable originals named in section A from their wip branches. |

## cards.json

* **223 new cards** (the control decks). They are additive, but with no textual conflict only where phase-1-2 did not
  add the same card.
* **98 existing cards changed.** Grouped by whether goldfish reads the change:
  * **blocking-only keys** (inert by `IsBlockingOnlyParamKey`; `3997c6fb2` smoke 255/255 and regression 409/409
    play-changed 0): `aura_grants_evasion`, `equip_grants_evasion`, `lord_grants_evasion`/`lord_evasion_*`,
    `trick_grants_evasion*`, `self_evasion*`, `team_pump_grants_evasion`, `cant_block`, `aura_grants_lure`, `lure`,
    `regenerate_*`, `deathtouch_min_other_snow`, `combat_damage_destroys_creature`, `etb_created_token_keywords` /
    `dies_token_keywords` (Hornet Queen, Worldspine Wurm: "goldfish-inert, verified"), plus about 50 oracle-text
    bracket notes
  * **opponent-only keys**: ward on Kitesail Larcenist, Moonrage Brute, Raubahn, Neverwinter Hydra, Koma and Summon:
    Leviathan. Neverwinter Hydra's ward briefly broke Hydras' goldfish identity until `eac315cda`.
  * **inert-fodder keys**: protection on Goblin Piledriver, Auriok Champion and Emrakul (`093dc2ca3`). This moved the
    Goblins prune whitelist until `2d18c0b38`. Land both together.
  * **keys that reach goldfish code**:
    * Tooth and Nail `entwine_cost` (`9ec75331f`, identical without a reducer)
    * Drogskol Captain `lord_grants_hexproof` (`4f0d34795`, unknown)
    * Knight Exemplar `lord_grants_indestructible` (`6e7432a02`, unknown)
    * Terror `destroy_target_no_regenerate` (identical)
    * Toxic Deluge `pay_x_life_all_creatures_minus_x`
    * Memory Lapse `counters_target_spell_to_library_top` (duel counter)
    * Apex Altisaur fight-up-to-one keys
* **Overlap with phase-1-2 (merge by hand):**
  * **Same key added on both branches (keep one copy):** Emrakul `protection_from_colored_spells`, Toxic Deluge
    `pay_x_life_all_creatures_minus_x`.
  * **Both branches edited the same entry with different keys (oracle text conflicts):** Armadillo Cloak, Rancor and
    Lion Umbra. Phase-1-2 added lifelink, the graveyard return and vigilance respectively, while control-mode added
    evasion keys.
  * **Control-mode changed keys or text, phase-1-2 changed text only:** Kitesail Larcenist, Memory Lapse, Temur Battle
    Rage.
  * `scryfall_reference.json` and `scryfall_divergences.json` also changed on both branches.

## How to use this list for the landing

1. **Start with section B**: the crash, loop, memory and log fixes. They are goldfish-identical and their hunks are
   small. Port them by hand where the file is hot.
2. **Then section A, one theme per batch**: no-greedy searched choices, copy/Image rules, removal triggers, Knight
   Exemplar, Utvara, land-Aura controller. Each batch is a play change on phase-1-2:
   * smoke + regression + accept GT
   * per-deck aggregate net <= 0 on a held-out sample
   * every slower game recovers at d8 b0
   * the USER owns X-9 (`MTG_HAND_CYCLE_SEARCH`)
3. **Hooks:** decide first whether the hook headers and `Blocking.*` land as stubs or whole. Land the job-field hooks
   (mechanism 1) and the `DuelHooks.h` pointers (mechanism 2) with the struct-growth wall check. Keep sections D and
   DUEL-ONLY-IN-SHARED out unless the USER rules otherwise.
4. **Keep this list current:** re-run the scan when int10 lands. The pending branches above become int9 + N, and the
   classification table needs the new commits appended. The scan inputs are committed beside this doc in
   `docs/design/control-mode-shared-engine/`:
   * `collect.sh` lists the commits that touch shared files, with evidence lines
   * `CLASSIFY-BRIEF.md` is the reviewer brief
   * `all.tsv` holds the classification (hash, tag, goldfish effect, note)
   * `render.py` rebuilds Appendices A and B from them

   The scripts expect their working files in `logs/control-decks/` of the checkout running them, so copy them there
   first; they also need `churn.tsv`, which `git diff --numstat` regenerates. Append the new commits' rows to
   `all.tsv` and re-render.

Open questions this raises for the USER:
* The USER's examples are goldfish-inert, so should the pre-review landing still include them as part of the
  hook/blocking surface, or is the goal now the goldfish-reachable set in section A?
* Should `ai/Blocking.cpp` and the S1 capture code land whole (gated) or stay out?

Until the USER answers, the default assumed here is: land sections B and A (as play changes), plus the
mechanism-1/2 hooks; keep everything else out.

## Appendix A: per-file index (every commit touching each shared file)

Each line lists the commits of one tag that touch the file, in branch order (a commit with two tags appears under both). Suffix `*` = goldfish GT moves, `?` = goldfish effect unknown; no suffix = identical or n/a. Churn = lines added+deleted since the merge base on each branch (`git diff --numstat`). Full notes per commit are in Appendix B.

### `CMakeLists.txt`
control-mode churn 251 / phase-1-2 churn 151; conflict risk: low (151 lines on phase-1-2); 110 commits

- **RULES-FIX** (12): `855c49737`, `9237b0356?`, `0a1a189b0?`, `6e7432a02?`, `953257486?`, `8b41d2ed3`, `8cbc7f8d7?`, `aca9bc14e`, `14d68dd36`, `8e7b07609`, `ea0660df9`, `73c16b347`
- **ENGINE-FIX** (5): `9acae530b`, `cc8028ea2?`, `137eb4d75?`, `33c07b51c*`, `87363a1d4?`
- **HOOK-OFF** (26): `84e204640`, `9f3fbcd96`, `e1f297967`, `31ab750c6`, `6b4401eab`, `b9af802e6?`, `9237b0356?`, `002f31262`, `d8158ce23?`, `247e630ad`, `093dc2ca3?`, `0a1a189b0?`, `5b34307f2?`, `00d34db0f?`, `47476d479?`, `1b33bbaed`, `797d09969`, `a3f22159a`, `3b3105bb0`, `4bbba7dd3`, `e8dc3a5f1`, `e030f311b`, `137eb4d75?`, `8bdcc77af`, `ea0660df9`, `ce1f5a2a1`
- **GOLDFISH-PLAY** (4): `175ad50f3`, `68190146c`, `b1051de7c`, `a68e9a7a2`
- **CARD-DATA** (12): `3997c6fb2`, `247e630ad`, `093dc2ca3?`, `3b3105bb0`, `a726746dc`, `5be4964ea`, `0252db232`, `c86ab0ec1?`, `a49eb3806`, `953257486?`, `f353569ae`, `de8ae6e03`
- **DUEL-ONLY-IN-SHARED** (17): `6e2afd82e`, `3997c6fb2`, `85ac87a65?`, `462289f85?`, `8b71a024f?`, `3d1594583?`, `d86468903?`, `64f0616a3?`, `7652f8f98?`, `cc8028ea2?`, `7383359d4`, `8762148e0?`, `4d66d3311`, `693047478`, `33a6ec7a0`, `a68e9a7a2`, `73c16b347`
- **TEST** (39): `94018582e`, `b30e2a81c`, `1fa54e1a8`, `a49eb3806`, `f353569ae`, `5a11e53cc`, `81bbc725c`, `563613960`, `58a96ab3c`, `0b52ce719`, `7be952fbc`, `ab01c6d81`, `84d051e27`, `e6a3f4f1d`, `273dd3a8a`, `a2152e1e8`, `edba7fe10`, `9cddb6b30`, `44300a453`, `9ba3f2c28`, `73fd1d754`, `5b517574e`, `a5b546a8f`, `aa120a22b`, `e32acf96f`, `ec9d10983`, `861ee3b03`, `66b7ba26f`, `94638f468`, `235f90c85`, `f5e697a41`, `6abfdf2ad`, `3fc4ff6f0`, `c0cc2b78e`, `a5b7b7def`, `b1c0f6d52`, `0d51b9230`, `c2b67ce39`, `1cde5a598`
- **TOOLING** (10): `c05625a21`, `d92694f00`, `e030f311b`, `5be7a4daa`, `f9675bf77`, `8c40669e8`, `3a7d18b41`, `e21621427`, `70492a718`, `f3bfff606`

### `build.sh`
control-mode churn 9 / phase-1-2 churn 24; conflict risk: low (24 lines on phase-1-2); 1 commits

- **ENGINE-FIX** (1): `9acae530b`

### `cmake/BuildInfo.cmake`
control-mode churn 43 / phase-1-2 churn 0; conflict risk: none (file untouched on phase-1-2); 1 commits

- **TOOLING** (1): `d92694f00`

### `cmake/build_source_dir.h.in`
control-mode churn 6 / phase-1-2 churn 6; conflict risk: low (6 lines on phase-1-2); 1 commits

- **ENGINE-FIX** (1): `9acae530b`

### `src/ai/TurnSolver.cpp`
control-mode churn 14363 / phase-1-2 churn 28988; conflict risk: HIGH (28988 lines churned on phase-1-2); 253 commits

- **RULES-FIX** (18): `855c49737`, `9237b0356?`, `e1ffe7cd6?`, `6e7432a02?`, `5c9ce4728?`, `953257486?`, `73ea43c1f`, `3b6473f3c`, `ef398948d`, `8e7b07609`, `e63ad5c74`, `9ec75331f`, `17ed53f05`, `c2f948ec9`, `ea0660df9`, `c8b41deb0?`, `202facbcc`, `17b9f97ca`
- **ENGINE-FIX** (36): `a949e2188`, `8714f7d37`, `cc8028ea2?`, `63927b7cf`, `137eb4d75?`, `0e0442dd8?`, `b80221685`, `39d6c680d*`, `d618bc1fd*`, `39638cb25?`, `43ae137c1?`, `a5e15263f`, `33c07b51c*`, `d8b3aa781?`, `fe84671bd*`, `4d4e229c2*`, `0bc745b7f*`, `1574f2d25`, `f29251239`, `abf97e4bb?`, `2cc644221`, `0460f3115`, `3b31de02d`, `970025c90`, `50cfcab57`, `cb8ce7cd2`, `4b6dd4a90?`, `96cf8e024`, `ccc352f46`, `24662a141`, `fa7e28ae4?`, `87363a1d4?`, `7bf913e97`, `8aab259d1?`, `525fa6495`, `f2e19ae78?`
- **HOOK-OFF** (42): `ed0aeee20`, `e3ffbf092?`, `57ff42cdd`, `da3e38796`, `d13983d55`, `13d73b4ab`, `b9af802e6?`, `9237b0356?`, `002f31262`, `7a7fba06b`, `47476d479?`, `af59a7a7d`, `17f856642`, `9ac1a015e`, `797d09969`, `e4291f3eb`, `163b15503`, `4bbba7dd3`, `e8dc3a5f1`, `e030f311b`, `137eb4d75?`, `39638cb25?`, `f622e7c88`, `774bfe15f`, `818a42a6e`, `2d30172f9`, `2e191ee4c`, `ff8909fe6`, `572b30424`, `42cfc6e66`, `2dfb2664d`, `6e6a1dfb4`, `257ec0059`, `8410fd38e`, `270508eb2`, `ea0660df9`, `aacd21b2c`, `9f739d761`, `11069f454`, `b8d628736`, `af0d607cb`, `517584e87`
- **GOLDFISH-PLAY** (83): `524f0b7d9`, `88d65f5a3?`, `dcc2f7581?`, `624da94f6?`, `871d41c12?`, `79cd3af7e?`, `ecec15e70`, `43ae137c1?`, `a07c8d632`, `9912dd4fc`, `0bc745b7f*`, `3d7d25d0c`, `5f29431af`, `be24e65fb`, `76f98f320`, `ea35f1f04`, `f8aa77406`, `a0adadcdd`, `b3c5fd2c4`, `3174ee3bf`, `57395ac2d`, `9cdafef6e`, `c6db5ec4a`, `222a2a8d2`, `e0a33ab86`, `ba6b842e8`, `6a0ad5d3f`, `e4493c5b4`, `c2b54da14`, `f856e5fbf`, `d8a9bf509`, `6b6b0c828`, `fbaa21600`, `2e4fc21f1`, `7539ae4b8`, `f45fc3e5c`, `aacd21b2c`, `7667afcd1`, `9850ec1aa`, `29f69d161`, `0e48a0641`, `9f739d761`, `39bb40e17`, `3b2b5d255`, `37e2b63f1`, `175ad50f3`, `11069f454`, `ede77e0f6`, `277393aa3`, `4ef15a65f`, `9c3d5be87`, `d5d21df30`, `9bc9412e3`, `2606e8c10`, `9b44ee6c2`, `b8d628736`, `fc5236c13`, `a83427f54`, `488b4aed7`, `3cc83decf`, `75afb8929`, `834c1e60f`, `4df0709a2`, `ea2ac3e2d`, `b1051de7c`, `906a92223`, `af0036ddc`, `ae586afd5`, `843fafa21`, `307471278`, `dfcdc2e60`, `a68e9a7a2`, `b3c6c5f2f`, `83fa5ace2`, `9b90a6aad`, `58d3edd38`, `d3bf25e33`, `1953f6303`, `17a6b82d5`, `eb012f939`, `f8f96df66`, `383b26867`, `18efb911a*`
- **CARD-DATA** (51): `3997c6fb2`, `a726746dc`, `5be4964ea`, `0252db232`, `c86ab0ec1?`, `598962144`, `214a5fb05`, `26d5552f3`, `a49eb3806`, `953257486?`, `81fdc2598`, `83d144a78`, `fe7d6150d`, `29e9d664a`, `78ea8c072`, `9bddfffa0`, `7a1dbe320`, `8ddfa1995`, `80b7de4bb`, `d765fd3a0`, `6935b68a8`, `5313f6ea7`, `755b89c77`, `b50b854be`, `3ef1dc103`, `1f3814132`, `d78c8c3a4`, `c0111ec03`, `82499db88`, `0f319c295`, `e8ceb759c`, `94ab4576d`, `6522839ee`, `ef398948d`, `3d7b3bf91`, `0958bfb27`, `614a1f680`, `cb8d7ef78`, `818a42a6e`, `e22cf38bf`, `1455fb656`, `c83ce43f4`, `05e063a69`, `bb2b0242e`, `abf97e4bb?`, `b242d572a`, `9ec75331f`, `b3c5fd2c4`, `222a2a8d2`, `7539ae4b8`, `8410fd38e`
- **DUEL-ONLY-IN-SHARED** (40): `3997c6fb2`, `85ac87a65?`, `849cf29d9?`, `3e0cbae06?`, `8b71a024f?`, `3d1594583?`, `64f0616a3?`, `3ac4da4a9?`, `624da94f6?`, `cc8028ea2?`, `7383359d4`, `c5be19bc4`, `10514588a`, `a64872f86`, `cf81e9ce2`, `3d63ca55c`, `8a218ef55`, `0bfaa8650`, `1673b2b7f`, `a76882007`, `5b73d8592`, `9aa26dab4`, `081f5cf52`, `ce6ccda9a`, `0cf9b656c`, `de511f004`, `bb0116d26`, `c0d2ff679`, `c29c93dd9`, `62224e4ce`, `e7cd9354d?`, `181167b19`, `1e7543ae1`, `8762148e0?`, `4d66d3311`, `693047478`, `046c442f3`, `33a6ec7a0`, `a68e9a7a2`, `e01ddc579`
- **TEST** (4): `a49eb3806`, `f622e7c88`, `7be952fbc`, `af0d607cb`
- **TOOLING** (6): `b8659075c`, `e030f311b`, `fe8ba94ac`, `b40400dc2`, `a3c2f3ea0`, `f529b3eb5`

### `src/ai/Blocking.cpp`
control-mode churn 2303 / phase-1-2 churn 0; conflict risk: none (file untouched on phase-1-2); 25 commits

- **RULES-FIX** (5): `7d6da7132`, `6e7432a02?`, `8e7b07609`, `7fcdb22a8`, `c2f948ec9`
- **ENGINE-FIX** (1): `e7ce54f6c?`
- **HOOK-OFF** (5): `8c8587650`, `247e630ad`, `00d34db0f?`, `8410fd38e`, `11069f454`
- **GOLDFISH-PLAY** (1): `11069f454`
- **CARD-DATA** (6): `3997c6fb2`, `6db02af08`, `247e630ad`, `fe7d6150d`, `c83ce43f4`, `8410fd38e`
- **DUEL-ONLY-IN-SHARED** (15): `6e2afd82e`, `3a8c68611`, `3997c6fb2`, `e7ce54f6c?`, `67313fcbf`, `ac571b911`, `a704e5f3b`, `457210214`, `bea5fdd9a`, `7d6da7132`, `6db02af08`, `0ac9bc53a`, `462289f85?`, `7fcdb22a8`, `33a6ec7a0`

### `src/ai/AIEngine.cpp`
control-mode churn 1637 / phase-1-2 churn 7004; conflict risk: HIGH (7004 lines churned on phase-1-2); 97 commits

- **RULES-FIX** (8): `855c49737`, `9237b0356?`, `3b6473f3c`, `ef398948d`, `221964a26`, `9ec75331f`, `ea0660df9`, `202facbcc`
- **ENGINE-FIX** (18): `c6c5766d2`, `cf574fbe4`, `cc8028ea2?`, `137eb4d75?`, `b80221685`, `d618bc1fd*`, `43ae137c1?`, `a5e15263f`, `d8b3aa781?`, `fe84671bd*`, `0bc745b7f*`, `abf97e4bb?`, `0460f3115`, `50cfcab57`, `24662a141`, `fa7e28ae4?`, `87363a1d4?`, `25d4a3077*`
- **HOOK-OFF** (17): `c11c2a172?`, `b9af802e6?`, `9237b0356?`, `f3203b767`, `c6c5766d2`, `797d09969`, `a3f22159a`, `e4291f3eb`, `163b15503`, `137eb4d75?`, `517c257df`, `818a42a6e`, `ff8909fe6`, `572b30424`, `42cfc6e66`, `8bdcc77af`, `ea0660df9`
- **GOLDFISH-PLAY** (33): `43ae137c1?`, `a07c8d632`, `0bc745b7f*`, `5f29431af`, `76f98f320`, `ea35f1f04`, `3174ee3bf`, `57395ac2d`, `9cdafef6e`, `ba6b842e8`, `6a0ad5d3f`, `f856e5fbf`, `6b6b0c828`, `fbaa21600`, `2e4fc21f1`, `0e48a0641`, `39bb40e17`, `3b2b5d255`, `175ad50f3`, `ede77e0f6`, `4ef15a65f`, `d5d21df30`, `2606e8c10`, `fc5236c13`, `488b4aed7`, `ea2ac3e2d`, `dfcdc2e60`, `a68e9a7a2`, `83fa5ace2`, `58d3edd38`, `d3bf25e33`, `1953f6303`, `383b26867`
- **CARD-DATA** (19): `a726746dc`, `0252db232`, `598962144`, `214a5fb05`, `26d5552f3`, `d765fd3a0`, `755b89c77`, `d78c8c3a4`, `e8ceb759c`, `ef398948d`, `3d7b3bf91`, `0958bfb27`, `818a42a6e`, `e22cf38bf`, `1455fb656`, `bb2b0242e`, `abf97e4bb?`, `b242d572a`, `9ec75331f`
- **DUEL-ONLY-IN-SHARED** (13): `67313fcbf`, `7652f8f98?`, `79b517020`, `64eca3393`, `646e1f3ae`, `cc8028ea2?`, `cf81e9ce2`, `de511f004`, `e7cd9354d?`, `181167b19`, `1e7543ae1`, `8762148e0?`, `a68e9a7a2`
- **TOOLING** (1): `d3f72caa1`

### `src/ai/DecisionProviders.cpp`
control-mode churn 1534 / phase-1-2 churn 38569; conflict risk: HIGH (38569 lines churned on phase-1-2); 58 commits

- **RULES-FIX** (6): `855c49737`, `4f0d34795?`, `6e7432a02?`, `953257486?`, `ef398948d`, `c2f948ec9`
- **ENGINE-FIX** (4): `cc8028ea2?`, `0460f3115`, `24662a141`, `fa7e28ae4?`
- **HOOK-OFF** (15): `ed0aeee20`, `1bd045350`, `8c8587650`, `57ff42cdd`, `da3e38796`, `d33990dc2?`, `6b4401eab`, `b9af802e6?`, `d8158ce23?`, `247e630ad`, `b130dcc5c`, `1b33bbaed`, `774bfe15f`, `42cfc6e66`, `9f739d761`
- **GOLDFISH-PLAY** (21): `3bddeb1c1?`, `93576bb61?`, `7cc3f375b?`, `d33990dc2?`, `4ebebdd0c?`, `a43a4856e`, `51188594e`, `3d7d25d0c`, `a0adadcdd`, `9607c7f1f`, `f856e5fbf`, `7667afcd1`, `9f739d761`, `175ad50f3`, `ede77e0f6`, `81deb8f0b`, `2606e8c10`, `488b4aed7`, `ea2ac3e2d`, `906a92223`, `b3506c46b`
- **CARD-DATA** (12): `3997c6fb2`, `247e630ad`, `4f0d34795?`, `c86ab0ec1?`, `953257486?`, `fe7d6150d`, `9bddfffa0`, `6935b68a8`, `5313f6ea7`, `9ae8f067b`, `ef398948d`, `3d7b3bf91`
- **DUEL-ONLY-IN-SHARED** (7): `3a8c68611`, `3997c6fb2`, `67313fcbf`, `85ac87a65?`, `849cf29d9?`, `3e0cbae06?`, `cc8028ea2?`
- **TEST** (1): `5f952b742`

### `src/ai/DecisionProvider.h`
control-mode churn 790 / phase-1-2 churn 680; conflict risk: medium (680 lines on phase-1-2); 51 commits

- **RULES-FIX** (4): `855c49737`, `9237b0356?`, `953257486?`, `ef398948d`
- **ENGINE-FIX** (3): `cc8028ea2?`, `d618bc1fd*`, `abf97e4bb?`
- **HOOK-OFF** (12): `d13983d55`, `31ab750c6`, `b9af802e6?`, `9237b0356?`, `002f31262`, `d8158ce23?`, `a3f22159a`, `4bbba7dd3`, `e8dc3a5f1`, `aacd21b2c`, `9f739d761`, `b8d628736`
- **GOLDFISH-PLAY** (18): `a07c8d632`, `ea35f1f04`, `f8aa77406`, `b3c5fd2c4`, `222a2a8d2`, `6a0ad5d3f`, `c2b54da14`, `f856e5fbf`, `d8a9bf509`, `6b6b0c828`, `aacd21b2c`, `234cd3843`, `9f739d761`, `277393aa3`, `81deb8f0b`, `2606e8c10`, `b8d628736`, `906a92223`
- **CARD-DATA** (11): `c86ab0ec1?`, `598962144`, `953257486?`, `fe7d6150d`, `ef398948d`, `3d7b3bf91`, `1455fb656`, `05e063a69`, `abf97e4bb?`, `b3c5fd2c4`, `222a2a8d2`
- **DUEL-ONLY-IN-SHARED** (12): `85ac87a65?`, `849cf29d9?`, `3e0cbae06?`, `8b71a024f?`, `3ac4da4a9?`, `cc8028ea2?`, `7383359d4`, `cf81e9ce2`, `3d63ca55c`, `8a218ef55`, `5b73d8592`, `9aa26dab4`
- **TOOLING** (1): `8f2e3e650`

### `src/ai/Combat.cpp`
control-mode churn 642 / phase-1-2 churn 119; conflict risk: low (119 lines on phase-1-2); 25 commits

- **RULES-FIX** (5): `7d6da7132`, `e1ffe7cd6?`, `8e7b07609`, `e63ad5c74`, `c2f948ec9`
- **ENGINE-FIX** (3): `e7ce54f6c?`, `cc8028ea2?`, `24662a141`
- **HOOK-OFF** (9): `00d34db0f?`, `a64615eb1`, `a3f22159a`, `ad524cf58`, `57bbf1d6d`, `818a42a6e`, `ff8909fe6`, `8410fd38e`, `270508eb2`
- **GOLDFISH-PLAY** (1): `6a0ad5d3f`
- **CARD-DATA** (6): `6db02af08`, `fe7d6150d`, `754b84fab`, `614a1f680`, `818a42a6e`, `8410fd38e`
- **DUEL-ONLY-IN-SHARED** (7): `6e2afd82e`, `e7ce54f6c?`, `7d6da7132`, `6db02af08`, `cc8028ea2?`, `33a6ec7a0`, `5ea8d3e5a`

### `src/ai/Blocking.h`
control-mode churn 445 / phase-1-2 churn 0; conflict risk: none (file untouched on phase-1-2); 17 commits

- **RULES-FIX** (3): `7d6da7132`, `6e7432a02?`, `7fcdb22a8`
- **ENGINE-FIX** (1): `e7ce54f6c?`
- **HOOK-OFF** (3): `8c8587650`, `247e630ad`, `00d34db0f?`
- **CARD-DATA** (3): `3997c6fb2`, `6db02af08`, `247e630ad`
- **DUEL-ONLY-IN-SHARED** (13): `6e2afd82e`, `3a8c68611`, `3997c6fb2`, `e7ce54f6c?`, `67313fcbf`, `457210214`, `bea5fdd9a`, `7d6da7132`, `6db02af08`, `0ac9bc53a`, `462289f85?`, `7fcdb22a8`, `33a6ec7a0`

### `src/ai/TurnSolver.h`
control-mode churn 354 / phase-1-2 churn 633; conflict risk: medium (633 lines on phase-1-2); 36 commits

- **ENGINE-FIX** (7): `a949e2188`, `cc8028ea2?`, `b80221685`, `d8b3aa781?`, `0460f3115`, `24662a141`, `87363a1d4?`
- **HOOK-OFF** (3): `163b15503`, `11069f454`, `508182228`
- **GOLDFISH-PLAY** (19): `dcc2f7581?`, `5f29431af`, `57395ac2d`, `6a0ad5d3f`, `d8a9bf509`, `2e4fc21f1`, `3b2b5d255`, `175ad50f3`, `11069f454`, `ede77e0f6`, `d5d21df30`, `2606e8c10`, `fc5236c13`, `ea2ac3e2d`, `dfcdc2e60`, `a68e9a7a2`, `b3c6c5f2f`, `83fa5ace2`, `5c4acacd6`
- **CARD-DATA** (4): `214a5fb05`, `755b89c77`, `05e063a69`, `b242d572a`
- **DUEL-ONLY-IN-SHARED** (5): `cc8028ea2?`, `e7cd9354d?`, `693047478`, `046c442f3`, `a68e9a7a2`
- **TOOLING** (1): `f529b3eb5`

### `src/ai/DecisionProviders.h`
control-mode churn 319 / phase-1-2 churn 1242; conflict risk: medium (1242 lines on phase-1-2); 14 commits

- **ENGINE-FIX** (1): `cc8028ea2?`
- **HOOK-OFF** (5): `d33990dc2?`, `6b4401eab`, `b9af802e6?`, `247e630ad`, `b130dcc5c`
- **GOLDFISH-PLAY** (6): `3bddeb1c1?`, `93576bb61?`, `7cc3f375b?`, `d33990dc2?`, `a43a4856e`, `81deb8f0b`
- **CARD-DATA** (2): `247e630ad`, `c86ab0ec1?`
- **DUEL-ONLY-IN-SHARED** (2): `849cf29d9?`, `cc8028ea2?`
- **TEST** (1): `5f952b742`

### `src/ai/Dominance.h`
control-mode churn 284 / phase-1-2 churn 169; conflict risk: low (169 lines on phase-1-2); 48 commits

- **RULES-FIX** (3): `0a1a189b0?`, `8e7b07609`, `c2f948ec9`
- **ENGINE-FIX** (5): `cc8028ea2?`, `f29251239`, `0460f3115`, `24662a141`, `7bf913e97`
- **HOOK-OFF** (13): `d3578c677`, `e1f297967`, `0a1a189b0?`, `818a42a6e`, `2d30172f9`, `2e191ee4c`, `8bdcc77af`, `6e6a1dfb4`, `1ca706089`, `8410fd38e`, `aacd21b2c`, `11069f454`, `b8d628736`
- **GOLDFISH-PLAY** (13): `3d7d25d0c`, `e0a33ab86`, `f856e5fbf`, `f3ca91a59`, `aacd21b2c`, `11069f454`, `d5d21df30`, `2606e8c10`, `be3c245cc`, `b8d628736`, `3cc83decf`, `ea2ac3e2d`, `1953f6303`
- **CARD-DATA** (6): `3997c6fb2`, `9bddfffa0`, `6935b68a8`, `818a42a6e`, `c83ce43f4`, `8410fd38e`
- **DUEL-ONLY-IN-SHARED** (8): `3997c6fb2`, `85ac87a65?`, `849cf29d9?`, `3e0cbae06?`, `d86468903?`, `cc8028ea2?`, `693047478`, `046c442f3`
- **TOOLING** (8): `21af5c80c`, `2ec254123`, `05f0b1d9b`, `968860f45`, `5010e4314`, `a3c2f3ea0`, `a8d45e6b9`, `f529b3eb5`

### `src/ai/ManaPayment.cpp`
control-mode churn 281 / phase-1-2 churn 5700; conflict risk: HIGH (5700 lines churned on phase-1-2); 33 commits

- **RULES-FIX** (3): `953257486?`, `8e7b07609`, `c2f948ec9`
- **ENGINE-FIX** (2): `33c07b51c*`, `fe84671bd*`
- **HOOK-OFF** (8): `84e204640`, `002f31262`, `47476d479?`, `2d30172f9`, `ff8909fe6`, `572b30424`, `270508eb2`, `b8d628736`
- **GOLDFISH-PLAY** (15): `a0adadcdd`, `b3c5fd2c4`, `e0a33ab86`, `6a0ad5d3f`, `f3ca91a59`, `2e4fc21f1`, `7539ae4b8`, `ede77e0f6`, `b8d628736`, `2c93f5f42`, `d0c6ce962`, `834c1e60f`, `906a92223`, `dfcdc2e60`, `a68e9a7a2`
- **CARD-DATA** (6): `3997c6fb2`, `26d5552f3`, `953257486?`, `e22cf38bf`, `b3c5fd2c4`, `7539ae4b8`
- **DUEL-ONLY-IN-SHARED** (5): `3997c6fb2`, `849cf29d9?`, `3e0cbae06?`, `3ac4da4a9?`, `a68e9a7a2`

### `src/ai/NcK.h`
control-mode churn 201 / phase-1-2 churn 0; conflict risk: none (file untouched on phase-1-2); 6 commits

- **HOOK-OFF** (2): `797d09969`, `8bdcc77af`
- **GOLDFISH-PLAY** (1): `fc5236c13`
- **DUEL-ONLY-IN-SHARED** (3): `79b517020`, `64eca3393`, `646e1f3ae`

### `src/ai/LandPlay.cpp`
control-mode churn 127 / phase-1-2 churn 142; conflict risk: low (142 lines on phase-1-2); 14 commits

- **RULES-FIX** (2): `953257486?`, `aca9bc14e`
- **ENGINE-FIX** (1): `cc8028ea2?`
- **HOOK-OFF** (3): `d3578c677`, `da3e38796`, `002f31262`
- **GOLDFISH-PLAY** (3): `6a0ad5d3f`, `83fa5ace2`, `9b90a6aad`
- **CARD-DATA** (4): `26d5552f3`, `953257486?`, `e22cf38bf`, `05e063a69`
- **DUEL-ONLY-IN-SHARED** (3): `849cf29d9?`, `3e0cbae06?`, `cc8028ea2?`

### `src/ai/UpkeepWindow.h`
control-mode churn 106 / phase-1-2 churn 0; conflict risk: none (file untouched on phase-1-2); 4 commits

- **RULES-FIX** (1): `202facbcc`
- **GOLDFISH-PLAY** (3): `9bc9412e3`, `2606e8c10`, `9b44ee6c2`

### `src/ai/AIEngine.h`
control-mode churn 93 / phase-1-2 churn 68; conflict risk: low (68 lines on phase-1-2); 15 commits

- **RULES-FIX** (1): `202facbcc`
- **ENGINE-FIX** (2): `fa7e28ae4?`, `25d4a3077*`
- **HOOK-OFF** (7): `73694c1d0`, `84e204640`, `258c17975`, `713c1273f`, `163b15503`, `e030f311b`, `517c257df`
- **GOLDFISH-PLAY** (2): `2606e8c10`, `83fa5ace2`
- **CARD-DATA** (2): `0252db232`, `bb2b0242e`
- **DUEL-ONLY-IN-SHARED** (1): `7652f8f98?`
- **TOOLING** (2): `713c1273f`, `e030f311b`

### `src/ai/RootTrace.h`
control-mode churn 80 / phase-1-2 churn 0; conflict risk: none (file untouched on phase-1-2); 3 commits

- **HOOK-OFF** (3): `af59a7a7d`, `17f856642`, `9ac1a015e`

### `src/ai/HeuristicArm.h`
control-mode churn 64 / phase-1-2 churn 264; conflict risk: low (264 lines on phase-1-2); 7 commits

- **ENGINE-FIX** (3): `cc8028ea2?`, `137eb4d75?`, `39d6c680d*`
- **HOOK-OFF** (4): `4bbba7dd3`, `e8dc3a5f1`, `137eb4d75?`, `9be2ee10b`
- **CARD-DATA** (1): `a726746dc`
- **DUEL-ONLY-IN-SHARED** (1): `cc8028ea2?`

### `src/ai/EngineFlags.h`
control-mode churn 40 / phase-1-2 churn 284; conflict risk: low (284 lines on phase-1-2); 3 commits

- **ENGINE-FIX** (1): `cc8028ea2?`
- **HOOK-OFF** (1): `6e6a1dfb4`
- **GOLDFISH-PLAY** (1): `9b44ee6c2`
- **DUEL-ONLY-IN-SHARED** (1): `cc8028ea2?`

### `src/ai/ManaPayment.h`
control-mode churn 40 / phase-1-2 churn 444; conflict risk: medium (444 lines on phase-1-2); 6 commits

- **RULES-FIX** (1): `953257486?`
- **GOLDFISH-PLAY** (4): `2e4fc21f1`, `ede77e0f6`, `dfcdc2e60`, `a68e9a7a2`
- **CARD-DATA** (1): `953257486?`
- **DUEL-ONLY-IN-SHARED** (2): `3ac4da4a9?`, `a68e9a7a2`

### `src/ai/LandPlay.h`
control-mode churn 26 / phase-1-2 churn 11; conflict risk: low (11 lines on phase-1-2); 2 commits

- **GOLDFISH-PLAY** (1): `83fa5ace2`
- **CARD-DATA** (1): `05e063a69`

### `src/ai/Combat.h`
control-mode churn 15 / phase-1-2 churn 0; conflict risk: none (file untouched on phase-1-2); 3 commits

- **ENGINE-FIX** (1): `e7ce54f6c?`
- **HOOK-OFF** (2): `ad524cf58`, `57bbf1d6d`
- **DUEL-ONLY-IN-SHARED** (1): `e7ce54f6c?`

### `src/ai/ContPinScope.h`
control-mode churn 10 / phase-1-2 churn 7; conflict risk: low (7 lines on phase-1-2); 2 commits

- **GOLDFISH-PLAY** (1): `5c4acacd6`
- **DUEL-ONLY-IN-SHARED** (1): `e7cd9354d?`

### `src/ai/ManaOracle.cpp`
control-mode churn 5 / phase-1-2 churn 1675; conflict risk: medium (1675 lines on phase-1-2); 2 commits

- **RULES-FIX** (1): `15e34bff5*`
- **CARD-DATA** (1): `d78c8c3a4`

### `src/ai/PlanContext.h`
control-mode churn 4 / phase-1-2 churn 12; conflict risk: low (12 lines on phase-1-2); 1 commits

- **ENGINE-FIX** (1): `d618bc1fd*`

### `src/ai/PayRollback.h`
control-mode churn 3 / phase-1-2 churn 250; conflict risk: low (250 lines on phase-1-2); 3 commits

- **GOLDFISH-PLAY** (3): `e0a33ab86`, `6a0ad5d3f`, `d0c6ce962`

### `src/ai/PayLedger.h`
control-mode churn 2 / phase-1-2 churn 200; conflict risk: low (200 lines on phase-1-2); 2 commits

- **GOLDFISH-PLAY** (2): `e0a33ab86`, `6a0ad5d3f`

### `src/analyzer/EquivalenceDiscovery.h`
control-mode churn 20 / phase-1-2 churn 11; conflict risk: low (11 lines on phase-1-2); 1 commits

- **ENGINE-FIX** (1): `2e001c5ad`

### `src/analyzer/EquivalenceDiscovery.cpp`
control-mode churn 2 / phase-1-2 churn 68; conflict risk: low (68 lines on phase-1-2); 2 commits

- **ENGINE-FIX** (2): `abf97e4bb?`, `2e001c5ad`
- **CARD-DATA** (1): `abf97e4bb?`

### `src/cards/data/cards.json`
control-mode churn 7607 / phase-1-2 churn 2596; conflict risk: HIGH (2596 lines churned on phase-1-2); 131 commits

- **RULES-FIX** (14): `4f0d34795?`, `6e7432a02?`, `0679de66c?`, `953257486?`, `ef398948d`, `7fcdb22a8`, `9ec75331f`, `73368b8c3`, `c5f99cd14`, `b919465fb`, `c2f948ec9`, `ea0660df9`, `378916582`, `73c16b347`
- **ENGINE-FIX** (9): `cc8028ea2?`, `0bc745b7f*`, `abf97e4bb?`, `0460f3115`, `3b31de02d`, `cb2a76e3e`, `ccc352f46`, `24662a141`, `fa7e28ae4?`
- **HOOK-OFF** (10): `247e630ad`, `093dc2ca3?`, `3b3105bb0`, `818a42a6e`, `b0cf3bb7f`, `6e6a1dfb4`, `8410fd38e`, `ea0660df9`, `11069f454`, `b8d628736`
- **GOLDFISH-PLAY** (33): `871d41c12?`, `0bc745b7f*`, `b3c5fd2c4`, `222a2a8d2`, `e4493c5b4`, `bbd444f2d`, `7539ae4b8`, `3b2b5d255`, `11069f454`, `ede77e0f6`, `81deb8f0b`, `0c2f8be08`, `2606e8c10`, `b8d628736`, `a83427f54`, `488b4aed7`, `f518d39bf`, `3cc83decf`, `2c93f5f42`, `d0c6ce962`, `75afb8929`, `834c1e60f`, `4df0709a2`, `ea2ac3e2d`, `b1051de7c`, `906a92223`, `af0036ddc`, `307471278`, `dfcdc2e60`, `a68e9a7a2`, `83fa5ace2`, `9b90a6aad`, `1953f6303`
- **CARD-DATA** (83): `3997c6fb2`, `6db02af08`, `247e630ad`, `093dc2ca3?`, `3b3105bb0`, `4f0d34795?`, `0679de66c?`, `acdce2a69`, `a726746dc`, `5be4964ea`, `0252db232`, `c86ab0ec1?`, `598962144`, `214a5fb05`, `26d5552f3`, `4b5e72531`, `953257486?`, `81fdc2598`, `83d144a78`, `93e069323`, `fe7d6150d`, `29e9d664a`, `78ea8c072`, `9bddfffa0`, `7a1dbe320`, `81e09e3ca`, `8ddfa1995`, `80b7de4bb`, `d765fd3a0`, `2bd98aa75`, `6935b68a8`, `81142bffe`, `5313f6ea7`, `755b89c77`, `b50b854be`, `3ef1dc103`, `1f3814132`, `9ae8f067b`, `c0111ec03`, `82499db88`, `0f319c295`, `c18d6279c`, `5a4190f22`, `f353569ae`, `65b3f2941`, `bd41eb8e8`, `e161d2958`, `754b84fab`, `94ab4576d`, `ef398948d`, `3d7b3bf91`, `40050de12`, `00b677d46`, `818a42a6e`, `86f139627`, `d6bedd2d1`, `5f76272bd`, `c83ce43f4`, `926c51bed`, `abf97e4bb?`, `9ec75331f`, `64ac13d3e`, `1db6cefd5`, `b31a4a1e3`, `b3c5fd2c4`, `160fa3690`, `222a2a8d2`, `6d5c2fbdc`, `14387cf88`, `cafd0f0cb`, `ea6d69467`, `7ed864c7a`, `7539ae4b8`, `73368b8c3`, `516c49a77`, `8410fd38e`, `4ca79b5d3`, `de8ae6e03`, `9b621281e`, `5221ba9ba`, `25c7fbc99`, `5732813d0`, `60965577d`
- **DUEL-ONLY-IN-SHARED** (6): `3997c6fb2`, `6db02af08`, `cc8028ea2?`, `7fcdb22a8`, `a68e9a7a2`, `73c16b347`
- **TEST** (5): `f353569ae`, `65b3f2941`, `bd41eb8e8`, `e161d2958`, `861ee3b03`
- **TOOLING** (1): `5221ba9ba`

### `src/cards/data/scryfall_reference.json`
control-mode churn 2191 / phase-1-2 churn 1534; conflict risk: medium (1534 lines on phase-1-2); 86 commits

- **RULES-FIX** (2): `953257486?`, `ef398948d`
- **ENGINE-FIX** (1): `abf97e4bb?`
- **HOOK-OFF** (4): `818a42a6e`, `8410fd38e`, `11069f454`, `b8d628736`
- **GOLDFISH-PLAY** (19): `b3c5fd2c4`, `222a2a8d2`, `7539ae4b8`, `11069f454`, `ede77e0f6`, `81deb8f0b`, `0c2f8be08`, `b8d628736`, `a83427f54`, `488b4aed7`, `f518d39bf`, `3cc83decf`, `2c93f5f42`, `4df0709a2`, `b1051de7c`, `906a92223`, `af0036ddc`, `307471278`, `a68e9a7a2`
- **CARD-DATA** (70): `acdce2a69`, `a726746dc`, `5be4964ea`, `0252db232`, `c86ab0ec1?`, `598962144`, `214a5fb05`, `953257486?`, `81fdc2598`, `83d144a78`, `93e069323`, `fe7d6150d`, `29e9d664a`, `78ea8c072`, `9bddfffa0`, `7a1dbe320`, `81e09e3ca`, `8ddfa1995`, `80b7de4bb`, `d765fd3a0`, `2bd98aa75`, `6935b68a8`, `81142bffe`, `5313f6ea7`, `755b89c77`, `b50b854be`, `3ef1dc103`, `1f3814132`, `9ae8f067b`, `c0111ec03`, `82499db88`, `0f319c295`, `c18d6279c`, `5a4190f22`, `f353569ae`, `65b3f2941`, `bd41eb8e8`, `e161d2958`, `754b84fab`, `94ab4576d`, `ef398948d`, `3d7b3bf91`, `40050de12`, `00b677d46`, `818a42a6e`, `d6bedd2d1`, `5f76272bd`, `c83ce43f4`, `926c51bed`, `abf97e4bb?`, `64ac13d3e`, `1db6cefd5`, `b31a4a1e3`, `b3c5fd2c4`, `160fa3690`, `222a2a8d2`, `6d5c2fbdc`, `14387cf88`, `cafd0f0cb`, `ea6d69467`, `7ed864c7a`, `7539ae4b8`, `516c49a77`, `8410fd38e`, `4ca79b5d3`, `de8ae6e03`, `9b621281e`, `d8f6efa61`, `25c7fbc99`, `5732813d0`
- **DUEL-ONLY-IN-SHARED** (1): `a68e9a7a2`
- **TEST** (4): `f353569ae`, `65b3f2941`, `bd41eb8e8`, `e161d2958`

### `src/cards/CardDatabase.h`
control-mode churn 1388 / phase-1-2 churn 581; conflict risk: medium (581 lines on phase-1-2); 100 commits

- **RULES-FIX** (8): `4f0d34795?`, `6e7432a02?`, `953257486?`, `aca9bc14e`, `ef398948d`, `73368b8c3`, `b919465fb`, `c2f948ec9`
- **ENGINE-FIX** (2): `cc8028ea2?`, `abf97e4bb?`
- **HOOK-OFF** (10): `247e630ad`, `093dc2ca3?`, `5b34307f2?`, `a3f22159a`, `a417f2c3d`, `818a42a6e`, `8410fd38e`, `aacd21b2c`, `11069f454`, `b8d628736`
- **GOLDFISH-PLAY** (33): `5f29431af`, `f8aa77406`, `a0adadcdd`, `b3c5fd2c4`, `57395ac2d`, `222a2a8d2`, `e0a33ab86`, `c2b54da14`, `f856e5fbf`, `f3ca91a59`, `2e4fc21f1`, `aacd21b2c`, `37e2b63f1`, `11069f454`, `ede77e0f6`, `277393aa3`, `81deb8f0b`, `0c2f8be08`, `7036227bc`, `b8d628736`, `a83427f54`, `488b4aed7`, `f518d39bf`, `3cc83decf`, `2c93f5f42`, `d0c6ce962`, `834c1e60f`, `4df0709a2`, `ea2ac3e2d`, `b1051de7c`, `906a92223`, `af0036ddc`, `a68e9a7a2`
- **CARD-DATA** (59): `3997c6fb2`, `6db02af08`, `247e630ad`, `093dc2ca3?`, `4f0d34795?`, `a726746dc`, `5be4964ea`, `0252db232`, `c86ab0ec1?`, `598962144`, `214a5fb05`, `26d5552f3`, `953257486?`, `81fdc2598`, `83d144a78`, `93e069323`, `fe7d6150d`, `29e9d664a`, `7a1dbe320`, `81e09e3ca`, `8ddfa1995`, `80b7de4bb`, `d765fd3a0`, `2bd98aa75`, `6935b68a8`, `81142bffe`, `5313f6ea7`, `755b89c77`, `b50b854be`, `3ef1dc103`, `1f3814132`, `d78c8c3a4`, `82499db88`, `0f319c295`, `c18d6279c`, `5a4190f22`, `e8ceb759c`, `754b84fab`, `94ab4576d`, `6522839ee`, `ef398948d`, `3d7b3bf91`, `0958bfb27`, `cb8d7ef78`, `818a42a6e`, `e22cf38bf`, `5f76272bd`, `c83ce43f4`, `05e063a69`, `abf97e4bb?`, `b242d572a`, `b3c5fd2c4`, `222a2a8d2`, `6d5c2fbdc`, `14387cf88`, `73368b8c3`, `516c49a77`, `8410fd38e`, `9b621281e`
- **DUEL-ONLY-IN-SHARED** (6): `3997c6fb2`, `6db02af08`, `3d1594583?`, `64f0616a3?`, `cc8028ea2?`, `a68e9a7a2`

### `src/cards/CardDatabase.cpp`
control-mode churn 1353 / phase-1-2 churn 548; conflict risk: medium (548 lines on phase-1-2); 105 commits

- **RULES-FIX** (8): `7d6da7132`, `4f0d34795?`, `6e7432a02?`, `953257486?`, `aca9bc14e`, `ef398948d`, `7fcdb22a8`, `73368b8c3`
- **ENGINE-FIX** (4): `cc8028ea2?`, `abf97e4bb?`, `dd287cb28`, `eac315cda`
- **HOOK-OFF** (13): `247e630ad`, `093dc2ca3?`, `2d18c0b38`, `5b34307f2?`, `a3f22159a`, `a417f2c3d`, `3b3105bb0`, `e4291f3eb`, `818a42a6e`, `8410fd38e`, `aacd21b2c`, `11069f454`, `b8d628736`
- **GOLDFISH-PLAY** (33): `5f29431af`, `ea35f1f04`, `f8aa77406`, `a0adadcdd`, `b3c5fd2c4`, `57395ac2d`, `222a2a8d2`, `e0a33ab86`, `c2b54da14`, `f856e5fbf`, `f3ca91a59`, `2e4fc21f1`, `aacd21b2c`, `37e2b63f1`, `11069f454`, `68190146c`, `ede77e0f6`, `277393aa3`, `81deb8f0b`, `0c2f8be08`, `7036227bc`, `b8d628736`, `a83427f54`, `488b4aed7`, `f518d39bf`, `3cc83decf`, `2c93f5f42`, `d0c6ce962`, `834c1e60f`, `4df0709a2`, `906a92223`, `af0036ddc`, `a68e9a7a2`
- **CARD-DATA** (60): `3997c6fb2`, `6db02af08`, `247e630ad`, `093dc2ca3?`, `3b3105bb0`, `4f0d34795?`, `a726746dc`, `5be4964ea`, `0252db232`, `c86ab0ec1?`, `598962144`, `214a5fb05`, `26d5552f3`, `953257486?`, `81fdc2598`, `83d144a78`, `93e069323`, `fe7d6150d`, `29e9d664a`, `7a1dbe320`, `81e09e3ca`, `8ddfa1995`, `80b7de4bb`, `d765fd3a0`, `2bd98aa75`, `6935b68a8`, `81142bffe`, `5313f6ea7`, `755b89c77`, `b50b854be`, `3ef1dc103`, `1f3814132`, `d78c8c3a4`, `82499db88`, `0f319c295`, `c18d6279c`, `5a4190f22`, `e8ceb759c`, `754b84fab`, `94ab4576d`, `6522839ee`, `ef398948d`, `3d7b3bf91`, `0958bfb27`, `cb8d7ef78`, `818a42a6e`, `e22cf38bf`, `5f76272bd`, `c83ce43f4`, `05e063a69`, `abf97e4bb?`, `b242d572a`, `b3c5fd2c4`, `222a2a8d2`, `6d5c2fbdc`, `14387cf88`, `73368b8c3`, `516c49a77`, `8410fd38e`, `9b621281e`
- **DUEL-ONLY-IN-SHARED** (8): `3997c6fb2`, `7d6da7132`, `6db02af08`, `3d1594583?`, `64f0616a3?`, `cc8028ea2?`, `7fcdb22a8`, `a68e9a7a2`

### `src/cards/data/scryfall_divergences.json`
control-mode churn 37 / phase-1-2 churn 12; conflict risk: low (12 lines on phase-1-2); 5 commits

- **CARD-DATA** (5): `3d7b3bf91`, `d6bedd2d1`, `1db6cefd5`, `9b621281e`, `d8f6efa61`

### `src/cards/RevealedHands.h`
control-mode churn 26 / phase-1-2 churn 0; conflict risk: none (file untouched on phase-1-2); 1 commits

- **HOOK-OFF** (1): `3b3105bb0`
- **CARD-DATA** (1): `3b3105bb0`

### `src/cards/LandAbilityClasses.h`
control-mode churn 14 / phase-1-2 churn 14; conflict risk: low (14 lines on phase-1-2); 9 commits

- **RULES-FIX** (1): `953257486?`
- **ENGINE-FIX** (1): `abf97e4bb?`
- **GOLDFISH-PLAY** (2): `277393aa3`, `2bf758f96`
- **CARD-DATA** (6): `26d5552f3`, `953257486?`, `5a4190f22`, `0958bfb27`, `abf97e4bb?`, `6d5c2fbdc`
- **TEST** (1): `bc384f641`

### `src/core/SpellEffects.h`
control-mode churn 19846 / phase-1-2 churn 10424; conflict risk: HIGH (10424 lines churned on phase-1-2); 256 commits

- **RULES-FIX** (38): `855c49737`, `dbc714b3c`, `9237b0356?`, `0a1a189b0?`, `e1ffe7cd6?`, `4f0d34795?`, `6e7432a02?`, `3a956b0a8?`, `61cf99863?`, `5c9ce4728?`, `0679de66c?`, `b4f4350cf?`, `953257486?`, `8b41d2ed3`, `8cbc7f8d7?`, `73ea43c1f`, `3b6473f3c`, `aca9bc14e`, `14d68dd36`, `ef398948d`, `8e7b07609`, `e63ad5c74`, `7fcdb22a8`, `73368b8c3`, `07d19c6c2`, `17ed53f05`, `c5f99cd14`, `b919465fb`, `c2f948ec9`, `ea0660df9`, `dbd00f897?`, `c8b41deb0?`, `d07c2a602`, `15e34bff5*`, `13754e45c`, `202facbcc`, `378916582`, `73c16b347`
- **ENGINE-FIX** (20): `521d2a8ed*`, `cc8028ea2?`, `c57e815e7`, `d618bc1fd*`, `39638cb25?`, `2a44ef2ae`, `a5e15263f`, `33c07b51c*`, `0bc745b7f*`, `abf97e4bb?`, `0460f3115`, `3b31de02d`, `d433c9ee1`, `cb2a76e3e`, `1adf4e2bd`, `ccc352f46`, `24662a141`, `fa7e28ae4?`, `9285a698d`, `f2e19ae78?`
- **HOOK-OFF** (78): `9f3fbcd96`, `d3578c677`, `1bd045350`, `8c8587650`, `57ff42cdd`, `da3e38796`, `d13983d55`, `d2bf0d0c8`, `e1f297967`, `b9af802e6?`, `9237b0356?`, `002f31262`, `093dc2ca3?`, `b6df47aa1`, `a44e01bcc`, `da7ce789a`, `0a1a189b0?`, `4bbaf1f53`, `e68f5f487`, `5b34307f2?`, `1b33bbaed`, `867e4d59c`, `a3f22159a`, `ad524cf58`, `163b15503`, `3c97b7050`, `473983227`, `82c36afe9`, `ef5ccd341`, `da5deee1b`, `70a9307da`, `0c27921b0`, `d9566ebc1`, `e5b90f67c`, `3cb1b8239`, `01ac110d8`, `353cb157f`, `675aac814`, `53046a6e3`, `2c11766be`, `4f4c2815e`, `2cdfab52b`, `96485ae5e`, `e41ce2192`, `2d19e022b`, `9f8974905`, `f747037f9`, `268acd1b2`, `d0de8d739`, `84a94eb4c`, `68e259575`, `5a9b40111`, `b0d80c5e8`, `3a956b0a8?`, `3cdaa7090`, `e030f311b`, `39638cb25?`, `f622e7c88`, `774bfe15f`, `818a42a6e`, `2e191ee4c`, `ff8909fe6`, `572b30424`, `42cfc6e66`, `2dfb2664d`, `b4ac46580`, `fed0a8ff8`, `54596fc40`, `8410fd38e`, `270508eb2`, `ea0660df9`, `dbd00f897?`, `7b467c789`, `aacd21b2c`, `11069f454`, `b8d628736`, `ce1f5a2a1`, `e7d0cbe83`
- **GOLDFISH-PLAY** (64): `624da94f6?`, `a07c8d632`, `0bc745b7f*`, `5f29431af`, `d928c1915`, `be24e65fb`, `76f98f320`, `ea35f1f04`, `b3c5fd2c4`, `3174ee3bf`, `57395ac2d`, `222a2a8d2`, `e0a33ab86`, `ba6b842e8`, `6a0ad5d3f`, `e4493c5b4`, `a9cb0ae30`, `c2b54da14`, `bbd444f2d`, `f856e5fbf`, `d8a9bf509`, `6b6b0c828`, `fbaa21600`, `2e4fc21f1`, `aacd21b2c`, `7667afcd1`, `29f69d161`, `0e48a0641`, `39bb40e17`, `3b2b5d255`, `37e2b63f1`, `175ad50f3`, `11069f454`, `68190146c`, `ede77e0f6`, `277393aa3`, `81deb8f0b`, `9c3d5be87`, `e60b0fedf`, `d5d21df30`, `0c2f8be08`, `2606e8c10`, `b8d628736`, `a83427f54`, `488b4aed7`, `f518d39bf`, `3cc83decf`, `2c93f5f42`, `d0c6ce962`, `834c1e60f`, `4df0709a2`, `ea2ac3e2d`, `b1051de7c`, `906a92223`, `af0036ddc`, `ae586afd5`, `307471278`, `dfcdc2e60`, `a68e9a7a2`, `9b90a6aad`, `58d3edd38`, `5c4acacd6`, `1953f6303`, `333174a7c`
- **CARD-DATA** (52): `3997c6fb2`, `093dc2ca3?`, `4f0d34795?`, `0679de66c?`, `a726746dc`, `5be4964ea`, `0252db232`, `c86ab0ec1?`, `598962144`, `214a5fb05`, `26d5552f3`, `953257486?`, `81fdc2598`, `83d144a78`, `93e069323`, `29e9d664a`, `78ea8c072`, `9bddfffa0`, `7a1dbe320`, `81e09e3ca`, `8ddfa1995`, `80b7de4bb`, `d765fd3a0`, `2bd98aa75`, `6935b68a8`, `81142bffe`, `5313f6ea7`, `b50b854be`, `3ef1dc103`, `d78c8c3a4`, `82499db88`, `0f319c295`, `e8ceb759c`, `754b84fab`, `94ab4576d`, `6522839ee`, `ef398948d`, `3d7b3bf91`, `0958bfb27`, `614a1f680`, `cb8d7ef78`, `818a42a6e`, `e22cf38bf`, `c83ce43f4`, `05e063a69`, `0fa7050e3`, `abf97e4bb?`, `b242d572a`, `b3c5fd2c4`, `222a2a8d2`, `73368b8c3`, `8410fd38e`
- **DUEL-ONLY-IN-SHARED** (26): `3997c6fb2`, `85ac87a65?`, `849cf29d9?`, `3e0cbae06?`, `7f74373e5?`, `8b71a024f?`, `3d1594583?`, `d86468903?`, `64f0616a3?`, `7652f8f98?`, `3ac4da4a9?`, `624da94f6?`, `cc8028ea2?`, `7383359d4`, `10514588a`, `cf81e9ce2`, `3d63ca55c`, `ce6ccda9a`, `de511f004`, `bb0116d26`, `e7cd9354d?`, `8762148e0?`, `4d66d3311`, `7fcdb22a8`, `a68e9a7a2`, `73c16b347`
- **TEST** (3): `f622e7c88`, `563613960`, `84d051e27`
- **TOOLING** (4): `e030f311b`, `d4c77423a`, `f3bfff606`, `6b1a2b769`

### `src/core/GameEngine.cpp`
control-mode churn 1519 / phase-1-2 churn 943; conflict risk: medium (943 lines on phase-1-2); 104 commits

- **RULES-FIX** (9): `0a1a189b0?`, `e1ffe7cd6?`, `6e7432a02?`, `3a956b0a8?`, `8e7b07609`, `c2f948ec9`, `dbd00f897?`, `202facbcc`, `17b9f97ca`
- **ENGINE-FIX** (4): `cc8028ea2?`, `24662a141`, `fa7e28ae4?`, `25d4a3077*`
- **HOOK-OFF** (63): `73694c1d0`, `84e204640`, `c833f5e22`, `ed0aeee20`, `9f3fbcd96`, `d3578c677`, `e3ffbf092?`, `c11c2a172?`, `e1f297967`, `002f31262`, `093dc2ca3?`, `9ff6108d6`, `0a1a189b0?`, `5b34307f2?`, `00d34db0f?`, `a64615eb1`, `47476d479?`, `a3f22159a`, `ad524cf58`, `163b15503`, `3c97b7050`, `82c36afe9`, `ef5ccd341`, `da5deee1b`, `70a9307da`, `0c27921b0`, `d9566ebc1`, `e5b90f67c`, `3cb1b8239`, `01ac110d8`, `353cb157f`, `675aac814`, `53046a6e3`, `2c11766be`, `4f4c2815e`, `2cdfab52b`, `96485ae5e`, `de69ad5df`, `e41ce2192`, `1608e661d`, `2d19e022b`, `9f8974905`, `f747037f9`, `268acd1b2`, `d0de8d739`, `84a94eb4c`, `44adbc6fe`, `57bbf1d6d`, `3a956b0a8?`, `3cdaa7090`, `e030f311b`, `e82b1508d`, `818a42a6e`, `2e191ee4c`, `572b30424`, `f47a59a2e`, `9c73fc2ad`, `fed0a8ff8`, `8410fd38e`, `dbd00f897?`, `aacd21b2c`, `11069f454`, `b8d628736`
- **GOLDFISH-PLAY** (18): `5f29431af`, `be24e65fb`, `222a2a8d2`, `e0a33ab86`, `e4493c5b4`, `c2b54da14`, `f3ca91a59`, `aacd21b2c`, `11069f454`, `9c3d5be87`, `9bc9412e3`, `2606e8c10`, `9b44ee6c2`, `b8d628736`, `a83427f54`, `3cc83decf`, `ea2ac3e2d`, `1953f6303`
- **CARD-DATA** (12): `3997c6fb2`, `093dc2ca3?`, `c86ab0ec1?`, `83d144a78`, `d765fd3a0`, `1f3814132`, `0f319c295`, `818a42a6e`, `c83ce43f4`, `05e063a69`, `222a2a8d2`, `8410fd38e`
- **DUEL-ONLY-IN-SHARED** (10): `3997c6fb2`, `67313fcbf`, `462289f85?`, `849cf29d9?`, `3e0cbae06?`, `3d1594583?`, `64f0616a3?`, `7652f8f98?`, `cc8028ea2?`, `046c442f3`
- **TOOLING** (1): `e030f311b`

### `src/core/SpellEffects.cpp`
control-mode churn 859 / phase-1-2 churn 1114; conflict risk: medium (1114 lines on phase-1-2); 19 commits

- **RULES-FIX** (3): `855c49737`, `953257486?`, `13754e45c`
- **HOOK-OFF** (8): `797d09969`, `ad524cf58`, `70a9307da`, `0c27921b0`, `d9566ebc1`, `e5b90f67c`, `01ac110d8`, `ff8909fe6`
- **GOLDFISH-PLAY** (4): `046140c98`, `0e48a0641`, `d0c6ce962`, `834c1e60f`
- **CARD-DATA** (4): `5be4964ea`, `214a5fb05`, `953257486?`, `7a1dbe320`
- **DUEL-ONLY-IN-SHARED** (1): `7652f8f98?`

### `src/core/ModalSpell.h`
control-mode churn 621 / phase-1-2 churn 0; conflict risk: none (file untouched on phase-1-2); 5 commits

- **RULES-FIX** (1): `73c16b347`
- **ENGINE-FIX** (1): `cb2a76e3e`
- **HOOK-OFF** (1): `9f739d761`
- **GOLDFISH-PLAY** (2): `be24e65fb`, `9f739d761`
- **CARD-DATA** (1): `b242d572a`
- **DUEL-ONLY-IN-SHARED** (1): `73c16b347`

### `src/core/GameState.h`
control-mode churn 593 / phase-1-2 churn 455; conflict risk: medium (455 lines on phase-1-2); 53 commits

- **RULES-FIX** (2): `0a1a189b0?`, `73c16b347`
- **ENGINE-FIX** (6): `cc8028ea2?`, `f29251239`, `0460f3115`, `24662a141`, `fa7e28ae4?`, `7bf913e97`
- **HOOK-OFF** (19): `84e204640`, `d3578c677`, `8c8587650`, `57ff42cdd`, `d2bf0d0c8`, `e1f297967`, `8c1e702c4`, `0a1a189b0?`, `47476d479?`, `29f08f679`, `818a42a6e`, `2e191ee4c`, `572b30424`, `8bdcc77af`, `5e54a18af`, `9c73fc2ad`, `aacd21b2c`, `11069f454`, `b8d628736`
- **GOLDFISH-PLAY** (19): `3d7d25d0c`, `5f29431af`, `be24e65fb`, `3174ee3bf`, `222a2a8d2`, `e0a33ab86`, `6a0ad5d3f`, `f856e5fbf`, `2e4fc21f1`, `aacd21b2c`, `11069f454`, `ede77e0f6`, `81deb8f0b`, `2606e8c10`, `b8d628736`, `3cc83decf`, `a4cfd37b2`, `ea2ac3e2d`, `1953f6303`
- **CARD-DATA** (6): `214a5fb05`, `fe7d6150d`, `818a42a6e`, `05e063a69`, `b242d572a`, `222a2a8d2`
- **DUEL-ONLY-IN-SHARED** (8): `6e2afd82e`, `3a8c68611`, `85ac87a65?`, `d86468903?`, `3ac4da4a9?`, `cc8028ea2?`, `046c442f3`, `73c16b347`
- **TOOLING** (1): `05f0b1d9b`

### `src/core/EffectHandler.cpp`
control-mode churn 497 / phase-1-2 churn 919; conflict risk: medium (919 lines on phase-1-2); 53 commits

- **RULES-FIX** (6): `855c49737`, `9237b0356?`, `73ea43c1f`, `3b6473f3c`, `ea0660df9`, `c8b41deb0?`
- **ENGINE-FIX** (4): `cc8028ea2?`, `39d6c680d*`, `ea5c21fb1`, `3b31de02d`
- **HOOK-OFF** (8): `9237b0356?`, `e4291f3eb`, `818a42a6e`, `ff8909fe6`, `572b30424`, `ea0660df9`, `9f739d761`, `11069f454`
- **GOLDFISH-PLAY** (17): `5f29431af`, `be24e65fb`, `ea35f1f04`, `f8aa77406`, `3174ee3bf`, `222a2a8d2`, `f856e5fbf`, `2e4fc21f1`, `7667afcd1`, `9850ec1aa`, `29f69d161`, `9f739d761`, `39bb40e17`, `37e2b63f1`, `11069f454`, `ede77e0f6`, `ae586afd5`
- **CARD-DATA** (21): `3997c6fb2`, `a726746dc`, `0252db232`, `214a5fb05`, `8ddfa1995`, `80b7de4bb`, `d765fd3a0`, `6935b68a8`, `5313f6ea7`, `755b89c77`, `b50b854be`, `3ef1dc103`, `1f3814132`, `d78c8c3a4`, `3d7b3bf91`, `cb8d7ef78`, `818a42a6e`, `1455fb656`, `c83ce43f4`, `b242d572a`, `222a2a8d2`
- **DUEL-ONLY-IN-SHARED** (5): `3997c6fb2`, `cc8028ea2?`, `10514588a`, `de511f004`, `8762148e0?`

### `src/core/OpponentDiscard.h`
control-mode churn 487 / phase-1-2 churn 0; conflict risk: none (file untouched on phase-1-2); 2 commits

- **CARD-DATA** (1): `1455fb656`
- **TEST** (1): `7be952fbc`

### `src/core/OpponentChoice.h`
control-mode churn 393 / phase-1-2 churn 0; conflict risk: none (file untouched on phase-1-2); 1 commits

- **GOLDFISH-PLAY** (1): `f8aa77406`

### `src/core/Permanent.h`
control-mode churn 306 / phase-1-2 churn 96; conflict risk: low (96 lines on phase-1-2); 24 commits

- **RULES-FIX** (2): `8e7b07609`, `c2f948ec9`
- **ENGINE-FIX** (1): `abf97e4bb?`
- **HOOK-OFF** (3): `8410fd38e`, `270508eb2`, `11069f454`
- **GOLDFISH-PLAY** (10): `b3c5fd2c4`, `3174ee3bf`, `222a2a8d2`, `e0a33ab86`, `ba6b842e8`, `f3ca91a59`, `6b6b0c828`, `0e48a0641`, `11069f454`, `277393aa3`
- **CARD-DATA** (10): `3997c6fb2`, `26d5552f3`, `e8ceb759c`, `0958bfb27`, `e22cf38bf`, `c83ce43f4`, `abf97e4bb?`, `b3c5fd2c4`, `222a2a8d2`, `8410fd38e`
- **DUEL-ONLY-IN-SHARED** (3): `3997c6fb2`, `849cf29d9?`, `3e0cbae06?`
- **TOOLING** (1): `968860f45`

### `src/core/Ward.h`
control-mode churn 235 / phase-1-2 churn 0; conflict risk: none (file untouched on phase-1-2); 2 commits

- **RULES-FIX** (2): `73368b8c3`, `17ed53f05`
- **CARD-DATA** (1): `73368b8c3`

### `src/core/GameLogger.cpp`
control-mode churn 218 / phase-1-2 churn 63; conflict risk: low (63 lines on phase-1-2); 4 commits

- **HOOK-OFF** (1): `1b33bbaed`
- **GOLDFISH-PLAY** (1): `6a0ad5d3f`
- **CARD-DATA** (1): `05e063a69`
- **TOOLING** (1): `e2aa9a9af`

### `src/core/HeuristicDefaults.h`
control-mode churn 168 / phase-1-2 churn 168; conflict risk: low (168 lines on phase-1-2); 1 commits

- **ENGINE-FIX** (1): `9acae530b`

### `src/core/LandSearch.h`
control-mode churn 147 / phase-1-2 churn 234; conflict risk: low (234 lines on phase-1-2); 7 commits

- **RULES-FIX** (1): `17ed53f05`
- **ENGINE-FIX** (1): `cc8028ea2?`
- **HOOK-OFF** (5): `002f31262`, `163b15503`, `2cdfab52b`, `ff8909fe6`, `fed0a8ff8`
- **DUEL-ONLY-IN-SHARED** (1): `cc8028ea2?`

### `src/core/ModalPlan.h`
control-mode churn 139 / phase-1-2 churn 0; conflict risk: none (file untouched on phase-1-2); 2 commits

- **HOOK-OFF** (1): `9f739d761`
- **GOLDFISH-PLAY** (1): `9f739d761`
- **CARD-DATA** (1): `b242d572a`

### `src/core/CastLock.h`
control-mode churn 117 / phase-1-2 churn 0; conflict risk: none (file untouched on phase-1-2); 2 commits

- **HOOK-OFF** (2): `818a42a6e`, `2d30172f9`
- **CARD-DATA** (1): `818a42a6e`

### `src/core/HandEntry.h`
control-mode churn 112 / phase-1-2 churn 18; conflict risk: low (18 lines on phase-1-2); 5 commits

- **ENGINE-FIX** (1): `cc8028ea2?`
- **HOOK-OFF** (2): `797d09969`, `aacd21b2c`
- **GOLDFISH-PLAY** (1): `aacd21b2c`
- **CARD-DATA** (2): `9bddfffa0`, `c18d6279c`
- **DUEL-ONLY-IN-SHARED** (1): `cc8028ea2?`

### `src/core/RevelationPackages.h`
control-mode churn 108 / phase-1-2 churn 1; conflict risk: low (1 lines on phase-1-2); 4 commits

- **GOLDFISH-PLAY** (2): `f8aa77406`, `4df0709a2`
- **CARD-DATA** (2): `3d7b3bf91`, `cb8d7ef78`

### `src/core/Splice.h`
control-mode churn 93 / phase-1-2 churn 0; conflict risk: none (file untouched on phase-1-2); 1 commits

- **GOLDFISH-PLAY** (1): `2e4fc21f1`

### `src/core/DamageEvents.h`
control-mode churn 90 / phase-1-2 churn 196; conflict risk: low (196 lines on phase-1-2); 6 commits

- **ENGINE-FIX** (1): `2257c9f97`
- **HOOK-OFF** (3): `ff8909fe6`, `572b30424`, `42cfc6e66`
- **CARD-DATA** (1): `5a4190f22`
- **DUEL-ONLY-IN-SHARED** (1): `d86468903?`

### `src/core/Library.h`
control-mode churn 86 / phase-1-2 churn 126; conflict risk: low (126 lines on phase-1-2); 3 commits

- **ENGINE-FIX** (1): `cc8028ea2?`
- **HOOK-OFF** (1): `867e4d59c`
- **DUEL-ONLY-IN-SHARED** (2): `7652f8f98?`, `cc8028ea2?`

### `src/core/GameLogger.h`
control-mode churn 74 / phase-1-2 churn 91; conflict risk: low (91 lines on phase-1-2); 6 commits

- **ENGINE-FIX** (1): `f2e19ae78?`
- **HOOK-OFF** (1): `1b33bbaed`
- **GOLDFISH-PLAY** (1): `6a0ad5d3f`
- **CARD-DATA** (1): `05e063a69`
- **DUEL-ONLY-IN-SHARED** (1): `7652f8f98?`
- **TOOLING** (1): `e2aa9a9af`

### `src/core/DamageReflection.h`
control-mode churn 67 / phase-1-2 churn 31; conflict risk: low (31 lines on phase-1-2); 7 commits

- **RULES-FIX** (2): `855c49737`, `8e7b07609`
- **ENGINE-FIX** (2): `cc8028ea2?`, `137eb4d75?`
- **HOOK-OFF** (2): `137eb4d75?`, `ff8909fe6`
- **GOLDFISH-PLAY** (1): `7667afcd1`
- **CARD-DATA** (1): `fe7d6150d`
- **DUEL-ONLY-IN-SHARED** (1): `cc8028ea2?`

### `src/core/Card.h`
control-mode churn 60 / phase-1-2 churn 29; conflict risk: low (29 lines on phase-1-2); 6 commits

- **RULES-FIX** (3): `7d6da7132`, `7fcdb22a8`, `17ed53f05`
- **ENGINE-FIX** (1): `cc8028ea2?`
- **HOOK-OFF** (1): `797d09969`
- **GOLDFISH-PLAY** (1): `e0a33ab86`
- **DUEL-ONLY-IN-SHARED** (3): `7d6da7132`, `cc8028ea2?`, `7fcdb22a8`

### `src/core/DrawCap.h`
control-mode churn 60 / phase-1-2 churn 0; conflict risk: none (file untouched on phase-1-2); 3 commits

- **HOOK-OFF** (1): `aacd21b2c`
- **GOLDFISH-PLAY** (1): `aacd21b2c`
- **CARD-DATA** (2): `9bddfffa0`, `7a1dbe320`

### `src/core/Player.h`
control-mode churn 49 / phase-1-2 churn 20; conflict risk: low (20 lines on phase-1-2); 5 commits

- **HOOK-OFF** (3): `1ca706089`, `11069f454`, `b8d628736`
- **GOLDFISH-PLAY** (2): `11069f454`, `b8d628736`
- **CARD-DATA** (2): `9bddfffa0`, `6935b68a8`

### `src/core/FlashGrant.h`
control-mode churn 48 / phase-1-2 churn 0; conflict risk: none (file untouched on phase-1-2); 1 commits

- **CARD-DATA** (1): `516c49a77`

### `src/core/GameEngine.h`
control-mode churn 40 / phase-1-2 churn 60; conflict risk: low (60 lines on phase-1-2); 6 commits

- **RULES-FIX** (1): `202facbcc`
- **HOOK-OFF** (2): `5b34307f2?`, `00d34db0f?`
- **GOLDFISH-PLAY** (2): `9bc9412e3`, `2606e8c10`
- **DUEL-ONLY-IN-SHARED** (1): `462289f85?`

### `src/core/Uncounterable.h`
control-mode churn 35 / phase-1-2 churn 0; conflict risk: none (file untouched on phase-1-2); 3 commits

- **HOOK-OFF** (1): `11069f454`
- **GOLDFISH-PLAY** (3): `175ad50f3`, `11069f454`, `58d3edd38`

### `src/core/OwnRound.h`
control-mode churn 16 / phase-1-2 churn 0; conflict risk: none (file untouched on phase-1-2); 1 commits

- **HOOK-OFF** (1): `ed0aeee20`

### `src/core/EffectHandler.h`
control-mode churn 15 / phase-1-2 churn 12; conflict risk: low (12 lines on phase-1-2); 3 commits

- **ENGINE-FIX** (1): `ea5c21fb1`
- **GOLDFISH-PLAY** (2): `be24e65fb`, `3174ee3bf`

### `src/core/GameSetup.h`
control-mode churn 9 / phase-1-2 churn 7; conflict risk: low (7 lines on phase-1-2); 1 commits

- **HOOK-OFF** (1): `4bbba7dd3`

### `src/core/MadnessTypes.h`
control-mode churn 5 / phase-1-2 churn 0; conflict risk: none (file untouched on phase-1-2); 1 commits

- **GOLDFISH-PLAY** (1): `d8a9bf509`

### `src/core/FreeTurns.h`
control-mode churn 4 / phase-1-2 churn 0; conflict risk: none (file untouched on phase-1-2); 1 commits

- **GOLDFISH-PLAY** (1): `3d7d25d0c`

### `src/core/OpponentDeck.h`
control-mode churn 4 / phase-1-2 churn 81; conflict risk: low (81 lines on phase-1-2); 2 commits

- **HOOK-OFF** (1): `aacd21b2c`
- **GOLDFISH-PLAY** (1): `aacd21b2c`
- **CARD-DATA** (1): `9bddfffa0`

### `src/main.cpp`
control-mode churn 1296 / phase-1-2 churn 1647; conflict risk: medium (1647 lines on phase-1-2); 56 commits

- **RULES-FIX** (2): `855c49737`, `ea0660df9`
- **ENGINE-FIX** (4): `9acae530b`, `cf574fbe4`, `cc8028ea2?`, `abf97e4bb?`
- **HOOK-OFF** (11): `1b33bbaed`, `690ba9437`, `ee8a62c20?`, `996c38fa1`, `713c1273f`, `3b3105bb0`, `3bb949f9c`, `e030f311b`, `774bfe15f`, `ea0660df9`, `508182228`
- **GOLDFISH-PLAY** (13): `222a2a8d2`, `ba6b842e8`, `6a0ad5d3f`, `e4493c5b4`, `c2b54da14`, `7539ae4b8`, `3b2b5d255`, `175ad50f3`, `4ef15a65f`, `fc5236c13`, `4df0709a2`, `dfcdc2e60`, `a68e9a7a2`
- **CARD-DATA** (24): `3997c6fb2`, `3b3105bb0`, `5be4964ea`, `0252db232`, `c86ab0ec1?`, `598962144`, `26d5552f3`, `fe7d6150d`, `81e09e3ca`, `6935b68a8`, `b50b854be`, `3ef1dc103`, `d78c8c3a4`, `c0111ec03`, `e8ceb759c`, `3d7b3bf91`, `0958bfb27`, `cb8d7ef78`, `e22cf38bf`, `bb2b0242e`, `abf97e4bb?`, `b242d572a`, `222a2a8d2`, `7539ae4b8`
- **DUEL-ONLY-IN-SHARED** (5): `3997c6fb2`, `7652f8f98?`, `cc8028ea2?`, `7383359d4`, `a68e9a7a2`
- **TOOLING** (7): `d92694f00`, `713c1273f`, `e030f311b`, `9051df620`, `c2afcf687`, `89e6f12da`, `f529b3eb5`

### `src/runner/BatchRunner.cpp`
control-mode churn 809 / phase-1-2 churn 76; conflict risk: low (76 lines on phase-1-2); 48 commits

- **ENGINE-FIX** (2): `e7ce54f6c?`, `cc8028ea2?`
- **HOOK-OFF** (36): `73694c1d0`, `84e204640`, `9f3fbcd96`, `258c17975`, `dfd4db5c7?`, `e3ffbf092?`, `57ff42cdd`, `da3e38796`, `e006e3a5f`, `c11c2a172?`, `d835eede5?`, `d13983d55`, `d33990dc2?`, `31ab750c6`, `002f31262`, `d8158ce23?`, `b130dcc5c`, `a19224af1`, `66a689805`, `70a5ecf9b`, `aceca151b`, `54960d6aa`, `f3203b767`, `ee8a62c20?`, `c809e0258?`, `f55873e79`, `7201f1347`, `62439a172?`, `797d09969`, `38ab958ba`, `996c38fa1`, `3b3105bb0`, `6817272e6`, `f8da8c3c8`, `4bbba7dd3`, `f0b0a421e`
- **GOLDFISH-PLAY** (1): `d33990dc2?`
- **CARD-DATA** (1): `3b3105bb0`
- **DUEL-ONLY-IN-SHARED** (10): `6e2afd82e`, `3a8c68611`, `e7ce54f6c?`, `67313fcbf`, `462289f85?`, `849cf29d9?`, `3e0cbae06?`, `7f74373e5?`, `7652f8f98?`, `cc8028ea2?`
- **TOOLING** (2): `17d06fb48`, `2fb1076b4`

### `src/runner/GoldFishRunner.cpp`
control-mode churn 227 / phase-1-2 churn 384; conflict risk: medium (384 lines on phase-1-2); 36 commits

- **ENGINE-FIX** (3): `f29251239`, `820421dc6`, `7bf913e97`
- **HOOK-OFF** (4): `8c8587650`, `4bbba7dd3`, `aacd21b2c`, `9f739d761`
- **GOLDFISH-PLAY** (16): `3d7d25d0c`, `5f29431af`, `a0adadcdd`, `222a2a8d2`, `e0a33ab86`, `6a0ad5d3f`, `c2b54da14`, `bbd444f2d`, `f856e5fbf`, `aacd21b2c`, `9f739d761`, `ede77e0f6`, `a83427f54`, `3cc83decf`, `4df0709a2`, `ea2ac3e2d`
- **CARD-DATA** (16): `c86ab0ec1?`, `598962144`, `214a5fb05`, `93e069323`, `fe7d6150d`, `78ea8c072`, `9bddfffa0`, `7a1dbe320`, `82499db88`, `3d7b3bf91`, `0958bfb27`, `cb8d7ef78`, `e22cf38bf`, `05e063a69`, `b242d572a`, `222a2a8d2`

### `src/runner/BatchRunner.h`
control-mode churn 11 / phase-1-2 churn 6; conflict risk: low (6 lines on phase-1-2); 2 commits

- **HOOK-OFF** (2): `ee8a62c20?`, `3b3105bb0`
- **CARD-DATA** (1): `3b3105bb0`

### `src/runner/GoldFishRunner.h`
control-mode churn 2 / phase-1-2 churn 7; conflict risk: low (7 lines on phase-1-2); 1 commits

- **ENGINE-FIX** (1): `820421dc6`

### `tools/play/index.html`
control-mode churn 430 / phase-1-2 churn 874; conflict risk: medium (874 lines on phase-1-2); 13 commits

- **RULES-FIX** (1): `ea0660df9`
- **ENGINE-FIX** (1): `cc8028ea2?`
- **HOOK-OFF** (1): `ea0660df9`
- **GOLDFISH-PLAY** (2): `6a0ad5d3f`, `fc5236c13`
- **CARD-DATA** (1): `b31a4a1e3`
- **DUEL-ONLY-IN-SHARED** (2): `cc8028ea2?`, `4d66d3311`
- **TOOLING** (7): `abc3fe9ed`, `bd98fbaf4`, `382556602`, `4ec586fa8`, `e7c01f8c5`, `b20d17c17`, `c2afcf687`

### `tools/play/server.js`
control-mode churn 370 / phase-1-2 churn 206; conflict risk: low (206 lines on phase-1-2); 4 commits

- **ENGINE-FIX** (1): `cc8028ea2?`
- **DUEL-ONLY-IN-SHARED** (1): `cc8028ea2?`
- **TOOLING** (3): `abc3fe9ed`, `08331b5df`, `e2aa9a9af`

### `tools/play/DECISIONS.md`
control-mode churn 127 / phase-1-2 churn 128; conflict risk: low (128 lines on phase-1-2); 24 commits

- **RULES-FIX** (1): `17ed53f05`
- **HOOK-OFF** (2): `6e6a1dfb4`, `8410fd38e`
- **GOLDFISH-PLAY** (7): `222a2a8d2`, `6a0ad5d3f`, `bbd444f2d`, `7539ae4b8`, `3b2b5d255`, `81deb8f0b`, `fc5236c13`
- **CARD-DATA** (8): `5be4964ea`, `598962144`, `b31a4a1e3`, `222a2a8d2`, `cafd0f0cb`, `7539ae4b8`, `8410fd38e`, `4ca79b5d3`
- **TEST** (1): `66b7ba26f`
- **TOOLING** (8): `c98c927db`, `382556602`, `4ec586fa8`, `173ceefba`, `886e0d99f`, `e7c01f8c5`, `b20d17c17`, `c2afcf687`

### `tools/replay/README.md`
control-mode churn 81 / phase-1-2 churn 0; conflict risk: none (file untouched on phase-1-2); 7 commits

- **HOOK-OFF** (1): `17f856642`
- **TOOLING** (6): `482bc01af`, `03a579179`, `3163e8152`, `a2b7d5401`, `6a6ae6473`, `e6ef20b6d`

### `tools/play/linebuild.js`
control-mode churn 42 / phase-1-2 churn 300; conflict risk: medium (300 lines on phase-1-2); 3 commits

- **CARD-DATA** (2): `5be4964ea`, `b31a4a1e3`
- **TOOLING** (1): `382556602`

### `tools/lib/deck_modes.js`
control-mode churn 8 / phase-1-2 churn 0; conflict risk: none (file untouched on phase-1-2); 1 commits

- **HOOK-OFF** (1): `9f3fbcd96`

## Appendix B: every classified commit (branch order, `git log --reverse 1c5ab04be..origin/wip/ctl-int9`)

| # | commit | date | tag | goldfish | note |
|---|---|---|---|---|---|
| 1 | `73694c1d0` | 2026-11-26 | HOOK-OFF | identical | Prototype ctrl_inject batch field (control-effect schedule on the goldfisher); inert unless job has ctrl_inject; hook-off GT matched. Superseded by 84e204640 |
| 2 | `84e204640` | 2026-11-27 | HOOK-OFF | identical | ControlInject feature: GameEngine hooks + ManaPayment CtrlInjectSpellTax (0 when ctrl_tax_* 0); job field ctrl_inject absent=off; smoke 9/9 play-changed 0 |
| 3 | `c833f5e22` | 2026-11-27 | HOOK-OFF | identical | Spawn block moved into MaterializeOpponentSpawns (byte-identical) so a ctrl skip round still spawns; skip path only runs with ctrl_inject; smoke play-changed 0 |
| 4 | `ed0aeee20` | 2026-11-28 | HOOK-OFF | identical | OwnRound=turn_number-ctrl_skipped_turns at ~30 provider/TurnSolver clocks; skipped 0 without ctrl_inject; smoke 255/255 play-changed 0, 560/560 digests |
| 5 | `9f3fbcd96` | 2026-11-28 | HOOK-OFF | identical | ctrl_log_cards job field: read-only [ctrl-sched] card-event log, real game only; absent field = nothing armed; deck_modes.js control_score reader |
| 6 | `d3578c677` | 2026-11-29 | HOOK-OFF | identical | ctrl_inject kinds wave/zero_toughness/at=combat; GameState ctrl_zt; LandPlay CtrlZtKillsLandDef false at ctrl_zt 0; "all inert without ctrl_inject" |
| 7 | `d3f72caa1` | 2026-11-29 | TOOLING | n/a | [discard_trace] block built in ostringstream + one fwrite (no cross-game interleave) so analyze_deck evidence runs multithreaded; log only |
| 8 | `3bddeb1c1` | 2026-11-29 | GOLDFISH-PLAY | unknown | USER provider prune: EnchantedEveningProvider FoV never targets own permanents (restrict only, idle pass kept); EE-scoped, EE goldfish-disabled |
| 9 | `93576bb61` | 2026-11-29 | GOLDFISH-PLAY | unknown | EE Calming Verse: no-op cast fold + SWEEP-SELF withdrawn when we control an enchantment (provider rule, EE only); WIP unbuilt. Superseded by 7cc3f375b |
| 10 | `7cc3f375b` | 2026-11-29 | GOLDFISH-PLAY | unknown | USER rule: EE Calming Verse SWEEP-SELF never offered outside human play (provider rule, EE only); WIP unbuilt |
| 11 | `6e2afd82e` | 2026-12-02 | DUEL-ONLY-IN-SHARED | identical | New ai/Blocking.{h,cpp} (evasion, CR 510.1c division, trample, deathtouch) + Combat.cpp blocked-damage split; gated GameState::ctrl_block (0 default) |
| 12 | `3a8c68611` | 2026-12-02 | DUEL-ONLY-IN-SHARED | identical | ctrlblock RulePlan/EnumerateDeclarations/block pin in Blocking.cpp; HoldBackAttacker in DecisionProvider::AttackWith; gated ctrl_block/ctrl_attack |
| 13 | `3997c6fb2` | 2026-12-02 | DUEL-ONLY-IN-SHARED+CARD-DATA | identical | ctrlblock::EvasionOf; 44 EXISTING cards get blocking-only params (IsBlockingOnlyParamKey keeps folds inert); smoke+regression play-changed 0 |
| 14 | `e7ce54f6c` | 2026-12-02 | DUEL-ONLY-IN-SHARED+ENGINE-FIX | unknown | Block enum only for pinned/enum ctrl jobs; shared FbProbeCombat now re-finds attackers after damage (stale-index segfault); no-op unless a permanent leaves |
| 15 | `1bd045350` | 2026-12-02 | HOOK-OFF | identical | Merfolk Turns Passage/Sovereign prunes, Wolf Run fold, GrantTempEvasion gated on CtrlDefenderBlocks not ctrl_block!=0; ctrl_block 0 unchanged |
| 16 | `8c8587650` | 2026-12-02 | HOOK-OFF | identical | Sound fold BlockerPossibleThisTurn under a blocking policy; GameState::deck_may_gift_creature stamped in GoldFishRunner, read only under blocking |
| 17 | `67313fcbf` | 2026-12-02 | DUEL-ONLY-IN-SHARED | identical | Hold-back CLOCK rule, trade value, attack pin in Blocking.cpp/AttackWith; ctrl_block gated (0ac9bc53a: identical by construction); WIP unbuilt |
| 18 | `ac571b911` | 2026-12-02 | DUEL-ONLY-IN-SHARED | identical | Hold-back projection runs executor attack triggers (battle cry), hold-set fixpoint, MTG_CTRL_HOLD_TRACE / MTG_CTRL_CLOCK_SWINGS; Blocking.cpp, ctrl_block only |
| 19 | `a704e5f3b` | 2026-12-02 | DUEL-ONLY-IN-SHARED | identical | Hold-back horizon follows MTG_CTRL_CLOCK_SWINGS (Blocking.cpp, ctrl_block only) |
| 20 | `524f0b7d9` | 2026-12-04 | GOLDFISH-PLAY | identical | Sound identity fold/perf: stage-B DFS radix cut of unaffordable payoff blocks (MTG_STAGEB_CUT default on); emitted selections byte-identical |
| 21 | `b8659075c` | 2026-12-04 | TOOLING | n/a | Turn census dupc_remand/pitch/copies/fireblast columns (diagnostic only) |
| 22 | `a949e2188` | 2026-12-04 | ENGINE-FIX | identical | Memory fix: idle-pass append (AppendSwlIdlePass, PbLazyOrderAppendReal) keeps MTG_PB_LAZY_CANDS list lazy (8.2M clones, 23.9 GB); identity by construction |
| 23 | `8714f7d37` | 2026-12-04 | ENGINE-FIX | identical | Memory fix 2: SolveWithLookahead materialises for PutBounceFold only when cp_base_of non-empty; Build inputs/result unchanged; identity 729/729 |
| 24 | `457210214` | 2026-12-03 | DUEL-ONLY-IN-SHARED | identical | ctrl_block gang blocks (k=2..4) in RulePlan/Threatened/ResolveBlock (Blocking.cpp); gated ctrl_block!=0; measurement candidate |
| 25 | `bea5fdd9a` | 2026-12-03 | DUEL-ONLY-IN-SHARED | identical | Gang threat only where no single step-1/2 taker (Blocking.cpp, ctrl_block only) |
| 26 | `7d6da7132` | 2026-12-04 | DUEL-ONLY-IN-SHARED+RULES-FIX | identical | Rampage (CR 702.23) pump at block declaration in Combat.cpp + gang resolver; only with ctrl_block (goldfish never blocks); lever deleted 0ac9bc53a |
| 27 | `6db02af08` | 2026-12-04 | DUEL-ONLY-IN-SHARED+CARD-DATA | identical | Blocking keyword audit (fear, umbra armor, regeneration, lure...) read only at ctrl_block!=0; EXISTING cards gain blocking-only keys |
| 28 | `0ac9bc53a` | 2026-12-05 | DUEL-ONLY-IN-SHARED | identical | ctrlblock::RuleKills threat test, lossless lever deleted, clock swings 2->3; "only reached with ctrl_block != 0: goldfish byte-identical by construction" |
| 29 | `85ac87a65` | 2026-12-04 | DUEL-ONLY-IN-SHARED | unknown | Control replay opp art/ench perms (SyncOurPermanents, opp target picks); Archdruid's Charm/Farm Animals prunes lifted under ctrlperm; WIP unbuilt |
| 30 | `462289f85` | 2026-12-04 | DUEL-ONLY-IN-SHARED | unknown | Duel S1 slice: mirrored states, channel, searched blocks in Blocking.cpp, duel batch job, GameEngine hooks; WIP unbuilt (identity at 258c17975) |
| 31 | `258c17975` | 2026-12-04 | HOOK-OFF | identical | Duel experiment arms/one-way life/side B own settings/cost lines in BatchRunner duel jobs; goldfish identity vs frozen v4: 12/12 jobs, 62 games identical |
| 32 | `dfd4db5c7` | 2026-12-04 | HOOK-OFF | unknown | BatchRunner duel job: mulligan on the goldfish state (pairing contract), kept-hand fingerprint; duel-job path only (no body) |
| 33 | `e3ffbf092` | 2026-12-04 | HOOK-OFF | unknown | Shared duel mulligan per side key, race-aware lookahead (duel key "race", default off) touching TurnSolver/GameEngine; WIP unbuilt |
| 34 | `57ff42cdd` | 2026-12-04 | HOOK-OFF | identical | GameState::IsSpawnNumber excludes duel projections (>=700000, never in goldfish); duel trace dir; MTG_DUEL_THREAD_POOL; WIP unbuilt |
| 35 | `da3e38796` | 2026-12-04 | HOOK-OFF | identical | duelhook::t_land_life (searched fetch/shock) and t_vexing_defender; "both false outside a duel side thread"; adds options only in duels |
| 36 | `e006e3a5f` | 2026-12-04 | HOOK-OFF | identical | Duel block_prune manifest key, default OFF (lossy), BatchRunner parse only in shared files |
| 37 | `c11c2a172` | 2026-12-05 | HOOK-OFF | unknown | Duel instant-speed response window + development forecast via new DuelResponseHooks.h called from GameEngine/AIEngine; WIP uncompiled |
| 38 | `d835eede5` | 2026-12-05 | HOOK-OFF | unknown | BatchRunner duel keys develop_alt / pitch_res; WIP unbuilt (no body) |
| 39 | `d13983d55` | 2026-12-05 | HOOK-OFF | identical | DecisionProvider::ShockPayPinOrder hook (default PAY-first, an order not a prune); land_free_first default off. Superseded by 849cf29d9 |
| 40 | `d33990dc2` | 2026-12-05 | GOLDFISH-PLAY+HOOK-OFF | unknown | Sound fold: EE provider EtbChoiceCandidates keeps Utopia Sprawl W/G only (U/B/R dominated), also in goldfish EE; duel turn budget knob |
| 41 | `4ebebdd0c` | 2026-12-05 | GOLDFISH-PLAY | unknown | EE Sprawl colour fold proof admits Enchanted Evening's {W/U} hybrids (provider sound fold, EE only) |
| 42 | `849cf29d9` | 2026-12-05 | DUEL-ONLY-IN-SHARED | unknown | land_free_first deleted, duel fetch arms, end-step shock refund (Permanent::shock_refund_pending) - superseded by 3e0cbae06 (deleted); WIP unlinked |
| 43 | `3e0cbae06` | 2026-12-05 | DUEL-ONLY-IN-SHARED | unknown | DuelLandTimingFold, SearchFetchCrack, Vexing Devil defender rule in TurnSolver/LandPlay/ManaPayment/SpellEffects; refund model deleted; duel-gated per message |
| 44 | `7f74373e5` | 2026-12-05 | DUEL-ONLY-IN-SHARED | unknown | Duel channel E1 gifts / E10 linked exile / E3 cross-side punishers / E8 mill / E11 extra turns in SpellEffects.h; WIP unbuilt |
| 45 | `d2bf0d0c8` | 2026-12-06 | HOOK-OFF | identical | Tasha/Surgical vs projection library: GameState::duel_until_mv_* written only when top is a projection (0 in goldfish); goldfish/control identity 12/12 |
| 46 | `855c49737` | 2026-12-06 | RULES-FIX | identical | OpposingUntargetable (CR 702.11b/702.18a) unconditional at ~25 opp-target sites; Tide Shaper skips shroud lands; goldfish opp perms never hexproof |
| 47 | `dbc714b3c` | 2026-12-06 | RULES-FIX | identical | Compile fix completing 855c49737 (duplicate return in OpposingUntargetable; LFE test arg) |
| 48 | `e1f297967` | 2026-12-06 | HOOK-OFF | identical | Duel leave kinds (Sacrifice/Dies/token exile) recorded in GameState::duel_leaves for projection numbers only, empty in goldfish/control |
| 49 | `31ab750c6` | 2026-12-06 | HOOK-OFF | identical | DecisionProvider.h duel hooks with goldfish-identical defaults and no call sites yet; duel provider switch/registry in duel files; BatchRunner duel keys |
| 50 | `8b71a024f` | 2026-12-06 | DUEL-ONLY-IN-SHARED | unknown | WP18a duel restorations (R2-40/46/49/51/65) touching TurnSolver/SpellEffects/DecisionProvider.h; uncompiled (no body) |
| 51 | `13d73b4ab` | 2026-12-06 | HOOK-OFF | identical | Plan-signature keys #BT (fixed-burn permanent pin) / #UW (duel-only unbacked wipe); "neither moves a goldfish signature" |
| 52 | `6b4401eab` | 2026-12-06 | HOOK-OFF | identical | Duel rulings via protected goldfish-false hooks GiantsProvider::SweeperLive, StompyProvider::TutorOffersRefillBody; logic in duel classes |
| 53 | `b9af802e6` | 2026-12-06 | HOOK-OFF | unknown | Duel-class widenings; new hook SearchesLifelinkGrantTarget + TapTargetPumpPinScope at both apply twins, shared LifelinkGrantUsefulTargets |
| 54 | `9237b0356` | 2026-12-06 | HOOK-OFF+RULES-FIX | unknown | Duel tuck variants (TuckRemovalX); shared TuckPermanentIntoLibrary fires leave triggers, spawns cease (CR 111.7), legacy pick honours hexproof |
| 55 | `002f31262` | 2026-12-06 | HOOK-OFF | identical | Forbidden Orchard tap-gift model + searched gifts; OrchardOnPlaySpawnLive etc; "every new path is gated on the duel-side thread-local" |
| 56 | `d8158ce23` | 2026-12-06 | HOOK-OFF | unknown | Duel fetch "ruled" prune via one DecisionProvider hook + one DecisionProviders branch; SearchFetchCrack ShuffleByKey (duel) |
| 57 | `247e630ad` | 2026-12-06 | HOOK-OFF+CARD-DATA | identical | cant_block (CR 509.1b) on EXISTING Gravecrawler/Bloodghast/Carrion Feeder/Gnarled Scarhide, blocking-only keys (ctrlblock::CanBlock); duel classes |
| 58 | `b130dcc5c` | 2026-12-06 | HOOK-OFF | identical | Duel Wave leaf return model; EE tutor arms (ee_tutor) and cast-order draft (ee_cast) in DecisionProviders - "both default off, measurement only" |
| 59 | `093dc2ca3` | 2026-12-06 | HOOK-OFF+CARD-DATA | unknown | EXISTING cards: Goblin Piledriver, Auriok Champion, Emrakul get protection keys; duel annihilator hook (null outside); Goblins prune fixed by 2d18c0b38 |
| 60 | `2d18c0b38` | 2026-12-06 | HOOK-OFF | identical | protection_from_colors / _colored_spells added to the inert-fodder key list so the Goblins prune premise holds ("goldfish unchanged") |
| 61 | `9acae530b` | 2026-11-29 | ENGINE-FIX | identical | Heuristic defaults path resolves via baked source tree (worktree binary read primary's env file); file has no KEY=VALUE, expected identical |
| 62 | `a19224af1` | 2026-12-07 | HOOK-OFF | identical | Duel race and development forecasts default on (BatchRunner duel job defaults only) |
| 63 | `b6df47aa1` | 2026-12-07 | HOOK-OFF | identical | One remaining CtrlOppUntargetable call renamed to OpposingUntargetable (goldfish opp perms never hexproof/shroud) |
| 64 | `7a7fba06b` | 2026-12-06 | HOOK-OFF | identical | DuelLandTimingFold keeps a crack/pin plan when an extra land drop is open; "duel sides only (LandTimingRuleLive); goldfish untouched" |
| 65 | `9ff6108d6` | 2026-12-05 | HOOK-OFF | identical | Duel Force of Vigor windows; GameEngine end-step hook "is a null thread-local compare elsewhere" |
| 66 | `66a689805` | 2026-12-05 | HOOK-OFF | identical | BatchRunner duel keys fov_window_turns / fov_ties + MTG_FOV_DUMP / MTG_FOV_FC_MS diagnostics |
| 67 | `70a5ecf9b` | 2026-12-05 | HOOK-OFF | identical | Duel FoV race ties default ON (BatchRunner duel default only) |
| 68 | `aceca151b` | 2026-12-06 | HOOK-OFF | identical | Duel FoV fov_window_close / fov_window_k keys; goldfish digest 5d33f0fcbd81094b units 1567080 = base |
| 69 | `a44e01bcc` | 2026-12-07 | HOOK-OFF | identical | ReturnExiledUntilLeaves skips a linked exile whose card number is already on the battlefield (stale duel projection); cannot occur in goldfish |
| 70 | `da7ce789a` | 2026-12-07 | HOOK-OFF | identical | Vexing Devil defender: kill branch asks duelhook::t_devil.kill_choice (null -> old rule); EE lock permanent values (duel) |
| 71 | `3d1594583` | 2026-12-08 | DUEL-ONLY-IN-SHARED | unknown | Cross-side triggers (CardDefinition::duel_cross_side, ~120 lines SpellEffects: Wardens, Massacre Wurm, Pyrohemia, Phantasmal Image); WIP unbuilt |
| 72 | `d86468903` | 2026-12-08 | DUEL-ONLY-IN-SHARED | unknown | Duel Life messages: GameState::duel_life (duel real state only), owner replay (GainLife, Tamanoa, Elderscale) in SpellEffects/DamageEvents; WIP |
| 73 | `8c1e702c4` | 2026-12-08 | HOOK-OFF | identical | DuelLifeEv equality for GameState comparisons (field empty in goldfish) |
| 74 | `0a1a189b0` | 2026-12-08 | HOOK-OFF+RULES-FIX | unknown | duel_opp_searched (false in goldfish); UNCONDITIONAL: Enchant-Forest Aura off a Forest is orphaned (CR 303.4d/704.5m); Seas'd fetch can't fetch (305.7) |
| 75 | `4bbaf1f53` | 2026-12-07 | HOOK-OFF | identical | Opalescence refresh: Aura subtype fallback only for definition-less projections; defined cards take the same is_aura branch (goldfish unchanged) |
| 76 | `e68f5f487` | 2026-12-08 | HOOK-OFF | identical | Projection P/T keeps owner's static modifiers in base (CR 613.4); ProjectionPtMods returns 0 for own cards, "goldfish play is unchanged" |
| 77 | `54960d6aa` | 2026-12-08 | HOOK-OFF | identical | Duel side-thread pool drained before thread exit (Windows loader-lock hang); batch workers call ReleaseThreadSidePool (empty pool outside duels); play unchanged |
| 78 | `5b34307f2` | 2026-12-08 | HOOK-OFF | unknown | Opponent end step refactored into OpponentEndStepHalf, deferred only for m_duel_real_side; PerformWaveOpalSweep returns cycles; CardDatabase twins; WIP untested |
| 79 | `00d34db0f` | 2026-12-08 | HOOK-OFF | unknown | Generalised non-active-side duel windows (menus empty by default) wired into GameEngine/Combat/Blocking; WIP |
| 80 | `a64615eb1` | 2026-12-08 | HOOK-OFF | identical | duelhook::TurnOver() checks at step boundaries/combat after a taken window response (CR 704.5a); false unless a duel response was taken |
| 81 | `94018582e` | 2026-12-08 | TEST | n/a | WP10b unit tests per window and card (CMakeLists test registration) |
| 82 | `c05625a21` | 2026-12-08 | TOOLING | n/a | CMakeLists registers duel OpponentResponses sources; logic in duel files only |
| 83 | `47476d479` | 2026-12-09 | HOOK-OFF | unknown | Duel counterspell windows; GameState::noncreature_cast_lock (duel only) prices noncreature spells at 99 in ManaPayment; WIP untested |
| 84 | `64f0616a3` | 2026-12-09 | DUEL-ONLY-IN-SHARED | unknown | EE loop sweep in every opponent-turn window, EtbTrigger window, own-turn loop macro in SpellEffects/GameEngine/CardDatabase; WIP not built |
| 85 | `abc3fe9ed` | 2026-12-09 | TOOLING | n/a | Viewer duel mode (server.js/index.html); a step is a duel only with `opponent`; goldfish gameKey/argv byte-identical |
| 86 | `08331b5df` | 2026-12-09 | TOOLING | n/a | Viewer: no deep-search AI hint in a duel |
| 87 | `1b33bbaed` | 2026-12-09 | HOOK-OFF | identical | Human duel side (claude-play frames for opponent-turn decisions); hooks gated SideConfig::human / on_half_turn, null elsewhere; GameLogger/main.cpp |
| 88 | `690ba9437` | 2026-12-09 | HOOK-OFF | identical | Pre-game frames carry the duel key via g_duel_frame_writer; null writer outside a duel, goldfish frames unchanged |
| 89 | `e2aa9a9af` | 2026-12-09 | TOOLING | n/a | Duel replay merged timeline (log only), /duel-replay viewer routes |
| 90 | `482bc01af` | 2026-12-09 | TOOLING | n/a | Duel replay README/docs |
| 91 | `af59a7a7d` | 2026-12-09 | HOOK-OFF | identical | roottrace: outermost SolveWithLookahead records candidates only when roottrace::t_sink armed (duel replay recorder); log only, disables no prune |
| 92 | `03a579179` | 2026-12-09 | TOOLING | n/a | Duel replay README |
| 93 | `3163e8152` | 2026-12-10 | TOOLING | n/a | Duel replay README |
| 94 | `a2b7d5401` | 2026-12-10 | TOOLING | n/a | Duel replay README / viewer zone display |
| 95 | `7652f8f98` | 2026-12-10 | DUEL-ONLY-IN-SHARED | unknown | Duel NC: shared nclib::BlindCopy, BlindOutcomeChooser at scry/look-top/put-back sites; gated blind salt/chooser; refactors opt-in goldfish blind search |
| 96 | `f3203b767` | 2026-12-10 | HOOK-OFF | identical | MTG_BLIND_K default 1 (inert) K-sample plurality vote; superseded by 797d09969 |
| 97 | `c6c5766d2` | 2026-12-10 | ENGINE-FIX+HOOK-OFF | identical | ResolutionIsolation: blind chooser trial search runs with in-flight look-top/ETB queues emptied (24-land leak); only under duel NC / opt-in blind search |
| 98 | `867e4d59c` | 2026-12-10 | HOOK-OFF | identical | Library::ShuffleKnownIntoUnseen inside re-keyed NC copies; "the real game, goldfish/control and the clairvoyant arm are untouched" |
| 99 | `6a6ae6473` | 2026-12-11 | TOOLING | n/a | Duel replay viewer set picker / feedback keys |
| 100 | `17f856642` | 2026-12-11 | HOOK-OFF | identical | FdSolve recorder for [fd] decisions; copies values only, no work units; off = one thread-local load |
| 101 | `9ac1a015e` | 2026-12-11 | HOOK-OFF | identical | Recorder option text via FsPlanText (log only) |
| 102 | `d92694f00` | 2026-12-09 | TOOLING | n/a | mtg --version + cmake/BuildInfo.cmake build stamp; duel wire codecs; MTG_DUEL_WIRE_LOOPBACK default off |
| 103 | `ee8a62c20` | 2026-12-09 | HOOK-OFF | unknown | Duel split driver/opponent server: BatchRunner "proc": split, mtg --duel-opponent-server; duel-job/CLI only |
| 104 | `17d06fb48` | 2026-12-09 | TOOLING | n/a | Windows CI: --duel-opponent-server POSIX-only guard; Linux unchanged |
| 105 | `c809e0258` | 2026-12-09 | HOOK-OFF | unknown | BatchRunner duel split mirrors cand11 RunDuel fields; WIP building |
| 106 | `f55873e79` | 2026-12-10 | HOOK-OFF | identical | Duel split fc_diag diagnostic; play unchanged at fc_diag 0 (peer_f 60/60) |
| 107 | `7201f1347` | 2026-12-11 | HOOK-OFF | identical | Split remote stubs act on REAL state only; BatchRunner catches ProtocolGap per split duel (duel split jobs only) |
| 108 | `bd98fbaf4` | 2026-12-11 | TOOLING | n/a | Viewer index.html: human active side asked for its duel answer (duel logic in duel files) |
| 109 | `62439a172` | 2026-12-11 | HOOK-OFF | unknown | Duel window scorer views carry library to a library reader; menus built with log paused (BatchRunner); scorer_lib diagnostic key |
| 110 | `3ac4da4a9` | 2026-12-11 | DUEL-ONLY-IN-SHARED | unknown | Hexcatcher model in TurnSolver (duel_hex_search) + ManaPayment helpers; Wave+Opal top-up releases linked opp creatures in shared PerformWaveOpalSweep |
| 111 | `29f08f679` | 2026-12-12 | HOOK-OFF | identical | MTG_DUEL_HEX_SEARCH deleted; duel_hex_search always stamped by PrepareDuelState (duel only; 0 in goldfish) |
| 112 | `797d09969` | 2026-12-11 | HOOK-OFF | identical | NC K joint samples: nck::t_filter at TurnSolver root inactive outside evaluation; Card::m_public_known only under t_track_public; nc_k default 1 |
| 113 | `38ab958ba` | 2026-12-12 | HOOK-OFF | identical | K joint samples in the split viewer process; nc_k/nc_known over split export (duel split jobs only) |
| 114 | `79b517020` | 2026-12-12 | DUEL-ONLY-IN-SHARED | identical | NC K-sample root key (AIEngine/NcK.h) names own-library Aura/fetch targets by name; read only at K>1, K=1 untouched |
| 115 | `64eca3393` | 2026-12-12 | DUEL-ONLY-IN-SHARED | identical | NcK SampleValue: admitted candidate with no winning line scores no-win, not absent; RootFilter::admitted; K=1 untouched |
| 116 | `521d2a8ed` | 2026-12-12 | ENGINE-FIX | moves-GT | Triggered draws (etb_self_draw, enter-watcher, Equipment-enter) now write a DRAW log action; play unchanged, play DIGEST moves for decks with them |
| 117 | `996c38fa1` | 2026-12-13 | HOOK-OFF | identical | duel default nc_k/fov_k = 4 (BatchRunner duel manifest, main.cpp human-duel viewer); duel job fields only |
| 118 | `e6ef20b6d` | 2026-12-13 | TOOLING | n/a | duel replay set3 README/picker order; docs only |
| 119 | `cf574fbe4` | 2026-12-13 | ENGINE-FIX | identical | HandleMulligan stops after 7 mulligans (empty hand) when an external chooser keeps saying mulligan; viewer infinite loop; autonomous keep rule never reaches it |
| 120 | `713c1273f` | 2026-12-13 | HOOK-OFF+TOOLING | identical | AIEngine::DetachExternalControl, called only by duel probe copies; London bottom frame writes heuristic_default (viewer frame field) |
| 121 | `a3f22159a` | 2026-12-13 | HOOK-OFF | identical | census Note() calls behind duelcensus::On(); CardDefinition::census traits at load, no play reader; dead DuelWindow API deleted |
| 122 | `a417f2c3d` | 2026-12-13 | HOOK-OFF | identical | census oracle traits (CardDatabase) read only by the census; unit pins that no play path reads CardDefinition::census |
| 123 | `e1ffe7cd6` | 2026-12-14 | RULES-FIX | unknown | Utvara Hellkite tokens now created at declare-attackers (was combat damage), ungated; also in FbNextTurnLethal. CR 603.2. Dragons, Dragonstorm |
| 124 | `3b3105bb0` | 2026-12-14 | HOOK-OFF+CARD-DATA | identical | Telepathy new card + revealed_hands registry (CardDatabase load) read only by duel NC model; BatchRunner/main duel split viewer wiring |
| 125 | `ad524cf58` | 2026-12-15 | HOOK-OFF | identical | S1 priority points (upkeep, first-strike/damage, cast trigger) behind duelhook::t_priority; Ardenn/Xenagos capture refactor, null path re-derives same choice |
| 126 | `e4291f3eb` | 2026-12-15 | HOOK-OFF | identical | m_public_known carried through face-down cast (duel reader only); synthetic 'Face-down creature' DB entry for duel projection |
| 127 | `6817272e6` | 2026-12-16 | HOOK-OFF | identical | duel opponent server process forces g_human_play_one_thread; that process only |
| 128 | `f8da8c3c8` | 2026-12-16 | HOOK-OFF | identical | duel default K 4 -> 8 (duel::kDefaultNcK); duel manifest only |
| 129 | `3bb949f9c` | 2026-12-16 | HOOK-OFF | identical | main.cpp human-duel replay history records responder events; human duel only |
| 130 | `163b15503` | 2026-12-16 | HOOK-OFF | identical | attack-trigger declaration batch (Capture* for ~20 trigger kinds, LandSearch) used only when duelhook::t_priority non-null; null path = old live scan |
| 131 | `3c97b7050` | 2026-12-16 | HOOK-OFF | identical | Utvara trigger captured at declaration when duelhook::t_priority set; goldfish keeps e1ffe7cd6 declaration-time live scan |
| 132 | `473983227` | 2026-12-16 | HOOK-OFF | identical | Utvara captured trigger split per matching attacker; live path creates the same total token count in same order |
| 133 | `82c36afe9` | 2026-12-16 | HOOK-OFF | identical | Thunderkin attack reanimate captured at declaration (duel hook only); live-scan refactor for null hook |
| 134 | `ef5ccd341` | 2026-12-17 | HOOK-OFF | identical | Adeline attack token triggers captured at declaration when duelhook::t_priority set; else captured list empty, old guard |
| 135 | `da5deee1b` | 2026-12-17 | HOOK-OFF | identical | attack self-pump triggers captured at declaration, duelhook::t_priority gate |
| 136 | `70a9307da` | 2026-12-17 | HOOK-OFF | identical | Skyhunter attack dig-attach captured at declaration, duelhook::t_priority gate |
| 137 | `0c27921b0` | 2026-12-17 | HOOK-OFF | identical | equipped-host attack dig captured at declaration, duelhook::t_priority gate |
| 138 | `d9566ebc1` | 2026-12-17 | HOOK-OFF | identical | Bruna attack gather-Auras captured at declaration, duelhook::t_priority gate |
| 139 | `e5b90f67c` | 2026-12-17 | HOOK-OFF | identical | Raubahn attack attach-equipment captured at declaration, duelhook::t_priority gate |
| 140 | `3cb1b8239` | 2026-12-17 | HOOK-OFF | identical | Thunderkin target fixed at declaration only when captured (duel); hook-null goldfish keeps per-resolution rank pick (CR 603.3d) |
| 141 | `01ac110d8` | 2026-12-17 | HOOK-OFF | identical | Raubahn target pair frozen at declaration (freeze_targets in the duel-gated capture block) |
| 142 | `353cb157f` | 2026-12-17 | HOOK-OFF | identical | Utvara opens InlineTrigger priority point; step=CombatDamage set early only when hook null (goldfish unchanged) |
| 143 | `675aac814` | 2026-12-17 | HOOK-OFF | identical | quest/Titan attack priority points; Refind+DropCommittedLine only when helper reports priority change (hook non-null) |
| 144 | `53046a6e3` | 2026-12-17 | HOOK-OFF | identical | Dwalin hone attack priority point, duelhook::t_priority gate |
| 145 | `2c11766be` | 2026-12-17 | HOOK-OFF | identical | Tectonic Giant modal attack priority point, duelhook::t_priority gate |
| 146 | `4f4c2815e` | 2026-12-17 | HOOK-OFF | identical | Gargaroth choose-one attack priority point, duelhook::t_priority gate |
| 147 | `2cdfab52b` | 2026-12-17 | HOOK-OFF | identical | Primeval Titan attack land-search priority point, duelhook::t_priority gate |
| 148 | `96485ae5e` | 2026-12-17 | HOOK-OFF | identical | Mavren one-or-more attack token priority point, duelhook::t_priority gate |
| 149 | `de69ad5df` | 2026-12-17 | HOOK-OFF | identical | RefindAttackers uses the original declaration count across responses; duel path only |
| 150 | `e41ce2192` | 2026-12-17 | HOOK-OFF | identical | Militia Pride payment priority point, duelhook::t_priority gate |
| 151 | `1608e661d` | 2026-12-17 | HOOK-OFF | identical | Raggadragga attack priority point, inside if (duelhook::t_priority != nullptr) |
| 152 | `2d19e022b` | 2026-12-17 | HOOK-OFF | identical | Harbin threshold team-pump priority point, duelhook::t_priority gate |
| 153 | `9f8974905` | 2026-12-17 | HOOK-OFF | identical | Bogbeast lifegain team-pump priority point, duelhook::t_priority gate |
| 154 | `f747037f9` | 2026-12-17 | HOOK-OFF | identical | attack-token trigger priority points; new branch only when duelhook::t_priority non-null |
| 155 | `268acd1b2` | 2026-12-17 | HOOK-OFF | identical | Kalonian Hydra double-counters priority point, duelhook::t_priority gate |
| 156 | `d0de8d739` | 2026-12-17 | HOOK-OFF | identical | Ulamog attack exile-top priority points, duelhook::t_priority gate |
| 157 | `84a94eb4c` | 2026-12-17 | HOOK-OFF | identical | Goblin Guide attack reveal priority points, duelhook::t_priority gate |
| 158 | `44adbc6fe` | 2026-12-17 | HOOK-OFF | identical | Jorn attack-untap priority points, duelhook::t_priority gate |
| 159 | `57bbf1d6d` | 2026-12-17 | HOOK-OFF | identical | Jorn untap resolves before later priority in duel; jorn_untapped list null and legacy post-damage untap kept when hook null |
| 160 | `68e259575` | 2026-12-18 | HOOK-OFF | identical | Force of Vigor resolver gains optional departed-list out param (default nullptr) for the duel after-cast response |
| 161 | `2257c9f97` | 2026-12-18 | ENGINE-FIX | identical | mana cache PaymentCapKey folds opponent Manabarbs count (0 in goldfish); pain-aware descending retry stops when no progress (was infinite loop) |
| 162 | `88d65f5a3` | 2026-12-19 | GOLDFISH-PLAY | unknown | sound fold/perf: delete AppendHeldFetchCrackFirstPlans, crack-first roots already emit its lines (duplicate plans); 27 fetch fixtures byte-identical |
| 163 | `dcc2f7581` | 2026-12-19 | GOLDFISH-PLAY | unknown | beyond-horizon tail rollout casts Force of Vigor/Calming Verse unpinned (no target-set fan), MTG_ROLLOUT_FAN_NARROW; generic gate, EE only in practice |
| 164 | `4f0d34795` | 2026-12-14 | RULES-FIX+CARD-DATA | unknown | Drogskol Captain lord hexproof (CR 702.11b) via OpposingHexproof; several target sites stop excluding OWN hexproof creatures; Spirits card params changed |
| 165 | `624da94f6` | 2026-12-19 | GOLDFISH-PLAY+DUEL-ONLY-IN-SHARED | unknown | sound fold: FoV target sets with a spared (indestructible) target dropped in TurnSolver post-pass, every deck (EE only); duel menus |
| 166 | `646e1f3ae` | 2026-12-19 | DUEL-ONLY-IN-SHARED | identical | NcK root aggregate: land-drop tie key + lone non-sample-0 proposal scored; K=1 and goldfish unchanged per message |
| 167 | `6e7432a02` | 2026-12-19 | RULES-FIX | unknown | Knight Exemplar granted indestructible read by every destroy/lethal-damage SBA (CR 702.12b, 704.3); Fatal Push/Reverent Silence honour it. Knights decks |
| 168 | `cc8028ea2` | 2026-12-22 | DUEL-ONLY-IN-SHARED+ENGINE-FIX | unknown | 101-commit squash 8176fc4fc..b05123a91: duel levers in TurnSolver/DecisionProviders; goldfish-reachable: 4d379a893 plan-sig target keys, PW SBA 90e560156 |
| 169 | `5a9b40111` | 2026-12-22 | HOOK-OFF | identical | Incinerator human prompt skipped for g_incinerator_ai_response_controller (default -1, set only by duel OpponentResponses) |
| 170 | `4bbba7dd3` | 2026-12-22 | HOOK-OFF | identical | starting life target_life/a_start_life (unset = byte-identical); own-life DANGER leaf + colour NEED behind default-off MTG_DUEL_LIFE_LEAF/COLOUR_NEED |
| 171 | `e8dc3a5f1` | 2026-12-22 | HOOK-OFF | identical | ThreatOrderTargets gains temporary flag (duel provider reads it); duel threat levers in HeuristicArm/DecisionProvider |
| 172 | `7383359d4` | 2026-12-20 | DUEL-ONLY-IN-SHARED | identical | Terastodon post-pass in TurnSolver gated on provider SearchesOpposingEtbTargets (duel); ResolveTerastodonMixed, empty pin = old own-only rule |
| 173 | `c5be19bc4` | 2026-12-20 | DUEL-ONLY-IN-SHARED | identical | Terastodon Aura-with-host fold, printed-creature fast read, MTG_UNPRUNE K fan gets opposing sets; duel-gated post-pass |
| 174 | `10514588a` | 2026-12-22 | DUEL-ONLY-IN-SHARED | identical | Terastodon pins on named and Ghalta puts ('<name>@TD..#K' carrier in tutor_target); goldfish carriers have no '@' so name unchanged |
| 175 | `a64872f86` | 2026-12-22 | DUEL-ONLY-IN-SHARED | identical | Natural Order tutor axis keeps a Terastodon companion; tera_put requires SearchesOpposingEtbTargets |
| 176 | `cf81e9ce2` | 2026-12-22 | DUEL-ONLY-IN-SHARED | identical | Terastodon prune across cast and Call put triggers; MTG_DUEL_TERA_PRUNE default ON (duel provider only); #TP plan-sig key on pinned actions |
| 177 | `3d63ca55c` | 2026-12-22 | DUEL-ONLY-IN-SHARED | identical | duel provider TeraDefaultOpposingPick beyond the window; DecisionProvider default empty |
| 178 | `8a218ef55` | 2026-12-22 | DUEL-ONLY-IN-SHARED | identical | Terastodon target ranking/ceiling via duel provider hooks (TeraOwnVictimClass) |
| 179 | `b0d80c5e8` | 2026-12-22 | HOOK-OFF | identical | Apex Altisaur def lookup falls back to stripping ' (opp)' only when LookupCached fails (duel projection names) |
| 180 | `0bfaa8650` | 2026-12-22 | DUEL-ONLY-IN-SHARED | identical | Terastodon menu sized by target quality; duel-gated post-pass |
| 181 | `1673b2b7f` | 2026-12-22 | DUEL-ONLY-IN-SHARED | identical | resolve-mode tutor binds a named Terastodon companion only when SearchesOpposingEtbTargets |
| 182 | `a76882007` | 2026-12-23 | DUEL-ONLY-IN-SHARED | identical | preserve opposing Terastodon counts in narrow menus; duel-gated |
| 183 | `5b73d8592` | 2026-12-23 | DUEL-ONLY-IN-SHARED | identical | provider selects Terastodon search menu (new DecisionProvider virtual, default no-op) |
| 184 | `9aa26dab4` | 2026-12-23 | DUEL-ONLY-IN-SHARED | identical | provider prunes complete Terastodon menu (new DecisionProvider virtual, default no-op) |
| 185 | `3a956b0a8` | 2026-12-23 | RULES-FIX+HOOK-OFF | unknown | RevealedCard(Permanent): a copy (Phantasmal Image) goes to gy/exile as its printed card (CR 707.2, 400.7) at several sites; duel Worldspine offer. Merfolk |
| 186 | `61cf99863` | 2026-12-23 | RULES-FIX | unknown | dies -> graveyard-entry triggers read the printed gy card, so an Image copying Emrakul gets no shuffle trigger (CR 400.7); Merfolk has Image |
| 187 | `5c9ce4728` | 2026-12-23 | RULES-FIX | unknown | copied permanents move by printed card on every shared zone path (gy, exile, bounce to hand, sacrifice) incl. TurnSolver rollout twins; Merfolk Image |
| 188 | `0679de66c` | 2026-12-23 | RULES-FIX+CARD-DATA | unknown | Vaultborn Tyrant death token is an artifact; dying token no longer pushed to gy at that site (CR 111.7); copy entrant arms enter-watcher gate. Stompy Surprise |
| 189 | `b4f4350cf` | 2026-12-23 | RULES-FIX | unknown | Vaultborn token from a dying Image copy keeps Image's sacrifice-when-targeted (copy_printed_name); needs Image copying Vaultborn |
| 190 | `081f5cf52` | 2026-12-23 | DUEL-ONLY-IN-SHARED | identical | merge commit of wip/duel-image-vaultborn (brings 3a956b0a8..b4f4350cf); listed shared file = TurnSolver conflict resolution only |
| 191 | `ce6ccda9a` | 2026-12-23 | DUEL-ONLY-IN-SHARED | identical | Ghalta hold-back subsets in TurnSolver; gated on provider OffersPutSubset (StompyDuel vs sweepers; default false) |
| 192 | `0cf9b656c` | 2026-12-23 | DUEL-ONLY-IN-SHARED | identical | Ghalta subset pass perf (avoid copying unrelated actions); duel-gated pass |
| 193 | `de511f004` | 2026-12-23 | DUEL-ONLY-IN-SHARED | identical | Ghalta hold-back carried through searched put triggers (AIEngine/EffectHandler/SpellEffects); pin empty outside duel |
| 194 | `bb0116d26` | 2026-12-23 | DUEL-ONLY-IN-SHARED | identical | Ghalta hold-back pinned to physical hand cards; duel-gated |
| 195 | `c0d2ff679` | 2026-12-23 | DUEL-ONLY-IN-SHARED | identical | Ghalta hold-back after tutor resolution choice; want_ghalta requires provider OffersPutSubset |
| 196 | `c29c93dd9` | 2026-12-23 | DUEL-ONLY-IN-SHARED | identical | skip rejected Terastodon classes before set fan; duel-gated |
| 197 | `62224e4ce` | 2026-12-23 | DUEL-ONLY-IN-SHARED | identical | extract Terastodon target menu for trigger-time use (refactor); duel-gated |
| 198 | `c57e815e7` | 2026-12-23 | ENGINE-FIX | identical | human-play Terastodon prompt only when etb_kx > 0 (honours a zero-target choice); viewer human play only |
| 199 | `e7cd9354d` | 2026-12-23 | DUEL-ONLY-IN-SHARED | unknown | Call of the Wild -> Terastodon per-reveal search; Plan::call_tera_choices (+24 B Plan); goldfish Call path changed, superseded by 181167b19 |
| 200 | `181167b19` | 2026-12-23 | DUEL-ONLY-IN-SHARED | identical | CallTerastodonMenu passed only when SearchesOpposingEtbTargets: goldfish Call back on its ETB path (fixes e7cd9354d) |
| 201 | `63927b7cf` | 2026-12-23 | ENGINE-FIX | identical | kPlanDomAssertedSize 824 -> 848 for Plan::call_tera_choices (static size guard) |
| 202 | `1e7543ae1` | 2026-12-23 | DUEL-ONLY-IN-SHARED | identical | unpinned Call rollouts keep provider Terastodon pick; extra condition on duel-gated menu |
| 203 | `3cdaa7090` | 2026-12-23 | HOOK-OFF | identical | Chain Lightning copy opens duelhook::ChainCopyPriority for non-active damaged player; returns at once with no hook (goldfish) |
| 204 | `8762148e0` | 2026-12-23 | DUEL-ONLY-IN-SHARED | unknown | WIP unbuilt: Image copies opposing projection's printed card, copy-face axes, human Terastodon opposing picks (TurnSolver/SpellEffects/EffectHandler) |
| 205 | `871d41c12` | 2026-12-23 | GOLDFISH-PLAY | unknown | FIT escalation R calibration now under the proportional overrun ceiling (FullSearchLineHybrid, generic); unreachable at unlimited budget; Terastodon note text |
| 206 | `79cd3af7e` | 2026-12-24 | GOLDFISH-PLAY | unknown | a ceiling-cut FIT R calibration keeps the probe's line (crossover-skip exit); generic budgeted path; unreachable at unlimited budget |
| 207 | `4d66d3311` | 2026-12-23 | DUEL-ONLY-IN-SHARED | identical | human duel window resolutions; human main menu drops FoV pins illegal on board (TurnSolver, human play); helper DestroyUpToArtEnchPinIllegalOn |
| 208 | `e030f311b` | 2026-12-23 | HOOK-OFF+TOOLING | identical | human-play labels/event text, sweep-probe leak fixes; GameEngine human pre-main redraw guard (made duel-only by e82b1508d) |
| 209 | `e82b1508d` | 2026-12-23 | HOOK-OFF | identical | flag-14 human redraw guard requires nc_redraw (duel) and counts draws; fixes e030f311b's ungated guard |
| 210 | `137eb4d75` | 2026-12-23 | ENGINE-FIX+HOOK-OFF | unknown | kOwnDeath line ranks below same-win-turn lines (MTG_OWN_DEATH_RANKS_LAST default ON, generic); NC bp re-solve (blind only); ATTACK_HOLD/DEATH_RANK off |
| 211 | `0e0442dd8` | 2026-12-23 | ENGINE-FIX | unknown | SolveWithLookahead fallback (no pass committed) skips a plan that kills us this turn; generic, MTG_OWN_DEATH_RANKS_LAST site 2 |
| 212 | `517c257df` | 2026-12-24 | HOOK-OFF | identical | NC replay gate factored into AIEngine::CommittedPlanReplaysRecords (identical logic, blindsearch::NoReplay) |
| 213 | `9be2ee10b` | 2026-12-24 | HOOK-OFF | identical | deletes MTG_DUEL_WAVE_MODEL control arm; defender Parallax Wave in rollout combat unconditional on a duel side only |
| 214 | `2fb1076b4` | 2026-12-24 | TOOLING | identical | BatchRunner duel manifest refuses old 'flags' key (b_flags only); duel jobs only |
| 215 | `acdce2a69` | 2026-12-24 | CARD-DATA | identical | new cards: control-deck Wave 0 (Triomes, Necropolis, Rugged Prairie, Dimir Aqueduct, Fabricate, Trinket Mage, ... Azusa); data only |
| 216 | `a726746dc` | 2026-12-24 | CARD-DATA | identical | new cards Faerie Seer/Serum Visionary/Sage of Epityr; nonland ETB look searched via cast-scry twin; gated on params no existing card carries |
| 217 | `5be4964ea` | 2026-12-24 | CARD-DATA | identical | new card Sea Gate Oracle; etb_dig_mandatory (default false), 'Card' type filter, same-name dig fold only on mandatory path |
| 218 | `0252db232` | 2026-12-24 | CARD-DATA | identical | new cards Boomerang/Step Through/AEthermage/Lorien Revealed/Karakas + typecycling (cycling_search_subtype, new param); byte-identical per message |
| 219 | `c86ab0ec1` | 2026-12-24 | CARD-DATA | unknown | new cards Archmage of Echoes, Thassa's Oracle, Triskaidekaphile, Harbinger (islandize in GoldFishRunner), Azami, Patron + WizardsProvider; unbuilt |
| 220 | `b30e2a81c` | 2026-12-24 | TEST | n/a | unit tests test_wizards_misc.cpp (CMake registration only) |
| 221 | `b80221685` | 2026-12-24 | ENGINE-FIX | identical | Aether Vial put of an ETB-choice creature is a searched pin, not provider default (no-greedy); no Vial suite deck holds such a creature |
| 222 | `598962144` | 2026-12-24 | CARD-DATA | identical | new card Aether Channeler (modal ETB, mandatory bounce option); duel fix: opponent-side bounce fold gated on !SearchesOpposingEtbTargets |
| 223 | `39d6c680d` | 2026-12-24 | ENGINE-FIX | moves-GT | Preordain's cast scry searched (cast-scry twin pass), was greedy in-window pick; moves Hinata, NivMizzetCombo, Worldfire |
| 224 | `d618bc1fd` | 2026-12-24 | ENGINE-FIX | moves-GT | hand cycling searched in-window for every deck (legacy in-window loop deleted); moves edf, fivecolour, fluctuator, mill, whiteknights |
| 225 | `214a5fb05` | 2026-12-24 | CARD-DATA | identical | new card Naban + per-instance ETB pins; gated by deck_has_etb_doubler; scry_pin int8->int16 with StackEntry size kept; one-instance values unchanged |
| 226 | `1fa54e1a8` | 2026-12-24 | TEST | n/a | Naban/per-instance ETB pin unit tests incl. byte-identity guard for decks without Naban/Archmage |
| 227 | `26d5552f3` | 2026-12-24 | CARD-DATA | identical | Azami/Trisk/Karakas: 3 new PermAbilityModes gated on new params (no suite deck); PayTapSubtypeCost wrapper byte-identical; duel draw-go option |
| 228 | `a49eb3806` | 2026-12-24 | CARD-DATA+TEST | identical | Karakas own-legend bounce marks breakpoint site 10 (param-gated, new card) + unit tests incl. goldfish byte-identity guards |
| 229 | `4b5e72531` | 2026-12-24 | CARD-DATA | identical | Patron Wizard oracle bracket only (duel tax counter still deferred); no param change |
| 230 | `39638cb25` | 2026-12-24 | ENGINE-FIX+HOOK-OFF | unknown | Vial-deploy collapse ignored scry_pin, dropping own-ETB look twins (goldfish-reachable, Vial decks); duel opposing bounce widening gated on mandatory Channeler |
| 231 | `ecec15e70` | 2026-12-24 | GOLDFISH-PLAY | identical | Naban+Archmage ETB-pin fan cap becomes a budget PRICE (inert at unlimited); needs 4+ live instances, no suite deck moves |
| 232 | `8f2e3e650` | 2026-12-24 | TOOLING | n/a | Comment only: dominance argument for Aether Channeler goldfish bounce-mode restriction (DecisionProvider.h) |
| 233 | `43ae137c1` | 2026-12-24 | ENGINE-FIX+GOLDFISH-PLAY | unknown | E7(b): searched WHICH hand cycler (was greedy SelectDigSource), gated by provider dig gate; MTG_HAND_CYCLE_SEARCH default 2 (0=pre-E7); pairs w/ d618bc1fd |
| 234 | `c98c927db` | 2026-12-24 | TOOLING | n/a | tools/play/DECISIONS.md rows for Sage of Epityr reorder and Thassa's Oracle dig |
| 235 | `953257486` | 2026-12-24 | RULES-FIX+CARD-DATA | unknown | GraveyardCastSpellCost: colour reducer read flashback cost colours, not printed (CR 202.2/601.2f); caster arg -1=active (identical); 6 new cards |
| 236 | `a43a4856e` | 2026-12-24 | GOLDFISH-PLAY | identical | 15 empty DeckProviders for new control decks, routed first by name signatures held by no existing decklist (existing routing unchanged) |
| 237 | `5be7a4daa` | 2026-12-24 | TOOLING | n/a | CMake registration of skeleton duel classes per new control deck (31 duel-only files) |
| 238 | `5f952b742` | 2026-12-24 | TEST | identical | Comment/record of pre-routing for 16 new lists + routing test; no code behaviour change in DecisionProviders |
| 239 | `8b41d2ed3` | 2026-12-24 | RULES-FIX | identical | Tap ping damage carries its source: lifelink CR 702.15b, deathtouch CR 702.2b/704.5h, Curiosity draw; null source = old path; Creature Burn unaffected |
| 240 | `a07c8d632` | 2026-12-24 | GOLDFISH-PLAY | identical | Tap ping becomes searched action w/ target pin + provider TapPingTargetCandidates; sound folds keep goldfish enumeration unchanged (face); duel moves |
| 241 | `81fdc2598` | 2026-12-24 | CARD-DATA | identical | New cards Basilisk Collar, Gorgon's Head (equip_grants_deathtouch); no suite deck holds the param |
| 242 | `83d144a78` | 2026-12-24 | CARD-DATA | identical | New card Goblin Sharpshooter (death-untap ping admission) + brackets; new params no suite deck holds |
| 243 | `93e069323` | 2026-12-24 | CARD-DATA | identical | New card Chandra's Spitfire (opp_noncombat_damage_self_pump_power) + GoldFishRunner stamp; no suite holder |
| 244 | `fe7d6150d` | 2026-12-24 | CARD-DATA | identical | New card Master of Cruelties: attacks-alone (CR 508.1c) in AttackWith + set-life trigger; param-gated, no suite deck |
| 245 | `29e9d664a` | 2026-12-24 | CARD-DATA | identical | New card Ajani Vengeant (freeze / damage+gain / destroy lands effects); no suite deck holds the effects |
| 246 | `78ea8c072` | 2026-12-24 | CARD-DATA | identical | New card Sorin the Mirthless (searched look-take pay life, vampire token); no suite deck holds the effects |
| 247 | `9bddfffa0` | 2026-12-24 | CARD-DATA | identical | New card Ob Nixilis Reignited (draw/lose, destroy creature, emblem); Player field folded in keys; no suite holder |
| 248 | `7a1dbe320` | 2026-12-24 | CARD-DATA | identical | New card Narset, Parter of Veils (opponent draw cap + searched look_take_dig); "-Name" filter byte-identical for existing |
| 249 | `21af5c80c` | 2026-12-24 | TOOLING | n/a | CI fix: sizeof(GameState) tripwire 1896 -> 1920 in Dominance.h |
| 250 | `f622e7c88` | 2026-12-25 | HOOK-OFF+TEST | identical | CI fixes: PG5 deathtouch-equip exemption vs live opponent only; Sharpshooter self-target clause (superseded by 2a44ef2ae); Master test reads idle append |
| 251 | `2a44ef2ae` | 2026-12-25 | ENGINE-FIX | identical | Reverts lossy Sharpshooter victim!=pinger prune from f622e7c88 (legal line kept); no suite deck holds Sharpshooter |
| 252 | `8cbc7f8d7` | 2026-12-24 | RULES-FIX | unknown | Creature removal destroy now runs dies cascade, exile fires leave triggers (CR 603.6c/700.4); Swords/Path/Push held by 6 suite decks |
| 253 | `73ea43c1f` | 2026-12-24 | RULES-FIX | identical | Dynamic burn amount (Skred snow count) reads the caster not the active player; Skred NeverCast in Snow, main-phase unchanged |
| 254 | `a5e15263f` | 2026-12-24 | ENGINE-FIX | identical | Skred target: in-window greedy FindBurnKillTarget deleted, searched fixed-burn pin per creature; Snow NeverCasts Skred (human play changes) |
| 255 | `81e09e3ca` | 2026-12-24 | CARD-DATA | identical | New cards Go for the Throat, Rend Flesh (any-MV / nonartifact / non-subtype removal params) |
| 256 | `8ddfa1995` | 2026-12-24 | CARD-DATA | identical | New cards Consuming Corruption, Ire of Kaminari (caster-based dynamic burn params); existing decks byte-identical |
| 257 | `80b7de4bb` | 2026-12-24 | CARD-DATA | identical | New card Mutilate (all creatures -X/-X per Swamp) via shared Toxic Deluge sweep; param-gated |
| 258 | `d765fd3a0` | 2026-12-24 | CARD-DATA | identical | New card Flow of Knowledge (draw per Island); SpellDrawCount gains controller arg (default active); gated on new param |
| 259 | `2bd98aa75` | 2026-12-24 | CARD-DATA | identical | New card Timely Reinforcements (two intervening conditions in ApplyCastCreatesTokens); gated on new params |
| 260 | `6935b68a8` | 2026-12-24 | CARD-DATA | identical | New card Approach of the Second Sun; Player::named_recast_casts folded only when nonzero; sizeof tripwires updated |
| 261 | `81142bffe` | 2026-12-24 | CARD-DATA | identical | New card Imperial Recruiter (tutor_max_power on existing searched tutor axis) |
| 262 | `5313f6ea7` | 2026-12-24 | CARD-DATA | identical | New card Debt to the Deathless (drain X, X searched; GenericProvider XCandidates for this param only) |
| 263 | `755b89c77` | 2026-12-24 | CARD-DATA | identical | New card Increasing Ambition (flashback two-card tutor package axis); empty package for every other gy cast |
| 264 | `b50b854be` | 2026-12-24 | CARD-DATA | identical | New card Creeping Renaissance (searched chosen type pin); PushGyCastWithVariants helper |
| 265 | `3ef1dc103` | 2026-12-24 | CARD-DATA | identical | New card Pack Hunt (target name class searched pin) |
| 266 | `1f3814132` | 2026-12-24 | CARD-DATA | identical | New cards Silundi Vision, Peer Through Depths (cast look-take dig on ETB-dig axis) |
| 267 | `33c07b51c` | 2026-12-24 | ENGINE-FIX | moves-GT | Image/Protege copy source was greedy highest-power pick in window -> searched CopyRankPin variants; moves Merfolk, Breaching Dragonstorm (static audit) |
| 268 | `3b6473f3c` | 2026-12-24 | RULES-FIX | identical | Enter-as-copy no longer copies source's layer-4 type-static grants (CR 707.2/613.1d); no suite deck holds Image+Opalescence |
| 269 | `aca9bc14e` | 2026-12-24 | RULES-FIX | identical | Counted landfall payload reads board as land entered (CR 603.3b; Karoo bounce, fetch crack); armed only with counted watcher, none in suite |
| 270 | `d8b3aa781` | 2026-12-24 | ENGINE-FIX | unknown | Drop re-arm pass cap no longer binds while a land drop is open (6th+ land unfindable w/ Azusa/Explorations); EE/Maze's End likely identical |
| 271 | `14d68dd36` | 2026-12-24 | RULES-FIX | identical | Cumulative upkeep age counters go through counter doubler (Doubling Season, CR 122.1/614); no suite deck holds both |
| 272 | `9ae8f067b` | 2026-12-24 | CARD-DATA | identical | New card Field of the Dead; provider landfall signature excludes LAND carriers (only Field has landfall_creates_tokens on a land) |
| 273 | `d78c8c3a4` | 2026-12-24 | CARD-DATA | identical | Type-filtered enter-as-copy plumbing (Copy Artifact); EntersAsCopy() replaces two-flag gate, byte-identical for Image/Protege |
| 274 | `c0111ec03` | 2026-12-24 | CARD-DATA | identical | New cards Copy Artifact, Sculpting Steel; rollout noncreature enter branch does the copy swap; suite byte-identical |
| 275 | `82499db88` | 2026-12-24 | CARD-DATA | identical | New card Nightmare (pt_equals_lands_you_control_subtype); param-gated |
| 276 | `0f319c295` | 2026-12-24 | CARD-DATA | identical | New cards Phyrexian Arena, Squee, Assemble the Legion (upkeep triggers both worlds); param-gated |
| 277 | `c18d6279c` | 2026-12-24 | CARD-DATA | identical | New card Alhammarret's Archive: draw_doubler in the draw primitive + lifegain_multiplier; param-gated |
| 278 | `5a4190f22` | 2026-12-24 | CARD-DATA | identical | New card Murmuring Bosk (tap_painless_produces + Treefolk reveal entry); every other land byte-identical |
| 279 | `e8ceb759c` | 2026-12-24 | CARD-DATA | identical | Five new PermAbilityModes for Shrine/Ratchet Bomb/Tormod's Crypt/Aetherflux; every path gated on new params |
| 280 | `f353569ae` | 2026-12-24 | CARD-DATA+TEST | identical | New card Shrine of Burning Rage + tests |
| 281 | `65b3f2941` | 2026-12-24 | CARD-DATA+TEST | identical | New card Ratchet Bomb + tests |
| 282 | `bd41eb8e8` | 2026-12-24 | CARD-DATA+TEST | identical | New card Tormod's Crypt + tests (searched target player, empty/empty identity fold) |
| 283 | `e161d2958` | 2026-12-24 | CARD-DATA+TEST | identical | New card Aetherflux Reservoir + tests |
| 284 | `9912dd4fc` | 2026-12-24 | GOLDFISH-PLAY | identical | Sound fold: never offer Aetherflux 50-life payment leaving life <= 0; no suite deck holds Aetherflux |
| 285 | `754b84fab` | 2026-12-24 | CARD-DATA | identical | New card Atemsis, All-Seeing: loot on TapDraw route + hand-MV alt-win in shared combat core; param-gated |
| 286 | `94ab4576d` | 2026-12-24 | CARD-DATA | identical | New card Thalia and The Gitrog Monster: searched attack-trigger sacrifice on fling pin, extra land drop; param-gated |
| 287 | `6522839ee` | 2026-12-24 | CARD-DATA | identical | Lashwrithe WIP: +1/+1-per-Swamp equip scaler and living weapon engine; no card yet |
| 288 | `ef398948d` | 2026-12-24 | CARD-DATA+RULES-FIX | identical | Lashwrithe Phyrexian equip cost; rollout ApplyEquip sweeps 0-toughness prior host (CR 704.5f) only when it would die; equip_cost gated |
| 289 | `fe84671bd` | 2026-12-24 | ENGINE-FIX | moves-GT | Vial put of Phantasmal Image resolved copy source by greedy heuristic -> searched named/decline/rank variants; moves Merfolk smoke/regression rows |
| 290 | `bc384f641` | 2026-12-24 | TEST | n/a | CI fixes: Field of the Dead landfall keys classified SelfGuard (Blood Sun inventory); fastbond + E12 tests follow E13 |
| 291 | `3d7b3bf91` | 2026-12-24 | CARD-DATA | identical | P1a typed destroy-target route (DestroyTargetSpec, searched target, fizzle CR 715.4) + 10 new cards (none in suite); FoV legality delegates byte-identical |
| 292 | `5a11e53cc` | 2026-12-24 | TEST | n/a | Doctests for P1a typed destroy-target route |
| 293 | `4d4e229c2` | 2026-12-24 | ENGINE-FIX | moves-GT | Shriekmaw/Acidic Slime mandatory ETB destroy target was a provider pick in window -> searched identity classes (non-duel); moves Prevent Damage |
| 294 | `fe8ba94ac` | 2026-12-24 | TOOLING | n/a | CI fix: SigBucket gains back() (MSVC C2039) |
| 295 | `0958bfb27` | 2026-12-25 | CARD-DATA | identical | P1b engine: Strip Mine/Wasteland, Sylvok Replica, Gorilla Shaman destroy activations, searched target; new params, no suite deck holds them |
| 296 | `614a1f680` | 2026-12-25 | CARD-DATA | identical | P1b combat destroy triggers (Trygon, Deus, Sword of Sinew) via combat pin bits 12-15; pre-P1b pins byte-identical |
| 297 | `40050de12` | 2026-12-25 | CARD-DATA | identical | New cards Strip Mine, Wasteland, Gorilla Shaman, Sylvok Replica, Trygon Predator, Deus of Calamity, Sword of Sinew and Steel |
| 298 | `51188594e` | 2026-12-25 | GOLDFISH-PLAY | identical | Provider rule (order only): DestroyTargetOptions sorts opposing fetchland last; reaches only typed destroy route, no suite deck; USER question |
| 299 | `0bc745b7f` | 2026-12-25 | ENGINE-FIX+GOLDFISH-PLAY | moves-GT | Fulminator/Farm Animals sac-outlet destroy target searched; activation now offered vs goldfish's real lands; moves Landfall Elementals, Martyr LG (static audit) |
| 300 | `81bbc725c` | 2026-12-25 | TEST | n/a | Doctest test_ctl_p1b.cpp + CMake registration |
| 301 | `8e7b07609` | 2026-12-24 | RULES-FIX | identical | P9 regeneration shield core (CR 701.15) at every destroy/lethal-damage chokepoint; nothing grants a shield yet |
| 302 | `e63ad5c74` | 2026-12-24 | RULES-FIX | identical | Kami of False Hope's combat prevention yields to "damage can't be prevented" (CR 615.12); sources only in RW Burn/Red Elementals |
| 303 | `7fcdb22a8` | 2026-12-24 | DUEL-ONLY-IN-SHARED+RULES-FIX | identical | Regen removes from combat (CR 701.15b); ctrlblock::RegenerationAbilities (Blocking.cpp) + duel menus; ctrl_block 0 in goldfish |
| 304 | `774bfe15f` | 2026-12-24 | HOOK-OFF | identical | Regen shield folded into temp_evasion mirror keys/equality; all nonzero-gated, no shield = byte-identical keys |
| 305 | `cb8d7ef78` | 2026-12-24 | CARD-DATA | identical | P2 destroy-all engine (ResolveDestroyAll, Elspeth, Porphyry) + duel predicates; gated on params no existing card sets |
| 306 | `00b677d46` | 2026-12-24 | CARD-DATA | identical | New cards Wrath of God, Day of Judgment, Jokulhaups, Ruination, Elspeth Sun's Champion, Porphyry Nodes |
| 307 | `563613960` | 2026-12-24 | TEST | n/a | P2 tests + Farewell exile-mode bodies (not wired, no card entry) |
| 308 | `818a42a6e` | 2026-12-24 | CARD-DATA+HOOK-OFF | identical | P11 CastLocked predicate at every cast route + per-player lock masks (folded when nonzero); Orim's Chant; byte-identical for existing decks |
| 309 | `2d30172f9` | 2026-12-24 | HOOK-OFF | identical | Ranger-Captain noncreature lock routed through CastLocked (free casts honoured); flag set only by duel responder -> goldfish/control identical |
| 310 | `221964a26` | 2026-12-24 | RULES-FIX | identical | Kicked cast books PRINTED mana value in executor + duel facts (CR 202.3); folded only for deck_reads_mv_cast decks, goldfish GT byte-identical |
| 311 | `58a96ab3c` | 2026-12-24 | TEST | n/a | P11 unit tests (cast lock, E18, E19) |
| 312 | `86f139627` | 2026-12-25 | CARD-DATA | identical | CI fix: Orim's Chant drops unknown 'Kicker' keyword (loader threw) |
| 313 | `e22cf38bf` | 2026-12-24 | CARD-DATA | identical | P10 grandeur core (CR 702.103) PermAbilityModes + PayGrandeurCost; new params, byte-identical for existing |
| 314 | `d6bedd2d1` | 2026-12-24 | CARD-DATA | identical | New cards Linessa, Korlash; Oriss bracket; viewer manifest + control classes |
| 315 | `0b52ce719` | 2026-12-24 | TEST | n/a | P10 grandeur unit tests |
| 316 | `5f76272bd` | 2026-12-24 | CARD-DATA | identical | Opponent-discard CardParams + new cards Hymn, Mind Twist, Thoughtseize, Inquisition, Syphon Mind |
| 317 | `3d7d25d0c` | 2026-12-24 | GOLDFISH-PLAY | identical | Free-turn lock trait/veto for opponent discard (USER Q6 defaults); inert, no existing card sets the params |
| 318 | `1455fb656` | 2026-12-24 | CARD-DATA | identical | Opponent discard resolvers (seeded random, searched reveal-pick, target player searched); new-card params only |
| 319 | `7be952fbc` | 2026-12-24 | TEST | n/a | P20 unit tests + include/comment |
| 320 | `1574f2d25` | 2026-12-24 | ENGINE-FIX | identical | Plan dedup folded Thoughtseize/Inquisition per-name picks into one; key #OD in both signatures (param-gated, new cards) |
| 321 | `2e191ee4c` | 2026-12-25 | HOOK-OFF | identical | Central LoseLife/PayLife/CanPayLifeNow (CR 119.8) + GameState::turn_player_locks; inert while locks == 0 (only Everybody Lives! sets) |
| 322 | `ff8909fe6` | 2026-12-25 | HOOK-OFF | identical | Mechanical: 84 raw life decrements -> LoseLife/PayLife; byte-identical while turn_player_locks == 0 |
| 323 | `572b30424` | 2026-12-25 | HOOK-OFF | identical | Can't lose/can't win the game this turn lock (CR 704.5b draw-loss under lock); byte-identical with turn_player_locks == 0 |
| 324 | `42cfc6e66` | 2026-12-25 | HOOK-OFF | identical | CR 119.8: player who can't lose life can't pay life (shock/fetch payments via PayLife); byte-identical with no lock |
| 325 | `c83ce43f4` | 2026-12-25 | CARD-DATA | identical | New card Everybody Lives! (Boros Control) sets the P3 locks; player hexproof partial; no suite deck holds it |
| 326 | `ab01c6d81` | 2026-12-25 | TEST | n/a | P3 unit tests (helper identity, locks, CR 119.8, Everybody Lives!) |
| 327 | `2dfb2664d` | 2026-12-25 | HOOK-OFF | identical | CR 119.8 follow-up: passive opponent fetch gate checks CanPayLifeNow; CrackFirstSources uses its own state var; inert without lock |
| 328 | `05e063a69` | 2026-12-25 | CARD-DATA | identical | P6 graveyard land-drop source (Crucible) threaded through TurnSolver/LandPlay/logger; param-gated, no suite deck holds it |
| 329 | `f29251239` | 2026-12-25 | ENGINE-FIX | identical | Position keys fold graveyard land names under play-from-graveyard permission (soundness); bit clear on every existing deck |
| 330 | `bb2b0242e` | 2026-12-25 | CARD-DATA | identical | P6 executor twins + main.cpp landgy= / JSON for graveyard land drop |
| 331 | `382556602` | 2026-12-25 | TOOLING | n/a | Viewer: graveyard land drop (landgy=) in index.html / linebuild.js |
| 332 | `0fa7050e3` | 2026-12-25 | CARD-DATA | identical | Icetill Explorer landfall self-mill (landfall_mill_self); inert for existing decks |
| 333 | `926c51bed` | 2026-12-25 | CARD-DATA | identical | New cards Crucible of Worlds, Icetill Explorer |
| 334 | `d4c77423a` | 2026-12-25 | TOOLING | n/a | Comment only: Kaldring graveyard play premise audited |
| 335 | `84d051e27` | 2026-12-25 | TEST | n/a | P6 unit tests + MtgTestSeam addition |
| 336 | `abf97e4bb` | 2026-12-24 | CARD-DATA+ENGINE-FIX | unknown | New cards Muddle/Foil/Academy Ruins/Witch's Cottage/Jwari; EquivalenceDiscovery no longer merges goldfish_inert card w/ live MDFC land face |
| 337 | `e6a3f4f1d` | 2026-12-24 | TEST | n/a | W1-5 unit tests |
| 338 | `b0cf3bb7f` | 2026-12-24 | HOOK-OFF | identical | Duel AnswerOptions reads answered spell's X (Option::spell_x, stays 0 outside duel); cards.json bracket only |
| 339 | `b242d572a` | 2026-12-24 | CARD-DATA | identical | P4 modal mode-mask core (ModalPlan/ModalSpell, CR 700.2) both worlds; gated on modal_modes, no card sets it yet |
| 340 | `9ec75331f` | 2026-12-24 | RULES-FIX+CARD-DATA | identical | CR 601.2f: entwine {2} was added after reductions; EXISTING goldfish card changed: Tooth and Nail +entwine_cost (Jumbo Cactuar, no reducer: identical) |
| 341 | `64ac13d3e` | 2026-12-24 | CARD-DATA | identical | new cards: Cryptic Command, Archmage's Charm, Sublime Epiphany, Dawn Charm, Promise of Power, Farewell; no existing card changed |
| 342 | `273dd3a8a` | 2026-12-24 | TEST | n/a | P4 unit tests (test_ctl_p4.cpp) + CMake entry + seam CastModalFromHand |
| 343 | `5f29431af` | 2026-12-24 | GOLDFISH-PLAY | identical | NEW-MECHANIC: graveyard-cast route (flashback riders, Snapcaster, aftermath); EmitGyCastVariants keeps base action if not modal/burn: identical |
| 344 | `d928c1915` | 2026-12-24 | GOLDFISH-PLAY | identical | NEW-MECHANIC: Snapcaster grant resolution (CR 603.3d), Gearhulk recast pins; param-gated, no existing card |
| 345 | `be24e65fb` | 2026-12-24 | GOLDFISH-PLAY | identical | NEW-MECHANIC: Gearhulk recast both worlds, Snapcaster/Gearhulk searched variants, signature keys default on pre-P5 casts; param-gated |
| 346 | `76f98f320` | 2026-12-24 | GOLDFISH-PLAY | identical | NEW-MECHANIC: delve (Treasure Cruise) cost helpers + searched count/exile multiset, both worlds; param-gated (delve) |
| 347 | `ea35f1f04` | 2026-12-24 | GOLDFISH-PLAY | identical | NEW-MECHANIC: Commit // Memory (fixed-depth tuck, wheel, aftermath link check); OffersTuckRemovalCast default true only for aftermath cards |
| 348 | `1db6cefd5` | 2026-12-24 | CARD-DATA | identical | new cards: Snapcaster Mage, Torrential Gearhulk, Treasure Cruise, Commit // Memory, Memory; divergence allowlist + audit rows |
| 349 | `a2152e1e8` | 2026-12-24 | TEST | n/a | P5 unit tests (test_ctl_p5.cpp) + seam CastWithRidersForTest |
| 350 | `2ec254123` | 2026-12-24 | TOOLING | n/a | Dominance.h size-history comment for flashback_grants; duel wire field is in a duel file |
| 351 | `05f0b1d9b` | 2026-12-25 | TOOLING | n/a | GameState layout: flashback_grants moved after an int so sizeof assert = 1920 on MSVC+GCC; no logic |
| 352 | `2cc644221` | 2026-12-25 | ENGINE-FIX | identical | fix on new P5 code: fixed-depth tuck (Commit) now enters the {X} tuck emitter block; every existing tuck card has {X} |
| 353 | `f8aa77406` | 2026-12-24 | GOLDFISH-PLAY | identical | NEW-MECHANIC: opponent-choice packages (Intuition/Gifts/FoF), OpponentChoice.h W0 policy (USER Q default), duel t_real_pick hook; param-gated |
| 354 | `b31a4a1e3` | 2026-12-24 | CARD-DATA | identical | new cards: Intuition, Gifts Ungiven, Fact or Fiction + viewer wiring (dragon/dig panels, DECISIONS.md) |
| 355 | `edba7fe10` | 2026-12-24 | TEST | n/a | P8 unit tests (test_ctl_p8.cpp) |
| 356 | `a0adadcdd` | 2026-12-24 | GOLDFISH-PLAY | identical | byte-identical refactor: one spell-cost-reducer predicate family (24 TurnSolver sites, ManaPayment, StampDeckTraits); imprint clause 0 on all cards |
| 357 | `ea5c21fb1` | 2026-12-24 | ENGINE-FIX | identical | no-greedy: PushFreeCast honours a searched free-cast burn target + scry pin (was menu front); static audit: no suite free-cast route reaches a burn spell |
| 358 | `b3c5fd2c4` | 2026-12-24 | GOLDFISH-PLAY+CARD-DATA | identical | NEW-MECHANIC: Anvil reducer clause + shared per-permanent hand imprint, searched; new cards Isochron Scepter, Semblance Anvil |
| 359 | `3174ee3bf` | 2026-12-24 | GOLDFISH-PLAY | identical | NEW-MECHANIC: Isochron Scepter copy-cast activation (StackEntry::cast_copy, CR 707.12); offered only with an imprint; duel wire field in duel file |
| 360 | `9cddb6b30` | 2026-12-24 | TEST | n/a | P13 unit tests (test_ctl_p13.cpp) |
| 361 | `9607c7f1f` | 2026-12-25 | GOLDFISH-PLAY | identical | provider rule: generic CastOrderRank puts an imprint reducer (Anvil) at 7, before subtype reducers (8); param-gated. Touches USER-owned cast order |
| 362 | `57395ac2d` | 2026-12-24 | GOLDFISH-PLAY | identical | NEW-MECHANIC: generic Isochron copy cast (CR 707.12) + spell replicate (CR 707.10, spell_replicate_cost); fixes P13 copy variants deduping in plan sigs |
| 363 | `160fa3690` | 2026-12-24 | CARD-DATA | identical | new card: Shattering Spree (spell_replicate_cost {R}) + audit manifest row |
| 364 | `44300a453` | 2026-12-24 | TEST | n/a | P12 unit tests + seam CastReplicatedFromHand; P13 test fixes |
| 365 | `9cdafef6e` | 2026-12-24 | GOLDFISH-PLAY | identical | NEW-MECHANIC: spell_copy_pins producer list in both worlds (hook for P19/Jaya); only new copy cards produce pins |
| 366 | `c6db5ec4a` | 2026-12-24 | GOLDFISH-PLAY | identical | perf: replicate post-pass checks the FV pin before the def lookup (hot path in CollectActions) |
| 367 | `222a2a8d2` | 2026-12-24 | GOLDFISH-PLAY+CARD-DATA | identical | NEW-MECHANIC: enchant-player Auras (CR 303.4a), Curse PT in layer 7c, SBA fast path widened behind deck_has_player_auras stamp (also set by Garth); new cards |
| 368 | `9ba3f2c28` | 2026-12-24 | TEST | n/a | P14 unit tests (test_ctl_p14.cpp) |
| 369 | `6d5c2fbdc` | 2026-12-24 | CARD-DATA | identical | new cards: Humility, Living Plane, Mycosynth Lattice, Liquimetal Coating/Torque, Urborg, Yavimaya + params (no reader yet, default off) |
| 370 | `e0a33ab86` | 2026-12-24 | GOLDFISH-PLAY | identical | NEW-MECHANIC: layers 4/6/7b + timestamps (CR 613.7), Humility twins, land sickness (CR 302.6); every branch gated on deck_ctl_layers stamp / P15 param |
| 371 | `ba6b842e8` | 2026-12-24 | GOLDFISH-PLAY | identical | NEW-MECHANIC: Liquimetal TapGrantArtifact searched target (already-artifact targets excluded: sound fold); param-gated |
| 372 | `73fd1d754` | 2026-12-24 | TEST | n/a | P15 unit tests (test_ctl_p15.cpp) |
| 373 | `968860f45` | 2026-12-24 | TOOLING | n/a | sizeof(Permanent) assert 336 -> 344 (Dominance.h + DuelWire); fields already folded; no logic |
| 374 | `dd287cb28` | 2026-12-25 | ENGINE-FIX | identical | fix on new P15 code: Humility ability-loss twins built after the card loop (were built over empty m_cards); no existing card has a twin reader |
| 375 | `14387cf88` | 2026-12-24 | CARD-DATA | identical | new cards: Pithing Needle, Karn the Great Creator; CardDefinition::nonmana_activation derived at load (no engine reader yet) |
| 376 | `6a0ad5d3f` | 2026-12-24 | GOLDFISH-PLAY | identical | NEW-MECHANIC: single ActivationBlocked predicate at every activation site (mana payer, LandPlay, Combat); all readers behind deck_act_statics (0 for old lists) |
| 377 | `e4493c5b4` | 2026-12-24 | GOLDFISH-PLAY | identical | NEW-MECHANIC: Karn +1 (animate artifact, CR 301.5c unattach) and -2 wish, searched variants; param-gated |
| 378 | `b4ac46580` | 2026-12-24 | HOOK-OFF | identical | activation-blocked check in duel responder menus (duel files) + PerformWaveOpalSweep in SpellEffects.h; blocked only behind deck_act_statics |
| 379 | `5b517574e` | 2026-12-24 | TEST | n/a | P16 unit tests (test_ctl_p16.cpp) |
| 380 | `a9cb0ae30` | 2026-12-24 | GOLDFISH-PLAY | identical | NEW-MECHANIC glue: Overwhelming Splendor activation lock in the P16 predicate (kActStaticPlayer stamp); new cards only |
| 381 | `5010e4314` | 2026-12-24 | TOOLING | n/a | Dominance.h GameState size note (+0 bytes); comment only |
| 382 | `0460f3115` | 2026-12-25 | ENGINE-FIX | identical | no-greedy: DoTH upkeep axis beyond 4 ordinals took provider pick in-window; extension pin (doth_put_ext); Creature Giving <=4 ordinals: suite identical |
| 383 | `c2b54da14` | 2026-12-25 | GOLDFISH-PLAY | identical | NEW-MECHANIC: own-upkeep trigger set + searched order (CR 603.3b), Paradox Haze extra upkeeps, One Ring; gated on params no existing card sets |
| 384 | `cafd0f0cb` | 2026-12-25 | CARD-DATA | identical | new cards: Ivory Tower, Venser's Journal, Land Tax, The One Ring, Well of Lost Dreams, Scroll Rack (deferred); Paradox Haze note; none in decks/ |
| 385 | `a5b546a8f` | 2026-12-25 | TEST | n/a | P17 unit tests (test_ctl_p17.cpp) |
| 386 | `bbd444f2d` | 2026-12-25 | GOLDFISH-PLAY | identical | NEW-MECHANIC glue: Porphyry Nodes upkeep destroy via P2 resolver, tie searched on upkeep axis; Nodes in no decks/ list (oracle note only changed) |
| 387 | `f856e5fbf` | 2026-12-25 | GOLDFISH-PLAY | identical | NEW-MECHANIC: searched reanimation target route (Reanimate/Animate Dead/Dance/Rites, CR 608.2b); +generic CastOrderRank tier 21 (USER-owned, proposed) |
| 388 | `3b31de02d` | 2026-12-25 | ENGINE-FIX | identical | no-greedy: Unearth target (greedy ReanimateTargetIndex) -> P7 searched pin; Fluctuator static audit = identical, NOT yet confirmed by a compile/smoke |
| 389 | `ea6d69467` | 2026-12-25 | CARD-DATA | identical | new cards: Reanimate, Animate Dead, Dance of the Dead, Unburial Rites, Buried Alive (inert), Soul of Innistrad (body) |
| 390 | `aa120a22b` | 2026-12-25 | TEST | n/a | P7 unit tests (test_ctl_p7.cpp) |
| 391 | `970025c90` | 2026-12-25 | ENGINE-FIX | identical | fix on new P7 code: reanimation Auras kept out of creature-host Aura injectors (illegal target class); new cards only |
| 392 | `b40400dc2` | 2026-12-25 | TOOLING | n/a | MSVC compile fix: SigBucket gains back() for #RA pin suffix |
| 393 | `f3ca91a59` | 2026-12-25 | GOLDFISH-PLAY | identical | NEW-MECHANIC: P18 CardParams (tap_discard, discard triggers, copy ability cost) + Permanent Monument mode bits folded; param-gated |
| 394 | `d8a9bf509` | 2026-12-25 | GOLDFISH-PLAY | identical | NEW-MECHANIC: madness instants (non-permanent CastFromMadness, pinned burn target) + provider defaults; new cards only |
| 395 | `6b6b0c828` | 2026-12-25 | GOLDFISH-PLAY | identical | NEW-MECHANIC: TapDiscardAbility (Jaya/Plargg), Monument discard trigger, Rings copy; searched both worlds; param-gated |
| 396 | `fbaa21600` | 2026-12-25 | GOLDFISH-PLAY | identical | NEW-MECHANIC: Chandra Ablaze loyalty effects (+1/-2/-7); pins only for @tda/ actions |
| 397 | `7ed864c7a` | 2026-12-25 | CARD-DATA | identical | new cards: Fiery Temper, Violent Eruption, Jaya Ballard, Plargg, Monument to Endurance, Chandra Ablaze, Rings of Brighthearth |
| 398 | `e32acf96f` | 2026-12-25 | TEST | n/a | P18 unit tests (test_ctl_p18.cpp) |
| 399 | `d433c9ee1` | 2026-12-25 | ENGINE-FIX | identical | fix on new P18 code: Chandra -2 madness pin routed to the named card's trigger only |
| 400 | `2e4fc21f1` | 2026-12-25 | GOLDFISH-PLAY | identical | NEW-MECHANIC: splice core (SplicePack, cost, CR 608.2b fizzle, Puppetry, Ascension copy count, no_mana_cost); param-gated |
| 401 | `7539ae4b8` | 2026-12-25 | GOLDFISH-PLAY+CARD-DATA | identical | NEW-MECHANIC: splice pack enumeration priced via ChargeDecisionUnits; new cards Glacial Ray, Psychic Puppetry, Evermind, Wear Away, Pyromancer Ascension |
| 402 | `f45fc3e5c` | 2026-12-25 | GOLDFISH-PLAY | identical | NEW-MECHANIC: splice pack in record/replay + per-cast prepay; only spliced casts |
| 403 | `ec9d10983` | 2026-12-25 | TEST | n/a | P19 unit tests (test_ctl_p19.cpp) + splice-p19 design doc |
| 404 | `50cfcab57` | 2026-12-25 | ENGINE-FIX | identical | merge infrastructure: PermAbilityMode availability bits widened to 128 (PermModeBits, modes passed 64); dead ReanimateGyPin/TypedDestroyGyPin dropped |
| 405 | `cb8ce7cd2` | 2026-12-25 | ENGINE-FIX | identical | no-greedy: flashback-copy prefix fold collapsed Increasing Ambition package variants (W1-3 pin); prefix rule per pin class; pinless names identical |
| 406 | `a3c2f3ea0` | 2026-12-25 | TOOLING | n/a | merge: measured sizeof asserts (GameState 2000, StackEntry 424, Player 224, Permanent 344, Plan 872); FcDiagMembers list; duel wire field |
| 407 | `cb2a76e3e` | 2026-12-25 | ENGINE-FIX | identical | merge wiring for new cards: P2->P9 cant_regenerate, Dawn Charm regenerate via P9 shield, one Farewell exile body, P4 modal casts carry cast_def; GCC test CHECKs |
| 408 | `4b6dd4a90` | 2026-12-25 | ENGINE-FIX | unknown | memory: eager per-instance target fan (Raggadragga/Hullbreaker/Channeler) priced past 4096 clones/list; Boars, Sea Creatures in suite; identical under allowance |
| 409 | `f9675bf77` | 2026-12-25 | TOOLING | n/a | shared touch = CMake only; land counterfactuals in the duel forecast live in duel files |
| 410 | `8bdcc77af` | 2026-12-25 | HOOK-OFF | identical | duel zone wire: GameState::duel_send_zones (set only by ArmCrossSide), NcK t_view_sample hook (null off duel), AIEngine 1-line hook call |
| 411 | `5e54a18af` | 2026-12-25 | HOOK-OFF | identical | GameState duel_lent field for MsgKind::Steal (set only by duel channel code) |
| 412 | `4ec586fa8` | 2026-12-25 | TOOLING | n/a | viewer + DECISIONS.md for duel FoF separation / opp_choice_pick prompts; logic in duel files |
| 413 | `f47a59a2e` | 2026-12-25 | HOOK-OFF | identical | GameEngine CastTrigger site skips a countered trigger; countered only set by a duel S1 trigger window (inert until R3b) |
| 414 | `861ee3b03` | 2026-12-25 | TEST | n/a | W3-MODAL unit tests + P4 duel counts; cards.json oracle-note changes on new cards (Cryptic, Charm, Sublime) |
| 415 | `6e6a1dfb4` | 2026-12-25 | HOOK-OFF | identical | TurnSolver: opp-draw target of new modal cards searched when opponent library dealt; default-OFF lever MTG_MODAL_OPP_DRAW_DECKING_ONLY; no goldfish card |
| 416 | `1ca706089` | 2026-12-25 | HOOK-OFF | identical | Player::casting + exchange fields for the duel response exchange; only duel code sets them; Dominance size note |
| 417 | `8c40669e8` | 2026-12-25 | TOOLING | n/a | shared touch = CMake only; exchange cap-2 window in duel files |
| 418 | `173ceefba` | 2026-12-25 | TOOLING | n/a | DECISIONS.md named deferral (duel exchange) |
| 419 | `3a7d18b41` | 2026-12-25 | TOOLING | n/a | shared touch = CMake only; window_x_op / wire v3 in duel files |
| 420 | `886e0d99f` | 2026-12-25 | TOOLING | n/a | DECISIONS.md R3 deferral status; duel files |
| 421 | `e21621427` | 2026-12-25 | TOOLING | n/a | shared touch = CMake only; human side of the duel exchange in duel files |
| 422 | `e7c01f8c5` | 2026-12-25 | TOOLING | n/a | viewer: duel_priority / tax / follow-up / res_choice prompts, stack panel, priority stops |
| 423 | `b20d17c17` | 2026-12-25 | TOOLING | n/a | viewer priority-stop keys + DECISIONS.md; duel use-after-free fix (R9b replay closure) is in duel files |
| 424 | `9c73fc2ad` | 2026-12-25 | HOOK-OFF | identical | GameEngine ResolveStack AfterCast forecast cast recorder via duelhook::t_fc_cast_record (null off duel) + GameState reaction fields; play-neutral |
| 425 | `693047478` | 2026-12-25 | DUEL-ONLY-IN-SHARED | identical | TurnSolver BoundaryFan react_ odometer axis (~130 lines): our reactions on the notional opponent turn; unpinned = pass, live only in duel lookahead |
| 426 | `046c442f3` | 2026-12-25 | DUEL-ONLY-IN-SHARED | identical | TurnSolver BoundaryFan reaction waves + price, H5 countered-forecast replay (duel_fc_ctr), GameEngine skips struck resolution; ~200 lines; lever default OFF |
| 427 | `257ec0059` | 2026-12-25 | HOOK-OFF | identical | BuildSimKeyBase folds duel_fc_ctr + reaction pin, value-gated (empty off a duel lookahead) |
| 428 | `73368b8c3` | 2026-12-25 | RULES-FIX+CARD-DATA | identical | CR 702.21a ward settled at targeting resolution (Ward.h); EXISTING cards +ward params (Kitesail, Moonrage, Raubahn, Hydra, Koma, Leviathan); opp-only |
| 429 | `07d19c6c2` | 2026-12-25 | RULES-FIX | identical | CR 702.89a umbra armor at the shared destroy chokepoint (DestroyRemoveTogether); goldfish: no deck destroys its own umbra-armoured creature |
| 430 | `fed0a8ff8` | 2026-12-25 | HOOK-OFF | identical | counterable S1 trigger sites (CR 701.5a) in GameEngine/LandSearch/SpellEffects; trig_mask 0 and countered never set outside duel windows |
| 431 | `66b7ba26f` | 2026-12-25 | TEST | n/a | W3-TRIG unit tests (ward, umbra, trigger-window scaffold) + DECISIONS.md deferrals |
| 432 | `17ed53f05` | 2026-12-25 | RULES-FIX | identical | ward review: pay via TapForCostDirect + rollback, per-effect pay/decline soundness, O-Ring decline vs opposing ward target; countered land-search keeps pin |
| 433 | `516c49a77` | 2026-12-25 | CARD-DATA | identical | new card: Teferi, Mage of Zhalfir + creature_cards_you_own_have_flash param + core/FlashGrant.h predicate (duel reader only) |
| 434 | `70492a718` | 2026-12-25 | TOOLING | n/a | shared touch = CMake only; own-state instant EOT window + flash grant readers in duel files |
| 435 | `54596fc40` | 2026-12-25 | HOOK-OFF | identical | FireBounceTriggerInstance declines under duelhook::t_offturn_own_cast (set only in duel responder casts); Brinelin put unsupported in duel |
| 436 | `8410fd38e` | 2026-12-25 | HOOK-OFF+CARD-DATA | identical | Maze of Ith: Permanent::maze_shield_eot read in combat damage/block projections, set only by duel windows; new card Maze of Ith |
| 437 | `94638f468` | 2026-12-25 | TEST | n/a | W3-OFF unit tests + OffTurnLanded.h macros |
| 438 | `270508eb2` | 2026-12-25 | HOOK-OFF | identical | Maze untap kept through late declaration tap (Combat.cpp), maze_shield_eot folded nonzero-gated in keys; duel levers default OFF in duel files |
| 439 | `a8d45e6b9` | 2026-12-25 | TOOLING | n/a | sizeof(Permanent) == 344 assert comments |
| 440 | `96cf8e024` | 2026-12-25 | ENGINE-FIX | identical | no-greedy: combat destroy rank fanned also over dig/proliferate-pinned plans (Trygon/Deus/Sword); no suite deck holds those cards (static) |
| 441 | `1adf4e2bd` | 2026-12-25 | ENGINE-FIX | identical | no-greedy on new P17 code: Well of Lost Dreams X menu decided in base-128 digits, not clamped at 128/256; menus <=128 unchanged |
| 442 | `c5f99cd14` | 2026-12-25 | RULES-FIX | identical | CR 701.19b: Curse of Misfortunes search may fail to find (shuffle-only last menu entry); new card only |
| 443 | `ccc352f46` | 2026-12-25 | ENGINE-FIX | identical | no-greedy on new P18 code: Chandra Ablaze -2 searches every madness trigger of the wheel, priced past the old fan |
| 444 | `b919465fb` | 2026-12-25 | RULES-FIX | identical | CR 701.15c: Pillage destroy ignores a regeneration shield (destroy_target_no_regenerate); Pillage only in Red Land Destruction (not in suite) |
| 445 | `24662a141` | 2026-12-25 | ENGINE-FIX | identical | no-greedy: trigger-pin ext; 2nd+ combat destroy trigger + Monument cleanup modes searched, priced; -1 default value-gated; no suite deck has them |
| 446 | `fa7e28ae4` | 2026-12-25 | ENGINE-FIX | unknown | no-greedy: DoTH put menu >128 as digits; Garruk's Harbinger dig product past 27 caps priced (Beasts in suite); multi-digit cleanup discard (any deck, hand >8) |
| 447 | `c2f948ec9` | 2026-12-25 | RULES-FIX | identical | CR 701.15c: Jaya cant_regen_this_turn + Terror no-regenerate (Garth copy via shared destroy chokepoint); Garth Terror never enumerated: no shipped game moves |
| 448 | `33a6ec7a0` | 2026-12-24 | DUEL-ONLY-IN-SHARED | identical | Blocking.cpp AttackerBlockAnswer + Combat.cpp AttackerAnswerModel (Parallax Wave answer to blocks), gated on s.duel_hex_search; finished by 5ea8d3e5a |
| 449 | `5ea8d3e5a` | 2026-12-25 | DUEL-ONLY-IN-SHARED | identical | Wave attack compile-verified: Combat.cpp comment on fixed lookahead policy; unsound menu prune removed in duel files; 8 EE games identical |
| 450 | `ea0660df9` | 2026-12-25 | RULES-FIX+HOOK-OFF | identical | Phantasmal Image becomes-target sacrifice at one PermanentBecomesTarget point (Merfolk never targets own); human duel attack via duelhook::t_human_attack |
| 451 | `87363a1d4` | 2026-12-25 | ENGINE-FIX | unknown | explicit-order plans no longer strand Silvergill Adept's reveal cost or prepay for the refused cast (executor+rollout); Merfolk in suite |
| 452 | `9051df620` | 2026-12-25 | TOOLING | n/a | viewer menu labels for unpinned copy entrant + Vial-put copy variants (main.cpp); viewer_protocol_check strips suffix |
| 453 | `f3bfff606` | 2026-12-25 | TOOLING | identical | Duel FoV human-menu pin filter (DestroyUpToArtEnchPinIllegalOn) judges not-yet-entered pins as they'd enter; human menu only, search unchanged |
| 454 | `dbd00f897` | 2026-12-25 | RULES-FIX+HOOK-OFF | unknown | Phantasmal Image sacrificed when targeted (CR 603.2/603.3) via SpellTargetsBecomeTargets in ResolveStack; inert w/o an Image; duel Option::target_numbers hook |
| 455 | `c8b41deb0` | 2026-12-25 | RULES-FIX | unknown | unpinned ResolveDirectDamage with every target gone resolves no riders (lifegain, draw, scry, Chain Lightning) - CR 608.2b; goldfish needs a vanished target |
| 456 | `7b467c789` | 2026-12-25 | HOOK-OFF | identical | discard forced on non-active player ranks THAT player's hand; inert: controller==active on every goldfish call (msg: byte-identical) |
| 457 | `235f90c85` | 2026-12-25 | TEST | n/a | unit tests for duel sweep 2 fix 4 findings 1-4, 7 |
| 458 | `aacd21b2c` | 2026-12-25 | GOLDFISH-PLAY+HOOK-OFF | identical | NEW-CARD P26 curses (enchanted-player upkeep, Fool's Wisdom draw hook, madness player target); gated deck_has_player_auras/new params; duel via g_duel_life_real |
| 459 | `234cd3843` | 2026-12-25 | GOLDFISH-PLAY | identical | provider prune OffersDiscardSelfTarget admits self target when a madness card is in hand (adds lines); no suite deck holds both |
| 460 | `4ca79b5d3` | 2026-12-25 | CARD-DATA | identical | new cards: Curse of Thirst, Cruel Reality, Curse of Surveillance, Curse of Fool's Wisdom, Curse of Unbinding, Supreme Verdict + scryfall rows |
| 461 | `f5e697a41` | 2026-12-25 | TEST | n/a | P26 unit tests (test_ctl_p26.cpp) + CMake entry |
| 462 | `de8ae6e03` | 2026-12-25 | CARD-DATA | identical | new cards (existing params only): Glacial Fortress, Raffine's Tower, Spara's HQ, Great Furnace, Cunning Wish, Exclude, Evacuation; tests |
| 463 | `820421dc6` | 2026-12-25 | ENGINE-FIX | identical | Karn, the Great Creator -2 wish deck now gets its sideboard dealt (DefWishesFromSideboard); only Artifact Destruction/Confusion hold Karn (no suite deck) |
| 464 | `9b621281e` | 2026-12-25 | CARD-DATA | identical | new CardParams + cards/scryfall rows: Starstorm, Impulse, Sphinx's Revelation, Comet Storm, Karn's Bastion, Drown in Dreams, Expansion//Explosion |
| 465 | `d07c2a602` | 2026-12-25 | RULES-FIX | identical | transmute exact-MV tutor filter reads split card combined MV (CR 709.4); no suite deck holds a split card |
| 466 | `7667afcd1` | 2026-12-25 | GOLDFISH-PLAY | identical | NEW-CARD Starstorm x_damage_all_creatures, X searched; joins sweeper soundness readers; param-gated (no existing card sets it) |
| 467 | `9850ec1aa` | 2026-12-25 | GOLDFISH-PLAY | identical | NEW-CARD Impulse cast_dig_mandatory on shared look-take dig; param-gated |
| 468 | `29f69d161` | 2026-12-25 | GOLDFISH-PLAY | identical | NEW-CARD Sphinx's Revelation draw_x_gain_life_x via shared PerformDrawXSpell; Stroke of Genius byte-identical |
| 469 | `046140c98` | 2026-12-25 | GOLDFISH-PLAY | identical | sound dominance admission: proliferate counts add-mana cumulative-upkeep age counters as beneficial (Braid); no existing card |
| 470 | `0e48a0641` | 2026-12-25 | GOLDFISH-PLAY | identical | NEW-CARD Karn's Bastion TapProliferate mode; ChooseProliferateSubset factored verbatim from combat proliferate (Beasts byte-identical) |
| 471 | `9f739d761` | 2026-12-25 | GOLDFISH-PLAY+HOOK-OFF | identical | NEW-CARD Drown in Dreams modal {X} draw/mill modes; GoldFishRunner deals opp library for them; no existing modal {X} card |
| 472 | `39bb40e17` | 2026-12-25 | GOLDFISH-PLAY | identical | NEW-CARD Comet Storm multi-target {X} burn + Explosion draw-X half; CR 608.2b handled; param-gated |
| 473 | `5221ba9ba` | 2026-12-25 | CARD-DATA+TOOLING | n/a | viewer-audit registry rows for batch-5 params, audit script merge repair, Comet Storm pin bracket in cards.json |
| 474 | `6abfdf2ad` | 2026-12-25 | TEST | n/a | W1-6 unit tests |
| 475 | `3b2b5d255` | 2026-12-25 | GOLDFISH-PLAY | identical | NEW-CARD Expansion copy rider (Action::copy_rider_n) on own instant/sorcery; gated on split_face copy_target_spell_max_mv card in hand |
| 476 | `d8f6efa61` | 2026-12-25 | CARD-DATA | n/a | scryfall snapshot/divergence rows for Expansion face and Karn's Bastion |
| 477 | `37e2b63f1` | 2026-12-25 | GOLDFISH-PLAY | identical | NEW-MECHANIC overload (CR 702.96/118.9) on kicked axis + opp-nonland mass bounce; sound no-op fold; gated on overload_cost |
| 478 | `c2afcf687` | 2026-12-25 | TOOLING | n/a | viewer: overload verb/badges, DECISIONS.md, audit manifests |
| 479 | `25c7fbc99` | 2026-12-25 | CARD-DATA | identical | new card Cyclonic Rift (+overload_cost) |
| 480 | `3fc4ff6f0` | 2026-12-25 | TEST | n/a | P23 overload tests + MtgTestSeam::CastKickedFromHand |
| 481 | `175ad50f3` | 2026-12-25 | GOLDFISH-PLAY | identical | pure refactor: one can't-be-countered predicate (core/Uncounterable.h SpellUncounterableNow/RemandXResolves) for goldfish rider + duel readers |
| 482 | `11069f454` | 2026-12-25 | GOLDFISH-PLAY+HOOK-OFF | identical | NEW-CARD Veil of Summer: turn lock, hexproof-from-colours, cond draw; Player 224->232, GameState 2000->2016 (perf); inert w/o lock card |
| 483 | `68190146c` | 2026-12-25 | GOLDFISH-PLAY | identical | counter_target_spell_types gains '-Type' negation via DigFilterMatches (Unwind); loader validation; no existing '-' entry |
| 484 | `ede77e0f6` | 2026-12-25 | GOLDFISH-PLAY | identical | NEW-CARD untap_lands_on_resolve (Rewind/Unwind/Snap/Frantic Search), searched untap set, sound SacLandTwins fold; param-gated |
| 485 | `277393aa3` | 2026-12-25 | GOLDFISH-PLAY | identical | NEW-CARD W1-8 modes/resolvers (Treasure Vault, Relic, Stone Brain, Portal) + ExileSourceAsCost; Emeria route widened, reduces to old code |
| 486 | `4ef15a65f` | 2026-12-25 | GOLDFISH-PLAY | identical | NEW-CARD W1-8 search wiring (X fan, Relic targets, Stone Brain name x take, pins, keys, labels); param-gated |
| 487 | `7bf913e97` | 2026-12-25 | ENGINE-FIX | identical | E43: opponent-graveyard name readers folded into sim/dominance keys (GyR_BothAllNames); stamped decks unchanged; unstamped gets finer TT key |
| 488 | `5732813d0` | 2026-12-25 | CARD-DATA | identical | new cards: Treasure Vault, Relic of Progenitus, The Stone Brain, Portal to Phyrexia |
| 489 | `c0cc2b78e` | 2026-12-25 | TEST | n/a | W1-8 unit tests |
| 490 | `81deb8f0b` | 2026-12-25 | GOLDFISH-PLAY | identical | NEW-CARD Confusion in the Ranks: ExchangeControl (CR 701.12b), any-side enter watcher, provider exchange restriction; stamp-gated kCtlExchangeWatcher |
| 491 | `9c3d5be87` | 2026-12-25 | GOLDFISH-PLAY | identical | E45: land/passive-opp/spawn enter routes run exchange watcher; stamp-gated kCtlExchangeWatcher (only decks/Confusion) |
| 492 | `e60b0fedf` | 2026-12-25 | GOLDFISH-PLAY | identical | E36: Treasure creation runs exchange watcher (one stamp bit test); stamp-gated |
| 493 | `d5d21df30` | 2026-12-25 | GOLDFISH-PLAY | identical | NEW-CARD Confusion exchange target searched (X? sentinel, outcome probe fan); GameState 2000->2024; behind kCtlExchangeWatcher/empty pin |
| 494 | `15e34bff5` | 2026-12-25 | RULES-FIX | moves-GT | E37 land-Aura mana follows enchanted land's controller (Utopia Sprawl etc.); broke goldfish prepay (EDF/Bruna/AA moved) - fixed by 9285a698d |
| 495 | `8aab259d1` | 2026-12-25 | ENGINE-FIX | unknown | E47 sim key folds owner!=controller and gained_control_this_turn (CR 302.6), parity w/ dominance; may move Extra Turns/Five Colour/Sea Creatures/Vampires |
| 496 | `13754e45c` | 2026-12-25 | RULES-FIX | identical | leave routes to OWNER not controller (CR 400.3): Brutal Cathar return, daybound refacing, Arcanum Wings swap, Karoo bounce; inert on suite |
| 497 | `a5b7b7def` | 2026-12-25 | TEST | n/a | P27 unit tests |
| 498 | `9bc9412e3` | 2026-12-25 | GOLDFISH-PLAY | identical | refactor: upkeep tutor window -> general own-upkeep window body (UpkeepWindow.h, RunUpkeepWindowStep); static byte-identity argument |
| 499 | `0c2f8be08` | 2026-12-25 | GOLDFISH-PLAY | identical | NEW-CARD Braid of Fire cumulative_upkeep_add_mana on shared cumulative-upkeep loop; returns mana added (0 for every existing deck) |
| 500 | `202facbcc` | 2026-12-25 | RULES-FIX | identical | E34 upkeep-floated mana empties at END of upkeep step (CR 500.4), intra-step clears deferred; keyed on Braid's floated mana (0 elsewhere) |
| 501 | `378916582` | 2026-12-25 | RULES-FIX | identical | E35 Paradox Haze extra upkeep steps re-run cumulative upkeep (CR 500.8/702.24a); Blue Lifegain holds no CU card; Paradox Haze bracket text edited |
| 502 | `b1c0f6d52` | 2026-12-25 | TEST | n/a | P21 unit tests |
| 503 | `2606e8c10` | 2026-12-25 | GOLDFISH-PLAY | identical | searched own-upkeep instant window (wave 1) widened only when cumulative upkeep floated mana (Braid); priced; GameState/Plan +24 |
| 504 | `9b44ee6c2` | 2026-12-25 | GOLDFISH-PLAY | identical | wave 2 own-upkeep window for every instant/cycling deck behind MTG_UPKEEP_WINDOW_WAVE2 default OFF (needs A/B + USER Q-B5-3) |
| 505 | `be3c245cc` | 2026-12-25 | GOLDFISH-PLAY | identical | sound dominance fold: Braid of Fire age counters MoreDominates; no suite card carries the param |
| 506 | `7036227bc` | 2026-12-25 | GOLDFISH-PLAY | identical | integration fix: one cumulative_upkeep_add_mana declaration/parse (W1-6 x P21 duplicate) |
| 507 | `b8d628736` | 2026-12-25 | GOLDFISH-PLAY+HOOK-OFF | identical | NEW-CARD Arcane Denial pending next-upkeep draws (Player fields, resolver both worlds); MTG_UPKEEP_MAY_DRAW_MAX_ONLY prune default OFF; duel counter hooks |
| 508 | `fc5236c13` | 2026-12-25 | GOLDFISH-PLAY | identical | NEW-CARD Arcane Denial may-draw as searched BoundaryFan digit + real crossing node + viewer code 6; no deck owes a may-draw |
| 509 | `a83427f54` | 2026-12-25 | GOLDFISH-PLAY | identical | NEW-CARD end-step self-bounce (Glitterfang, Fleeting Effigy) at 4 end-step sites; gated deck_has_endstep_self_sac |
| 510 | `17b9f97ca` | 2026-12-25 | RULES-FIX | identical | E46 opponent-half end steps also run delayed-return sweep (both worlds); only setter Ilharg (own turn) so unreachable on suite |
| 511 | `488b4aed7` | 2026-12-25 | GOLDFISH-PLAY | identical | NEW-CARD Reinforced Ronin channel-as-cycling (cycling_is_channel) kept off cycling readers; false on every existing card |
| 512 | `f518d39bf` | 2026-12-25 | GOLDFISH-PLAY | identical | NEW-CARD Genesis Chamber + artifact-typed token core (CreateTokenWithTypes); existing callers pass none |
| 513 | `3cc83decf` | 2026-12-25 | GOLDFISH-PLAY | identical | NEW-CARD Norin the Wary exile+delayed return; GameState delayed_bf_returns +24; gated kCtlNorinWatch |
| 514 | `0d51b9230` | 2026-12-25 | TEST | n/a | W1-7 unit tests |
| 515 | `2c93f5f42` | 2026-12-25 | GOLDFISH-PLAY | identical | NEW-CARD The Great Henge greatest-power cost reducer + nontoken enter watcher; params default off |
| 516 | `d0c6ce962` | 2026-12-25 | GOLDFISH-PLAY | identical | NEW-CARD Great Henge tap_self_lifegain at 3 tap choke points incl. mana-cache replay; param-gated |
| 517 | `75afb8929` | 2026-12-25 | GOLDFISH-PLAY | identical | NEW-CARD Great Henge same-turn discount credit in enumeration + prepay; param-gated |
| 518 | `a4cfd37b2` | 2026-12-25 | GOLDFISH-PLAY | identical | integration: kCtlNorinWatch bit 32->64 (deck_ctl_layers collision with kCtlExchangeWatcher) |
| 519 | `834c1e60f` | 2026-12-25 | GOLDFISH-PLAY | identical | NEW-CARD Powerstone token + artifact-only mana restriction (2nd restricted-mana shape); Troyan path gated; mana-cache/sim key fold 2nd shape |
| 520 | `4df0709a2` | 2026-12-25 | GOLDFISH-PLAY | identical | NEW-CARD Cityscape Leveler searched cast trigger + Powerstone rider; GoldFishRunner scans sideboard; Leveler-only params |
| 521 | `ea2ac3e2d` | 2026-12-25 | GOLDFISH-PLAY | identical | NEW-CARD Cityscape Leveler searched attack trigger (Gargaroth pin); GameState +4; gated kCtlLevelerAttack |
| 522 | `b1051de7c` | 2026-12-25 | GOLDFISH-PLAY | identical | 'Flash' pseudo-type in tutor filters + flashback library-tutor index fan (no-greedy); new cards Mystical/Waterlogged Teachings; no existing card qualifies |
| 523 | `906a92223` | 2026-12-25 | GOLDFISH-PLAY | identical | NEW-CARD Curtains' Call: exact 2-target typed destroy sets + undaunted (CR 702.125a); no existing card uses them |
| 524 | `b3506c46b` | 2026-12-25 | GOLDFISH-PLAY | identical | E54 provider S13 own-target prune admits own filler for exact multi-target destroy (completeness); USER Q-B5-13 confirmation pending |
| 525 | `525fa6495` | 2026-12-25 | ENGINE-FIX | identical | E40 Chord-class X put-tutor fan filters by resolution predicate TutorPutTargetMatches (not hard-coded creature); Chord/GSZ unchanged |
| 526 | `af0036ddc` | 2026-12-25 | GOLDFISH-PLAY | identical | NEW-MECHANIC improvise (CR 702.126) + X discount in Chord-class fan (0 w/o reducer); new card Whir of Invention; fixed by 333174a7c |
| 527 | `ae586afd5` | 2026-12-25 | GOLDFISH-PLAY | identical | E39 Whir-put Semblance Anvil imprints a searched hand card (@IM carrier); no existing put reaches a hand-imprint card |
| 528 | `843fafa21` | 2026-12-25 | GOLDFISH-PLAY | identical | E41 Whir-put pinned-imprint Anvil counted as same-turn reducer in mana bounds/gates; false for every pre-Whir action |
| 529 | `307471278` | 2026-12-25 | GOLDFISH-PLAY | identical | NEW-CARD Sprout Swarm: generic noncreature non-X convoke arms; Chord/GSZ keep old gate |
| 530 | `dfcdc2e60` | 2026-12-25 | GOLDFISH-PLAY | identical | NEW-CARD Sprout Swarm two-Anvil buyback loop twin (Action::loop_count), priced; ApplyBuybackLoopLastOrder; gated on loop-class card |
| 531 | `a68e9a7a2` | 2026-12-25 | GOLDFISH-PLAY+DUEL-ONLY-IN-SHARED | identical | NEW-CARD Perplex counter_unless_discards_hand: goldfish Remand rider discard twin + duel CtrKind::DiscardHand; param-gated |
| 532 | `2e001c5ad` | 2026-12-25 | ENGINE-FIX | identical | E38 keep-model inert merge excludes goldfish_inert card with live transmute (EquivalenceDiscovery InertByConstruction); no bucket changes |
| 533 | `89e6f12da` | 2026-12-25 | TOOLING | n/a | duel display/protocol only in main.cpp (opponent-half labels, RESULT board, Wave counters) |
| 534 | `b3c6c5f2f` | 2026-12-25 | GOLDFISH-PLAY | identical | P25 completeness fix: may-draw digit OUTER to every upkeep/draw-step digit; fix to b8d628736/fc5236c13; may_ false w/o Arcane Denial |
| 535 | `83fa5ace2` | 2026-12-25 | GOLDFISH-PLAY | identical | Confusion land-drop exchange target searched (Plan/Action land_exchange_pin, PlayLandCore); stamp-gated; Plan +8; residuals fixed in 9b90a6aad |
| 536 | `9b90a6aad` | 2026-12-25 | GOLDFISH-PLAY | identical | Confusion land-drop exchange no-greedy fixes: fetched land's entry + land after casts (reprobe sentinel, identity fold); stamp-gated |
| 537 | `6b1a2b769` | 2026-12-25 | TOOLING | identical | integration compile fix: forward-declare BurnPermanentTargetLegal |
| 538 | `f529b3eb5` | 2026-12-25 | TOOLING | identical | integration compile fixes (main.cpp label, OpponentResponses FactsOf, tests) + measured sizes Plan 912 |
| 539 | `58d3edd38` | 2026-12-25 | GOLDFISH-PLAY | identical | route remaining raw cant_be_countered reads through Uncounterable.h (P22/P27/W1-10/duel recorder); lock false w/o Veil |
| 540 | `5c4acacd6` | 2026-12-25 | GOLDFISH-PLAY | identical | Confusion exchange ENTRY STREAM (Plan::exchange_entry_pins) for non-cast/non-land entries (no-greedy); MTG_EXCHANGE_TRACE diag off; stamp-gated; Plan +24 |
| 541 | `d3bf25e33` | 2026-12-25 | GOLDFISH-PLAY | identical | entry stream wiring both worlds + exchange fan + MTG_EXCHANGE_TWIN_FOLD sound fold default ON; stamp-gated |
| 542 | `60965577d` | 2026-12-25 | CARD-DATA | identical | Confusion in the Ranks oracle note update (entry stream searched; residual owed) |
| 543 | `c2b67ce39` | 2026-12-25 | TEST | n/a | P27-X unit tests |
| 544 | `1953f6303` | 2026-12-25 | GOLDFISH-PLAY | identical | Confusion exchange TAIL (combat/end step/next upkeep entries) searched; GameState +24 scripted_exchange_tail; stamp-gated |
| 545 | `17a6b82d5` | 2026-12-25 | GOLDFISH-PLAY | identical | exchange fan also runs inside probe replays (nested derivation parity); stamp-gated |
| 546 | `9285a698d` | 2026-12-25 | ENGINE-FIX | identical | fixes 15e34bff5 regression: LandAuraCrossSide skips cross-space pair only when controllers differ; restores EDF/Bruna/AA prepay; land with 15e34bff5 |
| 547 | `333174a7c` | 2026-12-25 | GOLDFISH-PLAY | identical | fix to af0036ddc: improvise excludes only artifacts with a printed mana ability (yield floor bug); only Whir has improvise |
| 548 | `2bf758f96` | 2026-12-25 | GOLDFISH-PLAY | identical | Blood Sun inventory: classify tap_proliferate_cost and maze_untap_prevent_attacker as SelfGuard; behaviour unchanged (unclassified already SelfGuard) |
| 549 | `eac315cda` | 2026-12-25 | ENGINE-FIX | identical | walk_bound_audited whitelist adds ward_mana: a W3 branch gave EXISTING card Neverwinter Hydra ward_mana and broke Hydras goldfish byte-identity; restores |
| 550 | `af0d607cb` | 2026-12-25 | HOOK-OFF+TEST | identical | W1-2 PG5 one-host exemption at the emission gate too; inert: TapPingOpponentLive false vs passive opponent; tests adapted; INFO diagnostics |
| 551 | `e01ddc579` | 2026-12-26 | DUEL-ONLY-IN-SHARED | identical | W3-HOLD hold-now reaction fan obeys hard ceilings (BoundaryFan::ReactBudgetStops in TurnSolver.cpp); live only under duel lookahead hook |
| 552 | `f2e19ae78` | 2026-12-26 | ENGINE-FIX | unknown | RevealLogPause nulls g_blind_draw_chooser (moved to GameLogger.h) so blind/NC real-turn chooser never fires in search; hit via W3-HOLD duel walk |
| 553 | `eb012f939` | 2026-12-26 | GOLDFISH-PLAY | identical | MTG_HAND_CYCLE_SEARCH landing default 0 (pre-E7) = byte-identical to feature/control-mode; USER X-9 open (mode 2 / mode 3 / item A) |
| 554 | `f0b0a421e` | 2026-12-26 | HOOK-OFF | identical | duel batch: side-B second_main parsed under B's arm; job-level a_flags/b_flags refused; duel jobs only in BatchRunner |
| 555 | `f8f96df66` | 2026-12-26 | GOLDFISH-PLAY | identical | perf/sound fold: per-instance cast-trigger target fan held lazily (kFanInstance); verifier MISMATCH=0, digests identical, no GT moves |
| 556 | `25d4a3077` | 2026-12-26 | ENGINE-FIX | moves-GT | E7 executor re-solves main after realised uncommitted cycle seed (swallowed 2nd pass); smoke moves Fluctuator d5 (mode 2), Cyclone digests (msg: also mode 0) |
| 557 | `383b26867` | 2026-12-26 | GOLDFISH-PLAY | identical | MTG_HAND_CYCLE_SEARCH=3 measurement mode (dig decks keep in-window dig loop); opt-in, default stays 0 (eb012f939) |
| 558 | `517584e87` | 2026-12-25 | HOOK-OFF | identical | Hexcatcher prediction skipped and real AfterCast window raised on duel REAL state in apply_one; inert: duelhook::t_real null outside duel |
| 559 | `508182228` | 2026-12-25 | HOOK-OFF | identical | W3-X duel X/instant families (duel files); shared: RemandXResolves treats Perplex discard twin as resolving (Perplex-only), main.cpp |
| 560 | `1cde5a598` | 2026-12-25 | TEST | n/a | W3-X unit tests |
| 561 | `73c16b347` | 2026-12-25 | DUEL-ONLY-IN-SHARED+RULES-FIX | identical | W3-CC ApplyControlChange core (duel projection hydrate/duel_lent reclaim) in SpellEffects.h; unified steal writes clear skip_next_untap (Bolas/Expropriate) |
| 562 | `ce1f5a2a1` | 2026-12-25 | HOOK-OFF | identical | W3-ZN defender choices via duelhook::t_defender_pick (edict, Relic) and CoreRealHandScope in Stone Brain; null/inactive outside duel |
| 563 | `e7d0cbe83` | 2026-12-26 | HOOK-OFF | identical | ReanimateRealCardNumber accepts duel projection numbers as real cards; goldfish never holds a projection number |
| 564 | `18efb911a` | 2026-12-26 | GOLDFISH-PLAY | moves-GT | d0/playout Solve drops self-only sac outlet vs unscored opposing destroy outside duel (fixes P1b 0bc745b7f moving 17 Landfall Elementals d0 games) |
