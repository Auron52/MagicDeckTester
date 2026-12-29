# s7fix-v12: fixes for the int12d verification (2026-12-29)

Input: `logs/duel/set7-review/VERIFY-int12d.md`. Branch `wip/s7fix-v12`, based on `origin/wip/ctl-int12` (59a49fd40).
Data: `build/scratch/duel/int12_rep/{batch.err,trace/}` (the int12d build's replay of set7).

**Done by inference only.** There was no build, no unit-test run and no engine run. Each changed translation unit
passed `g++ -fsyntax-only` against the ctl-int11 build's include and flag set. The unit tests in
`test/unit/test_s7fix_v12.cpp`, registered in CMakeLists.txt, have **not been compiled or run**. The combined build
must run them, along with the repros below. No traced replay was run: `mtg.int12e` did not exist, and the brief
allowed at most one replay at a time.

Every new flag reads through `EnvOn`, defaults ON, and turns off with `=0` (the A/B control arm). Each is a correctness fix
or a widening of a prune, never a lossy lever.

| item | commit | kind | flag (default) |
|---|---|---|---|
| 1 Spreading Seas fizzle | 024a7dc58 | play change (rules bug) | none |
| 2 Hoof into 2x Force of Vigor | 4aae42349 | play change (model bug) | uses `MTG_DUEL_DEF_HAND_FOV` (ON, unchanged) |
| 3 Brainstorm stacks Street Wraith | 8296ca770 | play change: readiness bug + prune widened | `MTG_CYC_GOOFF_POOL` (ON), `MTG_CYC_PB_WALK_PLAN` (ON) |
| 4 Wave on own permanents on "lethal" turns | c02138403 | move order only (nothing removed) | `MTG_IDLE_BEFORE_NEG_WIN` (ON) |
| 5 no block on a prowess-pumped Swiftspear | 2dbf7bfb1 | play change (leaf bug) | `MTG_DUEL_LEAF_EOT_BASE` (ON) |
| 6 Cyclone Wraith-cycle / Tarn shuffle | (doc) | design note, no code | none |
| 7 EE T1 Wild Growth | none | USER decision | none |

## Item 1: Spreading Seas fizzled (Merfolk__EE__02 r6 seq 91)

**Mechanism.** `EffectHandler::EnterBattlefield` (src/core/EffectHandler.cpp) pushed the new permanent and at once ran
`SweepAurasAfterLandTypeChange`. For an Aura the attach happens later, in ResolveImpl's Aura branch
(`state.battlefield.back().aura_attached_to = ResolveEnchantTarget(...)`). The sweep therefore found the Seas with
`aura_attached_to == 0` and put it into the graveyard as an orphan (CR 704.5m). `FireOwnEtbTriggers` then fired on
whatever was now the last permanent, so there was no draw. The caller's `battlefield.back()` attach then hit the
opposing Parallax Wave projection, which ended up attached to the Forest. The trace confirms it: Wave #30
`attachedTo 17` at seq 92. The rollout twin (`apply_one`, TurnSolver.cpp) already sweeps after the attach.

**Fix.** EnterBattlefield skips the land-type sweep for `is_aura` permanents. The Aura path sweeps after the attach,
as it already did, so a Seas that turns a land into an Island still kills the Sprawls / Wild Growths on it.

**Unit test.** `test_s7fix_v12.cpp` item 1: Seas resolves onto a projected Forest carrying 2 Utopia Sprawls, with
Opalescence, Sterling Grove and a Wave last on the battlefield. Expected: the Seas is attached, a card is drawn, the
Sprawls are gone, and the Wave is not attached.

**Repro.** S7__Merfolk__EE__02 (gi 9712, seeds 10210013 / 10200013). At seq 91 the Seas resolves, Merfolk draws, and EE's Sprawls die. At seq 92 the Wave has no `attachedTo`.

## Item 2: Craterhoof "win T4" into two Force of Vigor (EE__Stompy__01 r4)

**Mechanism.** The defender-hand hook (`duelhook::g_defender_hand`, read by `dueldef::ApplyDefenderHandForce` under
`MTG_DUEL_DEF_HAND_FOV`) gets the other side's hand from `t_lookahead.forecast` → `DefenderHandForModel`. That function
returned a hand only when `Forecast::det_hand_on` was set, and `MakeForecast` (DuelRunner.cpp) asked `PlayForecast` to
record the dealt hand only when our deck has a hidden-hand reader (`hh`). Stompy has none, so the hook returned null on
every sample, and Force of Vigor was never modelled against EE's Hoof turn. I ruled out a per-call FS line memo as the
cause.

**Fix.** `Forecast::det_hand_dealt` (new). `MakeForecast` always passes `&fc` so the dealt hand is recorded. It then
clears `det_hand_on` / `det_hidden` when `!hh`, so the hidden-hand readers see exactly what they saw before.
`DefenderHandForModel` accepts `det_hand_dealt || det_hand_on`.

**Unit test.** Item 2: the hook through `duel::t_lookahead.forecast` with `det_hand_dealt` only, `det_hand_on` only,
and a turn mismatch.

**Repro.** S7__EE__Stompy__01 (gi 9701, seeds 10200002 / 10210002). In r4 the samples whose Stompy hand holds Force of
Vigor no longer read a T4 Hoof win.

**Not covered.** A Force of Vigor cast AFTER Hoof resolves, killing the enchantments so that Hoof's X shrinks, is still
unmodelled. That is design work.

## Item 3: Brainstorm put Street Wraith on top (MBurn__Cyclone__00 T4 seq 40-48)

**Mechanism.** `AIEngine::BlindChooseDrawSpell` was not broken. Its list was the resolution's ADMITTED put-backs
(`PutBackPickAt`, after the provider's `CantripPlanOf` → `CantripPlanFilter`), and that list held one candidate. Its
`count <= 1` return was silent, which is why 9 of 12 Cyclone put-backs looked like a chooser that never ran. Every
logged `count=2` came from plan admission. The list was one long because:
1. `CycloneGoOff` (DecisionProviders.cpp) computed this turn's mana from untapped sources only. After Seething Song
   with every land tapped it read `k = 1`, so it planned the go-off for next turn while the Cyclone was about to
   resolve.
2. No Eldrazi was held, so the SETUP plan did not exist. The fan was the JUNK pair alone, Street Wraith (top) + Toxic
   Deluge. The other Wraith's Cyclone walk then stopped on the put-back Wraith (seq 47-48).

**Fix.**
- `MTG_CYC_GOOFF_POOL` (ON): `avail_at(0)` adds `floating_mana.Total()`. That sum is the same whichever source paid a
  cost, so the executor and the rollout still agree. The total is added to `CantripOrderKey` (the rank cache).
- `MTG_CYC_PB_WALK_PLAN` (ON): when the go-off is this turn (`k == 0`, a cycle payable, no piece missing, a Cyclone
  available) and the JUNK pair holds a non-Eldrazi creature (the walk's stop), the best-scored put-back holding no
  creature is admitted as plan 2. This only widens the prune. JUNK and SETUP keep everything they admitted, and the
  fan stays at most 2, because SETUP's case never reaches this branch.
- `[blind-choose] ... count=N (one admitted put-back: nothing to choose)` is now printed under the blind trace.

**Unit tests.** Item 3a: readiness `k` with 5 floating red against 0, and the cache keys differ. Item 3b: Cyclone + 3 Islands,
hand {Wraith, Wraith, Deluge, Ponder, Myriad Landscape}. Expected: a fan of 2 (one with a creature, one without),
FanCap 2, and the reference enumeration agrees. Negatives: `k >= 1` gives a fan of 1, and a JUNK pair with no creature
gives a fan of 1.

**Repro.** S7__MBurn__Cyclone__00 (gi 9790, seeds 10210091 / 10200091), Cyclone side, T4 seq 40-48. Expect a
`[blind-choose]` with `count=2`, and the walk-safe put-back is picked: no Wraith above the walk.

## Item 4: Parallax Wave exiling our own permanents on "lethal" turns

**Mechanism.** `FSLineWin` ends a node at the first plan, in move order, that kills this turn. `MoveOrderLess` ranks
`wins_this_turn` first. Plans that look lethal under the line's horizon but carry a negative value (the Wave fading
out our own creatures) therefore sort ahead of every cast-nothing plan. The land-only baselines (`add_for_land_x` idle,
value 0) and the appended idle pass have `wins_this_turn = false`. `BackTierBehindIdlePass` handles only plans that a
provider opts into with `move_tier`.

**Fix.** `IdleBeforeNegativeWinner` (TurnSolver.cpp), called in FSLineWin right after `BackTierBehindIdlePass`. It
finds the first plan with `wins_this_turn && value < 0`. It moves the cast-nothing plans behind it (no actions, no
breakpoint actions, `value >= 0`, not a winner), keeping their order, to just before it, and remaps `bp_base`. It is
skipped under the lazy leaf and in human play. ORDER ONLY: no plan is removed, the idle pass is never removed, and a
true win is still searched. It is just no longer tried before "do nothing more".

**Unit test.** Item 4: reorder subcases, including the `bp_base` remap (through `IdleBeforeNegativeWinnerForTest`).

**Repros.** S7__EE__MBurn__00 (gi 9730, seeds 10200031 / 10210031) r6 seq 106, and S7__Merfolk__EE__02 (gi 9712) r7
seq 101. In both, EE's Wave no longer exiles its own permanents.

## Item 5: EE did not block a prowess-pumped Swiftspear (MBurn__EE__02 r3 seq 39-40)

**Mechanism.** `DefenderLeaf` (DuelChannel.cpp) raced future turns using the attacker's CURRENT power and toughness,
until-end-of-turn pumps included (prowess +1/+1 per spell, Hoof's +X/+X). A Swiftspear at 4/5 this turn therefore
raced as a 4-power clock every turn.

**Fix.** `MTG_DUEL_LEAF_EOT_BASE` (ON): the race uses `pw = max(0, pw_now - temp_power_bonus)` and
`tg = max(1, tg_now - temp_tough_bonus)`. Material (`my_mat`/`opp_mat`) keeps the current numbers, which is right for
this turn's board.

**Finding that contradicts VERIFY (unit-tested by arithmetic).** VERIFY says fix (a) alone flips the r3 block. It does
not. With base power 1, a 3/3 walls the Swiftspear forever. Without burn reach in the leaf, "no block" still reads
tier 2 (EE wins the race). With `MTG_DUEL_LEAF_BURN` on, the EOT fix is what makes the block win. Without the fix the
clocks tie and `board` keeps the 3/3. The flip needs both. Test item 5: a Swiftspear with +3/+3 temp against a 3/3,
blocked clock == 7; with `LeafBurn{250,0}` no-block < block; with no burn, block < no-block.

**Repro.** S7__MBurn__EE__02 (gi 9732, seeds 10210033 / 10200033) r3 seq 39-40. Unchanged on the default build; it
flips only with `MTG_DUEL_LEAF_BURN=1` as well. `MTG_DUEL_LEAF_BURN` stays OFF; it is the USER's A/B (below).

## Item 6: Cyclone end-step Wraith cycle and the Tarn shuffle (design note, no code)

Both are written up in `docs/design/duel-own-turn-search-gaps-eot-and-added-permanents.md` (two new sections).
- **Stompy__Cyclone__00 r5 seq 82** (gi 9750). At 4 life, Cyclone cycled a Wraith in the end-step window:
  `options=1 leaves=16`, keys `2/0/10/0/1988 -> 10/10/13/3/2000`. The window prices "pass" without next turn's
  "dig, then cycle onto the dug card". That is Gap A's missing crossing, seen from the window's side.
  - The line VERIFY names as better needed the NEXT draw to be Brainsurge. Cyclone could not know that, so it is a
    clairvoyant win, not a regression.
  - The structural part is fixed with Gap A's crossing digit, not separately.
- **Cyclone__Stompy__00 r2 seq 29-30.** The search does know the top it set up: `Library::KnownAt` survives the blind copy.
  - Brainstorm (seq 16) put Long-Term Plans on top and Ulamog second. LTP was drawn at r2, so Ulamog was the next draw,
    and the go-off was not reachable before r4.
  - Shuffling away an Ulamog that would have been drawn, and would have sat dead in hand, is defensible.
  - This is not a known-top modelling defect.

## Item 7: EE T1 Wild Growth (MBurn__EE__00 r1 seq 6): USER decision, nothing changed

The vote at `[nc-k] seed=10200031 T1 ... rescored=1 pick=0`:
```
cand 0 {land=Windswept Heath}                         wt: 8  7 6 nw 7  7  7  7
cand 1 {Heath + crack + Wild Growth@L:Temple Garden}  wt: nw 7 6 nw nw nw 6  6
cand 4 {Heath + crack + Wild Growth@L:Forest}         wt: nw 7 6 nw nw nw nw nw   (cands 5-15 the same shape)
```
**Deciding cells** are the no-win cells where cand 0 wins:
- cand 1 has 3 (worlds 0, 4, 5).
- cand 4, the Forest line, has 5 (worlds 0, 4, 5, 6, 7).

`RescoreTargets` (AIEngine.cpp, the `MTG_NCK_RESCORE_CELLS` cap, default 2) qualifies neither. The cells come from a fidelity mismatch: the holding line scored at `d2 ... win T7`, the crack lines at `d5 ... rollout ... no win`.

The options:
- **(a) widen `RescoreTargets`** so it takes every deciding cell of a candidate when they share one fidelity mismatch. The cost is bounded by `MTG_NCK_RESCORE_MULT` (4x a decision per cell).
  - The existing env knob gives a zero-code arm: `MTG_NCK_RESCORE_CELLS=5`.
  - **Caution:** at `CELLS=3` only cand 1 qualifies. That is the Temple Garden line, which pays shock life against Burn, the opposite of the basics-vs-burn ruling. `CELLS=5` is the arm that reaches the Forest line.
  - A 4x re-score can still read "no win" if the rollout fidelity, not the budget, is the cause.
- **(b) A/B `MTG_NCK_COMMON_FIDELITY`** (OFF; about 2.9x K-stage cost). It scores every candidate at one fidelity, which is exactly this case.

**What settles it.** A paired held-out duel A/B, both seats, EE against the small set (Burn weighted). Report:
- EE win% (the objective);
- the rate of T1 Wild Growth on a basic;
- shock-life paid;
- K-stage cost per decision.

Arms: control, `MTG_NCK_RESCORE_CELLS=5`, `MTG_NCK_COMMON_FIDELITY=1`.

## Verify item 5: root-key split on hidden-card pins (analysis only, no code)

`nck::AppendPlanAxes` (src/ai/NcK.h) keys `reflect_targets` / `incinerator_targets` through `TargetKey`. That function names only cards in the side's own LIBRARY (`L:<name>`). Opposing projections (kProj numbers, `-1073741824…`) and staged hidden cards (`7000xx`) keep their per-world number.
- One root decision therefore splits into per-world keys. Each is absent on world 0 and dropped.
- No line is lost: world 0's own twin stays.
- Keying projections by NAME is not obviously sound: two same-name opposing permanents can differ in damage, counters or tapped state. The right key is the projection's underlying visible permanent identity.
- Low impact, so it is left as a note.
