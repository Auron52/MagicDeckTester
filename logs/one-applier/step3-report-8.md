# One applier, step 3 (eighth part): the remaining executor scopes, the two traced d0 causes

Branch `wip/one-applier-20261221`. Release (`MTG_PGO=0`), `MTG_RSS_CAP_GB=30`. Validation chains `chain-r8.sh r8a`
(rollouts only) and `r8b` (the commit carrying this report): scenario PA gate, lever OFF smoke with census + post-apply
oracle, lever ON smoke with the post-apply oracle; both smoke arms also audit TRIAL games
(`MTG_POST_APPLY_ORACLE_ROLLOUT=1`, new). Scratch: `/workspaces/MagicDeckTester/build/scratch/one-applier/`
(`smoke-r8{a,b}-{off,on}.log`, `wins-r8{a,b}-{off,on}`, `r8{a,b}-{off,on}-pa.jsonl`; d0 screens `rp/r8b-{G,B,D,C}`; traced
games `rp/{mz8*,cy8*,bpA-*,bpD-*}`). Evidence here: `step3l-*`.

## Commits

| commit | what |
|---|---|
| `a86e87e29` | Trial games on the applier; `MTG_POST_APPLY_ORACLE_ROLLOUT`; `MTG_ONE_APPLIER_HUMAN` (default ON under the lever); the d0 cycle-seed stop (`cycle_chain_step` under `LiveD0DigScope`); the d0 extra-drop second pass (`LandDropNewlyOpen`); `MTG_ONE_APPLIER_D0_ENTRY2` default ON under the lever. |
| (this commit) | Report 8, `step3l-*` evidence, handoff. |

## Task 1: the scopes still on the executor

### Inventory (what the "scope" verdict covered, and whether it reaches searched play)

| scope | where it comes from | through the executor twin before? | affects searched play? |
|---|---|---|---|
| horizon playouts / search rollouts | `TurnSolver` (ApplyPlanDirect, SimulateToEnd) | **no**: nothing in the search calls `AIEngine::TakeTurn` (its only callers are `GameEngine::MainPhase` in a real game or a trial game) | n/a |
| TRIAL games (`AIEngine::RolloutWinTurnFrom`: `m_in_rollout`, `RevealLogPause` so `!g_real_resolution`, the bottoming pass's shared TT) | London bottoming trials (`BottomCards`, depth > 0, no keep-table bottom), the searched cleanup discard's trials (depth > 0), the keep generator (`RolloutKeepWinTurn`, analyzer / mullgen), the viewer's resolution samples (`ValueHumanResolutionSample`) | **yes**, every main phase of every trial | **yes**: the bottom and the cleanup discard of a searched game are chosen from trial win turns |
| external chooser (claude-play, the viewer, `human_lines` fixtures) | `TakeTurn`'s segment loop | **no**: each chosen plan is applied by `TurnSolver::ApplyPlan`, the applier, and the loop returns; a hand-back (`--choices-then-auto`) nulls the chooser and sets `g_human_play_suppressed`, so the phases after it already take the lever's normal verdict. The verdict's `m_external_chooser` term was unreachable in a real game | no |
| `HumanPlayActive()` with no chooser | AUTONOMOUS phases under `MTG_HUMAN_PLAY`: only scenario fixtures that set the env and script nothing (112 of the 238 human-env fixtures) | **yes** | no (no production path: the viewer always has the chooser, and a hand-back suppresses human play) |

### Trial games moved to the applier (`r8a`, under `MTG_ONE_APPLIER`)

`one_applier_verdict` no longer returns "scope" for a trial game; the trial's phases take the same verdicts as a real game's
(first entry, commit / fresh / d0 / tail, bp, cont). Lever OFF is untouched (a trial still notes "scope" to the census with
no probe). The first-entry key moved to file scope (`t_one_applier_last`) and `RolloutWinTurnFrom` starts each trial from a
clean key and restores the outer game's: a trial's state is a by-value copy at a reused stack address, so a trial that ended
in the phase the next trial starts in would have read that trial's first entry as "entry2".

New diagnostic `MTG_POST_APPLY_ORACLE_ROLLOUT=1` (needs `MTG_POST_APPLY_ORACLE=1`): the post-apply audit also covers trial
phases, records tagged `"rollout":1`. Its OFF smoke is ALL PASS, so the trial audit is play-neutral.

- **Smoke r8a ON vs r7g ON: every per-game result and every digest identical** (311 configs). The trial games do run on the
  applier (about 5,600 audited trial TakeTurns in smoke, `path "apply"`), and their outcomes did not move one bottom or one
  discard in smoke.
- **Searched vs GT: 0 slower, 4 faster** (the r7g four). d0 unchanged (241 / 555 / -233 / 44 / 238).
- **Trial-game payment findings**: OFF (executor) 45+4 phases with findings (89 END-FLOAT, 1 DOMINATED); ON (applier) 45
  phases (82 END-FLOAT, 1 DOMINATED). The ON set is a SUBSET of the OFF set; the one DOMINATED (donate2hg gi 4 trial seed
  1005 T6, Illusions of Grandeur via Watery Grave) is identical on both paths. **0 applier-introduced trial findings.**
- Real games: `step3l-r8a-pa-compare.txt`, unmoved games **none**.

### Human-env autonomous phases (`MTG_ONE_APPLIER_HUMAN`, default ON under the lever, `=0` opt-out)

Scenario gate lever ON (796 fixtures): ALL PASS both with and without the sub-lever. 3 human-env fixtures change outcome and
still pass (`blackdrain_human_hymn_then_messenger_validates`, `blackdrain_human_thoughtseize_then_messenger_validates`,
`buyback_sprout_no_double_tap`: opponent life 7 -> 5, no win either way). The applier applies these with its own human-play
semantics (`ApplyPlanDirect`'s `s_human_play`: no auto re-solve / auto dig), which is what the viewer's committed plans get.
No reference replay (regression tier) is affected: those go through the external chooser, already on the applier.

After this, the only "scope" left is the unreachable external-chooser term; **every main-phase apply under the lever is the
applier's** except the d0 `bp` first entries (task 2).

## Task 2: the two traced d0 causes

### (b) Cyclone: the d0 second pass cycled the deck's key card (`MTG_ONE_APPLIER_D0_ENTRY2`)

Traced (gdb on the Release binary, cyclone d0 gi 21 T5): the executor's second pass cycles the d0 plan's own CYCLE SEED
(`UseSurplusLandAbilities` -> `PerformDigFull`) and, for a `CyclesAreSearched` provider, returns right there: no re-solve
after the seed, the drawn card waits for the second pass it asks for. The applier's `cycle_chain_step` re-solved at site 4
after the seed (the live hook: the d0 runner's greedy Solve), whose plan carried the next seed, and so on: Street Wraith,
then Unpredictable Cyclone itself (T7 -> T9). Fix: under `LiveD0DigScope` at the live apply's own level, `cycle_chain_step`
stops after the seed and counts a dig (the lever asks for the second pass), the d0 executor's shape. gi 21 is now
byte-identical to the executor.

### (a) Maze's End: the drop Exploration opens (`MTG_ONE_APPLIER_D0_BP`)

Traced (gdb + census, mazesend d0 gi 843 T2): the executor plays Maze's End in its SECOND entry. Its end of main reads the
section's extra-drop half (`LandDropNewlyOpen` against the snapshot taken as the pass opened), sets `cast_draw_engine`, and
the second pass's land block plays the open drop through its "second main" branch, which runs at d0 whenever
`lands_played_this_turn > 0` (report 7's "the second pass only plays at lands_played == 0" was wrong). The lever's d0 branch
never asked for that pass. Fix: the lever's d0 post-apply asks for the second pass when `LandDropNewlyOpen` holds. gi 843 T2
now plays Maze's End (T9 -> T7; a later T6 order difference, Citadel Gate vs the Maze's End activation, remains).

### d0 tables (78 d0 configs, 78,100 games, vs GT; r8b binary before the ENTRY2 default flip)

| arm | slower | faster | net | w->l | l->w |
|---|---:|---:|---:|---:|---:|
| r7g / r8a lever (report 7 G) | 241 | 555 | -233 | 44 | 238 |
| **G: lever, both fixes** | 219 | 552 | -246 | 34 | 236 |
| **B: G + `MTG_ONE_APPLIER_D0_ENTRY2=1`** | 226 | 562 | -248 | 35 | 238 |
| D: G + `MTG_ONE_APPLIER_D0_BP=1` | 824 | 1,206 | -263 | 239 | 471 |
| C: G + both | 837 | 1,224 | -277 | 248 | 471 |

G vs r8a: cyclone w->l 11 -> 1 (slower 11 -> 1), mazesend +16 -> +5 (slower 46 -> 36), treefolk -2 -> -4; nothing else moved.
B vs G: edf +1 faster / +1 l->w, gods +1 faster / +1 l->w, mazesend 7 more slower and 6 more faster (net equal, w->l +1),
shadowborn -2. (`step3l-d0-screen-{G,B,D,C}.txt`.)

**ENTRY2: converged -> ON** (default ON under the lever; `=0` keeps the second pass on the executor). Its d0 averages are
better than the executor path (net -248 turns, 35 wins lost against 238 gained) and equal to the lever without it.

**D0_BP: one cause fixed (mazesend +93..+99 -> +8), NOT converged -> stays OFF.** Net turns are better than the executor
(-263) but it loses 239 games the executor wins (34 without it). Per the brief, not iterated further. Remaining per-deck
causes, one traced game each (`rp/bpA-<deck>` executor vs `rp/bpD-<deck>` arm D):

| deck (D vs G) | traced game | mechanism |
|---|---|---|
| cyclone (+18 net, w->l 81) | gi 2 T7 | Ponder draws Curator of Mysteries. The executor's end-of-main reactive dig cycles it into the Cyclone (free Emrakul, win); the applier's inline d0 re-solve casts the Curator for {2}{U}{U}. Dig-vs-re-solve ORDER at a cast-armed d0 occurrence. |
| kittyv3 (+56) | gi 4 T5 | Puresteel's equip draw (site 6) draws Plains. The executor resolves it in its second pass (census: entries 2, 0 entry-1 resolves): Plains played, Sram cast. The applier resolves it inline with the greedy Solve, which plays no land, and the Sram is never cast. |
| worldfire (w->l 19) | gi 10 T2 | Ponder (site 3) draws Mercadian Bazaar; the executor plays it in the second pass, the applier's inline re-solve plays no land and the phase ends without it. |
| snow (+28, w->l 21) | gi 13 T5 | Ice-Fang Coatl draws Marit Lage's Slumber. The executor truncates at the site-8 occurrences (2 resolves) and casts Slumber; the applier applies the plan's remaining Frost Augur activations first and never casts it. The truncate-and-re-solve vs deferred-continuation difference report 5 named. |
| alchemist +26, melira +32, mirrorwing +27, burn +17 | not traced | (same arm; most likely the same two shapes) |

Common shape: at a d0 breakpoint the executor either truncates and re-solves at once, or leaves the draw to its second pass
(where the land block plays a drawn land), while the applier resolves inline with the d0 runner's Solve, which never plays a
land. This is the report-7 design question (mirror the executor's truncate-and-re-solve / second-pass split at d0, or accept
the applier's deferred continuation by averages), now with per-deck evidence.

## Smoke, both ways

| run | lever | result |
|---|---|---|
| r8a-OFF (trial games moved; census + PA + trial PA) | OFF | **ALL PASS 311/311, "no searched-depth slowdowns or play changes"** (10m57s) |
| r8a-ON | ON | searched 486 play-changed, **0 slower, 4 faster**; d0 241 / 555; **every digest identical to r7g ON**; SCENFAIL=0 |
| r8b-OFF (`a86e87e29`) | OFF | **ALL PASS 311/311, "no searched-depth slowdowns or play changes"** (10m55s) |
| r8b-ON | ON (ENTRY2 + HUMAN now default ON under it) | searched 486 play-changed, **0 slower, 4 faster, searched digests identical to r8a / r7g ON**; d0 226 slower / 562 faster (= screen arm B); SCENFAIL=0 |

Searched faster: the r7g four (buyback d5 gi 16, niv d5 gi 81, shades d3 gi 42, th2hg d5 gi 47). Fixture
`breaching_protege_after_dragonstorm`: PASS, win by turn 6 (r8a and r8b scenario gates).

## Payment findings

`step3l-r8b-pa-compare.txt` (real games; trial records filtered out). OFF: DOMINATED 965 / END-FLOAT 22,670 / UNPAYABLE
3,771. ON: 965 / 22,079 / 3,798 (applier path 649 / 19,078 / 3,090; the rest is the d0 `bp` first entries still on the executor).

- **Unmoved games, searched AND d0: 0 applier-introduced findings ("none")**, in r8a and r8b.
- **Trial games: 0 applier-introduced findings** (r8b: 49 trial phases with findings on the executor, 45 on the applier, the
  applier's set a subset; r8a likewise; the one trial DOMINATED is identical on both paths).
- Moved games (play changes, all d0), introduced at the same phase, listed individually:
  - DOMINATED 6: extraturns seed 1283 T11 Temporal Manipulation (Oboro + 2 Snow-Covered Island; as r7g); mazesend seed 1048
    T6 Guild Summit (as r7g), seed 1188 T5 Guild Summit (Gond Gate x2 + Baldur's Gate), seed 1746 T7 Guild Summit
    (Baldur's Gate), seed 1821 T7 Guild Summit (Baldur's Gate + Basilisk Gate + Sea Gate); selesnyav2 seed 1397 T4 Ageless
    Entity (Brushland x2 + Elvish Archdruid; seen in r6b). r7g had 4 (1283, 1048, 1544, 1539).
  - END-FLOAT 1,086 (r7g 1,000), UNPAYABLE 42 (r7g 42; the searched 5 are the alchemist Arbor Elf untapper gap).

## Searched moves

None new. Moving the trial games, the human-env phases and the d0 fixes left every searched digest of the lever-ON smoke
identical to r7g's, so the searched move set and its classes are report 7's (`step3k-moves-lever-on.txt`: 486 moved, 0
unexplained, 0 slower).

## Estimate

Searched play: every searched main-phase apply, including every trial game's, is on the applier; 0 slower, 0 unexplained.
d0: everything but the d0 `bp` first entries (~37K phases in smoke) is on the applier, and the lever's d0 averages beat the
executor's (net -248 turns, 35 won->lost against 238 lost->won). Remaining: about 5-8 days -- the d0 `bp` design decision
and its implementation (2-4 days, depending on the answer below), then step 4 itself (3-4 days).

## What step 4 still needs

1. d0 `bp` first entries on the applier (`MTG_ONE_APPLIER_D0_BP`, OFF): the per-deck causes above, all one shape (the d0
   executor's truncate-and-re-solve / second-pass split vs the applier's inline Solve that plays no land).
2. The executor's remaining callers: the d0 `bp` first entries above; nothing else (trial games, human-env phases, second
   pass, searched phases are all on the applier under the lever; external-chooser phases always were).
3. One GT acceptance of the digest-only classes (report 7's list) when the lever's default flips.
4. Deleting the twin and every transition lever (`MTG_ONE_APPLIER`, `_D0_BP`, `_D0_ENTRY2`, `_HUMAN`, the census's copy
   apply), keeping the oracle and `MTG_POST_APPLY_ORACLE(_ROLLOUT)` as the separate payment check.
5. Not in this work: the shared model defects (Gemstone Mine entered-this-turn, 0-counter land timing).

## Questions for the user

1. **d0 `bp` (design fork, d0 only).** Arm D (d0 `bp` first entries on the applier) beats the executor on d0 averages (net
   -263 turns, +232 net wins over 78,100 games) but loses 239 games the executor wins (cyclone 81, snow 21, worldfire 19),
   where the lever without it loses 34. Options: (a) accept it by averages now (d0 "barely counts"), or (b) first port the
   executor's d0 split (resolve a d0 draw in the second pass, play a drawn land there; re-solve before the remaining
   trailing activations), then re-screen. Default taken: (b)-later, D0_BP stays OFF and step 4 waits on it.
