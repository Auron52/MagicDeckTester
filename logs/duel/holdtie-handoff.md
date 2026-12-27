# Duel hold-tie fix (X-3b game 1, Cyclone__EE__00) -- working notes / handoff

Branch `wip/duel-holdtie` (base origin/wip/ctl-int9 5ee326efe). Worktree `.claude/worktrees/duel-holdtie`.
Scratch: `build/scratch/duel-holdtie/`.

## Done
- b272d4f5d: the forecast's removal of OUR permanents reaches the lookahead (`ForecastHit`, DuelChannel.h).
  Recorder (DuelRunner.cpp CastRecorder/RecMark) reads hits with the real channel's Diff at every mark; the combat mark's
  baseline is the damage probe (combat deaths are not hits). Hook (DuelChannel.cpp LookaheadOpponentCombatImpl
  `apply_hits`) applies pre-combat hits after burn, post-combat hits before the end view / our end-step reactions;
  a countered event's hits are skipped (TurnReactions::struck_seq); an event whose only effect is a hit is not
  model-inert (DuelHold.cpp). Return hits undo a temporary linked exile. Apply's leave cases shared (ApplyOwnerLeave).
- Unit tests (test/unit/test_w3_hold.cpp, 3 new "HOLD-TIE FIX" cases); full mtg-test 5883/5883 pass (burst holdtie-fix).
- Binaries: base `build/scratch/duel-holdtie/base/mtg.bin` (5ee326efe src; stamp says dirty only because a reverted
  edit existed at stamp time), fix `build/scratch/duel-holdtie/fix/mtg.bin` (b272d4f5d, clean).

## Measurements so far
- Step 1 (base, 15-game sample, MTG_NCK_TRACE=1, `base/batch.err`, parser `ties.py`): 47 multi-candidate NC-K
  decisions, 27 exact ties at the pick; `<pass>` won an exact tie vs an acting line 2x, both Midrange Burn (pass vs
  Rift Bolt suspend: seeds 9510091 T3 in Cyclone__MBurn__00, 9510082 T3 in Merfolk__MBurn__01); acting line won a tie
  vs pass 5x. Plus game 1 itself (Cyclone T4 pass vs cycle Curator), the only W3-HOLD end-step-twin tie seen.
- Base game 1 (`g1_base`): B won r7 (regression reproduced on ctl-int9), units 10,449,672, same T4 tie.
- Goldfish identity base (`gf_base`, 4 decks x 8 games): digests Stompy 67e198fcaf4726c2, Cyclone 28f3676f77fcaa02,
  Merfolk fda7933e8dc568dc, MBurn 3ee5f8c7031df88f.

## Results (all lane runs DONE)
- Game 1 fix (`g1_fix`): T4 NC-K now picks cycle Curator (wt sum 37 vs pass 46; the pass line's end-step twin now
  sees EE's forecast Wave exiles), winner A r7 (base: B r7), units 15,193,636 vs 10,449,672 (different game: two
  Emrakul extra turns, Wave exiles Emrakul each time; Cyclone wins with Remand on Presence, EE at 1 life).
- 15-game sample fix vs base: ALL 15 digests identical (incl. the 5 identity games); summed units 40,537,771 ->
  40,642,940 (+0.26%); largest per-game move EE__MBurn__00 542,398 -> 710,518 (+31%), Cyclone__Stompy__00 -2%.
  14 [duel-dev] forecasts carry hit= (Terastodon / Sink into Stupor / burn on creatures / Wave).
  Exact ties remaining: Burn pass vs Rift Bolt suspend (Merfolk__MBurn__01 T3) only, as expected.
- Goldfish identical (4 decks x 8 games, same digests as gf_base).

## USER rulings quoted in the brief
- X-3b: "analyse every behaviour change for possible regression even if the result is the same".
- Direction endorsed: "the opponent's notional turn applies its known answers to our permanents".
