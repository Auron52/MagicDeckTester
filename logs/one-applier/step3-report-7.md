# One applier, step 3 (seventh part): searched leftovers, the cycling ports, d0 second pass / d0 `bp`

Branch `wip/one-applier-20261221`. Release (`MTG_PGO=0`), `MTG_RSS_CAP_GB=30`. Validation chains `chain-r6.sh r7d` (commit
`ef1c12242`) and `r7g` (the commit carrying this report): scenario PA gate, lever OFF smoke with census + post-apply oracle,
lever ON smoke with the post-apply oracle. Scratch: `/workspaces/MagicDeckTester/build/scratch/one-applier/`
(`smoke-r7{d,g}-{off,on}.log`, `wins-r7{d,g}-{off,on}`, `r7{d,g}-off-census.jsonl`, `r7{d,g}-{off,on}-pa.jsonl`; d0 screens
`rp/r7{c,e,f}-d0*`). Evidence here: `step3j-*` (r7d + the d0 screens), `step3k-*` (r7g).

## Commits

| commit | what |
|---|---|
| `ef1c12242` | Task 1: searched leftovers onto the applier (record playback for `rec-miss`, searched post-combat tails with the head's numbering). Task 2: the d0 runner's plan is the playout dig policy (`horizon_leaf`); the d0 land block's deliberate SKIP is respected. `MTG_ONE_APPLIER_D0_ENTRY2` (d0 second pass on the applier) built and parked OFF. |
| (this commit) | Task 2: the d0 runner's DIG SHAPE in the live apply (`TurnSolver::LiveD0DigScope`). Report 7, `step3k-*` evidence, handoff. |

## Task 1: searched leftovers -- all on the applier

Census (lever OFF, r7d) searched first entries not applied by the lever: **0** (r6b: `rec-miss` 5, `pinned` 3, `cont` 1).

- **`rec-miss` (5) -> `apply-rec-play`, RECORD PLAYBACK.** `TurnSolver::ApplyPlanLive(..., playback=true)` arms
  `g_live_playback`: at a MAIN-LEVEL occurrence of the live apply, the recorded segment for that ordinal
  (`Action::rec_bp_ord`) becomes the continuation (`LivePlaybackPlan`: land record -> the plan's land, other records ->
  actions in recorded order, `searched_order`, the first record's `cont_pins` -> the plan's pins), ahead of the plan's own
  choice, as the executor's `replay_segment` does. The ordinal: an occurrence that pushed the top-level sink owns
  `main_bp_ord`; one that pushes none (site 9, post-entry activation) records into `main_bp_ord + 1`. Only a recorded,
  not yet played segment is taken. All 5 misses were the same shape: a site-9 occurrence the live apply reached untargeted
  (`seen 0, ch -1`) where the committing apply had recorded the casts (hydras Kalonian Hydra + Lightning Greaves, shades
  Wayfarer's Bauble, mazesend Rakdos Guildgate + Guild Summit, snow Marit Lage's Slumber). Used only for the miss verdict
  (the verdict's copy apply still checks `RecTreeKey`); the 4,706 `apply-rec` phases are untouched. Census copy with
  playback: **5/5 equal to the executor**. Games: hydras d3 gi 3, hydras2hg d5 gi 3, shades d3 gi 38 back to GT
  byte-identical (hydras gi 3 was T5 -> T6 without playback); mazesend d5 gi 32 and snow d5 gi 82 equal the r6b ON line
  (moved earlier by an explained class).
- **`pinned` (3) / `cont` (1): searched post-combat TAILS** (keepmana d3/d5, src `tail`) -> `apply-tail-pinned` /
  `apply-tail-cont` (also `apply-tail-bp` / `apply-tail-combo`, unseen in smoke). The tail's occurrences re-solve through
  the live hook as the executor's do (`fd_plan_committed` is false for a tail), and its numbering continues the head's:
  `ApplyPlanLive(..., tail_seen0 = exec_tail_seen0)` sets `t_m2_tail_seen0_in`, the twin of `FinishCombatMain2Head`. All 4
  games byte-identical to GT; census copies equal.
- **`bp+entry2` (23)**: these are keepmana **d0** tail records (`depth 0`, src `tail`), not searched; report 6 listed them
  under searched. They belong to the d0 second pass / d0 `bp` (task 3).
- `apply-rec+entry2` (3 hinata phases): the lever applies entry 1, so entry 2 never runs with the lever ON.

## Task 2: cycling ports (d0; searched play already carries cycling as searched seeds / recorded digs)

At depth > 0 the cycling decks' cycles are searched (Cyclone / Treefolk seeds, `CyclesAreSearched`) or recorded digs
replayed by the applier; no searched move came from cycling. The gap was d0 only:

1. **The d0 runner's plan is the PLAYOUT policy** (`plan.horizon_leaf = true` in the lever's d0 apply). The providers say
   so themselves (CycloneProvider: "ShouldConsiderDig / SelectDigSource below are only its PLAYOUT policy (the horizon leaf,
   the d0 runner)"); the applier's `legacy_dig_ok` only admitted the horizon leaf. Permitted greedy (d0 runner). Cyclone d0
   +41 -> +0 (w->l 101 -> 11), Treefolk +5 -> +2.
2. **The d0 land block's deliberate SKIP** (`HoldFuelWhileComboing` / `Main1LandDropFolded`, Fluctuator: "a drawn cycling
   land in hand is a PING") is respected: `land_decided = true` with no land, as for a held drop. The applier's entry was
   greedy-playing the land the executor skipped (fluctuator d0 gi 3 T4: Sheltered Thicket played instead of cycled).
   Fluctuator d0 +253 -> +154, w->l 46 -> 5.
3. **The d0 runner's DIG SHAPE** (`LiveD0DigScope`): the d0 executor's reactive dig never re-solves between draws (only
   its reanimation rebuy, `DigResolveEvenOnLand`) and leaves the drawn cards to the second pass it asks for. The live d0
   apply now does the same (the playout loop's per-draw site-4 re-solve is skipped unless `DigResolveEvenOnLand`), and the
   d0 branch asks for the second pass when the apply dug. Fluctuator gi 989 (GT T3, was T8): the applier had cast Hollow
   One mid-chain and stopped digging. Screen: fluctuator d0 +154 -> +61 (slower 154 -> 72, w->l 5 -> 2), Treefolk +2 -> -2,
   all d0 net -123 -> -233.

Tried and DROPPED: skipping the playout dig after a d0 plan's own cycle seed on a CyclesAreSearched deck (the executor
returns after the seed). It moved 2 cyclone d0 games, both won -> lost.

## Task 3: d0 second pass + d0 `bp` -- not converged, both PARKED OFF

Built: `MTG_ONE_APPLIER_D0_ENTRY2` (the d0 runner's second TakeTurn pass applied by the applier: the pass is the d0
runner's own re-entry, so the lever applies its plan like the first entry's). d0 screens (78 d0 configs, 78,100 games, vs
GT; `step3j-d0-screen-{A,B,C}.txt` on r7c, re-run on r7e with the same totals):

| arm | slower | faster | net | w->l | l->w |
|---|---:|---:|---:|---:|---:|
| A: shipped (entry 2 + d0 `bp` on the executor) | 320 | 616 | -123 | 44 | 290 |
| B: + `MTG_ONE_APPLIER_D0_ENTRY2=1` | 365 | 647 | -125 | 78 | 306 |
| C: + entry 2 + `MTG_ONE_APPLIER_D0_BP=1` | 1,076 | 1,311 | -38 | 276 | 535 |
| D: `MTG_ONE_APPLIER_D0_BP=1` alone (r7e) | about C | | | | |
| G: A + the d0 dig shape (this commit) | 241 | 555 | -233 | 44 | 238 |

- **Entry 2 (B)** is net neutral but loses 34 more games; all of it is cyclone (w->l 11 -> 44): the second pass's playout
  dig cycles the deck's key card (gi 21 T5: Unpredictable Cyclone cycled away, T7 -> T9). The seed-only fix above did not
  move it. PARKED OFF.
- **d0 `bp` (C/D)**: mazesend +93..+99, melira +33, keepmana +31, cyclone +18 (w->l 91), against landfall -50, elementals
  -39, donate -20. One mechanism traced: a drop the apply CREATES (Exploration cast in a bp plan; mazesend gi 843 T2,
  keepmana gi 844 T1) -- the executor plays the new drop in the same main, the applier does not. A "created drop asks for
  the second pass" rule did not change it (the second pass's land block only plays at `lands_played == 0`, and the second
  pass's plan carries no land), so it was dropped. Melira gi 949 T7: the applier casts Birthing Pod + activates where the
  executor does nothing (policy, not a defect). After this third attempt (two in report 6, one here) `MTG_ONE_APPLIER_D0_BP`
  stays OFF as the brief allows.

## Smoke, both ways

| run | lever | result |
|---|---|---|
| r7d-OFF (`ef1c12242`) | OFF + census | **ALL PASS 311/311, "no searched-depth slowdowns or play changes"** |
| r7d-ON | ON | searched 486 play-changed, **0 slower**, 4 faster; d0 320 slower / 616 faster; SCENFAIL=0 |
| r7g-OFF (this commit) | OFF + census | **ALL PASS 311/311, "no searched-depth slowdowns or play changes"** (makespan 10m56s) |
| r7g-ON | ON | 103 configs changed; searched 486 play-changed, **0 slower, 4 faster**; d0 241 slower / 555 faster; SCENFAIL=0 |

Searched faster: the same 4 as r5b / r6b (buyback d5 gi 16, niv d5 gi 81, shades d3 gi 42, th2hg d5 gi 47). The searched
move set is the r6b one: the new searched applies (5 rec-play, 4 tail phases) moved no game. Fixture
`breaching_protege_after_dragonstorm`: in the scenario PA gate of both chains (SCENFAIL=0), win by turn 6.

## Payment findings

`step3k-pa-compare.txt` (r7g). OFF: DOMINATED 965 / END-FLOAT 22,670 / UNPAYABLE 3,771. ON: 964 / 22,098 / 3,798
(applier path 624 / 15,769 / 3,083).

- **Unmoved games, searched AND d0: 0 applier-introduced findings ("none").** Meets the bar (r7d: also none).
- Moved games, introduced by the applier (same phase absent OFF), every payment difference listed in the evidence file:
  DOMINATED 4, all d0: extraturns seed 1283 T11 Temporal Manipulation (Oboro + 2 Snow-Covered Island), mazesend seeds
  1048 T6 / 1544 T6 / 1539 T8 Guild Summit (the r6b set minus extraturns 1793, fivecolour 1497 and selesnyav2 1397, which
  no longer occur). END-FLOAT 1,000 (r6b 1,033). UNPAYABLE 42 (searched 5: the alchemist Arbor Elf untapper gap as before).
  Moved games are play changes, so their findings belong to different lines.

## Searched moved classes

`step3k-moves-lever-on.txt`: the r6b classes, unchanged: identical copy 195 (kind 1); log only both won 130; hidden state
39+13+7+7+5+2+1; applier cast beyond the plan after a mid-phase draw 30 [nobp] + 1 [bp]; log only state equal 23;
executor re-solved at a breakpoint 10; bp_choice re-derived 8; bp plan continuation differs 6; recorded continuation
re-derived 5; executor left a planned cast 4; different discard 2; depletion land 1; breaching d5 gi 118 (report 5 item 1)
1. **Unexplained searched moves: 0.** The script's BUGS list (130) is all d0 (extraturns 23, fluctuator 13, auras 12,
elementals 2, ...): the d0 changes of this part (playout dig policy, dig shape, land skip, second pass) act in the real
apply only, and the census copy, which diagnoses the first entry, does not mirror them. d0 is judged by averages.

## d0 vs GT (lever ON, final commit)

`step3k-d0-summary.txt` (r7g ON vs GT; net = turn change over games won on both sides):

| config | slower | faster | net | w->l | l->w | r6b (slower / faster / net / w->l) |
|---|---:|---:|---:|---:|---:|---|
| buyback | 7 | 326 | -256 | 7 | 186 | 7 / 326 / -256 / 7 |
| fluctuator | 72 | 13 | +61 | 2 | 2 | 244 / 86 / +253 / 46 |
| extraturns | 47 | 34 | +22 | 8 | 17 | 47 / 26 / +31 / 7 |
| mazesend | 46 | 31 | +16 | 4 | 3 | 46 / 31 / +16 / 4 |
| stuffy | 7 | 5 | +7 | 1 | 3 | 7 / 5 / +7 / 1 |
| landfall | 5 | 1 | +4 | 1 | 1 | |
| coinflip | 7 | 3 | +3 | 1 | 1 | |
| melira | 5 | 2 | +2 | 0 | 1 | |
| cyclone | 11 | 3 | +0 | 11 | 3 | 132 / 10 / +41 / 101 |
| treefolk | 2 | 4 | -2 | 0 | 0 | 11 / 7 / +5 / 0 |
| shadowborn | 0 | 27 | -23 | 0 | 4 | 0 / 27 / -23 / 0 |
| modernauras | 8 | 16 | -12 | 4 | 0 | 5 / 15 / -12 / 3 |
| midrangeburn | 1 | 11 | -11 | 1 | 0 | 0 / 11 / -11 / 0 |
| (23 other changed configs) | 23 | 79 | -44 | 4 | 17 | |
| **TOTAL (78,100 d0 games)** | **241** | **555** | **-233** | **44** | **238** | **540 / 626 / +20 / 175 (l->w 295)** |

## Estimate

Searched play: every searched first entry is on the applier, 0 slower, 0 unexplained. d0: the applier is now faster than
the executor on average (net -233 turns over 78,100 games, w->l 44 / l->w 238). What step 4 still needs is all d0: the
second pass (entry 2, ~48K phases) and d0 `bp` (~37K first entries), both on the executor and both parked behind a
measured sub-lever. Remaining estimate about 8-12 days, most of it the d0 second pass + d0 `bp` (a d0 design question:
mirror the executor's truncate-and-re-solve semantics, or accept the applier's deferred continuation at d0 by averages) and
step 4 itself.

## What step 4 still needs

1. d0 second pass on the applier (`MTG_ONE_APPLIER_D0_ENTRY2`; the cyclone second-pass playout dig is the open defect).
2. d0 `bp` on the applier (`MTG_ONE_APPLIER_D0_BP`; mazesend / melira / keepmana / cyclone; the created-drop mechanism).
3. The human-play / rollout / bottoming scopes (`scope` verdict) still use the executor.
4. One GT acceptance of the digest-only classes (post-win plays, identical-copy swaps, executor duplicate equip lines,
   hidden state), and the 4 mazesend d0 "new-land second pass" games.
5. Not started, per the brief: the shared model defects (Gemstone Mine entered-this-turn, 0-counter land timing).

## Questions for the user

None blocking. Information: the d0 second pass and d0 `bp` both have a working applier path behind default-OFF
sub-levers; neither meets "d0 averages no worse" on wins lost yet (B +34 w->l, C +232 w->l), so both stay on the executor.
