# Duel speed: aggro-deck prunes (Stompy Surprise, Merfolk, Midrange Burn)

Agent `spd-pruneaggro`, speed fan-out of 2027-01-02 12:40Z. Branch `wip/spd-pruneaggro` (from `wip/ctl-int13kf`
6fa7ac7463). No builds or games were run for this work. The only compile signal is one `-fsyntax-only` pass over the
touched translation units, described under "Status" at the end.

Scope: provider-layer prunes and canonical orders for Stompy, Merfolk and MBurn. Each deck is covered twice: as the
searching side, and as the forecast opponent, because forecast games of a deck run through that deck's duel provider.
These items belong to other agents and are not repeated here:
- spd-prunefw owns the shared framework: PruneGate/Confounders, the census, and the generic land-drop order.
- spd-prunecyc owns Cyclone and EE.

## 1. Where the work goes (set 10r + set 11 traces)

### 1.1 CPU by deck and role (set 11, S11 arm, 46.1 CPU-h of turns; `scripts/duel_move_cost.py`)

| deck | own search | forecasts OF the deck | responses | turn-move p50 |
|---|---|---|---|---|
| Merfolk | 3.4 CPU-h | 5.2 CPU-h (EE->Merfolk cf alone 4.69) | ~0.8 CPU-h | 124 s |
| MBurn | 2.1 CPU-h | 0.58 CPU-h | ~0.4 CPU-h | 102 s |
| Stompy | 0.9 CPU-h | 1.9 CPU-h (EE->Stompy cf 1.65) | small | 50 s |

About 13.6 CPU-h of the 48 CPU-h total (~28%) is in menus that these three providers shape. More than half of Merfolk's
cost and about two thirds of Stompy's is spent forecasting them **as the opponent**, mostly in EE's counterfactual
forecasts. A prune in the opponent's provider therefore speeds up EE's moves as much as its own.

Lookahead block declarations (the `la` counter), by deck:
- Merfolk: 162M, at 11.6 per call. This is an engine-side block search, so it is a design item only (section 4).
- MBurn: 61M, at 2.3 per call.
- Stompy: 18M, at 7.0 per call.

### 1.2 Root-menu work proxy

The proxy is world-0 root options × passes, summed over each decision's `passes:` line in set 10r and set 11. A row is
that deck's share of proxy held by decisions whose top options mention the token. Rows overlap, because one decision can
mention several tokens.

| deck (decisions, proxy) | token | share | mean root options | max |
|---|---|---|---|---|
| Merfolk (249, 18,380) | Phantasmal Image copy target | 28.6% | 42.8 | 127 |
| | kicked Tide Shaper | 25.1% | 21.6 | 174 |
| | Vial | 24.3% | 20.2 | 174 |
| | Spreading Seas target | 22.9% | 90.4 | 1,257 |
| | Hexcatcher | 18.3% | 26.9 | 174 |
| | Sink into Stupor (back face / target) | 9.8% | 12.9 | 57 |
| Stompy (298, 10,886) | Natural Order | 36.5% | 63.1 | 411 |
| | Turntimber Symbiosis back face | 27.4% | 17.5 | 197 |
| | Worldly Tutor | 27.1% | 33.7 | 157 |
| | Priest of Titania | 16.3% | 26.7 | 248 |
| | Call of the Wild | 12.4% | 18.4 | 49 |
| MBurn (459, 14,027) | Mountain (land choice) | 46.9% | 15.1 | 238 |
| | Searing Blaze | 37.7% | 20.7 | 174 |
| | Chandra | 37.3% | 45.5 | 174 |
| | Fireblast | 25.1% | 42.4 | 238 |
| | Lavamancer | 23.8% | 32.4 | 174 |
| | Magma Jet | 14.9% | 58.2 | 156 |
| | Fiery Islet | 14.3% | 10.8 | 52 |

For Merfolk, decisions with 30 or more root options hold 57% of the proxy. Its widest menus are Seas or kicked-Shaper
targets multiplied by Image copy targets.

### 1.3 Response windows (set 11 leaves)

| window | leaves |
|---|---|
| Merfolk after-cast (Hexcatcher sacrifice) | 1,872 |
| MBurn end-step burn | 436 |
| Merfolk end-step | 224 |
| Stompy end-step | 144 |

### 1.4 Levers that already exist (not repeated)

- `prunes-deck` item 7: MTG_DUEL_VIAL_WINDOWS (OFF).
- Item 8: MTG_DUEL_STOMPY_TUTOR_SHORTLIST (OFF).
- Item 9: MTG_DUEL_PERM_RANK (OFF).
- Item 10: MTG_DUEL_MBURN_MUSTKILL (OFF; it excludes Searing Blaze).
- Item 11: MTG_DUEL_MBURN_T1_MOUNTAIN (ON).
- The Fireblast Mountain-pair fold MTG_MIDRANGE_FIREBLAST_PAIR (ON, sound).
- The Lavamancer fuel fold and opponent-only targets (ON).
- MTG_BURN_SCRY_FIRM / ORDER / PICK for Magma Jet.
- Natural Order victims are already offered one per distinct name.

## 2. The prunes (implemented)

Every lever is a `DecisionProvider` restriction and follows the same rules:
- It never picks one option. It only removes options, and the search still branches over what remains.
- It never removes the idle pass ("do nothing more"). None of these sites reaches the pass; each filters a target, a
  victim, a land face, or a named spell's candidates.
- It is off in human play and under `DecisionUnpruned`.
- It reads `EnvOn("MTG_...")` plus a heurarm per-job slot (the `HeuristicArm.h` enum `DUEL_*`, with its kNames
  entry), so one batch can A/B it per job.
- It reports to the census. With `MTG_DUEL_PRUNE_CENSUS=1`, every site computes its rule even while the lever is off
  and prints `[prune-census] job= prune= site= before= after= applied=` without changing the menu. (int13k-g: that
  line is now tagged `[prune-census-site]`, and each call also feeds spd-prunefw's counters, so the framework's
  `[prune-census-sum]` / `[prune-census-total]` lines and `scripts/duel_prune_census.py` cover these prunes.)

All pure logic is in **`src/ai/duel/AggroPrunes.h`** (namespace `aggroprune`), so it is unit-testable without a game.

Savings are **estimates** from the proxy in section 1. The estimate is the share of a deck's proxy in the affected
decisions, times the fraction of those menus the rule removes, times the deck's set-11 cost (own + forecasts +
responses). Two caveats apply:
- Root-menu width feeds the search super-linearly (every removed root option also removes its subtree), so the
  linear estimate is a floor on the nodes removed.
- At a fixed budget the freed work buys depth, not wall. Wall falls only where the move is bound by completion
  rather than by budget. For duel turns at these p50s that is most of the long moves.

The census run (section 5) replaces these estimates with counted before/after menu sizes.

### 2.1 MTG_DUEL_MERFOLK_IMAGE_SHORTLIST (Merfolk; lossy, OFF)

- **Mechanism:** Phantasmal Image's copy targets are cut to at most three:
  - the best own lord (ranked by `MerfolkLordRank`);
  - the best own ETB non-lord;
  - the best opposing body (ETB bodies score +100).
- **Confounders (the full menu is kept):** three or fewer legal targets; the human; `DecisionUnpruned`.
- **Files:**
  - `MerfolkDuel::CopyCreatureCandidates`. The engine calls this hook in human play too, so the provider checks
    `HumanPlayActive` / `DecisionUnpruned` itself.
  - `aggroprune::ImageCopyShortlist` and `MerfolkLordRank`.
- **Soundness:** lossy. Copying a second lord, or the opposing body that ranks second, is occasionally right, for
  example a lord that gives islandwalk against an Island deck.
- **Estimate:** 28.6% of the proxy; the copy targets are about half of those menus, which average 43 options; a cut
  of 40-60% → **~1.0-1.4 CPU-h** on set 11. Most of it lands in EE->Merfolk forecasts.

### 2.2 MTG_DUEL_MERFOLK_ISLAND_SHORTLIST (Merfolk; lossy, OFF)

- **Mechanism:** the land targets of Spreading Seas and kicked Tide Shaper are cut to:
  - the first two opposing non-Island lands, in the existing `IslandizeHostOrder` order;
  - any aura hosts.
  The rule drops Merfolk's own lands and keeps the "0" (no target / decline) entry where the menu has one.
- **Confounders (the full menu is kept):**
  - two or fewer candidates;
  - an animated land;
  - a nonbasic with `sacrifice_draw_cost` (Fiery Islet / Waterlogged Grove class) or `tap_ping_damage`, where the
    choice of land matters beyond its colour.
- **Files:**
  - `MerfolkDuel::IslandizeHostOrder`, which now calls `IslandizeHostOrderImpl` (the old body) and then
    `MerfolkIslandShortlistAfterOrder`;
  - `aggroprune::IslandShortlist`.
  `IslandizeHostOrder` is reached only from TurnSolver's Seas target loop (non-human) and from Merfolk's
  `KickedIslandizeTargets`, so both spells are covered.
- **Soundness:** lossy.
  - Dropping our own lands loses the rare line of Islanding our own land to turn on islandwalk, or to fix colours.
    See question Q6.
  - Keeping only two opposing lands loses the pick of a third land by colour screw.
- **Estimate:** Seas menus average 90 options (max 1,257) at 22.9% of the proxy, and kicked Shaper is another 25.1%
  (the two overlap); a cut of 50-70% in these menus → **~1.2-2.0 CPU-h**. This is Merfolk's biggest single
  multiplier.

### 2.3 MTG_DUEL_MBURN_FIREBLAST_HOLD (MBurn; lossy, OFF) — the USER's proposed prune

The USER (2027-01-02 ~13:20Z, verbatim): *"As a potential prune I would recommend holding fireblast until we project
lethal or to avoid control effects stopping it. Examples would be when counterspell decks are tapped out or don't seem
to have a counter or discard decks might try to make us discard it we may want to consider using it. (but likely not
forcing it)"*

- **Mechanism:** a Fireblast cast from hand, identified by `params.sacrifice_mountains_alternative`, is removed from
  the menu unless `aggroprune::FireblastOffered` returns true. The rule never forces Fireblast: when it is offered it
  is one option among the rest, and the pass stays.
- **Sites:**
  - Main phases: `MidrangeBurnDuel::CollectedActionAllowed`, census `site=main1` / `main2`. This hook applies in
    lockstep across search, rollout, d0 and the executor, never in human play, and `RestrictsCollectedActions` returns
    true while the lever or the census is on.
  - End step: `MidrangeBurnDuel::DuelResponseMenu` in the EndStep window, which drops labels that start with
    "Fireblast". It uses the instant-speed projection (`instant_only=true`).
- **Reasons Fireblast is offered** (the first that holds):
  1. **lethal.** The opponent's life ≤ `FireblastProjectedDamage(s, me, instant_only)`. This is how "project lethal"
     is made concrete, and the projection is deliberately *optimistic* so that it errs toward offering:
     - Fireblast itself counts 4 while two Mountains remain; tapped ones count, because the USER noted it can
       sacrifice tapped Mountains. Without two Mountains it counts 4 only if 6 mana remain.
     - Each other DirectDamage burn spell in hand is paid from untapped lands, cheapest first, plus 1 land for an open
       land drop with a land in hand. Spectacle costs count as the cost.
     - Searing Blaze counts its landfall damage when landfall is possible. Price of Progress counts 2 × the opposing
       nonbasics.
     - On our own turn (not in the instant-only projection): the combat power of untapped creatures that are not
       summoning-sick or have haste; Lavamancer +2; Chandra +2.
     - Blockers are ignored.
  2. **discard.** The opponent's list has `hand_disruption` and the opponent holds a card. Fireblast is exposed to
     discard, so using it now is a real option.
  3. **counter-window.** All of these hold:
     - the opponent's list has counterspells (the CounterSpell template, the counter params, or Vodalian Hexcatcher);
     - no Hexcatcher is on their battlefield;
     - they have no untapped land, or an empty hand.
     This is the USER's "counterspell decks are tapped out or don't seem to have a counter".
  4. **mustkill** (my addition, see Q2). An opposing must-kill creature has toughness minus damage ≤ 4. Fireblast is
     also MBurn's only 4-damage removal, and holding it would make killing a must-kill body impossible.
  5. Otherwise the rule returns "held" and the option is dropped.
- **Soundness:** lossy. It gives up early Fireblast-as-tempo lines. The lethal projection ignores blockers and
  lifegain in the optimistic direction, so the rule never drops a Fireblast that completes a real kill this turn. A
  two-turn setup that fires Fireblast now for a kill next turn is lost; that is the USER's intent.
- **Estimate:** Fireblast decisions are 25.1% of MBurn's proxy with 42 options on average, and the hold removes
  Fireblast from most of them before the kill turn; a cut of about 15-20% of MBurn work, own and forecast →
  **~0.45-0.6 CPU-h**.

### 2.4 MTG_DUEL_MBURN_BLAZE_SHORTLIST (MBurn; lossy, OFF)

- **Mechanism:** Searing Blaze's creature targets are cut to at most three:
  - **K1:** the best creature a 1-damage hit kills;
  - **K3:** the best creature a 3-damage hit kills, offered only when landfall is possible;
  - **V:** the most valuable creature. The value is owner tier<<24 + must-kill<<22 + power<<8 + toughness.
  Pins that pair a removed creature are erased.
- **Confounders (the full menu is kept):** three or fewer creatures; any creature whose definition is unknown; the
  human; `DecisionUnpruned(FixedBurnTarget)`.
- **New engine hook:** `DecisionProvider::MultiBurnCreatureShortlist`, a default no-op, called from
  `FixedBurnCandidates` (`src/core/SpellEffects.h`, the `Targeting::Multi` block). A list the provider empties is
  ignored. The hook only gives the provider the chance to restrict; the engine makes no choice.
- **Files:** `MidrangeBurnDuel::MultiBurnCreatureShortlist`; `aggroprune::BlazeShortlist`, `BlazeValue` and
  `BlazeLandfallPossible`.
- **Soundness:** lossy. It drops the third-best 1-damage kill, among others.
- **Estimate:** 37.7% of the proxy with 21 options on average; a cut of 30-50% of those → **~0.35-0.6 CPU-h**.

### 2.5 MTG_DUEL_MDFC_LAND_LAST (Stompy + Merfolk; lossy, OFF)

- **Mechanism:** the land face of an MDFC (Turntimber Symbiosis, Sink into Stupor) is not offered as the land drop
  while another land in hand can be played instead.
- **Confounders (the land face is kept):**
  - two or more copies of the card in hand;
  - the opponent has `hand_disruption`;
  - no other land in hand;
  - every other land in hand would enter tapped (`LandWouldEnterTapped`).
- **Files:** `StompyDuel::LandPlayOffered` and `MerfolkDuel::LandPlayOffered`; `aggroprune::MdfcLandFaceOffered`.
  `LandPlayOffered` receives the synthesized back-face definition, which carries `mdfc_front_name`.
- **Soundness:** lossy. It gives up the line of playing the MDFC land to keep a basic for a later landfall or
  colour.
- **Overlap:** this may duplicate spd-prunefw's generic land-drop order. See Q7.
- **Estimate:** Turntimber is 27.4% of Stompy's proxy and Sink 9.8% of Merfolk's; the back face roughly doubles the
  land choice → **~0.3 CPU-h (Stompy) + ~0.3-0.5 CPU-h (Merfolk)**.

### 2.6 MTG_DUEL_MERFOLK_HEX_VICTIM (Merfolk; lossy, OFF)

- **Mechanism:** in Merfolk's after-cast response menu, for each route and target, only the **two** least valuable
  sacrifice victims for Vodalian Hexcatcher are kept. Victim values:
  - Hexcatcher itself: 4;
  - lords: 3;
  - Tide Shaper: 1;
  - others: 0.
- **Confounders:** the rule does not apply in the AfterAttackers / AfterBlockers windows, where the victim's combat
  role matters, or to the human.
- **Files:** `MerfolkHexVictimFilter` (static, called in `MerfolkDuel::DuelResponseMenu` after the base call);
  `aggroprune::ParseHexLabel`, `HexVictimValue` and `HexVictimDrops`.
- **Soundness:** lossy. Two equally cheap victims can differ in value, for example a summoning-sick body against one
  that can attack.
- **Estimate:** 1,872 after-cast leaves; a cut of 30-50% → **~0.2-0.4 CPU-h**.

### 2.7 MTG_DUEL_STOMPY_NO_VICTIM_FOLD (Stompy; SOUND fold, **default ON**)

- **Mechanism:** Natural Order already offers one victim per distinct name. This fold also merges functionally
  identical one-drop mana elves across names: Llanowar Elves, Fyndhorn Elves and Elvish Mystic. Sacrificing one of
  them is the same game state up to name, and `LegendCopiesInterchangeable` is the identity test.
- **Confounders:** a victim that is not a functional one-drop elf is never merged. An elf with counters, an aura or
  damage is a different state and stays separate (the interchangeability check).
- **New engine hook:** `DecisionProvider::SacCostVictimShortlist`, a default no-op, called in the TurnSolver Natural
  Order victim loop (~line 50773) when there are more than 1 victims, outside human play and `DecisionUnpruned`. The
  result is used only if it is non-empty and smaller.
- **Files:** `StompyDuel::SacCostVictimShortlist`; `aggroprune::IsFunctionalOneDropElf` and `NoVictimShortlist`.
- **Identity test:** `test/unit/test_duel_aggro_prunes.cpp` checks that the three elves are functionally identical as
  read from the live `cards.json`: cost, P/T, types, abilities and parameters. If any entry changes, the test fails,
  and so does the fold's premise.
- **Soundness:** sound identity fold. Per CLAUDE.md a sound collapse defaults ON. It must still be accepted as a play
  change (smoke/regression GT), because the name chosen can move the digest.
- **Estimate:** ~0.2-0.3 CPU-h. Natural Order holds 36.5% of Stompy's proxy, but the elf overlap is usually only 2-3
  victims.

### 2.8 MTG_DUEL_STOMPY_NO_VICTIM (Stompy; lossy, OFF)

- **Mechanism:** Natural Order victims are cut to the cheapest class only: mana value ≤ 1, or a token.
- **Confounders:** when no class-0 victim exists, the menu is unchanged.
- **Soundness:** lossy. Sacrificing a bigger green creature is sometimes right, for example a summoning-sick body
  when the elf's mana is needed this turn.
- **Estimate:** a further **~0.3 CPU-h** on top of the fold.

### 2.9 MTG_DUEL_MBURN_MOUNTAIN_FIRST (MBurn; lossy, OFF)

- **Mechanism:** this extends item 11 (the T1 Mountain rule, ON) past turn 1. A nonbasic land (Fiery Islet and
  similar) is not offered as the land drop while a basic in hand covers the colours needed.
- **Confounders (the full menu is kept):** a colour only the nonbasic makes that a spell in hand needs. (int13k-g: the
  branch's 4-land reopen is removed per the USER's 12-31 ruling "Mountain over Fiery Islet always"; with no cut-off the
  `punishes_nonbasics` flip is moot.)
- **Files:**
  - `MidrangeBurnDuel::LandPlayOffered`, where the rule runs after item 11;
  - `GreedyLandHonoursOffer`, which returns true while the lever is on, so the beyond-horizon greedy agrees with the
    search menu;
  - `aggroprune::MountainFirstOffered`.
- **Soundness:** lossy. It holds Fiery Islet back for its card draw later; the USER's burn-versus-basics ruling
  (basics first for fetches) points the same way.
- **Estimate:** **~0.3 CPU-h**. Land choice halves where both faces are open.

### 2.10 MTG_DUEL_MBURN_WINDOW_MUSTKILL (MBurn; lossy, OFF)

- **Mechanism:** in MBurn's EndStep response window, single-target DirectDamage aimed at a creature is kept only when
  `deckprune::BurnCreatureTargetAdmitted` accepts the target, i.e. a must-kill creature. Face burn is always kept.
  The labels have the form "X -> face" / "X -> name". In the active state, the responder is player 1.
- **Files:** `MidrangeBurnDuel::DuelResponseMenu`, which builds an admit-flag vector and moves only while the lever is
  on; `aggroprune::StripTags` and `BurnWindowOptionAdmitted`.
- **Soundness:** lossy, with the same class as item 10, applied at the end step.
- **Estimate:** 436 leaves → **~0.1-0.2 CPU-h**.

### 2.11 Threshold rulings applied (USER 2027-01-02 ~13:20Z)

The USER, verbatim: *"Stompy feels a little light on mana? Maybe its all right because of mana creatures, though, but
I think your idea of increasing it to 6 is best. The rest seem fine. We don't need extra for Fireblast because it can
sacrifice tapped mountains."*

| deck | `EarlyLandThresholds` | change |
|---|---|---|
| Stompy | **{3, 6}** | raised from {3, 4}; `test/unit/test_s12fix_manaland.cpp` updated to match |
| Merfolk | {3, 4} | confirmed |
| MBurn | {3, 4} | confirmed, with no extra for Fireblast |

The three headers now carry "USER 2027-01-02" notes in place of the PLACEHOLDER comments. This is a play change (not
a prune) and is accepted through the normal GT flow.

### Total

With every lossy lever on, the estimate is **~5-7 CPU-h of the 46.1 turn CPU-h on set 11 (about 11-15%)**. The fold
alone (ON) gives ~0.2-0.3 CPU-h. More than half of the total lands in forecasts OF Merfolk and Stompy, which means
EE's moves get faster.

## 3. Ranking (value for the current five decks)

1. **MERFOLK_ISLAND_SHORTLIST**: ~1.2-2.0 CPU-h. It covers the widest menus in the set (up to 1,257 root options) and
   mostly speeds up EE's forecasts.
2. **MERFOLK_IMAGE_SHORTLIST**: ~1.0-1.4 CPU-h.
3. **MBURN_FIREBLAST_HOLD**: ~0.45-0.6 CPU-h, and it is the USER's own proposal.
4. **MBURN_BLAZE_SHORTLIST**: ~0.35-0.6 CPU-h.
5. **MDFC_LAND_LAST**: ~0.6-0.8 CPU-h across both decks, but it may overlap prunefw.
6. HEX_VICTIM, then MOUNTAIN_FIRST, then STOMPY_NO_VICTIM, then WINDOW_MUSTKILL.
7. STOMPY_NO_VICTIM_FOLD is small, but it is sound and ON.

## 4. Design only (not implemented)

- **Merfolk lookahead block-set prune.** Block declarations cost 162M `la` at 11.6 per call. This is the largest
  remaining Merfolk cost, and it is engine-side (the block search), so it needs a provider hook into block
  enumeration. One candidate rule: do not chump-block with a lord unless lethal is at stake.
- **Magma Jet twin cap.** This needs an engine hook on the scry twin count; scry 2 already gives 5 dispositions.
- **Vial-vs-cast dominance.** Casting a creature with mana when a Vial counter could put it in is dominated when mana
  is otherwise unused. The proof needs a look at flash and the response windows first.
- **Stompy mana-dork deploy-all.** This needs a plan-level hook.
- **Sink into Stupor target shortlist.**
- **Face-burn timing fold.** Bolting face at end step instead of in main is the same outcome when no sorcery-speed
  payoff exists.
- **MBurn main-2 re-entry loop.** This is a defect (I2 in `duel-idea-move-time.md`) owned elsewhere.
- **Cast-order permutations.** The per-deck USER orders already cover these.

## 5. Validation plan

1. **Census (one pooled batch, all levers OFF, `MTG_DUEL_PRUNE_CENSUS=1`)** on the set-11 pairings that involve the
   three decks. It gives counted before/after menu sizes per prune and site, with play byte-identical, because the
   census changes nothing. This replaces the estimates in section 2.
2. **Identity check for the fold.** Run the unit test. Then run smoke with the fold ON against the committed tree:
   every game must either be identical or differ only in which elf's name was sacrificed. Accept the GT as a play
   change.
3. **Per-prune A/B** (heurarm per-job slots, so one pooled batch carries every arm) on the touched pairings:
   - Merfolk, Stompy and MBurn against each of the five decks, with both seats;
   - held-out seeds, sized to the effect.
   The bar: win% net ≥ 0 per deck, and move-time p50/p90 for the searching side and for the opponent that forecasts
   it.
4. **Large-budget check (DPE / d8 b0)** on every game that the A/B makes worse. Confirm on a separate seed set
   (variance). Root-cause any non-clairvoyant loss, on both sides: the opponent's forecast can be the defect.
5. **USER agreement** for each lossy lever before it defaults ON (CLAUDE.md, the prune rule of 2026-12-22).

## 6. Risks

- **The Fireblast projection is optimistic** (no blockers, no lifegain, no counterspell). It errs toward offering,
  which costs speed, not play quality. A pessimistic projection would drop real kills.
- **The counter-window test** reads the deck list, not known cards. Against a counterspell deck with open mana,
  Fireblast is held even when it would resolve. This is the USER's stated trade.
- **Forecast fidelity.** These prunes also shape the forecast OF each deck. A lossy one makes EE predict a weaker
  Merfolk or Stompy. The A/B must therefore watch EE's win% as well as the pruned deck's.
- **Census helper.** `aggroprune::Census()` is a local stand-in: `wip/spd-prunefw` was not on origin when this work
  was done. It uses the same env name (`MTG_DUEL_PRUNE_CENSUS`) and line format. When prunefw's PruneGate lands, the
  merge should redirect `aggroprune::Census` / `CensusOn` to it. This is a one-function change.
- **Two new engine hooks** (`MultiBurnCreatureShortlist`, `SacCostVictimShortlist`) are restriction-only and
  default no-op. Their call sites check the human and `DecisionUnpruned`.

## 7. Questions for the USER

**Q1. MOUNTAIN_FIRST beyond turn 1, and the reopen at 4 lands.**
Item 11 (ON) holds Fiery Islet on turn 1. My lever extends the hold to every turn while a basic Mountain in hand
covers the colours, and lifts it once MBurn has 4 or more lands. The exception: against a nonbasic-punishing deck it
keeps holding.
Is holding Islet until 4 lands how you play it, or do you cash it in earlier?
Default: 4-land reopen, lever OFF until the A/B.
**Answered (int13k-g):** the USER's 12-31 ruling "Mountain over Fiery Islet always" -- no land-count cut-off. Applied in
int13k-g (`MountainFirstOffered`, its unit test); the lever stays DEFAULT OFF until its census + A/B.

**Q2. Adding "must-kill" to the Fireblast hold.**
Your ruling names two reasons to offer Fireblast: projected lethal, and avoiding control effects (counterspells
tapped out, discard). I added a third: an opposing must-kill creature that 4 damage kills. Fireblast is MBurn's only
4-damage removal, so holding it could leave, for example an opposing lord alive with no answer.
Keep it?
Default: keep.

**Q3. What "project lethal" should count.**
The projection counts:
- Fireblast (4, using tapped Mountains);
- every burn spell castable from untapped lands, plus one land drop;
- Blaze's landfall damage, and Price of Progress at 2 per opposing nonbasic;
- on our own turn, unblocked combat power, Lavamancer +2 and Chandra +2.
It ignores blockers and lifegain, so it errs toward offering.
Should it subtract blockers? That would make the hold stricter: faster, but occasionally blind to a kill through a
chump.
Default: keep it optimistic.

**Q4. Searing Blaze shortlist size.**
Blaze keeps three targets: the best 1-damage kill, the best 3-damage kill if landfall is possible, and the most
valuable creature.
Is three right, or do you want the second 1-damage kill too (four)?
Default: three.

**Q5. Hexcatcher keeps two victims.**
Hexcatcher's sacrifice keeps the two least valuable victims per target. The ranking is plain creatures (0) < Tide
Shaper (1) < lords (3) < Hexcatcher itself (4).
Is two enough, and is that ranking how you would choose?
Default: two.

**Q6. Islanding our own land.**
The island shortlist drops Merfolk's own lands as Spreading Seas / kicked Tide Shaper targets. The line it loses is
turning our own land into an Island for islandwalk against a deck that has none, or to fix colours.
Acceptable?
Default: drop own lands. The A/B will show it.

**Q7. MDFC land-face overlap with spd-prunefw.**
MDFC_LAND_LAST (Turntimber, Sink into Stupor) may duplicate spd-prunefw's generic land-drop order. If prunefw's order
covers MDFC faces, should this lever be retired at the merge?
Default: keep both until the merge, then keep whichever the census shows is firing, and delete the other (no dead
levers).

**Q8. The Natural Order elf fold is ON by default.**
It is a sound identity fold (the three one-drop elves are identical in `cards.json`, guarded by a unit test), so per
the rules it defaults ON and is accepted as a play change. This is for your information only; say if you want it OFF.

## Status

- **Code** (branch `wip/spd-pruneaggro`):
  - `src/ai/duel/AggroPrunes.h` (new);
  - `src/ai/HeuristicArm.h` (10 slots);
  - `src/ai/DecisionProvider.h` (2 hooks);
  - `src/core/SpellEffects.h` (Blaze hook call);
  - `src/ai/TurnSolver.cpp` (Natural Order hook call);
  - `src/ai/duel/{Stompy,Merfolk,MidrangeBurn}Duel.{h,cpp}`;
  - `test/unit/test_duel_aggro_prunes.cpp` (new, 8 cases);
  - `test/unit/test_s12fix_manaland.cpp`;
  - `CMakeLists.txt`.
- **Not run:** no build, no unit tests, no games (per the brief).
- **Syntax check (g++ `-fsyntax-only`, int13kf flags, through the lane):** clean on StompyDuel.cpp, MerfolkDuel.cpp,
  MidrangeBurnDuel.cpp, TurnSolver.cpp (which includes SpellEffects.h / DecisionProvider.h / HeuristicArm.h and its
  static_assert), test_duel_aggro_prunes.cpp and test_s12fix_manaland.cpp. It does not link, so the unit tests have
  not been run.
