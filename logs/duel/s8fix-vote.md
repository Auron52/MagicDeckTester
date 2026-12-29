# Set8 fix group `vote`: one sampled world decides the K=8 vote

Agent s8fix-vote, 2026-12-29. Branch `wip/s8fix-vote` off `origin/wip/ctl-int12` f8d8f09d1 (the set8 binary).
Inference only: no builds, no unit-test runs. Every changed file passed `g++ -fsyntax-only` with ctl-int11's compile
flags (`build/scratch/s8fix-vote/syntax.sh`). I ran four single-game replays on the set8 binary
(`build/scratch/duel/set8/mtg.kab`, 1 lane slot each, `MTG_DUEL_STOP_AFTER_ROUND`). Their outputs are in
`build/scratch/s8fix-vote/r{1,2,3,4}/`. Item e moved to the `life` group (a scope change from the parent). My notes for it
are at the end.

## Summary

| item | instance | deciding world | verdict | fix | class / default |
|---|---|---|---|---|---|
| a | S8__Cyclone__Stompy__01 seq 25 (no land drop) | world 6: the pass wins T7 at a d3 pass; the land twin reads no-win at d2 | DEFECT: fidelity starvation the 4x re-score cannot lift | `MTG_NCK_RESCORE_FIDELITY` | sound re-pricing, ON |
| b | S8__Merfolk__Stompy__01 seq 25 (land + free dork lost) | world 3: the superset T4 vs the subset's T3 | DEFECT, but in our lookahead BLOCK search (the `block` group's files) | none here; handed to `block` | - |
| c | S8__Stompy__Merfolk__02 seq 9 (no T1 dork) | worlds 1, 2, 5: Forest + Llanowar T5 vs Forest T4 | in-model: a complete d4 search found no T4 for the dork line | none | - |
| d | S8__Stompy__Merfolk__02 seq 45-47 (attack-hold kept two 4/4s home) | world 2: the all-in attack reads no-win, the hold T5 | DEFECT: a stale forecast. Stompy chumps with a mana elf, and the forecast still hard-casts the Craterhoof that mana paid for | `MTG_DUEL_FC_MANA_CF` | model completeness fix (play change), ON |
| d' | S8__Stompy__Merfolk__01 seq 34-35 (no attack into an all-tapped board) | one world: the hold wins T7, the attack is no-win after the 4x re-score | plausibly genuine: an attacker stays tapped through Stompy's crack-back turn | none | - |
| e | Shock / Grove life | - | moved to `life` | notes below | - |
| f | S8__MBurn__EE__02 seq 6 (Sprawl names Green; coordinator addendum) | world 2: White no-win at d1, Green T8 at d1 | DEFECT: a re-score cannot exceed the world's own search depth (d1) | `MTG_NCK_RESCORE_DEEPEN` (coordinator follow-up) | sound re-pricing + identity skip, ON |

The pending USER A/B defaults, checked against these instances:
- `MTG_DUEL_OUTCOME_K` does not address any of them. It changes how many forecast outcomes each world reads, not which
  candidate's cell is starved or which forecast is stale.
- `MTG_NCK_RESCORE_CELLS` does not either. Item a's twin had one deciding no-win cell, within the current cap of 2, so it
  was already re-scored; the cap was not what failed. The EE T1 Wild Growth question is a different instance.
- `MTG_NCK_MAIN2` does not apply. All of these are main-1 land/cast decisions or attack decisions.
- `MTG_NCK_COMMON_FIDELITY` (OFF) cannot address item a even if ON. Its floor is clamped to the candidate's own probe
  depth (`NcK.h FloorFitDepth`), and that clamp is exactly the limit item a hits.
- `MTG_NCK_RESCORE_OWN` (OFF, the USER lever) is the option for e1 (see the item e notes).

## Item a: S8__Cyclone__Stompy__01 seq 25, Cyclone makes no land drop

**The vote** (review row). `cand 1 {<pass>}` read `nw nw nw nw T5 nw T7 nw` and was PLAYED. It beat:
- the land-only twin, `cand 2 {land=Scalding Tarn}`;
- `cands 0/3 {Tarn + crack + Brainsurge}`.

The pass won on world 6 alone, T7. The deciding-cell re-score (`nck::RescoreTargets`, AIEngine.cpp rescore block)
re-ran world 6 at 4x for cands 0, 2 and 3, and every one stayed no-win.

**The mechanism.** Each vote cell is one restricted `FullSearchLineHybrid` in the FIT shape (TurnSolver.cpp
~145520-145770):
1. a leafless probe (no-leaf passes d1..dN);
2. one rollout pass at `dpass`, the deepest depth that fits what remains.

`nck::t_fit_depth` records `dpass` (AIEngine.cpp `fdepth[c][k]`).
- On world 6 the pass's T7 came from its d3 rollout pass.
- The land twin's probe stopped at d2, so its rollout pass ran at d2, and d2 found no win.
- At 4x the probe again stopped at d2. A bigger board is a bigger tree, and the probe's per-depth cost here grows about
  30x per ply (r2: `[p12fit] ... est: d2=19898 ... d3=561621`).

The only lever that could lift the pass depth is the FIT floor (`nck::t_fit_floor`), and `FloorFitDepth` clamps it to
the probe's own depth `dtop`. So no budget multiple values the twin at the depth its rival was valued at: the two
candidates were compared at different fidelities. The bias runs one way, against the candidate that develops more. An
extra land (two Tarns in hand, so the drop is free) cannot slow a T7 kill the pass found.

**The fix: `MTG_NCK_RESCORE_FIDELITY` (DEFAULT ON, `=0` off).**
- Where:
  - NcK.h: `FloorFitDepthPast`, `t_fit_floor_past_probe` and `FitFloorPastScope`; the `Cell::pick` field.
  - TurnSolver.cpp: the FIT walk calls `FloorFitDepthPast`.
  - AIEngine.cpp: the rescore block.
- What it does. Each deciding cell is still re-scored at `MTG_NCK_RESCORE_MULT` (4x). Now, when the pick's FIT depth
  on that world is deeper than the cell's own, the re-score floors its rollout pass at the pick's depth. The floor may go
  past the probe's depth, up to the search's own depth (capped at 15).
- The pass keeps its overrun ceiling and its step-shallower retry, so it terminates.
- A re-score that still finds no win now restores the old value AND its old depth (before, only the value). The depth
  matters now because a later cell's floor reads the pick's depth.
- Outside the re-score, `FloorFitDepthPast` is exactly `FloorFitDepth`.
- **Class:** a sound re-pricing of one search per deciding cell, deeper and never narrower. Default ON. It runs only
  where the re-score already ran (no-win deciding cells, at most `MTG_NCK_RESCORE_CELLS` x 2 candidates), so the extra
  cost is those cells' deeper passes.
- Unit test: test/unit/test_duel_nck.cpp, "duel NC K: a re-scored cell names the pick, and the re-score floor may pass
  the probe". It covers the seq 25 shape (one cell, naming the pick), the clamp with and without the scope, the
  search-depth cap, the floor-0 identity and the scope's restore.

**Replay 2 confirms the mechanism and that the floor engages** (`r2/err.txt`, the round-3 vote at line 775). On
world 6:
- **The pass, 1x:** `[p12fit] ... est: d1=211 d2=1256 d3=8834` -> `PASS dpass=3 units=28095 win=7`, then
  `score c=1 k=6 ... reached=3 used=35391 win=7`. Its recorded FIT depth is 3, not the ladder's 0.
- **The twin, 1x:** `committed=2 ... est: d1=519 d2=26493` -> `PASS dpass=2 ... win=16`. Its d2 alone costs 21x the
  pass's d2.
- **The twin, 4x re-score:** `committed=2 dpass=2 ... rem=356446 ... est: d2=68503` -> `PASS dpass=2 units=9159
  win=16`, then `rescore cand 2 k=6 x4: 16 -> 16`. With 356K of 360K left, the walk still chose d2: a d3 pass (about
  30x the d2, so roughly 2M units) did not fit the remaining budget. That is the clamp.
- **Cands 0 and 3 (Tarn + crack + Brainsurge), 4x:** `PASS dpass=3 ... win=16`. They were valued at d3 and still lost
  world 6. That is a different line (it cracks the Tarn and casts Brainsurge), so their loss is consistent with an
  in-model cost and says nothing about the uncracked twin.

With the fix, the twin's re-score gets `floor=3` (the pass's depth 3 > the twin's 2) and runs its pass at d3. The pass
keeps the 25x proportional overrun ceiling, which is 9M on a 360K re-score budget, so a roughly 2M d3 fits. If it still
overran, the step-shallower retry would fall back to d2 and the value would be unchanged.

What the build must confirm:
1. that the twin's d3 finds the T7 (more mana than the pass on the same world, so it should);
2. the cost: one roughly 2M-unit re-score per such cell, in a vote that already spent `extra_units=1795848`.

**Set8 seqs it should change:** S8__Cyclone__Stompy__01 seq 25. The land twin (Tarn) should now win world 6 too and
take the vote on the land key. Other no-win re-scores whose cell sat below the pick's depth may move as well.

**Repro the build must confirm:** S8__Cyclone__Stompy__01 with `MTG_DUEL_STOP_AFTER_ROUND=3 MTG_NCK_TRACE=1`.
- The round-3 vote prints a line like `[nc-k]   rescore cand 2 k=6 x4 want=d6 (world d3) floor=3 (pick 1 d3, cell d2->d3): 16 -> 7`.
- Seq 25 plays the Tarn.

## Item b: S8__Merfolk__Stompy__01 seq 25, Stompy's land + free dork lose to world 3

**The vote.** `cand 0 {Forest + Llanowar + Priest}` read `T4 T4 T4 T4 T4 T4 T3 T3`. `cand 1 {Priest}` read
`T4 T4 T4 T3 T4 T4 T3 T3` and was PLAYED. They differ on world 3 only.

**Replay 3** (`r3/`, la-trace `K=3` on the superset):
- World 3's own proposal was cand 1 itself, valued by the unrestricted search:
  `own k=3 depth=2 win=3 {land= + 0:Priest of Titania}`.
- The superset's restricted cell used 99 units of 90000, so this is not budget:
  `score c=0 k=3 want_depth=2 reached=2 used=99 ... win=4`.
- The la-trace shows why. In the notional Merfolk T2 (Cosi's Trickster + Merfolk Mistbinder attack), OUR lookahead
  blocks put Llanowar and Priest on Mistbinder: `combat atk=2 ... us=16 them=17 died=[ Llanowar Elves Priest of Titania ]`.
- Stompy trades two mana creatures for the lord at 18 life and then lacks the T3 mana. Its best T3 board reached
  them=5, not lethal.
- With Priest alone, the 1/1 cannot kill a 2/2, so that trade never happens, and its own search finds the T3 kill.

**Verdict:** a defect, but not in the vote. The lookahead's block choice is `SearchBlocks`
(`DuelChannel.cpp LookaheadOpponentCombatImpl`, `cfg.blocks == Blocks::Searched`). Its leaf takes a two-mana-creature
trade for a 2/2 lord at 18 life, and that trade loses the next turn's kill. A superset that adds a land and a mana
creature can always copy the subset's no-block. So the superset is never worse as long as our own blocks are right; the
loss comes from the block search, not from a real risk. That code belongs to the `block` group (wip/s8fix-block), so I
changed nothing here.

What I rejected:
- A superset-dominance fold in the vote would be lossy in a duel, where overextending into a sweeper is a real risk.
  s7fix-vote declined it too.
- Re-scoring the win-turn cell cannot help, because the block search is the same at 4x. I wrote a win-turn re-score
  (`MTG_NCK_RESCORE_WT`) and then deleted it: replays 1 and 3 showed that neither of its target instances (b, c) is a
  budget effect, and an unused lever should not ship.

**Handed to `block`:** in the lookahead, when we are under no lethal pressure, a block that trades away our mana
creatures should be weighed against the next turn's mana (or the no-block plan should survive it).

**Repro:** S8__Merfolk__Stompy__01 with `MTG_DUEL_STOP_AFTER_ROUND=2 MTG_NCK_TRACE=1 MTG_DUEL_LA_TRACE=1
MTG_DUEL_LA_TRACE_K=3 "MTG_DUEL_LA_TRACE_CAND=Forest + 0:Llanowar Elves + 0:Priest"`. Look at the k=3 T2 combat line.

## Item c: S8__Stompy__Merfolk__02 seq 9, no T1 dork

**The vote.** `cand 0 {Forest + Llanowar}` read `T5 T5 T5 T4 T4 T5 T4 T4`. `cand 3 {Forest}` read
`T5 T4 T4 T4 T4 T4 T4 T4` and was PLAYED.

**Replay 1** (`r1/`):
- The Llanowar cells on worlds 1, 2 and 5 used 32-54K of the 90000-unit limit, and their d4 no-leaf pass COMPLETED with
  no T4.
- Forest alone reaches T4 through the end-step Worldly Tutor line: tutor at Merfolk's end step, then use the tutored
  creature's mana on T2-T4. The real game tutored Priest at B's r2 end step.
- On those worlds, Llanowar on T1 spends the G that line needs.

**Verdict:** in-model, not a budget artefact. Both candidates win all 8 worlds, so the vote falls to the win turn, and
a complete d4 search showed the T1 dork costs a turn on 3 of the 8. Whether a strong player always makes the T1 dork
comes down to the value of the Worldly Tutor line, and that search answered it. **No fix; the pick may be right.**

## Item d: S8__Stompy__Merfolk__02 seq 45-47, the attack-hold keeps two 4/4s home

**The vote** (review). Every surviving Image candidate carries two attack-hold codes. The zero-hold all-in twins
(cands 47/49/52/54) read no-win on world 2.

**Replay 1** (`r1/`, la-trace `K=2`):
- The all-in cell is cheap and complete: `score c=47 k=2 want_depth=2 reached=2 used=3 ... win=16`.
- Its lookahead reaches Stompy's notional T4 with Llanowar gone:
  `k=2 T4 enter us=17 them=4 | ours: <three tapped 4/4s, one untapped> | theirs: Priest of Titania(T) Priest of Titania`.
  Llanowar chump-blocked and died in our attack.
- The world-2 forecast turn it reads is unchanged:
  `fc_k=1 ... atk=[ Llanowar Elves (opp) Craterhoof Behemoth (opp) ] end=[ ... Elvish Archdruid ... Craterhoof ]`.
- So the hard-cast Craterhoof (8 mana, cards.json `{5}{G}{G}{G}`) still enters, pumps the two Priests to 6/6, and swings
  22 into our 17: `combat atk=3 ... us=-5`.
- Without Llanowar, Stompy has 2 Forests and two Priests. Priest adds G per Elf on the battlefield, and Archdruid is
  summoning-sick that turn, so Stompy is short of the 3 + 8 the forecast spent.
- The review read it the same way: "A's T4 mana then drops from 11 ... to 3, so no NO, no Hornet Queen and no Hoof".

**Root cause.** The forecast counterfactuals cover:
- `ForecastAlt`: noncreature nonland permanents, and creatures only when the forecast burns;
- W3-LDF (`RemovalCounterfactual`): lands.

A line that kills the forecast side's MANA CREATURE therefore reads the original forecast, played with mana that no
longer exists. This is the USER's "the other side acts incorrectly in response to what we do" case: Stompy develops as
if our attack never happened.

**The fix: `MTG_DUEL_FC_MANA_CF` (DEFAULT ON, `=0` off).**
- Where:
  - DuelChannel.h: `Forecast::start_mana` and `FcManaCfOn()`.
  - DuelRunner.cpp `MakeForecast`: records Y's nontoken `CardTemplate::ManaDork` creatures of the starting view that
    are in `fc.start`, and builds the removal maker when there are any.
  - DuelLandForecast.cpp `RemovalCounterfactual`: a starting mana creature gone from the line triggers the set-keyed
    counterfactual exactly as a lost land does, and joins the removed set.
- What it does: a lookahead line that removed one of their mana creatures (a chump block, our removal) reads the
  forecast replayed without everything that line removed.
- **Class:** a model completeness fix of W3-LDF's shape. It is a play change, not a lever: it corrects what the other
  side can do. Default ON.
- Cost: one lazy forecast game per distinct removed set reached, charged like the land counterfactuals (FCOST R1). A
  duel whose lookahead never kills a mana creature plays none.
- Unit test: test/unit/test_w3_ldf.cpp, "W3-LDF a line that killed their mana creature reads the forecast played without
  it". Cases:
  - Llanowar (in start_mana) gone: the counterfactual is read and names it, dest graveyard.
  - A non-mana Grizzly Bears gone: unchanged.
  - Nothing removed: unchanged.
  - Empty start_mana (the flag-off shape): unchanged.

**Set8 seqs it should change:** S8__Stompy__Merfolk__02 seq 45-47. Without the Hoof, the all-in should read world 2
as a win (Stompy at 4 facing four 4/4s), so the zero-hold twin should win or tie the vote. Any duel where our attack or
removal kills a forecast mana creature can move too; Stompy, Merfolk and Cyclone are the likely decks.

**Repro the build must confirm:** S8__Stompy__Merfolk__02 with `MTG_DUEL_STOP_AFTER_ROUND=4 MTG_NCK_TRACE=1
MTG_DUEL_LA_TRACE=1 MTG_DUEL_LA_TRACE_K=2 "MTG_DUEL_LA_TRACE_CAND=Phantasmal Image@26"`.
- The all-in cell's `k=2 T4` lines must read a counterfactual turn with no Craterhoof.
- Seq 47 attacks with all three 4/4s.
- Watch the cost: `extra_units` on the `[nc-k] seed=` lines and the game's wall time against set8.

## Item d': S8__Stompy__Merfolk__01 seq 34-35, Merfolk holds into an all-tapped board

**The vote.** Every candidate is no-win on 7 of 8 worlds. On the eighth, the hold (a blocker kept home) wins T7 and
the attack is no-win, and the 4x re-score did not change that.

**Verdict:** plausibly genuine. Merfolk has no vigilance, so an attacker stays tapped through Stompy's turn. A
Natural Order or Craterhoof crack-back then meets one fewer blocker, and that is exactly the world where holding
survives. The review notes that "B was dead to NO + Hoof either way" in the real game, so the choice cost nothing.
**No fix; the pick may be right.** A no-win-plateau attack preference would belong to the death rank (s7fix-vote
item 4), not to this group.

## Item f (coordinator addendum): S8__MBurn__EE__02 seq 6, Utopia Sprawl names Green

**Instance** (EE-MBurn.md game 6 seq 6-7). EE played `cand 8 {land=Forest + Utopia Sprawl(x5)@20}`, naming Green,
although all 8 worlds proposed White. White (`cand 1`, `{Forest + Sprawl(x1)@20}`) lost exactly one cell, world 2, and
the 4x re-score left it no-win.

**Replay 4** (`r4/`, `MTG_DUEL_STOP_AFTER_ROUND=1 MTG_NCK_TRACE=1`) reproduces the vote: `pick=8 ... rescored=1`. On
world 2:
- `own k=2 depth=1 win=8 {Foothills -> Forest + Sprawl(x1)}`: the world's own unrestricted search reached only d1.
- `score c=1 k=2 want_depth=1 reached=1 used=275 admitted=1 win=16`: White on the hand Forest, no-win, 275 units.
- `score c=8 k=2 want_depth=1 reached=1 used=1459 admitted=1 win=8`: Green, T8.
- `rescore cand 1 k=2 x4: 16 -> 16`: the re-score, again `want_depth=1 reached=1 used=275`.

**Why the re-score adds no depth.** Every restricted cell on world k is searched at `depths[k]`, and `depths[k]` is the
depth the world's OWN unrestricted search reached under one decision budget (AIEngine.cpp ~5497-5507: `run(...,
m_lookahead_depth, &kd); depths.push_back(kd)`). The re-score calls the same `eval(c, k, mult)` (~5607-5618), so only
the budget changes, never the depth.
- White's cell was already complete at d1, using 275 of the 90K units (360K at 4x). Re-running it is the identical
  deterministic search: `16 -> 16`, with the same 275 units. Nothing was cut, so a bigger budget cannot move it.
- The cell itself is one d1 search whose outcome past the horizon is decided by the playout. One playout with White
  lost where Green's won T8, which is noise of the kind this group's theme describes.

**My first pass did not address it.**
- The win-turn re-score (`MTG_NCK_RESCORE_WT`) is deleted (items b/c), and it would not have applied anyway: this is a
  no-win cell, which the existing no-win re-score already selected (`rescored=1`).
- `MTG_NCK_RESCORE_FIDELITY` does not reach it either, for two reasons:
  1. Its floor is the pick's FIT depth on that world, and Green's is also d1.
  2. `FloorFitDepthPast` caps the floor at the search's own depth, `depths[2] = 1`.

**The fix: `MTG_NCK_RESCORE_DEEPEN` (DEFAULT ON; `=0` restores the world's own depth and every re-run).** The
coordinator asked for it after the first pass.

Where:
- NcK.h: `RescoreDepth` and `RescoreSameSearch`.
- AIEngine.cpp:
  - `eval(c, k, mult, want_depth)` takes the asked depth;
  - `csame[c][k]` records whether the cell's last search could change at another budget;
  - the rescore block uses both.

What it does:
1. **Deeper.** A deciding cell's re-score asks for `RescoreDepth`: the deepest depth any world of this decision
   reached, and at least the world's own depth + 1 (which covers the case where every world is shallow). It is capped at
   the play depth (`m_lookahead_depth`, and 15) and never below the world's own depth. The search is anytime (iterative
   deepening) under the same `MTG_NCK_RESCORE_MULT` x budget, so asking deeper spends what the shallow request left
   unused, and can only add depth. The FIDELITY floor's cap rises with it.
2. **Skip.** When there is no deeper depth to ask for (the world is already at the play depth), a cell whose search was
   complete is not re-run. Complete means `RescoreSameSearch`:
   - the probe committed every asked depth;
   - its FIT pass ran at that full depth (and once chosen, it runs to completion);
   - it never exhausted its finite budget.

   Another budget cannot change any of those choices. A cell with no recorded FIT depth (the ladder, a failed single
   pass) is not treated as identical and re-runs as before. The skip is a sound fold.

Cost:
- Per re-scored cell it is unchanged: at most `MTG_NCK_RESCORE_MULT` (4) x the decision limit, 360K units at the main
  90K limit, plus the FIT pass's proportional overrun ceiling, exactly as every re-score today. The depth is spent
  within that budget, not added to it.
- A skipped cell costs 0 (it was a full re-run of the same units before: 275 here).
- The number of cells is unchanged: at most `MTG_NCK_RESCORE_CELLS` (2) cells x 2 candidates per round, 2 rounds.

**Class:** a sound re-pricing (deeper, never narrower) plus a sound identity skip. Default ON.

Unit test: test/unit/test_duel_nck.cpp, "duel NC K: the re-score searches past its world's own depth, and skips a
provably identical re-run". It covers:
- the seq 6 depth vector (`{2,2,1,1,1,1,2,2}`, world 2 -> d2);
- +1 when the world is already the deepest;
- the play-depth cap, and never shallower than the world's own depth;
- out of range;
- every `RescoreSameSearch` condition, including item a's twin (probe short of the asked depth, so not identical).

**Set8 seqs it should change:** S8__MBurn__EE__02 seq 6. Item a's twin on S8__Cyclone__Stompy__01 seq 25 now also asks
for d6 (world 5 reached d6), and the floor-3 pass applies under it as before. Any other no-win re-score on a world
whose own search was shallower than the decision's deepest can move too.

**Repro the build must confirm:** S8__MBurn__EE__02 with `MTG_DUEL_STOP_AFTER_ROUND=1 MTG_NCK_TRACE=1`.
- The round-1 vote's re-score line becomes `rescore cand 1 k=2 x4 want=d2 (world d1) ...`, preceded by
  `score c=1 k=2 want_depth=2 ...`.
- Expected: White's world-2 cell reads a win (Green reads T8 there, and White's extra white source is never a cost), so
  `cand 1` (White, 8/8) beats `cand 8` (Green), seq 6-7 plays `Utopia Sprawl(x1)`, and r4's Opalescence has its WW.
- If the d2 cell still reads no-win, that is the in-model answer at d2 and the vote stays Green. Record it; it is then
  not budget or depth.
- Cost check: the vote's `extra_units` (set8: 1177690) moves by at most one 4x cell.

## Item e notes (for the `life` group, not fixed here)

- **e1. S8__Merfolk__Stompy__00 seq 9 (Waterlogged Grove + Speaker over Sanctum + Speaker).**
  - The pick's lone deciding cell, world 1 at T12, is its OWN-proposal value: the unrestricted search at d5/rollout
    (AIEngine.cpp `own_fdepth`).
  - Every restricted rival on world 1 read no-win at d5/rollout, including after the 4x re-score.
  - The pick's own win cell is never re-scored under the same restriction as its rivals. So a T12 rollout "win" (far
    horizon, low confidence) decided the land.
  - `MTG_NCK_RESCORE_OWN` (OFF, USER lever) values own proposals with the same restricted search as the rivals; it is
    the pending option that touches this case.
  - Nothing in the vote prices the Grove ping itself. `MTG_NCK_WASTED_LIFE_TIE` only breaks exact ties where nothing
    was cast.
- **e2. S8__Cyclone__Stompy__01 seq 5 (shock paid).** The shock was paid on a noise edge: one turn on one world. The
  wasted-life key only breaks exact ties.

## Commits

On `wip/s8fix-vote` (off f8d8f09d1), oldest first:

- `6167f4ef7` s8fix-vote WIP: deciding win-turn cells + re-score fidelity floor past the probe; mana-creature forecast counterfactual
- `4b83a650b` s8fix-vote: drop the win-turn re-score (items b/c are not budget); record draft
- `e693cbe09` logs: s8fix-vote record (items a-d', f addendum, e notes for life); item refs
- `60be6a074` logs: s8fix-vote record commit list
- `dfdfcfd4c` NC-K re-score: search a deciding cell past its world's own depth; skip a provably identical re-run (MTG_NCK_RESCORE_DEEPEN, default ON)

The record update commit follows these.
