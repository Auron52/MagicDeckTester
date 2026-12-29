# Duel responder windows: the value of a HELD counter (design, deferred)

Status: DESIGN, not built (s7fix-ce item 2, 2026-12-29). Code read on `wip/ctl-int12` 46c9f370f. Related designs:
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
