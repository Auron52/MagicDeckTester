# s11fix-sb: set11 Stompy / Midrange Burn fixes (review round 11)

Agent s11fix-sb, 2026-12-31/2027-01-01. Branch `wip/s11fix-sb` off `origin/wip/s11fix-vote` (d0adc4ca5b = int13j + the
s11fix-vote/vote2 fixes). Reviews: logs/duel/set11-review/MBurn-Stompy.md, Cyclone-MBurn.md (items A-C, added by the
parent). Inference first: no build, no unit run. Syntax: `logs/duel/s11fix-sb-syntax.sh <tu>` (ctl-int13j's flags).
Replays: int13j binary through the small-job lane, scratch build/scratch/s11fix-sb/R*/.

## Flags

| flag | default | kind |
|---|---|---|
| (cherry-picked s11fix-burn 74eeadcb17 as 787a5fb771: MTG_SPARE_INSTANT_NOWMODE ON, MTG_DUEL_WINDOW_SACDRAW_SURPLUS OFF, MTG_SPARE_MDFC_LAND_TIE ON, MTG_EXPIRING_LAND_TIE ON) | as there | see logs/duel/s11fix-burn.md |
| MTG_EXPIRING_SPELL_TIE | **ON** | premise correction of an ORDER among exact ties (item A) |
| MTG_DUEL_RULE_BLOCK_REACH | **ON** | opponent-model correction: the in-search notional defender (item B) |

## Item A (GAME-DECIDING, S11__MBurn__Cyclone__01 seq 43/46; also S11__Cyclone__MBurn__01 seq 48-49): an expiring staged spell is not spare -- FIXED

Mechanism: `nck::InstantCastMask` (read by all three spare-instant sites: the vote's cost bit `SpareInstantBits`,
FSLineWin's pass-root hold `SpareInstantRootOn`, SolveWithLookahead's main-2 order `SpareInstantSwlOn`) marked every
instant cast spare: "held, it keeps every option". A Light Up the Stage card whose window closes at this cleanup
(`m_is_staged && m_staged_expiry <= TurnSeq`) keeps nothing: it is exiled. At seq 43 `{Bolt face}` and `{<pass>}` read
identically on all 8 worlds; the spare bit put the pass first in main 1, and main 2's SWL order did the same
(`no win v=300 spells[Lightning Bolt]` vs `no win v=0 <pass> <= chosen`). Both Bolts expired.
Fix: `nck::HoldsExpiringStagedSpell(root, name)`; InstantCastMask drops the spare bit of a cast whose name the root hand
holds an expiring staged (non-land) copy of (by name: an action's hand index is the enumeration's). Built on the
cherry-picked s11fix-burn commit (787a5fb771), whose item 4 is the LAND twin. ORDER among exact ties only; nothing removed.
Expected: seq 43 main 1 plays `{Lightning Bolt}` (candidate order; the tie no longer favours the pass), or main 2 casts it.
Unit test: test_s11fix_sb.cpp "item A". Commit b8a4da54e4 (as amended).
Repro (combined build): S11__MBurn__Cyclone__01 stop_after_round 4, MTG_NCK_TRACE=1: A's r4 casts a Lightning Bolt; no
`ex=['Lightning Bolt','Lightning Bolt']` at the end of r4. Same check S11__Cyclone__MBurn__01 r4 (B casts the staged Bolt).

## Item B (S11__MBurn__Cyclone__00 seq 51): the phantom T4 from the in-search defender -- FIXED

Mechanism, confirmed from the set11 data without a replay: the real block at that combat logged
`[duel-block] ... round=4 cands=2 chosen=1 rule=0 ... plan=Curator of Mysteries (opp)>Monastery Swiftspear`: on that very
board `ctrlblock::RulePlan` declares NO block (rule=0 is candidate 0, the empty declaration), while the real defender
(SearchBlocks over DefenderLeaf, which prices the attacker's hand burn: MTG_DUEL_LEAF_BURN) blocks. Burn's own search
models the defender with the same RulePlan (Blocking.cpp DeclareBlocks, non-real branch, DefenderPolicy Rule; the duel
side's state is stamped Rule in DuelChannel), so in every world the 3-damaged Curator stayed home: the trade fails the
rule's value test (a 4-mana 4/4 for a 1-drop) and the chump step 4 / SurviveReassign fire only while ON-BOARD damage is
lethal (3 < 4). Main 2's Chain then finished Cyclone: `win T4` x8. With the Chain cast precombat (Cyclone at 1) the rule
chumps: `no win`, as recorded. So it is the defender model, not the forecast.
Fix: `ctrlblock::AttackerBurnReach(s, atk)`: the active attacker's castable face burn after combat (instants/sorceries
with `damage` and Any/Player targeting, cheapest first within its untapped lands; Fireblast free on two Mountains; a
spectacle cost once the defender has lost life). DeclareBlocks' in-search branch installs it (`RuleReachScope`) and
RulePlan's step 4 and SurviveReassign test lethal against `life - reach`. Only in a duel side's searched state
(`duel_hex_search`) and only for an active-player attacker; the real block (SearchBlocks / the block hook), the rule
candidate inside SearchBlocks, and goldfish play are unchanged. It is the opponent's block MODEL (never our own
decision), so not a greedy pick. Scope note for s11fix-lethal: no overlap (they own the forecast side's attack in the
mirror state, LaCombatMirror / DuelHold; this is Blocking.cpp's rule for OUR attack). In the mirror the same rule now also
counts the forecast attacker's (sampled) hand burn when it is the active player: consistent, and only more blocking.
Expected: seq 51 no longer reads `win T4` for `{Mountain + Searing Blaze}`; Blaze + Chain on Curator (or another line)
leads. Unit test: test_s11fix_sb.cpp "item B" (reach arithmetic). Commit 10f6fd5ce7.
Repro: S11__MBurn__Cyclone__00 stop_after_round 4, MTG_NCK_TRACE=1: A's r4 vote has no `win T4 v=100 {Mountain + Searing
Blaze ...}` row on all 8 worlds.

## Item 4 (S11__Stompy__MBurn__01 seq 46): idle with 7 mana -- REPORT (not covered by the idle yield)

The vote: `cand 0 {Call of the Wild}` T5 T7 T5 T7 **nw** T7 T6 T5 (7/8; world 4 re-scored at a larger budget, still nw)
vs `cand 1 {<pass>}` 8/8 -> pass. MTG_NCK_IDLE_YIELDS (ON on the base) does NOT cover it, twice over: (1) it fires only
when the play wins EXACTLY as many worlds as the pass (7 != 8); (2) in MAIN 1 only LAND-ONLY plays qualify (USER X-1;
Call is a cast). This IS main 1 (Stompy had no land in hand; the main-1 vote decided the turn and main 2 then cast
nothing). MTG_NCK_ADAPT_SUSPECT (OFF) would not fire either (it needs an equal-wins rival). World 4: its own full search
(36 opts) found the pass `win T7`; the Call-restricted search found no win at d4 + rollout: one world's search result,
not a stated reason (nothing in Call costs the Tutor at the end step: 3 mana stay up). What would cover it is the
USER's 12-31 night "try additional futures to corroborate or refute" for a one-world margin -- an escalation trigger
"the pass leads a play by exactly ONE world" (ADAPT_SUSPECT's trigger widened from 0 to 1). Not built: it is the same
USER-owned design question as s11fix-vote item 2/3b (lambda / escalation). Question below.

## Item C (S11__Cyclone__MBurn__01 seq 62/64): Searing Blaze without landfall in Cyclone's after-blockers window -- NOT covered by NOWMODE; diagnosis

MTG_SPARE_INSTANT_NOWMODE (cherry-picked) reads only `nck::InstantCastMask`, i.e. the spare-instant ORDER among exact
ties at OUR main-phase roots (vote cost bit, FSLineWin, SWL). The window cast is a different decision: the responder's
menu (`opresp::PairedBurnOptions`, OpponentResponses.cpp) offers the 1+1 Blaze at AfterBlockers, and the exchange scores
it with `FovForecast` keys. Its keys `8/0/16/0/27 -> 11/6/16/0/30` say the 1+1 now turned 3 of 8 determinisations into
Cyclone losses inside the window's forecast (outcome 8 -> 11, won 0 -> 6), and holding it won NONE: the pass branch never
realised the 3+3 landfall Blaze on Burn's own next turn. That ply is played by Burn's forecast copy at the window PRICE
(`FovForecastMs`: min(model 20, PlayBudgetMs / (fc_n x 2 x fov_turns)) virtual ms per decision, ~1-3 ms here), so the
"later" use of a held card is scored by a starved copy while the "now" use is scored exactly. Same mechanism as item 2
(below). Not fixed here (see item 2 for the shape both need). Also a Cyclone-side misplay (Remand on a spell better
recast): the s11fix-cyc / duel-counter-hold-value area, not mine.

## Item 3 (S11__MBurn__Stompy__01 seq 38): Vaultborn Tyrant does not block Incinerator -- diagnosis in progress

`[duel-block] round=4 cands=2 chosen=0 rule=1 tier=2 clock=-3`: SearchBlocks scored no-block (tier 2, I win the race in 3)
over the rule's block. If the probe's combat made Vaultborn's token copy, the block keeps the same 6/6 attacker and
removes Burn's only creature (clock2 = 1000 vs 2), so it would win the comparison: the score says the probe did NOT see
the token (or saw it without its +3/draw: in Burn's state the enter-watcher presence gate
`deck_has_creature_enter_watcher` is stamped from Burn's list + the other side's CrossSideCard cards only, so a projected
Vaultborn token's gain/draw cannot fire there -- that alone would not flip the race key, the missing token would). Code
read: OnCreatureDies runs for projections (SweepZeroToughnessSba / the SBA loops call it, then FireSbaProjectionDies);
the exact site that drops the token in the probe is not yet located. Added print-only `MTG_DUEL_BLOCK_TRACE=1`
(SearchBlocks: each declaration's leaf and the defender's creatures after the probe) for the combined build.
Repro: S11__MBurn__Stompy__01 stop_after_round 4, MTG_DUEL_BLOCK_TRACE=1: the r4 `[block-trace]` cand=1 line lists the
defender's creatures; `Vaultborn Tyrant(tok)` absent = the probe drops the dies trigger.

## Item 2 (S11__MBurn__Stompy__00 seq 39): end-step Fireblast at the Archdruid, two tapped Mountains -- lever added, DEFAULT OFF

Window keys (r3, Stompy's end step): pass `8/0/13/10/-2974/-94/129` vs "Fireblast (sacrificing two Mountains) ->
Elvish Archdruid" `8/0/15/-55/4021/17/43`: same outcome/won, the shot won on leaf tier alone. The 'wait' branch is
credited only if Burn's forecast copy re-finds the Archdruid kill on its own turn at the window's decision price
(FovForecastMs; the same starved-copy mechanism as item C). Nothing the opponent can do changes between its end step and
our main phase, and waiting lets Burn TAP both Mountains first and sacrifice them tapped (+RR), draw, and keep the face
shot open, so the end-step shot is dominated -- except where this turn's state makes it lethal only now (damage marked,
or a negative until-EOT toughness; both clear at cleanup).
Fix: `MTG_DUEL_EOT_SACBURN_DEFER` (OpponentResponses.cpp BurnOptions): in the EndStep window, the land-sacrifice-only way
(`!w.mana`) aimed at a creature with no damage and temp toughness >= 0 is not offered. Not human menus. DEFAULT OFF: not
strictly sound (an opponent permanent with an upkeep trigger that punishes us before our main is not excluded; the engine
has no generic "has an upkeep trigger" read), so it needs an A/B and the USER. Unit test (unrun, syntax only):
test_s11fix_sb.cpp "item 2". **Confirmed by R2** (MTG_FOV_DUMP, build/scratch/s11fix-sb/R2/err.txt lines 520-556): every forecast ply ran at
`x_ms=12 y_ms=12`. In the PASS branch Burn's own-turn copy (y1) spent its turn deploying Lavamancer + a second Swiftspear
and never Fireblasted the Archdruid (Stompy's x1 still holds it, and adds a second one); in the Fireblast branch Burn's y1
has NO land (both Mountains gone, no land drawn) and a dead hand. The window preferred the shot on leaf tier because the
wait branch's copy, at 12 ms a decision, did not re-find the kill -- the dominance the lever encodes.
Repro (combined build): S11__MBurn__Stompy__00 stop_after_round 3: B's r3 EndStep `[duel-resp]` menu offers
"Fireblast (sacrificing two Mountains) -> Elvish Archdruid" and picks it; with MTG_DUEL_EOT_SACBURN_DEFER=1 the menu has
no such option.

## Item 1 (S11__Stompy__MBurn__00 seq 45): Terastodon left Burn's two Mountains -- R1 replay read (no code change)

R1 = the game to round 3, MTG_NCK_TRACE MTG_DUEL_TERA_TRACE MTG_FSW_TRACE(T3) MTG_DUEL_LA_TRACE(K=0) MTG_DUEL_FC_TRACE, on
mtg-int13j (build/scratch/s11fix-sb/R1/err.txt; A's r3 search = lines 971009-972491).
- **(a) vote key: no merge, no menu prune.** `[nc-k] T3 K=8 agree0=8 proposed=1 cands=1`: all 8 worlds proposed the
  one unnamed index form `{land=Forest + 0:Natural Order #sft28 #tut1}` (depth 2, win 4; worlds 6/7 also win 4), so there
  was nothing to merge; the named Terastodon pins are keyed through `>tutor_target` anyway. The Terastodon menu DID hold
  the land kill: every `[tera] T3` line reads `PRUNED opp: Mountain(t)x2 verdict: 0` (0 = searched; TeraMenuPrune's
  fast_land_margin at opp_lands <= 3), menu 3-5 entries. But no lookahead board in A's traced r3 search ever held a 3/3
  Elephant (0 of the segment's `[la-trace]` boards; 1260 Elephant boards elsewhere in the game), i.e. the land-kill line
  was never played into the forecast in the traced evaluations: it was outranked before the lookahead (FSW pass 1 d1:
  29 options, no win; pass 2 d2 kept 4) -- a budget-ordering outcome, not a dropped option. The W3-LDF land
  counterfactual (RemovalCounterfactual, re-plays the forecast without the removed lands) exists for exactly this line and
  was never asked for.
- **(b) the forecast is not understated in aggregate.** Stompy's 8 samples of Burn's r4/r5 (seed ..150110368992): r4
  burn 4-8 plus Swiftspear (sample 0 = the dev line's `burn=5`), Chandra's Incinerator cast in samples 0, 2, 3. The real
  r4 (Fireblast 4 + Skewer 3 + a {R} Incinerator) is inside that range. What no sample reached is the real two-turn total:
  r4 7 + r5 topdecked-Mountain landfall Blaze 3 = 10 = Stompy's life. Applied burn per sample over the two forecast turns
  was 5-9 (`[la-trace] fc_k=1 burn=5 ... k=0 T3 exit us=5 them=12`), so in every world Stompy survives at 1-5 and its
  r4/r5 swing wins: the plain line reads win T4 (T5 in the two Incinerator worlds) in all 8 worlds.
- **(c) win turn vs win %.** The vote never ran (agreement shortcut), and within every world both lines win, so win %
  cannot separate them on this sample: the plain line wins on turn (T4 < T5). The land-kill line's real value is
  robustness against the tail the 8 samples missed (Burn finding >= 10 over two turns); with no Mountains Burn's whole
  hand is dead until it draws lands. To see it the search needs (i) the land-kill line evaluated through the lookahead
  (the LDF counterfactual) and (ii) more futures when the faster line's margin is thin (Stompy at 1-5 after the forecast
  in 6 of 8 worlds). (ii) is the USER's "forecasting more futures when the decision is not obvious" idea -- see USER
  question 5. Not in s11fix-lethal's area (no lethal-attack or islandwalk under-statement here).

## Item 5 (S11__Stompy__MBurn__00 seq 36): "Burn's forecast does not see Stompy's NO turn" -- inaccurate; the real gap

Burn's r3 forecast of Stompy (seed ..417384702150, lines 790409-971008): Natural Order is in 5 of 8 sampled hands (0, 2,
3, 5, 7) and is CAST in 7 of the 8 samples' runs -- but on Stompy's FIRST forecast turn (r3, the turn that mattered) only
in sample 5, and never with an attack that turn. The forecast copy develops on r3 (Archdruid / elves) and casts NO on r4,
killing Burn on r4-r5 in most samples. The real r3 line needed Worldly Tutor cast at BURN'S END STEP (Hoof to the top,
drawn r3) plus Terastodon in hand. In the samples that hold Worldly Tutor (2, 6) the copy casts it in its own main phase
(sample 2 r3, sample 6 r4), a full turn slower than the end-step use. Gap (code read): a forecast game is `PlayForecast` -> `GameEngine::RunDuelTurn` per Y turn (DuelRunner.cpp ~4437,
~4582) with X passive; nothing in it calls `RunDeferredOpponentEndStep`, so Y's instant-speed plays in X's end step
(Worldly Tutor to the top, then drawn) are never made -- neither before Y's first forecast turn nor between forecast
turns. The real duel does run them (DuelSplit.inc ~2917 `TakeDeferredOpponentEndSteps`). Not fixed: it is the forecast's pre-turn window, shared code; recorded for the forecast owner. Consequence for
seq 36: the Fyndhorn kill (the only NO sacrifice) is worth most in exactly the samples the forecast under-plays.

## USER-owned levers (unchanged) and open USER questions (defaults taken)

- MTG_NCK_MAIN2 (OFF): relevant to items 4 and A -- main 2 is decided on sample 0 alone when main 1 idles.
- MTG_DUEL_LEAF_CLOCK_HORIZON (0): touches item 3's block score (clock -3) only marginally.
1. Item 4: widen the idle yield / escalation to a one-world margin (7 vs 8 worlds)? [not changed]
2. Item 2: MTG_DUEL_EOT_SACBURN_DEFER default ON after an A/B? [OFF; recommend ON]
3. Item C: a lossy restriction (landfall spell in an opponent's-turn window without landfall, unless lethal or it
   kills its target)? [not built; would be OFF]
4. MTG_DUEL_RULE_BLOCK_REACH default ON acceptable? [ON, as a correctness fix of the notional defender]
5. Item 1: escalate K (more futures) when the faster line's margin is thin in most worlds, or evaluate a land-denial
   Terastodon line through the LDF counterfactual ahead of the budget cut? [not built]
6. Item 5: play Y's end-step instants (RunDeferredOpponentEndStep) inside forecast games? A shared-forecast play change
   with a CPU cost. [not built; for the forecast owner]
