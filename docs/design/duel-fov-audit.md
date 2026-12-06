# Force of Vigor in the true-1v1 duel: audit (2026-12-05, branch wip/duel-fov)

Status: done (fix 53655a951; this doc). Scratch: build/scratch/duel-fov/.

## Why

The USER, 2026-12-05: *"it is weird the cast is that rare, though. There are some good targets. A solid example would be
fluctuator, though the deck can cycle in advance and Cyclone is a very strong case."* and *"Also note the Enchanted
Evening -> Force of Vigor line. The spell can hit other threats as needed."*

exp5 (RDW arm) counted 28 Force of Vigor (FoV) casts in 1,600 duels, all through the one off-turn route the duel has
(in response to a cycle that Unpredictable Cyclone would replace). Own-turn hard casts were not counted there.

## 1. What is modelled (code audit at origin/wip/duel-s1 3faefc1f0)

Card text (`src/cards/data/cards.json`): *"If it's not your turn, you may exile a green card from your hand rather than
pay this spell's mana cost. Destroy up to two target artifacts and/or enchantments."* Enchanted Evening (EE): *"All
permanents are enchantments in addition to their other types."* (layer 4, CR 613.1d; target legality is read off the
permanents' current characteristics when FoV is cast, CR 601.2c, and again on resolution, CR 608.2b.)

The duel (`src/duel/`) runs each side in its own GameState, as player 0; the other side appears there as
definition-less PROJECTIONS (controller 1, `def_absent`, characteristics baked by `Snapshot` in the owner's state).

| Where | Window | Payment | Targets | EE type change seen? |
|---|---|---|---|---|
| EE's own turn, main phases: TurnSolver's FoV post-pass (one cast variant per target set, `DestroyUpToArtEnchOptions`, restricted by `EnchantedEveningProvider::DestroyUpToArtEnchTargetOptions`: no empty set, never our own permanent), resolution `ResolveDestroyUpToArtEnch` | sorcery-time instant on our own turn only (no stack interaction in the duel) | mana `{2}{G}{G}` only -- correct, the pitch is "not your turn" only | the opponent's projections (either printed type, or everything under EE) | YES. EE is a real permanent in EE's state; `RefreshTypeStatics` retypes every battlefield permanent, projections included, at the turn-start `TypeStaticsSbaCheckpoint` (GameEngine.cpp) after `Project` put the projections in. |
| Opponent's turn, `CycleResponse` (DuelRunner.cpp) -> `SearchFov` (DuelChannel.cpp): only when the opponent cycles a card whose draw a replacer (Unpredictable Cyclone) would replace (AIEngine executor hook) | in response to that cycling ability, before the replacement | mana if EE's untapped sources pay it (sound dominance), else the PITCH, the exiled card searched later (`SearchPitch`) | the cycler's permanents that are artifacts / enchantments in the CYCLER's state, minus hexproof | **NO (defect A).** In the cycler's state EE is a `def_absent` projection, which `TypeStaticsOnBattlefield` skips, so its static never applies there. Under EE only the printed artifacts / enchantments were candidates. |
| Opponent's turn, any other window (upkeep, its main phase, declare attackers / blockers, end step) | NOT MODELLED | -- | -- | -- |
| Goldfish (EE's parked solo mode) | own main phases, hard cast | mana only; the off-turn pitch is a bracketed NOT-MODELLED clause in cards.json (lock step 7 lives on `backup/2026-11-26/ee-analysis-lock`) | as row 1 | yes |

Other findings of the audit:
* **Defect C (projection drops shroud).** `Snapshot` copies a projection's Hexproof and Indestructible but not SHROUD,
  which this engine computes from grants (`PermanentHasShroud`: Lightning Greaves on a creature, Sterling Grove's
  "other enchantments you control have shroud", a shroud Aura on a land). So EE could target a Greaves-equipped Giants /
  Dragons creature with FoV (under EE), Oblivion Ring or Parallax Wave, and -- the larger effect -- the opponent could
  target EE's Grove-protected enchantments (Opalescence creatures, Wave, the lock pieces) with its removal and burn.
  The control replay already writes Grove's shroud as hexproof (ControlInject `GroveShroudHolds`); the duel did not.
* **The response scorer is myopic.** `SearchFov` scores each target set by `DefenderLeaf` on one determinised copy just
  after the cycle resolves. The leaf prices CREATURES only (board material and a chump-aware race), so destroying
  Unpredictable Cyclone is worth something only when THIS cycle's walk would put a creature onto the battlefield, and
  destroying an engine, an artifact or a land is worth nothing; ties go to pass (the existing unit test pins exactly
  that: *"nothing to stop: pass (keep the cards)"*). Holding FoV is not priced either. This is a modelling limit of
  the 1-ply leaf, not a target-legality bug; it is left as it is (an open item, section 6).
* **Own-turn casts read the board through the race lookahead and the forecast**: removing a creature counts through
  the race, removing a noncreature permanent only through the counterfactual forecast (`develop`, RD / RDW arms:
  `ForecastAlt` per noncreature nonland permanent). Lands are priced by neither.
* `SearchFov` ignored shroud on the cycler's own permanents (only hexproof). Inert before the EE fix (no printed
  artifact / enchantment of the pool has shroud), live after it (a Greaves-equipped creature): fixed with defect A.
* The pitch is correctly confined to the opponent's turn; mana dominates it. The duel offers EE no other instant-speed
  action on the opponent's turn except Parallax Wave in the declare-attackers window (`CombatResponse`).
* **Fluctuator is not in the duel gauntlet** (the 16 opponents: antilife, breaching, burn, creature_giving, critter,
  cyclone, dragons, elementals, giants, merfolk, mill, modernrwburn, onedropburn, pd, spirits, stompy). Against it FoV
  would have a printed artifact target on EE's own turn; there is no response window for its cycling (Fluctuator is a
  cost reducer, not a draw replacer, so `CycleResponse` never fires) and none at its end step.

## 2. Counts: how often FoV is cast, and when it could have been

**exp5's "fov 28" counts only the off-turn response route** (`rsp_fov`, the `CycleResponse` casts). Own-turn hard casts
go through the ordinary search and were never counted. A traced replay of 32 exp5 RDW duels (2 per opponent, fixed RNG
seed 20261205; frozen exp5 binary `build/frozen/duel/a534f84dcead/mtg`, exp5's cards; 31 / 32 reproduce exp5's digest
and winner, the 32nd -- modernrwburn e099 -- is the known traced-route mulligan difference fixed in 2253d89d6) gives,
per EE turn (`build/scratch/duel-fov/exp5rep/`, census `tools/fov_census.py`):

| opp | duels | EE wins | EE turns | EE out | FoV in hand | own turn: FoV + a legal target | ... + >= 4 sources | of which printed art/ench | of which EE + opp creature | hard casts | responses | EE turn ends with FoV payable off-turn | ... + printed target | ... + EE + opp creature |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| antilife | 2 | 0 | 7 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| breaching | 2 | 0 | 6 | 0 | 4 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| burn | 2 | 0 | 7 | 0 | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| creature_giving | 2 | 1 | 12 | 2 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| critter | 2 | 1 | 12 | 0 | 8 | 3 | 3 | 3 | 0 | 0 | 0 | 8 | 3 | 0 |
| cyclone | 2 | 2 | 12 | 0 | 2 | 0 | 0 | 0 | 0 | 0 | 1 | 3 | 1 | 0 |
| dragons | 2 | 0 | 11 | 0 | 6 | 3 | 2 | 3 | 0 | 2 | 0 | 0 | 0 | 0 |
| elementals | 2 | 1 | 12 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| giants | 2 | 1 | 15 | 7 | 8 | 6 | 2 | 3 | 4 | 2 | 0 | 5 | 1 | 2 |
| merfolk | 2 | 2 | 14 | 2 | 14 | 1 | 1 | 1 | 0 | 1 | 0 | 10 | 0 | 1 |
| mill | 2 | 2 | 19 | 12 | 13 | 7 | 3 | 0 | 7 | 2 | 0 | 9 | 0 | 5 |
| modernrwburn | 2 | 0 | 5 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| onedropburn | 2 | 0 | 4 | 0 | 2 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| pd | 2 | 1 | 11 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| spirits | 2 | 1 | 12 | 3 | 5 | 4 | 0 | 4 | 0 | 0 | 0 | 5 | 4 | 0 |
| stompy | 2 | 1 | 12 | 1 | 9 | 2 | 2 | 2 | 0 | 0 | 0 | 5 | 0 | 0 |
| **ALL** | 32 | 13 | 171 | 27 | 72 | 26 | 13 | 16 | 11 | **7** | **1** | **45** | 9 | 8 |

Columns: "legal target" = an opposing nonland printed artifact / enchantment, or anything opposing while EE is on our
battlefield, at the start of our turn; "sources" = lands + Utopia Sprawl / Wild Growth (a rough mana ceiling, not the
spend the turn needed); "payable off-turn" = at the end of our turn FoV is in hand and either another green nonland
card is in hand (the pitch) or >= 4 sources are untapped. Indestructible targets (Heliod) are not excluded.

Readings:
* **FoV is cast on EE's own turn much more than exp5's counter suggested: 7 hard casts in 32 duels** (dragons: Lightning
  Greaves, Sol Ring; giants: Sol Ring, Fire Diamond under EE; merfolk: Aether Vial; mill: Ruin Crab / Hedron Crab under
  EE), against 1 response cast (Cyclone e024, pitched Calming Verse). On the 13 own turns with FoV, a target and >= 4
  sources, 7 casts; the 6 non-casts were turns that spent the mana on the lock instead (critter e161: Opalescence /
  Parallax Wave, and T4's only legal target was Heliod, indestructible; stompy e005: Opalescence / Wave; spirits:
  fewer than 4 sources), all in duels EE won or that turned on the lock.
* **EE rarely has Enchanted Evening out** (27 of 171 turns, 16%; mostly mill and giants), so the EE -> FoV line the USER
  names is rare simply because EE is rarely on the battlefield while FoV is in hand (11 own turns, 2 casts).
* **The missing piece is the opponent's turn.** At 45 of EE's turn ends (26%) FoV was in hand and payable off-turn;
  at 9 the opponent had a printed artifact / enchantment and at 8 EE was out with an opposing creature. The duel offers
  no window there except Cyclone's cycle (1 of 16 opponents), so none of these 45 can be used.

## 3. Defects and the fix (commit 53655a951 on wip/duel-fov)

**Defect A -- the response route did not see the responder's Enchanted Evening.** `SearchFov` collected the cycler's
permanents with `p.card.HasType(Artifact) || p.card.IsEnchantment()` in the CYCLER's state. EE's static is applied by
`RefreshTypeStatics`, which reads `TypeStaticsOnBattlefield`, which skips `def_absent` permanents -- and EE is exactly
that in the opponent's state (a projection). So under EE only the cycler's printed artifacts / enchantments were
candidates, where every permanent was legal. Fix: `ReadResources` (on EE's thread, EE's own state) records the
projection numbers of EE's Enchanted Evenings; `CycleResponse` checks one is still on the cycler's battlefield (the
cycler's turn may have removed it) and passes `every_permanent_enchantment` to `SearchFov`, which then admits every
cycler permanent. `SearchFov` now also refuses shroud (`PermanentHasShroud`): inert before (no printed artifact /
enchantment of the pool has shroud), needed once a Greaves-equipped creature is a candidate.

**Defect C -- projections lost shroud.** `Snapshot` baked Hexproof and Indestructible onto a projection but not shroud,
which the engine derives from grants that a definition-less projection cannot see (Lightning Greaves' equipped creature,
Sterling Grove's other enchantments -- under EE every other permanent of EE's, lands included -- and shroud Auras on
lands). Fix: `Snapshot` evaluates `PermanentHasShroud` in the owner's state and bakes it as Hexproof (to the other side,
the only one that targets a projection, the two are the same restriction; the control replay does the same for Grove).
This reaches beyond FoV: EE's FoV / Oblivion Ring / Parallax Wave can no longer target a Greaves-equipped Giants or
Dragons creature, and the opponent's targeted removal can no longer target EE's Grove-protected enchantments.

Neither change touches a default or a heuristic: both are rules corrections (CR 601.2c with layer 4, CR 702.18a).
Both are duel-only code (`src/duel/`), so goldfish / control play cannot move.

Unit tests (`test/unit/test_duel.cpp`, 2 new cases, both pass; all 23 `Duel*` cases pass, run as a standalone
`test_duel.cpp` + doctest main linked against the build's `libmtg-core.a`, `build/scratch/duel-fov/ut/`):
* *Duel response: under the responder's Enchanted Evening, Force of Vigor reaches the cycler's creatures* -- a Cyclone
  board with two Goblin Guides (one wearing Lightning Greaves) and a creature-less library: without the flag the search
  passes (unchanged), with it the target set holds the unequipped Guide and never the equipped one.
* *Duel projection: shroud from Lightning Greaves and Sterling Grove is baked as hexproof* -- Greaves' creature and,
  once a Grove is out, Opalescence project with hexproof; the plain creature and the Grove itself do not.

## 4. Measurement (paired, small)

Binaries: `bin_base` = origin/wip/duel-s1 3faefc1f0, `bin_fix` = 53655a951 (both `./build.sh` Release, run through
`scripts/box_lane.sh --slots 2`). Same cards.json (the worktree's), same manifest: the 32 RDW duels of section 2 plus
16 more RDW Cyclone duels (fixed RNG seed 777) so the response route is exercised. Output
`build/scratch/duel-fov/ab_{base,fix}/`, compare `tools/ab_compare.py`.

* **Duels: 46 / 48 byte-identical (both sides' digests); EE wins 28 / 48 in both arms.** The two that move:
  * `cyclone e104` (defect A): EE had Enchanted Evening out when Cyclone cycled Street Wraith. Base: FoV (pitched
    Utopia Sprawl) on Unpredictable Cyclone alone. Fix: FoV on **Steam Vents + Unpredictable Cyclone**, a target the
    base could not see. Same winner and round (EE, round 7). (The leaf does not price a land, so the pair ties with
    Cyclone alone and `SearchFov`'s larger-sets-first order keeps the pair; destroying the extra land is weakly better.)
  * `merfolk e068` (defect C): Sterling Grove was out, so EE's other enchantments now project with shroud. On its turn 6
    the opponent's search chose differently with the smaller target menu. Base: it played Sink into Stupor as its land
    (the MDFC back) and cast Vodalian Hexcatcher; EE then cast a second Opalescence and on turn 7 a hard-cast FoV on
    Aether Vial. Fix: it CAST Sink into Stupor on the Sterling Grove (the only one of EE's enchantments still
    targetable -- the Grove's grant excludes itself), EE then cast Enchanted Evening into Opalescence (the land lock)
    and won without the FoV cast. Same winner and round (EE, round 7).
  * The Greaves duels in the sample (dragons e155, giants e149 / e159) are identical: FoV / Wave never targeted a
    Greaves-equipped creature in them.
* FoV casts in the 48 duels: responses 8 -> 8, own-turn hard casts 11 -> 10 (the merfolk line above).
* **Goldfish identity: 8 EE goldfish games (seed 9000, d5 b20), digest 5d33f0fcbd81094b in both arms.** Expected: the
  patch is in `src/duel/` only.
* Unit tests: the 23 `Duel*` cases pass; CI (Windows) on 53655a951: success (run 47530026641).

A 48-duel sample cannot measure a win-rate effect of this size; it shows the fix acts where the audit says it should
and nowhere else.

## 5. Why FoV is cast "so rarely" -- the answer

1. **It is not as rare as the counter said.** exp5's 28 counts only the off-turn response route; own-turn hard casts
   (about 7 per 32 RDW duels in the replay, 11 per 48 in the A/B sample) were never counted.
2. **The opponent's turn has no FoV window except one.** The duel offers FoV off-turn only in response to a cycle that
   Unpredictable Cyclone would replace (1 of 16 opponents); there is no upkeep, combat or end-step window, so the
   pitch -- the half of the card that makes it free -- is unusable against 15 opponents. In the replay, EE ended 45 of
   171 turns (26%) holding a FoV it could have cast off-turn; 9 of those with a printed artifact / enchantment target
   on the opponent's board, 8 with Enchanted Evening out and an opposing creature.
3. **Enchanted Evening is rarely out with FoV in hand** (EE on the battlefield on 16% of EE's turns; 11 own turns with
   EE + FoV + an opposing creature in the replay, 2 casts), so the EE -> FoV line is rare by board state.
4. **The response route under EE was blind (defect A, fixed)** -- rare in practice (one duel of 18 Cyclone duels).
5. **The response scorer only values a creature arriving now**: FoV on Unpredictable Cyclone fires only when this
   cycle's walk would cast a creature on the determinisation; the engine's future value is unpriced (open item).
6. **Against Cyclone FoV works**: 8 response casts in 18 Cyclone duels, all on the Cyclone, all pitched.
7. **Fluctuator** is not in the duel gauntlet, so the USER's example is unmeasured here; see section 1 for what would
   and would not be modelled against it.

## 6. Open items / questions for the USER

* **Off-turn FoV windows (the main gap).** Build a FoV window on the opponent's turn: at its declare-attackers step
  (jointly with Parallax Wave and the blocks, like `CombatResponse` -- under EE FoV kills attackers) and at its end step
  (the parked lock step 7 build on `backup/2026-11-26/ee-analysis-lock` is the goldfish version of that window), with
  the pitch searched as it is now. My default: recommend building it on the duel branch next (a completeness change:
  "pass" stays candidate 0, so it only adds options). It moves every RW / RDW duel where EE holds FoV.
* **The response leaf.** `DefenderLeaf` prices creatures only, so killing an engine (Cyclone, Aether Vial, Manabarbs,
  Fluctuator) or a land off-turn is worth nothing unless a creature appears at once. A forecast-based score (the
  counterfactual forecast already prices removing a noncreature permanent on EE's own turn) would close this. Default:
  leave it until the off-turn windows exist, then score all windows the same way.
* **Fluctuator in the gauntlet?** The USER named it as a good target; it is not one of the 16 opponents. Default: not
  added (gauntlet membership is the USER's call).
* **Cross-side statics in general** (duel-s1-plan.md 3.2 / 6 item 3) are still not projected: in the opponent's state
  EE's Enchanted Evening / Opalescence do not apply, so e.g. the opponent's own land drop under EE + Opalescence does
  not die until EE's next turn projects it. Defect A is one instance, fixed locally in `SearchFov`; the general fix is
  the plan's open item, not done here.

## 7. Off-turn Force of Vigor windows (branch wip/duel-fov, rebased onto origin/wip/duel-s1 5c286dbc1 / e11b46567)

### 7.1 What was built (commits 502f8efde, b79751ae7)

* **Three windows on the opponent's (X's) real turn, one searched node each:** in response to a cycle Unpredictable
  Cyclone would replace (the old route), at X's **declare-attackers step** jointly with the responder's Parallax Wave
  and blocks (`SearchFovCombat`: for each target set the attackers are rebuilt and the responder's existing Wave /
  block decision is searched on that board), and at X's **end step** (`duelhook::t_end_step_response`, after the
  end-step triggers, before cleanup). "Pass" is candidate 0 and wins ties, so a cast must strictly beat passing.
* Candidates: pass, every pair, every single of the legal targets (artifact / enchantment, or every permanent under
  the responder's Enchanted Evening; hexproof / shroud excluded; identical permanents folded,
  `CastTriggerTargetFoldKey`; attackers never fold with non-attackers). At a finite budget a pair is scored only when
  both its classes are among the `kFovPairTop` = 4 best singles (budget re-pricing; every pair at unlimited budget).
* Payment: mana when the responder's untapped sources pay {2}{G}{G} (mana dominates the pitch: the lands untap before
  the responder can use them), else the alternative cost; the exiled green card is the searched `SearchPitch`.
* Unit tests: 28/28 `Duel*` cases (4 new: target classes; pass-first + pair staging + a forward-play scorer; combat
  window under Enchanted Evening / Wave; the end-step hook fires once per real turn). Goldfish identity: 8 EE
  goldfish games (seed 9000) digest **5d33f0fcbd81094b**, units 1567080, equal for the rebased base (the frozen
  origin/wip/duel-s1 binary `build/frozen/duel/1d0cbc749c9f`), the rebased windows binary and the final binary.

### 7.2 The scorer prices the responder's side (task: scorer completeness)

The first version scored a window by what X's board lost: X's state played forward (rest of turn + 2 X turns, the
responder passive), then `DefenderLeaf`. It never saw the responder's cost -- the Force, the pitched card (sometimes
the second Force) and what holding them is worth. In mill e010 it cast on Island + Ruin Crab at declare attackers,
pitching the other Force, for no race gain (leaf tier/clock 1/1000 -> 1/1000).

**The duel had no whole-position evaluation at that point** (a side's own search scores its own goldfish objective;
the forecasts see one side). The closest existing evaluation that includes the responder's side is the searched
pitch's (`SearchPitch`): the responder's own state, hand included, played forward by its own engine for its next 2
turns, read as alive / won (earlier better) / `DefenderLeaf` from its side / resources (`pitch_res`). The scorer
now uses exactly that, with X active instead of passive (`FovForecast`, DuelRunner.cpp):

1. the rest of X's turn by X's engine copy (its model budget), on the candidate's probe;
2. the responder pays on a copy of its own state as of X's turn start, through the real `ApplyResponses` (the Wave
   counters and Forces of the turn so far plus this Force: mana, or the pitch chosen by the same `SearchPitch`,
   memoised per turn and read back by the real pitch, so the window and the real payment agree), then X's turn's
   effects are applied (`Diff` / `Apply`);
3. the responder's next `kFovTurns` = 2 turns by its engine copy, X's turn between them, exchanged through
   `Snapshot` / `Project` / `Diff` / `Apply` exactly as `RunDuel` does; the responder's library shuffled with the
   window's seed (common random numbers), its hand its own;
4. `FovScore` = outcome, won, `DefenderLeaf` from the responder's state, resources -- `SearchPitch`'s keys.

So the Force and the pitched card cost what they would have done for the responder's own next two turns, and the
target is worth what its absence changes in X's turn between. No card weights. Known gaps: no response windows run
inside the forecast (as in every forecast), so a Force held for X's NEXT turn is valued only through what the
responder's own turns do with it; Wave counters the combat continuation spends inside a probe are not charged on the
responder's side (pass and cast alike).

Probe (b100 both sides, the two duels the probe found moving): mill e010 at declare attackers now PASSES (keeps both
Forces); at the end step of the same turn it casts on Island + Island, pitching the other Force (leaf 1/1000 tie;
won on the board key: mill casts fewer creatures with two lands fewer). Critter e161: one cast, Heliod, Sun-Crowned
at declare attackers (pitched the other Force). Both duels keep their winner and round.

### 7.3 Cost (task: CPU per window)

**Why one mill window cost 114 s:** 13 candidates (pass, 6 singles, 6 pairs of the 4 best singles) x (the rest of
mill's turn + 2 full mill turns), each turn played by mill's engine at its model budget. Mill's turns are expensive
in the forecast (several seconds each, mostly late turns with many spells); the window had no price at all: 13
forecasts at the full model budget whatever the responder's own budget. Against a creature deck the same window was
milliseconds (critter: 4 windows, 18 ms), because the old forecast only played the creature deck's cheap turns.

**The fixes (sound fold + budget pricing; nothing refused at unlimited budget):**
* **Identity fold (sound):** two candidates whose probes are the SAME state after the continuation and the
  determinisation (`boardid::BoardsEqual`, complete equality), with the same resume point and cast flag, share one
  score (`SearchFovTargets`; the scorer is deterministic in those inputs).
* **Pitch memo (sound):** the searched pitch is computed once per turn and state and reused by every candidate and
  by the real payment.
* **Budget pricing (`FovForecastMs`):** a window is ONE decision of the responder, priced at its decision budget B
  (`PlayBudgetMs`, 100 in the duel). B is split over the plies the window may play: each forecast engine searches
  with min(model budget, max(1, B / (candidate bound x 2 x kFovTurns))) virtual ms per decision. At unlimited budget
  the forecasts keep the model budget (the scorer without the price); a larger B buys each forecast more search.

### 7.4 Paired sample (48 duels, b100 both sides)

Manifest `build/scratch/duel-fov/w8/ab8_manifest.json` = section 4's 48 RDW duels (32 + 16 Cyclone) with
`a_turn_budget_ms` / `b_turn_budget_ms` 100 and `develop_alt` on (exp7's setting). Three arms, all `./build.sh`
Release, run through `scripts/box_lane.sh --slots 2`: **base** = origin/wip/duel-s1 (frozen `1d0cbc749c9f`, no
windows), **old** = 502f8efde (windows, the board-loss scorer), **new** = b79751ae7 (whole-position scorer + fold +
pricing). Compare `tools/ab_compare2.py`.

| vs base | identical | differ | winner flips | EE wins (base 28) | FoV casts: cycle / attack / end | own-turn hard casts (base 9) | window CPU: windows, mean / median / p90 / max | duel CPU (base 25,831 s) |
|---|---|---|---|---|---|---|---|---|
| old | 44 | 4 | 2 (1 to EE, 1 away) | 28 | 7 / 1 / 4 | 5 | 18 windows, 10.9 s mean, max 126 s (one mill window) | 27,338 s (+5.8%) |
| new | 42 | 6 | 1 (to EE) | 29 | 7 / 1 / 5 | 5 | 27 windows, 4.0 / 1.6 / 14.6 / 16.7 s | 26,637 s (+3.1%) |

* **CPU per window: 10.9 s -> 4.0 s mean, worst window 126 s -> 16.7 s**, even though the new scorer also plays the
  responder's two turns (EE's forecast turns cost ~1-5 s each at the model budget) and runs 27 windows instead of 18
  (it keeps the Force more often, so more later windows open). Forecast CPU over the 48 duels 197 s -> 108 s. The
  identity fold fired once in 27 windows (sound, cheap; it does not carry the saving -- the price does). In the mill
  window the searched pitch (`SearchPitch` at EE's own 100 ms budget, unpriced: it is the existing pitch decision,
  now computed when a window first considers a pitched cast, then reused by the real payment) is 10 of the 14 s.
* **The cost side now counts.** giants e159: the old scorer pitched a Force on Sol Ring at the end of round 1 and EE
  lost (A -> B, round 8 -> 6); the new one waits and casts it on Sol Ring in round 5 with MANA, and the duel keeps
  its winner. merfolk e043: the old scorer pitched a Force on Unclaimed Territory; the new one passes. mill e010: the
  declare-attackers cast on Island + Ruin Crab (114 s window) is now a pass.
* **The flip:** spirits e086 (both scorers): a pitched Force on Aether Vial at the end of Spirits' round 2 (leaf
  clock 4 -> 16); EE wins in round 11 instead of losing in round 5.
* **Still cast on a lower key (open question below):** mill e010 casts on Island + Island at the end step and
  cyclone e104 on Steam Vents + Steam Vents (not the Cyclone) at the end step, each pitching a card, with leaf
  tier/clock tied (1/1000 -> 1/1000) -- won on the board key. Both keep their winner; cyclone e104 ends in round 6
  instead of 11 (base) -- EE loses faster.
* Goldfish identity on the final binary: 5d33f0fcbd81094b, units 1567080 (= base). Unit tests 28/28. CI (Windows) on
  b79751ae7: success (run 47560423208).

48 duels cannot measure a win-rate effect of this size (one flip each way is noise); the sample shows where the
windows act and what they cost.

### 7.5 Open questions for the USER

1. **Casts decided below the race keys.** In 2 of 13 new-arm casts (mill e010, cyclone e104) the cast beats passing
   only on `DefenderLeaf`'s board key (tier and clock tied), and spends two cards (the Force and the pitch) on two
   lands. The evaluation is `SearchPitch`'s, unchanged; requiring a race-key gain for a cast would be a hand rule.
   Default: leave the evaluation as is. Alternative: a longer horizon (kFovTurns 3) so a land's absence reaches the
   clock -- about 1.5x the window CPU.
2. **Price the searched pitch too?** It runs at EE's own budget (10 s of the 14 s mill window). Pricing it would
   change the existing pitch decision's budget whenever a window computed it. Default: unchanged.
3. **Off-turn windows on exp-scale runs:** the windows add about 3% duel CPU at b100 here (Cyclone-heavy sample).
   Default: the windows stay on (completeness: "pass" is always a candidate).

## 8. Casts decided below the race keys: root cause, forecast length, tie rule

Branch wip/duel-fov. The question (7.5 item 1): mill e010 hits Island + Island and cyclone e104 hits Steam Vents +
Steam Vents (not Unpredictable Cyclone) at the end step, each pitching the other Force, with tier and clock tied.
USER: *"You wouldn't think deciding on Cyclone as the target would need more than a 2 turn lookahead."* So the window
was root-caused before measuring a longer forecast. Instrument: `MTG_FOV_DUMP=1` prints one line per forecast ply
(each side's battlefield, hand, life) and every candidate's full keys; `MTG_FOV_FC_MS=<ms>` forces every forecast
decision to that many virtual ms (diagnostic only; both are log / probe tools, off by default).

### 8.1 Cyclone e104, round 4, end step (12 candidates)

**(a) The Cyclone WAS a candidate.** Four target classes (`FovTargetClasses`, DuelChannel.cpp:607): Steam Vents x2,
Mountain, Mountain (tapped state differs), Unpredictable Cyclone (an enchantment in its own right; Enchanted Evening
is out too). Pass + 4 singles + all 7 pairs = 12, every one scored (the top-4 pair cap admits all four classes). No
hexproof / shroud, no trigger resolving at the end step. Not a candidate defect.

**(b) Why it did not score higher.** Every candidate ties on outcome / won / tier / clock / clock2 / board
(`1/0/1/1000/-1000/0`): the forecast's opponent never deploys a creature. In its one full turn inside the 2-turn
forecast it holds Street Wraith with the Cyclone on the battlefield and does **not** cycle -- at the shipped price
(1 virtual ms per decision), at 20 ms (the model budget) and at 100 ms alike. The real turn did (two Street Wraiths
after its draw: Curator of Mysteries, then Emrakul). So no forecast in this window, at any of those budgets, contains
the Cyclone's payoff, and its removal is worth nothing to the score. EE's own forecast turns also re-target: in every
cast candidate that leaves the Cyclone (7 of 7), EE's next forecast turn removes it with Oblivion Ring; in pass,
holding both Forces, EE hard-casts one on Steam Vents + Steam Vents on its own turn and keeps the Ring.

**(c) What decided it: the LAST key.** Pass and the Cyclone candidates score `.../0/-1`, Steam Vents + Steam Vents
`.../0/+1`: the life difference (`DefenderLeaf` `life`, DuelChannel.cpp:332). In that forecast the opponent, with the
Cyclone gone to EE's Oblivion Ring, cycled Street Wraith normally and paid 2 life. Nothing about the target set.
At 20 ms and 100 ms per decision all 12 candidates score exactly the same and the tie keeps pass
(DuelChannel.cpp:736); the duel then ends as base does (B, round 11).

### 8.2 Mill e010, round 5

The same shape. Declare attackers: pass `.../0/0`, all 12 casts `.../-2/0` -> pass. End step: pass `.../-2/1`, **all 12
casts** `.../0/1` -> the first cast in canonical order, Island + Island. The board key differs by Hedron Crab (0/2),
and it differs for every target set alike: with one Force fewer in hand, EE's forecast turn casts Calming Verse
(under Enchanted Evening a one-sided wipe of mill's board); holding both Forces it hard-casts a Force instead. The
unpriced forecast (7.3's `probe_a`, model budget) passes at both windows.

### 8.3 The cause, and the fix

The scorer compares candidates on `FovScore`'s full order (DuelChannel.h `FovScore::operator<`). Below the race keys
(board, life, resources) the order prices the board at the forecast's end, but not the cards each side still holds.
Every cast spends the Force and (pitched) a second card that pass keeps, so between pass and a cast those keys are
not a comparison of positions: in both duels they measured how EE's own forecast turns spend the cards pass keeps
(Calming Verse vs a Force; 2 life of Street Wraith), identical for every target set. That is a **comparison defect,
not a horizon defect**: in e104 the opponent never uses the Cyclone inside the forecast at any budget tried, so a
longer horizon helps only if a later forecast turn happens to.

**Race ties** (`SearchFovTargets`, DuelChannel.cpp:740; `FovScore::RaceLess`): a cast beats pass only when it improves
the race keys (outcome, won, tier, clock, clock2); equal there is a TIE and keeps pass (candidate 0, the order-on-ties
rule). Among the casts (the same cards spent) the full order still picks the target set. No card weights; nothing is
removed from the candidate set (every candidate is still scored). Manifest `"fov_ties": "race" | "full"`.

**Forecast length** (`"fov_window_turns"`, 1..10, `SideConfig::fov_turns`): the responder's turns in the window
forecast (the opponent's turns between them). The searched pitch keeps its own 2-turn horizon (`kPitchTurns`). The
window price (`FovForecastMs`) splits the decision budget over 2 x fov_turns plies, so a longer forecast at the same
budget searches each ply with a smaller share.

### 8.4 Paired sample (section 7.4's 48 duels, b100 both sides)

One pooled batch (`build/scratch/duel-fov/w9/ab9_manifest.json`, binary f4ba23d10, `scripts/box_lane.sh --slots 2`):
the 15 duels in which a window opens, once per arm. The other 33 duels open no window, so every arm plays them
byte-identically to base by construction (no scorer runs before the first window); they are taken from section 7's
run. Identity check: the default arm (2 turns, full order) on the 6 duels where section 7's scorer cast reproduced
section 7's digests 6/6; goldfish 5d33f0fcbd81094b, units 1567080 (= base). Compare: `tools/ab9_compare.py`.

| arm | identical to base | winner flips | EE wins (base 28) | casts / windows (window casts excl. the cycle route) | mill e010 | cyclone e104 (base B r11) | window CPU mean / median / p90 / max, total |
|---|---|---|---|---|---|---|---|
| 2 turns, full order (section 7) | 42 | 1 (spirits e086, to EE) | 29 | 13 / 27 = 0.48 (6) | Island+Island, A r10 | Steam Vents x2, **B r6** | 3.98 / 1.60 / 14.6 / 16.7 s, 108 s |
| 3 turns, full order | 43 | 1 (same) | 29 | 12 / 29 = 0.41 (5) | pass, A r10 | Steam Vents x2, **B r6** | 3.84 / 1.51 / 11.2 / 16.6 s, 111 s |
| **2 turns, race ties** | **46** | 1 (same) | 29 | 9 / 31 = 0.29 (2) | pass, A r10 | **pass, B r11** | 5.07 / 2.56 / 14.6 / 18.8 s, 157 s |
| 3 turns, race ties | 44 | 1 (same) | 29 | 11 / 29 = 0.38 (4) | pass, A r10 | Steam Vents x2, **B r6** | 4.42 / 1.46 / 13.5 / 18.7 s, 128 s |

* **Race ties at 2 turns** demoted 5 casts that won only below the race keys (mill e010, cyclone e104 twice, and the
  board / life casts of critter e161 and cyclone e197); the two casts left besides the cycle route are spirits e086's
  Aether Vial (leaf clock 4 -> 16, the flip) and giants e159's Sol Ring. Mill e010 and cyclone e104 both keep pass;
  e104 then plays exactly as base (EE loses in round 11, not 6). More windows open (31) because the Force is kept for
  later ones; the window CPU total rises 108 s -> 157 s (0.6% of the 26,637 s duel CPU).
* **3 turns** makes the Cyclone's threat visible: e104's pass forecast now reaches the opponent's second turn, in which
  it cycles into Curator of Mysteries and Ulamog (pass leaf clock 2: EE dead in two turns). But the window still picks
  Steam Vents + Steam Vents, on a race gain this time (clock 2 -> 1000). Dump (`w9d/t3dump`): all 11 casts score
  EXACTLY the same (`1/0/1/1000/-1000/0/1`), the Cyclone kill included, because after every cast that leaves the
  Cyclone EE's own next forecast turn removes it with Oblivion Ring (a draw of the window's single shuffled library).
  The exact tie among the casts then goes to the first in canonical order, the Steam Vents pair. The real EE did not
  draw the Ring and lost in round 6. At 2 turns the same forecasts tie with pass too, which is why race ties keeps
  pass there. Window CPU is unchanged at 3 turns (the window price splits the same budget over 6 plies, not 4).
* EE wins are 29 in every arm; 48 duels cannot rank the arms on win rate. What separates them is which casts are
  made and why.

### 8.5 Decision (sound settings; nothing here removes a candidate)

* **`fov_ties` = race is the DEFAULT** (`SideConfig::fov_race_ties` = true; `"fov_ties": "full"` restores section 7).
  It corrects the comparison (8.3) rather than tuning it: a cast must improve the race to beat keeping the cards.
* Verified on the default-flip binary: unit tests 28/28 (race-ties checks in the pass-first case); mill e010 and
  cyclone e104 with no keys in the manifest reproduce the race-ties arm's digests byte for byte.
* **`fov_window_turns` stays 2.** 3 turns is sound and costs the same at the shipped budget, but on this sample it
  re-introduces e104's losing cast (now on a real race gain that rests on one shuffled draw of EE's own library) and
  makes 2 more casts than 2 turns with race ties. The key stays in the manifest for a larger measurement.
* **Open (the remaining e104 cause, not fixed here):** every window scores each candidate in ONE determinisation
  (one shuffle of EE's library, one of the opponent's hidden zones: common random numbers). A candidate that leaves a
  threat for EE's next draw to answer is then scored as if that draw is known. Scoring each candidate over several
  determinisations (the same K seeds for every candidate) and comparing on the worst one, or on a per-key aggregate,
  would price that; it costs K x the window CPU. A design choice for the USER.
* **Also open:** inside the forecast the opponent, holding Street Wraith with the Cyclone out, does not cycle in its
  one turn. Root-caused in section 9: a correct setup play for a turn the 2-turn forecast does not reach.

## 9. Why the forecast's Cyclone player "never cycles" (root cause; no forecast defect)

Branch wip/duel-fov. Question from 8.5: inside e104's window forecast the Unpredictable Cyclone player (X) holds
Street Wraith with the Cyclone on the battlefield and never cycles, so killing the Cyclone scores no better than
killing two Steam Vents. USER: *"You wouldn't think deciding on Cyclone as the target would need more than a 2 turn
lookahead."* New diagnostic `MTG_FOV_DUMP_LOG=1` (log only; X's forecast logger keeps its action lines and each X ply
prints them; `FovForecast`, DuelRunner.cpp). Run: `build/scratch/duel-fov/w11/log1` (e104 alone, lane, 2 slots).

**The four checks.**
1. *Does the forecast X hold cyclers, and should it?* Yes, and correctly. `Determinise` (DuelChannel.cpp:565, called
   at :697 / :761) redraws X's hidden hand from its hand + library: the real hand at the window was Ulamog + Street
   Wraith, the redrawn one Street Wraith + Island. Two Wraiths were still in the hidden pool, so a Wraith is a normal
   draw.
2. *Is cycling offered in the forecast's search?* Yes. In the cast candidates whose forecast leaves no Cyclone (EE
   destroys it, or O-Rings it in its forecast turn), the same X turn 5 cycles Street Wraith normally (4 lines
   `T5 MAIN_1 DISCARD Street Wraith` -> `DRAW Curator of Mysteries`). The searched cycle seeds
   (`CycloneProvider::SearchedCycleSources`, DecisionProviders.cpp:40953) have no duel or forecast gate, and the
   state copy keeps X's provider (`GameState::m_provider`).
3. *Is the Cyclone's replacement applied in a copy?* Yes. The 3-turn dump (`w9d/t3dump`, section 8.4) shows the pass
   forecast's X on its turn 6 cycling through the Cyclone: life 17 -> 15 (Wraith), Curator of Mysteries and Ulamog,
   the Ceaseless Hunger on the battlefield.
4. *Is the end condition or the leaf blind to the payoff?* **Yes: this is the cause.**

**What X does on its forecast turn 5 (pass candidate, the only one that keeps the Cyclone into X's turn):** draw
Brainsurge, play Island, cast Brainsurge (all three lands tapped), draw 4, **put back Curator of Mysteries on top**
(Toxic Deluge under it), hold Street Wraith. Cycling the lone Wraith now would walk to the Curator on top (one 4/4).
Holding it draws the Curator next turn and cycles BOTH (the Curator for {U}, the Wraith for 2 life) into two walks;
X's depth-6 search on its known (determinised) library sees that line, and the 3-turn forecast plays it (Curator +
Ulamog on turn 6). The real game shows the same habit: at its real turn 4 X cast the Cyclone holding one Wraith and
did not cycle; on turn 5, with a second Wraith drawn, it chained Curator then Emrakul. So X's hold is the deck's
correct setup play, not a missing capability.

**Why the scorer cannot see it.** The window forecast is x0 (rest of X's turn), y1, x1, y2 at `fov_window_turns` 2
(DuelRunner.cpp:994, loop :1077, stop :1094): it ends after EE's second turn, one turn BEFORE X's go-off. The leaf
(`DefenderLeaf`, DuelChannel.cpp:279, read at DuelRunner.cpp:1118) prices the race from creatures on the battlefield
only (DuelChannel.cpp:310): a Cyclone with cyclers in hand and a Curator on top is clock 1000, the same as two Steam
Vents.

**Why a longer horizon alone still does not pick the Cyclone in e104.** EE's forecast library is ONE shuffle
(DuelRunner.cpp:1064). In it EE draws Oblivion Ring for its forecast turn y1; in every cast candidate EE's y1 casts it
on the Cyclone (y1 battlefield shows Oblivion Ring, X's x1 board has no Cyclone), so the Cyclone is gone in every cast
line and all casts tie; the pass forecast spends y1 hard-casting the second Force on Steam Vents x2 and leaves the
Cyclone. The real EE drew Utopia Sprawl, not the Ring. So "Cyclone kill > land kill" needs BOTH (a) a forecast that
reaches X's turn after EE's last turn and (b) more than one determinisation of EE's draws (the 8.5 open item): with (a)
alone, pass loses to every cast and the casts still tie on the Ring (Steam Vents x2 first in canonical order: the
3-turn arm's B r6 in 8.4).

**No correctness fix was made**: the forecast plays X's engine faithfully; the blindness is the window's design
(horizon length, single determinisation, board-only leaf). Options, for the USER (none adopted, nothing measured yet):
* **End on the threat's turn**: after Y's last forecast turn, play X's next turn too, and read the leaf after it (one
  more X ply per forecast, ~+25-50% window CPU at 2 turns since X's turns are the dear ones: x=2760 ms vs y=610 ms of
  e104's 3371 ms window). Sound (no card knowledge); it shows a combo deck's go-off.
* **K determinisations** of EE's library (and X's hidden hand), the same K seeds for every candidate, compared on the
  worst or on a per-key aggregate: K x the window CPU. Needed for e104 because of the Ring.
* A leaf term for a latent combo (replacer + cyclers) would be a card-specific heuristic; not proposed.

## 10. Window close on X's turn, and K determinisations (measured; defaults unchanged)

Branch wip/duel-fov (0d4c6ee47, 07eec824e, 085d561f3). Both are accuracy changes the USER asked to see priced (section
9): neither removes a candidate, and both read only public information plus reshuffled hidden zones. **Defaults are
unchanged** (`fov_window_close` = ee, `fov_window_k` = 1); the adoption is the USER's cost decision.

### 10.1 What was built

* **`"fov_window_close": "ee" | "opp"`** (duel manifest; `SideConfig::fov_close_opp`). With `opp` the window forecast
  plays X's turn after Y's last forecast turn (`FovForecastSchedule`: `XYXY` -> `XYXYX` at 2 turns) and the leaf is
  read after it. X's board then reaches Y's state through `Project`, exactly as at Y's next turn start (07eec824e: the
  first build read Y's state without that projection, so the closing ply was invisible -- e104's pass forecast had
  Curator + Ulamog on X's side and still scored clock 1000). The forecast price per ply is unchanged
  (`FovForecastMs` still splits B over 2 x fov_turns plies), so every ply searches exactly as in the default; the
  extra ply is pure extra CPU.
* **`"fov_window_k": 1..16`** (`SideConfig::fov_k`; `SearchFovTargets` `k_dets`). Every candidate, pass included, is
  scored K times. Determinisation d uses `FovDetSeed(seed, d)` for X's hidden hand + library (`Determinise`), for the
  cycle window's walk, and for Y's forecast library shuffle: a function of the window's seed and d only, never of the
  candidate (common random numbers). d = 0 is the old seed, so K = 1 is byte-identical. The real hidden order is never
  read: every determinisation reshuffles. A candidate's score is the **per-key sum** over the K scores
  (`FovScore::Add`; K x the per-key mean): each key's sum is monotone in that key, so a candidate at least as good in
  every determinisation stays at least as good. The full order and the race-ties rule read the sums unchanged (a cast
  beats pass only by improving outcome / won / tier / clock / clock2 summed over the K). The identity fold is per
  determinisation. Per-ply price unchanged here too: K x the forecasts.
* Unit tests (`test_duel.cpp`): the schedule (`XYXY` vs `XYXYX`, 1 and 3 turns); K = 4 hands every candidate, pass
  included, the SAME hidden order per determinisation and different orders across determinisations, d = 0 equals the
  single-seed shuffle, the aggregate is the per-key sum, K = 1 scores only d = 0. Duel* ut 30/30; goldfish
  5d33f0fcbd81094b units 1567080 (= base).
* **Instrumentation fix found on the way (085d561f3):** since the side-thread pool (MTG_DUEL_THREAD_POOL, default on,
  2026-12-04) a side thread is reused across duels, and `a_cpu_ms` / `b_cpu_ms` / `setup_cpu_ms` read its CPU since
  creation, i.e. cumulative over every earlier duel on that worker. Now measured from the duel's start. Play is
  untouched (the 60-duel batch replays 60/60 digests). Duel-CPU totals in section 8.4 were measured with the pool on and
  may be inflated by the same defect; its window-CPU figures are per-window deltas and are not affected.

### 10.2 Cyclone e104 (round 4 end step, 12 candidates), each arm

Run `build/scratch/duel-fov/w12/e104b` (MTG_FOV_DUMP=1, one lane batch of the four arms). Board left after the
candidate: SV = Steam Vents, Mt = Mountain, CYC = Unpredictable Cyclone. Keys `outcome/won/tier/clock/clock2/board/life`
(sums over K).

| arm | pass | Cyclone kills (4 candidates) | casts that leave the Cyclone | window picks | duel (base B r11) | window CPU |
|---|---|---|---|---|---|---|
| base (2 turns, close ee, K 1) | `1/0/1/1000/-1000/0/-1` | tie pass on the race (EE's forecast O-Rings the Cyclone) | same | pass (race tie) | B r11 | 4.9 s |
| opp | `1/0/1/2/...`: X goes off in the closing ply (Curator + Ulamog) | `.../1000/...` | `.../1000/...` too: in the one shuffle EE draws Oblivion Ring and exiles the Cyclone in every cast line | first cast in canonical order: Steam Vents x2 | **B r6** (as section 8.4's 3-turn arm) | 8.2 s |
| k4 | `4/0/4/4000/-4000/0/-2` | `4/0/4/4000/...` (clock 1000 in all 4) | clock 2 in determinisation 3 (X goes off inside the 2-turn forecast) | pass: the Cyclone kills TIE pass on the race (sum 4000 both) | B r11 | 12.1 s |
| **opp + k4** | `4/0/4/3002/-4000/-28/0` (clock 2 in d0) | **`4/0/4/4000/-4000/0/0`** in all four | `4/0/4/3001/...` (clock 1 in d3) | **a Cyclone kill** (Steam Vents + Cyclone, first of the four tied kills) | **B r9** | 16.4 s |

* **Does the Cyclone kill now win the window? Only with both changes.** `opp` alone makes X's go-off visible but the
  single shuffle still gives EE the Ring in every cast line, so all casts tie and the land pair goes first (B r6). `k4`
  alone shows the Ring is a draw (it is in d0 only; in d3 every non-kill cast lets X go off) but at 2 turns pass never
  shows X going off, so the kills only tie pass. With `opp + k4` the kills are the only candidates at clock 1000 in all
  four shuffles; one is cast (pitching the second Force).
* **Why e104 is still lost with opp + k4 (B r9, vs B r11 when EE passes).** Not a window defect. The Cyclone dies, but
  the Cyclone deck holds a second Unpredictable Cyclone: it casts it on turn 7 and goes off on turn 8 (Street Wraith ->
  Ulamog, then Emrakul), and EE has no Force left (the kill pitched the other one). Passing kept both Forces and lost
  two rounds later anyway. That second Cyclone lies four turns past the window, beyond any 2-turn forecast, and the
  forecast is right that the kill is the best play *within* its horizon. To see it, a forecast must reach X's turn 7
  from the round-4 window, i.e. `fov_window_turns` 3 plus close opp; not measured here.

### 10.3 Paired sample (section 8.4's 48 duels; the 15 window duels per arm)

One pooled lane batch per measurement (`w12/ab12_manifest.json`, 60 jobs = 15 window duels x 4 arms; the 33 other
duels open no window, play byte-identically in every arm, and are taken from section 7's run). Compare:
`build/scratch/duel-fov/tools/ab12_compare.py`. The base arm reproduces the race-ties default (section 8.4) 15/15.

CPU figures are from a third run of the same 60 jobs **in interleaved order** (`w12/ab12i_manifest.json`; each
duel's four arms adjacent, the order rotated per duel). The first two runs (`ab12_poolcpu`, `ab12b`) put every base
job first, and another agent's big run shared the box, so arm order and box load confounded CPU. The paired window
ratio for `opp` came out at 0.50 and 0.55 there, 0.95 interleaved. All three runs replay 60/60 identical digests.
Thread CPU on this shared box varies by up to ~2x for an identical game, so read the window ratios as +-30%.

| arm | identical to ab8_base (48) / to default (15) | winner flips vs default | EE wins (ab8_base 28) | casts / windows | window CPU mean / median / p90 / max, total | paired windows vs base (same decision) | 48-duel CPU |
|---|---|---|---|---|---|---|---|
| base (close ee, K 1) | 46 / 15 | -- | 29 | 9 / 31 = 0.29 | 3.98 / 2.40 / 10.5 / 13.8 s, 123 s | -- | 18,392 s |
| opp | 44 / 12 | 0 | 29 | 11 / 29 = 0.38 | 3.37 / 1.50 / 8.4 / 18.7 s, 98 s | 29 windows, 0.95x (0.50x, 0.55x in the ordered runs) | 18,312 s |
| k4 | 46 / 13 | 1 (giants e159, A -> B) | 28 | 9 / 22 = 0.41 | 15.98 / 11.34 / 25.9 / 84.7 s, 352 s | 22 windows, **3.08x** (1.96x, 3.27x) | 18,608 s |
| opp + k4 | 43 / 11 | 1 (same) | 28 | 11 / 23 = 0.48 | 14.21 / 9.98 / 29.4 / 53.7 s, 327 s | 23 windows, **3.31x** (3.08x, 3.31x) | 18,561 s |

* **The cost.** K = 4 multiplies a window's CPU by about 3 (not 4: the identity fold and the shared continuation
  absorb part of it). The extra X ply of `opp` is within the noise on the sample. On e104's one window, measured in
  one batch, it was 1.7x (4.9 -> 8.2 s; opp + k4 3.4x, 16.4 s). Windows are a small part of a duel, so the 48-duel
  total moves by **+0.9% (opp + k4, +169 s) and +1.2% (k4, +216 s)**. Opp's -0.4% is noise. That holds at this
  sample's window rate (about 0.5-0.65 windows per duel); a matchup with more Force windows pays proportionally more.

* **Winner flips.** Against the default arm: `opp` none; `k4` and `opp + k4` one each, both giants e159 (A r8 -> B r6).
  Sol Ring is cast at the round-1 end step: summed clock 2024 -> 4000 (k4) / 1012 -> 2035 (opp + k4). In one or two of
  the shuffles EE's forecast dies in about 12 turns while Sol Ring is out, and never dies without it. **The per-key sum
  is dominated by the 1000 "never" clock sentinel:** moving one determinisation from 12 to 1000 outweighs anything the
  other keys say, and the cast spends the Force (pitched) on a mana rock. The real duel is lost in round 6. This is a
  weakness of the SUM aggregate, not of K. A tally (wins / losses on the race keys against pass, determinisation by
  determinisation) or a capped clock would not be swayed by one sentinel; not built.
* **Other moves** (EE wins unchanged): `opp` and `opp + k4` cast at spirits e086 round 2 (Aether Vial x2; A r11 -> A r8,
  a faster win) and critter e161 round 4 at declare attackers (Heliod + Daxos; same loss, B r6); `k4` cast at cyclone
  e071 round 5 on the Cyclone in response to a cycle (A r9 -> A r8). Mill e010 keeps pass in every arm.
* **EE wins: 29 (base, opp) vs 28 (k4, opp + k4) of 48**: one duel, the giants flip above. 48 duels cannot rank the arms
  on win rate.

### 10.4 For the USER (a cost decision; nothing adopted)

* `opp` is cheap (one X ply per forecast) and sound, but alone it re-introduces e104's losing land cast (B r6) because
  the single shuffle hands EE the Ring in every cast line: not recommended without K.
* `opp + k4` is the only arm that picks the Cyclone kill in e104, and the kill is right within the horizon; the duel
  is still lost to a second Cyclone four turns later.
* `k4` with the per-key SUM costs one duel on this sample (giants e159), through the "never" sentinel. Recommended
  before any K adoption: aggregate the race keys per determinisation as a tally against pass (or cap the clock), then
  re-measure. That is a design choice for the USER.
