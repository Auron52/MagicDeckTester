# One applier, step 3 (sixth part): d0 payment findings, the mazesend d0 regression, d0 `bp` phases

Branch `wip/one-applier-20261221`. Release (`MTG_PGO=0`), `MTG_RSS_CAP_GB=30`, full `test/regression.sh --smoke` via
`build/scratch/one-applier/chain-r6.sh r6b`. The chain runs the scenario PA gate, then the lever OFF with census + post-apply
oracle, then the lever ON with the post-apply oracle. Scratch: `/workspaces/MagicDeckTester/build/scratch/one-applier/`
(`smoke-r6b-{off,on}.log`, `wins-r6b-{off,on}`, `r6b-off-census.jsonl`, `r6b-{off,on}-pa.jsonl`, `scenpa-r6b/`).
Evidence in this directory: `step3i-*`.

## Commits

| commit | what |
|---|---|
| `3812b9b45` | Post-apply oracle: END-FLOAT is measured per PHASE, not per TakeTurn entry (diagnostic only). d0 branch: a held drop is a deliberate defer (`land_decided`), and a d0 apply that leaves a land drop open asks for the second pass when it held a drop or when a land came back to hand. d0 `bp` inline mode (`MTG_ONE_APPLIER_D0_BP`, default OFF, parked). `pa_compare.py` reads phase records. |
| (this commit) | Removes the live hook's d0 held-drop replay (it added unmoved payment findings). Report 6, `step3i-*` evidence regenerated from r6b, handoff. |

## Smoke, both ways (binary = this commit's source, chain `r6b`)

| run | lever | result |
|---|---|---|
| r6b-OFF | OFF + census | **ALL PASS 311/311, "no searched-depth slowdowns or play changes"** (makespan 11m03s) |
| r6b-ON | ON | 103 configs changed; searched **486 play-changed, 0 slower, 4 faster**; d0 540 slower / 626 faster; scenario gate SCENFAIL=0 |

Searched faster: the same 4 as r5b (buyback d5 gi 16, niv d5 gi 81, shades d3 gi 42, th2hg d5 gi 47).
Fixture `breaching_protege_after_dragonstorm`: **PASS, win by turn 6**, lever ON and lever OFF.

Lever verdicts (r6b OFF census): searched `apply` 86,392, `apply-bp` 7,535, `apply-rec` 4,706, `apply-pinned` 3,390,
`apply-cont` 3,139, `apply-combo` 443, `apply-fresh-*` 170. Still on the executor: `rec-miss` 5, `pinned` 3, `cont` 1,
`bp+entry2` 23. d0: `apply` 478,124 (incl. `+entry2`), `apply-d0-cont` 15,935, `apply-d0-combo` 2,727. **Still on the
executor: d0 `bp` 84,911** (36,897 + 48,014 `+entry2`), see task 3.

## Payment findings (`step3i-pa-compare.txt`)

OFF: DOMINATED 965 / END-FLOAT 22,670 / UNPAYABLE 3,771. ON: 965 / 22,093 / 3,798 (apply 627 / 15,927 / 3,083).
(Counts are lower than report 5's because END-FLOAT is now per phase; see task 1.)

- **Unmoved games, searched AND d0: 0 applier-introduced findings** ("none"). This meets the bar.
- Scenarios: no finding changed. The one textual difference (`buyback_brainstorm_rank_late` T4: `+2 g2` -> `+1 g1`) is
  the new phase record on the EXECUTOR path. Its entry 2 spends what entry 1 floated (task 1).
- Moved games, introduced by the applier (same phase absent OFF): DOMINATED 7 (all d0: extraturns 1283 T11 / 1793 T16,
  fivecolour 1497 T4, mazesend 1048 T6 / 1544 T6 / 1539 T8 Guild Summit, selesnyav2 1397 T4), END-FLOAT 1,033 (searched
  94, d0 929), UNPAYABLE 42 (searched 5: the alchemist Arbor Elf untapper gap as before; d0 37). OFF findings absent
  with the lever ON: DOMINATED 9, END-FLOAT 1,652, UNPAYABLE 15. Moved games are play changes, so their findings belong
  to different lines.

## Task 1: the 54 END-FLOAT records in unmoved d0 games -- root-caused, an AUDIT WINDOW artifact, no applier defect

The oracle audited each TakeTurn call. The executor plays a d0 phase in two TakeTurn entries when it asks for the
second pass: entry 1 floats mana and entry 2 spends it. The applier plays the same phase in one entry. So the executor's
entry 1 was reported against... nothing, while the applier's single entry reported its true end-of-phase float.
Example, jumbo d0 seed 1002 T4: OFF entry 1 `+2 g2`, entry 2 spends 1 (end of phase `+1 g1`); ON one apply `+1 g1`. Of the
54, 52 had ON pays > OFF pays and a smaller float than OFF's entry 1. The other 2 (seeds 1263, 1235) have equal totals
once both entries are summed.

Fix (diagnostic only, `postapply::AuditScope::Audit`): END-FLOAT is measured from the phase's first entry, keyed on
(state, game seed, turn seq, pre/post), with pays summed across entries. A later entry that supersedes an earlier
END-FLOAT writes a new record (fields `seq`, `entry`), and `pa_compare.py` uses only the last entry of each phase. Checked on
jumbo gi 1: OFF final entry `+1 g1` == ON `+1 g1`. In r6b, unmoved findings: 0.

## Task 2: mazesend d0 (+86 net, 119 slower in r5b) -- root-caused, mostly fixed

Three mechanisms, all in the d0 branch:
1. **A land returned to hand needs the second pass.** Maze's End's activation returns it to hand. The executor's
   `put_in_hand_armed` then sets the second pass, whose land block replays it. The applier's d0 Solve plays no land.
   Fix: the d0 branch snapshots the hand's lands before the apply and asks for the second pass when a land is back in
   hand that was not there and a drop is open. mazesend 119 slower / +86 -> about 41 / +13.
2. **A held drop is a deliberate defer.** With `m_tutor_deferred_drop` / `m_draw_deferred_drop` set, ApplyPlanDirect's
   greedy entry land (`land_decided` false at d0) spent the held drop. Fix: the d0 branch sets `land_decided = true`
   with no land when a drop is held. That also fixed th d0 gi 0 T3 (+201 in an intermediate run).
3. **Order of held drop vs re-solve (mazesend gi 1 T7)**: the executor plays the held drop at END OF MAIN, BEFORE its
   second-pass re-solve; the applier re-solves first. A replay in the live hook fixed gi 1 but added unmoved findings
   (mazesend seed 1766 T6 END-FLOAT `+6 w6`, seed 1015 T5 DOMINATED Guild Summit). **Removed**, see the `NOT PORTED`
   comment in `live_resolve_impl`. The held drop stays with the second pass.

Result (r6b): **mazesend d0 46 slower / 31 faster, net +16, w->l 4, l->w 3** (r5b: 119 / 32 / +86 / 10 / 6). The census
lists 4 mazesend d0 games (gi 176, 221, 246, 851) as "moved with no census-different lever-applied phase". They are
explained: the move is the real-apply-only new-land second pass, in which ON plays a land the executor lost. The census
copy never takes the second pass, so it cannot see it.

## Task 3: d0 `bp` phases onto the applier -- built, does not converge, PARKED on the executor (default OFF)

Built (`MTG_ONE_APPLIER_D0_BP`, verdict `apply-d0-bp`, `TurnSolver::LiveD0InlineScope`): at d0, the live apply
TRUNCATES at the first top-level cast-armed or acquisition occurrence (Soulfire dig, tutor-to-hand x2, tutor-to-top,
post-creature tutor, site-10 put-in-hand, and plan-level cascade / `etb_exile_until_nonland` / shuffle-reveal free
casts) and re-solves with the d0 runner's greedy `Solve`. These are the executor's stop-and-re-solve semantics. Plain
cantrip / trick / equip sites are not armed, because the executor does not truncate there at d0. When an inline
truncation fired, the d0 branch asks for the second pass. The fixture `breaching_protege_after_dragonstorm` PASSES at T6
with it.

It does not converge on averages. d0-only screen (78 d0 configs vs GT, on the r6a binary that still had task 2's hook replay, `step3i-d0-screen-d0on2.txt` vs
`step3i-d0-screen-d0bp02.txt`):

| | slower | faster | net | w->l | l->w |
|---|---:|---:|---:|---:|---:|
| d0 `bp` on executor (shipped) | 358 | 330 | **+15** | 175 | 295 |
| d0 `bp` on applier, attempt 2 | 852 | 752 | **+98** | 417 | 525 |

Worst with it on: mazesend +110 (156 slower), kittyv3 +56, melira +32, keepmana +32, snow +28, mirrorwing +27, alchemist
+26, cyclone (w->l 200). Attempt 1 had th +201 as well; fixed by task 2's `land_decided`. kittyv3's cause is identified:
the executor's second pass after a site-6 draw (Puresteel Paladin, the `note_draw_engine` classes) is not mirrored. The
others are not traced individually. After two attempts the switch stays OFF and d0 `bp` stays on the executor, as the
brief allows. The code stays in tree (one flag, inert when off; lever-OFF play byte-identical).

## d0 vs GT, r6b ON (`step3i-d0-summary.txt`, net = turn change over games won both sides)

| config | slower | faster | net | w->l | l->w | r5b (slower/faster/net) |
|---|---:|---:|---:|---:|---:|---|
| buyback | 7 | 326 | -256 | 7 | 186 | 7 / 326 / -256 |
| fluctuator (cycling, not ported) | 244 | 86 | +253 | 46 | 56 | 244 / 86 / +253 |
| cyclone (cycling, not ported) | 132 | 10 | +41 | 101 | 8 | 132 / 10 / +41 |
| extraturns | 47 | 26 | +31 | 7 | 15 | 47 / 26 / +31 |
| **mazesend** | **46** | **31** | **+16** | **4** | **3** | **119 / 32 / +86** |
| stuffy | 7 | 5 | +7 | 1 | 3 | |
| treefolk | 11 | 7 | +5 | 0 | 0 | 11 / 7 / +5 |
| shadowborn | 0 | 27 | -23 | 0 | 4 | 0 / 27 / -23 |
| modernauras | 5 | 15 | -12 | 3 | 0 | 5 / 15 / -12 |
| midrangeburn | 0 | 11 | -11 | 0 | 0 | 0 / 11 / -11 |
| (26 other changed configs) | 41 | 82 | -31 | 6 | 20 | |
| **TOTAL (78,100 d0 games)** | **540** | **626** | **+20** | **175** | **295** | 643 / 636 / +114 (181 / 299) |

(creature_giving, +19 in r5b, has no row any more: 0 changed in a dedicated screen.)

## Searched moved classes (`step3i-moves-lever-on.txt`): same as r5b, 0 unexplained

identical copy 195 (kind 1); log only both won 130; hidden state 39+13+7+7+5+2+1; applier cast beyond the plan after a
mid-phase draw 30 [nobp] + 1 [bp]; log only state equal 23; executor re-solved at a breakpoint 10; bp_choice re-derived
8; bp plan continuation differs 6; recorded continuation re-derived 5; executor left a planned cast 4; different discard
2; depletion land 1; breaching d5 gi 118 (report 5 item 1, shared model defect) 1. **Unexplained searched moves: 0.**

## Estimate

This part took about a day. Searched play is unchanged and clean. d0's payment bar is met, and mazesend is close to
baseline. d0 `bp` is the one large d0 piece left, and it is a multi-mechanism port (second-pass classes such as
`note_draw_engine`, per-deck traces). Remaining estimate is still about 10-15 days, most of it d0 `bp` + the second pass
and step 4.

## What remains, in order

1. d0 `bp` (84,911 phases): trace the per-deck regressions of `MTG_ONE_APPLIER_D0_BP=1` (mazesend, kittyv3's site-6
   `note_draw_engine` second pass, melira, keepmana, snow, mirrorwing, alchemist, cyclone w->l), mirror the executor's
   second-pass triggers, re-screen. It is probably best done together with the d0 second-pass replacement, since most
   of the gap is second-pass behaviour.
2. mazesend d0 residual (+16): the held-drop-before-re-solve order (gi 1 T7). It needs a replay that does not move
   payment, e.g. at the d0 branch's end-of-apply rather than inside the hook.
3. Report 5 item 1's shared model defects (opponent `entered_this_turn`, passive Gemstone Mine counters,
   `SacrificeDepletedLands` as a state check): play changes with GT, outside this work.
4. Log mirrors (EI exiled-card `D` line).
5. Not unless asked: the d0 second-pass replacement; Cyclone / Fluctuator / Treefolk cycling ports.
6. **Step 4 (delete the executor twin) still needs:** searched `rec-miss` (5) / `pinned` (3) / `cont` tail (1) /
   `bp+entry2` (23) on the applier; d0 `bp` (item 1); the d0 second pass replaced; the cycling ports; the human-play /
   rollout / bottoming scopes; one GT acceptance of the digest-only classes (post-win plays, identical-copy swaps,
   executor duplicate equip lines, hidden state).
