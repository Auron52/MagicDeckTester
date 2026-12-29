# s8fix-cycee: Unpredictable Cyclone's side of the set8 Cyclone-EE review

Agent: s8fix-cycee, 2026-12-29. Branch `wip/s8fix-cycee` off `origin/wip/s8fix-cyc` 04eef67c3 (s8fix-cyc's dig-loop
no-greedy fix, honest-twin dedup and Ponder record), which is off `wip/ctl-int12` f8d8f09d1 (the set8 binary).
Inference only: no build, no unit-test run. Every changed translation unit passed `g++ -fsyntax-only` with the ctl-int11
compile flags (`build/scratch/s8fix-cycee/syn.py`). Review: `logs/duel/set8-review/Cyclone-EE.md`.

| item | verdict | change | kind / default |
|---|---|---|---|
| 1 LTP fetched Emrakul on 4 lands | the USER's LTP rule admitted Emrakul ALONE; the land was never a candidate (no greedy: a provider restriction) | `MTG_CYCLONE_LTP_LAND` widens the admitted set | play change (a prune widened, nothing removed), DEFAULT ON |
| 2 known Ulamog bottomed in an end-step walk | not the target menu: the off-turn walk runs in the responder's own state, which refuses a hit whose cast trigger acts on the other side | log names the reason; fix designed (Gap C) | not fixed: needs a two-state follow-up (design doc) |
| 3 end-step walk not logged | `CycleResolveOwn` never emitted the walk | REVEAL from the response path | log only |
| 4 Cyclone resolved, no cycle | the executed line IS the voted line; "win T6" is the extra turn Emrakul grants at EE's END STEP (the round counter does not advance), not a same-turn kill | none (design doc Gap D, with the replay evidence) | not fixed: needs Gap B's forecast-with-our-addition (and Gap C); a tie-break is possible but touches FSLine keys |

---

## Item 1. Long-Term Plans fetched Emrakul while the fifth land was the only missing piece

**Cases.** S8__Cyclone__EE__02 seq 57-60 (A, r5, EE's end step: the W3-EOT own-instant window) and S8__EE__Cyclone__02
seq 50-51 (B, r5 main 1). Both: Unpredictable Cyclone in hand, 4 lands after the drop, no land left in hand.

**Mechanism (source; no replay needed).** Both routes take the target list from `RankedTutorCandidates` ->
`CycloneProvider::TutorCandidates` -> `CycloneLtpTargets` (DecisionProviders.cpp), the USER's LTP rule
(`MTG_CYCLONE_LTP_RULE`, ON): a missing Cyclone, else Emrakul when there is no other way to top one, Street Wraith when
nothing else is missing, and the duel Deluge. A land is never on that list. So:
- main 1 (EE__Cyclone__02): the tutor index axis (`TutorAxisResolveMode`) sized ONE name, so no tutor variant existed;
  the search did weigh "cast LTP" against holding it (the vote shows `Long-Term Plans` vs `<pass>`), but every LTP line
  fetched Emrakul. Not a greedy pick (a provider restriction, searched over what it admits), but a restriction that
  removed the only line that mattered;
- end step (Cyclone__EE__02): `CastOwnInstantPay`'s `OwnerChoose` over the same list had n = 1, so it returned 0 without
  a record (`OwnerChoose` asks no chooser below two candidates), hence no search record for the target.

**Fix (9f9acdd5c).** `MTG_CYCLONE_LTP_LAND` (DEFAULT ON, `=0` = the old set): when a Cyclone is held, none is on the
battlefield, and its {3}{R}{R} is out of reach by our next turn (lands on the battlefield + the lands in hand that this
turn's open drops (own turn only) and next turn's drop can play + Seething Song's net 2 < 5), every non-fetch land name
is APPENDED to the admitted names, in the fetch rank (`CycloneFetchTier`: the blue-red untapped land first, an
enters-tapped one last). Rank 0 is unchanged; nothing is removed, so it widens the USER's prune only. Cost: one tutor
variant per extra land name, only in that state.
**Seqs that should move:** S8__Cyclone__EE__02 seq 57-60 and S8__EE__Cyclone__02 seq 50-51 (the search can now pick a
land; whether it does is its call).
**Unit test:** `test_cyclone_phase5.cpp` "Cyclone s8fix-cycee: Long-Term Plans admits a land ..." (4 lands: Emrakul then
Steam Vents / Mountain / Island; 5 lands, a Song held, a land drop still fillable, a Cyclone out: no land).
**Repro:** S8__Cyclone__EE__02 (A seed 10310023, gi 9722) r5 EE end step: the LTP `[duel-resp] resolution choice` now has
n > 1 and is printed; S8__EE__Cyclone__02 (B = Cyclone, seed 10310023, gi 9722) r5 main 1: the root list shows LTP tutor variants.

## Item 2. A known Ulamog, the Infinite Gyre bottomed in an end-step walk (S8__Cyclone__EE__00 seq 96)

**What happened.** The Curator cycle at EE's r7 end step walked straight into the known Ulamog (library 42 -> 40 over
the three cycles = Curator + Emrakul cast; the hand lost the three cyclers and drew nothing: the draws were replaced).
Ulamog went to the bottom unseen.

**Not the target menu (the reviewer's guess).** cards.json and the code agree: the cast trigger targets "every
permanent, either side" (`CastTriggerTargetClasses`), with the opponent's permanents ordered first
(`DuelBase::CastTriggerTargetOrder`), and `CycloneProvider::FreeCastTakeDominated` proves the take dominant when enough
opposing targets exist. On Cyclone's own turn this all works.

**The cause.** The off-turn walk runs inside the cycle option's `pay`, in the RESPONDER's own state
(`opresp::CycleResolveOwn`), applied after EE's turn. That state cannot reach the active side's permanents (and its
projections of them predate the Wave cast that turn), so `FreeCastUnsupported` refuses both Ulamogs and the hit is
declined to the bottom, with no `OwnerChoose` (hence no record): the stated gap "NOT OFFERED YET" in
OpponentResponses.h.

**Not fixed: not contained.** It needs the destroy to reach X's state inside the window (a follow-up object whose
`resolve` acts on X and whose `pay` free-casts the hit in Y's state). `Option::on_resolve_push` is that mechanism, but
no option uses it today, and building its first user blind (no build, no tests) is not narrow. The route is written up
as `docs/design/duel-own-turn-search-gaps-eot-and-added-permanents.md` Gap C. Item 3's log now names the reason on every
such decline.

## Item 3. The end-step walk wrote nothing to the trace

**Fix (f875dd15f, log only).** `CycleResolveOwn` emits the walk as a REVEAL through `EmitCycloneWalk` (the executor's own
record) when a reveal logger is live: the real path's Y off-phase RESPONSE log (DuelRunner `ApplyResponses`), which
folds into no digest; paused reconstructions emit nothing (the Curator scry reveal in the same body has the same
exposure). A found hit that is not cast names why: "not castable", "not offered in a response window ...", "declined",
or "the free cast failed". `EmitCycloneWalk` gained a defaulted reason argument, so goldfish reveal text is unchanged.
**Repro:** S8__Cyclone__EE__00 (A seed 10310021, gi 9720) seq 96: a RESPONSE REVEAL "Unpredictable Cyclone (cycled Curator
of Mysteries: exile until creature)" with Ulamog "found, not cast (not offered in a response window ...)", then the two
Wraith walks with "cast (free)". No digest moves.

## Item 4. Cyclone resolved and nothing cycled that turn (S8__Cyclone__EE__00 seq 83-86)

**Verdict: no gap between the vote and execution.** Two replays of the set8 binary (`build/scratch/s8fix-cycee/r1`:
`MTG_NCK_TRACE/FD_TRACE/BLIND_TRACE`; `r2`: `MTG_FS_ROOT_DUMP=6 MTG_FS_ROOT_DUMP_SIM=1`, both stop after round 6)
reproduced set8 through r6 A (same duel-turn lives, same vote table).
- The executor played the voted plan: `[fd] T6 line win=6 ... phase pre=1 land=Mountain + Unpredictable Cyclone`, `POP
  committed (left 0)`. No breakpoint re-solve fired. Main 2 is not played, because Cyclone is not a second-main deck, so
  `TakeTurn(pre=0)` enters and returns. The s8fix-cyc dig-loop change is not involved: this plan was committed, and
  the loop runs only on the uncommitted path.
- The win the vote credited needs no cycle in A's turn. Each `tail win=6` for the plain Cyclone plan comes from
  `FSLineTail` with no rollout. The BoundaryFan's H3 reaction digits cycle Curator and the Wraiths at EE's end step
  (the same `OwnActionOptions` menu as the real window), and Emrakul's extra turn follows EE's turn. That turn
  keeps `turn_number` 6 (USER: extra turns do not count) and gets its depth back (`DepthAcrossTurn`), so its Emrakul
  attack is a searched kill scored "T6".
- That is exactly what the executor did at r7 B's end step (seq 96, Emrakul cast, "takes an extra turn"). It failed
  because EE cast Parallax Wave in its r7 turn and exiled Emrakul. The forecast cannot answer a permanent we add
  (Gap B). The Curator walk also bottomed the Ulamog that could have destroyed the Wave (item 2, Gap C).

**What this does expose (design doc Gap D).** "Cycle now, kill in the extra turn before EE acts" and "cycle at EE's end
step, kill after EE's turn" tie on the win-turn key. Iterative deepening stops at d1 on a current-round win. The
cycle-now seeds (`Unpredictable Cyclone + Street Wraith[keep]`) were scored in every root, and all 84 tails read `win=16`.
Curator's {U} seed is never offered on this board: the USER cycler rule's `curator_spare` keeps the free cycler
unless the spare mana also covers Brainsurge. Why the Wraith-first chain scored no win is NOT established. Candidates:
the T6 cutoff, the chain after the first walk, the 3-to-1 life Wraith. The next step is one replay with
`MTG_FSW_PATH=1 MTG_FSW_LINE=1`. I had two of the four replays left and did not spend them, so this is open.

**Not fixed.** The honest separation is Gap B extended to permanents added at the opponent's end step, plus Gap C. A
tie-break preferring a kill before any opponent turn is the contained alternative. It is ORDER among equals, but it
sits on the FSLine tie keys every deck reads, so it needs a held-out duel A/B before adoption. Recorded in
`docs/design/duel-own-turn-search-gaps-eot-and-added-permanents.md` Gap D.
**Repro:** S8__Cyclone__EE__00 (A seed 10310021, B 10300021, gi 9720), `MTG_DUEL_STOP_AFTER_ROUND=6`; r2's
`[fs-root] tail win=6 ... land=Mountain: Unpredictable Cyclone` with no `[fs-sim]` between it and its `scan` line.


## Files

- `src/ai/DecisionProviders.cpp`: `CycloneLtpLandOn`, `CycloneLtpTargets`' land clause (item 1).
- `src/ai/duel/OpponentResponses.cpp`: `CycleResolveOwn` walk REVEAL (items 2-3).
- `src/core/SpellEffects.h`: `EmitCycloneWalk`'s reason argument (item 3).
- `test/unit/test_cyclone_phase5.cpp` (item 1).
- `docs/design/duel-own-turn-search-gaps-eot-and-added-permanents.md`: Gap C (item 2), Gap D (item 4).
