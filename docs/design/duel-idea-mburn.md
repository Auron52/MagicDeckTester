# Midrange Burn in 1v1: per-card audit, fixes and cost drivers (idea-mburn, 2027-01-02)

Idea agent `mburn`, branch `wip/idea-mburn` off `wip/ctl-int13ke` (9e201dfc89). Inference only: no build, no game runs.
The code changes pass `g++ -fsyntax-only` through the small-job lane. Sources read:
- the set10 and set11 reviews (`logs/duel/set1{0,1}-review/*MBurn*.md`);
- the fix records `s7fix-burn`, `s8fix-burn`, `s8fix-burn2`, `s11fix-burn`, `s11fix-sb`, `s11fix-vote2` and
  `midburn/{audit,findings}.md`;
- `logs/duel/set11-review/FIX-QUEUE.md`, which has no MBurn items;
- the set8, set9 and set11 `batch.err` and `*_duel.json` traces;
- `src/ai/duel/{MidrangeBurnDuel,BurnDuel,OpponentResponses,DeckPrunes}`, `src/ai/NcK.h` and `src/core/GameEngine.cpp`.

Card facts come from `src/cards/data/cards.json` (checked for all 15 cards). The list is 4 Bolt, 4 Chain, 4 Searing Blaze,
4 Rift Bolt, 4 Skewer, 4 Swiftspear, 2 Price of Progress, 2 Fireblast, 2 Incinerator, 3 Chandra, 2 Magma Jet,
1 Lavamancer, 2 Light Up the Stage, 18 Mountain and 4 Fiery Islet. It has no fetch and no shock: its only life costs are the
Islet tap (1 life) and Fireblast's two Mountains.

## 0. Summary

**Most MBurn play defects the reviews found are already fixed or have a lever built.** Set11 ran int13j; int13k-b..e
fold the s11fix/s12fix branches. What is still open for MBurn, ranked by value to the current 5 decks:

| rank | idea | kind | status here |
|---|---|---|---|
| 1 | **The window's pass branch is scored by a starved copy** (item A). One root cause behind three MBurn window misplays: the end-step Fireblast, the 1+1 Blaze, and the Islet sacrifice | budget re-price (not lossy) | design |
| 2 | **Main 2 on a no-win plateau falls to `plan.value`** (item B), which sacrifices both Mountains (Fireblast + Incinerator all-in, twice) | ORDER among exact ties | design |
| 3 | **Landfall card in an off-turn window only when it kills now** (item W1; s11fix-sb USER question 3) | lossy restriction, OFF | **coded + unit test** |
| 4 | **Burn target ORDER (H8) against mana elves and lords** (item C): a provider order hook, in place of or beside the must-kill prune | ORDER (OFF) | design |
| 5 | **Fiery Islet sacrifice priced by mana** (item D): a mana-aware hand-burn term in `DefenderLeaf` (the sound route s11fix-burn named) | valuation change (USER) | design |
| 6 | **Cost** (section 3): MBurn's CPU is its forecasts of Cyclone (88%) and EE (75%); the s12fix Cyclone-forecast levers are MBurn's biggest lever. A staged-card repeat-vote loop cost ~900 s in set11: the source is fixed in int13k, and R1 (a loop backstop, ON) is coded here. The "+1,737 s" growth is attributed | cost | attribution + **R1 coded (ON)** |

## 1. Per-card audit against EE, Stompy, Merfolk and Cyclone (current state at int13ke)

"FIXED" means on int13ke, with the fix record named. A (job, seq) is the set10/set11 evidence.

| card / decision | vs EE | vs Stompy | vs Merfolk | vs Cyclone | status |
|---|---|---|---|---|---|
| **Burn target, face vs creature** (Bolt, Chain, Skewer, Rift, Jet, Fireblast) | face is right (EE has few creatures until Opalescence; O-Ring 3/3 under Opal is a Blaze target, S11__MBurn__EE__01 seq 71) | **mana elf kill while Stompy is in NO range**: Skewer face with Fyndhorn alive (S11__Stompy__MBurn__00 seq 36, nearly lost); Chain face with Mystic out (S11__MBurn__Stompy__01 seq 13, S11__Stompy__MBurn__01 seq 11) | lords: Chain on Lord ok; Bolt the Speakers (S11__MBurn__Merfolk__01 seq 26/34) | face (Curator only matters as a blocker) | searched (every pin keyed). Must-kill list `MTG_DUEL_MBURN_MUSTKILL` OFF (USER item 10). Forecast gap behind the Stompy misses: Worldly Tutor at our end step, FIXED by s11fix-fcast item 2 (`MTG_DUEL_FC_EOT_WINDOW` ON). **Open: item C (ORDER)** |
| Searing Blaze (own turn) | self-target for the lethal prowess point is right (S11__EE__MBurn__00 seq 50) | landfall on Mystic (good) | held past landfall on a tie (S11__MBurn__Merfolk__00 seq 31, 47) | landfall + Chain dominated line (S11__MBurn__Cyclone__00 seq 51) | FIXED: s11fix-burn item 1 `MTG_SPARE_INSTANT_NOWMODE` ON; s11fix-sb item B `MTG_DUEL_RULE_BLOCK_REACH` ON (the phantom T4) |
| Searing Blaze (off turn) | - | - | 1+1 on an Image-Mistbinder kept Burn alive (S11__MBurn__Merfolk__00 seq 54): good | **1+1 into open blue mana, Remanded, recast 3+3** (S11__Cyclone__MBurn__01 seq 62) | **Open. W1 coded (OFF)**; root cause = item A |
| Light Up the Stage staged cards | the Islet left to expire (S11__MBurn__EE__01 seq 52) | - | - | **staged Bolt left to expire: decided the game** (S11__MBurn__Cyclone__01 seq 43/46) | FIXED: `MTG_EXPIRING_LAND_TIE`, `MTG_EXPIRING_SPELL_TIE` (both ON). Repeat-vote loop: FIXED (section 3b) |
| LUtS vs land-drop order | - | hand Mountain played in main 1, LUtS then exiled 2 Mountains (S11__MBurn__Stompy__00 seq 76-83, minor) | - | LUtS dig vs Rift suspend on 1 land (S11__MBurn__Cyclone__01 seq 20) | the provider's `LandPlanTieKey` already says "after a self-paid LUtS". The split comes from the main-1 land-only vote plus a main-2 search on one world (`MTG_NCK_MAIN2`, USER lever OFF) |
| Fireblast | PoP + Fireblast lethal (good) | **end-step Fireblast on 2 TAPPED Mountains** (S11__MBurn__Stompy__00 seq 39); **all-in to 0 lands** by `v=2200` (S11__MBurn__Stompy__01 seq 24, S11__Stompy__MBurn__01 seq 40) | - | - | end-step: `MTG_DUEL_EOT_SACBURN_DEFER` built OFF (s11fix-sb item 2, USER Q, recommended ON). All-in: **item B**. Islandized Mountain rule: FIXED (midburn #6) |
| Chandra, Torch of Defiance | - | - | -3 on a real Master (S11__Merfolk__MBurn__00 seq 51): good | stranded on 1-2 lands (keeps) | +1 / -3 searched; attacks on her: FIXED (midburn #4/#5). Open, rare: the -7 emblem is face-only (`SpellCastEmblemTarget`); Burn's own turn does not foresee attacks on her (`LookaheadOpponentCombat` attacks the player) |
| Chandra's Incinerator | - | 6/6 not blocking Ghalta at 12 (S11__Stompy__MBurn__00 seq 64, minor) | no block at 3 life vs 17 power (fine) | - | cost reduction + trigger targets searched; `MTG_INC_ORDER_AXIS`. Open, low: responder casts on the opponent's turn fire no Incinerator trigger (definition-less projection) |
| Grim Lavamancer | exiled by the Wave loop (correct rules) | finisher with self-Blaze (S11__MBurn__Stompy__00 seq 106) | - | - | own turn searched; off turn kill-only (split kills dropped: stage-3 lever not built); AfterCast when threatened: FIXED (midburn #9) |
| Price of Progress | PoP for 0 not seen any more; held with 0 nonbasics (S11__EE__MBurn__00 seq 32-36) | n/a (Stompy has only Turntimber) | end-step PoP for 8 through an MDFC land (S11__Merfolk__MBurn__01 seq 123) | - | own turn + end step offered (midburn #8; s8fix-burn item 1). Plan value counts only the opponent's half (ordering only) |
| Magma Jet scry | - | bottoms Jet, keeps Bolt after the elf kill (S11__Stompy__MBurn__01 seq 22): good | - | Jet Remanded while tapped out (fine) | off-turn scry FIXED (midburn #7). The scry PICK/ORDER prune has no "we need removal" term (proposal, H8 family) |
| Skewer spectacle | - | Skewer face with Fyndhorn alive (row 1) | spectacle Skewer wasted at full cost in the r3 Blaze hold (fixed with NOWMODE) | - | spectacle tracked at every damage site |
| Rift Bolt suspend | suspend valued (s10fix-nowin item 2) | - | - | suspend vs LUtS dig (above) | upkeep target: s8fix-burn2 2a; `MTG_DUEL_SUSPEND_KVOTE` |
| Fiery Islet | T1 Mountain rule holds in every set11 game (`MTG_DUEL_MBURN_T1_MOUNTAIN` ON) | - | **end-step sacrifice at 2 lands holding Chandra x2** (S11__MBurn__Merfolk__01 seq 44/58, S11__Merfolk__MBurn__01 seq 60) | - | lossy guard `MTG_DUEL_WINDOW_SACDRAW_SURPLUS` OFF (USER Q). **Sound route: item D**; root cause: item A |
| Swiftspear | haste main-1 casts every time (s8fix-burn item 3 holds) | - | main-2 Swiftspear lost 1 damage (S11__Merfolk__MBurn__00 seq 19-23) | - | the main-2 case is the land-only / main-2 split (`MTG_NCK_MAIN2`) |
| Life / pain vs aggro | Islet held all game when PoP was live (good) | - | Burn at 1 skips the Islet-paid Skewer (S11__Merfolk__MBurn__01 seq 123): correct | - | the Islet tap is priced by WP-L / `MTG_DUEL_LIFE_TIE`; no fetch or shock in the list |
| Mulligans / bottoms | mulligans a 3-land, 4-burn 7 in both seats, keeps a 1-land 6 | Fireblast/Jet bottoms differ by seat | **3-land 7 to 5, and once bottoms a land to keep a 1-lander** (S11__Merfolk__MBurn__01 seq 2-4) | same 7 kept | USER-owned (keep table; no hand-written keep rules). Data only |

**Opponent-side defects that decided MBurn games** (they belong to the opponent's fixer; listed so they are not lost):
- S11__Stompy__MBurn__00 seq 45: Terastodon left Burn's two Mountains (s11fix-sb item 1: R1 read, no change; USER Q5).
- S11__MBurn__Stompy__00 seq 29: the Fyndhorn chump (`MTG_DUEL_LEAF_CLOCK_HORIZON`, USER lever).
- S11__Cyclone__MBurn__01 seq 64: Remand on a non-landfall Blaze (counter-hold value, OFF levers).
- EE's forecast under-states Burn's prowess + Fireblast burst (S11__MBurn__EE__00 r2/r3: forecast 0 and 2 against 7 and 12).

## 2. Ideas (mechanism, effect, soundness, files, validation, risks)

### A. The window's pass branch is scored by a starved forecast copy (rank 1; design)

**Mechanism.** The responder scores "cast now" against "pass" with `FovForecast` keys
(`src/duel/DuelRunner.cpp`, `FovForecast` / `FovForecastMs`). In the pass branch, the value of the held card shows only if
OUR next turn, played by a forecast copy at the WINDOW price, re-finds the better use. That price is
min(20, PlayBudgetMs / (fc_n x 2 x fov_turns)) virtual ms per decision, about 1-3 ms here (s11fix-sb item C). The "now"
branch is applied exactly. Three set11 MBurn misplays have this one shape, and each got its own one-option patch:

| seq | now vs pass keys | the held card's real use | patch |
|---|---|---|---|
| S11__MBurn__Stompy__00 seq 39, end-step Fireblast on a sick Archdruid | pass `8/0/13/10` vs cast `8/0/15/-55` | tap the Mountains for {R}{R} on our turn, then Fireblast | `MTG_DUEL_EOT_SACBURN_DEFER` (OFF) |
| S11__Cyclone__MBurn__01 seq 62, 1+1 Blaze on an unblocked 4/4 | `8/0/16/0/27 -> 11/6/16/0/30` | 3+3 Blaze after our land drop | W1 below (OFF) |
| S11__Merfolk__MBurn__01 seq 60, Islet draw at 2 lands | `8/0/8/19/.. -> 8/0/8/20/..` | a land for Chandra | `MTG_DUEL_WINDOW_SACDRAW_SURPLUS` (OFF) |

**Fix (budget re-price, not lossy).** Score the pass branch's FIRST own-turn ply (our next turn) at the side's normal
per-decision price instead of the window price. Charge the difference to the window's budget, so the 60 s per move cap and
`MTG_DUEL_FC_*` accounting still hold. The "now" branch's own next turn gets the same price, so the two branches stay on
common random numbers. This changes only how much search our next turn gets inside the window scorer. At unlimited budget
it is identical, so it passes the completeness rule. It cuts no forecast: each forecast gets more search, not fewer
forecasts or turns.
- Files: `src/duel/DuelRunner.cpp`, the `FovForecast` Y/X ply loop and `FovForecastMs`. Add a per-ply price argument:
  ply 0 of the responder's side = `PlayBudgetMs`-derived, the rest unchanged. Flag `MTG_DUEL_FOV_OWNTURN_PRICE`, OFF until
  measured (it moves window decisions).
- Expected effect: all three rows above should flip to pass without any of the three one-option patches, and the
  lossy patches could then be retired ("delete, don't lever"). CPU: one fuller own-turn search per fov_k forecast per
  window candidate. Windows were 5% of set9 CPU, and most MBurn windows offer 1-2 options. Estimate +10-30% of window CPU,
  to be measured.
- Validation: replay the three seqs (stop rounds 3, 5 and 5; the jobs are in `build/scratch/duel/set11/manifest.json`)
  and expect pass at each. Then an A/B on the MBurn pairings (both seats, held-out deals), plus a window CPU count from
  `[duel-resp]` lines.
- Risk: the fuller ply can now prefer HOLDING a card that the old starved copy would have fired at once (Lavamancer end-step
  shots). That is the intended direction, but the A/B must watch MBurn's damage per game.

### B. Main 2 on a no-win plateau: prefer the line that keeps lands (rank 2; design)

**Mechanism.** When main 1 plays land-only and main 2 is a one-world `SolveWithLookahead`, a plateau where every row reads
`no win` with the same leaf falls to `plan.value`. For Burn, the top `v` is "tap both Mountains, sacrifice them to
Fireblast, cast Incinerator": `v=2200` in S11__MBurn__Stompy__01 seq 24-25 and S11__Stompy__MBurn__01 seq 40-41. Burn ended
on 0 lands with Chandra, Lavamancer and PoP stuck in hand, and lost both games. The vote had rated that line 1/8 (below
land-only), or had not made it a candidate at all. The spare-instant order cannot catch it: the plan minus its instant
(Incinerator alone) is not an affordable plan, so no yield key exists.

**Fix shape (ORDER among exact ties).** In SWL's root order, among rows that tie on every measured key, rank a plan that
sacrifices lands for a non-lethal payoff after one that does not, then fall back to `v`. This follows the same premise as
the tie orders the USER accepted: keep what the search measured as worth nothing to spend. Candidate key: lands sacrificed
by the plan (Fireblast's alternative cost, Shard Volley).
- Files: `src/ai/NcK.h` (a `LandsSacrificed(plan)` pure helper beside `CommittedFutureDamage`), read in
  `TurnSolver.cpp`'s SWL root ranking next to `fut_dmg_swl`.
- Flag: `MTG_SWL_NOWIN_LAND_KEEP`, OFF, because it moves play.
- The real fix is `MTG_NCK_MAIN2` (main 2 voted over the K worlds). It is a USER lever and stays OFF; this key is the
  narrow part that still applies when it is off.
- Validation: replay S11__MBurn__Stompy__01 r3 A and S11__Stompy__MBurn__01 r3 B, and expect Burn to keep both Mountains
  (Lavamancer or Magma Jet → Archdruid). Then an A/B on MBurn vs Stompy and vs Merfolk. The d8 b0 check on the slower
  games: a real lethal all-in (PoP + Fireblast at exact lethal, S11__MBurn__EE__00) is a WIN row, never a tie, so it is
  unaffected.
- Risk: a deliberate all-in that wins only in expectation beyond the horizon. The reviewer called the line "a defensible
  gamble", and on an exact tie the search gave no evidence for it.

### W1. A landfall card in an off-turn window only when it kills now (rank 3; CODED, default OFF)

This answers s11fix-sb USER question 3, which was never built. `opresp::LandfallWindowCastAdmitted`
(`src/ai/duel/OpponentResponses.{h,cpp}`) is read in `PairedBurnOptions`. For an ENGINE responder with
`MTG_DUEL_WINDOW_LANDFALL_HOLD=1`, a card whose `landfall_damage > damage` (Searing Blaze: 3 against 1) is offered on the
other side's turn only when at least one of these holds:
- the landfall mode is live for us (`LandEnteredUnderControlThisTurn(X, 1)`);
- the 1 damage is face-lethal;
- the creature target dies now: `Lethal(X, p, 1)`, `DiesWhenTargeted` (a Phantasmal Image copy), or a blocked attacker
  after blockers. These are the same three reads `CreatureTargets` uses.

A human responder is never restricted, and Lightning Bolt, Magma Jet and Fireblast are untouched (`landfall_damage` 0).
- Effect on the evidence: S11__Cyclone__MBurn__01 seq 62 (an unblocked attacking 4/4 Curator, Cyclone at 10) is no
  longer offered, so Burn keeps Blaze for its r6 landfall. S11__MBurn__Merfolk__00 seq 54 (the Image-Mistbinder, which
  saved the game) is still offered.
- Soundness: **lossy** (a 1-point chip can matter in a race), so it is OFF, and adopting it needs an A/B plus the USER.
  Item A is the sound fix for the same seq. If A lands and fixes seq 62, delete W1 rather than keep it as a lever.
- Test: `test/unit/test_idea_mburn.cpp` (predicate truth table, Searing Blaze / Bolt card data), registered in
  `CMakeLists.txt`.
- Repro: S11__Cyclone__MBurn__01, stop round 5, `MTG_DUEL_WINDOW_LANDFALL_HOLD=1`, expect no Blaze at Cyclone's
  after-blockers window (seq 62); with the flag off the play is byte-identical.

### C. Burn target ORDER against mana elves and lords: H8 as an ORDER (rank 4; design)

**Status.** Every opposing creature is a searched pin, and the only provider hook is the must-kill RESTRICTION
(`MTG_DUEL_MBURN_MUSTKILL` OFF; `DeckPrunes.h` `BurnMustKillName`). USER item 10: hitting a creature like Curator rather
than the face is usually very bad. The open reviewer question is whether a lone mana elf in Natural Order range is an
exception. **No order hook exists**: which target pin comes first is fixed by `FixedBurnCandidates`' enumeration (face
first), and that order decides exact ties and which pins a budget-cut enumeration reaches.

**Fix shape.**
- Add `DecisionProvider::FixedBurnTargetRank(const GameState&, int caster, const CardDefinition&, const Permanent*)`,
  default 0 (identity). Apply it as a stable sort of `FixedBurnCandidates`' pins, ORDER only.
- `MidrangeBurnDuel` overrides it with H8:
  - a creature on the must-kill list (Stompy's lone mana elf while Stompy has ≤ 2 lands, a Merfolk lord or Hexcatcher,
    an Image copying one, a Lavamancer) ranks BEFORE face;
  - everything else ranks after face, as USER item 10 says.
- Nothing is removed, so the search still picks face when it measures face better.
- Files: `src/ai/DecisionProvider.h`, the candidate builder beside `FixedBurnCreatureTargetAdmitted`, and
  `src/ai/duel/MidrangeBurnDuel.{h,cpp}` reusing `deckprune::BurnCreatureTargetAdmitted`. Flag
  `MTG_DUEL_MBURN_TARGET_ORDER`, OFF.
- Expected effect: small on its own, because the set11 misses were decided by the vote's win counts on a forecast that
  did not show the Natural Order turn. It matters on ties, for example S11__Stompy__MBurn__01 seq 11, where Chain face
  and Chain → Mystic tie in main 2 at `no win`. With s11fix-fcast's end-step forecast window (ON) the NO turn should now
  show in the forecast. Measure that first (below).
- Validation: replay S11__Stompy__MBurn__00 r3 B on int13ke with `MTG_DUEL_FC_EOT_TRACE=1`. Does Burn's forecast now show
  r3 Natural Order, and does the vote then kill Fyndhorn? If it does, C is a tie-breaker only. If it does not, C plus the
  must-kill A/B is the route (USER decides).

### D. Fiery Islet's end-step sacrifice priced by mana (rank 5; design, USER)

s11fix-burn item 2 named the sound route and left it open. `DefenderLeaf`'s burn term is `def_rate x hand.size()`, a card
COUNT with no mana check, so drawing a card adds clock while losing the land takes nothing off it. Make the term count
only the hand cards castable within the leaf's horizon with the lands we keep: per turn, cards with mana value at most the
land count, plus 0-cost alternatives (Fireblast with two Mountains, spectacle after damage).
- Files: `src/duel/DuelChannel.cpp` `DefenderLeaf` (the `t_leaf_burn` term).
- It moves every user of the leaf (block search, Wave search, every window), so it needs its own A/B and the USER's
  word. Flag `MTG_DUEL_LEAF_BURN_CASTABLE`, OFF.
- Expected: the three Islet sacrifices above flip to hold (2 lands, Chandra x2: castable count 1 → 0 after the sacrifice).
  S11__MBurn__Merfolk__01 seq 44 (3 lands, empty hand) still sacrifices.
- Alternative: item A alone may fix these (a fuller next-turn ply sees Chandra uncastable), which is why A ranks first.

## 3. Cost drivers

### 3a. Where MBurn's CPU goes (set11, int13j, `[duel-turn]`, the 16 fresh games)

| deck (paying) vs opponent | turns | CPU s | forecast (dev) share | own search + windows |
|---|---|---|---|---|
| MBurn vs Cyclone | 20 | 5,102 | **88%** | 633 |
| MBurn vs EE | 19 | 3,840 | **75%** | 966 |
| MBurn vs Merfolk | 26 | 5,244 | 20% | 4,205 |
| MBurn vs Stompy | 23 | 1,894 | 14% | 1,628 |

The worst MBurn turns are simple 1-2 land turns whose cost is forecasting the opponent:
- S11__MBurn__Cyclone__01 r2: 1,152 s, 1,132 s of it forecast.
- S11__MBurn__Cyclone__01 r3: 915 s, 857 s forecast.
- S11__EE__MBurn__01 r5: 781 s, 746 s forecast.

So against Cyclone, MBurn's cost lever is the **Cyclone model's forecast cost**: the FIT calibration re-paid in every
forecast game (38% of its overrun) and the fallback d1 pass (s12fix-budget). The USER-approved-if-identical levers
`MTG_DUEL_FC_R_CARRY`, `MTG_FIT_CAL_ZERO` and `MTG_FIT_CAL_REUSE` ("If these give us the same decisions with less time then
sure") therefore pay off most in MBurn-vs-Cyclone, not only in Cyclone-vs-EE. **Recommendation:** run their verify modes
on an MBurn-vs-Cyclone repro too (S11__MBurn__Cyclone__01 stop r3, 2.1 M ms of forecasts in two turns).

Against Merfolk the cost is MBurn's own search: wide lord boards feed the lookahead block search, which is ~80% of
Merfolk-side own-search CPU in set9 (cost-ledger P1, "price the lookahead block search"). MBurn vs Merfolk is where P1
would pay for MBurn.

### 3b. The staged-card repeat-vote loop: ~900 s in set11 (source FIXED in int13k; backstop R1 CODED, ON)

Reported independently by the timectl agent (`wip/idea-timectl`, `duel-idea-move-time.md`); the coordinator asked for the
mechanism and a fix. `logs/duel/idea-mburn/dupvotes.py` scans every set11 `*_duel.json` for steps whose `why` holds
several NC-K votes and counts byte-identical repeats. It finds exactly four steps, **all MBurn END_TURN steps with Light
Up the Stage cards staged**. The step's `why` collects the whole turn's decisions, and the `[nc-k]` lines in `batch.err`
say these are MAIN-1 votes (`pre=1`):

| job | round | votes in the step | `[nc-k]` lines for that turn | identical repeats | turn own CPU (cpu - dev) |
|---|---|---|---|---|---|
| S11__Cyclone__MBurn__01 | r4 | 61 | 62 | 60 | 267 s |
| S11__EE__MBurn__01 | r3 | 59 | 61 | 58 | 294 s |
| S11__Merfolk__MBurn__00 | r5 | 56 | 58 | 55 | 309 s |
| S11__MBurn__EE__01 | r5 | 54 | 56 | 53 | 45 s |

The AB arms of deal S11 Cyclone__MBurn__00 show the same loop in `batch.err`: seed 11610091 at T2/T3 main 1, with 27-63
`[nc-k]` lines per turn across the 9 arms (ctl, cIW, cPB, cRCT 63; cLAST 60; cPH 54; CH 41; bMK 33; vGATE 27).

That is ~900 s in the fresh games alone, about 12% of MBurn's own-search CPU in set11 (7,432 s).

**Mechanism** (code `src/core/GameEngine.cpp` `MainPhase`, `src/ai/AIEngine.cpp` `TakeTurn` / `resolve_draw_breakpoint`;
binary `build/scratch/duel/set11/mtg.s11` = int13j d84df32520, which carries neither fix below: `strings` finds no
`MTG_BP_RESOLVE_NOPROG_FOLD` in it, while `build/scratch/int13kb/mtg-int13kb` has both):
1. `TakeTurn` took the executor's section snapshot (`exec_hand_at_section`) BEFORE `MergeStagedIntoHand`.
2. Every unplayed staged card (LUtS's Bolt / Chandra / Islet) then read as a card the pass had GAINED.
   `SectionHandGainedACard` armed a breakpoint with no cast. On a blind duel side's real turn that sets `m_bp_resolve`,
   the phase re-search.
3. `GameEngine::MainPhase` re-enters the phase while `BpReSolveRequested()`, bounded by `bp_reentries = library + hand + 8`.
   This is the "guard near 64": library ~47 + hand 6-9 + 8 = 61-62 in S11__Cyclone__MBurn__01.
4. Each re-search played `<pass>` (or `<pass> dig`, whose dig a pending re-search skips), re-merged the staged cards and
   re-armed. So the same position was decided to the bound: the byte-identical votes in main 1, then the same again as
   fallback searches in main 2.

**The source fix is already on int13ke:** s11fix-vote2 item B (54ee27677d), which diagnosed this very loop on
S11__Merfolk__MBurn__00 r5:
- `MTG_EXEC_SECTION_AFTER_MERGE` (ON): the snapshot is taken on the merged hand;
- `MTG_BP_RESOLVE_NOPROG_FOLD` (ON): the executor does not request a re-search when the pass left its `ProgressStamp`
  unmoved.

**What was still missing, and is coded here (R1):** the re-entry LOOP itself trusts that every request follows progress.
Any other path that re-arms without progress (a breakpoint site the executor fold does not cover, such as the post-entry
`pe_blind` site; or a future one) would spin to `library + hand + 8` again. R1 adds the guard at the loop:
- `execdrop::PhaseReentryRepeats` in `src/ai/ExecDropResolve.h`, called in `GameEngine::MainPhase` after the first pass
  and after each re-entry pass.
- It ends the phase when all of these hold:
  - the pass left the real position's `ProgressStamp` unchanged;
  - it drew no unknown card;
  - the only pending request is a breakpoint re-solve: no window, drop or seed re-solve, because a window changes the
    other side and a drop re-solve excludes one more root plan, so the next search differs;
  - the chooser is not a human.
- Flag `MTG_PHASE_REENTRY_NOPROG_STOP`, **DEFAULT ON** (a sound fold, `=0` off). The next pass would root the same
  deterministic search on the same position. The set11 traces confirm it: 53-60 consecutive byte-identical vote blocks
  per turn. The phase therefore ends exactly as it did at the bound, with nothing realised, only without the repeats.
- Inert off a blind duel real turn: `m_bp_resolve` is set nowhere else, so goldfish and clairvoyant play are unchanged.
- Unit tests: `test/unit/test_idea_mburn.cpp` (the predicate's truth table, and the stamp equal across a do-nothing pass
  but moved by a cast).

**Replays for the parent (do not run here):** on the combined build, default flags, one thread.
- `S11__Cyclone__MBurn__01` (Burn = B, seed 11510092, gi 11091), `stop_after_round` 4.
- `AB__ctl__Cyclone__MBurn__00` (seed 11610091), `stop_after_round` 3.

Recipe (FIX-BRIEF): copy the job from `build/scratch/duel/set11/manifest.full.json` into a manifest under
`build/scratch/idea-mburn/`, then:
`bash scripts/box_lane.sh --slots 1 --cap-gb 6 -- env -C <int13k tree> env MTG_PGO=0 MTG_NCK_TRACE=1 <binary> --batch <m.json> --threads 1 --cards-json build/scratch/duel/set11/cards.json --game-log-dir <d> --game-trace-dir <d>`

Expected in `batch.err`:
- one `[nc-k]` line per decision for B at T4 (AB: T2/T3), not 62 (63);
- `[exec-bp-noprog]` lines only if the executor fold fires.

To show R1 adds nothing to the source fix on these repros, run once more with `MTG_EXEC_SECTION_AFTER_MERGE=0
MTG_BP_RESOLVE_NOPROG_FOLD=0`: the old bug path, which R1 alone must still stop after one repeat. Then run
`logs/duel/idea-mburn/dupvotes.py` on the next review set's traces; it should print nothing.

### 3c. Attributing "EE's own search vs MBurn +1,737 s" (cost-ledger 3b)

Sum of EE's (cpu - dev) over the four paired games (S8 on int12 vs R13 on int13c, same deals):
`logs/duel/idea-mburn/turns.py`.

| game | EE side | set8 → set9 own CPU | first play divergence |
|---|---|---|---|
| EE__MBurn__01 | A | 1,041 → 728 (**-313**) | Burn T1 main 2 (Swiftspear) |
| EE__MBurn__02 | A | 1,697 → 2,808 (**+1,111**) | EE T2: Presence (set8) vs O-Ring (set9). Set9 EE then tutors Opalescence on T3 and casts it T4, so r4-r6 are Opalescence turns at 571/571/419 s |
| MBurn__EE__00 | B | 270 → 340 (+70) | T1: Fiery Islet / Wooded Foothills |
| MBurn__EE__02 | B | 1,065 → 1,935 (**+870**) | EE T3: Idyllic Tutor → Parallax Wave (set9) vs Opalescence (set8). Set9's r4 Wave turn costs 673 s against set8's lethal-facing 79 s, and the game runs one round longer (r5: 239 s) |
| total | | 4,073 → 5,811 (+1,737) | |

**Attribution.**
- ~85% (+1,981 - 313 ≈ +1,668 s) is **game-path divergence**: every "paired" game diverged by T1-T3, and the two deal-02
  games went into longer Opalescence/Wave games, EE's most expensive turn type.
- Only EE's first decision is a like-for-like state. EE's r1 own CPU moved 108→158, 414→624, 181→197 and 280→244:
  **+240 s (+24%) on identical T1 states**. EE__MBurn__02's T1 vote grew 1.35 M → 1.74 M extra units with 13 → 14
  candidates. That is the engine part. It fits the flags folded between int12 and int13c that add vote keys and
  re-scores (`MTG_NCK_RESCORE_DEEPEN`, `MTG_LIFE_TWIN_TIE`, `MTG_DUEL_PROGRESS_TIE`).
- No single flag is indicated. The "paired" comparison cannot isolate one once games diverge. An exact attribution
  needs the stop-after-round-1 A/B per flag on EE__MBurn__02 (one EE T1 decision, ~10 min each).

## 4. Validation plan for the combined build

| item | repro (job, stop round, flags) | expected |
|---|---|---|
| W1 | S11__Cyclone__MBurn__01, r5, `MTG_DUEL_WINDOW_LANDFALL_HOLD=1` | no Searing Blaze in Cyclone's r5 after-blockers window; flag off: byte-identical |
| W1 (keep) | S11__MBurn__Merfolk__00, r5, flag on | the Image-Mistbinder Blaze at seq 54 still cast |
| 3b / R1 | S11__Cyclone__MBurn__01 r4 and AB__ctl__Cyclone__MBurn__00 r3 (section 3b), also with the two s11fix-vote2 flags =0 | one vote per decision; later set traces through `dupvotes.py` print nothing |
| C pre-check | S11__Stompy__MBurn__00, r3, `MTG_DUEL_FC_EOT_TRACE=1` | does Burn's forecast show r3 Natural Order? |
| unit | `mtg-test -tc="idea-mburn*"` | pass |

Digest identity: W1 is read only with the flag set, so with it unset every digest is unchanged. It changes no shared
function's behaviour, only adds a predicate and a guarded `continue`.
R1 is ON. It can only fire where a breakpoint re-solve is pending with no progress. That happens only on a blind duel
side's real turn, so smoke and regression goldfish digests are unchanged by construction. Duel games that hit the loop
should end the phase in the same state as before, minus the repeats. Their digests can move only if the skipped repeat
searches had left cache state that later decisions read, which a lossless cache must not do. If one moves, that is a
cache defect to root-cause.

## 5. Questions for the USER (each with the default taken)

1. **W1 / item A (off-turn landfall Blaze).** The root cause of three window misplays (Fireblast at the end step, the 1+1
   Blaze, the Islet sacrifice) is that the window's pass branch scores our next turn with a ~1-3 ms forecast copy. Should
   we re-price that one ply at the normal decision price, charged to the window budget (item A: not lossy, more CPU in
   windows), instead of adopting the three one-option prunes (`MTG_DUEL_EOT_SACBURN_DEFER`,
   `MTG_DUEL_WINDOW_SACDRAW_SURPLUS`, W1's `MTG_DUEL_WINDOW_LANDFALL_HOLD`, all OFF)? Default: nothing adopted; W1 built
   OFF; A designed. Recommendation: build A and measure it. If it flips the three seqs, delete the three prunes.
2. **Item B (keep lands on a no-win plateau).** Twice Burn sacrificed both its Mountains to Fireblast for a 6/6
   Incinerator. Main 2 picked it by `plan.value` on a plateau where every row read `no win`, and the 8-world vote had rated
   it 1/8 or not listed it. Both games were lost. Is an exact-tie order "fewer lands sacrificed first, then value"
   acceptable, built OFF for an A/B? Or should this wait for your `MTG_NCK_MAIN2` decision (main 2 voted over the K
   worlds)? Default: not built.
3. **Burn target exception for mana elves (the set11 reviewer's open question, restated with the forecast fix in).** USER
   item 10 says face over creatures in general. Should a lone mana elf, while Stompy holds Natural Order range, be ranked
   before face (item C, ORDER only, nothing removed)? Default: not built; first check whether s11fix-fcast's end-step
   forecast window already makes the vote see the NO turn (repro in section 4).
