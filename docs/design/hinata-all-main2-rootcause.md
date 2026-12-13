# Hinata all-main-2: why three scenarios lost their win, and the completeness fix

**Status (2026-12-13): root-caused, fixed on `wip/hinata-main2-claude`. `MTG_HINATA_ALL_MAIN2` stays
DEFAULT OFF -- flipping it is the USER's call.**

`MTG_HINATA_ALL_MAIN2=1` ("Hinata plays everything in main 2", USER 2026-12-11) was set back to
default OFF in fa578a6cb because three scenarios regressed under it:

| scenario | flag off | flag on (before) |
|---|---|---|
| `hinata_gi22_t4_nodraws.json` | T4 | no win |
| `hinata_gi22_t4_onephase.json` | T4 | no win |
| `hinata_remand_draws_the_kill.json` | T3 | T4 |

Neither failure is a main-2 *host* defect (the breakpoint fan, the remand rider and the wave phase all
run in the main-2 host). Both are **enumeration completeness holes inside ONE main phase** that the
two-main default hid: under two mains the main-1 / main-2 boundary is a free re-pricing point (main 2
re-enumerates with main 1's casts already on the board), so a chain the enumerator cannot express in
one phase still gets played across two. All-main-2 removes the boundary and exposes the holes.

## 1. The Remand scenario: {X} sizing ignored a mana rock cast in the same plan

The kill: cast Sol Ring + self-Remand ({1} + {U} after Hinata's discount, two Islands), Remand draws
Crackle with Power, recast Sol Ring off a Mountain, then Crackle X=1 (`{X}{X}{X}{R}{R}` = `{3}{R}{R}`
less Hinata's {1} = `{2}{R}{R}`) off the two remaining Mountains and Sol Ring's `{C}{C}` = 5 damage.

* Flag OFF, `resume_at: main1`: main 1 = Sol Ring + Remand, draw, recast Sol Ring; **main 2** = Crackle
  (a fresh enumeration with Sol Ring on the board).
* The same fixture with `resume_at: main2` **fails with the flag OFF too** (T4), and at `budget_ms 0`
  as well -- a structural hole, not budget.
* `MTG_BP_CONT_TRACE=3` prints the continuation list the Remand's draw breakpoint offers. In both mains
  it is ONE plan, `{Sol Ring}`, on hand `[Sol Ring, Crackle with Power]`:
  ```
  [bp-cont] T3 m2 site=3 n=1 land_played=1 hand=[Sol Ring,Crackle with Power,]
  [bp-cont]   #0 land=(defer): Sol Ring
  ```
  `{Sol Ring, Crackle X=1}` is never enumerated (`MTG_UNPRUNED=1` changes nothing, so no provider prune).
* Minimal repro, no Remand: main 2, Islands tapped, three Mountains untapped, hand Sol Ring + Crackle,
  opponent at 5. `MTG_TRACE_SOLVE` shows 2 candidates (`{Sol Ring}`, pass), both win T4; the same board
  at main 1 wins T3 (Sol Ring main 1, Crackle main 2).

**Mechanism.** CollectActions' DirectDamage `{X}` branch sizes the X range off `AvailableManaPool`
(the board) plus the ritual credit ladder (`HinataRitualNetBonus` / `LesserRitualCredits`) and the
sac-crack ladder. A net-positive rock in hand (Sol Ring: `{1}` for `{C}{C}`) was not credited, so the
max affordable X on 3 Mountains is 0 and no Crackle action exists. The subset gates already price a
cast rock's `rock_mana`; only the X *sizing* was blind to it.

**Fix (`RockXCredits`, TurnSolver.cpp).** The in-hand net-positive rocks' credits join the same ladder as
rituals and cracks: the full pass sizes X with every rock, every other subset sum gets its own pass
that adds only X values not yet offered. Over-generation only, exactly like the ritual ladder: the
subset gates admit a rock-funded X only in a plan that casts the rock, and both apply worlds pay from
the live board. `{0}` when no rock nets mana -> byte-identical. `MTG_X_ROCK_CREDIT=0` restores the hole
(bisection only, DEFAULT ON). It applies in every main and every deck with an `{X}` burn spell and a
net-positive rock (it is a completeness fix, so it is not scoped to the flag).

## 2. The gi22 scenarios: the same-subset Hinata discount credit was off

Flag OFF the win is: main 1 = Reflecting Pool + Hinata; main 2 = Reality Spasm x5, Reality Spasm x5,
Crackle X=5. Flag ON everything is one main-2 enumeration, so the plan must be
`{Hinata, Spasm, Spasm, Crackle}` in one subset -- priced with Hinata's discount on spells cast AFTER
her in the same plan. That credit exists (`SameTurnHinataCredit`, the X sizing "as if she resolves
first", and the untap-ritual emission while she is castable from hand), but behind
`MTG_HINATA_SUBSET_CREDIT`, default OFF. Without it, flag ON, `nodraws` only plays Pool + Hinata and
`onephase` Pool + Hinata + Ponder: no win. With `MTG_HINATA_SUBSET_CREDIT=1` both win T4 (old binary).

**Fix.** `HinataSubsetCreditEnabled` now DEFAULTS TO `HinataAllMain2Enabled()` (a single shared
reader in EngineFlags.h, also used by `HinataProvider::ClassifiesMainPhases`). The credit is the
completeness half of the all-main-2 policy, not a separate lever: on whenever all-main-2 is on (env or
a per-job heurarm arm), off otherwise, so the two-main default is byte-identical. An explicit
`MTG_HINATA_SUBSET_CREDIT=0/1` or a per-job arm of that slot still wins.

## Results

All on this branch's Release build (2 cores; scratch in `build/scratch/claude-hinata-m2/`):

| check | before (511b8c344) | after |
|---|---|---|
| the 3 scenarios, `MTG_HINATA_ALL_MAIN2=0` | PASS | PASS (T4, T4, T3) |
| the 3 scenarios, `MTG_HINATA_ALL_MAIN2=1` | FAIL (none, none, T4) | PASS (T4, T4, T3) |
| Remand fixture at `resume_at: main2`, flag OFF, b0 | FAIL (T4) | PASS (T3) |
| minimal Sol Ring + Crackle main-2 fixture, flag OFF | FAIL (T4) | PASS (T3) |
| full scenario suite, flag OFF | -- | 725 / 725 pass |
| full scenario suite, flag ON | 722 / 725 (exactly the 3) | 725 / 725 pass |
| unit suite (`mtg-test`) | -- | 4901 / 4901 cases pass |

Smoke / regression / A/B tiers were NOT run here (scheduled by the parent). The rock credit is expected
to move budgeted GT for Hinata in the two-main default as well (see below).

## Open items (for the USER / parent)

* **`MTG_HINATA_ALL_MAIN2` default.** Unchanged (OFF). With this fix the three scenarios pass under
  `=1`; whether to flip it is the USER's call and needs the held-out A/B the parent schedules.
  Recommendation: A/B `MTG_HINATA_ALL_MAIN2=1` (which now carries the subset credit) against OFF.
  Known cost of the credit from bp-node-partition.md: +18.7% wall / +15% units at d5 20 ms (measured
  with two mains; under all-main-2 its cost is part of the policy's cost).
* **The rock credit moves budgeted play in the two-main default too** (Hinata holds Sol Ring and
  Crackle; any deck with an `{X}` burn and a net-positive rock). It is a completeness fix, so it is
  validated as a play change: smoke / regression GT acceptance is the parent's to schedule.
* **The same subset-credit hole exists in ONE main under the two-main default** (Hinata cast in
  main 1 with a Spasm chain the same main). Two mains hide most of it; the credit stays OFF there,
  as it was. A default-off capability gate is the shape CLAUDE.md calls a defect, so flipping
  `MTG_HINATA_SUBSET_CREDIT` on for the two-main default is worth its own A/B.
* **Other `{X}` sizing sites** (Walking Ballista, Genesis Wave, Stroke of Genius, Rolling Earthquake,
  Diabolic Revelation...) still size X off the board pool alone; a same-plan rock does not raise their
  X either. Not touched here (no failing fixture); the same `RockXCredits` ladder would apply.
