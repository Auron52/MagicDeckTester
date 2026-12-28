# Set7 duel review: the vote's root key, unpayable plans, and the vote's line filter

Agent: duel-fetchfix successor, 2026-12-28. This was inference only, with no builds and no engine runs. Every changed
file passed `g++ -fsyntax-only`. Engine base: `wip/ctl-int11` 40db5ef21 (src = the set7 binary 8717f760e). Branch:
`wip/duel-fetchfix`.

Traces: `build/scratch/duel/set7/trace/`. Reviews: `logs/duel/set7-review/Cyclone-{Merfolk,Stompy,MBurn}.md`.

## 1. The vote key merged distinct root decisions

**Mechanism.** The NC-K vote (AIEngine.cpp, the `s_nck > 1` block) names each candidate root plan with
`nck::RootKey` (src/ai/NcK.h). Two parts of the code read that key:
- the root filter, which scores a candidate on a world;
- the vote, which plays `cline[c]`, the line from the LOWEST world that returned the key.

A dimension the key leaves out therefore merges plans in two ways:
- Each world scores whichever variant its own search prefers. That is a per-world, clairvoyant choice of the axis.
- The vote then plays one world's variant, an arbitrary representative.

The key already held the land, fetch_target, face, the actions (with card, X, targets), and the `KeyAxesOn` axes. It
did NOT hold these, all of which the enumeration varies and both apply worlds execute as pinned:
- **Plan level:**
  - `land_search_pins`: which land an in-plan fetch takes.
  - `land_search_act_slot` and `land_search_before_land`: when the held fetch is cracked.
  - `rad_mode`: the land entry pin, which for a hand shock is PAY vs TAPPED.
  - `land_slot`, `sac_pins`, `tutor_choice`, `bounce_choice`, `land_exchange_pin`.
  - `landfall_target_choice`, `cast_trigger_target_choice`.
  - `etbcounter_choice`, `sweep_choice`, `le_fire_choice`, `saga_ch1_choice`.
  - `searched_order`, `soulbond_decline`.
  - `champion_pins`, `call_tera_choices`, `dredge_pins`, `reflect_targets`, `incinerator_targets`, `exchange_entry_pins`.
- **Action level:** every field `PlanSignatureFast` keys that the root key did not:
  - `untap_pin`, `dies_tuck`, `legend_keep`, `exchange_pin`, `pitch_name`.
  - `remand_by` / `remand_chain_by` / `remand_discard`.
  - graveyard-cast copy, source and delve pick; the retrace land.
  - convoke cover, copy riders, Ascension copies, loop twin.
  - trick hand target, equipment hand target, pay split, sac-draw.
  - Blink victim, madness, mint variants, Crackle targets, the unbacked wipe (`#UW`), the land-put credit (`#LP`), the
    ripple script.
  - a PlayLand action's own fetch target, face, entry pin and exchange pin.

**The case.** S7__Cyclone__Merfolk__00 seq 43-44, r3 T3. Cyclone holds Scalding Tarn and casts Brainsurge.
- In every world, every root option was `land=Scalding Tarn: Scalding Tarn(x1) + Brainsurge` (v=401), about 30 of
  them. They differ only in the fetch pick and the crack slot.
- All of them share the key `land=Scalding Tarn + 30:Scalding Tarn(x1) #am17 #sacsrc42 + 0:Brainsurge`.
- World 2 found a T9 win with one of them. The vote, `per-world win: nw nw T9 nw nw nw nw nw`, played world 0's own
  variant: a tapped Xander's Lounge.
- With only Steam Vents and Myriad Landscape untapped, Brainsurge ({2}{U}) could not be paid. A.json T3 holds only the
  land and the crack.
- A pin that cracks AFTER the casts (`land_search_act_slot` -1, the trailing pass, DecisionProviders.cpp ~27740) never
  pays Brainsurge, whatever land it fetches. Only the crack-first twins with an untapped pick do.

**Fix** (NcK.h `AppendPlanAxes`, plus the new tokens in `AppendActionAxes`, under the existing `MTG_NCK_KEY_AXES`,
default ON):
- Every dimension above is emitted, and only when it is off its default, so an ordinary plan's key is unchanged.
- The dig token stays LAST, so `NoDigTwinKey` still holds.
- Card numbers go through `TargetKey`, so a library card is keyed by name.
- These stay merged, as before:
  - post-reveal pins: scry / etbdig / ponder / putback / look_top / keranos, an action's `scry_pin`, `ponder_keep`,
    `cont_pins`;
  - later-window pins: combat, end step, cleanup, next upkeep;
  - breakpoint continuations;
  - metadata.
- The idle pass is still one key, `<pass>`.
- This is a sound refinement: it splits only what was merged. Each world now scores each variant, and the vote plays the
  variant the worlds actually scored.
- Known limit: a land-search pin is an index into the provider's pick list. That list is built from the side's own known
  library, so it is the same on every world. If a provider ever orders it from world-specific information, an index
  could name different lands on different worlds. A world that then lacks the index is scored no-win, not dropped
  (section 3).

**Expected change at seq 43.**
- World 2's winning variant becomes its own candidate, `1/8` wins against `0/8`, and is played.
- Even with no winner, section 2's tie-break makes each world's own proposal a variant whose root apply pays Brainsurge.

## 2. Unpayable plans survive, and win ties

**Root mechanism: the subset gate is an upper bound, by design.**
- EnumeratePlans admits a subset when the board plus the subset's own ritual float covers the BAG of costs
  (TurnSolver.cpp, the `seq_on` / `SequencedRitualCredit` block ~75438).
- `SequencedRitualCredit` checks that each ritual is payable from the board ALONE. It never checks the board LEFT after
  paying the ritual. So Seething Song's RRRRR is credited next to the Islands that must pay for Seething Song itself.
- The gate's contract is to never reject a payable subset, so it admits some unpayable ones. The apply
  (`ApplyPlanDirect` and the executor) then drops the unpaid cast (`++g_dropped_cast_count`, TurnSolver.cpp ~88028).
- Hypothesis 1 of the Stompy review is right in substance. The float stays red (`MTG_RITUAL_FLOAT_COLOR_EXACT` keeps it
  R), but the bag check lets red pay the ritual's own generic, which frees the Islands for the blue spells.
- Hypothesis 2 (labels include next-turn actions) is wrong. `FsPlanText` prints `actions` only, which is this phase's
  root plan.

Two consumers trusted the DECLARED actions. Both are fixed.

**2a. DuelLandTimingFold dropped the only line that makes the actions (a lossy prune).**
- The fold (TurnSolver.cpp `DuelLandTimingFold`) drops a costlier twin, such as:
  - a hand shock PAID;
  - a fetch cracked on play;
  - a fetched shock paid;
  - a held crack.
- It drops that twin when a cheaper twin (TAPPED, held, or no-land/no-crack) has the same declared-action key.
- S7__Cyclone__Stompy__01 seq 47, r4. Board: Island x2, Mountain x2, with Watery Grave in hand.
  - `Grave[no-rad] (tapped): Seething Song + Brainsurge + Long-Term Plans` (v=600) is admitted from the bag: 4 lands
    plus RRRRR.
  - Its PAID twin has the same key, so it was dropped. No `[rad]` line appears at the root in any world.
  - Paid in order, the tapped twin works out as: Seething takes M+M+Island, Brainsurge takes Island+RR, and LTP has no
    {U} left.
  - The executor played the Grave tapped, wasted RRR, and could not cast the Toxic Deluge that Brainsurge drew. The
    reviewer judged this the game-deciding misplay.
- **Fix:** a twin counts only if its actions are payable AS EXECUTED (`SubsetPayableAsExecuted`, the executor's payer:
  joint prepay, then the per-cast walk) on the board its own land entry makes (`PlayLandByName` with its fetch target,
  face and entry pin).
  - Fetch activations are left out of the bill: they cost life, make no mana, and the only twins that hold one fetch a
    shock TAPPED.
  - A positioned land (`land_slot != 0`) is not verified, so its sibling is kept.
  - The change only removes drops. It is memoised per twin, and the pass is always a valid twin.
- **Expected change at seq 47:** the `[rad]` (paid Grave) lines reach the root, so `Grave paid: Seething + Brainsurge +
  LTP` (or `+ Deluge` after the draw) is findable.

**2b. The tie-break among no-win lines ranked by DECLARED value.**
- SolveWithLookahead's last tie-break key is `plan.value`, the enumeration's value of the declared casts. The executor
  uses this search when the full-line search commits no verified win.
- On a no-win plateau, an inflated plan beats every honest one:
  - S7__Cyclone__Stompy__02 seq 37: `Grave tapped: Seething Song + Curator` (v=1300) off two untapped lands. Nothing
    was castable and the turn idled.
  - S7__Cyclone__Merfolk__00 seq 43: the trailing-crack Tarn variants.
- **Fix:** the candidate loop snapshots `g_dropped_cast_count` around the ROOT apply (both apply sites).
  - On an otherwise exact tie, a candidate whose apply dropped a declared cast loses to one that made every cast.
  - This is ORDER only. Every candidate is still scored, and a strictly better line still wins.
  - `MTG_DROPPED_LOSES_TIE` (default ON) has `=0` to restore the old key.
  - A candidate scored from a cache without an apply reads "no drop", which is the old behaviour.

**"no pass committed (a forced or single line)" is a symptom, not a defect.**
- That is SolveWithLookahead's early return when its list holds only the idle pass (TurnSolver.cpp ~147924, `report(...);
  return Plan{}`).
- It appears because the executor re-solved after the committed plan's casts failed, and nothing castable was left.
- It is not the vote filter (section 3).

**2c. NOT FIXED: an unexecutable committed plan idles instead of re-solving the real state.**
- S7__MBurn__Cyclone__02 seq 34 and 51. Cyclone is stuck on Island + Xander's Lounge.
  - The vote played `land=(defer) + Seething Song + Brainsurge + Ponder`. That is 2 lands, and only Ponder is payable.
  - The executor cast nothing: no Ponder, no Brainstorm, no Myriad Landscape drop. It then discarded Unpredictable
    Cyclone to hand size.
- Sections 2a and 2b make such a plan lose ties. They do not make the executor recover when it is committed anyway:
  - The vote's candidate had `T5` on world 7. The scoring apply dropped Seething and Brainsurge and cast Ponder, so the
    line was scored as "Ponder only".
  - The real executor cast not even Ponder.
- Not established, and the next agent's job:
  1. Why the executor skipped Ponder after the first failed cast. Suspects:
     - its payment attempt for Seething Song leaves taps;
     - its committed-cast loop stops at the first failure;
     - the NC "recorded breakpoint not replayed" route (AIEngine.cpp ~5915, `CommittedPlanReplaysRecords`) re-solves
       only at a breakpoint.

     Read the executor's committed-cast loop after `fd_plan_committed`.
  2. The fix the coordinator asked for: when the committed root plan drops a declared cast (the executor's
     drop sink), re-solve the rest of the phase on the real state (SolveWithLookahead) rather than continue the stale
     plan. The land drop is still open at that point.
- Repro: S7__MBurn__Cyclone__02, B's r4 main 1 (seq 51), and r3 (seq 34).

## 3. The vote dropped lines that are legal in the real state, including `<pass>`

**Mechanism** (AIEngine.cpp, the aggregation after the completeness rounds):
`if (absent || cline[c].phases.empty() || bounded[c] != 0) { ++dropped; continue; }` labels a candidate
"dropped: not playable on every world". Two premises were wrong.
- **No line, though playable everywhere.**
  - A candidate's line is taken only from a search whose root RETURNED that key, through `take_line`.
  - A no-win search returns no line (FSLineWin keeps a line only for a win), so it never returns one.
  - The idle pass is rarely a world's own proposal, so a pass that won nowhere had NO line and was dropped. That breaks
    the USER hard rule ("do nothing more" at every root).
  - Seen in S7__MBurn__Cyclone__00 seq 72 and __02 seq 51.
  - The same applied to a completeness-round proposal that won nowhere: S7__Cyclone__MBurn__02 seq 63, cands 5-7, the
    `Seething Song + Unpredictable Cyclone + Street Wraith` lines.
- **Absent on one world.** `SampleValue` returns -1 when a world's root never admitted the plan, and one such world
  dropped the candidate. A root plan is built from the side's own hand and board, which every world shares. So when
  world 0 (the side's own view) offers a plan and world k does not, the cause is something only world k holds: its
  forecast of the opponent feeding a provider rule, or its sampled library sizing an axis.

**Fix** (NcK.h `AbsentAsNoWin`, `PassLine`, AIEngine.cpp). This is a completeness fix with no flag:
- A world k > 0 that is absent while world 0 offers the plan now scores that world's NO-WIN, the pessimistic value. A
  plan world 0 does not offer stays absent, because it names something the real view lacks.
- A candidate with no line of its own that is playable everywhere now gets:
  - for `<pass>`: the pass line (`PassLine`: no land, no cast, this phase);
  - for anything else: the line its proposing completeness search returned (`prop_lines`).

**What it changes, and what it does not.**
- The pass is never filtered out of the vote again.
- At S7__Cyclone__MBurn__02 seq 63 the Cyclone lines are no longer dropped. But they read `nw` on all 8 worlds, while
  the played `land=Scalding Tarn` won T5 on 4 of 8, so the vote would still play the Tarn. The coordinator's "legal line
  dropped, so Cyclone died" is accurate about the drop, not about the outcome.
- What lost that game is the objective: no world credits the Cyclone walk's chance against a 6/6 trampler. That is the
  win-turn plateau, the USER's win% objective, and not this filter.
- Cand 1 (`Seething + Brainsurge + Cyclone`, T4 on world 7) was cut by the SOUND bound (it cannot beat 4/8 wins). That is
  correct under the current objective.

## What the next build must confirm (single-game repros, set7 manifest rows)

1. **S7__Cyclone__Merfolk__00 r3 T3 (seq 43).**
   - The vote table lists the Tarn variants as separate candidates (keys with `#lsp` / `#lsa`).
   - The played line casts Brainsurge, or at least does not fetch a tapped land in front of an unpaid Brainsurge.
2. **S7__Cyclone__Stompy__01 r4 T4 (seq 47).** A `Watery Grave[rad]` (paid) line appears at the root. Check whether
   Cyclone keeps a U/B source for the drawn Toxic Deluge.
3. **S7__Cyclone__Stompy__02 r3 T3 (seq 37).** The root no longer ranks `Seething Song + Curator` first. Expect a
   payable line (Curator cycling / Brainsurge with the Grave paid) or the pass.
4. **S7__MBurn__Cyclone__00 seq 72 and S7__MBurn__Cyclone__02 seq 51.** `cand {<pass>}` is no longer "dropped".
5. **S7__Cyclone__MBurn__02 seq 63.** Cands 5-7 are scored and kept, with `nw`. The played line is expected to be
   unchanged.
6. **The unit tests:**
   - `duel NC K: the root key splits every root decision the plan pins`;
   - `duel NC K: a line the own view offers is never dropped by one world; the idle pass always has a line`.
7. **Smoke/regression GT moves wherever a goldfish plan's no-win tie took a dropping plan (2b), or a shock or fetch
   twin was dropped against an unpayable twin (2a, duel only).** Accept it as a play change after the usual checks.
   - 2a only runs on duel sides (`LandTimingRuleLive`).
   - 2b runs everywhere SolveWithLookahead breaks an exact no-win tie.
   - 1 and 3 only run in the K > 1 NC vote.
