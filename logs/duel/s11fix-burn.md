# s11fix-burn: set11 Midrange Burn group (review round 11)

Branch `wip/s11fix-burn` off `origin/wip/ctl-int13j` (1488e2f33e; code d84df32520, int13j). Inference only: no build,
no unit-test run, no replay (the box sat at load ~41 on 24 cores under the set11 batch). Every changed translation unit
passes `g++ -fsyntax-only` with ctl-int13j's flags (`logs/duel/s11fix-burn-syntax.sh`). Reviews read:
`logs/duel/set11-review/MBurn-Merfolk.md`, `EE-MBurn.md`. Card facts from `build/scratch/duel/set11/cards.json`.

Files: `src/ai/NcK.h` (all of items 1, 3, 4), `src/ai/AIEngine.cpp` (one line: the vote's spare keys now read
`nck::SpareInstantKeysOf(sp, &tv)`), `src/ai/LifeTwin.h` (item 4's twin-key mark), `src/ai/duel/OpponentResponses.{h,cpp}`
(item 2, duel-speed7's hunks verbatim), `test/unit/test_s11fix_burn.cpp` + `CMakeLists.txt`.

| flag | kind | default | item |
|---|---|---|---|
| `MTG_SPARE_INSTANT_NOWMODE` | correction of a tie order's premise (order among exact ties only) | ON | 1 |
| `MTG_DUEL_WINDOW_SACDRAW_SURPLUS` | LOSSY one-option window-menu prune (carried from wip/duel-speed7 59a313aed5) | OFF | 2 |
| `MTG_SPARE_MDFC_LAND_TIE` | order among exact ties only (spare-key relation) | ON | 3 |
| `MTG_EXPIRING_LAND_TIE` | order among exact ties only (spare-key relation + LifeTwin key) | ON | 4 |

All three ON flags are plain `EnvOn(..., true)` (not heurarm slots: no enum append, so the parent's fold of several
fix branches does not conflict in `HeuristicArm.h`).

## Item 1: Searing Blaze held past its landfall turn

**Mechanism.** The spare-instant order ("between exact ties, a plan that is the other's plan plus instant casts ranks
second: held, the instant keeps every option") has ONE input, `nck::InstantCastMask`, read at all three sites: the
vote's cost bit (`AIEngine.cpp` NC-K cost block, `MTG_NCK_SPARE_INSTANT_TIE`), FSLineWin's pass-root hold/tie
(`MTG_FS_SPARE_INSTANT_TIE`, via `SpareInstantKeysOf`) and SolveWithLookahead's root order (`MTG_SWL_SPARE_INSTANT_TIE`,
via `SpareInstantPlanOrder`). The mask marked every instant spare. Searing Blaze's 3+3 mode reads "a land entered under
your control this turn" (`params.landfall_damage`, resolved by `LandEnteredUnderControlThisTurn` on the caster), which
exists only on our own turn after a land; held, it is a 1+1 card.
- S11__MBurn__Merfolk__00 seq 32 (r3 main 2): SWL rows `win T5 v=400 spells[Searing Blaze, Skewer]` x2,
  `win T5 v=300 spells[Skewer]` <= chosen. `{Skewer}` is `{Blaze, Skewer}` minus the instant, so it took the tie.
- seq 47 (r4 main 1 vote, `[nc-k] ... pick=2 landtie=1`): cands 0/3/4 `{Mountain + Blaze@x}` and cand 2 `{Mountain}`
  read the same 8 values; the spare bit put the Blaze candidates behind land-only (pick=2). seq 48 (main 2): SWL chose
  `<pass>` over `v=300 spells[Searing Blaze, Price of Progress]`, the same order.

**Fix.** `InstantCastMask(p, root)` no longer marks an instant spare when its resolution reads the land-entry condition
(`nck::ReadsLandEntryThisTurn`: `landfall_damage > 0 || cast_lifegain_landfall > 0`, i.e. Searing Blaze and Rest for
the Weary; per-card params, no names) AND its landfall mode is live at the cast (`nck::LandfallModeLiveAt`): the root
already has a land entered for the active player (`LandEnteredForThisTurn`, the SpellEffects body copied so NcK.h stays
off SpellEffects.h), or the plan drops a land (decided drop, undecided heuristic drop, or a `PlayLand` action before the
cast). With no land in view (a deferred drop, nothing entered) Blaze stays spare: held, it can wait for the land.
The cast then takes no spare bit; the tie falls to the next key exactly as before the tiefix (plan.value in SWL, the
candidate order in the vote). Nothing is removed. Sound as a correction: the rule's own premise is false for these.

**Expected on the set11 seqs** (to be confirmed on the combined build):
- seq 32: SWL picks `spells[Searing Blaze, Skewer]` (plan.value 400 > 300).
- seq 47: the Blaze candidates lose the spare bit; cand 0 `{Mountain + Searing Blaze@700042}` should beat cand 2 on
  candidate order (unless another cost bit separates them; none was visible). seq 48 (if main 1 still passes):
  SWL picks `spells[Searing Blaze, Price of Progress]` (v=300) over `<pass>`.
- The r3 vote itself (land-only `T5 x8` beat the Blaze line on win turns) is the OPEN land-only/main-2 fusion
  (s9fix-vote2 item 5), not this fix.

**USER item-10 Searing Blaze ruling** ("It's a different story if casting Searing Blaze, though. There we need a target
and may take advantage of a poor target to get the face damage through."): already respected. The must-kill list
(`MTG_DUEL_MBURN_MUSTKILL`, prunes-deck item 10) does not touch Searing Blaze (Multi targeting), and this fix touches no
target choice. The set11 games show Blaze on a poor target for the face damage (seq 64-66, S11__EE__MBurn__00 seq 50's
self-target for prowess) as correct.

## Item 2: Fiery Islet sacrificed at the end step while short of lands

**Mechanism.** `OwnActionOptions` (e) offers a Horizon land's draw at the end-step window of the other side's turn for
every untapped `IsSacDrawLand` (any land with `sacrifice_draw_cost`: Fiery Islet, Waterlogged Grove). The window then
scores pass vs draw on fov_k forecasts and takes the better `FovScore`. The draw wins on the leaf: `DefenderLeaf`'s burn
term (`t_leaf_burn`) is `def_rate x hand.size()`, a HAND COUNT with no mana check, so a drawn card adds clock while the
land it cost subtracts nothing.
- S11__Merfolk__MBurn__01 seq 60: keys `8/0/8/19/-8000/-123/-7 -> 8/0/8/20/-8000/-120/4` (clock 19 -> 20), 2 lands -> 1
  holding Chandra x2 + PoP.
- S11__MBurn__Merfolk__01 seq 58: `1/0/8/8/... -> 1/0/8/10/...`, 2 -> 1 with Chandra x2; seq 44: 3 -> 2, empty hand.

**Fix.** Carried wip/duel-speed7 59a313aed5's two OpponentResponses hunks VERBATIM (`opresp::SacDrawLandSurplus`,
`SacDrawSurplusOn`, `MTG_DUEL_WINDOW_SACDRAW_SURPLUS`): an ENGINE responder is offered the end-step draw only when lands
after the sacrifice >= max(2, highest MV among nonland hand cards). It is already generic (`IsSacDrawLand`), so it covers
Fiery Islet with no change. **Overlap:** identical hunks to duel-speed7's; when both branches are folded, take one copy
(cherry-picking the second may report the hunks as already applied). The unit test here only adds Islet-shaped cases.

**Sound or lossy: LOSSY, so DEFAULT OFF.** Counterexample on the side's own information: the opponent at 3, Burn on 2
lands with two Chandras; sacrificing the Islet to dig for one of Burn's one-mana burn spells (Lightning Bolt,
Chain Lightning) wins at once with a hand that cannot win otherwise -- a non-clairvoyant player makes
that bet. Within the horizon the draw can be better, so "never better" does not hold. Effect on the set11 seqs if ON:
seq 58 and seq 60 are pruned (1 < 4); seq 44 is still offered (2 >= max(2, 0)).

**The sound fix would be in the leaf** (open, needs the USER): make `DefenderLeaf`'s hand-burn term mana-aware (cards
castable over the leaf's turns bounded by the lands we keep), so the window's own search prices the land. That moves
every user of the leaf (block search, Wave search, every window), so it is a valuation change needing its own A/B; it
is not done here.

## Item 3: Sink into Stupor played as its back-face land

**Mechanism.** S11__Merfolk__MBurn__01 seq 110 (r9, 4 lands, hand Sink + drawn Phantasmal Image): every world's
FSLineWin pass 2 (d2) scored `win T10 land=Sink into Stupor/back[rad]: Image->#15` first, then `.../back[no-rad]`, and
the in-horizon win ended the pass ("2 opts"); the plan that keeps Sink was never scored. All 8 worlds agreed, so no vote
ran. Not the punisher rule: `MTG_DUEL_BASICS_VS_PUNISHER` orders fetch / land-search targets only (USER 12-28: "not a
hard prune"), and there was no other land. It is an exact-tie order defect: the first-listed plan wins an equal win turn.

**Fix (`MTG_SPARE_MDFC_LAND_TIE`, DEFAULT ON).** `nck::LandYieldKeys` gives a plan that drops an MDFC's land face
(`land_face` set, the card's front is not a land, `params.mdfc_back_name` set) the "yield" key of the same plan with the
drop deferred (`WithLandDrop(p, "")`), when the land is surplus: lands we control >= max(2, highest MV among nonland
hand cards) (`MdfcLandSurplus`, the SacDrawLandSurplus rule). `SpareInstantKeysOf` appends these keys, so the existing
machinery orders them at all three sites: FSLineWin HOLDS the MDFC win and scores the deferred plan (pre-apply skip for
everything else), which takes an equal win turn; SWL and the vote order the same way. Argument: held, the card keeps its
spell face and its land face (it can be played as a land later); played, the spell is gone; the surplus test keeps the
order off when the land is needed. ORDER among exact ties only; a better win turn or any measured difference still
decides.

**Expected:** seq 110 plays no land and casts Image, keeping Sink (each world's pass now also scores
`land=: Phantasmal Image->#15`; if it also reads T10 it takes the tie). Price of Progress then counts 3 nonbasics, not 4.

## Item 4: Light Up the Stage-exiled Fiery Islet left to expire

**Mechanism.** S11__MBurn__EE__01 seq 52 (r5; the review's game id "MBurn__EE__00?" is __01). The staged Islet
(`m_is_staged`, `m_staged_expiry` = this turn) and the drawn Mountain: cands 3 `{Mountain}` and 4 `{Fiery Islet}` (and
2 `{<pass>}`, 1 `{Islet + Rift + Lavamancer}`) read T6 on the same 7 worlds; `landtie=1 pick=3`. Burn's provider land key
gives every land drop the same key (1), the cost key left 3 and 4 equal, and cand 3 won on candidate order (cand 1 had
the life-twin bit: its Mountain twin spent no life). The Islet expired.

**Fix (`MTG_EXPIRING_LAND_TIE`, DEFAULT ON).** Two parts.
- `LandYieldKeys`: a plan that drops a land from hand (not an expiring staged copy; `ExpiringLandDrop` mirrors
  PlayLandByName's staged-first pick) while a staged land expiring this turn (`ExpiringStagedLand`:
  `m_staged_expiry <= TurnSeq()`, not an impulse no-land copy) is in hand yields to the same plan dropping the expiring
  land (`WithLandDrop(p, <staged name>)`). Same three sites.
- `LifeTwin::SpellsKeyText` marks an expiring drop (`L1x`), so the hand drop is no longer the expiring drop's "cheaper
  twin" (the twin premise "the same plays on another mana base" ignores which land card stays in hand; here one of them
  vanishes). The USER's own-life ruling applies only "if nothing else changes for the worse"; losing a card does.
Sound as an exact-tie order: both drops made the same measured outcome this turn; the expiring one keeps the hand
land for later, the other loses the staged card. A deferred drop gets no swap key (main 2 may still play the staged land).

**Expected:** seq 52 plays the Islet (cand 4 `{Fiery Islet}` or cand 1 `{Islet + Rift + Lavamancer}`), keeping the
Mountain. Set10 S10__MBurn__EE__01 seq 88 is the same pattern.

## Repros for the combined build (one game each, stop at the round)

Copy the job from `build/scratch/duel/set11/manifest.json`, set `duel.stop_after_round`, run with
`MTG_NCK_TRACE=1` (and `MTG_LIFE_TWIN_TRACE=1` for item 4):

| job | stop round | side | expected |
|---|---|---|---|
| S11__MBurn__Merfolk__00 | 3 | A | main 2 casts Searing Blaze + Skewer (spectacle), not Skewer alone |
| S11__MBurn__Merfolk__00 | 4 | A | Searing Blaze (landfall) on a Mistbinder in main 1 or 2; not land + pass |
| S11__Merfolk__MBurn__01 | 9 | A | no land drop, Phantasmal Image cast, Sink into Stupor kept |
| S11__MBurn__EE__01 | 5 | A | the staged Fiery Islet is the drop; the Mountain stays in hand |
| S11__Merfolk__MBurn__01 | 5 | B | with `MTG_DUEL_WINDOW_SACDRAW_SURPLUS=1` only: no Fiery Islet sacrifice at A's end step (seq 60) |

Rounds before the stop round may diverge on the new build (items 1/3/4 are play changes); if a game diverges before its
round, the decision is checked on the first comparable state instead.

## USER questions (defaults taken)

1. **End-step Horizon-land draw guard (item 2):** lossy, default OFF (A/B + your agreement needed). Alternative sound
   route: make the leaf's hand-burn term mana-aware. Default taken: guard built OFF, leaf unchanged.
2. **MDFC land-face yield (item 3) and expiring-land yield (item 4)** are agent-proposed exact-tie orders, built
   DEFAULT ON like the tiefix orders (nothing removed). Say if you want either OFF until measured.
