# One applier, step 3 (fifth part): items 1-3 verdicts, the post-win stop, d0 cont/combo phases on the applier

Branch `wip/one-applier-20261221`. Release (`MTG_PGO=0`), `MTG_RSS_CAP_GB=30`, full `test/regression.sh --smoke` via
`build/scratch/one-applier/chain-s3d.sh r5b` (lever OFF with census + post-apply oracle, then lever ON with post-apply
oracle + `MTG_FD_ORACLE`). Scratch: `/workspaces/MagicDeckTester/build/scratch/one-applier/` (`smoke-r5b-{off,on}.log`,
`wins-r5b-{off,on}`, `r5b-off-census.jsonl`, `r5b-{off,on}-pa.jsonl`, traced repros under `rp/t*`, per-scenario PA
under `scenpa-r5b/`). Evidence in this directory: `step3h-*`.

## Commits

| commit | what |
|---|---|
| (this commit) | TurnSolver.cpp: the live apply plays nothing after the game is won or lost. AIEngine.cpp: the miss rule exempts a winning copy apply; d0 `cont` / `combo` phases go to the applier (`apply-d0-cont` / `apply-d0-combo`); the live hook re-solves at depth 0 with the d0 runner's greedy `Solve`; an open held drop after a d0 apply asks for the second pass. Report, `step3h-*` evidence, `d0_summary.py`. |

## Smoke, both ways (binary = this commit's source, chain `r5b`)

| run | lever | result |
|---|---|---|
| r5b-OFF | OFF + census | **ALL PASS 311/311, "no searched-depth slowdowns or play changes"** (makespan 11m09s) |
| r5b-ON | ON | 104 configs changed; searched **486 play-changed, 0 slower, 4 faster**; d0 643 slower / 636 faster; scenarios 796/796 pass |

Searched faster: the same 4 as 3g (buyback d5 gi 16, niv d5 gi 81, shades d3 gi 42, th2hg d5 gi 47).
(An intermediate run, r5a, also sent d0 `bp` phases to the applier. Its ON scenario gate failed on
`breaching_protege_after_dragonstorm` (see item 5), and 141 won committed phases fell to the executor through the
miss rule. Both are fixed in r5b.)

Lever verdicts (r5b OFF census): searched `apply` 85,728, `apply-bp` 7,535, `apply-rec` 4,706, `apply-pinned` 3,390,
`apply-cont` 3,139, `apply-combo` 443, `apply-fresh-*` 170. Still on the executor: `rec-miss` 5 (was 7), `pinned` 3,
`cont` 1 (the tail). d0: `apply` 478,788, `apply-d0-cont` 15,935, `apply-d0-combo` 2,727. Still on the executor: d0
`bp` 84,934 (item 5) and `cont+entry2` 15.

## Moved searched games, by class (`step3h-moves-lever-on.txt`)

| class | games | kind |
|---|---:|---|
| which identical copy (breaching / breaching2hg) | 195 | 1 |
| log only, both won (post-win play; see item 2) | 130 | L |
| hidden state (graveyard / hand / staged) | 39+13+7+7+5+2+1 | H |
| applier cast beyond the plan after a mid-phase draw / return [nobp] | 30 | 1 |
| log only, state equal (item 4) | 23 | L |
| executor re-solved at a breakpoint (buyback Karoo = item 3; snow) | 10 | 1 |
| searched bp_choice re-derived outside the solve context | 8 | 4 |
| breakpoint plan, both greedy, continuation differs | 6 | 1 |
| recorded continuation replayed by executor, re-derived | 5 | 4 |
| executor left a planned cast in hand | 4 | 3 |
| different card discarded / milled | 2 | 1 |
| depletion land at 0 counters (breaching2hg gi 42; item 1's mechanism) | 1 | 3 |
| applier cast beyond the plan [bp] (bruna gi 100) | 1 | 1 |
| breaching d5 gi 118 (item 1: shared model defect, sweep timing) | 1 | explained |

**Unexplained searched moves: 0.** The "log only, both won" class went from 92 to 130, and its direction flipped. In
3g the applier played after an alchemist Combo Off win. In r5b the applier stops at the win, and the moved games are
committed lines where the EXECUTOR keeps playing after the win: it replays a pinned or recorded continuation (e.g.
alchemist2hg gi 13 / 15 / 16 cast Ezuri, Feed the Clan, lands after Living Wish's win). Either way the outcome is the
same. These digests change at step 4.

## Payment findings (`step3h-pa-compare.txt`)

OFF: DOMINATED 965 / END-FLOAT 24,345 / UNPAYABLE 3,771. ON: 970 / 23,228 / 3,798 (apply 630 / 16,471 / 3,083).
- **Unmoved SEARCHED games: 0 applier-introduced findings.**
- Scenario: the umbra `+1 g1` record is gone (item 2). One scenario record still differs: `edf_ref_s6_t4_float_keeps_c_for_blink`,
  `END-FLOAT +40 ... *1` (OFF) -> `+39 ... *0` (ON). Both are post-win floats on an EDF Combo Off kill.
- **Unmoved d0 games: 54 new END-FLOAT records, all from the d0 change (item 5):** jumbo d0 48 (+1 to +8 {G}, e.g.
  seeds 1002 T4, 1142 T3, 1549 T4 +8), mazesend d0 4, extraturns d0 2 (1011 T6 +1 {U}, 1415 T6 +3 {U}). The jumbo
  census records are `apply-d0-cont` phases whose site-10 hook fired (`lr 10:0`): the d0 greedy re-solve inside the
  apply leaves green floating where the executor's two entries do not. **This is an open payment item for the d0
  port**; it is not yet root-caused.
- Moved games: UNPAYABLE 42, DOMINATED 10, END-FLOAT 646 (alchemist untapper gap as before, plus the d0 decks that moved).


## Item 1: breaching d5 gi 118 T3 (the one unexplained move) -- root-caused, NOT an applier defect

Trace (temporary `MTG_OATMP` prints, reverted): both appliers resolve the cascaded Sakashima's Protege with no pin
(`enchant_target 0`, the power heuristic `ChooseCopyEntrantIndex`). The entrant lists differ:

- executor: `22 Ferrous Lake, 12/11/10 Breaching Dragonstorm` -> copies Ferrous Lake (first power-0 entrant).
- applier: `100023 Gemstone Mine (controller 1), 22 Ferrous Lake, 9/12/11 Breaching Dragonstorm` -> copies the
  OPPONENT's Gemstone Mine. The copy enters with 0 mining counters and is swept to the graveyard; that is the
  "Gemstone Mine in the applier's graveyard" (and the 3g "depletion land at 0 counters" class, breaching2hg gi 42).

Why the opponent's Gemstone Mine is there in one world only: the passive opponent played it on its own turn 2. It
still carries `entered_this_turn = 1` during our turn 3 (`[oatmp] opp TakeTurn-pre T3: ... 100023:Gemstone
Mine:e1`), and it has 0 mining counters. `SacrificeDepletedLands` (SpellEffects.h) sweeps every controller's
`sacrifice_when_mana_counters_empty` land at 0 counters. The executor runs that sweep after EACH stack entry
(`GameEngine::ResolveStack`), so the Mine is gone before the Protege enters. The applier runs it once the OUTERMOST
cast has resolved (`DepletionSbaAtResolution`, TurnSolver.cpp), after the whole Creative Technique cascade chain, so
the Mine is still on the battlefield when the Protege picks. Everything else in the game (the identical-copy swaps
Maelstrom Wanderer #27/#28, Dragonstorm #9/#10, and the executor's extra empty cascade reveal) is the known kind-1
class. Win turn unchanged (T3 both).

Verdict: three shared MODEL defects, timed differently by the two appliers. Neither applier is the wrong one:
1. an opponent permanent keeps `entered_this_turn` into our turn (it did not enter this turn, so CR 'any permanent
   that entered this turn' excludes it);
2. the passive opponent's Gemstone Mine enters with 0 mining counters ("enters with three mining counters"), and the
   Protege copy path ignores `enters_with_mana_counters` too;
3. `SacrificeDepletedLands` treats "no counters -> sacrifice" as a state check. The printed sacrifice happens only when
   the land is tapped for mana.
Each fix moves lever-OFF play (GT), so none is made here. They belong in a separate play change with its own GT
acceptance (owner: whoever takes the Breaching model). Classified as **"shared model defect, sweep timing"**. The
move is explained, so no unexplained move remains from 3g.

## Item 2: the `seed=1 T3 m1 END-FLOAT +1 g1` record -- named and FIXED (post-win play)

Scenario: **`test/scenarios/aa_staff_in_hand_umbra_loop_seed12345681_t3`** (`scen_pa.sh r5`, the only file with
`"pays":180`). Lever OFF the scenario has no finding; lever ON, after the Combo Off route has already won (`combo route:
win`), the applier reached a site-10 hand entry (the loop's draws) and played the canon: Utopia Sprawl, Arbor Elf,
Seedcradle Witch, leaving one {G} floating (`[oatmp] AP canon T3 site=10 lost=1 n=4`). So the G float is not an over-tap
or a wrong source. It is mana from play made after the game ended, and it does not affect any outcome. The same
mechanism is the 3c-3g class "log only, both won (alchemist post-win hand entry)", 92 searched games in s4a.

Fix (TurnSolver.cpp, ApplyPlanDirectBody's continuation): **in the live apply only** (`g_live_resolve` bound, top
level), an occurrence reached after `OpponentHasLost || SelfHasLost` resolves EMPTY. The search's own applies are
untouched, so the scored line does not move. The miss rule (`rec-miss`) now exempts a copy apply that wins the game:
the search recorded the canon it played after the win, and those trailing records can never be re-made (without the
exemption 141 won committed phases, mostly edf / dragonstorm / niv / mazesend, fell back to the executor in r5a).
Scenario PA after the fix: the umbra record is gone. Two other post-win scenario floats changed or disappeared:
edf_ref_s8 is gone, and edf_ref_s6 went from +40 to +39.

## Item 3: buyback d5 gi 6 T2 -- why the executor plays Breeding Pool instead of the scored Simic Growth Chamber

Trace: `karoo reserve T2 Simic Growth Chamber` -> `TryPlayLand` from AIEngine.cpp's **flood-keep fallback** (the
`if (!bp_searched_here && is_pre_combat_main && hand.size() > 7 && !HoldDeferredDropForLethal)` block at the end of
`resolve_draw_breakpoint`) -> `play_deferred_karoo` finds the drop used. Cause: the plan reserved the drop for the
Karoo (`karoo_deferred`). Brainstorm's re-solve (a fresh plan at depth 5) does not set `bp_searched_here`, so after it
the flood-keep block saw an 8-card hand (7 + 3 drawn - 2 put back). It played a greedy land (Breeding Pool #9, a shock
for 2 life) into the reserved drop. That block has no `karoo_deferred` guard, unlike the three continuation-land
branches above it (`MTG_KAROO_BP_LOCKSTEP`). The rollout's twin (`play_drawn_flood_keep_land`) leaves the reserved
drop alone, so the applier plays the Chamber the plan was scored with. This is also a greedy land pick inside a searched
window in the executor. Not fixed: the executor is being deleted, and the one-line guard would move lever-OFF GT.

## Item 4: step-1 log leftovers in lever-ON moved games

None of the three leftovers needs an applier mirror at the lever. In r5b the 23 "log only, state equal" moved games are
all `apply-rec` committed lines:
- **Hoisted equips** (jumbo 13, bruna 2): the EXECUTOR logs the same equip twice. jumbo d5 gi 76: `A 7 Chariot of
  Victory: equip -> Arbor Elf ;; A 7 Chariot of Victory: equip -> Arbor Elf`, and the applier logs one. The state is
  equal and the applier's single line is the true one. Not mirrored: copying a duplicate line would make the applier
  wrong. These digests change at step 4.
- **Expressive Iteration's exiled card** (hinata 6): the executor's hand diff logs the exiled-playable card as a `D`
  line, and `ApplyResolveDrawLog` skips staged cards (its comment covers Light Up the Stage, which the executor never
  holds in hand; EI's card the executor does hold). Mirroring it needs an EI-only exception in the flush. Small, but
  log only and not done here.
- **Falkenrath Pit Fighter** ability line (vampires2hg gi 9) and **Whispers of the Muse** second buyback order (buyback
  gi 32): one game each, log only.
- **Niv-Mizzet draw loop** and **typecycling**: no moved game in r5b. Their phases reach the lever (niv `apply-rec`),
  and the census sees no digest difference there.

## Item 5: d0 phases on the applier

What went in (r5b): the d0 runner's `cont` (dig / self-return / cycling) and `combo` (Combo Off) phases go to the
applier. The live hook at depth 0 re-solves an unresolved occurrence with the d0 runner's own greedy `Solve`
(`GreedySite::D0Runner`, the permitted d0 greedy). It used to return false (EMPTY / canon). When a d0 apply leaves a
drop held by `LandDropAfterHandLandTutor` / `LandDropAfterDrawEngine` / `GreedyLandDropsHeld` open, it asks for the second TakeTurn pass, as the
executor does. Both flags are consumed. The d0 second-pass replacement and the Cyclone / Fluctuator / Treefolk
cycling ports were NOT started.

**Held back: d0 `bp` phases (84,934).** In r5a they went to the applier and the USER-approved cast-order fixture
`breaching_protege_after_dragonstorm` (d0) failed: T7 instead of T6. The greedy plan is `Sakashima's Protege +
Breaching Dragonstorm`, and its Protege action is the DECLINE variant (CollectActions emits the copy variants ahead of
the ordinary heuristic cast, and the greedy pick takes the first of equal evals). The executor TRUNCATES at the
cast-armed occurrence after Dragonstorm and re-solves with the Protege still in hand, so the re-solve copies
Dragonstorm (a second Boarding Party, 12 hasty power). The applier applies the plan's remaining casts first: an
uncopied Protege. The search's own line has the same "Protege enters uncopied" finding at depth > 0 (the fixture's
comment). Porting d0 `bp` needs one of two things. The live apply at d0 could truncate at the first top-level
cast-armed occurrence and re-solve with the leftover casts, which is the executor's d0 semantics. Or the variant order
could put the heuristic cast first, which is a search change that moves GT.

d0 vs GT, r5b ON (`step3h-d0-summary.txt`; 3g baseline `step3g-d0-summary.txt`). Net = turn change summed over games won
on both sides; w->l / l->w counted separately:

| config | slower | faster | net | w->l | l->w | 3g (slower/faster/net) |
|---|---:|---:|---:|---:|---:|---|
| buyback | 7 | 326 | -256 | 7 | 186 | 8 / 0 / +3 |
| fluctuator (cycling, not ported) | 244 | 86 | +253 | 46 | 56 | 143 / 0 / +117 |
| cyclone (cycling, not ported) | 132 | 10 | +41 | 101 | 8 | 123 / 6 / +39 |
| **mazesend** | **119** | 32 | **+86** | 10 | 6 | 5 / 6 / +0 |
| extraturns | 47 | 26 | +31 | 7 | 15 | 45 / 12 / +43 |
| creature_giving | 25 | 7 | +19 | 0 | 0 | 24 / 6 / +20 |
| shadowborn | 0 | 27 | -23 | 0 | 4 | - |
| modernauras | 5 | 15 | -12 | 3 | 0 | - |
| midrangeburn | 0 | 11 | -11 | 0 | 0 | - |
| treefolk | 11 | 7 | +5 | 0 | 0 | 9 / 7 / +3 |
| (28 other configs) | 53 | 89 | -19 | 7 | 24 | |
| **TOTAL (78,100 d0 games)** | **643** | **636** | **+114** | **181** | **299** | 390 / 57 / +251 (180 / 35) |

On average d0 improves on 3g: net +114 against +251, and 299 lost->won against 35. Buyback d0 gains the most (the
Sprout Swarm buyback recast, the d0 copy of the searched 3e/3g finding). **The new regression is mazesend d0: 119
slower** (e.g. gi 1, 7, 22, 31, 32). The census flags 2 of its games (gi 176, 246) as "moved with no census-different
lever-applied phase", which points at the SECOND pass. Likely cause, not yet confirmed: Maze's End's held drop
(`GreedyLandDropsHeld`, which sets `m_tutor_deferred_drop`) now goes to the second pass's greedy land block. The
executor plays it with `TryPlayLandKeeping(hold)` at its end of main. Next step: replicate the executor's end-of-main
replay inside the d0 branch (`TryPlayLandKeeping` / `TryPlayLand`, then request the pass), and re-measure. Fluctuator's and cyclone's
remaining cost is the unported cycling, as before.

## Estimate

This part took about half a day. Searched play now leaves the executor only `rec-miss` (5), `pinned` (3) and the
`cont` tail (1). d0 still needs: `bp` phases (truncate-and-re-solve semantics), the jumbo d0 floats, the mazesend
held-drop regression, the second-pass replacement, and the cycling ports. Remaining estimate unchanged at about 10-15
days, most of it d0 and step 4.

## What remains, in order

1. d0 payment: root-cause the 48 jumbo d0 END-FLOAT records in unmoved games (`apply-d0-cont` phases with the site-10
   d0 hook; seeds 1002 T4, 1142 T3, 1549 T4). Fix in the applier, or narrow the d0 hook, until there are 0.
2. mazesend d0 (+86 net, 119 slower): replicate the executor's end-of-main held-drop replay in the d0 branch (above),
   then re-measure. The census "BUG" games gi 176 / 246 are the check.
3. d0 `bp` phases: a d0 truncate-at-first-cast-armed-occurrence mode in the live apply (re-solve with the leftovers),
   validated against `breaching_protege_after_dragonstorm` and the full scenario set.
4. Item 1's shared model defects (opponent `entered_this_turn` across turns, the passive Gemstone Mine's counters,
   `SacrificeDepletedLands` as a state check). These are play changes with GT acceptance, outside the one-applier
   work.
5. Log mirrors that still pay for themselves: EI's exiled-card `D` line. Hoisted equips are an executor duplicate:
   leave them.
6. Not unless asked: the d0 second-pass replacement; Cyclone / Fluctuator / Treefolk cycling ports.
7. Step 4 (delete the executor twin) still needs, after 1-3: `rec-miss` / `pinned` / tail on the applier, the d0
   second pass replaced, the cycling ports, the human-play / rollout / bottoming scopes (the lever is real-game,
   autonomous, no shared TT only), and one GT acceptance of all the digest-only classes above (post-win plays, identical-copy
   swaps, executor duplicate equip lines, hidden state).
