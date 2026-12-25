# Duel Claude-play sweep, WP-S1: findings and open follow-ups

Work package S1 of `docs/design/duel-claude-play-sweep-triage.md` (flags 1-3). Branch `wip/duel-sweep-s1`. This file
holds what S1 measured and what it left open, so the follow-ups do not depend on any agent's notes.

## Flag 1: the Merfolk-vs-EE "hang" (Merfolk report G1-F1)

**It is not a hang.** The 22nd pick of the Merfolk cell (seed 9700108, opp seed 9800109, gi 8208, picks
`0,1,2,0,-1,-1,1,-1,-1,0,0,-1,-1,0,-1,-1,0,1,0,-1,-1,-1`) returns: 936 s for the whole stateless replay against
290 s for the 21-pick prefix (binary 3ca659ddf + the trace below, one lane slot). The pilot's 16-18 min was the same
work on a contended box.

**Where the time goes.** After Merfolk passes its T5 post-main, EE (the AI side) builds its development forecast of
Merfolk: `nc_k` = 8 joint samples x `develop_turns` = 3 turns of Merfolk's engine copy at the model settings (depth 5,
20 ms = 18,000 units per decision). Seven samples cost 1-5 s each. Sample 3 cost 288 s and 1.42M units:

| decision | used / limit | passes (`MTG_P16_TRACE`: kind depth: units) |
|---|---|---|
| T6 | 302,737 / 18,000 | P1-P5 leafless probe (1.7k), **C1 R calibration 200,960**, F1 FIT 100,104 |
| T7 | 581,887 / 18,000 | P1-P4 **6 units each**, P5 604, **F4 450,016 (25x ceiling, overrun)**, F3 131,243 (priced ceiling), F2/F1/H1 0 |
| T8 | 452,531 / 18,000 | P1-P4 6 units each, P5 2,467, **F4 450,040 (25x ceiling)** |

Units ran at ~4.5k units/s on this board (the priced reference is 25 us/unit = 40k units/s), because the duel
rollouts never win: EE's Opalescence-animated Parallax Wave and Enchantress's Presence stop every Merfolk attack (the
ctrlblock hold-back), so each rollout plays to `max_turns`, with the nested per-turn searches inside every step.

**So the budget does bind -- at the designed ceilings, which are wide:** 25x the budget per pass (`MTG_OVERRUN_MULT`,
the proportional overrun ceiling) and 100 budgets of priced work per decision (`MTG_DECISION_PRICED_X`). Three
defects make a decision reach them here:

1. **FIXED (S1): the FIT escalation's R calibration had no ceiling at all.** `calibrate_single_R` (now
   `CalibrateSingleR`, `src/ai/TurnSolver.cpp`) charged its d1 leafless + d1 rollout passes to the decision with no
   overrun limit armed: 200,960 units in an 18,000-unit decision, 41,438 in a 900-unit one (46x). It now arms the same
   proportional ceiling the FIT pass arms (used + 25 x EffectiveLimit, saturating, never above an enclosing ceiling).
   A cut calibration measured nothing (R takes the prior), and it has shown that one d1 rollout pass already exceeds
   the allowance, so the lazy-FIT path then keeps the probe's line (the crossover skip's exit) instead of letting the
   FIT pass and the heuristic escalation each take a fresh 25x allowance: with the ceiling alone those 900-unit
   decisions spent 45,400 units (C1 cut at 22,511, then F1 22,511 and H1 14,906, both overrun) against 41,750
   uncapped. Both parts are unreachable at an unlimited budget. Test: `Duel sweep S1: the FIT R calibration stops at
   the proportional overrun ceiling` (26,202 units uncut on its board, 95 at a 2-unit budget). This does NOT shorten
   the repro: sample 3's cost is T6-T8, which stay inside the 25x ceilings (items 2 and 3).
2. **OPEN: FIT admits a depth on a cache-served probe record.** In T7/T8 the leafless probe's passes 1-4 cost 6 units
   each (served from the forecast game's line caches), so `g_probe_cost[4]` = 6 and `g_probe_leaves[4]` ~ 0, the FIT
   walk's estimate for d4 was ~6 units, and d4 was admitted -- then ran to the 25x ceiling (450k). The ladder's
   `FitGateLadderOn` branch already keeps the LARGEST record per depth for the same reason (Hydras: a record of zeros
   forced dpass 1); the default branch overwrites. Candidate fixes, each a FIT-admission change that moves goldfish
   play wherever it binds and therefore needs the held-out A/B: (a) a recorded depth whose leaf count is 0 while a
   DEEPER recorded depth has leaves is not a fresh-tree measurement (a fresh d-tree with no leaves implies none at
   d+1) -- skip it in the walk; (b) count cache-served subtrees' leaves in the probe record (cachecharge replay).
3. **OPEN (design question for the USER): FIT's `dpass = 1` fallback runs a d1 rollout pass even with nothing
   remaining.** A d1 rollout pass cost 100-150k units on this board (T6, and a 168k decision in another sample), so
   the minimum escalation alone is 6-8x the budget. Skipping it when even d1 cannot fit is a quality question.

The systemic remedy for "units hide heavy uncharged work" exists and is OFF while measured: `MTG_PRICED_BUDGET`
(`src/ai/DecisionWorkMeter.h`, `docs/design/budget-rebalance-checkpoint.md`). On this repro it did NOT help: sample 3's
T6 decision charged 738,690 priced units against 345,686 plain, in about the same wall.

**AI-vs-AI on the same cell is just as slow.** A two-job batch (Merfolk vs EE both ways, seeds 9700108 / 9800109, gi
8208, the stage-3 duel settings: budget 20, turn budget 100, nc on, nc_k 8, develop + alt on) on 3ca659ddf (before the S1 calibration change):
both games finish (Merfolk wins in round 5 both ways) but take 2,436 s and 2,660 s, 4.99-5.43M units each, with
forecast games at ~1k units/s. A census or A/B containing this matchup carries ~40-minute games.

`MTG_DUEL_FC_TRACE=1` (diagnostic, default off, `src/duel/DuelRunner.cpp` PlayForecast) prints each forecast game's
units and wall per turn and every 5 s; with `MTG_P16_TRACE=1` it attributes them to decisions and passes.

## Flag 1, part 2: the missing opponent clock in the development forecast (FIXED)

The USER on the explanation above (2026-12-24): *"That makes no sense that nothing kills it. With the combo active we
should be attacking with at least Parallax Wave every turn."* Correct: the hold-back explanation was wrong.

**Root cause.** The development forecast (`PlayForecast`, `src/duel/DuelRunner.cpp`) plays Merfolk's next turns with a
COPY of Merfolk's engine on a scratch thread (`MakeForecast` / `ScratchForecast` -> `PrepareForecastThread` ->
`InstallThreadSettings`). Merfolk's real thread searches with the race-aware lookahead armed (`RunDuel` / `SplitBegin`
set `t_lookahead` + `duelhook::t_opp_combat = &LookaheadOpponentCombat` when `race` is on), so its rollouts let Enchanted
Evening's creatures attack at every notional EE turn. The scratch thread never armed it: `InstallThreadSettings` does not
touch `t_opp_combat`, so inside every forecast EE never attacked, Merfolk could not die in a rollout, and on a board where
it could not win either (no creatures at 4 life against an animated 4/4 Wave and two 3/3 Presences) every rollout played
on to `max_turns` with the nested per-turn searches in every step. Mechanism (a) of the brief. Mechanisms (b) and (c)
were checked and are fine: the projection of an Opalescence-animated enchantment is a creature after `Project` /
`DevelopTo`'s type-statics refresh (WP5d), and the hook makes every untapped projected creature with power > 0 attack;
Merfolk's REAL search sees EE's animated attackers (the baseline AI-vs-AI `duel-cost` line: Merfolk `la=27965` combats
with attackers in its lookahead).

**Fix.** `PlayForecast` arms the race hook for the forecast's duration when the modelled side races (as on its own
thread: its `blocks` / `respond`, unlimited iff its model budget is 0; no development forecast of the other side inside
the forecast; the block prune off, as it needs both sides' trick lists and is default off), and restores the thread's
previous hook afterwards. The forecast game's own top level is unchanged: the notional EE turns between Merfolk's forecast
turns stay passive (GameEngine runs the hook in rollouts only), so the forecast still records Merfolk's development
against EE's board as it stands. A correctness fix of the opponent model (the copy now searches as the side it models):
no lever. It moves duel play wherever a development forecast runs (`develop` on, the default).

Same class, NOT changed here (open): the other scratch-thread engine copies -- the FoV / generic-window scorer
(`FovForecast`), the searched variant choice (`SearchVariants`) and the boundary scorer (`SearchBoundary`) -- also run
their copies' searches with no race hook armed (the last arms only the land / fetch / tutor switches, and plays the
opponent's combat through its own `between`). `FovForecast` plays both sides' real turns, so its top level has a clock;
only the searches inside it lack one. Arming them changes their scores and needs its own measurement. The forecast
copy also still lacks the side's other duel switches (`t_land_life`, `t_fetch_mode`, `t_ee_tutor`, ...), which
`AgreeProbe` already installs for its probe; noted, not changed.

`MTG_DUEL_FC_TRACE=1` now also prints, per forecast, whether the scratch thread had a hook before the forecast armed one,
and per forecast turn: both life totals, the lookahead hook's calls / attacks / kills in that turn, and the other side's
creatures as the hook reads them.

**Trace evidence (the repro, 22 picks, binary bd5bfca2e, one lane slot, `MTG_DUEL_FC_TRACE=1 MTG_P16_TRACE=1`).** All 40
forecast games print `race=1 hook_before=0 hook_now=1`: the scratch thread had no hook until this fix armed one. The
heavy forecast of the old run (EE's forecast of Merfolk after Merfolk's T5, sample 3), per forecast turn:

| forecast turn | before (3ca659ddf): wall / units | after: wall / units | after: Merfolk life, EE life | after: hook calls / attacks / kills | EE's creatures as the hook reads them |
|---|---|---|---|---|---|
| T6 | 66.0 s / 345,686 | 0.06 s / 941 | 11, 15 | 346 / 346 / 281 | Presence 3/3, Parallax Wave 4/4 |
| T7 | 191.2 s / 970,520 (cumulative) | 0.08 s / 1,265 | 11, 15 | 168 / 168 / 135 | Presence 3/3, Parallax Wave 4/4 |
| T8 | 287.9 s / 1,423,051 (cumulative) | 0.12 s / 1,589 | 11, 15 | 168 / 168 / 135 | Presence 3/3, Parallax Wave 4/4 |

(Merfolk's life stays 11 at the forecast's top level because the forecast's own notional EE turns are passive, as
designed; the kills are inside Merfolk's rollouts.) Over the whole replay: forecast wall 354 s -> 45 s over the same 40
forecasts; units of the Merfolk model's decisions (`[p16]`, Merfolk profile) 2,248,827 -> 628,064, largest single
decision 302,737 -> 32,194; Enchanted Evening's own decisions unchanged (1,783,674 units both). Replay wall 936 s ->
791 s on a box at load ~40 on 24 cores (the 936 s run's load is unknown), so the wall delta understates the work removed;
the remaining wall is EE's own decisions (unchanged) and the stateless replay of the prefix. The T6-T8 decisions that
reached the 25x / priced ceilings (items 2 and 3 above) no longer occur in this repro: the largest Merfolk-model decision
is now 32,194 units (1.8x its 18,000 budget), so items 2 and 3 have no instance here; they stay open as written.

**AI-vs-AI on the same cell does not move.** The two-job batch (`build/scratch/s1/aivai.json`, 2 lane slots, with replay
records): before (931489663 binary) 2,699 s / 2,863 s wall, 1,719 / 1,852 s CPU; after (bd5bfca2e) 3,119 s / 3,320 s wall,
1,758 / 1,927 s CPU, on a box at load ~40. Both games are byte-identical before and after (digests 39f23f683ada7605 /
12c444b4d568ebf9, Merfolk wins in round 5 both ways). In these games EE never casts Opalescence (it holds it from T2;
it casts Presences, Wild Growths and the Wave), so there is no animated attacker, and Merfolk is the side winning, so
EE's forecast of Merfolk is cheap anyway (`duel-cost` `dev`: ~1.3k for EE's 32 forecasts). The AI-vs-AI cost is the
sides' OWN searches: EE's `fresh` = 4 turns, 5,213,265 units, ~838 s CPU, and its response windows `rsp` ~390 s
(EE-vs-Merfolk job); Merfolk's `fresh` 4,687,268 units, ~545 s (Merfolk-vs-EE job, where EE is B). About 1.3M units per
EE turn at a 100 ms turn budget: that is the open items 2 / 3 territory (ceilings binding at 25x) or a new
one, not the forecast; not investigated here.

Test: `Duel sweep S1: the development forecast's model of the opponent is attacked by our animated enchantments`.

### EE's REAL attacks with the animated Wave in this cell

USER (2026-12-24): *"there is no disadvantage to attacking with Parallax Wave unless there is an untargetable creature
that can attack or block or some other way we get punished. Most opponents don't have anything like that."* and *"There
are none in Merfolk. The troublesome case would be one of the aura decks with a hexproof creature out or a spell
permanent that, for example, allows the opponent to kill Parallax Wave when it attacks. That said, many of the latter
would be enchantments we can just kill with the combo, so the Hexproof creatures seem like the easiest counterexample."*

* **The repro game (Merfolk human, EE AI), extended past pick 22 with passes** (bd5bfca2e, `build/scratch/s1/h30.*`):
  EE has Opalescence from round 4 and the Wave from round 3; on its T6 it attacks with the animated Wave (4/4, tapped
  afterwards, fade 5 -> 3) and a Presence (3/3, tapped), 7 damage, Merfolk 4 -> -3, game over. Merfolk had no creature,
  so nothing threatened the Wave and it attacked. (EE also cast a second Wave and exiled its own other Presence with the
  first Wave that turn; not examined.)
* **The AI-vs-AI pair:** EE never casts Opalescence (held from T2 to the end), so it never has an animated attacker; the
  Wave cannot attack there at all. Why EE holds Opalescence (it had the mana from T3; Merfolk had a Vodalian Hexcatcher
  out) was not examined.
* **Where a hold WOULD come from (code, not yet seen in a game of this cell):** EE's attackers go through the control-mode
  hold-back (`DecisionProvider::AttackWith` -> `ctrlblock::HoldBackAttacker` / `TeamHeld` / `RuleKills`,
  `src/ai/Blocking.cpp`): an attacker the defender's rule declaration would kill (a single blocker that kills and
  survives, or a gang) stays home unless the clock projection pays. Nothing there knows that the attacker's controller can
  answer the block with the Wave: and the engine gives the ATTACKING side no such answer at all. The active side's only
  after-blockers priority is `ActiveAfterBlockersPut` (`src/duel/DuelRunner.cpp`, Q9 (a): Aether Vial puts only); the Wave
  responses (`EnchantedEveningDuel` window menu) are offered only to the side that is NOT active, and the attacker's
  lookahead combat (RulePlan blocks, `ResolveCombatDamage`) has no Wave response either. So against a board of
  targetable Merfolk that can gang-kill a 4/4, the engine-as-modelled really would lose the Wave by attacking, and the
  hold-back is consistent with that model. Per the USER's ruling the defect is the MISSING OPTION: on its own turn, after
  blockers, EE may remove fade counters to exile the (targetable) blockers of its attacking Wave (CR 509.6 / 117.3b; the
  attacker stays blocked and deals no damage unless it tramples, but survives; with the loop live the exiles are
  permanent at the end-step sweep). A completeness fix would need (1) an active-side Wave option at the real
  after-blockers window (beside the Vial puts, searched, pass first), (2) the same answer in the attacker's lookahead
  combat and in `RuleKills` (a killed attacker whose blockers the attacker's Wave counters can all exile is not
  threatened; an untargetable blocker -- hexproof / shroud / protection, the USER's counterexample -- still counts), and
  (3) the human chooser offered the same option. Built on `wip/duel-wave-attack` (below).

#### FIXED on `wip/duel-wave-attack` (2026-12-24/25): the attacker's own Wave answer to blocks

USER (2026-12-24): *"With the combo active we should be attacking with at least Parallax Wave every turn."* It is a
completeness fix (a missing option), so there is no lever. Everything keys on `CardParams::fade_exile_target_creature`
and runs only on a duel side's state (`duel_hex_search`).
* **Real game, both routes:** `opresp::ActiveBlockExiles` (`src/ai/duel/OpponentResponses.cpp`) builds the active side's
  after-blockers menu: every subset of the blockers its fade sources can target (FadeExileTargetLegal + protection from
  the source's colours), within its counters. `ActiveAfterBlockersPut` (`src/duel/DuelRunner.cpp`) searches it beside the
  Vial puts (the FovForecast scorer, pass first so it wins ties). A HUMAN active side gets a `duel_window` ask with Pass
  first. `ActiveWindows` names the after-blockers bit while such a source holds a counter. **No prune** (parent ruling:
  an engine prune must be a sound fold or not be there). The first draft dropped subsets with a member whose exile left
  each attacker's outcome unchanged. That is not sound: the outcome does not see which blockers die (an exile can send
  the attacker's damage to another blocker), death or leaves-the-battlefield triggers, or what the defender does with the
  creature before main 2. The test now only ORDERS the menu (subsets that change the outcome first, then smaller ones).
* **Split route** (`src/duel/DuelSplit.inc`): `XInfo::x_own_windows` (ActiveWindows on X's thread) crosses in the `view`
  request and becomes `RespCtx::x_win_mask` and part of the brief's `win_mask`, so X's process sends the window request.
  The responder's `window` handler builds Y's menu only for Y's own windows (an unguarded build crashed on a responder
  with no duel menu, the human-over-split test), and runs `ActiveAfterBlockersPut` on its scratch. X's real hand is
  fetched in first (`RespCtx::x_hand`), and X's change crosses back in the reply's state patch. A human X is asked
  through `RemoteHuman`. This also puts the Vial puts on the split route, so the two routes agree.
* **Hold-back:** `ctrlblock::RuleKills` (`src/ai/Blocking.cpp`) drops a killed attacker when
  `AttackerBlockAnswer` can save it by exiling its blockers. So `HoldBackAttacker` / `TeamHeld` stop keeping the Wave home
  against targetable blockers. A hexproof / shroud / protected blocker still counts (the USER's counterexample).
* **Lookahead:** inside TurnSolver's SimulateOneCombat (`AttackerAnswerModelScope`), `ResolveCombatDamage` applies the
  same policy after the blocks (`AttackerAnswerModel`, `src/ai/Combat.cpp`). It is a FIXED policy: the fewest targetable
  blockers that save each attacker, most valuable attacker first. That falls under the standing combat exemption for
  lookahead combat (parent ruling), and the code comment says so. The real game never opens the scope.
* **Tests** (`test/unit/test_duel_wave_attack.cpp`): (a) the menu and the searched exile of a lethal 5/5 blocker on a 4/4
  animated Wave, and no menu against a hexproof blocker; (b) the hold-back: not held with 5 counters, held against a
  hexproof blocker and with 0 counters; (c) the lookahead combat exiles the blocker and the Wave lives, while the real
  combat (no scope) loses the Wave. With the three call sites disabled all three fail: (a) `REQUIRE(acted)` at line 138;
  (b) line 155; (c) lines 197-199, 5 of 86 assertions. With them enabled: 3/3 pass, 107/107 assertions. Full mtg-test:
  4987/4987 test cases, 3,749,145 assertions.
* **Game check** (`build/scratch/wave/{before,after}`, stage-3 settings, 8 games: EE vs Stompy and EE vs Merfolk, both
  seats, seeds 00/01): outcomes identical (EE loses all 8 in both arms, same rounds). In neither arm does EE reach a
  turn where the combo is live and the Wave can attack: **0 Wave attacks and 0 after-blockers answers in both**, so
  this sample does not exercise the new option. 7/8 digests are identical. In `CEN__EE__Merfolk__01`
  (a rerun of the before binary reproduces its old digest, so this is the change and not noise), EE now sacrifices
  Sterling Grove at Merfolk's end step on round 2 to put Parallax Wave on top. It cannot cast the Wave on T3 (3 mana)
  and skips its land drop (the land it would have drawn is under the Wave). Before, it drew Wooded Foothills, cast
  Opalescence and attacked twice with an animated Grove. Both lose on round 4. It is a search judgment that follows from
  the lookahead now valuing the Wave more; it has not been checked at d8 b0. CPU 5,983 s before vs 5,475 s after
  (the before arm ran on a more contended box, so wall is not comparable).
* **Gaps (stated, not built):** Y's block search and probes (DuelChannel ResolveRestOfCombat, SearchBlocks,
  LookaheadOpponentCombat) do not model X's answer, and neither do GameEngine-driven model games (same as the
  DuelDefenderModel precedent). No mid-combat loop blink (the Wave exiling itself to refresh its counters). Vial puts
  are still not offered to a human. Control mode is untouched. More than 12 exilable blockers: no menu (a stated bound).
  The real-game menu has one payer per exile (the source with the most counters left that can target it).


## Flag 3: Terastodon in the MBurn game

Replaying MBurn vs Stompy (seed 9700117 / 9800118, gi 8217, the Game 2 pick CSV) with `MTG_DUEL_TERA_TRACE=1` on
3ca659ddf: from T5 on, every Stompy Terastodon menu listed `Chandra, Torch of Defiance (opp)` with prune verdict 0
(admitted), T9 included (menus of 4-5 entries: the Chandra set plus own K 0..3); MBurn's lands were pruned (verdict
-1, the USER-owned `MTG_DUEL_TERA_PRUNE`). So the AI could target Chandra; destroying nothing was the search's pick at
Stompy's model settings, an opponent-play-quality item (WP-S4), not a missing option. The cards.json note on
Terastodon now describes the duel behaviour.

## Open: Vial off-turn Image faces

* **Terastodon via Vial (off-turn Image copying a Terastodon).** The Vial put resolves on the responder's side
  (`PutResolve`), and that path does not carry the copied Terastodon's removals into the ACTIVE side's state, so the
  face is not offered there (`VialImageFaceSupported` leaves it out).
* **Opalescence-animated EE enchantments via Vial.** An Image copying an animated Parallax Wave is the printed Wave
  (flag 2's fix), but its fade-counter activations during the other player's turn need responder-side Wave machinery
  that does not exist yet.
