# s12fix-cyc: Cyclone vs EE set-11 fixes (branch wip/s12fix-cyc)

Base: `wip/ctl-int13kc` 72048bd8c3. Inference only. Nothing was built or replayed. `g++ -std=c++20 -fsyntax-only` passed
through the lane (1 slot) on test_s12fix_cyc.cpp, CycloneDuel.cpp, DuelDefenderModel.cpp, AIEngine.cpp and TurnSolver.cpp
(`SYNTAX DONE bad=0`, logs/duel/s12fix-cyc-syntax.sh). The unit test has NOT been run: it needs a build.

No widely included header was touched. The new dueldef function is declared locally in TurnSolver.cpp, following the
S12FIX-FC2 pattern. GameState is unchanged.

| item | flag | default | kind |
|---|---|---|---|
| #19 bound leader | `MTG_NCK_BOUND_CLEAN_LEAD` | ON | sound ordering fix |
| #19 feasibility (Song on two lands) | none | - | not changed (see below) |
| #20 LTP -> Deluge | none | - | diagnosis only; a replay is owed |
| #21 Remand own free-cast Cyclone | `MTG_DUEL_CYC_SURPLUS_REMAND_PRUNE` | OFF | lossy prune; USER question (ruling conflict) |
| #23 FoV at the cycle | `MTG_DUEL_DEF_HAND_CYCLE_FOV` | ON | opponent-model gap (12-13 ruling scope) |
| #24 cycler with no Cyclone | none | - | root-caused; USER question (cycler conservation) |
| #25 RETURN_COUNTER_TOP | (existing) | OFF | report only |

Unit test: `test/unit/test_s12fix_cyc.cpp` (registered in CMakeLists.txt). Repro manifests (one job each, with
`duel.stop_after_round` set) are in `logs/duel/s12fix-cyc-repro/`, with copies in `build/scratch/s12fix-cyc/`. Run
each one with a binary built from this branch, or from a combined tree that holds it:

```
bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots 1 --cap-gb 6 -- env -C <tree> env MTG_PGO=0 [FLAGS] <mtg> \
  --batch build/scratch/s12fix-cyc/<manifest> --threads 1 \
  --cards-json /workspaces/MagicDeckTester/build/scratch/duel/set11/cards.json \
  --game-log-dir build/scratch/s12fix-cyc/<name>.log --game-trace-dir build/scratch/s12fix-cyc/<name>.trace
```

---

## #19. The bound cuts the land-only candidates, then the dropping filter removes the leaders (S10r__Cyclone__EE__00 seq 19)

**Mechanism.**
- AIEngine.cpp:6352 (the sound bound, `nck::CannotBeat` at :6680) picks the leader L as the most-proposed candidate and
  scores it first. At seq 19 the leader was the DROPPING plan {Myriad Landscape / Blood Crypt + Seething Song + Ponder}.
  Every world proposed it, because every world "casts" Song.
- The land-only candidates ({Myriad}, {Blood Crypt}) could not beat L's optimistic value, so they were bound-cut.
- Then `nck::DroppingFilter` (AIEngine.cpp:7487-7502, `MTG_NCK_DROPPING_NOT_PLAYED`) removed every candidate whose root
  plan drops its unpaid casts, including L.
- That left only the idle pass, so the pass was played. The filter's comment assumes the honest subset survives, and
  the bound broke that assumption.
- The honest twin (`MTG_NCK_HONEST_TWIN`) cannot re-admit {Myriad}: add_cand refuses a key that already exists as a
  bounded candidate.

**Fix (sound).** When the dropping filter is armed (`exec_unpaid_is_drop && MTG_NCK_DROPPING_NOT_PLAYED`), a candidate
with root_drops > 0 cannot play, so it may not do either of these:
- lead the bound. See `nck::LeadEligible` / `nck::BoundLeader` (NcK.h:1304-1328). `offer_lead` skips it
  (AIEngine.cpp:6600-6606). L is the most-known ELIGIBLE candidate (AIEngine.cpp:6626), and falls back to the old choice
  when none is eligible.
- be the deciding-cell re-score's pick. `nck::KeepClean` (NcK.h:1330, AIEngine.cpp:7355) zeroes the dropping entries
  only when some kept candidate is clean.

This is sound. A candidate that is never played should not prune a playable one, and the bound is still a valid bound
against any clean leader. Nothing is added to the menu, and the idle pass is untouched.

**Flag.** `MTG_NCK_BOUND_CLEAN_LEAD`, DEFAULT ON. `=0` restores the old leader.

**Interaction with the set-12 idle-yield flags** (NCK_IDLE_NOM2 / NCK_IDLE_LANDONLY / NCK_IDLE_LAND_FIRST): the idle
yield runs on `agg_vals` after the dropping filter. Before this fix, the pass had no rival left at seq 19, so no idle flag
could act. Now the land-only candidates are scored and survive to the filter, and NCK_IDLE_LAND_FIRST prefers them over
the pass, as it was written to. No flag's semantics change.

**Feasibility (Song castable on two lands): NOT changed. This is information for the USER.**
- At T2 Cyclone had one land on the battlefield (Xander's Lounge; the Tarn was cracked T1) and Myriad (enters tapped) or
  Blood Crypt in hand. Seething Song {2}{R} cannot be paid.
- Every world's plan still listed it, because of the enumerator's SIMULTANEOUS RITUAL CREDIT (TurnSolver.cpp:68524
  `SeqRitualCreditMode`, mode 1 = honest at the leaf, the default).
- Mode 2 (sequenced at the enumerator) has been rejected twice: 21 Dragonstorm references stop replaying. The optimism
  is deliberate and load-bearing.
- A duel-root-only decline (in FSLineWin / SolveWithLookahead) is tangled with the etbc/stf/etb_fold base records. It
  cannot be done safely by inference.
- The commit-point defence is the vote: the dropping filter, the honest twin, and now this bound fix.

**Unit test.** `s12fix-cyc item 1`: LeadEligible, BoundLeader (a dropping most-known candidate loses the lead to a clean
one; all-dropping falls back), the CannotBeat shapes of seq 19, and KeepClean.

**Repro.** `s12fix-cyc-repro/r19_S10r_Cyclone_EE_00_r2.json` (stop_after_round 2), run with `MTG_NCK_TRACE=1`.
**Expected:**
- In Cyclone's r2 vote, `bound` no longer cuts {Myriad Landscape} / {Blood Crypt}.
- No "dropping cand ... not played" step leaves only `<pass>`.
- Cyclone plays a land (Myriad Landscape or Blood Crypt) instead of passing with two lands in hand.
- `MTG_NCK_BOUND_CLEAN_LEAD=0` reproduces the pass.

---

## #20. Long-Term Plans at EE's end step fetched Toxic Deluge with no Cyclone held (S11__EE__Cyclone__01 seq 45-48)

**Mechanism: the rule DOES apply on the window path. The review's guess that it is bypassed is wrong.**
- The path is OrderFreeTutorNames -> RankedTutorCandidates -> `CycloneDuel::TutorCandidates` -> `CycloneLtpTargets`
  (DecisionProviders.cpp:42499).
- Deluge is admitted by `MTG_DUEL_DELUGE_LTP` (DecisionProviders.cpp:42314, DEFAULT ON, USER Q5/Q13).
- Its level comes from `CycloneDuel::ReadDelugePower` (CycloneDuel.cpp:164). EE's profile has creature_cards = 22, which
  is >= 16, so EE reads as a creature deck and the level is >= 1. The hand held Brainstorm + Brainsurge for reach.
- The admitted list was [Unpredictable Cyclone, Emrakul, Toxic Deluge]. The exchange's SEARCHED owner choice picked
  Deluge: `[duel-resp] ... end-step exchange: [Y: Toxic Deluge] waves=3` (set11 batch.err line 2932).

**Root cause (hypothesis, unconfirmed).**
- The exchange's leaf is FovForecast: 2 of Cyclone's turns, with NO response windows.
- In that forecast EE's Enchanted Evening + Opalescence resolve unanswered, because the forecast never Remands (Gap A).
- So the Cyclone-combo branch loses to the lock inside the forecast, and the branch holding Deluge scores better.
- This is the forecast's known blind spot for held counters, not a rule bypass.

**Fix.** None built. The owner choice is searched, and the rule admitted Deluge on a USER ruling. The open lever class is
Gap A (MTG_DUEL_CYC_REMAND_RANK and the counterhold levers, all OFF).

**Repro (diagnosis).** `s12fix-cyc-repro/r20_S11_EE_Cyclone_01_r4.json` (stop_after_round 4), run with
`MTG_FOV_DUMP=1`. About 2 CPU-hours through r4. **Not run** (no binary of this tree; the lane is busy).
**Expected, if the hypothesis holds:** the Cyclone branch's FovForecast shows EE resolving Enchanted Evening /
Opalescence, with no Remand window, before Cyclone's T+2 combo turn, and that branch scores below the Deluge branch.

---

## #21. Cyclone Remands its own free-cast Cyclone to draw (S11__Cyclone__EE__00 seq 89-94)

**Mechanism.**
- Take-and-Remand on a cycle's free-cast hit (`kCycFcTakeRemand`) is offered when
  `DecisionProvider::AdmitRemandOnFreeCast` admits the hit. See `CycleFreeCastRemand`, SpellEffects.h:84243, used by the
  search (TurnSolver.cpp:62722, :91673) and the executor (AIEngine.cpp:14542).
- `CycloneProvider::AdmitRemandOnFreeCast` (DecisionProviders.cpp:42153) admits any hit without a targeted cast trigger,
  so a second Cyclone hit is admitted while a Cyclone is already on the battlefield.
- The line wins on "draw a card". Held-Remand value is zero in the forecasts (Gap A, as in #20), so spending the last
  Remand reads as free.

**Fix (lossy prune, OFF).**
- `CycloneDuel::AdmitRemandOnFreeCast` (CycloneDuel.cpp:237) refuses a SURPLUS Cyclone hit: the hit is a Cyclone and a
  replacer is already on our battlefield (`SurplusCycloneHit`, CycloneDuel.cpp:226).
- `DecisionUnpruned()` lifts it. The refusal goes through CycleFreeCastRemand's provider gate, so it reaches both the
  search and the executor.
- Human play is unaffected: it passes provider_gate=false.
- Only the take-Remand axis is restricted. Take, decline, and Remand-on-Remand stay offered.

**Flag.** `MTG_DUEL_CYC_SURPLUS_REMAND_PRUNE`, **DEFAULT OFF**, because the USER record conflicts (question Q1).

**Unit test.** `s12fix-cyc item 3`: SurplusCycloneHit is true only for a Cyclone hit with a Cyclone on our battlefield.

**Repro.** `s12fix-cyc-repro/r21_S11_Cyclone_EE_00_r6.json` (stop_after_round 6), with
`MTG_DUEL_CYC_SURPLUS_REMAND_PRUNE=1`. **Expected:** at seq 89-94 the free-cast Cyclone is taken (or declined) with no
Remand on it, and Remand stays in hand. Without the flag the Remand play reproduces.

---

## #23. Cyclone's worlds read a certain T6 win and ignore EE's free Force of Vigor at the cycle (S11__Cyclone__EE__01 seq 89-96)

**Mechanism (opponent-model gap, confirmed by reading).**
- The own-turn search models the defender's SAMPLED hand (`duelhook::g_defender_hand`, the forecast's det_hand) in one
  place only: declare attackers (TurnSolver.cpp:96056 -> `dueldef::ApplyDefenderHandForce`, `MTG_DUEL_DEF_HAND_FOV` ON,
  USER 2026-12-13).
- The Cyclone cycle replacement inside the search (the `cyclone_replaced_draw` lambda, TurnSolver.cpp:91655) never asks
  whether the defender's sampled hand pitches FoV on the replacer.
- So every world's cycle resolves into the free cast, and 8/8 worlds read T6.
- The real window (AIEngine.cpp ~14530 via `duelhook::t_cycle_response`) does model it, which is why EE's FoV did land
  at seq 96.
- Pitch spells are NOT omitted from the real response windows. They are omitted from the ACTIVE side's in-search model
  of the cycle.

**Fix.**
- `dueldef::ApplyDefenderHandForceAtCycle` (DuelDefenderModel.cpp:614). It runs before the replacer is read, on duel
  searches only, never in human play.
- `DefenderHandForceCasts` (DuelDefenderModel.cpp:590) counts the sampled hand's FoV casts: hard-cast from untapped
  lands first, then pitched by exiling another green card. It uses the same counting as the combat hook.
- It then destroys up to casts x 2 of our permanents that carry `cycle_draw_exile_shared_type_freecast` and are legal
  FoV targets (`DestroyUpToArtEnchTargetLegal` / `ResolveDestroyUpToArtEnch`). The cycle then draws normally.
- It returns 0 when:
  - the cycled card is a land;
  - the defender is cast-locked;
  - there is no hook;
  - it is not a duel search.
- Call site: TurnSolver.cpp:91659-91664.
- Approximations (in the code comment):
  - FoVs already spent this turn are not subtracted.
  - A projection land counts as any colour.

**Flag.** `MTG_DUEL_DEF_HAND_CYCLE_FOV`, **DEFAULT ON**. This is within the scope of the USER's 12-13 ruling ("the active
side models EE's defence"), extended from combat to the cycle. It is surfaced as information; `=0` reverts.
Related: `MTG_DUEL_LEAF_CYCLE_FOV` (the responder leaf's version) stays DEFAULT OFF.

**Unit test.** `s12fix-cyc item 5`:
- FoV + Calming Verse destroys the Cyclone.
- 4 untapped lands hard-cast FoV.
- 3 lands with no pitch card gives 0.
- Tapped lands give 0.
- A cycled land gives 0.
- A non-duel search gives 0.
- No hook gives 0.
- Two FoV-able Cyclones are both destroyed.
- DefenderHandForceCasts counts correctly.

**Repro.** `s12fix-cyc-repro/r23_S11_Cyclone_EE_01_r6.json` (stop_after_round 6), run with `MTG_NCK_TRACE=1`.
**Expected:**
- In Cyclone's r6 vote (seq 89), the worlds whose sampled EE hand holds FoV + a green pitch card no longer read the
  Song/Song/LTP/Cyclone/Curator line as T6. They read it as a plain draw, so the vote is no longer 8/8 T6.
- The review notes no line in hand beats FoV, so the play may not change. The value should.

---

## #24. A cycler cycled with no Cyclone to follow (3 instances)

**USER status (checked first).**
- The USER ruled 2026-10-28: "No we do need a Cyclone", which is a ruling against a rule that requires one.
- s11fix-cyc item 4 left cycler conservation as an UNBUILT USER question. No prune exists in the prunes doc or the
  set10 FIX-BRIEF.
- So nothing was built.

**Root causes.**

| game / seq | choice made | vote for it | rival | vote for rival | note |
|---|---|---|---|---|---|
| G4 S11__Cyclone__EE__01 seq 9 (r1) | Street Wraith cycle into a known Ponder | 8/8, T7 T5 T7 T6 T6 T6 T6 T6 (sum 49) | pass | 8/8 (sum 51) | |
| G2 S11__EE__Cyclone__01 seq 38 | {Island + Wraith cycle} | 8/8, sum 42 | {Island} | 8/8, sum 43 | Curator still held |
| G4 seq 45 (r4) | Curator cycle (a second Curator kept) | 8/8 | pass | 7/8 | world 0 read no-win after a 4x re-score |

- In the first two, the cycle wins on a summed-win-turn tie-break between equal win counts (equal win%). Neither is a
  wrong forecast value.
- In the third, the cycle wins on win count, one world apart.
- I found no forecast value that is wrong. The cost of a burned cycler (a later free Cyclone trigger) is not priced
  within a 2-turn forecast.

**Fix.** None (question Q2).

---

## #25. MTG_DUEL_RETURN_COUNTER_TOP: USER ruling? (report only)

- **Ruling.** USER 2026-12-31, prune item 4: "That makes sense, Even better if it costs a lot because they can replay
  cheap spells." That endorses the idea. Under the standing prune rule (USER 2026-12-22), a lossy prune stays DEFAULT OFF
  until a held-out A/B plus a d8 b0 / DPE check AND the USER's agreement on the data. It is built OFF (prunes-cyc item 1),
  correctly.
- **Data.** None. The set11 arm `AB__cRCT` was byte-identical to `AB__ctl` on both Cyclone-EE deals (digests
  51b995bd6eae7442, 7f66e7f12a228d43).
- **Coverage gap.** The flag restricts only the own-turn lookahead's reaction walk (DuelHold.cpp:414-434, the only
  `ReturnCounterThreat` caller). It does NOT reach the real response window where the Sprawl was Remanded (G3 seq 81).
  So even ON it would not change that play. Extending it to the real window (OpponentResponses.cpp
  `ReturnCounterThreatScore`) would be a new lossy prune, default OFF, and is not built here.

---

## Questions for the USER (none blocking; the defaults taken are stated)

**Q1 (#21): is Remanding our own free-cast Cyclone pruned in the small set?** The records conflict:
- USER Q10 (2026-12-22): Remand "need to cast it whenever we can", and its target ("our own spell to rebuy / the
  opponent's spell") "stays searched".
- USER 12-28: self-target prunes ON, but the ruling named Liliana / Vess / Consuming Vapors in the NEW control decks.
  s9fix-rules.md records "the USER restricted [it] to the new control decks; the small set keeps self-target lines".
- The parent brief reads it as USER-ruled ON for this path.

The prune built here is narrow: it refuses only Remand on a SURPLUS Cyclone hit (a Cyclone already on our battlefield).
Other self-Remands (rebuying a cantrip) stay searched.
Numbers: one instance in set 11 (G3 seq 89-94). It spent the last Remand for a card.
Cyclone still won r7, so it was not game-deciding.
**Default taken: OFF** (`MTG_DUEL_CYC_SURPLUS_REMAND_PRUNE=1` enables it).

**Q2 (#24, restated from s11fix-cyc item 4): should Cyclone conserve cyclers when no Cyclone can follow?** Three
instances in set 11 (table above):
- Two are equal-win-count votes decided by the summed-win-turn tie-break (sum 49 vs 51; 42 vs 43).
- One is 8/8 vs 7/8.

Options:
- (a) Nothing. The search decides, and it is the same question as the open "speed tie-break among equal win counts"
  (s11fix-fcast).
- (b) Prefer holding on equal win%, i.e. a tie-break key that prices a cycler held for a later Cyclone.
- (c) A lossy prune: no cycling without a Cyclone in hand or reachable this turn. It would conflict with your 10-28
  "No we do need a Cyclone" unless it is narrowed.

**Default taken: (a), nothing built.**

**Information (not questions):**
- #23 is ON by default (`MTG_DUEL_DEF_HAND_CYCLE_FOV`), under the 12-13 defender-hand ruling; `=0` reverts.
- #19's feasibility root (Song on two lands) is kept. The enumerator's ritual optimism is deliberate (mode 2 breaks 21
  Dragonstorm references). The vote-side fix is the defence.
- #25 has no data, and its lever does not reach the real response window.
