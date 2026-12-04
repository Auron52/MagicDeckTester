# True 1v1 play: scoping (gauntlet-side undermodelling, what the engine needs, the deciding experiment)

Status: SCOPING (2026-12-04). Design and measurement plan, plus the S0 bracket (section 3.0a, one traced re-run of
the frozen control-mode games; no engine change). Nothing of the duel is built. Branch `wip/true-1v1-scoping` (off `feature/control-mode` at `fecb8030f`). The two read-only scripts that produced
the numbers are committed beside this doc: `scripts/true1v1_inventory.py` (the gauntlet card inventory) and
`scripts/true1v1_bounds.py` (sensitivity bounds re-scored from a stage-2 results file).

The USER, 2026-12-04, verbatim:

> "Please try your best to come up with good defaults. I'm not so set on any particular idea at this time. I'm
> treating this more as a prototype with the goal being to model the advantage in real play. Unfortunately you are
> absolutely right that control cards on the gauntlet decks side are undermodeled and this itself might be an issue.
> Possible true 1v1 will be the only real option and we may need to build it sooner rather than later even just to
> determine that."

Earlier USER context (2026-12-02, `docs/design/control-mode-user-references.md` section 6): 1v1 is meant to VALIDATE, not
to generate. *"Generating those from a huge set of 1v1 games does not seem practical at all."* And, on whether the
replay is really cheaper than 1v1: *"It might be necessary to build that at some point as a comparison."*

## Summary

* **The gauntlet's control cards are the SMALLER part of the problem.** The 65 gauntlet decks are goldfish decks and
  hold little interaction: 8 decks run counterspells, 12 run artifact/enchantment removal (mostly single copies),
  6 run sweepers and 3 run discard. Upper bounds re-scored from the v2 arm (d) results put each of these at
  **+0.03 to +0.06 rounds of E** (section 1.3).
* **The LARGER part is structural: Enchanted Evening's own kill round W is computed in a game where the opponent does
  nothing.** EE wins by attacking with Opalescence-animated enchantments. In its game the passive opponent's spawns
  never block, nothing removes an animated enchantment and nobody gains life. E reads W directly in every pair that is
  not locked. **One round of W in every pair moves E by +0.76, and in the 52 creature decks by +0.61.** That
  sensitivity is the same size as EE's entire measured control credit (E - W = -0.79). The replay cannot repair it,
  because W is one number shared by all 1,300 pairs of an EE game, while blocking is a per-pair, two-sided choice
  (section 1.5).
* **Ranked gaps (section 1.4):** (1) gauntlet creatures blocking EE's attackers, +0.15 to +0.6; (2) gauntlet removal
  and sweepers hitting EE's animated board, including the Wave (which returns its exiles), +0.05 to +0.2; (3) gauntlet
  lifegain, +0.05 to +0.14; (4) counterspells, at most +0.05; (5) artifact/enchantment removal, at most about +0.06.
  Positive means control mode over-credits EE. One EE-side gap points the other way: EE's goldfish schedule under-uses
  the Wave, worth about -0.21 (stage-2 report section 14.7). So the net absolute error is probably material, but its
  sign is not certain.
* **What 1v1 needs (section 2).** The engine is single-player to the core. `active_player_index` is always 0, with
  about 2,600 references. The opponent never casts or attacks. Every rule lives twice, in `GameEngine` and in
  `TurnSolver`'s lockstep twin, and many dominance folds assume a passive opponent. **Default architecture: a
  MIRRORED DUEL.** Each side keeps its own `GameState` in which it is player 0. Each state is authoritative for its
  own objects and holds the other side's public permanents as controller-1 projections. A narrow two-way channel
  carries life, removal, discard and combat. Each side searches its own turns exactly as it does today, with the
  opponent passive inside its lookahead, and reality interrupts. That avoids the shared-state refactor entirely.
* **S0 result (section 3.0a): blocks alone cost EE +0.80 to +2.26 rounds of W, E +0.70 +- 0.06 (LOWER) to
  +2.12 +- 0.14 (UPPER), race-win share -4.0 to -5.3 pp (31.4% -> 27.3% / 26.1%).** Even the lower bracket is 3.5x the
  0.2 trigger and erases ~90% of EE's measured control credit, so S1 is justified on blocks alone. The largest movers
  are the slow creature decks (beasts, hydras, sea, creature_giving, landfall); burn and combo barely move.
* **Staged plan (section 2.7):** S0 cheap bracket (1 agent-day, ~3 core-h) -> S1 sorcery-speed mirrored duel with
  searched blocks and a race-aware leaf (8-15 agent-days, ~5-10 core-s per game) -> S2 instant-speed response windows
  (5-10 agent-days, x1.3-2 per game) -> S3 hidden-information opponent models and adaptation (15-30+ agent-days, x5-50
  per game, only if S2 says it matters). A shared-state engine (S4) is not recommended.
* **The deciding experiment (section 3):** 13 cheap-to-moderate gauntlet decks x 100 duels, paired PAIR-FOR-PAIR with
  the control-mode cells already cached (same EE seed, same gauntlet seed). Two arms: a one-way duel that reproduces
  control mode, and the two-way S1 duel. Optionally two ablation arms. 2,600-5,200 games, **~4-30 core-hours (10-75 min
  wall on 24 threads)** once S1 exists. Decision rule: if the paired difference in EE's win share is within 3 pp
  overall and no deck is past 2.5 se, control mode stands as the volume tier with a calibration shift. Otherwise 1v1
  becomes the reported number and control mode stays a within-deck screening proxy.

## 1. How large is the gauntlet-side undermodelling?

### 1.1 How control mode sees the gauntlet (why there are two kinds of gap)

Control mode scores one EE game against every gauntlet game: `E = min_k max(T_k, W - D_k)` per pair, averaged within
each gauntlet deck, then over decks at equal weight (`docs/design/control-scoring-mode.md` section 4). The two
ingredients come from two DIFFERENT single-player games:

* **W, EE's kill round, comes from EE's own goldfish game.** That opponent is passive: it plays lands and holds vanilla
  spawn bodies that never block (`IsGoldfishSpawn`). It never casts, never removes, never gains life. EE's offence is
  Opalescence-animated enchantments: Parallax Wave 4/4, Enchanted Evening 5/5, Enchantress's
  Presence 3/3, Oblivion Ring 3/3, Sterling Grove 2/2 (by mana value; a second Opalescence animates the first). Opalescence is out before W in 198 / 200 games (stage-2 report section 14.7).
* **D_k, the gauntlet's delay, comes from the gauntlet deck's goldfish game with EE's schedule injected.** EE exists
  in that game only as injected effects (Wave exiles, removal, land destruction, the coupled Wave + Opalescence loop)
  and as harness `body` blockers (`src/core/ControlInject.h`). EE's enchantments are not objects there, so the
  gauntlet's removal has nothing of EE's to hit except bodies, and even those are folded away by premises such as
  "opponent creatures never block" (the keyword audit's 22 C-owed rows).
* **The channel is strictly one-way.** Nothing the gauntlet does reaches EE's game. EE's game is played first, its
  schedule is logged, and the gauntlet is replayed against it (open loop).

Every gauntlet-side gap therefore lands in one of two places:
* **W-side:** the gauntlet stops or slows EE's offence. Blocks, removal of animated enchantments, lifegain, fogs and
  tappers all belong here. **This is structural.** W is one number per EE game, shared by all ~1,300 pairs. A per-pair
  W needs EE's game to be re-played against each gauntlet game, and that is co-simulation or 1v1.
* **D-side:** the gauntlet blunts EE's control effects. Counters on EE's spells, removal of the Wave (its exiles come
  back), blinking a Wave target and protection all belong here. Some of these can be patched inside the replay,
  because the replay already runs per pair.

### 1.2 Inventory: the gauntlet's interactive cards

The inventory comes from `python3 scripts/true1v1_inventory.py --cards --json <out>`. It covers the 65 decks of
`control_gauntlet.gauntlet()` (every suite deck whose modes marker allows goldfish), their MAIN decks only, and the
oracle text from `src/cards/data/cards.json` with the engine's bracketed notes stripped. Classes are matched by regex,
so the list is approximate (Shard Volley is tagged as land destruction because it sacrifices its caster's own land).
"Exposure r" is P(a deck has at least one castable copy by round r), averaged over decks at equal weight. It assumes
hypergeometric draws, mana value <= r, no ramp and no mulligans.

| class | decks | copies | exposure r3 / r4 / r5 / r6 | main cards (decks) | control mode today |
|---|---|---|---|---|---|
| creatures (potential blockers) | 52 with >= 12 | -- | -- | 56% of nonland cards are creatures | **ignored for W** (EE's game has no blockers); modelled the other way (EE's bodies block the gauntlet) |
| spot creature removal / burn at creatures | 31 | 188 | .20 / .21 / .25 / .27 | Lightning Bolt 35 (10 burn/red decks), Rift Bolt 18, Skewer 12, Chain Lightning 8, Swords to Plowshares 7 (angels, antilife, martyr, whiteknights), Path 2, Fatal Push 2, Drown in the Loch 4 (mill), Chupacabra, Haytham Kenway, fight cards | **ignored against EE's animated enchantments** (W-side). Burn to face is fully modelled (the gauntlet's kill of the passive opponent is its kill of EE). Against harness bodies it is partly modelled, with many folds pruning it (C-owed) |
| lifegain | 18 | 114 | .14 / .15 / .18 / .18 | Soul Warden 11, Soul's Attendant 8, Feed the Clan 8, Auriok Champion 7, Abiding Grace 6, Essence Warden 4, Suture Priest 4, Kitchen Finks 4, Thragtusk 2 (alchemist, antilife, critter, lhc, creature_giving, selesnyav2, mirrorwing, ...) | **ignored** (W-side: EE always needs exactly 20 damage) |
| evasion / protection on creatures | 20 | 61 | .09 / .10 / .11 / .12 | Auriok Champion, Slippery Bogle, Gladecover Scout, Geist of Saint Traft, Drogskol Captain, Crystalline Sliver, Mother of Runes, Progenitus (protection from everything), ward creatures | **partly**: the Wave honours hexproof and shroud; protection and ward are ignored, which over-credits EE (stage-2 section 14.7) |
| counterspells | 8 | 33 | .06 / .06 / .07 / .07 | Remand 11 (cyclone, hinata, niv), Counterspell 4 + Drown in the Loch 4 (mill), Mausoleum Wanderer 4 (spirits), Vodalian Hexcatcher 4 (merfolk), Siren Stormtamer 2 (pirates; it can counter a Wave activation aimed at its controller's creatures), Memory Lapse 4 (`goldfish_inert`) | **ignored** (D-side and W-side: EE's Opalescence or Wave always resolves) |
| artifact / enchantment removal | 12 | 17 | .02 / .03 / .04 / .04 | Reverent Silence 4 (antilife: destroy ALL enchantments, which is EE's whole board), Migloz 2, Unite the Coalition 2, Foundation Breaker, Steelbane Hydra, Reclamation Sage, Archdruid's Charm, Curious Farm Animals, Cathar Commando, Deconstruction Hammer, Ulamog | **ignored** (keyword audit C-other; defaults note #5 schedules "model it" for v5, D-side only) |
| blink / save from exile | 5 | 21 | .03 / .04 / .04 / .04 | Emiel the Blessed 4 + Eldrazi Displacer 3 (edf), Kitchen Finks, Murderous Redcap, Felidar Guardian (melira), Thunderkin Awakener (redelem) | **ignored** (an instant-speed answer to a Wave target) |
| tappers | 6 | 15 | .01 / .03 / .03 / .03 | Staff of Domination, Abominable Treefolk, Raggadragga, Lorthos, Shacklegeist | ignored (W-side) |
| sweepers | 6 | 12 | .01 / .02 / .02 / .02 | Blasphemous Act 4 (stuffy; cheap against an animated board), Pyroclasm 2 (giants), Whelming Wave 2 (sea; bounces EE's animated Wave, so its exiles return), Toxic Deluge 2 (`goldfish_inert`), Chainwhirler, Pyrohemia | **ignored** (W-side and D-side) |
| instant pump tricks | 3 | 12 | .02 / .02 / .03 / .03 | Invigorate, Gold Rush, Might of Old Krosa | partly (they pump the gauntlet's attacks; against EE's blocks the trick is not held for the block) |
| discard | 3 | 5 | .01 / .01 / .01 / .01 | Neheb, the Worthy 3, Severance Priest, Sire of Insanity | ignored |
| land destruction | 1 real | 1 | ~0 | Fulminator Mage (Crop Rotation and Shard Volley are false positives) | ignored |
| fog | 1 | 1 | ~0 | Kami of False Hope | ignored |

EE-side facts that change how much the table matters (from `cards.json`):
* **Sterling Grove** gives EE's other enchantments shroud. While a Grove is out, every TARGETED answer in the table
  misses EE's enchantments: Swords, Bolt at an animated enchantment, Reclamation Sage, a Stormtamer counter on the
  Wave's ability. Sweepers, Reverent Silence and Whelming Wave do not target. EE runs 4 Groves and 2 Idyllic Tutors.
* **Opalescence turns EE's whole offence AND the Wave into creatures.** Creature removal then hits the lock piece, and
  the Wave leaving the battlefield returns every card it exiled.
* **Enchanted Evening makes every permanent an enchantment**, so under it, enchantment removal also hits EE's lands.
  With Opalescence, EE + Opalescence kills all lands, both sides' included. That is modelled as land destruction.

### 1.3 Sensitivity bounds (re-scored from existing results, no engine run)

`python3 scripts/true1v1_bounds.py logs/control-mode/ee-v2-d-results.json <inventory.json>` re-scores the v2 arm (d)
results (200 EE games x 65 decks x 20 seeds, chain form, headline E 5.822, race-win share 31.4%) under hypothetical
corrections. It uses `control_score.pair_terms` unchanged. A locked pair (D = inf) does not read W, so a W-shift moves
only the pairs that were not locked.

| hypothetical | E | delta E | race win |
|---|---|---|---|
| baseline (v2 arm (d), chain) | 5.822 | | 31.4% |
| W + 0.5 in every pair | 6.203 | +0.381 | 27.9% |
| W + 1.0 in every pair | 6.583 | **+0.761** | 26.1% |
| W + 2.0 in every pair | 7.358 | +1.536 | 23.7% |
| W + 0.5 in the 52 decks with >= 12 creatures | 6.125 | +0.303 | 28.4% |
| W + 1.0 in the 52 decks with >= 12 creatures | 6.427 | **+0.605** | 27.0% |
| W + 0.5 / + 1.0 in the 12 decks with >= 4 lifegain cards | 5.892 / 5.962 | +0.070 / +0.140 | |
| UPPER: a counter answers EE's first effect, p = P(the deck has seen a counter by that round) | 5.873 | +0.051 | 29.1% |
| UPPER: artifact/enchantment removal answers the first Wave / lock effect | 5.848 | +0.026 | 30.2% |
| UPPER: creature removal or a sweeper answers the LOCK (the animated Wave) | 5.877 | +0.055 | 29.3% |
| UPPER: any counter / removal / sweeper / bounce answers the first effect | 6.093 | +0.271 | 21.3% |
| ALL control removed (E = W) | 6.610 | +0.788 | 5.9% |

How to read the truncation rows: the answer is modelled as "no term from that effect onward", so EE's later effects
are dropped too, and p ignores mana, Sterling Grove's shroud and whether the deck would rather go face. Each row is
therefore an upper bound. The "any" row counts Lightning Bolt as an answer to a Wave that Opalescence has not yet
animated, which it is not. The truthful number is well under +0.27.

### 1.4 The gaps ranked by expected impact on EE's control score

Positive = control mode over-credits EE (E too low). Each estimate combines section 1.3's sensitivity with a judgement
of the plausible size of the W shift or answer rate. The ranges are wide on purpose.

| rank | gap | where | decks | estimate (rounds of E) | patchable in control mode? |
|---|---|---|---|---|---|
| 1 | **The gauntlet's creatures block EE's animated attackers** | W | 52 | ~~+0.15 to +0.6~~ **measured by S0: +0.70 to +2.12** (section 3.0a; race-win share -4.0 to -5.3 pp). Partly offset in real play: creatures held back to block do not attack, so the gauntlet's own K slows | **No (structural).** It needs per-pair W and the gauntlet's attack-or-hold choice. A post-hoc bracket is possible (S0) |
| 2 | **Gauntlet removal and sweepers hit EE's animated board, including the Wave** | W + D | 31 spot, 6 sweepers | **+0.05 to +0.2.** Burn decks mostly go face; Grove's shroud blanks targeted removal; Swords, Path, Pyroclasm, Blasphemous Act and Whelming Wave are the real threats | D-side yes: let the gauntlet's removal target a projected, animated Wave, and on its death return the exiles and stop the loop. W-side no |
| 3 | **Gauntlet lifegain** | W | 18 (12 with >= 4) | **+0.05 to +0.14** | **Approximately, post hoc:** log EE's damage per round and the gauntlet's life gained per round in each cell, then take W' = the first round EE's cumulative damage reaches 20 + gained. This is open loop (EE does not re-plan). Cheap |
| 4 | **Counterspells on EE's key spells** (Opalescence, the Wave, Enchanted Evening, Calming Verse via Wanderer) | D + W | 8 | **<= +0.05** | **No (structural):** holding mana and choosing which spell are opponent choices made in EE's game. Only the post-hoc truncation approximation is available |
| 5 | **Artifact/enchantment removal** (Reverent Silence wipes EE's board in antilife) | D + W | 12 | **<= +0.03 (D) plus ~+0.02-0.05 (W)** | D-side yes (defaults #5, v5); W-side no |
| 6 | Gauntlet adaptation: holding back blockers, sandbagging threats into the Wave's counters, racing harder | W + D + K | all | unknown magnitude and sign | No. Only S3 1v1 measures it |
| 7 | Blink in response to a Wave activation (edf, melira, redelem, martyr, gods) | D | 5 | <= +0.02 | Approximately (treat a Wave target as saved while its controller has the blink and the mana) |
| 8 | Ward / protection against the Wave (Progenitus, ward creatures) | D | ~6 | <= +0.01 | Yes, cheaply (a filter in the Wave's target candidates) |
| 9 | Discard, tappers, land destruction, fog | W / D | 1-6 each | <= +0.01 each | Mostly no; not worth it |
| -- | *EE-side, the other direction:* EE's goldfish schedule under-casts the Wave | D | -- | **about -0.21** (v1 re-score bound 5.992 -> 5.783) | Stage 3 (control-valuing search), or any 1v1 with a race-aware objective |

**Takeaway.** Gaps 1-3 are all W-side and add to roughly +0.25 to +0.9. That is the same order as EE's whole measured
control credit (-0.79). Gaps 4-9 together are probably under +0.15. The answer to "are the gauntlet's control cards
under-modelled?" is yes, but **the gauntlet's creatures and life total, acting on EE's offence, matter several times
more than its control cards**, and that part cannot be fixed inside the open-loop replay.
*S0 update (section 3.0a):* gap 1 alone measures +0.70 (LOWER) to +2.12 (UPPER), so the W-side total is larger
than this estimate, and blocks by themselves are as large as EE's whole control credit.

### 1.5 What can be patched inside control mode, and what cannot

**Cheap, per pair, inside the replay (all D-side, about 1-3 agent-days in total):**
* The animated Wave as a removal target. When Opalescence is ours in the schedule, the gauntlet's removal and
  sweepers may hit the projected Wave unless a Grove shrouds it. Its death returns the exiles and ends the coupled
  loop. This includes the defaults note #5 change (artifact/enchantment removal targets EE's highest-value
  enchantment).
* Ward and protection in the Wave's target filter.
* The lifegain W' correction (post hoc, open loop; it needs a life-gained-per-round log line in each cell and EE's
  damage per round).
* Optionally, a post-hoc counter / blink truncation at an answer rate computed from each cell's actual hand and
  untapped mana. That needs a log line, and it remains open loop.

**Structurally impossible in control mode:** anything that needs the opponent to choose IN RESPONSE to EE's play, or
needs EE's game to change because of the gauntlet:
* blocks against EE's attackers, and the gauntlet's attack-or-hold-back choice;
* removal of EE's attackers changing EE's W;
* counterspells (hold mana, pick the spell);
* instant-speed removal timing (a Swords in response to the Wave, at declare attackers);
* choosing targets among EE's permanents when the choice changes EE's later play;
* the gauntlet playing around the Wave;
* EE re-planning after any of the above.

In every case the replay's open loop is the obstacle, not missing card data.

## 2. What true 1v1 needs in this engine

### 2.1 What exists

The pointers are into the `feature/control-mode` tree. The line counts come from an exploration pass on 2026-12-04.
* **Player model.** `GameState` has `std::array<Player,2> players` (`GameState.h:387`), one shared battlefield and
  stack, and `controller_index` / `owner_index` per permanent. `Player` (`Player.h`) is symmetric: life, hand,
  library, graveyard, poison, `HasLost()`. `active_player_index` exists but is only ever set to 0
  (`GoldFishRunner.cpp:2650`, `main.cpp:10852`).
* **The passive opponent** is a real decklist from `OpponentDeckPool.h`, but as name-only placeholders that are never
  cast. Each turn it draws, plays the leftmost land and discards to 7 (`SpellEffects.h:3891-3902`). Its creatures are
  vanilla spawn tokens (`GoldFishRunner::PopulateOpponentSpawns`). 2HG adds a second land-only head.
* **Turn structure.** `GameEngine::RunTurnFrom` runs our turn and then an `opponent_turn` lambda. The search's twin is
  `SimulateEndAndStartNextTurn` (`TurnSolver.cpp:86728`). `ResolveStack` pops the stack to empty with no priority
  passing. We act on the opponent's turn only in the opponent end-step window (`docs/design/opponent-end-step-window.md`),
  through Archive Trap, and in the human-play upkeep window. `EffectHandler::ResolveCounterSpell` is a stub ("TODO:
  Phase 2").
* **Combat.** Only we attack. `ctrlblock` (`Blocking.h/.cpp`, 254 + 1,451 lines) gives the DEFENDER's side complete
  CR 509 legality, a non-clairvoyant `RulePlan`, gang blocks (on `wip/ctrl-doubleblock`), first strike / trample /
  deathtouch / regeneration / umbra armor, and `EnumerateDeclarations`. Both the real combat and the search's
  simulated combats call it (`Combat.cpp:234-320`). It is the reusable core of two-sided combat.
* **Our life can reach 0** (`RunGame` returns -1). Today only self-damage does it. `DamageReflection.h:715` folds on
  "our life is read downward by nothing", which a real opponent breaks.
* **Search.** `TurnSolver::SolveWithLookahead` spans our turns across rounds, with the opponent's turn a deterministic
  passive step. The objective is the single-agent earliest win. The search is clairvoyant on its own library and RNG.
  There are no chance nodes and no opponent nodes. `GreedyPermit` limits greedy play to `HorizonLeaf` / `D0Runner`.
  The per-deck value sidecar (55 decks) is an O(1) turns-to-win leaf fitted on goldfish states. A non-clairvoyant
  instrument exists (`ReshuffleAvgChoosePlan`, `MTG_NC_SEARCH`).
* **DecisionProvider.** About 463 hooks. They prune and order: cast order, targets, discards, attacks, tutors, the
  mulligan floor. There are no block, response or hold-mana hooks. Every hook reads "active player = me".
* **Control harness** (`ControlInject.h/.cpp`, 182 + 1,792 lines). The effect vocabulary is Destroy / Exile /
  ExileUntil / Bounce / Tap / Discard / Tax / Life / Counter / CounterToHand / CounterToTop / ZeroToughness / Wave /
  loop / Body / Block pin / Attack pin, with hooks at round start, after untap, beginning of combat, spell resolving,
  turn end and the opponent's turn. **It is the natural vocabulary for a duel's channel.**
* **Mulligans** are per deck and play/draw aware (exhaustive keep table, then keep model, then the static filter).
  Bottoming uses clairvoyant rollouts. Nothing knows the matchup. Enchanted Evening has no keep table and no value
  sidecar.
* **Size of the single-player assumption** (approximate grep counts): about 2,230 `active_player_index` uses in
  `src/ai` (1,398 in `TurnSolver.cpp`) and about 364 in `src/core`, plus about 365 `ActivePlayer()` calls. There are
  about 560 lockstep notes in `TurnSolver.cpp` and about 130 in `GameEngine.cpp`, because every rule lives twice.

### 2.2 What is missing for both sides to be searched agents

1. **The opponent acting at all:** its main phases, its casting, its attacks, its triggers, its mana. Today all of
   this exists only for player 0.
2. **Opponent decision points:** blocks (the defender's declaration), responses (counter, instant removal, blink,
   pump), targets chosen among the other side's permanents, discards forced by the other side, and holding mana.
3. **An objective with two sides.** Turns-to-win gives blocking, removal and counters no value, because none of them
   speeds up one's own kill. A side needs a RACE objective, which in turn needs an estimate of the opponent's clock
   from a state.
4. **Hidden information.** Today a side reads its OWN library (accepted repo-wide; clairvoyant wins are not
   regressions). It must not read the opponent's hand or library. Any lookahead that models the opponent needs a
   determinisation or a public-feature model.
5. **The no-greedy rule (CLAUDE.md).** Every real decision of either agent with depth remaining must be searched.
   Providers may restrict and order; nothing may pick. Blocks are the case that matters here: `ctrlblock::RulePlan`
   is a rule. It is acceptable as the OPPONENT MODEL inside a side's lookahead, or beyond the horizon. It is not
   acceptable as a searched agent's real declaration.
6. **Folds that assume a passive opponent** must be switched off in duel mode: `DamageReflection`'s life fold,
   `Dominance.h` opponent-board folds, and the provider premises "opponent creatures never block / are worth 0" (the
   22 C-owed rows, and more outside the keyword audit's grep).
7. **Cost.** Cost is acceptable only if neither side runs the other's search inside its lookahead.
8. **Mulligans for both decks.** Each uses its own shipped table, which is matchup-blind. EE has none.
9. **Metric.** EE's win share (equal weight over gauntlet decks, play and draw balanced), not turns-to-win.

### 2.3 Architecture: a mirrored duel, not a shared-state engine (default)

**Option M, the mirrored duel (DEFAULT).**
* Two `GameState`s, one per deck. In each, its own deck is player 0, exactly as today, so none of the ~2,600
  active-player sites change.
* Each state is AUTHORITATIVE for its own objects. It holds the other side's PUBLIC permanents as controller-1
  PROJECTIONS: real `Card` definitions with P/T, keywords and types, so they work as blockers and as legal targets.
  Projections carry no triggered or activated abilities; those run in the owner's state. Hand and library appear as
  counts only.
* A round-synchronous scheduler runs side A's turn in A's state, then flushes the public deltas into B's projection.
  A narrow two-way channel carries effects on the other side's objects as owner-side operations. Then B's turn.
* The channel's vocabulary is `ctrlinject`'s, applied in the OWNER's state:
  * destroy / exile / bounce / tap / counters on a permanent;
  * damage and lifegain;
  * discard (the owner chooses);
  * mill;
  * counter-at-cast (S2).
* Combat crosses the channel as one exchange. The attacker's state declares attacks against the projection blockers.
  The defender's state declares blocks with its own search (2.4). Damage is assigned in the attacker's state with
  `ctrlblock`'s combat core, and the results flow to both states.
* **Cross-side static abilities** are a short whitelist that each state applies to the other side's projections. On
  EE's side these are Enchanted Evening (all permanents are enchantments), Opalescence (animates both sides'
  non-Aura enchantments) and Sterling Grove (shroud, own side only). On the gauntlet's side they are anthems or taxes
  that read "creatures your opponents control" or "all creatures". A per-deck grep makes the list (S1 task).
* This is the parent doc's design C (co-simulation) with the channel made TWO-WAY and combat made two-sided. The USER
  already accepted that shape as the stepping stone (control-scoring-mode.md section 6.3;
  control-mode-user-references.md section 6.1). The remaining risk is cross-side statics and projections that some
  provider or fold treats as worthless. Both can be found by audit (gate: a projection-identity test, below).

**Option S, a shared-state engine.** One `GameState` in which `active_player_index` really flips and priority and the
stack really pass. It is the "right" engine, but it means auditing ~2,600 active-player sites, the GameEngine /
TurnSolver lockstep twin and every passive-opponent fold. That is months of work. **Not recommended** unless S1-S3
show that something only it can model (deep stack interaction, both sides' triggers interleaving) drives the result.

### 2.4 Search, objective, the no-greedy rule and hidden information (defaults)

* **Each side searches only its own decisions, with the opponent passive inside its lookahead.** This is today's
  search, unchanged, plus the projected blockers. `ctrlblock::RulePlan` already projects the defender's blocks inside
  the attacker's simulated combats. That is an opponent model, not a pick by the searching agent. Reality interrupts:
  after the other side acts, the committed line is dropped and the side re-searches. This keeps per-game cost at about
  two goldfish games (2.5).
* **A race-aware leaf (needed from S1, because blocks have no value otherwise).** A line's score is lexicographic:
  first "do I survive to my kill round", then my kill round. The opponent's kill round at a leaf is estimated by the
  OPPONENT deck's value sidecar on the opponent's state. If the deck has no sidecar, its own horizon rollout is used,
  which is permitted greedy play beyond the horizon. The hidden zones are replaced by ONE seeded determinisation drawn
  from the opponent's unseen cards, so a side never reads the opponent's real hand or library. S3 replaces this with
  K determinisations or a public-feature model. Disclosed bias: the sidecars are fitted on undisrupted goldfish
  states.
* **Blocks are SEARCHED (default).** The defender enumerates declarations with `ctrlblock::EnumerateDeclarations`,
  ordered by `RulePlan` (a provider-style ordering) and capped by budget, never by refusing options at unlimited
  budget. It resolves each declaration's combat and scores the result with its race-aware leaf. This complies with the
  no-greedy rule. Cost: k combat resolutions per declare-blockers step, with k in the low tens after `ctrlblock`'s
  folds.
* **Attacks** keep the standing attack exemption. The attacker's search already decides attacks against the
  projected blockers.
* **Responses (S2) are a searched node in the shape of the opponent end-step window.** At each window, the options
  are {pass} plus every legal response, each scored by the responder's race-aware leaf, and "pass" is always offered.
  Windows open at:
  * a spell's cast (counters);
  * declare attackers and the end step (instant removal, flash, pump);
  * a targeted activation such as the Wave (blink, Stormtamer).

  Holding mana becomes valuable because a responder's own lookahead includes its response option on the next
  opponent turn (the end-step-window precedent). Whether that needs a lookahead change beyond "pass with mana open is
  a plan" is the main S2 design risk.
* **Clairvoyance:** each side stays clairvoyant on its OWN library (the repo's accepted model; the bias is symmetric
  between the two sides) and never on the opponent's. The mirrored states make that structural: the opponent's hidden
  zones are not in your state.

### 2.5 Cost per game

Inputs:
* **EE's own game** at its control settings: the 2,800-game re-record + baseline batch took 2.74 core-hours (3.5 s per
  game, mixed with gauntlet baselines).
* **Gauntlet games:** suite quartiles are 177 / 683 / 1,753 ms per game at their shipped shapes; Hinata 29.8 s,
  Beasts 33.7 s. A disrupted control-mode cell at `max_turns 15` averaged 3.8 s (174.6 core-hours / 163,763 cells,
  v2 arm (d)).
* **A duel ends when either side dies**, around round 5-7, not at 15.

Estimates for S1:
* Both goldfish searches, truncated at the duel's end, with a re-search factor of 1.2-2 after interruptions.
* Searched blocks cost about 10-30 combat resolutions plus leaf evaluations per combat.
* **That gives about 5-10 s per duel against a cheap or median gauntlet deck, with a plausible range of 3-30 s.**
  Heavy decks (Hinata, Beasts, Snow, Extra Turns) cost 30-60 s or more.
* S2 adds x1.3-2. S3 adds x5-50, from K determinisations and opponent-turn modelling inside the lookahead, and is only
  affordable with an O(1) opponent model.

For comparison, the control-mode replay costs about 0.87 core-hours per EE game across all 1,300 cells, but it REUSES
its cached cells across card swaps. The same per-EE-game coverage with S1 duels (65 x 20) would be about 2-4
core-hours, with no reuse. So 1v1 is the validation tier, not the volume tier. That matches the USER's 2026-12-02
framing.

### 2.6 Mulligans, metric, play/draw, horizon (defaults)

* **Mulligans:** each deck uses its own shipped keep table (play/draw aware, matchup-blind). EE uses its default
  route. This is a bias shared by every arm of the experiment, and it is disclosed. Matchup-aware keeps are S3 or
  later.
* **Metric:** EE's win share per gauntlet deck, averaged at equal weight over decks. Secondary metrics are the share
  unresolved at the horizon and the mean deciding round. The direct analogue in control mode is the RACE-WIN share
  (31.4% for v2 arm (d)), not E.
* **Play/draw:** both parities for every pair, with the gauntlet seed's parity opposite to EE's, as in control mode.
* **Horizon:** `max_turns 15`. A duel unresolved at 15 counts as not won for EE, the same as control mode's `E > H`
  rule, and is reported separately.
* **Determinism:** each side's shuffle comes from its own seed, exactly as in its control-mode game. So a duel starts
  from the same two libraries and the same keeps as the cached control-mode pair. That is what makes the
  pair-for-pair comparison of section 3 possible.

### 2.7 Staged build plan

Effort is in focused agent-days and is uncertain by about x2. Compute is in core-hours on this box (`nproc` decides
the wall time).

| stage | content | gate before the next stage | effort | compute |
|---|---|---|---|---|
| **S0: bracket (optional, no new mode)** | A board-census log line in the gauntlet's baseline games: per round, untapped creatures with P/T and evasion, after EE + Opalescence re-basing. EE's per-round attackers from its traced games. A post-hoc W' per pair under two policies: "the gauntlet attacks with everything" (lower) and "every untapped creature chumps EE's biggest attacker" (upper). Re-score E | none; it informs the priority of S1 | 1 agent-day | ~3 core-h (2,600 baseline games + 200 EE traces) |
| **S1: mirrored duel, sorcery speed** | The 2.3 runner. Projections and the channel on `ctrlinject` operations. Two-way combat with SEARCHED blocks. The race-aware leaf with one determinisation. Cross-side static whitelist. Duel-mode switches for passive-opponent folds. A driver plus scorer (win share, paired with control-mode cells). Card audit for the 13 experiment decks: removal and burn may target projections | **Projection identity:** with the channel cut to "damage only", a duel reproduces both sides' control-mode games byte for byte (EE's W and the gauntlet's K). Unit tests for each channel op. Goldfish byte-identical with the mode off (smoke) | **8-15 agent-days** (the cross-side statics and fold audit are the risk; +1 day per ~10 more gauntlet decks audited) | ~5-10 core-s per duel; experiment 4-30 core-h |
| **S2: instant-speed responses** | Windows at cast, declare attackers, end step and targeted activation. Counters (Remand, Counterspell, Drown, Wanderer, Hexcatcher, Stormtamer), instant removal (Swords, Path, Bolt at creatures), blink (Emiel, Displacer), EE's Force of Vigor on the opponent's turn. "Pass with mana open" as a valued plan | S1's experiment says the two-way duel differs from control mode, or the USER wants counters measured | 5-10 agent-days | x1.3-2 per duel |
| **S3: hidden information and adaptation** | K determinisations of the opponent's hand. The opponent's turns modelled in a side's lookahead by an O(1) model (its value sidecar, or the control-mode stage-3 delay model). Attack / hold-back as a race decision. Matchup-aware mulligans (optional) | S2 results show adaptation or information effects matter (a > 3 pp change between S2 arms that differ only in them) | 15-30+ agent-days | x5-50 per duel |
| S4: shared-state engine | Real priority and stack; `active_player_index` flips | only if S1-S3 show a mechanism the mirror cannot carry | months | -- |

## 3. The experiment that decides whether 1v1 is needed

### 3.0 Before building anything: the S0 bracket (cheap)

Section 1.3 already gives the sensitivity: +0.6 E per round of W in the creature decks. S0 measures how many rounds
blocks plausibly cost, as a bracket:
* If even the LOWER bracket moves E by more than 0.2 (about 2 se of the headline), control mode's absolute E is
  materially wrong, and S1 is justified on that alone.
* If even the UPPER bracket is under 0.1, the W-side gap is small, and the remaining case for 1v1 is the D-side
  responses (S2).

Cost: 1 agent-day and ~3 core-hours. It does not replace the duel. It tells us how urgently the duel is needed.

### 3.0a S0 result (2026-12-04): blocks alone erase most of EE's control credit

**Verdict.** Even the LOWER bracket moves E by **+0.70 +- 0.06**, 3.5 times the 0.2 trigger. The gauntlet's creatures
blocking EE's Opalescence-animated attackers delay EE's kill by **+0.80 to +2.26 rounds**. That puts the corrected E at
**6.52 to 7.95**, against the headline 5.822 and EE's raw W of 6.610. So control mode's -0.79 control credit (E - W)
shrinks to about -0.09 at the lower bracket and turns into a +1.3 penalty at the upper. Measured as EE's race-win share,
the outcome-relevant number, blocks cost **4.0 to 5.3 pp** (31.4% -> 27.3% / 26.1%). That is already past section
3.1's 3 pp threshold. **S1 (the two-way duel) is justified on this alone.** It also means the section 1.4 estimate
for gap 1 (+0.15 to +0.6) was too low: the measured LOWER bracket sits above its top.

**Method (no engine change).**
* EE's 200 control games and the gauntlet's baseline games (65 decks x gi 0-19, 1,300 games) were re-run with
  `--game-trace-dir` on the frozen control-mode binary (`build/frozen/control-mode/1097c7d98be3`, src tree
  `1097c7d98be3`). Every one of the 1,500 games is digest-identical to the v4 baseline and EE runs. Every traced EE W
  equals the schedule's W. Every gauntlet K equals the v2 arm (d) results' K (130,000 / 130,000 pairs).
* EE's attackers per round come from its trace: the nonland permanents untapped before COMBAT and tapped after it.
  Their P/T is the mana value under Opalescence (and every permanent under Enchanted Evening). In all 200 games the
  attackers' summed power equals the logged ATTACK damage, with no mismatched round.
* The gauntlet board EE attacks into is the gauntlet's board at the END of its previous turn (EE on the play faces
  the end of turn r-1, on the draw turn r): names, tapped flags and counters. P/T is base plus +1/+1 counters,
  re-based under EE's statics at that combat: Opalescence animates the gauntlet's non-Aura enchantments as MV/MV, and
  with Enchanted Evening every gauntlet permanent is MV/MV (tokens and lands die).
* Per pair, `scripts/true1v1_s0.py` replays EE's attacks round by round against that board (open loop). Each blocker
  takes one attacker, the biggest attackers first. The best blocker for each attacker is survive-and-kill, then
  survive, then trade, then the cheapest chump; deathtouch, first strike and indestructible are honoured. Dead
  attackers and blockers stay dead. After its real kill round EE keeps attacking with its last attack force. EE's
  own schedule effects act on the gauntlet's board. The Wave + Opalescence loop leaves no blocker from its round. The
  Wave alone exiles up to 3 creatures (5 counters, the reserve2 headline). Oblivion Ring takes the biggest nonland
  permanent, and Calming Verse takes everything. W' is the first round EE's cumulative damage reaches the passive
  opponent's life. The pair is re-scored with `control_score.pair_terms` (chain form) on the v2 arm (d) results
  (`ee-v2-d-results.json`, the headline), so locked pairs (D = inf) are untouched by construction.
* se: a crossed bootstrap (200 reps). It resamples the EE games within parity and, independently, each deck's
  gauntlet seeds within parity. Each distinct (EE game, gauntlet game) pair is counted once: 200 x 65 x 10 = 130,000
  pairs over 1,300 distinct gauntlet games. The same convention as the report's `se_crossed`, and conservative.

**Policies.** The headline bracket is [LOWER, UPPER]. The other rows move one axis each.

| policy | gauntlet blocks with | its board after its own kill round | W delay (rounds) | E | dE | race win | baseline race wins lost |
|---|---|---|---|---|---|---|---|
| baseline (v2 arm (d), chain) | -- | -- | -- | 5.822 | -- | 31.4% | -- |
| **LOWER**: plays its goldfish line, untapped leftovers block | creatures untapped at the end of its turn | none | **+0.80 +- 0.06** | **6.52 +- 0.11** | **+0.70 +- 0.06** | **27.3% (-4.0 +- 0.5 pp)** | 12.9% |
| LOWER + EE spends idle Wave counters on blockers | as LOWER | none | +0.78 +- 0.06 | 6.51 +- 0.11 | +0.68 +- 0.05 | 27.4% (-4.0 +- 0.5) | 12.6% |
| LOWER, board carried past its kill | as LOWER | last board, frozen | +1.36 +- 0.09 | 7.07 +- 0.14 | +1.25 +- 0.08 | 27.2% (-4.2 +- 0.5) | 13.4% |
| UPPER, nothing past its kill | every creature (held back) | none | +1.20 +- 0.09 | 6.89 +- 0.13 | +1.07 +- 0.08 | 26.3% (-5.0 +- 0.5) | 16.0% |
| **UPPER**: holds every creature back, all block | every creature | last board, frozen | **+2.26 +- 0.14** | **7.95 +- 0.18** | **+2.12 +- 0.14** | **26.1% (-5.3 +- 0.6 pp)** | 16.9% |

How to read it:
* **The E bracket is wide, but the race bracket is narrow (-4.0 to -5.3 pp).** About half of the E gap between the
  brackets comes from the gauntlet's board after its own kill round. Those pairs EE has already lost, so in a real
  game their W does not matter, but E still averages it. In the pairs EE wins at baseline, the delay is +0.74 to +1.20
  rounds, and 13-17% of those wins are lost.
* **EE's idle Wave barely helps** (-0.02). At EE's combat the Wave either is not on the board, has spent its
  counters, or is already the Opalescence loop, whose locked pairs do not read W.
* **UPPER's race share is pessimistic for EE.** A gauntlet that holds every creature back also kills later, and
  `race_win` reads the UNDISRUPTED K. The true race cost is likely nearer LOWER's -4.0 pp.

**Per deck (full table: `logs/control-mode/true-1v1/s0/s0-bracket.txt` in this worktree).** The five decks that move
most by the LOWER bracket (dE lower / upper; race-win change at LOWER):

| deck | E0 | dW lower / upper | dE lower | dE upper | race win at baseline -> LOWER |
|---|---|---|---|---|---|
| beasts | 5.474 | +2.07 / +3.20 | +2.00 +- 0.24 | +3.12 +- 0.27 | 46.0% -> 37.1% |
| hydras | 5.529 | +1.97 / +3.43 | +1.88 +- 0.24 | +3.31 +- 0.24 | 50.2% -> 38.6% |
| sea | 5.381 | +2.11 / +3.46 | +1.85 +- 0.17 | +3.13 +- 0.25 | 60.9% -> 46.5% |
| creature_giving | 6.240 | +1.70 / +3.39 | +1.67 +- 0.22 | +3.34 +- 0.24 | 16.2% -> 9.8% |
| landfall | 5.399 | +2.03 / +3.54 | +1.63 +- 0.23 | +3.03 +- 0.23 | 62.7% -> 48.0% |

* By race-win change the largest losses are landfall -14.8, snow -14.5, sea -14.3, hydras -11.6 and merfolkturns
  -11.5 pp (LOWER; each about +- 2-3 pp). These are the slower creature matchups, where control mode credits EE most.
* The burn and combo decks barely move: worldfire +0.02, modernrwburn +0.05, onedropburn +0.08, auras +0.13,
  midrangeburn +0.13 and burn +0.17 at LOWER.
* Breaching shows +3.67 at UPPER only because its turn-3 kill leaves a board that is carried forward. Its LOWER is
  +0.51, and its race share does not move (2.1%).
* All 65 decks have a positive LOWER dE. 63 are past 2.5 se, and 58 are above 0.2.

**What S0 does not include (it is a bracket on BLOCKS, open loop):**
* The gauntlet's lifegain, removal of EE's animated board, and its tricks and pumps. All of these add delay
  (gaps 2-3).
* Anthems and lords on its blockers (base P/T only), and gang blocks. Both add delay.
* EE re-planning: holding back blockers of its own, using the Wave proactively on blockers before Opalescence, or
  a Calming Verse to clear the board. These subtract.
* The gauntlet's slower clock when it holds back, which helps EE's race share at UPPER.
* The gauntlet's board in the DISRUPTED control-mode cell, which can differ from its baseline board beyond what
  EE's schedule effects remove.

The first two push the truth above LOWER. EE's re-planning is the main mechanism that could pull it back down, and
only a duel measures it.

**Cost.** One pooled `mtg --batch` of 1,500 traced games in the small-job lane (2 slots, `--cap-gb 3`): **2.10
core-hours** (EE's 200 games 1.72, the gauntlet's 1,300 games 0.38). Wall time was **1 h 23 min** on 2 threads, after
2.5 h queued behind the lane's builds. The analysis is ~5 single-core minutes per pass. Reproduce:
`python3 scripts/true1v1_s0.py --traces build/scratch/true-1v1-s0/run1/traces --results
<control-mode>/logs/control-mode/ee-v2-d-results.json --cards build/frozen/control-mode/1097c7d98be3/cards.json`. The
manifest and launcher are copied to `logs/control-mode/true-1v1/s0/trace-{manifest.json,launch.sh}`. The traces are
regenerable scratch on the build volume.

### 3.1 The deciding experiment (needs S1)

**Matchups:** 13 gauntlet decks, chosen to cover every gap class while staying cheap (goldfish ms per game in
parentheses):

| deck | why |
|---|---|
| stompy (200) | fast creatures: blocks and race |
| burn (117) | burn to face vs at EE's animated creatures |
| dragons (135) | Lightning Bolt, Scourge of Valkas, fliers |
| critter (142) | lifegain (Soul Warden, Auriok Champion) and creatures |
| creature_giving (482) | lifegain (Essence / Soul Warden, Suture Priest), Massacre Wurm |
| antilife (223) | Reverent Silence (wipes every enchantment), Swords to Plowshares |
| mill (683) | Counterspell, Drown in the Loch, Fatal Push |
| spirits (384) | Mausoleum Wanderer, hexproof Geist / Drogskol Captain |
| merfolk (194) | Vodalian Hexcatcher, a creature swarm |
| giants (147) | Pyroclasm against an animated board |
| elementals (1,254) | Foundation Breaker, Fury, Fulminator Mage |
| pd (2,482) | the slow creature matchup where control pays most; Acidic Slime |
| breaching (23) | the fast combo control cannot stop (sanity row) |

Hinata (Remand), Beasts and Snow are left out on cost (30-34 s per goldfish game). Counters are covered by mill,
spirits and merfolk.

**Pairing (the key design point):** each duel is an (EE seed, gauntlet seed) pair that ALREADY has a control-mode
result in the v3/v4 cache: EE's 200 control games x the deck's 20 opposite-parity baseline seeds. 100 pairs per deck
are drawn at random from those 4,000 (50 per EE parity), with a fixed sampling seed. Both sides start from the same
library order and keeps as in the cached pair (2.6), so the comparison is pair for pair: the control-mode race outcome
against the duel outcome on the same two shuffles. That is a McNemar-type paired test, which is much more powerful
than comparing two deck means.

**Arms (all on the same pairs):**

| arm | what the gauntlet can do to EE | what it isolates |
|---|---|---|
| A: one-way duel | damage to EE's life only (burn and combat); no blocks against EE, no removal of EE's objects, no lifegain effect on EE's target | **validates the runner** against control mode. The residual difference is the closed loop (EE's Wave and removal see the real board) |
| B: two-way S1 duel | everything sorcery-speed: blocks (searched), removal and sweepers on EE's projections, lifegain, enchantment removal | **the answer:** B vs control mode (and B vs A, the gauntlet's interaction itself) |
| B-blocks (optional) | B without blocks against EE | the share of gap 1 |
| B-removal (optional) | B without removal / sweepers / enchantment removal on EE | the share of gaps 2 and 5 |

**Size and cost.** 13 decks x 100 pairs = 1,300 duels per arm. A + B = 2,600 duels, about 3.6-7.2 core-hours at
5-10 s per duel (range 2-22). With the two ablation arms it is 5,200 duels, about 7-30 core-hours, which is 20-75
minutes of wall on 24 threads. It is ONE pooled `--batch` over every arm (never a loop of per-arm batches), and it is
the box's one big process.

**Precision.**
* Per deck, a win share from 100 duels has se of about 4.6 pp unpaired, and less paired.
* Pooled over 13 decks, about 1.3 pp.
* The paired B-vs-control difference detects a 3 pp overall shift at more than 2 se.

**Decision rule (default):**
* **|B - control| <= 3 pp overall, and no deck past 2.5 se:** control mode stands as the volume tier, with B's offset
  as a disclosed calibration shift. 1v1 stays a periodic validation tier (S1 only).
* **|B - control| > 5 pp, or more than 3 decks past 2.5 se:** the duel becomes the REPORTED number for control decks.
  Control mode is kept only as a within-deck screening proxy, and only after a follow-up check that it ranks two EE
  card variants the same way the duel does (sign agreement on a paired card swap). Build S2 next, because the D-side
  responses are the mechanisms still missing.
* **In between:** run the two ablation arms (if not already run) and patch whichever gap carries the difference
  inside control mode if it is patchable (lifegain, the animated Wave as a target). Otherwise treat it as the
  high-difference case.
* **Arm A must agree with control mode** (within about 2 pp, no systematic per-deck pattern) before B is trusted. A
  large A gap means the runner or the closed loop differs from the replay, and that has to be understood first.

**What it does not settle:** S2 and S3 effects (counters held for the right spell, adaptation). If the USER wants
counters in the answer, S2 runs on the same pairs (arm C) at x1.3-2 the cost of arm B.

## 4. Recommendation and defaults

**Recommendation.** Build S1, the two-way mirrored duel at sorcery speed, as the next control-mode milestone after the
v4 run lands, and run section 3.1's experiment on it. S0 has now put a number on the urgency (section 3.0a): blocks alone move E by +0.70 to +2.12 and the race-win share
by 4-5 pp, so the duel is needed, not optional.
Meanwhile, put only the CHEAP D-side patches into control mode v5: the animated Wave as a removal target (with
defaults #5), ward and protection, and the post-hoc lifegain W'. They cost 1-3 agent-days, and they keep the replay
honest where it can be. Do not invest in the structural gaps inside the replay. The analysis says the largest gap,
EE's W against a board that blocks, removes and gains life, cannot be reached there. The duel is the cheapest
instrument that can reach it, and it reuses `ctrlinject`, `ctrlblock` and the stage-2 pairing almost unchanged.

**Defaults taken (each can be overridden):**
1. Architecture: the mirrored duel (two authoritative states, projections, a two-way channel), not a shared-state
   engine. *Why:* it avoids the ~2,600-site single-player refactor and the lockstep audit, and it is the co-sim
   stepping stone the USER already favoured.
2. Each side's lookahead treats the opponent as passive, with `RulePlan` projecting blocks. Reality interrupts and
   the side re-searches. *Why:* cost stays at about two goldfish games, with no opponent search inside a search.
3. Real blocks are SEARCHED: enumerate, order by `RulePlan`, score with the race-aware leaf. *Why:* the no-greedy rule.
   A rule-based declaration is a greedy pick for an agent with depth remaining.
4. Objective: race-aware lexicographic (survive, then kill fastest). The opponent's clock comes from its value
   sidecar (or horizon rollout) on one seeded determinisation of its hidden zones. *Why:* blocks and removal have no
   value under turns-to-win, and this never reads the opponent's real hand.
5. Each side stays clairvoyant on its own library and never on the opponent's. *Why:* the repo's accepted model,
   symmetric between the two sides.
6. Mulligans: each deck's own shipped keep table; EE's default route. Shared bias, disclosed.
7. Metric: EE's win share, equal weight over decks, both parities, unresolved at 15 = not won (reported).
8. Experiment: 13 decks x 100 pairs, paired to the cached control-mode cells, arms A + B (+ the two ablations), one
   pooled batch, and the decision rule of 3.1.
9. Control mode v5 takes only the cheap D-side patches listed above.

**Questions that need the USER (nothing waits on them; the defaults above are being taken):**
* **Q1, blocks and the no-greedy rule.** In a duel, the defender's real block declaration is a decision of a searched
  agent. The default searches it (compliant, about 10-30 combat resolutions per declare-blockers step). The
  alternative is to treat `ctrlblock::RulePlan` as a standing exemption, like attacks and mana payment, which is
  cheaper and simpler. That would ADD a greedy site, and only the USER may do that. Which do you want?
* **Q2, a real-play anchor (a deck fact only the USER has).** Do you have a rough sense of Enchanted Evening's real-play
  win rate, or of its best and worst kinds of matchup? The duel's absolute numbers would then have a sanity target
  beyond the control-mode comparison. No need to be precise; "beats creature decks most of the time, loses to burn
  and combo" is already useful.

## 5. Provenance

* Inventory: `scripts/true1v1_inventory.py` (this branch). Output on the host drive:
  `logs/control-mode/true-1v1/inventory.{txt,json}` in the `true-1v1` worktree (gitignored).
* Bounds: `scripts/true1v1_bounds.py` on `logs/control-mode/ee-v2-d-results.json` (the control-mode worktree's v2
  arm (d) results, 2026-12-02). Output: `logs/control-mode/true-1v1/bounds.txt`.
* S0 bracket: `scripts/true1v1_s0.py` on traces of the frozen `1097c7d98be3` games (section 3.0a). Output:
  `logs/control-mode/true-1v1/s0/s0-bracket.{txt,json}` in the `true-1v1` worktree (gitignored).
* Engine survey: a read-only exploration of `feature/control-mode` at `fecb8030f` (line numbers as of that commit).
* Sources: `docs/design/control-scoring-mode.md` (sections 3, 5.3, 6.3, 7), `docs/design/control-mode-stage2-report.md`
  (sections 14.1-14.10), `docs/design/control-mode-user-references.md` (section 6), the keyword audit
  (`wip/ctrl-keyword-audit`: `logs/control-mode/ctrl-keyword-audit.md`), gang blocks (`wip/ctrl-doubleblock`:
  `logs/control-mode/ctrl-doubleblock.md`), `logs/control-mode/defaults-2026-12-04.md`, `test/suite_cost.json`, and
  `src/cards/data/cards.json` for every card fact.
