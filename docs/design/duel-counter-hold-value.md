# Duel responder windows: the value of a HELD counter (design, deferred)

Status: DESIGN, not built (s7fix-ce item 2, 2026-12-29); section 7: the Force-at-the-cycle instance is built behind a default-OFF lever (s8fix-eefov item 1). Code read on `wip/ctl-int12` 46c9f370f. Related designs:
`duel-hold-vs-deploy.md` (WP-C6: the OWN-turn search's value of open mana; its H4 stage is the window-coherence lever
`MTG_DUEL_HOLD_WINDOW_EOT`), `duel-control-response-architecture.md` (the exchange), `duel-horizon-and-win-probability.md`
(objective and horizon).

## 1. What the set7 review saw (Cyclone vs Enchanted Evening)

| job / seq | window | keys pass -> chosen (outcome/won/tier/clock/clock2/board/life, sums over the dets) | what happened |
|---|---|---|---|
| S7__Cyclone__EE__01 seq 68 | AfterCast, Utopia Sprawl | 8/0/14/-5/3002/169/-63 -> 8/0/16/-11/8000/281/-79 | Remand on a 1-mana aura; EE cast Presence the same turn |
| S7__Cyclone__EE__02 seq 42 | AfterCast, Utopia Sprawl | 8/0/14/1981/3002/124/-73 -> 8/0/14/1982/4000/116/-54 | EE recast a second Sprawl at once |
| S7__EE__Cyclone__01 seq 85 | AfterCast, Exploration | 0/0/9/2004/-5004/-65/-78 -> 0/0/10/2998/-4000/-28/-60 | both Remands on one Exploration (the second is s7fix-ce item 4, fixed) |
| S7__Cyclone__EE__01 seq 107 | AfterCast, Opalescence (Wave out) | 6/0/12/4/-3/59/14 -> identical | pass kept the tie; the Wave/Opalescence loop then exiled Cyclone + Wraith |

## 2. Mechanism (why spending is always at least as good as holding)

The window's leaf (`DuelRunner.cpp` `FovForecast`, the scorer behind `WindowSpace::Leaf`) plays:
1. the REST OF THE ACTIVE SIDE'S CURRENT TURN by the active side's engine copy (`xe->PlayOutFrom(...)`), then
2. the responder's next `fov_turns` turns with the active side's turns between them,
and reads `FovScore` (race keys, then board and life) from the responder's state. Its own header says it: "no response
windows run inside it (as every forecast)".

So inside the leaf a counter that the responder HOLDS can never be cast: not at the active side's later spells this
turn (step 1 has no windows), and not on any later turn (step 2 has none either). The only use a held card gets is the
end-step playout of W3-HOLD H4 (`hold::EndStepPlayout`, lever `MTG_DUEL_HOLD_WINDOW_EOT`, default OFF), which casts draw
instants, cycling and flash creatures, never a counter. The leaf also does not price cards in hand at all (FovScore's
keys are the race, the board and life). Consequences:

* **Remand on anything is free in the model.** Remand replaces itself (it draws on resolution), the counter in hand is
  worth zero, and any tempo the countered spell would have given is a gain. So a 1-mana Utopia Sprawl is worth countering
  (seq 68: tier 14 -> 16), and the window has no way to see "hold it for the Opalescence / Parallax Wave / Enchanted
  Evening that comes next".
* **The Opalescence tie (seq 107).** Remand was applied correctly (`finalize` -> `MoveCounteredSpell(..., hand)`; the
  continuation does not push the spell). All seven keys equal means the two futures ended in the same state at the
  forecast horizon: in the Remand line EE re-casts Opalescence on its next turn and the Wave loop exiles Cyclone then
  instead of now. A one-turn delay is invisible to a leaf that reads only the end position and not the turn on which
  Cyclone could act with it (Cyclone had no cycler in hand, so its forecast turn does nothing with the extra turn).
  Pass wins ties, which conserved the card. This is not a mis-applied candidate; the replay to confirm it is the same
  window with `MTG_FOV_DUMP=1` (one `[fov-dump]` line per forecast ply per candidate).

## 3. What a fix must satisfy

* The window's search stays the decision: no greedy "never Remand a 1-drop" rule in the engine (USER: heuristics only in
  a provider, only to restrict or order). A provider ORDER (cheap targets last) is allowed but cannot fix a valuation.
* The idle pass stays at every window root (it does today).
* Budget rule: a cost cap may re-price the extra work; at an unlimited budget nothing may become unfindable.
* Optimise win probability (USER 12-26): the value of a held counter is the chance it stops something that matters.

## 4. Options

**A. Windows inside the leaf's continuation of the current turn (recommended first step).** In step 1 (the rest of the
active side's turn), install the responder's AfterCast window for the active side's later spells, decided by the
responder's PLAYOUT policy (past the window's search, so a permitted greedy, exactly like H4's end-step playout): cast an
unconditional counter the responder holds and can pay at a later spell when that spell is the costliest of the turn so
far / matches the deck provider's threat order (`DuelBase` threat tiers already exist for the duel decks). Then "pass
now, Remand the Opalescence later" is scored, and Remand-on-Sprawl competes against it.
* Cost: one extra policy check per later cast in each leaf; no extra search.
* Class: a model change (the playout rule is a heuristic), so lever default OFF, held-out A/B on the decks that hold
  counters (Cyclone, Merfolk's Hexcatcher, Counterspells, Delver), adoption by the USER.

**B. A searched "hold" in the exchange.** Treat the later spells of the turn as further exchange nodes: the window's
pass leaf branches over "counter spell j later" for each later spell j of the active side's continuation. Exact within
the model, but each leaf's continuation must be split at every later cast, which multiplies the window's leaves by the
number of later casts. Only worth it if A's playout rule proves too coarse.

**C. A leaf resource term for a held counter.** Add to `FovScore::res` a value for each unconditional counter the
responder still holds with mana to cast it, scaled by the active side's remaining castable threats. Cheap, but it is a
heuristic weight inside the leaf order and would need tuning per deck; it also cannot tell a Sprawl from an Opalescence
coming this turn. Not recommended as the main fix.

**D. Price the one-turn delay.** For the Opalescence tie, the leaf would need the turn on which each side's position
changes, not only the end state (the win-turn objective already does this for the own-turn search; FovScore's `won`
counts plies only when a side dies). Belongs with the win-probability horizon work, not here.

## 5. Staged plan (when picked up)

1. Census (log only): per AfterCast window where the responder holds an unconditional counter, the active side's later
   casts in the same turn in the real game, and whether the counter was spent earlier on a lower-MV spell.
2. Option A behind `MTG_DUEL_WINDOW_HELD_COUNTER` (default OFF), the policy in `DuelBase` (provider-ordered), applied in
   `FovForecast` step 1 only. Units: a scripted EE turn (Sprawl, then Opalescence) where pass now beats Remand on Sprawl
   with the lever on, and the reverse with it off.
3. Paired duel A/B on Cyclone vs EE and the other counter decks; flips traced to the window decision.

## 6. Not in scope

The pitched-Force-of-Vigor pattern (Cyclone's own-turn search not pricing EE's free end-step FoV) is the deferred
"no end-step digit in the own-turn search" design (`duel-own-turn-search-gaps-eot-and-added-permanents.md`).

## 7. set8 evidence: Force of Vigor at the cycle (s8fix-eefov item 1, 2026-12-29)

**The case.** S8__EE__Cyclone__01 r5 seq 72: in the after-cast window on Unpredictable Cyclone, EE pitched Force of Vigor
on two of Cyclone's lands (`6/0/8/4005/-5000/-16/13 -> 7/0/10/2004/-4993/-73/27`). The Cyclone resolved and the Street
Wraith cycle (2 life, no mana) walked into Emrakul. The set7 answer, in 4 of 6 games, was the Force at the cycle (the real
game's `CycleResponse` window destroys the replacer and the cycle just draws). The window's leaf cannot see that answer for
the reason in section 2: the rest of Cyclone's turn is played with no windows, so the held Force is worth nothing at the
cycle. The replay (`MTG_FOV_DUMP`, record `logs/duel/s8fix-eefov.md` item 1) also showed a SECOND defect that made the
pick noise: the candidates were not compared on paired hidden hands (the keep-conditioning evidence set was read in
zone order; fixed as `MTG_DUEL_NC_KEEPCOND_SORTED`, default ON). After that fix, a land pair can still win the window on
tier alone (Cyclone's next turn is slower), because the pass leaf still cannot hold the Force for the cycle.

**What was built (option A, applied to Force of Vigor at a replaced cycle).** `MTG_DUEL_LEAF_CYCLE_FOV` (default OFF,
`DuelRunner.cpp` `LeafCycleResponse`): while `FovForecast` step 1 plays the rest of the active side's turn, a cycle whose
draw a replacer (`cycle_draw_exile_shared_type_freecast`) would replace meets the responder's Force of Vigor whenever the
responder still holds one it can pay on its state with the turn's and the leaf's responses paid (mana first, else the
pitch). The Force destroys the replacer(s) it may legally target, and its cost joins the leaf's responder record. It is a
playout rule past the window's search (a permitted greedy, like H4's end-step playout), so it needs the duel A/B in
section 5 step 3 and the USER's ruling before it ships.

**Remainders.** Only the rest of the CURRENT turn (step 1); a Cyclone cast in a later forecast turn meets no Force. A
counter held for a later spell (Remand on Opalescence, section 1) is still the general option A, not built. If the A/B
shows the cycle rule helps, the general rule (`MTG_DUEL_WINDOW_HELD_COUNTER`) can reuse the same pattern: a
response hook installed only inside the leaf, saved and restored around `PlayOutFrom`.

## 8. Option A built (s10fix-counterhold, 2026-12-31; record `logs/duel/s10fix-counterhold.md`)

USER 2026-12-31 on Cyclone's Remand: *"Why do forecasts never cast it? That seems to be the first thing to address."*
Built, all **DEFAULT OFF** (model changes: an A/B, then the USER):

* `MTG_DUEL_LEAF_HELD_COUNTER` -- the window leaf (`FovForecast`) installs `duelhook::t_fc_cast_record` on its copy of the
  active side for the rest of X's turn (after the window's own spell) and for X's later forecast plies
  (`LeafCounterResponse`, `src/duel/DuelRunner.cpp`). At each of X's spells the responder's own menu is built; the
  cheapest payable mana counter is cast when `Responder::PlayoutCounters` rates the spell a threat. Remand returns it to
  hand (`ctrlinject::MoveCounteredSpell` with `exch::CounterDest`). The counter's cost is recorded as an owner op on Y.
* `MTG_DUEL_HOLD_PLAYOUT_THREAT` -- the own-turn lookahead's unpinned (rollout) forecast turns counter a threat-rated cast
  with the cheapest mana counter (`Walk`, `src/duel/DuelHold.cpp`); Remand reads the H5 replay, charged by
  `ChargeCtrReplay`. This is what gives a held counter value in the vote, Ponder keep/shuffle and Brainstorm put-back.
* `MTG_DUEL_CYC_REMAND_RANK` -- Cyclone's first Remand keeps a duel rank (keep need 65, bucket tier 92) against an
  opponent list with >= 4 Remand-worthy copies.
* The threat bar (`opresp::PlayoutCounterWorthy`): lethal fixed burn at us; a permanent the opponent's duel class tiers
  T1 or higher; otherwise printed MV >= 4. Known misses: Toxic Deluge (MV 3), Price of Progress, pitch / res-choice
  counters (not cast by the leaf rule).
