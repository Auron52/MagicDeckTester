# One-applier STEP 0: census report (2026-12-21)

Branch `wip/one-applier-20261221`. Census code: `MTG_ONE_APPLY_CENSUS` (default off), `src/ai/OneApplyCensus.h` +
`onecensus` in `src/ai/AIEngine.cpp` + one scope line in `GameEngine::MainPhase`. Each real main phase's chosen plan is
applied to a copy through `TurnSolver::ApplyPlan` (quiet, isolated). The copy's fingerprint is compared with the real
state at the phase's exit. Plan basis: `.claude/worktrees/mana-proto-a/logs/mana-proto-a/twin-applier-breakdown/report.md`
(section 4 = the 13-18 day estimate, section 5 = this census).

Sample: one full smoke tier, 687,522 real main phases. 105,123 are searched (d3/d5, budgeted) and 582,399 are d0, from 311
configs over every suite deck plus the scenario stage. Full per-deck table and every class with an example:
`census-classes-smoke.txt` (from `census_classify.py`). Raw records (311 MB) are on the build volume at
`build/scratch/one-applier/smoke-on.jsonl`.

## 1. No play change

| run | binary | result | per-game audit | scenarios |
|---|---|---|---|---|
| smoke, census ON (r1, first build) | a30f24a47 | ALL PASS 311/311 | 0 configs changed, 0 play-changed (searched and d0) | 796/796 |
| smoke, census ON (r2, final census) | this commit | ALL PASS 311/311 | 0 configs changed, 0 play-changed | 796/796 |
| smoke, census OFF | this commit | ALL PASS 311/311 (makespan 11m32s) | 0 configs changed, 0 play-changed | 796/796 |

None of the "uncovered thread-local" suspects named in the handoff leaked. No census fix touched play. Fixes made during
the run (census only): `equipped_to` / `aura_attached_to` hold the host's `card.m_number` (0 = none), not a battlefield
index; added `rec` (size of `breakpoint_actions`) and `bpch` (`bp_choice`) to every record.

## 2. Headline numbers

| class | phases | equal (fingerprint or both won) | equal, identical-copy swaps folded | breakpoint plans | executor re-entry or re-solve |
|---|---|---|---|---|---|
| searched (d>0) | 105,123 | 99.29% | 99.54% | 13.6% | 0.11% |
| d0 | 582,399 | 96.93% | 96.93% | 14.6% | 11.2% |

Searched, per deck: 87 of 154 deck-config rows are 100% equal. The lowest exact rows are breaching (70.3%) and
breaching2hg (70.1%). Both are entirely which identical copy got cast or discarded, so they are 99.9% / 99.4% with copies
folded. The lowest folded rows are th2hg 94.8% and cyclone / cyclone2hg 94.6%. No searched deck is under 94%.

d0, per deck (exact = folded at d0): cyclone 74.4%, mazesend 75.1%, breaching 80.3%, buyback 80.4%, fluctuator 85.7%,
th 88.1%, kittyv3 89.3%. Every other deck is at least 90%. Re-entry share and equality among single-entry phases:

| deck | d0 phases | executor re-entered (2nd TakeTurn pass) | equal among single-entry phases |
|---|---|---|---|
| cyclone | 7,985 | 57.1% | 90.6% |
| mazesend | 6,409 | 59.5% | 99.7% |
| breaching | 4,844 | 20.6% | 99.9% |
| buyback | 15,434 | 15.6% | 80.0% |
| fluctuator | 4,683 | 0.0% | 85.7% |

Apply time per phase (ms): searched apply p50 0.027 / p99 0.80; executor net of its re-solves p50 0.037 / p99 0.27. d0
apply p50 0.030 / p99 0.84; executor net p50 0.019 / p99 0.32. The mean apply (2.4 ms searched, 1.0 ms d0) is dominated by
117 applies over 1 s: 114 `Combo Off(x999)` plans, EDF (85, up to 92.6 s) and Alchemist (29), plus 3 Hinata Ponder
breakpoints. The bare apply runs the combo
route search with no budget, where the executor replays the chosen route. Executor re-solve time in the window: 75.6 s
searched, 21.9 s d0.

## 3. Difference classes (searched)
Kinds: 1 = executor drift (adopt the searched line, no code), 2 = `apply_one` wrong on the rules, 3 = executor wrong,
4 = census artifact. The full example list is in `census-classes-smoke.txt`.

| n | kind | class | example |
|---|---|---|---|
| 260 | 1 | which identical copy was cast or discarded (card number only) | breaching d3 gi9 T3: Maelstrom Wanderer #28 vs #26 |
| 230 | 4 | breakpoint plan with a RECORDED continuation (`breakpoint_actions`): the executor replays it, the bare `ApplyPlan` re-derives it (the body never reads `breakpoint_actions`) | donate d5 gi17 T2: Brainstorm+Preordain+Probe, bp[Preordain]: Probe not cast on the copy |
| 91 | 1 | applier casts beyond the plan: its continuation after a mid-phase draw or return (Sprout Swarm self-return, which `PlanOpensBreakpoint` does not flag) | buyback2hg d5 gi16 T5: Sprout Swarm recast twice more on the copy |
| 55 | 3 | depletion land at 0 counters: the applier sacrificed it, the executor left it on the battlefield (the sacrifice is part of the mana ability's resolution) | angels d3 gi3 T4: Remote Farm{0} still on the executor's battlefield |
| 23 | 1 | Searing Blaze-style damage put on a different creature | burn d3 gi21 T4: Goblin Guide vs Monastery Swiftspear |
| 22 | 1 | executor re-solved at a breakpoint | snow, buyback |
| 14 | 1 | different card discarded | th d5 gi102 T4: Cascade Bluffs vs Reliquary Tower |
| 14 | 3 | executor left a planned cast in hand that the applier cast | extraturns d5 gi72 T5: Horn of Greed |
| 10 | 4 | searched `bp_choice` re-derived outside the solve context | cyclone, landfall, th2hg, bruna |
| 7 | 1 | breakpoint plan, both continued greedily, and the continuations differ | hinata, mirrorwing |
| 3+1+1 | 1 | executor re-entry; applier beyond the plan [bp]; executor beyond the plan | hinata; bruna; alchemist |
| 8+1+1+1+1 | ? | scenario fixtures' land drop (8), a scenario's leftover {W}{U}{R}{G} float on the copy (Two-Headed Hellkite + Deathrite), antilife counters, breaching | unresolved |

## 4. Difference classes (d0)

| n | kind | class | top decks |
|---|---|---|---|
| 10,935 | 1 | executor re-entered the phase (the d0 runner's second pass after a draw engine) | cyclone 1723, mazesend 1585, breaching 949, extraturns 699, th 630 |
| 3,719 + 684 | 1 | applier casts beyond the plan after a mid-phase draw or return: Horizon Canopy sac-draw, Sprout Swarm self-return, Fluctuator cycling. The executor draws the card and stops. [nobp + bp] | buyback 2521, fluctuator 299, modernauras 239, auras 175; wwelves, landfall, elves |
| 746 | 3 | executor left a planned cast in hand that the applier paid for and cast | gods 247 (Life from the Loam on Gemstone Mine + Tendo Ice Bridge; the executor's `loam_target_plan` skips its batch prepay), fluctuator 213, keepmana 81, buyback 78 |
| 473 | 1 | equipment/aura on a different host (Lightning Greaves auto-attach) or attached on one side only | kittyv3 353, jumbo 57, bruna 20, boars 17 |
| 302 + 157 | 1 | executor-only extra actions the applier never does: Unpredictable Cyclone surplus cycling (cast-from-reveal), Fluctuator cycling draws | cyclone 302 + 9, fluctuator 148 |
| 274 | 1 | executor re-solved at a breakpoint | snow 209, hinata 59 |
| 244 | 3 | depletion land at 0 counters kept by the executor | gods 43, kittyv3 24, worldfire 10 |
| 194 | 1 | applier suspended a card (Rift Bolt etc.) the executor did not | hydras 105, keepmana 45, landfall 19 |
| 18 | 1 | applier drew more (dig) with no cast difference | modernauras, midrangeburn |
| 14 + 4 | 1 | greedy breakpoint continuation differs; damage on a different creature | elementals; burn |
| 58 + 6 | ? | treefolk: the executor forestcycled Generous Ent, the applier did not (an executor-only action, like Cyclone's cycling) | treefolk 58 |
| 19 + 12 + 6 | ? | small mixed tail, including 12 payment-only phases (a different source tapped: Priest of Titania vs Elvish Mystic; one leftover {G} float) | selesnyav2, jumbo, merfolk, pirates |

## 5. Kill-rule verdict

- **Rules classes (kind 2): 0 confirmed. Limit ~15: PASS.** No class has the applier break a rule that the executor's
  stack / EffectHandler route gets right. Both rules-level classes go the other way: the executor keeps 0-counter
  depletion lands, and the executor drops payable planned casts. Those are kind 3 and the one applier fixes them by
  construction. The unresolved candidates for kind 2 are the scenario's unused {W}{U}{R}{G} float on the copy (1 phase)
  and the 12 payment-only phases. They are worth one look in step 2b.
- **Under ~80% equal on any deck: FAILS LITERALLY, on d0 only.** cyclone 74.4% and mazesend 75.1% (breaching 80.3% and
  buyback 80.4% are borderline). Every searched deck is at least 94.6% with copies folded. The d0 failure is not rules
  divergence. It is the executor's second d0 pass (57-60% of those decks' d0 phases), plus continuation-policy classes
  that adopting the applier changes by design. Among single-entry d0 phases mazesend is 99.7% and cyclone 90.6%; cyclone's
  gap is its executor-only surplus cycling. My reading: the kill rule's intent (do the two appliers disagree on the rules
  or on searched play) is not triggered. The d0 runner's play will move a lot, which the plan's risk list already says.
  This is flagged for the USER rather than waived: see section 6.

## 6. What changes the 13-18 day estimate

1. **Kind-2 cost is ~0**, so the estimate's 0.5 day per class lands at the bottom of its range.
2. **Executor-only actions are an unpriced class, and it moves the other way.** Unpredictable Cyclone's surplus cycling,
   Fluctuator cycling draws, forestcycling, the executor's suspends, and the d0 second pass are things the executor does
   that `ApplyPlan` never does. If the executor's applier is deleted they disappear from play: cyclone and fluctuator
   are the decks most exposed. Each needs either a port into the applier / plan (so the search also scores it, which is
   the better shape) or an A/B that accepts the loss. Estimate +2-4 days for about 4-5 classes (surplus cycling,
   landcycling, Fluctuator draw loop, suspend, d0 second pass).
3. **Step 2's lever is gated on `PlanOpensBreakpoint`, which does not see dig, self-return or cycling sources**
   (Horizon Canopy, Sprout Swarm buyback, Fluctuator). Those phases have bp_mask 0, yet the applier continues after the
   draw. So "plans that open no breakpoint" still moves play there (about 4.5K d0 + 92 searched phases in one smoke). The
   step-2 golden test ("every census-equal game keeps its digest") still holds, but expect step 2's adoption to carry
   real d0 GT moves for buyback / fluctuator / modernauras / auras. No change in days. It is a gate to tighten in step 2:
   flag the dig/self-return sites, or treat them in step 3.
4. **The recorded continuation is the main step-3 item, as priced.** 230 searched phases (cyclone, hinata, niv, donate)
   differ only because the bare `ApplyPlan` re-derives what `breakpoint_actions` records. The applier needs a
   replay-the-record input. The same shape covers `Combo Off(x999)`: the bare apply re-runs the combo route search
   (up to 92 s per phase on EDF), while the executor replays the route. Step 3's 3-4 days covers it if the replay input
   is built once for both. If not, add ~1 day.
5. **Executor-wrong classes are free wins but move GT**: 244 + 55 depletion-land phases and 746 + 14 dropped planned
   casts (gods / Life from the Loam, fluctuator, keepmana, extraturns). Adoption (step 5) will show them as play changes.
   They need no code, but expect more GT motion than "drift only".

Net: **14-20 days** instead of 13-18. That is +1 to +2 for the executor-only actions after the kind-2 saving, and the
upper end only if the combo-route replay is separate work. The kill rule's rules-class limb is clearly passed. Its
equal-% limb fails only on d0, for structural reasons the refactor intends to change.

## 7. Flag-off smoke
ALL PASS 311/311, 0 configs changed, 0 play-changed, scenarios 796/796 (`MTG_PGO=0`, census env unset, same binary as r2).
The `onecensus::Timed` wrappers on the executor's solve calls are therefore play-neutral with the flag off too.
