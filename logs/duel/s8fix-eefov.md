# set8 review fixes, group `eefov` (Enchanted Evening side of Cyclone vs EE)

Branch `wip/s8fix-eefov`, off `origin/wip/ctl-int12` f8d8f09d1. Source review: `logs/duel/set8-review/Cyclone-EE.md`.
Traces are from the set8 binary (`build/scratch/duel/set8/mtg.kab`). Inference only: the changed files passed
`g++ -fsyntax-only` with ctl-int11's compile flags (`build/scratch/s8fix-eefov/syn/syntax.py`). Nothing was built, and no
unit test was run. The parent's combined build has to run `test/unit/test_s8fix_eefov.cpp` (new, registered in
CMakeLists.txt) and the repros below. Single-game replays on the set8 binary (MTG_FOV_DUMP=1) are listed per item.

Manifest entries (`build/scratch/duel/set8/manifest.json`): S8__EE__Cyclone__00 gi 9720, __01 seed 10300022 / gi 9721;
S8__Cyclone__EE__01 seed 10310022 / gi 9721, __02 gi 9722.

| item | verdict | change | kind / default |
|---|---|---|---|
| 1a FoV on two lands (EE__Cyclone__01 seq 72): unpaired samples | defect: the keep-conditioned hand changed when a candidate moved a stamped land to the graveyard | `MTG_DUEL_NC_KEEPCOND_SORTED`: ConditionedHand orders its evidence set by card number | sound pairing fix, **DEFAULT ON** |
| 1b same window: a held Force is worth nothing in the leaf | model gap (duel-counter-hold-value.md) | `MTG_DUEL_LEAF_CYCLE_FOV`: inside the window leaf, the rest of X's turn lets Y answer a replaced cycle with Force of Vigor on the Cyclone | playout-rule model change, **DEFAULT OFF** pending A/B |
| 2 FoV window passes at declare attackers, kills the same Curators at end step (Cyclone__EE__01 seq 72/75) | ITEM2_VERDICT | ITEM2_CHANGE | ITEM2_KIND |
| 3 EE casts Opalescence #2, not FoV on the resolved Cyclone (EE__Cyclone__00 seq 43-44) | defect: no forecast counterfactual for an Opalescence-animated noncreature | `MTG_DUEL_FC_ALT_ANIMATED`: MakeForecast's alt skip reads the printed card type | completeness, **DEFAULT ON** |
| 4 Wave exiles own Sterling Grove, then itself, on a non-lethal turn (Cyclone__EE__02 seq 99-100) | tie-order defect | `MTG_EE_WAVE_ATTACK_BACK`: a Wave reset that forfeits the Wave's attack sorts behind the idle pass | ORDER only (provider), **DEFAULT ON** |

---

## 1. Force of Vigor on two of Cyclone's lands in the after-cast window (S8__EE__Cyclone__01 r5 seq 72)

**Replay r1** (set8 binary, `MTG_DUEL_STOP_AFTER_ROUND=5 MTG_FOV_DUMP=1`, `build/scratch/s8fix-eefov/r1/`): it reproduces
the decision byte for byte. `window after-cast: Force of Vigor (pitch Enchantress's Presence) -> Cascade Bluffs, Mountain
[options=7 leaves=64 keys 6/0/8/4005/-5000/-16/13->7/0/10/2004/-4993/-73/27]`. The 64 leaves are 8 determinisations x
(pass + 7 Force targets). Per-option sums over the 8 dets:

| option | keys (outcome/won/tier/clock/clock2/board/life) |
|---|---|
| pass | 6/0/8/4005/-5000/-16/13 |
| Steam Vents | 6/0/8/3003/-5000/-80/21 |
| Cascade Bluffs + Mountain (chosen) | 7/0/10/2004/-4993/-73/27 |
| Steam Vents + Cascade Bluffs | 7/0/8/1008/-5000/-154/32 |
| Cascade Bluffs | 7/0/8/1008/-5000/-161/33 |
| Mountain + Mountain | 6/0/8/14/-5000/-168/24 |

**Mechanism, two defects.**

(a) **The candidates were not compared on paired samples.** Inside one determinisation, the hidden hand of Cyclone's
side was the SAME for pass and for "Steam Vents" (a fetched land, not stamped), and DIFFERENT for every option that
destroyed Cascade Bluffs or a Mountain (lands played from hand, stamped `m_priv_hand`). Example, det 3 (leaves 24-31):
pass's hand walked the cycle into Emrakul + Ulamog (EE dead, `0/...`), while the lands options drew hands like
`Steam Vents, Island, Street Wraith, Myriad Landscape, Scalding Tarn, Xander's Lounge` and survived. The cause is
`nckeep::ConditionedHand` (`src/duel/NcKeepCond.cpp`): its evidence set M (the cards that left the kept hand into public
zones) is collected in ZONE-SCAN order (battlefield, graveyard, exile, stack, known hand), and the trial cache key and
the trials' draws (`mi`) read M in that order. Destroying a stamped land moves it from the battlefield to the graveyard,
which reorders M, which changes the key and every trial. Common random numbers broke exactly between the candidates
being compared. The window then picked the lands by ONE determinisation's outcome (6 -> 7). This is the remainder that
`logs/duel/s8fix-wwh.md` named.

(b) **A held Force is worth nothing in the leaf** (`docs/design/duel-counter-hold-value.md` section 2). `FovForecast`
plays the rest of Cyclone's turn with NO response windows (`duelhook::t_cycle_response` is installed only on a side's
real turn). So pass's leaf never lets EE answer the Street Wraith cycle with the Force, the real game's CycleResponse
window and the set7 answer in 4 of 6 games. Spending the Force on anything with a tempo effect is at least as good as
keeping it. Even when paired, the land options can win on tier (8 -> 10: Cyclone's next turn is slower), and pass has
no way to show the cycle answer.

**Fixes.**
- (a) `MTG_DUEL_NC_KEEPCOND_SORTED` (`NcKeepCond.cpp` ConditionedHand, after M is collected): M is sorted by card number.
  The posterior reads M only as a set, so the distribution is unchanged; the trial set becomes a function of the evidence
  SET, and every candidate of a window is scored on the same hidden hands. **Sound (a pairing fix), DEFAULT ON**, `=0`
  restores the zone-scan order. It is a play change wherever keep conditioning is on (every NC duel; the sampled hands of
  any decision whose state has stamped public cards are re-drawn), so duel GT moves through the normal accept flow.
- (b) `MTG_DUEL_LEAF_CYCLE_FOV` (`DuelRunner.cpp` `LeafCycleResponse`, installed in `FovForecast` step 1): while the leaf
  plays the rest of the active side's turn, a cycle whose draw a replacer (`cycle_draw_exile_shared_type_freecast`,
  Unpredictable Cyclone) would replace meets the responder's Force of Vigor when the responder still holds one it can pay
  (mana first, else a pitch) on its state at X's turn start with this turn's and this leaf's responses paid. The Force
  destroys the replacer(s) it may legally target (`FovTargetClasses`, at most 2) and its cost joins the leaf's responder
  record, which Y's copy pays after the ply. Only that ply: a Cyclone cast in a later forecast turn is not covered.
  **A playout rule (past the window's search, like the leaf's RulePlan blocks and W3-HOLD H4), so a model change: DEFAULT
  OFF** until a held-out duel A/B (EE vs Cyclone both seats, plus EE vs the other small-set decks, since EE's after-cast
  windows run in every EE game) and the USER's ruling. It is option A of `duel-counter-hold-value.md`, widened from a held
  counter to a held Force of Vigor (section 7 there).

**set8 seqs it should change.** (a) S8__EE__Cyclone__01 r5 seq 72 (re-paired: by the paired sums pass ties "Steam Vents"
on outcome, so the 6 -> 7 lead of the land options was noise; the decision may still go to a land pair on tier); every
FoV/Wave/response window whose candidates move stamped cards. (b), lever on: the same window should keep the Force, then
meet the r5 Wraith cycle with it (the review's expected line).

**Unit tests (`test_s8fix_eefov.cpp`, "item 1").** (a) a kept-7 side with two stamped Forests played; the same 60 seeds
draw the same hidden hand whether the first Forest is on the battlefield or in the graveyard. (b) `DuelLeafCycleFovForTest`:
the pitched Force destroys the Cyclone and leaves the Island, the Force and the pitched Presence leave Y's hand; with 4
untapped Forests the Force is paid with mana (Presence stays); no Force in hand or no Cyclone on board: no cast.

**Repro the build must confirm.** S8__EE__Cyclone__01 (seed 10300022, gi 9721), `MTG_DUEL_STOP_AFTER_ROUND=5
MTG_FOV_DUMP=1`: in the r5 after-cast window, every pass leaf and the leaf of each Force option in the same det print
the SAME x0 hand (compare the `hand=[...]` of leaves 8k .. 8k+7). Then the same with `MTG_DUEL_LEAF_CYCLE_FOV=1`: the pass
leaves of the dets where Cyclone cycled show the Cyclone gone from x1 instead of the walk's Emrakul / Ulamog, and the
window should choose pass.

---

ITEM2_SECTION

---

## 3. EE casts a second Opalescence instead of Force of Vigor on the resolved Cyclone (S8__EE__Cyclone__00 r4 seq 43-44)

**Does the forecast model Cyclone's walks? Yes, at sorcery speed.** The EE turn's forecast of Cyclone's next round
(`[duel-dev] ... round=4 by=A life=16 turns=1 [burn=0 atk=1 perms=8 extra=1:atk=1] cpu_ms=2857`) reads `extra=1`: Cyclone
cycles in its own main, the walk casts Emrakul, Emrakul's cast trigger gives the extra turn. What it does NOT model is
the instant-speed walk at EE's end step (a turn earlier). `cards.json` says so for Street Wraith / Curator: "Instant-speed
cycling on the opponent's turn collapses to our main phases" (PROVISIONAL ledger Q7). That remainder is the deferred
own-turn-search end-step design (`duel-own-turn-search-gaps-eot-and-added-permanents.md`); not changed here.

**Mechanism of the wrong pick.** The forecast line carries NO `alt#` entry for the Cyclone. `MakeForecast`
(`DuelRunner.cpp` ~5060) builds a counterfactual "Y without permanent p" for each noncreature nonland permanent, and for
a creature only when the forecast burns us (`(p.card.IsCreature() || p.is_animated) && (!burns || p.is_token)` -> skip).
EE's own Opalescence animates Cyclone's Unpredictable Cyclone (a 5/5), so the skip read it as a creature and built no
alternative. The lookahead picks a forecast per line by the first missing alt (DuelChannel.cpp ~4100). With no alt for
the Cyclone, a line that hard-casts Force of Vigor on it read the very same "Cyclone walks into Emrakul" forecast as a line
that ignores it. Every world was no-win, and the tie went to Opalescence #2.

**Fix (`DuelRunner.cpp` `ForecastAltSkipsAsCreature`, declared in DuelChannel.h).** The skip reads the PRINTED card
(`CardDatabase::LookupCached(p.card)->card.IsCreature()`). A permanent that is a creature only by another effect
(Opalescence, a manland's animation, a Wave under Opalescence) keeps its counterfactual. Lever
`MTG_DUEL_FC_ALT_ANIMATED` (EnvOn default true; `=0` restores the old skip).

**Class.** Completeness (one more LAZY alternative, played only when a line removes that permanent; nothing pruned).
Default ON. It is a play change: it moves forecasts wherever an Opalescence/Enchanted Evening deck faces animated
noncreatures (EE vs Cyclone, EE vs Stompy's artifacts, the EE mirror), so the GT moves through the normal accept flow.

**set8 seqs it should change.** S8__EE__Cyclone__00 r4 seq 43-44 (FoV on the Cyclone, or at least a different vote).
Possibly any EE round with Opalescence out against Cyclone (EE__Cyclone__01 r5+, Cyclone__EE__01 r8).

**Unit tests (`test_s8fix_eefov.cpp`, "item 3").** Animated Cyclone (`is_animated`, printed artifact) -> no skip; a
Curator (printed creature) -> skip; an unanimated Cyclone -> no skip.

**Repro the build must confirm.** S8__EE__Cyclone__00 (gi 9720), `MTG_DUEL_STOP_AFTER_ROUND=4`: the r4 A `[duel-dev]`
line lists an `alt#<cyclone>` entry, and the turn's vote no longer reads all-no-win with Opalescence #2 (expected: Force
of Vigor on the Cyclone, hard-cast or pitched). `=0` reproduces the set8 line.

---

## 4. Wave exiles EE's own Sterling Grove, then itself, on a non-lethal turn (S8__Cyclone__EE__02 r7 seq 99-100)

**Mechanism.** seq 99, the `[search]` re-solve: `pass 4, 4 scored; chose no cast (win T8)` with every option at
`v=-1` (the self-blinks are eval -1 since s7fix-ee item 4). seq 100: all 8 NC-K worlds proposed
`{30:Parallax Wave #am45 #victim31 #sacsrc31}` at win T8. The turn was not lethal and every line read T8. The idle pass is
APPENDED after every enumerated plan (`AppendSwlIdlePass`), and `FSLineWin`'s first-reacher rule keeps the first plan
to reach the best turn, so the self-blink kept the root. The existing guards miss it:
- v12 item 4 (`IdleBeforeNegativeWinner`) moves the pass ahead only of a negative-value `wins_this_turn` plan (the
  lethal turn).
- `EnchantedEveningDuel::SelfHarmPlan` (MTG_EE_SELF_HARM_BACK) orders back blink-INERT own targets, and it excludes the
  Wave itself and Sterling Grove on purpose: those blinks reset the Wave.

The reset made the Wave a new, summoning-sick object, so EE attacked with two Presences (6) instead of 10 (USER 12-24:
EE attacks with the animated Wave every turn while the combo is live).

**Fix (`src/ai/duel/EnchantedEveningDuel.cpp` `WaveAttackForfeitPlan`, `PlanMoveOrderBack`, `IdlePassBeforeBackTier`).**
A plan in which a Wave that CAN attack this turn (`CanAttackFull`: animated, untapped, not summoning sick) exiles itself
or our own shroud granter (`grants_other_enchantments_shroud`, Sterling Grove) gets `move_tier -1`, so it sorts last and,
through `IdlePassBeforeBackTier` -> `BackTierBehindIdlePass`, behind "do nothing more". An exact tie now keeps the attack.
The loop sweep pin (`kWaveLoopSweepPin`) is untouched. A Wave that cannot attack anyway (no Opalescence, summoning sick,
already tapped) is not ordered back. Not applied under human play or `DecisionUnpruned`. Lever
`MTG_EE_WAVE_ATTACK_BACK` (default true; `=0` = the int12 order).

**Class.** ORDER only, in the provider (USER: provider heuristics may order). Every plan stays. A reset that the search
scores strictly better (a Wave about to fade out, a lethal it enables, a sweep it dodges) still beats the pass. Default ON,
like MTG_EE_SELF_HARM_BACK. It moves EE's play on non-lethal Wave turns (play change, normal GT accept).

**set8 seqs it should change.** S8__Cyclone__EE__02 r7 seq 99-100 (no self-blink; the Wave attacks, A 11 -> 1 rather
than 5). The same pattern in set7 EE__Cyclone__02 seq 75.

**Unit tests (`test_s8fix_eefov.cpp`, "item 4").** The predicate: Grove target or self target with an attack-ready
animated Wave -> true; a Presence target, the loop pin -> false; a summoning-sick Wave, no Opalescence, a tapped Wave ->
false. Enumeration through the provider: the Grove-target and self-target plans carry `move_tier -1`, a sick Wave's plan
carries 0, and no self-target plan exists while the Grove is out (shroud).

**Repro the build must confirm.** S8__Cyclone__EE__02 (gi 9722), `MTG_DUEL_STOP_AFTER_ROUND=7`: B's r7 shows no
`#victim31 #sacsrc31` / Grove-target Wave activation in the NC-K proposals, and B's attack includes the Wave. `=0`
reproduces set8.
