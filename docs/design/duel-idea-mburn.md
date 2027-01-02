# Midrange Burn in 1v1: per-card audit, fixes and cost drivers (idea-mburn, 2027-01-02)

Idea agent `mburn`, branch `wip/idea-mburn` off `wip/ctl-int13ke` (9e201dfc89). Inference only: no build, no game runs.
The code changes pass `g++ -fsyntax-only` through the small-job lane (2027-01-02: OpponentResponses.cpp, GameEngine.cpp,
DuelRunner.cpp, TurnSolver.cpp and test_idea_mburn.cpp all rc=0; logs `build/scratch/idea-mburn/syn3/`, `syn4/`). Sources read:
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
fold the s11fix/s12fix branches. What is still open for MBurn, ranked by value to the current 5 decks (re-ranked
2027-01-02 late: A drops to 2 because s11fix-fcast had already refuted its premise for two of its three cases):

| rank | idea | kind | status here |
|---|---|---|---|
| 1 | **Main 2 on a no-win plateau falls to `plan.value`** (item B), which sacrifices both Mountains (Fireblast + Incinerator all-in, twice) | ORDER among exact ties | **coded (OFF) + unit test** |
| 2 | **The window's pass branch is scored by a cheaper copy** (item A): y1 (our next turn) priced at the play budget. Premise partly refuted by s11fix-fcast (see A); the Islet sacrifice is the case left for it | budget re-price (not lossy) | **coded (OFF) + unit test** |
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
| Searing Blaze (off turn) | - | - | 1+1 on an Image-Mistbinder kept Burn alive (S11__MBurn__Merfolk__00 seq 54): good | **1+1 into open blue mana, Remanded, recast 3+3** (S11__Cyclone__MBurn__01 seq 62) | **Open.** s11fix-fcast items 3 + 2 (ON) carry the pass branch's wins now; what is left is a speed-only lead (s11fix-fcast USER Q2). W1 coded (OFF); item A coded (OFF) |
| Light Up the Stage staged cards | the Islet left to expire (S11__MBurn__EE__01 seq 52) | - | - | **staged Bolt left to expire: decided the game** (S11__MBurn__Cyclone__01 seq 43/46) | FIXED: `MTG_EXPIRING_LAND_TIE`, `MTG_EXPIRING_SPELL_TIE` (both ON). Repeat-vote loop: FIXED (section 3b) |
| LUtS vs land-drop order | - | hand Mountain played in main 1, LUtS then exiled 2 Mountains (S11__MBurn__Stompy__00 seq 76-83, minor) | - | LUtS dig vs Rift suspend on 1 land (S11__MBurn__Cyclone__01 seq 20) | the provider's `LandPlanTieKey` already says "after a self-paid LUtS". The split comes from the main-1 land-only vote plus a main-2 search on one world (`MTG_NCK_MAIN2`, USER lever OFF) |
| Fireblast | PoP + Fireblast lethal (good) | **end-step Fireblast on 2 TAPPED Mountains** (S11__MBurn__Stompy__00 seq 39); **all-in to 0 lands** by `v=2200` (S11__MBurn__Stompy__01 seq 24, S11__Stompy__MBurn__01 seq 40) | - | - | end-step: FIXED by s11fix-fcast item 3 (`MTG_DUEL_FOV_LAST_PLY_WIN`, ON; `MTG_DUEL_EOT_SACBURN_DEFER` then unnecessary). All-in: **item B (coded, OFF)**. Islandized Mountain rule: FIXED (midburn #6) |
| Chandra, Torch of Defiance | - | - | -3 on a real Master (S11__Merfolk__MBurn__00 seq 51): good | stranded on 1-2 lands (keeps) | +1 / -3 searched; attacks on her: FIXED (midburn #4/#5). Open, rare: the -7 emblem is face-only (`SpellCastEmblemTarget`); Burn's own turn does not foresee attacks on her (`LookaheadOpponentCombat` attacks the player) |
| Chandra's Incinerator | - | 6/6 not blocking Ghalta at 12 (S11__Stompy__MBurn__00 seq 64, minor) | no block at 3 life vs 17 power (fine) | - | cost reduction + trigger targets searched; `MTG_INC_ORDER_AXIS`. Open, low: responder casts on the opponent's turn fire no Incinerator trigger (definition-less projection) |
| Grim Lavamancer | exiled by the Wave loop (correct rules) | finisher with self-Blaze (S11__MBurn__Stompy__00 seq 106) | - | - | own turn searched; off turn kill-only (split kills dropped: stage-3 lever not built); AfterCast when threatened: FIXED (midburn #9) |
| Price of Progress | PoP for 0 not seen any more; held with 0 nonbasics (S11__EE__MBurn__00 seq 32-36) | n/a (Stompy has only Turntimber) | end-step PoP for 8 through an MDFC land (S11__Merfolk__MBurn__01 seq 123) | - | own turn + end step offered (midburn #8; s8fix-burn item 1). Plan value counts only the opponent's half (ordering only) |
| Magma Jet scry | - | bottoms Jet, keeps Bolt after the elf kill (S11__Stompy__MBurn__01 seq 22): good | - | Jet Remanded while tapped out (fine) | off-turn scry FIXED (midburn #7). The scry PICK/ORDER prune has no "we need removal" term (proposal, H8 family) |
| Skewer spectacle | - | Skewer face with Fyndhorn alive (row 1) | spectacle Skewer wasted at full cost in the r3 Blaze hold (fixed with NOWMODE) | - | spectacle tracked at every damage site |
| Rift Bolt suspend | suspend valued (s10fix-nowin item 2) | - | - | suspend vs LUtS dig (above) | upkeep target: s8fix-burn2 2a; `MTG_DUEL_SUSPEND_KVOTE` |
| Fiery Islet | T1 Mountain rule holds in every set11 game (`MTG_DUEL_MBURN_T1_MOUNTAIN` ON) | - | **end-step sacrifice at 2 lands holding Chandra x2** (S11__MBurn__Merfolk__01 seq 44/58, S11__Merfolk__MBurn__01 seq 60) | - | lossy guard `MTG_DUEL_WINDOW_SACDRAW_SURPLUS` OFF (USER Q). **Sound route: item D**; item A (coded, OFF) is the lever aimed at it |
| Swiftspear | haste main-1 casts every time (s8fix-burn item 3 holds) | - | main-2 Swiftspear lost 1 damage (S11__Merfolk__MBurn__00 seq 19-23) | - | the main-2 case is the land-only / main-2 split (`MTG_NCK_MAIN2`) |
| Life / pain vs aggro | Islet held all game when PoP was live (good) | - | Burn at 1 skips the Islet-paid Skewer (S11__Merfolk__MBurn__01 seq 123): correct | - | the Islet tap is priced by WP-L / `MTG_DUEL_LIFE_TIE`; no fetch or shock in the list |
| Mulligans / bottoms | mulligans a 3-land, 4-burn 7 in both seats, keeps a 1-land 6 | Fireblast/Jet bottoms differ by seat | **3-land 7 to 5, and once bottoms a land to keep a 1-lander** (S11__Merfolk__MBurn__01 seq 2-4) | same 7 kept | USER-owned (keep table; no hand-written keep rules). Data only |

**Opponent-side defects that decided MBurn games** (they belong to the opponent's fixer; listed so they are not lost):
- S11__Stompy__MBurn__00 seq 45: Terastodon left Burn's two Mountains (s11fix-sb item 1: R1 read, no change; USER Q5).
- S11__MBurn__Stompy__00 seq 29: the Fyndhorn chump (`MTG_DUEL_LEAF_CLOCK_HORIZON`, USER lever).
- S11__Cyclone__MBurn__01 seq 64: Remand on a non-landfall Blaze (counter-hold value, OFF levers).
- EE's forecast under-states Burn's prowess + Fireblast burst (S11__MBurn__EE__00 r2/r3: forecast 0 and 2 against 7 and 12).

## 2. Ideas (mechanism, effect, soundness, files, validation, risks)

### A. The window's pass branch: our next turn at the play budget (rank 2 after the s11fix-fcast re-read; CODED, default OFF)

**Mechanism (as designed).** The responder scores "cast now" against "pass" with `FovForecast` keys
(`src/duel/DuelRunner.cpp`). In the pass branch the held card shows its value only if OUR next turn (the forecast's first
responder ply, y1), played by a forecast copy, re-finds the better use. In set11 (int13j) that copy searched at the split
window price min(20, PlayBudgetMs / (fc_n x 2 x fov_turns)), 1-12 virtual ms per decision, while our real turn searches at
the play budget (100). Three set11 MBurn window misplays have the "held card not re-found" shape:

| job / seq (Burn side, round) | window and keys (pass -> cast) | the held card's real use | state at int13ke |
|---|---|---|---|
| S11__MBurn__Stompy__00 seq 39 (A, r3, gi 11060) | end step: Fireblast (2 Mountains) -> Elvish Archdruid, 16 leaves, `8/0/13/10/.. -> 8/0/15/-55/..` | tap the Mountains on our turn, then Fireblast | **already fixed by s11fix-fcast item 3** (`MTG_DUEL_FOV_LAST_PLY_WIN`, ON): the pass branch's 4/8 y2 kills were read as "neither". int13kb repro table row "fcast 3" |
| S11__Cyclone__MBurn__01 seq 62 (B, r5, gi 11091) | after-blockers: Searing Blaze -> face + Curator, 18 leaves, `8/0/16/0/27/.. -> 11/6/16/0/30/..` | 3+3 Blaze after our land drop | items 3 + 2 of s11fix-fcast: the pass branch now carries its 8 wins; if the Blaze is still cast the lead is speed-only (equal win counts: s11fix-fcast USER question 2) |
| S11__Merfolk__MBurn__01 seq 60 (B, r5, gi 11081) | end step: Fiery Islet (sacrifice: draw) at 2 lands holding Chandra x2, 26 leaves, `8/0/8/19/-8000/.. -> 8/0/8/20/-8000/..` | keep the land for Chandra | **not addressed**: all 16 leaves "neither"; the DefenderLeaf tier (19 vs 20) decides. The case this lever is for |

**What s11fix-fcast measured (read it before spending on A).** `logs/duel/s11fix-fcast.md` (ctl-int13k tree), item 1:
at the MODEL budget (20 ms, now the default: `MTG_DUEL_FOV_MODEL_PRICE` ON) seq 39 and seq 62 produced **byte-identical
leaves** to the 4-12 ms price; "a forecast decision at 4-12 ms already finished the search it does at 20 ms on these
boards". So the starved-copy premise was refuted for those two; their defect was the last-ply win erasure (item 3, fixed).
This lever lifts y1 from 20 ms to 100 ms, a further 5x, which those measurements suggest is also non-binding on small
boards. It can only matter where a y1 decision's budget binds: busy boards, and the Islet row (seq 60) above.

**What is coded.** `MTG_DUEL_WINDOW_OWN_TURN_FULL` (DEFAULT OFF: it moves window decisions).
- `duelspeed::FovOwnTurnMs(on, window_ms, play_ms)` (`src/duel/DuelSpeed.h`, pure): on = max(window_ms, play_ms); off,
  an unlimited window (0) or an unlimited side (play 0) = window_ms. Monotone, never below the window price.
- `FovForecast` (`src/duel/DuelRunner.cpp`): `y1_ms = FovOwnTurnMs(FovOwnTurnFullOn(), y_ms, yc.PlayBudgetMs())`. In the
  k == 0 Y ply, `yai->SetSearchSettings(ModelDepth, y1_ms)` right before `ye->RunDuelTurn` (the WP-C2 gained extra turn
  shares it) and back to `y_ms` after. `ye` holds a reference to `*yai`, so the turn's searches see it.
- Scope choices: the end-step window at the top of that ply (`ForecastEndStepWindow`) keeps the window price (its
  candidate playouts are the ply's width, each a whole turn; pricing them at 100 ms multiplies the window's cost by that
  width). X's plies and Y's later turns keep the window price. Depth stays `ModelDepth()`.
- Both branches (pass and cast) go through the same `FovForecast`, so both get the lifted y1: common random numbers hold.
- Charged to the window: the ply runs inside `WinLeafPlyScope`, so an armed window pool (`MTG_DUEL_WINDOW_POOL`) books the
  extra work to the window's share, and the per-move abandon cap (`gamework::Begin(r.abandon_units)`) still bounds it. With
  the pool unarmed the CPU shows in `r.fov_cpu_y_us` / `[duel-resp] cpu_ms`.
- The diagnostic `MTG_FOV_FC_MS=<ms>` (one price everywhere, root-cause probes) makes the lever stand down.
- Soundness: a budget re-price. No branch, forecast or turn is removed; at an unlimited budget it is inert by construction.
- Unit test: `test/unit/test_idea_mburn.cpp` "idea-mburn A" (the price function's table: off, on, the split price,
  monotone, unlimited window, unlimited side).

**Repros (the parent runs them; nothing was run here).** `python3 logs/duel/idea-mburn/mk_repros.py` writes
`build/scratch/idea-mburn/rep/A/manifest.json` with the three jobs above (set11 `manifest.full.json` entries, stop rounds
3, 5, 5). Two batches, identical but for the flag:
```
B=<combined binary>; T=<combined tree>; R=/workspaces/MagicDeckTester/build/scratch/idea-mburn/rep/A
bash scripts/box_lane.sh --slots 2 --cap-gb 6 -- env -C $T env MTG_PGO=0 MTG_FOV_DUMP=1 \
    $B --batch $R/manifest.json --threads 2 --cards-json build/scratch/duel/set11/cards.json \
    --game-log-dir $R/off/logs --game-trace-dir $R/off/trace > $R/off/batch.out 2> $R/off/batch.err
# then the same with MTG_DUEL_WINDOW_OWN_TURN_FULL=1 into $R/on/
```
Read, per job, the target window's `[duel-resp] ... window <kind>: <choice> [... keys ...]` line and the `[fov-dump] ...
keys=... x_ms=.. y_ms=..` lines (y1's price shows as the `y1` dump's turn, `y_ms` is the window price). Expected:
- seq 60 (the one the lever is for): flag on, `window end-step: pass` (Islet kept) or at least a pass leaf that plays
  Chandra on y1 in more worlds; flag off, the int13ke baseline (the Islet sacrifice if nothing else changed it).
- seq 39: pass in BOTH arms (s11fix-fcast item 3 already flips it). If the "off" arm still fires the Fireblast, that is a
  regression of item 3, not a job for this lever.
- seq 62: pass in both arms, or the Blaze with equal win counts and a speed-only lead (s11fix-fcast USER question 2). A
  flip only in the "on" arm would be new evidence that y1's price binds there.
- Identity check: with the flag unset every digest is unchanged (the lever only replaces `y_ms` by `y1_ms` when they
  differ, and `FovOwnTurnMs(false, ..)` returns `y_ms`).
- Cost: compare `[duel-resp] ... cpu_ms=` of each window between arms. s11fix-fcast's 88-leaf Stompy end-step window
  (MBurn__Stompy__00 r2 B) is already 147 s at 20 ms, past the 60 s per-move ceiling; this lever can only add to it. Watch
  that window in the A/B.

**Adoption shape.** If seq 60 flips and the seq 39 / 62 arms agree, a held-out A/B on the MBurn pairings (both seats) with
window CPU from `[duel-resp]`. If it flips nothing, delete it ("delete, don't lever"). Either way the three one-option
patches (`MTG_DUEL_EOT_SACBURN_DEFER`, W1's `MTG_DUEL_WINDOW_LANDFALL_HOLD`, `MTG_DUEL_WINDOW_SACDRAW_SURPLUS`) should not
be adopted for seq 39 / 62: s11fix-fcast item 3 already covers those.

### B. Main 2 on a no-win plateau: prefer the line that keeps lands (rank 1; CODED, default OFF)

**Mechanism.** When main 1 plays land-only and main 2 is a one-world `SolveWithLookahead`, a plateau where every row reads
`no win` with the same graded leaf falls to `plan.value`. For Burn the top `v` is "tap both Mountains, sacrifice them to
Fireblast, cast Incinerator": `v=2200`. The traces:
- S11__MBurn__Stompy__01 (gi 11061) seq 24-25, A's T3 main 2: `[search] A T3 main2 d5: pass 4, 17 scored; chose
  spells[Chandra's Incinerator,Fireblast] (no win)`; `leaf=9223372036853727226` on the chosen row AND on
  `spells[Grim Lavamancer]` (v=300), `spells[Price of Progress]` (v=0) and `<pass>` (v=0).
- S11__Stompy__MBurn__01 (gi 11061) seq 40-41, B's T3 main 2: `pass 1, 112 scored`, the chosen row and `spells[Magma Jet]`
  (v=200) on the same leaf `...225`.
Burn ended on 0 lands with Chandra, Lavamancer and PoP stuck in hand, and lost both games. The vote had rated that line
1/8 (below land-only), or had not made it a candidate at all. The spare-instant order cannot catch it: the plan minus its
instant (Incinerator alone) is not an affordable plan, so no yield key exists.

**What is coded.** `MTG_SWL_NOWIN_LAND_KEEP` (DEFAULT OFF: it moves play).
- `nck::RootLandsLost(before, after, me)` (`src/ai/NcK.h`, beside `CommittedFutureDamage`): our land permanents on the
  root battlefield that are, after the candidate's root apply, in our graveyard or the exile (matched by per-copy
  `m_number`, owner = us). A fetchland (`fetch_land_types` / `land_search_activation_sacrifice_self`) is skipped: it
  trades itself for a land. A land returned to hand (a Karoo) and a land played this turn never count.
- `nck::NoWinLandKeepOrder(on, no_win, cand_lost, best_lost)`: -1 / +1 / 0, pure.
- `TurnSolver.cpp` SWL root loop: `land_keep_swl` (same scope as `fut_dmg_swl`: the outermost solve of a duel side, never
  a rollout) gates `root_llost = RootLandsLost(state, copy, active)`, computed next to `own_after` (before `copy` moves into
  the rollout); `pass_best_llost` rides with `pass_best`.
- **Its place in the tie-break chain** (the comparator `better`): win turn, own death last, fb-strict / Soulstoke twin,
  inf-life, life-danger leaf, **graded leaf tb (which carries MTG_DUEL_DEATH_RANK's death turn, D-7)**, life twin,
  **own life (MTG_DUEL_LIFE_TIE)**, dropped casts, spare instants, committed future damage, **then this key**, then
  `plan.value`. So it acts only on rows tied on every measured key. It requires `win_turn > max_turns` (no win inside the
  horizon); since the comparator compares only equal win turns past that point, both rows are no-win.
  **MTG_DUEL_PROGRESS_TIE** orders WINNING rows at a pass root (a same-turn win with the opponent lower), so it never meets
  this key. The exact-tie prune (`MTG_LA_TIE_PRUNE`) applies only when the best WINS inside the horizon, so it cannot drop
  a candidate this key would have promoted.
- Not covered: the NC-K vote (main 1, K worlds, `AIEngine.cpp` cost key) and the wave re-scores (`WaveTakes`). The set11
  cases are one-world main-2 SWL, so the SWL root is the site; if the A/B is positive the vote's cost key is the natural
  second site.
- Soundness: an ORDER among exact ties; every candidate is still scored, nothing removed, a win or any measured difference
  outranks it.
- Unit tests: `test_idea_mburn.cpp` "idea-mburn B" x2 (the order's truth table; RootLandsLost on Fireblast = 2, Islet = 1,
  fetch crack = 0, bounce + land drop = 0, exile = 1, the opponent's land = 0, pass = 0).

**Repros.** `mk_repros.py` writes `build/scratch/idea-mburn/rep/B/manifest.json` (both jobs, stop round 3). Two batches
as for item A, the "on" arm with `MTG_SWL_NOWIN_LAND_KEEP=1` (no FOV dump needed). Expected, flag on: A's (resp. B's) T3
main-2 step no longer casts Fireblast; the chosen row is `spells[Grim Lavamancer]` (resp. `spells[Magma Jet]`), the
highest `v` among the 0-lands-lost tied rows, with both Mountains still on the battlefield at `END_TURN`. Flag off:
byte-identical to int13ke. Caveat: int13ke's fixes since int13j may already change the T3 position; then read the first
main-2 no-win plateau with a Fireblast row instead.
- A/B: MBurn vs Stompy and vs Merfolk, both seats, held-out deals. d8 b0 on any slower game: a real lethal all-in (PoP +
  Fireblast at exact lethal, S11__MBurn__EE__00) is a WIN row, so it is unaffected.
- Risk: a deliberate all-in that wins only in expectation beyond the horizon. The reviewer called the line "a defensible
  gamble"; on an exact tie the search gave no evidence for it.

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
- Alternative: item A (coded, OFF) may fix these (a fuller next-turn ply sees Chandra uncastable); run its seq 60 repro
  before building D.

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

### 3d. int13k-d repro kb-sbA1: the slow Burn turns are NOT the re-entry loop (coordinator question, 2027-01-02)

`build/scratch/int13kd/rep/kb-sbA1/` (S11__MBurn__Cyclone__01, Burn = A, seed 11510092, stop round 4; binary
`mtg-int13kd`, which has the s11fix-vote2 fix but not R1). VALIDATION.md lists Burn's r2 at 1,262 CPU-s and r3 at 2,346 s
with one land and Light Up the Stage cards (two Bolts) staged.

**Votes per step (err.txt, `[nc-k] seed=...` vote headers; the other 380 `[nc-k]` lines are per-world detail rows of the
same votes):** Burn (seed 11510092) has 1 vote at T1, 1 at T2, **2 at T3**, 1 at T4. The two T3 votes differ (cands=2,
extra_units=601,121; then cands=1, extra_units=4,333): the second is the re-solve after the Light Up the Stage cast, on a
new position (staged cards), i.e. after progress. Cyclone: 1, 1, 2, 1. No step has repeated identical votes, so this is
**not** the set11 re-entry pattern, and **`MTG_PHASE_REENTRY_NOPROG_STOP` would not cut any of it** (it fires only when a
pass left the `ProgressStamp` unchanged; here every re-solve followed a cast).

**The driver is Burn's development forecast of Cyclone** (the `[duel-turn]` lines):

| Burn turn | cpu_ms | dev_ms | own search (cpu - dev) | forecast construction (`[duel-dev] cpu_ms`) | rest of dev (counterfactual / lazy forecast games) |
|---|---|---|---|---|---|
| r1 | 147,648 | 127,119 | 20.5 s | 127.1 s | ~0 |
| r2 | 1,261,768 | 1,239,807 | 22.0 s | 273.1 s | ~967 s |
| r3 | 2,345,860 | 2,279,079 | 66.8 s | 562.9 s | ~1,716 s |
| r4 | 173,225 | 171,142 | 2.1 s | 171.1 s | ~0 |

The `[budget-bind]` lines inside those turns are almost all `side=B fc=1`, i.e. Cyclone's forecast copies, and they run
far past their per-decision limit (18,000 units each): r2 A window 6.91 M units used against 0.79 M of limits (8.7x);
r3 A window 19.63 M against 1.82 M (10.8x), the worst group `root=la turn=3` at 3.33 M against 0.14 M (23x). Burn's own
real search in r3 (`side=A fc=0`) is 0.74 M against 0.72 M: on budget. This is the shape s12fix-budget measured (FIX-QUEUE
#27: Cyclone forecast decisions at 2.7x-9x their limit, 38% of the overrun in the R calibration and 62% in the FIT
rollout pass), here larger because Burn's r2/r3 forecasts of Cyclone play Cyclone's spell-chain turns. The remainder of
dev (~967 s / ~1,716 s) is the lazy counterfactual forecast games (the s12fix-fc "speed items 6 and 14" shape).

**What would cut it (all already built, all OFF at int13ke, none here):** the "same decisions with less time" levers the
USER allowed (*"If these give us the same decisions with less time then sure."*): `MTG_FIT_CAL_REUSE` (FIT reuses the
calibration's d1 pass), `MTG_FIT_CAL_ZERO` (an exhausted calibration does not pay its rollout half twice),
`MTG_DUEL_FC_R_CARRY` (forecast games carry the FIT R across half-turns), plus `MTG_FCAST_AFFORD` for the counterfactual
games (a re-price, USER-owned). Suggested measurement: replay kb-sbA1 with `stop_after_round 3` twice (defaults, then the
three FIT levers =1) and compare Burn's r2/r3 `dev_ms` and the game digest; the levers are meant to be decision-identical,
so a digest change is a finding for their owners. Attribution of the counterfactual part needs `MTG_DUEL_CF_TRACE=1`
(`[duel-cf] made set=... units=`) on the same replay.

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
| A | `rep/A` (S11__MBurn__Stompy__00 r3, S11__Cyclone__MBurn__01 r5, S11__Merfolk__MBurn__01 r5), `MTG_FOV_DUMP=1`, off vs `MTG_DUEL_WINDOW_OWN_TURN_FULL=1` | seq 60 Islet kept with the flag; seq 39 pass in both arms; seq 62 pass or speed-only lead; off arm byte-identical to int13ke |
| B | `rep/B` (S11__MBurn__Stompy__01 r3, S11__Stompy__MBurn__01 r3), off vs `MTG_SWL_NOWIN_LAND_KEEP=1` | T3 main 2: Lavamancer / Magma Jet instead of Fireblast + Incinerator; both Mountains kept; off arm byte-identical |
| C pre-check | S11__Stompy__MBurn__00, r3, `MTG_DUEL_FC_EOT_TRACE=1` | does Burn's forecast show r3 Natural Order? |
| unit | `mtg-test -tc="idea-mburn*"` | pass |

Digest identity: A and B are read only with their flags set (A: `FovOwnTurnMs(false, ..)` returns the window price and
the setting call is skipped; B: `root_llost` is 0 for every candidate and the key returns 0), so with them unset every
digest is unchanged. W1 is read only with the flag set, so with it unset every digest is unchanged. It changes no shared
function's behaviour, only adds a predicate and a guarded `continue`.
R1 is ON. It can only fire where a breakpoint re-solve is pending with no progress. That happens only on a blind duel
side's real turn, so smoke and regression goldfish digests are unchanged by construction. Duel games that hit the loop
should end the phase in the same state as before, minus the repeats. Their digests can move only if the skipped repeat
searches had left cache state that later decisions read, which a lossless cache must not do. If one moves, that is a
cache defect to root-cause.

## 5. Questions for the USER (each with the default taken)

1. **Item A (our next turn at the play budget inside a window).** Built OFF. s11fix-fcast already showed that seq 39 and
   seq 62 did not depend on the forecast price (identical leaves at 4-20 ms; fixed instead by the last-ply win fix), so
   the lever's one known target is the Fiery Islet sacrifice (S11__Merfolk__MBurn__01 seq 60). Its cost adds to windows
   that already exceed 60 s (the 88-leaf Stompy end-step window: 147 s at the model price). Should it be A/B-tested, given
   that its premise held for only one of three cases? Default: built OFF; the parent runs the three repros first and the
   A/B only if seq 60 flips. Recommendation: run the repros; delete the lever if nothing flips.
2. **Item B (keep lands on a no-win plateau).** Built OFF as `MTG_SWL_NOWIN_LAND_KEEP`. Twice Burn sacrificed both its
   Mountains to Fireblast for a 6/6 Incinerator on a main-2 plateau where every row read `no win` on the same leaf, and
   lost both games. The key is an exact-tie ORDER after every measured key (DEATH_RANK's leaf, LIFE_TIE, future damage),
   before `plan.value`. Is "fewer of our lands sacrificed first" acceptable as a tie order to A/B, or should this wait for
   your `MTG_NCK_MAIN2` decision (main 2 voted over the K worlds)? Default: built OFF, A/B by the parent.
   Recommendation: A/B it; adopt if net >= 0 on the MBurn pairings.
3. **Burn target exception for mana elves (the set11 reviewer's open question, restated with the forecast fix in).** USER
   item 10 says face over creatures in general. Should a lone mana elf, while Stompy holds Natural Order range, be ranked
   before face (item C, ORDER only, nothing removed)? Default: not built; first check whether s11fix-fcast's end-step
   forecast window already makes the vote see the NO turn (repro in section 4).
