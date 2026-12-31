# s10fix-counterhold: held counters in the forecasts (2026-12-31)

Branch `wip/s10fix-counterhold`, base `origin/wip/ctl-int13i` 240fc0995b. Inference only: no build and no unit-test run.
Every changed TU passes `g++ -fsyntax-only` (`logs/duel/s10fix-counterhold-syntax.sh`, int13i-heldup's flags). No replays:
the set10 binary does not contain this code.

USER (verbatim): *"Why do forecasts never cast it? That seems to be the first thing to address."* (Cyclone's Remand and
Merfolk's Hexcatcher held in hand.)

## 1. The map: where a duel side values its hand against the opponent's future turns

| Site | Code | Is a held counter cast? | Why |
|---|---|---|---|
| Window leaf (`FovForecast`) | `src/duel/DuelRunner.cpp` `FovForecast` (~5698) | **No** (before this change) | Step 1 plays the rest of X's turn (`PlayOutFrom`), then Y's plies, then X's later plies (`RunDuelTurn`). The design says "no response windows inside, as every forecast". The only exceptions are `MTG_DUEL_LEAF_CYCLE_FOV` (Force at a cycle, OFF) and H4 EOT (draws only, OFF). So in a window's *pass* candidate the held counter is never spent later. Pass therefore always scores at or below *counter now*, even on a 1-mana Aura (set7 section 2 of `docs/design/duel-counter-hold-value.md`). |
| Own-turn lookahead, pinned crossings (H3) | `src/duel/DuelHold.cpp` `Walk` + `TurnSolver.cpp` `OppReactionUncoveredPending` (BoundaryFan react axis) | **Yes**, as a searched digit | At a crossing the search pins, each forecast cast offers the counter menu as a searched choice. H5 replays the forecast after a Remand (`ForecastCounterAlts`, charged by `ChargeCtrReplay`). The merfolk branch adds a graveyard-counter replay and the tax-paid fold. |
| Own-turn lookahead, unpinned turns (rollout) | `Walk::Decide` (unpinned branch) | **No** | Policy = PASS. `MTG_DUEL_HOLD_PLAYOUT` (H4, OFF) counters the first live event with the cheapest counter, untargeted. The reaction axis is also folded at a constant-leaf edge (`EchoEdgeFoldHere`: d1 no-leaf passes). |
| Which crossings are pinned in practice | the duel decision's passes | only the FIRST opponent turn | From the R14__Cyclone__EE__02 seq 31 why-record: passes 1-3 were no-leaf with no win, and the committing pass was d1 with a rollout leaf. So the searched crossing is the first opponent turn after the decision. Every later opponent turn is the rollout, which passes. |
| Ponder keep/shuffle, Brainstorm put-back | `AIEngine::BlindChooseDrawSpell` -> `BlindValueFrom` -> `FullSearchLineHybrid`; K samples via `nck::PickOverSamples` | Same as the own-turn lookahead | Each sample runs the same full-line search with the same forecast (`InstallNcKSample`). A Remand that cannot be paid on the first opponent turn (G1 seq 15-16: Ponder at r2 left Remand unpayable on EE's r3), or that waits for a later key spell, is worth 0. Also, the win-turn and samples-won keys barely price a one-turn delay of EE. |
| Opponent forecasts (`PlayForecast`) | the forecast side's own play | n/a | A forecast never models responses from the forecasting side. That is intended: reactions are overlaid on the forecast's events (H3/H5 above). |
| Cyclone put-back / discard rank | `DecisionProviders.cpp` `kCycRemand` = 30 (keep need), `kCycTierRemand` = 50 (bucket) | n/a (a rank) | Remand ranks below every other spell, which is the goldfish rank (Remand has no goldfish use). The duel had no tier for it. |

**Reconciling the two agents.** The merfolk agent ("the lookahead does cast counters") is right for the in-window
crossings: the hold-now crossing, which is the first opponent turn. The cyclone agent ("forecasts/Ponder value a held
counter at 0") is right for every later turn, for the rollout, and for the window leaf. Both statements are true. They
describe different crossings.

## 2. What was built (all DEFAULT OFF; per-job heurarm slots)

**Threat bar (shared):** `opresp::PlayoutCounterWorthy` (`src/ai/duel/OpponentResponses.{h,cpp}`), read through the new
`duelresp::Responder::PlayoutCounters` (the default answers false; `DuelBase` overrides it). It is read directly,
whatever `MTG_DUEL_THREAT_ORDER` says.
1. Lethal fixed burn at the responder: a DirectDamage instant or sorcery that can target a player, not divided and with
   no X, where damage (or landfall damage) is at least the responder's life.
2. A permanent spell that the opponent's duel class (`threat_owner`) tiers: counter it at T1 (`3*kThreatTierStep`) or
   higher; a lower declared tier is not countered.
3. Otherwise: printed MV (plus X) of 4 or more.

Known misses: Toxic Deluge (MV 3), Price of Progress (not a fixed amount).

**A. `MTG_DUEL_LEAF_HELD_COUNTER` (task 2, option A in the window leaf).** `LeafCounterResponse` + `LeafCtrScope` in
`DuelRunner.cpp`. `FovForecast` installs `duelhook::t_fc_cast_record` on its own copy of X (pointer-matched, so X's own
searches and copies are ignored):
- in step 1, after `ResolveStackForDuelWindow` (so the window's own spell is still the candidates' to decide), recording
  into the leaf's `pay`;
- for each later X ply, recording into a fresh `ply_rec`, which is paid on Y's copy right after the ply (before the
  channel's messages).

At each of X's spells:
1. Reconstruct Y's own state (`y_base` + the record).
2. Build Y's real `DuelResponseMenu` at AfterCast, then `DropLockedCasts`.
3. Pick the cheapest-MV option that counters, skipping pitch, discard-hand, res-choice and on-resolve-push options. A
   tax counter is skipped when X can pay the tax.
4. Apply it on X: `pay_active`, `resolve`, then `ctrlinject::MoveCounteredSpell(s, e, exch::CounterDest(o))`. Remand
   goes to the hand, a hard counter to the graveyard.
5. Push a Y owner op (cast to stack, pay, leave to its zone, `resolve_own`, e.g. Remand's draw).

The idle pass stays: nothing is removed from any candidate set. The rule is deterministic, with no clock reads.

**B. `MTG_DUEL_HOLD_PLAYOUT_THREAT` (task 3, the main-phase forecasts / Ponder / put-back).** `Walk` in `DuelHold.cpp`.
It applies only to unpinned (rollout) turns whose menus can hold a counter (`opresp::CounterMenuWindows` & AfterCast):
- A forecast cast that `PlayoutCounters` rates a threat is countered with the cheapest mana counter (no pitch).
- Remand reads the H5 replay, charged by `ChargeCtrReplay`.
- Nothing happens at the after-attackers point or at the end step (that stays H4's).
- Pinned turns are untouched. It is exclusive with `MTG_DUEL_HOLD_PLAYOUT`, which takes precedence when set.

This lever gives a held counter its value in the vote, in the Ponder keep/shuffle chooser and in the put-back chooser,
since all three value lines with this same search.

**C. `MTG_DUEL_CYC_REMAND_RANK` (task 3, Cyclone's rank).**
- New virtual `CycloneProvider::DuelRemandKeep` (the goldfish provider answers false). The `CycloneDuel` override
  returns true when the opponent's printed list holds at least 4 nonland copies that are lock pieces or have MV 4 or more
  (`RemandTargetsInList`).
- Then the FIRST Remand gets keep need `kCycRemandDuel` = 65 (above Selection 60, below a live Deluge 70) and bucket tier
  `kCycTierRemandDuel` = 92 (above the first Eldrazi, below a live Deluge). A second Remand keeps the goldfish rank.
- A Ponder look at a Remand gets 65 when none is in hand (`kAuxRemandLift`).
- The cantrip-rank cache key carries the lift, but only when it is live, so the key is unchanged with the lever off.
- USER card knowledge: Cyclone runs only 4 Remand.

**Lever-off identity:** with the levers off, the hook is never installed, `threat_` is false and `DuelRemandKeep` is
false, so the result is byte-identical. The only always-on code is the added `Responder` virtual and the empty
`ply_rec` check.

## 3. Costs

- **A:** per worthy spell of X inside a leaf: one `GameState` copy, a replay of the record, and one menu build. No
  search is added, so there is no budget charge. It is bounded by X's casts in the leaf's plies; non-worthy spells cost
  one lookup plus the bar.
- **B:** on unpinned turns with a counter in hand, the walk becomes active. That costs a menu build per forecast cast,
  plus one H5 forecast replay per Remand. The replays are the same price a searched Remand already pays: charged to the
  deciding search's finite budget (`ChargeCtrReplay`) and inert at unlimited budget. This is the lever to watch in the
  wall-clock A/B.
- **C:** one decklist scan per readiness or bucket read, with the lever on.

## 4. Repros and expected changes (not run; the set10 binary lacks this code)

| Job | Decision | Now | Expected |
|---|---|---|---|
| R14__Cyclone__EE__02 (set10 G3) seq 36, r4 | Remand on Utopia Sprawl | Remand | **A**: the pass leaf now Remands Opalescence / EE in EE's later plies (T1+), so pass outscores Remand on the Aura. |
| S10__Cyclone__MBurn__00 seq 58, r4 at 3 life | Remand on Light Up the Stage | Remand | **A**: the pass leaf Remands the later Fireblast (lethal 4 at 3 life, and MV 6), so pass is expected. Burn also loses the two sacrificed Mountains. |
| set7 S7 seq 68 / 42 | Remand on Sprawl | Remand | Same class as seq 36 (**A**). |
| set10 G1 seq 15-16, r2 | Ponder shuffles Remand + 2 Islands | shuffle | **B** (+**C**): Remand gains value on rollout turns, and **C** ranks it above Selection in Ponder's keep. Expect a keep, or at least a closer vote. Not certain: the reviewer noted that shuffling to dig for Cyclone is defensible. |
| set10 G4 (R14__EE__Cyclone__02) seq 29-36, r3 | Brainstorm puts back Remand + Cyclone; Ponder shuffles | put back | **C** keeps the first Remand over Brainsurge / Ponder in the put-back; **B** prices it. |

Proposed A/B: arms `{A}`, `{A+B}`, `{A+B+C}` against control, on the small set's Cyclone and Merfolk pairings. Merfolk's
Hexcatcher reaches A/B through the same menu. Wall-clock is reported per arm, with `MTG_PGO=0` on all arms.

## 5. Known remainders

- Inside the leaf, Y's engine copy has no forecast of X, so it may still tap out on its own ply (a mana-holding model
  would be a separate change).
- Pitch counters (Force of Will class), Perplex-style and res-choice counters are not cast by the leaf rule.
- A spell below the window's spell on the stack is not offered.
- The MV bar misses Toxic Deluge. The rule does not judge a card-for-card pitch trade.

## 6. Unit tests (written, NOT run)

`test/unit/test_s10fix_counterhold.cpp` (registered in CMakeLists.txt):
1. The threat bar: Opalescence / EE true via EE's tiers; Sprawl false; Natural Order true; LUtS false; Bolt at 3 life
   true and at 20 false; Fireblast true.
2. The leaf rule via `DuelLeafHeldCounterForTest`: Opalescence is Remanded to EE's hand and Remand is paid; Sprawl
   passes; with one Island there is no counter.
3. The Remand rank: on vs off, first vs second copy, the bucket tiers, and the goldfish provider never lifting it.

The threat walk (B) has no unit test; it needs a forecast fixture.

## 7. USER questions (default taken)

1. **Adopt `MTG_DUEL_LEAF_HELD_COUNTER`?** Default OFF until the A/B.
2. **Adopt `MTG_DUEL_HOLD_PLAYOUT_THREAT`?** Default OFF. It is a playout rule beyond the horizon, and it is the lever
   that gives Ponder and the put-back their counter value.
3. **The threat bar:** T1+ declared, lethal fixed burn, else MV >= 4.
   - Consequences: EE's first Sterling Grove (T0) and Opalescence / EE / Wave (T1) are countered. Presence (T2+20) and a
     card-less O-Ring are not. Merfolk lords are countered (T1, T0 under MER2). Toxic Deluge (MV 3) is not.
   - Default: as built.
4. **Cyclone's duel Remand rank:** 65 for the first copy, against an opponent with >= 4 copies of MV 4+ or lock pieces.
   Default OFF (a USER-owned order).
5. Related: the 12-31 Ponder ruling (heuristic hints from the discard model; maybe 12 futures instead of 8) would
   compose with **C**. C is exactly such a hint. The futures count is not touched here.
