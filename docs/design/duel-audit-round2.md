# Duel limitation audit, round 2: consolidated findings and fix plan (EE vs the 16-deck gauntlet)

Status: AUDIT + PLAN (2026-12-06). Read-only. Nothing was built or run. Parent session 9343bb0f.
Code basis: `wip/duel-s1` at `2c1c4dc68` (this branch, `wip/duel-audit2`, is based on it). Every file:line below is
at that commit.
Sources: five round-2 reports (`logs/duel/audit2/G1.md`: EE, Mill, Anti-Lifegain, Breaching; `G2.md`: the three burn
decks, Prevent Damage, Dragons; `G3.md`: Creature Giving, Critter, Cyclone, Elementals; `G4.md`: Giants, Merfolk,
Spirits, Stompy; `EN.md`: engine-wide). Round 1 is `duel-deferral-audit.md` (56 rows, gaps E1..E12). The provider
inventory is `duel-provider.md` (A.1-A.3, B).

Deck codes: EE Enchanted Evening (side A); MIL Mill; AL Anti-Lifegain; BD Breaching Dragonstorm; BRN Burn; 1DB 1 Drop
Burn; MRW Modern RW Burn; PD Prevent Damage; DRG Dragons; CG Creature Giving; CL Critter Lifegain; UC Unpredictable
Cyclone; LFE Landfall Elementals; GNT Giants; MER Merfolk; SPI Spirits; STO Stompy Surprise.

## 1. Purpose, the USER's request, and the rulings (verbatim)

**The request (USER, verbatim, 2026-12-06):** *"I suspect there are a lot of these kind of limitations in the engine or
in card implementations that do not work well in 1v1. We should analyze and fix all of them."*

**The trigger example.** Unpredictable Cyclone's Emrakul annihilator is implemented as "destroy N of the defender's
permanents", picked by the attacker. The rules say the DEFENDING player sacrifices N permanents of its choice. USER:
*"Right, the opponent must choose for Annihilator."* Against the goldfish (a passive opponent with no permanents) that
shortcut was harmless. In a real 1v1 duel it is wrong. This audit looks for every such limitation.

**What this document is.** One deduplicated table of every round-2 finding (section 2), the corrections it makes to
round 1 (section 3, also applied in place in `duel-deferral-audit.md`), the general fixes that cover many rows
(section 4), an ordered fix plan of one-agent work packages (section 5), and the questions only the USER can answer
(section 6).

**USER rulings (2026-12-06, VERBATIM, each followed by the agreed reading as recorded in `logs/duel/audit2/RULINGS.md`):**

1. "We will have to work on removing and editing prunes for the purposes of 1v1 play, likely in a separate provider, but
   with some code in common."
   -> duel-provider.md B: per-deck duel provider inherits the goldfish provider; shared duel base; overrides
   prunes/folds that assume a passive opponent.
2. "Toxic Deluge should indeed be unpruned with a real opponent." / "If they have no creatures, though, it can remain
   pruned."
   "I wouldn't search X most of the time. Usually you just want to wipe everything on their end. The only
   counterexamples are cases where the life cost is heavy for less benefit, say if we need to pay a lot extra to kill
   one less-threatening creature or if our own creatures are at risk."
   "As a user the fast majority of the time I am just wiping their board, but very occasionally the other case comes
   up. Mostly it happens when you have a board as well and need to worry about your creatures dying, since the opponent
   having a large creature usually means a lot of damage next turn. (so you may as well pay the extra life to get rid of
   it)"
   "Or in rare cases where we have more creatures or more useful creatures that would die. In Cyclone our creatures are
   huge and only rarely die. As a side note playing Toxic Deluge with Emrakul out to wipe their board can be quite good,
   since the Deluge can ensure they cannot sacrifice their creatures to annihilator or block any of the damage."
   -> Cyclone duel: Deluge pruned iff the opponent controls no creatures (Opalescence-animated enchantments count). X
   candidates = {X_all = max opposing toughness}; plus a lower opposing-toughness breakpoint only when it spares own
   creature(s) X_all kills. NOTE (audit G3): Toxic Deluge has NO implementation (no pay-X-life, no -X/-X): implement the
   card first (mtg-rules skill).
3. "Right, the opponent must choose for Annihilator." -> the defending side's own search/provider chooses the
   sacrifices (ApplyAnnihilator SpellEffects.h:28754 takes oldest permanents today).
4. "I suspect there are a lot of these kind of limitations in the engine or in card implementations that do not work
   well in 1v1. We should analyze and fix all of them."
5. Giants Pyroclasm-first discard: "Not if the opponent has small creatures." -> dropped when an opposing creature has
   toughness <= 2.
6. Ghalta hold-back: "Yes, if the opponent has sweepers or sweeper-like effects." -> offered (searched option) vs
   opponent decks with sweepers/sweeper-like effects (EE counts: Wave+Opalescence sweep).
7. Stompy Natural Order Vaultborn: "That might make sense, but it is less obvious to me. I suppose if our opponent is
   known for removal and especially the type that exiles (so that Worldspine Wurm is not so great) it would be quite
   good because it refills our hand. Otherwise you probably want the immediate threat." -> Vaultborn added to the pool
   vs removal-heavy, esp. exile, opponents (EE: O-Ring, Wave); else unchanged.
8. PD Living Wish: "Yes, but I would consider pruning it if the cards are poor against the opponent." -> duel Wish list
   adds Shriekmaw / Acidic Slime, pruned when they are poor vs this opponent (no good targets).
9. PD Rolling Earthquake / Pyrohemia X: "We should offer an X that kills all of the opponent creatures, but also the X
   that keeps our own creatures alive. I guess you are right that we should also consider the option that is the best
   for our life projection for next turn. (taking into account lifegain, opponent attack damage and the damage from the
   spell)" -> X candidates = {kill all opposing creatures; largest X keeping own creatures alive; X maximising own
   projected life next turn (spell damage to us + lifegain triggers + opponent's projected attack)}.
10. Flamekin Harbinger: "Yes, they should be searchable in the specific situations where they are good. When your
    opponent plays small creatures you might want Fury and when they rely on certain Artifacts or Enchantments you
    might want Foundation Breaker." -> Fury offered vs small-creature opponents; Foundation Breaker vs
    artifact/enchantment-reliant opponents (EE yes).

**Pending USER answer (recorded with the rulings):** the per-matchup OPPONENT PROFILE (has sweepers / exile removal /
small creatures / relies on artifacts-enchantments), which rulings 6, 7, 8 and 10 need. Default: derived automatically
from the opponent's decklist card data (matchup knowledge), not hand-written. See section 4 G8 and question Q1.

**Two different "ruling 7"s.** EN.md and G1.md cite "USER ruling 7" for the Parallax Wave + Opalescence end-step
sweep. That is EE's goldfish lock-cluster ruling (`GameState.h:2323`, `GameEngine.cpp:372`), not ruling 7 above.
This document calls it the **EE sweep ruling**.

## 2. Master table (deduplicated)

**How it was deduplicated.**
* 89 report rows became 65 findings. Where several agents found the same thing, the row lists every source ID and keeps
  the stronger, verified statement.
* G1-G4 read `8b53f3356` plus the uncommitted WIP that became `2c1c4dc68`. Spot checks found the same line numbers at
  `2c1c4dc68` (ApplyAnnihilator 28754, FindBurnKillTarget 6566, TypeStaticsOnBattlefield 1405, WaveTargetable 753,
  Surgical 1643, Archive Trap 30644, the PD X rules 28406 / 95671, and others).
* Rows marked **(v)** were re-read by the consolidator at `2c1c4dc68`. That includes every row where two sources
  disagreed, and every correction to round 1.

**Columns.**
* **Dir** (direction): "pro-EE" means the duel over-states EE today. "anti-EE" means it under-states EE. "neutral" covers
  mixed and latent rows.
* **Sev** (severity): how often the row changes a duel result.
* **Layer:** card impl / engine / provider / channel (DuelChannel, projections, messages) / driver (DuelRunner turn
  structure and windows) / search leaf.
* **Status:** new / known-deepened (a round-1 or provider-doc item, with what it missed) / correction (round 1 is
  wrong; see section 3).

### 2.1 Target legality and protection

| ID | Sources | Deck(s) | Card / mechanism | Code (at 2c1c4dc68) | Rules vs engine | Dir | Sev | Layer | Status |
|---|---|---|---|---|---|---|---|---|---|
| R2-1 (v) | G2-1, G3-4, G4-5, G3-22 (target part) | BRN, MRW, 1DB, UC, SPI, MER, LFE vs EE | **Opposing hexproof/shroud ignored by legacy target helpers.** Searing Blaze/Blood, Grim Lavamancer, both Ulamogs' cast triggers, White Orchid's destroy, Spreading Seas, kicked Tide Shaper, Fulminator | `AIEngine.cpp:10886` FindOpponentCreature; `TurnSolver.cpp:17698` HasLegalCreatureTarget; `SpellEffects.h:6566` FindBurnKillTarget; `TurnSolver.cpp:80694-80700` (rollout Blaze); `TurnSolver.cpp:51893-51895`, `SpellEffects.h:20787` (Lavamancer); `SpellEffects.h:22981` CastTriggerTargetClasses (reads only `CreatureHasShroud`, `:7354`, which never reads the keyword); `SpellEffects.h:24311-24316` (Orchard set); `:6908` LandHasShroud (used by Seas `:7625`); `DecisionProviders.cpp:30270-30288` (Tide Shaper); `SpellEffects.h:26569-26600` (Fulminator) | CR 702.11b / 702.18a: an opposing hexproof or shroud permanent cannot be targeted. In the other state, Sterling Grove's grant (under Opalescence, every EE enchantment creature; under Enchanted Evening, every EE permanent, lands too) and Lightning Greaves arrive as a baked `Keyword::Hexproof` (`DuelChannel.cpp:174`, `:185`). These sites test only `IsCreature()`, or only shroud computed in-state, so they target illegally. Blaze is castable at all only because of that illegal target. The right test exists twice: `SpellCanTargetPermanent` (`SpellEffects.h:62868`), and `CtrlOppUntargetable` (`:7387`), which is gated on `ctrlperm::Active` and so is inert in a duel | anti-EE | MED | engine | new **DONE** (WP1, f4c250489: `OpposingUntargetable` replaces the ctrlperm-gated CtrlOppUntargetable at every opposing-target site; A/B vs base8 (900 paired duel games, 90 per deck x AL BRN CL CYC LFE MER MRW 1DB PD SPI, binary-only difference): 897/900 byte-identical; MER +0.011 (se 0.011, 1->EE), MRW -0.011 (se 0.011, 1->opp), all others 0; total +0.000 (se 0.002), 1 vs 1 flips. Goldfish + control identity: 20 jobs / 110 games byte-identical. Units 4487/4487 (6 new WP1 cases)) |
| R2-2 (v) | G1-02 | EE vs GNT (3 Greaves), DRG (1) | **Wave combat window ignores computed shroud** | `DuelChannel.cpp:753-757` WaveTargetable (`CreatureNow && !Hexproof keyword`), used `:580`, `:784` | The window runs in the ATTACKER's real state. There, Greaves' shroud is computed (`CreatureHasShroud`), not a keyword, so EE exiles the equipped (hasty, biggest) attacker illegally. The main-phase and sweep paths use `FadeExileTargetLegal` (`SpellEffects.h:23984`), which is right. The 53655a951 FoV/shroud fix did not touch this predicate | pro-EE | MED (GNT) / LOW (DRG) | driver | new; **DONE** (WP2 `83b050947`: `WaveTargetable` = `FadeExileTargetLegal(s, p, 1 - active)`, so computed Greaves shroud counts in the window, the leaf price and the lookahead; A/B below) |
| R2-3 | G3-5 | UC | FreeCastTakeDominated counts illegal targets | `DecisionProviders.cpp:41058-41090` | The fold to "take" assumes the mandatory Ulamog trigger can land on an opposing permanent. It counts opposing permanents without a legality check, so behind Grove + Enchanted Evening it folds to "take" while the trigger must hit UC's own permanents | pro-EE | LOW | provider | new **DONE** (WP1, f4c250489: FreeCastTakeDominated / TakeFreeCast count only targetable opposing permanents; A/B see R2-1) |
| R2-4 | G3-8 | UC (Emrakul 4), CL (Auriok Champion) | Protection from colours not baked onto projections | `DuelRunner.cpp:272` SearchFov (no protection test); `DuelChannel.cpp:150-185` Snapshot | Emrakul has protection from coloured spells, so FoV cannot target it in the cycle window under Enchanted Evening. The engine lets it | pro-EE | LOW-MED | channel + driver | known-deepened (E12, UC Emrakul row) |
| R2-5 | G3-19 | CL | Daxos: simultaneous-death look-back | `SpellEffects.h:23256-23279` (DestroyRemoveTogether erases all, then fires) | CR 603.10a: Daxos dying alongside others triggers for each of them. Daxos is already erased, so it under-triggers. It is reachable in a duel through Calming Verse under Enchanted Evening | pro-EE | LOW | engine | new |
| R2-6 | G2-14 | DRG | Scourge of Valkas / Dragon Tempest / Inferno pings as raw life loss | `SpellEffects.h:14526-14540` | These are DAMAGE from a source, so prevention, redirection and "a source dealt damage" watchers should see them. The engine writes `life -= n` with no damage event | neutral (EE prevents nothing) | LOW | engine | new; **DONE** (WP7 `f44974508` + `412454af5` + `cc537e3a6` + `efa912cc3`: the Scourge / Dragon Tempest / Inferno pings already call `MarkPlayerDealtDamage`, so they now cross as noncombat Damage events and the owner replays them through its own damage replacements; unit `Duel WP7 (R2-6)`; DRG A/B 149/150 digest-identical, the one moved game is a Scourge enter-ping on a Wave return now crossing back as a reply; WP7 validation above) |

### 2.2 Choices that belong to the defender (annihilator, optional payments)

| ID | Sources | Deck(s) | Card / mechanism | Code | Rules vs engine | Dir | Sev | Layer | Status |
|---|---|---|---|---|---|---|---|---|---|
| R2-7 (v) | G3-1, EN8 (1)(3); ruling 3 | UC (Emrakul 4, Ulamog IG 1) | **Annihilator: the attacker picks the defender's sacrifices** | `SpellEffects.h:28754` ApplyAnnihilator; victim loop `:28784-28797` (first `controller == defender` in battlefield order); callers `GameEngine.cpp:1446`, `TurnSolver.cpp:86642`; order = EE's snapshot order (`DuelChannel.cpp:129-190`); crosses as Destroy (`DuelChannel.cpp:337`) | CR 702.86: the DEFENDING player sacrifices N permanents of its choice. The engine applies an oldest-first rule in the attacker's state over EE's projections. EE's earliest lands go first, and the mana Auras on them with them. EE never chooses, and the losses cross as Destroy (see R2-17) | anti-EE (mostly; board-dependent) | MED | channel + engine | known-deepened (E6) |
| R2-8 (v) | G3-3, EN8 (2) | UC vs EE | **Annihilator resolves before the defender's response window** | `GameEngine.cpp:1446` (annihilator) runs before `:1585` (`t_combat_response`) | With the trigger on the stack, EE may spend Wave counters (exile Emrakul) before choosing sacrifices, and would never sacrifice a Wave that still has counters. The engine sacrifices first and opens the Wave window afterwards | neutral (mixed) | MED | driver | new |
| R2-9 | EN17, G2-6 | 1DB (Chain Lightning 4) | Chain Lightning: the damaged player's optional {R}{R} copy | `SpellEffects.h:30586-30609` ("the passive opponent never exercises this optional payment") | The payment belongs to the damaged player, and the duel never offers it. Inert against EE (no red source). Live in a red mirror | neutral | LOW | channel (choice callback) | new |

### 2.3 Response windows, turn structure, instant speed

| ID | Sources | Deck(s) | Card / mechanism | Code | Rules vs engine | Dir | Sev | Layer | Status |
|---|---|---|---|---|---|---|---|---|---|
| R2-10 (v) | G1-01, G3-3 (stale part) | EE vs every deck that removes in its main 1 (AL Reverent Silence / Fiery Justice, BD Call Forth, SPI Skyclave, CL Unexpectedly Absent, MER Sink, burn on a 4/4 Wave) and vs UC annihilator | **Response windows read STALE resources** | `DuelRunner.cpp:1285` (ReadResources runs before the active side's turn); `:296-322` (Wave counters and FoV mana cached); `:187` (CombatResponse checks only `r->wave_left`); `:222` (FadeExilePermanent with `kProjBase+wave`, no check that the source exists); `:254` (CycleResponse `fov_mana`) | A Wave that left the battlefield (destroyed, exiled, bounced or sacrificed earlier in the turn) has no ability left to activate. The engine still spends its cached counters. Its exiles are linked to a projection that no longer exists, so `ReturnUnlinked` (`DuelChannel.cpp:257`) returns them at the next Project: a free Fog. FoV mana is likewise not re-checked after land destruction. (Unverified: where a returned attacker lands in EE's state.) | pro-EE | MED | driver | new; **DONE** (WP2 `83b050947`: `LiveWaves` / `LiveCanPay` in `DuelChannel.cpp`; every window re-derives the Waves still present and their counters net of this turn's spends, and Force of Vigor's mana against the responder's sources minus what the active turn destroyed or tapped; A/B below) |
| R2-11 (v) | EN1, G1-03 | EE vs every creature deck | **The Wave + Opalescence sweep runs at the wrong time in a duel** | `GameEngine.cpp:364-375` (the notional opponent-turn lambda: `t_opp_combat` at `:368` only in rollouts, then `PerformWaveOpalSweep` `:375`), run after EE's cleanup `:535-545`; `SpellEffects.h:24193`; rollout twin `TurnSolver.cpp:87157`; real turn `DuelRunner.cpp:1384`, then `Diff` `:1413` | The EE sweep ruling puts the sweep at the OPPONENT's end step, after it has developed. In the duel the sweep runs in EE's real state straight after EE's own turn, before the opponent's real turn. So creatures the opponent casts are not swept that turn: they block EE's next attack. The lookahead also runs the opponent's attack (`:368`) BEFORE the sweep (`:375`), the reverse of what the duel executes, so EE's search prices hits that the real game never deals. Sweeping at EE's own end step is also legal. Whether to sweep there, at the opponent's end step, or both is question Q2 | anti-EE | MED | driver | new |
| R2-12 | EN16 | STO (Worldspine Wurm, Vaultborn), SPI (Millicent), UC (Emrakul shuffle) | Owner's dies / leave triggers resolve only after the active side's whole turn | `DuelRunner.cpp:1384-1440` (one Diff after RunDuelTurn; Apply in the owner's state) | Wurm tokens, the Vaultborn copy and the Millicent Spirits should exist mid-turn, where EE could still answer them that turn (a sweep or the Wave) | anti-EE | LOW | channel / driver | new |
| R2-13 | G1-07, EN15 (EE part) | EE vs AL, BD, burn, sweepers | **EE's own instant-speed answers on the opponent's turn** | `DuelRunner.cpp:171-238` (the Wave only against attackers at combat), `:241` (FoV only on a Cyclone cycle); Sterling Grove card note ("folded ... nothing happens between our main phase and our next upkeep") | EE can: Wave its OWN Opalescence creatures in response to a wipe (they return after it resolves); Wave an opposing creature in response to an ETB or an activation, or a non-attacker (a mana dork, a lord); sacrifice Sterling Grove in response to its destruction and still tutor; pitch FoV at the end step. None of these windows exists | anti-EE | MED | driver + EE duel provider | known-deepened (E2; round 1 named only FoV) |
| R2-14 | EN15, G2-12, G3-26, G4-8 | LFE, MER, SPI (Aether Vial 3+4+4), LFE (Soulstoke), DRG/BRN/1DB/MRW/PD/AL/CL/STO/UC/CG | **Opponents' instant-speed plays on EE's turn** | `DuelResponseHooks.h` (two hooks only); `GameEngine.cpp:1584`; `DuelChannel.cpp:617` TricksOf (used only by the block prune) | Missing on EE's turn:<br>• Aether Vial / Soulstoke puts (flash blockers, end-step deploys after the sweep);<br>• firebreathing blockers (Scourge, Inferno);<br>• Pyrohemia and Lavamancer pings, and burn after blocks (Bolt x5 decks, Helix, Volley, Searing Blood, Fireblast, Needle Drop, Skullcrack);<br>• Swords on an attacker, Invigorate on a blocker, Heliod's lifelink grant, Dina's sacrifice pump, Unexpectedly Absent;<br>• end-step Crop Rotation, Worldly / Enlightened Tutor, Call of the Wild, Brainstorm / Long-Term Plans, Street Wraith cycling into Cyclone (a free Emrakul on EE's turn). | pro-EE | MED (aggregate; Vial is the largest) | driver | known-deepened (E2); corrects round-1 section 2 on Pyrohemia |
| R2-15 | G3-6 | UC vs EE | Remand vs EE's FoV in the cycle window | `DuelRunner.cpp:241-292` (FoV resolves via ApplyOwnerOp, with no response step) | The one off-turn window is one-sided: UC holds Remand ({1}{U}, 4 copies) and could counter FoV. The engine gives UC no response | pro-EE | MED | driver | new (E2 detail) |
| R2-16 | G1-12 | MIL vs EE | Archive Trap's free cost is never available | flag set only by the passive opponent's land turn and White Orchid (`SpellEffects.h:3947`, `:3977`, `:24396`); read at `:30644`, `TurnSolver.cpp:48364` | It is free if an opponent searched its library this turn. EE searches nearly every turn (fetches, Idyllic Tutor, Grove), and its held fetches crack at the END of Mill's turn (`DuelRunner.cpp:1038`). None of these sets the flag in Mill's state | pro-EE | LOW-MED | channel (+ E2 window) | known-deepened (s14 handoff; MIL row) |

### 2.4 Channel semantics and projection fidelity

| ID | Sources | Deck(s) | Card / mechanism | Code | Rules vs engine | Dir | Sev | Layer | Status |
|---|---|---|---|---|---|---|---|---|---|
| R2-17 (v) | EN9, G3-2, G1-06 | all (annihilator, Deluge, Massacre Wurm, EE+Opal SBA, EE's exile of tokens) | **Every graveyard-bound departure crosses as Destroy; an exiled token is never found** | `DuelChannel.cpp:337`, `:342` (`where()`: graveyard -> Destroy; a token missing from every zone -> Destroy); owner `ControlInject.cpp:658-690` DoDestroy (refuses Indestructible, redirects to umbra armor) | A sacrifice, a toughness-0 or -X/-X death, and an SBA death cannot be stopped by indestructible, umbra armor or regeneration. An exiled token does not "die". The owner replays them all as destroy: an indestructible permanent would survive a sacrifice, and an exiled token fires dies triggers. Latent today: no EE permanent is indestructible or umbra'd | neutral (latent) | LOW | channel | new **DONE** (WP3, a00cce7c5, branch wip/duel-wp3: per-turn `GameState::duel_leaves` records HOW a projection left (sacrifice at SacrificePermanentAt / Fleshbag; toughness-0 SBA at GameEngine SBA, SweepZeroToughnessSba, CounterPingKillAt, SbaKillDeadCreatures; exile / bounce at the Wave, O-Ring, cast-trigger exile, exile-all and bounce sites); new channel verbs Sacrifice (owner's SacrificePermanentAt) and Dies (simultaneous put-into-graveyard, no indestructible, no umbra armor); an exiled / bounced token crosses as Exile / Bounce; lethal damage stays Destroy. Regeneration does not exist in the engine, so the regeneration test is umbra armor + indestructible. A/B vs the WP1 arm (wp1/ab, 900 paired duels, 90 x AL BRN CL CYC ELE MER MRW 1DB PD SPI, binary-only difference): 899/900 byte-identical, 0 winner flips, every deck +0.000 (se 0.000); the one moved game (CL e063_g04) is EE's Wave exiling four Cat tokens, now Exile instead of Destroy (no dies lifegain, CL 28 not 30), same winner and round. Goldfish + control identity: 20 jobs / 110 games byte-identical to WP1. Units 4491/4491 (4 new in test_duel_leave.cpp; the 12-04 token test now expects the exile)) |
| R2-18 (v) | EN2, G1-04, G3-14 (gift half) | EE (lock) vs all 16 | **Enchanted Evening + Opalescence are not applied in the opponent's own state** | `SpellEffects.h:1405-1418` (TypeStaticsOnBattlefield: needs `deck_has_type_statics`, skips `def_absent`), `:1427-1437`; `:3854` (passive opponent's drop); `LandPlay.cpp:53-58`; `DuelChannel.cpp:79-83`, `:147-178` (EE/Opal projected `def_absent`) | Under EE+Opal every land is a 0/0 enchantment creature and dies before anyone gets priority (CR 704.5f): no mana, no fetch crack, MV-0 tokens die on arrival. In the opponent's state no type static exists, so its land drop taps for mana all turn, fetches crack, tokens and gifts live, and its creatures fight at printed P/T. AL "controls a Forest" there, so the free Reverent Silence stays castable. The land dies only at EE's next projection | anti-EE | MED | channel + engine | known-deepened (E5) |
| R2-19 (v) | G1-05 | EE vs MER (Seas), CL / LFE (counters), SPI / MER (lords) | Opalescence applied to PROJECTIONS in EE's state | `SpellEffects.h:14870-14871` (`d = def_absent ? nullptr`; the aura skip needs `d`), `:14885-14886` (base P/T = MV); `DuelChannel.cpp:160-161` (Snapshot bakes CombatPowerOf / LethalToughness into the base) | (a) Opalescence never animates an Aura, but a projected opposing Aura (Spreading Seas) has no definition, so it is animated: it blocks and is a Wave target. (b) The layer-7b overwrite replaces a baked P/T that already holds the owner's anthems (7c) and counters (7d), so boosted opposing creatures shrink to MV in EE's state | neutral ((a) mixed, (b) pro-EE) | LOW | channel + engine | new |
| R2-20 (v) | EN14, G4-1 | MER (Seas 2, Tide Shaper 4; Lord of Atlantis 4, Master of the Pearl Trident 4) | **Islandwalk IS live; what is missing is EE's side** | `SpellEffects.h:2756-2769` (LandTypeChangedToIsland matches by number); `DuelChannel.cpp:196-221` (Project re-pushes the land under the same `kProjBase+n`); `Blocking.cpp:23-31`, `:55-61` | In Merfolk's state the Aura or `islandize_target` keeps its host's number across projections, so the EE land stays an Island there. Islandwalk and Tide Shaper's pump work in Merfolk's attacks and in the defender's searched blocks. In EE's state the land keeps its types, colours and abilities: a Seas'd Temple Garden still makes G/W, a Seas'd fetch still fetches, and an Enchant-Forest Aura (Utopia Sprawl) stays on it. Nothing sweeps a Seas whose host is gone | pro-EE (EE's mana) | MED | channel | correction (MER row) |
| R2-21 (v) | EN7, G4-4 | SPI (White Orchid Phantom 1) | **EE's basic-land search from White Orchid is lost** | `SpellEffects.h:24394-24404` (placeholder "Opponent Basic Land", numbered `max+1` among opponent lands, so >= `kProjBase`); `DuelChannel.cpp:378-381` (Diff skips `IsProjection` numbers) | EE (the land's controller) may search for a basic, put it onto the battlefield tapped, and shuffle. The placeholder lives only in Spirits' state, and the Diff drops it silently (not even an `unsupported` note). EE loses the land and gets nothing, and no shuffle happens. The number can also alias a real projection | anti-EE | LOW | channel + card impl | correction ("already modelled" list) |
| R2-22 | EN10 | MER (Phantasmal Image 4), BD (Sakashima's Protege 2) | Copies of projections copy computed values | `SpellEffects.h:15117-15140` ChooseCopyEntrantIndex; `DuelChannel.cpp:150-177` | An Image copying an Opalescence-animated EE enchantment gets the "(opp)" name, no abilities, and the imposed creature type and P/T. By the rules it becomes that enchantment, with real text, and is not a creature unless an Opalescence applies in that state | neutral | LOW | channel + card impl | new |
| R2-23 | G3-20 | CL, LFE | Conditional statics frozen on projections during the other side's turn | `DuelChannel.cpp:150-171` (baked once) | Serra Ascendant's 30-life bonus, Heliod's devotion creature-ness and Daxos's devotion toughness re-evaluate continuously (CR 611.3). In EE's state they keep their snapshot value | neutral | LOW | channel | new |
| R2-24 | G1-10 | MIL vs EE | Mill's view of milled cards is the determinisation | `DuelChannel.cpp:110-128` HiddenLibrary; `:282-318` Diff (Mill / ExileTop / names); `:456-470` Apply ExileName | Milled cards are public. Mill mills fictional cards in its own state, so its same-turn reads (the Surgical target, Drown / Visions counts) use cards EE does not have. ExileName on EE's side skips EE's graveyard and never shuffles, and a milled-then-extracted card with no copy left crosses as ExileTop | neutral | LOW | channel | known-deepened (s14 handoff) |

### 2.5 Cross-side triggers and statics (owner's abilities on the other side's turn)

| ID | Sources | Deck(s) | Card / mechanism | Code | Rules vs engine | Dir | Sev | Layer | Status |
|---|---|---|---|---|---|---|---|---|---|
| R2-25 (v) | EN4, G2-10, G2-11 | PD | **PD's damage -> lifegain -> drain chain does not run across sides** (Tamanoa 3, Rhox Faithmender 2, Vito 3, Dina 2) | `DuelChannel.cpp:79-94` (whitelist / ArmCrossSide), `:409` (Life applied raw: `me.life += amount`); `SpellEffects.h:8661-8675` | Manabarbs and Spellshock damage to EE resolves in EE's state, where Tamanoa is `def_absent`. So PD gains nothing, Rhox does not double, and Vito / Dina never drain. Example: with Manabarbs + Tamanoa + Rhox + Vito out, EE tapping 5 lands should cost EE 5 + 10 life, but costs 5. Lifelink blockers on EE's turn (Rhox 1/5) gain undoubled life, with no drain | pro-EE | HIGH (PD matchup) | channel (E9) | known-deepened (round-1 PD rows understate it); **DONE** (WP7 `f44974508` + `412454af5` + `cc537e3a6` + `efa912cc3`: the active side's real state records each life event touching the other side (`GameState::duel_life`: Damage, Gain, SourceDealt), the Life message carries them and the owner replays them through GainLife (Faithmender, Pridemate / Thune / Heliod, Vito / Dina) and Tamanoa; the drains cross back as Apply's reply; Manabarbs projections are the other side's source (`ManabarbsAmountsSigned`); A/B PD -0.047, WP7 validation above) |
| R2-26 (v) | EN3, G3-14 | CG (Massacre Wurm 3; Suture Priest's enter half is E4) | **Massacre Wurm's death drain never fires on EE's turn** | `DuelChannel.cpp:79-83` (whitelist lacks `opp_dies_life_loss`); `SpellEffects.h:11143-11156` (FireOppCreatureDies; the "(opp)" projection has no definition) | "Whenever a creature an opponent controls dies, that player loses 2 life." EE creatures that die on EE's turn should drain EE: Opalescence attackers blocked, Calming Verse's own losses, every EE land when EE completes EE+Opal, gifted tokens dying as 0/0 enchantments | pro-EE | MED | channel + engine | known-deepened (round-1 Wurm row covers only the ETB); **DONE** (WP6 `bfed10fb1`: a projected Wurm drains from `OnCreatureDies` (`FireProjectionOppDies`) for every death in the active state; an EE projection that dies by SBA on the Wurm owner's turn fires the real Wurm (`FireSbaProjectionDies`); Apply replays are quiet; A/B below) |
| R2-27 | EN13, G2-13 | PD (Pyrohemia 1) | Pyrohemia's no-creature sacrifice is checked only at PD's end step | `SpellEffects.h:12519-12531` (skips `def_absent`; "the passive opponent takes no turns") | The trigger checks at every end step. At EE's end step with no creatures out, Pyrohemia should die. It lives one more PD turn | anti-EE | LOW | channel | new; **DONE** (WP6 `bfed10fb1`: Pyrohemia is cross-side by the key scan, checked at EE's end step and crosses as a Sacrifice; A/B below) |
| R2-28 | EN12 | CL (Auriok Champion 3) | "Whenever another creature enters, you may gain 1 life" | `DuelChannel.cpp:~214` (Project pushes projections with no enter cascade) | It should see EE's Opalescence creatures entering on EE's turn (the same class as the Wardens) | pro-EE | LOW | channel (E4) | known (E4; card missing from the Warden row); **DONE** (WP6 `bfed10fb1`: projected Auriok / Soul and Essence Warden / Soul's Attendant / Suture Priest / Hamletback watch the active player's entrants; Hamletback's counters cross as `MsgKind::Counters`; replay `B9__critter__e003_g17n` T6: Grove + O-Ring entering as creatures give CL +4; A/B below) |
| R2-29 | EN11, G4-3 | MER (Phantasmal Image 4); GNT Tectonic Giant (known) | **Phantasmal Image's "becomes the target -> sacrifice" vs E10 linked exile** | `DuelChannel.cpp:~176` (`def_absent`); E10 link / Return `DuelChannel.cpp:244-345` | When EE's Wave or O-Ring targets an Image, the Image is sacrificed and never returns. Since E10, it is exiled LINKED instead, and comes back (as a new copy) when that Wave or O-Ring leaves; every Wave + Opalescence self-exile is such a leave | anti-EE | LOW | card impl + channel | correction (round-1 section 2); **DONE** for Phantasmal Image (WP6 `bfed10fb1`: `SacrificeTargetedImageCopy` at the Wave / O-Ring / Force of Vigor resolutions; the Wave counter stays spent). **Tectonic Giant stays OPEN**: its mode is the Giants player's choice (needs the WP4 defender-choice route, a fixed pick would be a heuristic) and mode B needs an owner-side impulse-exile message |

### 2.6 Card implementations missing or collapsed

| ID | Sources | Deck(s) | Card / mechanism | Code | Rules vs engine | Dir | Sev | Layer | Status |
|---|---|---|---|---|---|---|---|---|---|
| R2-30 (v) | G3-7; ruling 2 | UC (Toxic Deluge 2) | **Toxic Deluge has no implementation** | `cards.json` (params only `goldfish_inert`, template `custom`; its own note says "the pay-X-life cost and the -X/-X sweep are NOT modelled"); no -X/-X-all param in `CardDatabase.h`; companion ranks `DecisionProviders.h:4888` (`kCycTierDead`), `DecisionProviders.cpp:42398`, `:42450`, `:41124-41140` (AdmitRemandOnlyCast keyed on `goldfish_inert`) | Un-pruning needs: (a) an X-life additional cost (life paid, not damage); (b) -X/-X until end of turn on every creature, both sides, with deaths as toughness SBA (indestructible Ulamogs die; Emrakul's shuffle fires; protection does not stop a global effect); (c) crossing as Dies (R2-17); (d) the duel companion ranks un-deadened | pro-EE | MED | card impl + provider | correction (UC Deluge row) |
| R2-31 | EN5, G4-12 | GNT (Surtland Flinger 2) | Flinger's "any target" always hits the face | `SpellEffects.h:24867`; `FlingVictimCandidates` `~:24700` | The fling resolves at declare-attackers, before blocks, and may kill a would-be blocker (an Opalescence body, the animated Wave). The engine hits only the face | pro-EE | LOW-MED | card impl + provider | new (E7 class) |
| R2-32 | G4-11 | STO (Apex Altisaur 1) | ETB fight + enrage fight chain is a no-op | `cards.json` `parameters: {}`; fight machinery exists (`CardDatabase.h:683`) | It fights up to one opposing creature on ETB, and again each time it is dealt damage. With 10 toughness that can clear EE's Opalescence board (an animated Wave's death returns its exiles) | pro-EE | LOW | card impl | new |
| R2-33 | G3-18 | CL (Ajani, Strength of the Pride 1) | Planeswalkers cannot be attacked; loyalty does not cross | no attack-a-planeswalker path (`core/`, `Blocking.cpp`, `duel/`) | EE may attack Ajani, and its damage removes loyalty | anti-EE | LOW | engine | new |
| R2-34 | G4-14; ruling 6 | STO (Ghalta 1) | "Put any number" modelled as put-all | card note (USER RULING 2026-09-17 "Put all is correct in this environment"; the note says it goes live again vs a sweeper-capable opponent) | EE sweeps (Wave + Opalescence), so holding threats back is a real option | pro-EE | LOW | card impl + provider | new (ruled) |
| R2-35 (v) | G4-2 | STO (Hornet Queen 1) | The tokens DO carry flying + deathtouch | `cards.json` `etb_created_token_keywords: [Flying, Deathtouch]`; `SpellEffects.h:16167`, `:14512`; baked `DuelChannel.cpp:164`, `:170` | Round 1 says the tokens are vanilla. They are not; the card's own bracket note is stale | n/a | n/a | card data / docs | correction (STO row) |

### 2.7 Engine value gates and in-window single picks (goldfish premises inside the engine)

| ID | Sources | Deck(s) | Card / mechanism | Code | Rules vs engine | Dir | Sev | Layer | Status |
|---|---|---|---|---|---|---|---|---|---|
| R2-36 (v) | EN6, G3-17 | CL (Ajani 1) | **Ajani's 0 (exile every opposing artifact and creature) is never enumerated** | `TurnSolver.cpp:51471-51480` (`if (!HumanPlayActive()) { continue; }` at `:51479`) | At +15 life (35+, routine for CL) the 0 exiles EE's entire Opalescence army: a one-sided wipe. An ENGINE value gate keyed on the passive opponent removes it inside the search window | pro-EE | LOW-MED | engine -> provider | new; corrects round-1 section 2 ("Ajani's exile half") |
| R2-37 (v) | G3-16 | CL (Unexpectedly Absent 3) | **Never cast autonomously at all** | `DecisionProvider.h:2824-2833` (OffersTuckRemovalCast default false; USER doctrine 2026-08-14); `TurnSolver.cpp:45707-45716` (X = 0 only) | Round 1 says it is PARTIAL (creature targets only). In fact the autonomous search never casts it, against anything, and it is CL's only answer to Wave / Opalescence / Enchanted Evening. "Higher X never better" is false against a real card: X = 0 means EE redraws it. A tuck crossing as Exile overstates it | pro-EE | MED | provider (USER doctrine, Q3) | correction (CL row). **WP19e code DONE 74d0cba36** (wip/duel-wp19e): cast offered in the CL duel class vs every opposing nonland class, X in {0, 1, library size capped at payable}; tuck crosses as TUCK at its depth; shared tuck body fires leave triggers. Own-turn casts only (instant on EE's turn = R2-14 / WP10c). Duel A/B pending (build/scratch/duel/wp19e) |
| R2-38 (v) | G3-22 | LFE (Fulminator Mage 1) | **Fulminator's sacrifice is never offered** | `SpellEffects.h:17744-17768` SelfSacOutletUseful (death payoff or a read lifegain only; ignores `sac_outlet_destroy_nonbasic_land`); gate `TurnSolver.cpp:55325-55328`, `:36252` | Round 1 lists it as already modelled. It is unreachable: the outlet is pruned unless there is an own death payoff, and this list has none. EE runs 4 Temple Garden (hosts for Sprawl / Growth: a 2-for-1), Sunpetal Grove and fetches | pro-EE | LOW | engine | correction ("already modelled") **target set DONE** (WP1, f4c250489: NonbasicLandTargetLegal / AnyNonbasicLand(state, controller) exclude shroud and opposing hexproof lands; A/B see R2-1). The never-offered sacrifice (SelfSacOutletUseful) remains WP12a |
| R2-39 | G2-2 | BRN, MRW | **Searing Blaze / Searing Blood: which creature is one unsearched pick** | `AIEngine.cpp:11360-11375` (Blaze = first opposing creature); `TurnSolver.cpp:80683-80700`; `DecisionProviders.cpp:8063`, `DecisionProvider.h:5259-5268` (Blood: kill-first, else first; "revisit against a real opponent"); `SpellEffects.h:20357-20362` (`FixedTargetedBurn` excludes `Targeting::Creature`) | The caster's target choice matters against EE (the 2/2 Grove drops the shroud; the 3/3 Presence is the card engine). Even with the burn axis on, Blood stays a single pick, because the axis admits only Any / Multi / Player | pro-EE | MED | engine + provider | new |
| R2-40 (v) | G2-3 | BRN (Bolt 4, Shard Volley 4), 1DB, MRW, DRG, GNT | **Fixed-burn target axis off; round-1 row mis-stated** | `DecisionProviders.h:1876` (only MidrangeBurn overrides `SearchesFixedBurnTargets`); `DecisionProvider.h:314` | decks/Burn routes to `BurnProvider` (exp6b printed `provider=Burn`), not MidrangeBurn, so BRN's Bolt and Volley are face-only too. Grim Lavamancer is NOT face-only: its ping is enumerated over every creature, and has the R2-1 legality bug instead | pro-EE | MED | provider | correction (burn-axis row) **DONE (WP18a, wip/duel-wp18a 024f59ccc + 7e3487014)**: Burn / 1DB / MRW / DRG / GNT duel classes answer SearchesFixedBurnTargets + PrunesOwnFixedBurnTargets true (opposing creatures / walkers searched, own targets pruned). The axis was also dead in the plan dedup (casts keyed by name only: a creature-pinned Bolt folded into the face Bolt), so a non-face, non-Multi pin is now keyed (#BT, autonomous only; face pins unkeyed, goldfish byte-identical). A/B vs base8 (150 paired duels per deck, EE win rate new-old, se, flips ->EE/->opp): BRN +0.000 (0.013, 2/2), 1DB -0.007 (0.007, 0/1), MRW +0.000 (0.009, 1/1), DRG +0.000 (0.009, 1/1), GNT +0.007 (0.007, 1/0). Blood (Searing Blood, Targeting::Creature) stays WP12b. GiantsDuel.h overlaps WP16 (Pyroclasm). |
| R2-41 | G2-4 | 1DB, MRW | Rift Bolt off suspend and Chain Lightning's copy take the first legal pin | `SpellEffects.h:30802-30821` -> `:20643-20649` (`legal.front()` = face); `:30576-30583` | The caster picks the target at the cast from suspend, with the board in view. The engine takes the face, even for a provider that searches burn targets | pro-EE | LOW | engine | new |
| R2-42 | G1-14 | AL (Invigorate), every `target_own_creature` pump | Pump target is one greedy pick | `TurnSolver.cpp:81919-81935` (FindBestOwnAttacker); `SpellEffects.h:6449-6453` | The engine always pumps the highest-power attacker. Against blockers, the right target (the unblocked or the blocked one) differs | pro-EE | LOW | engine + provider | new (timing part is E2) |
| R2-43 | G3-10 | CG (Forbidden Orchard 4) | **The gift fires every turn whether the Orchard is tapped or not** | `GameEngine.cpp:708`; `SpellEffects.h:31435-31446`; rollout `TurnSolver.cpp:87389` | It triggers only on a real tap for mana. Since E1 the Spirits cross as real EE blockers and attackers, and CG cannot decline them by not tapping | pro-EE (mostly) | MED | engine | known-deepened (CG Orchard row); **DONE WP20** (see the WP20 row) |
| R2-44 | G3-11 | CG (Varchild's War-Riders 4) | Cumulative upkeep always paid | `DecisionProvider.h:2728` (PaysCumulativeUpkeep default true, one option); `SpellEffects.h:32326`; card note ("pay-vs-sacrifice is a disclosed auto-decision") | Each payment gives EE more 1/1 Survivors. Pay vs sacrifice is a real choice in a duel and is never searched | pro-EE | MED | provider + engine pin | known-deepened (War-Riders row); **DONE WP20** (see the WP20 row) |
| R2-45 | G3-24 | LFE (Fury 2) | Fury's divided damage deals nothing to EE's bodies | `DecisionProvider.h:5143-5175` | Confirmed as round 1 states | pro-EE | MED | card impl + provider | known (E7, confirmed) |

### 2.8 Provider prunes, folds, orders, and leaves that assume a passive opponent

| ID | Sources | Deck(s) | Card / mechanism | Code | Rules vs engine | Dir | Sev | Layer | Status |
|---|---|---|---|---|---|---|---|---|---|
| R2-46 (v) | G1-13 | AL (Reverent Silence 4) | **The FREE cast is gated on a Tainted Remedy** | `TurnSolver.cpp:46280-46294` (free alt emitted only with RemedyActive / Remedy in hand, or the unprune lever); `DecisionProviders.cpp:12324-12348` (returns false without a Remedy) | With a Forest it is free (EE gains 6) and destroys every EE enchantment, which is every EE permanent under Enchanted Evening. The engine never offers the free mode without a Remedy; only the {3}{G} hard cast remains | pro-EE | HIGH | provider | correction (round-1 AL row blamed valuation only) **DONE (WP18a, wip/duel-wp18a 024f59ccc + 7e3487014)**: AntiLifegainDuel::OffersUnbackedAltWipe (an opposing enchantment exists): a search node offers the free Silence with no Remedy (direct_damage 0, eval 0) AND the {3}{G} hard cast; SubsetHasUnbackedAltPayload accepts it; the cast-time guard lets it through. #UW keys the unbacked free cast apart from the hard cast in both plan signatures (they had folded). A/B vs base8 (150 paired duels per deck, EE win rate new-old, se, flips ->EE/->opp): AL -0.020 (0.020, 3/6). Main split unchanged (Silence stays Main2-only per the USER cast-order ruling; open USER question). |
| R2-47 | G1-08 | EE (defender) vs every creature deck | EE's blocks (and Wave exiles) scored by a leaf that values permanents only as P/T bodies | `DuelChannel.cpp:560-650` (DefenderLeaf) | Under Opalescence, Enchanted Evening (5/5), Presence (3/3, card engine), Grove (2/2, shroud source) and Opalescence copies are lock pieces worth far more than a body. EE trades and chumps with them as if they were vanilla | anti-EE | MED | provider + search leaf | known-deepened (results section 9 for FoV, not blocks) |
| R2-48 | G2-7; ruling 8 | PD (Living Wish 4) | Wish "useful target" prune excludes Shriekmaw and Acidic Slime | `DecisionProviders.cpp:29028-29045` (MTG_PD_WISH_USEFUL) | PD's sideboard holds its only answers to EE's lock (Slime: Opalescence / Enchanted Evening / Wave / Grove; Shriekmaw: an Opalescence body). They are unfetchable | pro-EE | MED | provider (ruled) | new |
| R2-49 (v) | G2-8, G3-25, G4-6 | PD (Shriekmaw, Slime, Bilbo), LFE (Foundation Breaker), SPI (Skyclave, White Orchid), every ETB-destroy/exile | **Opposing-permanent picks use the goldfish key; the value order exists but is control-mode only** | `DecisionProviders.cpp:28676-28707`, `DecisionProvider.h:5001-5025`, `:5047-5052`, `:5108-5124`; `CtrlPerms.h:13` (`Active` = `ctrl_perms != 0`, set only at `ControlInject.cpp:1592`, `:1626`) | The key ranks lands and creatures before enchantments (tapped first, then lowest MV), so Slime destroys a tapped EE land rather than Opalescence. `ctrlperm::BestOpponentTarget` ranks correctly but is inert in every duel. Each is a single resolution pick, not searched. White Orchid's "which EE land" is first-in-order, and needs an aura-host bit to tell the lands apart. Bilbo excludes Slime always | pro-EE | LOW now; MED once R2-48 lands | provider (+ channel bit) | new + known (Foundation Breaker / Skyclave, E7) **DONE (WP18a, wip/duel-wp18a 024f59ccc + 7e3487014)**: DuelBase searches the opposing ETB-removal target (Shriekmaw, Acidic Slime, Foundation Breaker, Skyclave): one OT<n> cast variant per opposing legal target in OpponentTargetOrder (RemovalValue: nonland, MV, untapped), same-name identity fold, #OT in both signatures; unpinned picks take the same value order (EE's O-Ring pick left to WP14); Bilbo puts Acidic Slime once it has an opposing target. Known gap: an Aether Vial PUT of these cards takes the unpinned pick (not fanned). A/B vs base8 (150 paired duels per deck, EE win rate new-old, se, flips ->EE/->opp): PD +0.000 (0.000, 0/0, 150/150 identical), SPI -0.007 (0.012, 1/2), LFE -0.013 (0.009, 0/2). |
| R2-50 (v) | G2-9; ruling 9 | PD (Rolling Earthquake, Pyrohemia) | X / K narrowing priced on our board and the opponent's face only | `DecisionProviders.cpp:28392-28468`, `:28488-28580` (NO_OVERKILL); `TurnSolver.cpp:95671-95700`, `:95881-95900` (TOP_X / TOP_K, engine-side) | X above our creatures' survival ceiling is dropped unless face-lethal, and only the largest survivor is kept. "Quake for 4 to clear EE's army" and "a smaller X to save life" are unfindable at any budget | pro-EE | MED | provider (ruled) | new |
| R2-51 | G2-5 | BRN | Shard Volley hold assumes "3 damage now = 3 later" | `DecisionProviders.cpp:17290-17371` | In a duel, Volley as REMOVAL buys something this turn (a blocker, an attacker). Latent until R2-40 opens the axis | pro-EE (latent) | LOW | provider | new **DONE (WP18a, wip/duel-wp18a 024f59ccc + 7e3487014)**: no code. A creature-pinned Volley has direct_damage 0 (TurnSolver burn fan), so HoldsSacLandBurn never holds it: exception (d) holds by construction; test_duel_wp18a pins it. A/B under R2-40 (BRN). |
| R2-52 | G1-09 | MIL | Surgical Extraction ranking reads the GOLDFISH opponent list | `DecisionProviders.cpp:1627-1697` (`:1643` `opponentdeck::Selected`) | Copy counts and Tasha's MV estimate come from a random pool list, and the one-option narrowing picks the target from them | neutral | LOW | provider | **DONE** wip/duel-wp18b af33350bc (A/B vs base8: MIL n=100 EE -0.000 se 0.038 (7 to EE / 7 to MIL)). |
| R2-53 | G1-11 | MIL | Surgical paid with life only | `DecisionProviders.h:513` (LifeOnlyPhyrexianCast) | {B/P} may be paid with B or 2 life, and life is a resource against EE's attackers | pro-EE | LOW | provider | **DONE** wip/duel-wp18b af33350bc (A/B vs base8: MIL n=100 EE -0.000 se 0.038 (7 to EE / 7 to MIL)). |
| R2-54 (v) | G3-12 | CG | War-Riders age counters MORE-dominate | `DecisionProviders.h:2420` | "More age is more fuel". In a duel each counter is one more EE creature per upkeep, so the fold can discard the better line | pro-EE | MED (soundness) | provider | new (class of A.3 `DominanceOpponentBoard`) |
| R2-55 | G3-13 | CG | Defense of the Heart free-gain put fold includes War-Riders | `DecisionProviders.cpp:24281-24283`, `:24304` | "Opposing creatures only feed our drains" is false once gifts arm EE | pro-EE | LOW | provider | **DONE** wip/duel-wp18b af33350bc (A/B vs base8: CG n=150 EE -0.007 se 0.028 (8/9), units +7.5%). |
| R2-56 | G3-15 | CG | Land tutors pinned to Forbidden Orchard | `DecisionProviders.cpp:24246-24262` | One-option USER rule premised on "the gift is pure upside" | pro-EE | LOW | provider (USER-owned, Q4) | new |
| R2-57 | G3-9 | UC | Long-Term Plans list excludes the deck's answer (Deluge, once built) | `DecisionProviders.cpp:41466-41474` | The USER's goldfish rule admits only combo pieces | pro-EE | LOW | provider (USER-owned, Q5) | new |
| R2-58 | G3-23; ruling 10 | LFE (Flamekin Harbinger) | Tutor list excludes Fury / Foundation Breaker | `DecisionProviders.cpp:43590-43607` | LFE's only answers to EE are untutorable | pro-EE | MED | provider (ruled) | new -- **DONE** (WP16, wip/duel-wp16 6e755f101: Harbinger appends Fury vs small creatures (profile bit OR an opposing toughness <= 2 creature on board) and Foundation Breaker vs relies_on_art_ench) |
| R2-59 | G4-7 | MER (Tide Shaper) | Kicker prune: one target, none once an opposing Island exists | `DecisionProviders.cpp:30270-30288` | "The goldfish opponent does not use mana". In a duel, which EE land matters (colour, Aura host), and a second Island matters too | pro-EE | LOW (MED after R2-20) | provider | **DONE** wip/duel-wp18b af33350bc (A/B vs base8: MER n=150 EE +0.013 se 0.013 (3/1)). |
| R2-60 | G4-9 | SPI (Usher of the Fallen) | Post-combat main admits only boast activations | `DecisionProviders.cpp:27072-27106` (its own note: "re-derive it for a real opponent") | Combat changes the board in a duel (EE's blocks, Wave exiles), so a creature, Vial put or Skyclave held for after combat is unfindable | pro-EE | LOW | provider | **DONE** wip/duel-wp18b af33350bc (A/B vs base8: SPI n=150 EE +0.027 se 0.019 (6/2), units +5.7%). |
| R2-61 | G4-10 | STO | Board-lethal short-circuit returns the attack-only plan | `DecisionProviders.h:2989`; `TurnSolver.cpp:68503-68556`, `:65312-65332` | EE's real Wave response and searched blocks can differ from the predicted ones. The cut never deploys an extra attacker or a post-combat board | pro-EE | LOW | provider | **DONE** wip/duel-wp18b af33350bc (A/B vs base8: STO n=150 EE +0.007 se 0.015 (3/2)). |
| R2-62 | G4-13; ruling 5 | GNT | Pyroclasm is BLANK, shed first in cleanup | `DecisionProviders.cpp:39169-39171`, `:43771-43772`, `:44059` (its note: "rests on the OPPONENT MODEL") | Pyroclasm sweeps EE's small Opalescence bodies (Sprawl / Growth / Exploration 1/1, Grove 2/2) | pro-EE | LOW | provider (ruled) | known-deepened (A.3 discard) -- **DONE** (WP16, wip/duel-wp16 6e755f101 + 58d6eb466: Pyroclasm leaves the first shed (to S6) vs an opposing toughness <= 2 creature OR the small_creatures bit (Q6, USER "I suppose so"); new duel cast gate per the USER Q6 ruling: cast offered only when it kills >= 1 opposing creature counting all sweepers + the largest burn spell in hand) |
| R2-63 | G4-15; ruling 7 | STO (Natural Order / Worldly Tutor) | Pool excludes Vaultborn Tyrant | `DecisionProviders.cpp:45254-45270`, `:45336-45341` ("GOLDFISH-SCOPED") | Against removal-heavy (exile) opponents, Vaultborn's card and life per big body is a real line | pro-EE | LOW | provider (ruled) | known-deepened (A.3, provider Q9) -- **DONE** (WP16, wip/duel-wp16 6e755f101: Vaultborn appended to the Natural Order / Worldly Tutor contenders vs exile_removal, non-lethal branch only) |
| R2-64 | G3-21 | CL (Heliod) | Lifegain-counter target and lifelink-grant target are single picks | `DecisionProvider.h:2512` | Justified by goldfish clock speed. Against blockers, toughness matters | neutral | LOW | provider | **DONE** wip/duel-wp18b af33350bc (A/B vs base8: CL n=150 byte-identical (150/150; hook live, 683 true calls in a traced duel, the search never left the ranked target)). The per-life-gain +1/+1 COUNTER target is still a single pick; it needs an engine plan-level axis (Plan pin + GameState scripted field, like attack_reanimate_choice). |
| R2-65 | EN18 | all | Dominance.h's soundness premise: "the opponent never attacks or blocks" | `Dominance.h:35-40`, `:878-895`; `TurnSolver.cpp:118268` (MTG_DOM_PRUNE default OFF) | Inert today (off). If enabled in a duel, "more of my permanents dominates" is unsound against Wurm drains, Reverent Silence and Manabarbs | neutral (latent) | LOW | search | known (A.3) **DONE (WP18a, wip/duel-wp18a 024f59ccc + 7e3487014)**: DecisionProvider::DominancePruneSound (default true); DuelBase false, so the EOT dominance prune never drops a sibling on a duel side even with MTG_DOM_PRUNE set (census still counts). Inert while the flag is off. |

**Counts after dedup (65 rows):**
* **Severity:** HIGH 2 (R2-25, R2-46); MED 24; LOW-MED 4 (R2-4, R2-16, R2-31, R2-36); LOW 34; n/a 1 (R2-35, a pure
  correction).
* **Direction:** pro-EE 42; anti-EE 11 (R2-1, -7, -11, -12, -13, -18, -21, -27, -29, -33, -47); neutral, mixed or
  latent 12.
* **Status:** 39 new (R2-36 also corrects round 1); 17 known or known-deepened (R2-14 also corrects round 1); 9
  corrections. Section 3 lists the 12 corrections C1-C12; they touch 13 rows.
* **Net bias.** The large majority still over-states EE. The two HIGH rows (PD's chain, Reverent Silence's free cast)
  and the E2 aggregate dominate. Several MED anti-EE rows partly offset them: the illegal targets on Grove-shrouded
  bodies, the sweep timing, the lock missing in the opponent's state, and the lock-piece-blind leaf. So the
  measured share (exp7 TS 41.7% over 15 decks) is still an upper bound, though a less one-sided one than round 1
  suggested.

**Cards checked clean (union of the five reports, not repeated here):** each report ends with its clean list. Taken
together, every card in the 17 mainboards was checked. Clean also: the keyword bakes read by `Blocking.cpp`, the
"each player" sweepers reaching both sides (Pyroclasm, Rolling Earthquake, Pyrohemia, Call Forth the Tempest, Calming
Verse), and the hidden-information rules (no projected hand; E8 libraries determinised; forecasts determinised).
EN.md "Mechanisms checked and found clean" has the full list.

**Information, not rows.**
* Sideboarding is not modelled (game 1 only). MRW's sideboard (Wear // Tear, Smash to Smithereens, Kor Firewalker,
  Blood Moon) is what a real MRW pilot brings in against EE.
* Own-library clairvoyance is the repo's ACCEPTED clairvoyance and symmetric across sides. Cyclone benefits most.
* Copying a projection with Phantasmal Image (R2-22) was left unverified by G4 and confirmed by EN.

## 3. Corrections to round 1 (`duel-deferral-audit.md`; each is also edited in place there)

| # | Round-1 statement | What is true (verified at 2c1c4dc68) | R2 |
|---|---|---|---|
| C1 | UC Toxic Deluge row: "The sweep itself is a symmetric -X/-X that the engine already resolves." | The card has no implementation: no pay-X-life cost and no -X/-X param. Its own note says so | R2-30 |
| C2 | CL Unexpectedly Absent row: PARTIAL, "cannot hit EE's noncreature enchantments" | The autonomous search never casts it (OffersTuckRemovalCast default false; USER doctrine 2026-08-14) | R2-37 |
| C3 | "Already modelled": Fulminator Mage (destroy crosses) | The sacrifice is never offered (SelfSacOutletUseful ignores the land-destroy payload) | R2-38 |
| C4 | "Already modelled": White Orchid Phantom | The destroy crosses, but EE's basic-land search is silently dropped | R2-21 |
| C5 | "Already modelled": Searing Blaze, Searing Blood; hexproof / shroud "baked as hexproof" | They target Grove-shrouded bodies illegally, and the pick is not searched. The bake is real, but five target-helper families never read it, and the Wave window misses computed shroud | R2-1, R2-2, R2-39 |
| C6 | MER Seas / Tide Shaper row and the Merfolk summary: "EE never has an Island, so islandwalk never applies" | Islandwalk IS live in Merfolk's state. What is missing is the land change in EE's state (mana, Enchant-Forest Auras) | R2-20 |
| C7 | STO Hornet Queen row and the Stompy summary: "tokens are vanilla 1/1s" | The tokens carry flying + deathtouch (`etb_created_token_keywords`), baked onto projections. Delete the row | R2-35 |
| C8 | Burn-axis row: "`SearchesFixedBurnTargets` is false except for Burn's MidrangeBurn provider"; lists Grim Lavamancer as face-only | decks/Burn routes to BurnProvider, so BRN is face-only too. Lavamancer is enumerated over creatures (with the R2-1 bug) | R2-40 |
| C9 | Section 2: "Phantasmal Image's target-sacrifice (EE's Wave and O-Ring exile it either way)" | Since E10 the Image returns when the Wave or O-Ring leaves. The sacrifice matters | R2-29 |
| C10 | Section 2: "Pyrohemia's instant timing (its damage crosses anyway)" | What is lost is the timing (killing attackers mid-combat, killing fresh bodies before they attack) | R2-14 |
| C11 | Section 2: "Ajani's exile half (EE has no planeswalker-relevant targets)" | The 0 exiles every opposing creature, so EE's whole Opalescence army. It is never enumerated (engine gate) | R2-36 |
| C12 | AL Reverent Silence row: the gap is that "the leaf prices only its own clock" | Also, and first: the FREE mode is structurally gated on a Remedy | R2-46 |

**Deepenings recorded in round-1 rows (not wrong, incomplete):**
* PD Manabarbs / Spellshock: the left-over is the whole Tamanoa / Rhox / Vito / Dina chain, 2-4x the modelled clock
  (R2-25).
* CG Massacre Wurm: the death drain (R2-26).
* CG Orchard / War-Riders: forced every-turn gift, and an always-paid upkeep (R2-43, R2-44).
* EE Opalescence + Enchanted Evening: the land / mana / fetch / token consequence in the opponent's state (R2-18).
* UC Emrakul / Ulamog IG: annihilator order and window (R2-7, R2-8).
* CL Auriok Champion: belongs with the Warden row (R2-28).
* EE Force of Vigor / E2: the windows also read stale resources (R2-10), and EE's Wave / Grove responses are missing
  (R2-13).
* MIL Archive Trap: R2-16.

## 4. Cross-cutting general fixes (one fix, many rows)

**G1. One opposing-target legality helper, used everywhere.** Covers R2-1, R2-2, R2-3, R2-4 and R2-38 (target part).
* Make `OpposingUntargetable(state, q, caster)` unconditional: an opposing permanent with a hexproof keyword (on the
  permanent or the card), computed shroud (`PermanentHasShroud`), or protection from the source's colour. Today the
  same body exists as `CtrlOppUntargetable` (`SpellEffects.h:7387`), but only behind `ctrlperm::Active`.
* Call it from every opposing-target loop: the R2-1 site list, `CastTriggerTargetClasses`, `LandHasShroud`'s users,
  `WaveTargetable`, `SearchFov`, and the provider counts that prune by "an opposing target exists".
* Goldfish is unaffected: no goldfish opposing permanent has hexproof or shroud. Control mode is unchanged: it already
  applies the same test.
* It is a legality fix, so it applies in every mode. It is not a duel lever.

**G2. A "duel side" switch that lifts passive-opponent value gates, owned by providers.**
* Covers R2-36, R2-37, R2-38, R2-46, R2-50 (engine TOP_X / TOP_K), R2-54, R2-55, R2-60, R2-61, R2-65 (guard), and the
  remaining `!HumanPlayActive()` value gates: there are 248 in `TurnSolver.cpp`; EN found three that bite for these
  lists.
* Shape (CLAUDE.md no-greedy rule: heuristics live in providers): each engine value gate becomes a provider hook whose
  goldfish default is today's behaviour. The `DuelBase<>` mixin (duel-provider.md B.1, USER ruling 1) overrides it to
  "offer" or "search".
* Duel-ness is carried by the provider object stamped on the side's state (inherited by every search copy), not by a
  thread-local. So the switch is "this state's provider is a duel class".
* Audit each of the 248 sites as kept (legality or human-play only) or moved.

**G3. A defender-choice callback: the acting state asks the other side.**
* Covers R2-7, R2-8, R2-9, and future edicts, discard and punishers. It is also the clean home for Vexing Devil
  (`t_devil`) and the Hexcatcher / Wanderer taxes (E2).
* Shape: one synchronous `DefenderChoice{kind, n, options}` hook, modelled on `DuelBlockHook`. It runs on the owner's
  thread against the owner's REAL state plus the PublicView. The owner's duel provider ORDERS the options, and the
  owner SEARCHES among them, as `SearchBlocks` does (a defender search over DefenderLeaf).
* The attacker's own lookahead keeps a prediction (the owner provider's order: the `RulePlan` precedent for blocks), so
  rollouts stay deterministic.

**G4. Stale-state re-checks in every response window.** Covers R2-10, R2-2 (and R2-8 once the window moves).
* Every window re-derives the responder's resources from the CURRENT active state at the moment it opens: each Wave's
  projection `kProjBase+wnum` still present and its counters; FoV mana against the responder's projected untapped
  lands. It uses the shared legality helper (G1), never a hand-rolled predicate.
* `ReadResources` before the turn becomes only a cache of the responder's HAND.

**G5. Sweep timing at the opponent's end step, and the notional opponent turn removed from a duel side's real state.**
Covers R2-11 and R2-12, and makes room for R2-13 and R2-14.
* On a duel side's REAL state, skip the passive `opponent_turn` body (keep it in rollouts and in goldfish).
* Run EE's sweep from a driver window at the end of the OTHER side's real turn: the `EndOfTurnFetchCracks` slot,
  `DuelRunner.cpp:1038` / `:1289`. Make "sweep now / hold" a searched choice.
* The lookahead order (opponent combat, then the sweep) then matches the real game.
* Whether EE's own end step also gets a searched sweep slot is Q2.

**G6. The E+O lock in the opponent's own state.** Covers R2-18, and with it R2-19 (projection fidelity).
* Carry EE's two type statics into the other state as def-present projections (the `CrossSideCard` whitelist), and
  stamp `deck_has_type_statics` there (ArmCrossSide).
* Let `TypeStaticsOnBattlefield` count a whitelisted projection. `LandDiesUnderTypeStatics`, `RefreshTypeStatics`, the
  SBA checkpoint and Reverent Silence's "destroy all enchantments" then do the rest.
* Snapshot also carries an `aura` bit, and the P/T modifiers apart from the base, so layer 7b keeps 7c / 7d.

**G7. Cross-side triggers, generated rather than hand-listed (E3 generalised).**
* Covers R2-25 (needs G9), R2-26, R2-27, R2-28 (plus round-1 Wardens / Hamletback / Suture Priest), R2-29 (plus
  Tectonic Giant), and R2-23.
* Replace the hand-picked three-param whitelist (`DuelChannel.cpp:79-83`) with a param scan: every param whose text
  reads "a player / an opponent / any creature / each end step / becomes the target".
* Add an "entered since the last projection" flag so enter watchers fire (E4).
* Make the death, end-step and target-trigger sites fire for def-present projections.

**G8. A per-matchup OPPONENT PROFILE.** Covers the conditions in rulings 6, 7, 8 and 10, plus R2-52. Ruling 5's board
condition and ruling 2's "no creatures" are live-board tests and need no profile.
* Default (pending USER confirmation, Q1): derived automatically from the opponent's decklist card data when the duel
  is set up. Bits:
  * `has_sweepers`: any card with a mass-removal param (`damage_all_creatures`, destroy-all / exile-all, the Deluge
    params once built), or the Wave + Opalescence pair;
  * `exile_removal`: exile-target removal (O-Ring, the Wave, Swords, Skyclave, ...);
  * `small_creatures`: creature cards with toughness <= 2 make up a meaningful share of the creature count;
  * `relies_on_art_ench`: nonland artifacts or enchantments make up a meaningful share of the deck.
* It lives in the per-side duel provider instance (constructed with the profile at duel setup), so search copies
  inherit it with no `GameState` field.
* The thresholds are agent defaults, reported with the first measurement.

**G9. Structured Life messages (E9), so damage and lifegain are events in the owner's state.** Covers R2-25 (HIGH),
R2-6, and round 1's CL lifelink blockers and Elderscale floor.
* A Life message carries events: amount, damage vs loss vs gain, the source's controller, and whether the source is a
  creature.
* The owner replays each event through `dmgev::DealDamageEvent` / its gain path. The resulting drains (Vito, Dina)
  cross back in the same exchange.
* **DONE (WP7, branch `wip/duel-wp7`; validation in section 5).** As built: events are Damage (to the owner; combat and
  unpreventable flags), Gain (by the owner, recorded before any replacement) and SourceDealt (an owner's noncreature
  source dealt damage: Manabarbs / Spellshock projections, for Tamanoa); a loss that is not damage still crosses as the
  raw remainder. The owner's replay applies Purity, Elderscale Wurm's floor, Faithmender and its lifegain watchers; the
  sender's own life is synced into the owner's state with the events. **WP7b (`cf0174381`):** the reply and the sync are unconditional -- every incoming
  batch's replay is recorded when a reply is wanted, so a Return's enter ping (Scourge of Valkas, Inferno Titan) crosses back
  in an event-free batch, and the sender's life is synced on every hop.

**G10. Channel verbs that say what the owner must DO, not just where an object went.** Covers R2-17, R2-20, R2-21, R2-24,
R2-16, and the aura-host bit R2-49 needs.
* New verbs: `Sacrifice`, `Dies{sba}`, `ExileToken`, `SearchBasic{tapped}`, `SetLandType` / `Attach`.
* A turn-level `searched` bit in the PublicView.
* Each verb is applied through the owner's own resolvers.
* In a duel, nothing may be numbered in the projection range.

## 5. Fix plan: ordered work packages

**Rules for every package.**
* One agent per package. Each package is narrow enough for one change set, carries the 250K handoff rule, never pushes
  the shared branch, and builds with `./build.sh`.
* **Unit tests:** one per card or mechanism, in `test/unit/test_duel.cpp` or a new `test/unit/test_duel_<topic>.cpp`.
* **Goldfish byte-identity** wherever goldfish play must not move: smoke on Release (`MTG_PGO=0`), plus the goldfish
  and control identity job set used in results section 12.
* **Paired duel A/B** on the affected matchups: the exp7 manifest shape, arms differing in ONE key (the binary). Read
  the per-deck paired difference with se and the sign test.
* **Lossy items:** a `budget_ms: 0` completeness check on the changed duels.
* **Direction:** the "expected direction on EE's win rate" column is a prediction. A fix that lowers EE's share is
  the model getting truer, not a regression.

**Files and parallelism.** Packages that share a file run in sequence. The hot files are `core/SpellEffects.h`,
`ai/TurnSolver.cpp`, `duel/DuelChannel.cpp`, `duel/DuelRunner.cpp` and `ai/DecisionProviders.cpp`. That makes the
engine and channel packages one sequential chain.

Real parallelism comes from three sources:
* WP1 can run beside WP2;
* WP11 creates per-deck duel provider FILES (`src/ai/duel/<Deck>Duel.{h,cpp}`) and pre-declares every new provider
  hook in `DecisionProvider.h`. After that, provider-only packages touch only their own deck's file and run in
  parallel with each other and with the engine chain;
* the provider halves of phase-2 packages can be split off from their engine halves.

### Phase 1: correctness, legality, and general mechanisms

| WP | Covers | Files | Tests | After / parallel | EE direction |
|---|---|---|---|---|---|
| **WP1** Opposing-target legality helper (G1, engine half) | R2-1, R2-3, R2-38 (target set) | core/SpellEffects.h, ai/AIEngine.cpp, ai/TurnSolver.cpp, ai/DecisionProviders.cpp (Tide Shaper list `:30270`, UC count `:41058`) | Unit: each site with a hexproof projection, a Grove-shrouded land projection and a Greaves'd creature. Goldfish identity and control identity. Duel A/B: BRN, MRW, 1DB, UC, SPI, MER, LFE | first; **parallel with WP2** | up (small) **DONE** f4c250489 (branch wip/duel-wp1) |
| **WP2** Response-window hygiene (G4) | R2-2, R2-10 | duel/DuelChannel.cpp (WaveTargetable -> FadeExileTargetLegal), duel/DuelRunner.cpp (CombatResponse, CycleResponse, ReadResources) | Unit: Greaves attacker not exilable; a Wave destroyed in the active main 1 gives no exile; FoV after land destruction. Duel identity elsewhere. Duel A/B: GNT, DRG, AL, BD, SPI, CL, MER, burn | first; **parallel with WP1** | down (GNT most) |
| **WP3** Channel leave kinds (G10, part 1) | R2-17 | core/GameState.h (per-turn leave-cause record), core/SpellEffects.h (record at SacrificePermanentAt / SBA toughness / exile), duel/DuelChannel.{h,cpp}, core/ControlInject.cpp | Unit: indestructible owner permanent sacrificed -> gone; exiled opposing token -> no dies trigger in the owner's state; EE+Opal SBA land death ignores a regeneration shield. Goldfish identity | after WP1, WP2; **parallel with WP11** | about 0 **DONE** a00cce7c5 (branch wip/duel-wp3) |
| **WP4** Defender-choice callback + annihilator as an edict (G3) | R2-7, R2-8, R2-9 | core/DuelHooks.h (DefenderChoice), core/SpellEffects.h (ApplyAnnihilator asks the hook on a duel side's real state; Chain Lightning payment), core/GameEngine.cpp (defender window opens with attack triggers on the stack), duel/DuelRunner.cpp (hook on the owner's thread), duel/DuelChannel.{h,cpp} (`SearchSacrifice` over DefenderLeaf, Edict message), ai/DecisionProvider.h (`EdictOrder` hook, goldfish default = today's oldest-first, so rollouts and goldfish are unchanged) | Unit: the owner chooses (it keeps a Wave with counters, gives a land); the Wave answers the trigger first; the rollout prediction is unchanged. Goldfish identity. Duel A/B: UC | after WP3, WP11 | up vs UC |
| **WP5** The E+O lock in the opponent's state (G6) | R2-18, R2-19 | duel/DuelChannel.{h,cpp} (whitelist EE/Opal; Snapshot aura bit + P/T modifier split), core/SpellEffects.h (TypeStaticsOnBattlefield, RefreshTypeStatics) | Unit: the opponent's land drop dies under projected EE+Opal; a fetch cannot be cracked; an opposing Aura projection is not animated; an anthem survives 7b. EE goldfish identity (its own statics already have definitions). Duel A/B: all 16 | after WP4 | measured -1.9 pp EE; unadopted pending search-quality follow-up |

WP5 validation and adoption gate (2026-12-07): the frozen Release build passed 4,556/4,556 unit cases (3,728,594 assertions), the three focused rules cases, and the optimized EE goldfish identity replay. Its full paired duel A/B versus base9 completed 2,350/2,350 with no quarantines (`build/scratch/duel/wp5/ab_release/paired_vs_base9.txt`): EE 38.1% -> 36.2%, 120 gains / 165 losses, net **-45 games (-1.9 pp, paired SE 0.7 pp)**. Merfolk is -26/150 (6/32 flips); Dragons -11/150 (4/15); Critter -10/150 (8/18); Burn -5/150 (4/9); Cyclone gains +10/150 (12/2). Exact-seed replays confirm multiple losses and a Cyclone gain. Merfolk `e000_g03n` tutors Opalescence instead of Wave on turn 2 and dies turn 4; `e029_g16` skips a Grove tutor, casts Evening without Wave and dies turn 4. Dragons `e009_g02` casts Opalescence then Evening without Wave; existing attackers deal lethal. In Cyclone `e034_g11`, WP5 preserves Opalescence through Emrakul's annihilator and attacks for lethal. These are changed search choices under the corrected model; no illegal state transition was found in the sampled traces. Keep WP5 separate from integration until a search-quality follow-up is measured. The rules tests establish the correctness fix, but the full A/B does not support adoption of this play policy.

WP6 validation (2026-12-08, branch `wip/duel-wp6`, code `bfed10fb1` on 563018c70): Release build clean; 8 WP6 unit cases (115 assertions) and the full suite 4,563/4,563 (3,728,684 assertions) pass. Goldfish/control identity (WP5's 20 jobs + gf Creature Giving + gf Giants, old = `mtg.liveonly.release`): 22/22 byte-identical. Paired duel A/B vs the integration candidate (`build/scratch/duel/wp14/ablation_liveonly/full`), binary-only difference, 750 affected jobs + 30 Burn controls in one pooled batch (`build/scratch/duel/wp6/ab/`): Burn 30/30 byte-identical (validates the old arm); EE win rate CG 0.700 -> 0.687 (-0.013, se 0.019, 3 gains / 5 losses), CL 0.353 -> 0.360 (+0.007, se 0.020, 5/4), GNT 0.627 -> 0.627 (0, 146/150 identical), MER 0.513 -> 0.520 (+0.007, se 0.007, 1/0), PD 0.640 -> 0.647 (+0.007, se 0.007, 1/0); total +0.001 (se 0.006, 10/9). Direction matches the WP6 row (down CG, up PD/MER), all within noise. Exact-seed traced replays (`build/scratch/duel/wp6/replays/`) reproduce the A/B digests: in CL `e003_g17n` CL's Soul Warden + Auriok Champion gain on EE's Opalescence entrants (R2-28 firing); in CL `e017_g12` EE's turn-2 choice changes with Soul's Attendant on CL's board; in CG `e002_g17` the turn-1 fetch changes (shock instead of Forest) with no cross-side card yet on board, consistent with the forecast lookahead now pricing CG's projected Wardens / Suture Priest / Wurm. Open: Tectonic Giant (R2-29); Phantasmal Image's cards.json PARTIAL note left unchanged for arm parity.

WP7 validation (2026-12-08, branch `wip/duel-wp7` off `wip/duel-wp6`, code `f44974508` + `412454af5` (DuelLifeEv equality) + `cc537e3a6` (units) + `efa912cc3` (a zero-net replay of Tamanoa events with no Tamanoa returns false and keeps the owner's committed line)): Release build clean; 9 WP7 unit cases and the full suite 4,572/4,572 (3,728,797 assertions) pass, including the hand-computed Manabarbs x5 + Tamanoa + Rhox + Vito exchange (EE 20 -> 5, PD 30), Elderscale's floor (12 - 10 -> 7, holds AT 7, 6 - 3 -> 3) and a no-double-count case (a cross-side Soul Warden gain is applied once and doubled once by the owner's Faithmender: +2, one Pridemate counter, no raw remainder). Goldfish/control identity (WP6's 22 jobs + gf Dragons, old = WP6 binary): 23/23 byte-identical. Paired duel A/B, binary-only difference, one pooled batch per arm under BOX.lock (`build/scratch/duel/wp7/ab/`, rerun with the final binary in `ab2/`, digest-identical on all 630 jobs): Burn controls 30/30 byte-identical; EE win rate PD 0.647 -> 0.600 (-0.047, se 0.017, 0 gains / 7 losses, 127/150 identical), CL 0.360 -> 0.367 (+0.007, se 0.007, 1/0), STO 0.273 -> 0.273 (0, 149/150 identical), DRG 0.687 -> 0.687 (0, 149/150 identical). Direction matches the WP7 row (down vs PD, HIGH). Attribution by traced replay of every moved game (`build/scratch/duel/wp7/replay2/`, `replay3/`): PD 21 of 23 moved games diverge at a replay that changed a life total -- Faithmender doubling a lifelink blocker's gain (`gain4->8`, `gain1->2`), Tamanoa gains from EE's taps under PD's Manabarbs (`src1->1`), and Vito / Dina drains crossing back as the reply -- including 6 of the 7 flips (e002, e038, e097, e131, e176, e192: e.g. e192 four Manabarbs taps, Tamanoa +4, Vito drains EE 5 -> 1); the other 2 (e113 flip, e070_g05n) diverge in EE's between-turn searches (end-of-turn fetch crack, Force of Vigor scorer) that now see the opponent's real life synced with the events. CL: 10 of 11 moved games replay a CL gain through CL's own GainLife (lifegain watchers fire), 1 via the life sync. STO e121: Elderscale holds STO at 7 against 17 combat damage (dies a turn later). DRG e116: Scourge of Valkas's enter ping on a Wave return, previously dropped in DRG's state, now crosses back to EE as a reply. No replay applies an event twice: the projected Tamanoa / Faithmender are vanilla in the sender's state (nothing gained or doubled there), and the replays show one Tamanoa gain per event and one doubling per gain. Follow-ups: ~~replies (and the life sync) flow only when the batch carries life events, so an Apply side effect in an event-free batch (e.g. a Return's enter ping) is still dropped~~ (closed by WP7b, below); Heliod's counter target during an off-turn replay uses the provider's ranked pick; Elderscale's floor is applied only in the owner's state (the other side's search sees the def-absent projection); the FoV scorer drops replies; Spellshock to EE crosses as SourceDealt only where Manabarbs arms EE's state.

WP7b validation (2026-12-08, branch `wip/duel-wp7b` off `wip/duel-wp7`, code `cf0174381`): the reply and the sender-life sync are now unconditional. `duel::Apply` takes the sender's real life (`sender_life`), records the owner's replay of EVERY batch when a reply is wanted (was: only batches carrying life events) and returns the replay's effect on the sender as the reply; the driver passes the sender's life on each hop, and `ReplayLife` syncs the sender's life itself only when Apply had none (no double count: the events of a life batch are applied once, and the sync is an assignment, not a change). Units: `Duel WP7*` 11/11 (new: "Duel WP7b (e116)": Scourge of Valkas returned by a lone Return message pings EE, DRG 17 -> 16, the reply is one noncombat Damage event, EE replays 17 -> 16, no bounce-back; and an event-free batch sends no reply), full suite 4,574/4,574 (3,728,822 assertions). Goldfish/control identity (WP7's 23 jobs, old = WP7 binary): 23/23 byte-identical. Paired duel A/B, binary-only difference (`build/scratch/duel/wp7b/ab/`; DRG, PD, CL and the Burn controls paired against WP7's `ab2` results on the same jobs; CG and GIA both arms run here): Burn controls 30/30 byte-identical; EE win rate DRG 0.687 -> 0.687 (+0.000, 148/150 identical, 0 flips), PD 0.600 -> 0.600 (149/150 identical), CL 0.367 -> 0.367 (150/150 identical), CG 0.687 -> 0.687 (+0.000, 148/150 identical), GIA 0.620 -> 0.613 (-0.007, se 0.007, 0 gains / 1 loss, 144/150 identical). Attribution by traced replay of all 11 moved games (`build/scratch/duel/wp7b/replay/`, `attribute.py`): 8 diverge at a reply that did not exist before -- GIA e002, e006, e028 (the flip), e078, e149, e196: Inferno Titan's enter damage (3, twice in e028/e196) to EE on a Parallax Wave return; DRG e078, e174: Scourge of Valkas / Inferno of the Star Mounts pings on a Wave return of Dragons (5-7 damage) -- and 3 (CG e013, e170; PD e071) diverge at EE's end-of-turn fetch crack, whose search now reads the opponent's real life: the opponent lost life during its own turn in a batch with no life events (CG 20 -> 19 / 17, PD 20 -> 17), so EE's state kept the stale total before. No game moved for any other reason. Remaining (unchanged, general): a replay's NON-life side effects still have no reply channel (Massacre Wurm returned by a Wave now drains EE across, but the deaths it causes among EE's Opalescence creatures in CG's state do not cross; likewise Inferno Titan / Fury damage to EE's creatures); the FoV scorer still drops replies and the sync.

| **WP6** Cross-side triggers by param scan (G7) -- **DONE** `bfed10fb1` (validation above; Tectonic Giant open) | R2-26, R2-27, R2-28 (+ Wardens / Hamletback / Suture), R2-29 (+ Tectonic Giant) | duel/DuelChannel.{h,cpp}, core/SpellEffects.h (own-death path calls the opposing watcher; end-step check for projections; target-trigger fire at targeting sites) | Unit per card: Wurm drain on EE's own death; Pyrohemia dies at EE's end step; Auriok gains on an EE creature entering; Image sacrificed when targeted. Goldfish identity. Duel A/B: CG, PD, CL, MER, GNT | after WP5 | down (CG / CL), up (PD / MER); net slightly down |
| **WP7** Structured Life messages (G9) -- **DONE** `f44974508` + `412454af5` + `cc537e3a6` + `efa912cc3` + WP7b `cf0174381` (unconditional reply / sync; validation above) | R2-25, R2-6 (+ round-1 CL lifelink blockers, Elderscale) | duel/DuelChannel.{h,cpp}, core/SpellEffects.h (dmgev replay; the Dragons pings routed through dmgev) | Unit: Manabarbs tap with Tamanoa + Rhox + Vito gives the hand-computed life totals; Rhox lifelink block doubled with Vito's drain. Goldfish identity (DRG pings: no prevention in any goldfish list, so byte-identical; confirm by smoke). Duel A/B: PD, CL, STO, DRG | after WP6 | **down vs PD (HIGH)** |
| **WP8** Owner-side land verbs (G10, part 2) | R2-20, R2-21, R2-16, the aura-host bit for R2-49 | duel/DuelChannel.{h,cpp}, duel/DuelRunner.cpp (searched bit into PublicView), core/SpellEffects.h (no White Orchid placeholder on a duel side; Archive Trap reads the bit) | Unit: Seas on EE's Forest strips Utopia Sprawl and the G/W mana in EE's state; White Orchid gives EE a tapped basic + shuffle; Archive Trap free after EE's fetch. Goldfish identity. Duel A/B: MER, SPI, MIL | after WP7 | down (MER, MIL), up (SPI) |
| **WP9** Duel turn structure (G5) | R2-11, R2-12, R2-23 | core/GameEngine.cpp (skip the notional opponent body on a duel side's real state), ai/TurnSolver.cpp (rollout twin order), duel/DuelRunner.cpp (end-of-other-side's-turn sweep window, searched; a sync before the end-step window), core/SpellEffects.h (sweep entry point) | Unit: a creature cast in the opponent's main is swept at its end step; the lookahead order equals the executor's. Goldfish identity (goldfish keeps the lambda). Duel A/B: all creature decks | after WP8 | up |
| **WP10** E2: generalised non-active-side windows. Four sub-packages, in order: **10a** infrastructure (windows at begin-combat, after attackers, after blockers, at the end step, and after each cast, using the searched-response machinery; a counter-response for the active side); **10b** EE's menu (Wave vs wipe / ETB / own blink, Grove response, FoV pitch + hold-up); **10c** opponents' menus (Vial first, then burn after blocks, pings, firebreathing, end-step tutors); **10d** counters (round-1 E2 list: Counterspell, Drown, Hexcatcher, Wanderer, Remand, Ranger-Captain, Boros Charm, Sink) | R2-13, R2-14, R2-15 + round-1 E2 rows | core/DuelResponseHooks.h, core/GameEngine.cpp (window sites), duel/DuelRunner.cpp, duel/DuelChannel.cpp (response leaf), per-deck duel files (menus only) | Unit per window and per card. Goldfish identity. Duel A/B per sub-package on its decks | after WP9 and WP11; 10b and 10c are **parallel** with each other once 10a lands (disjoint deck files) | 10b up; 10c / 10d down; net down |
| **WP11** DuelBase scaffold + duel switch + opponent profile (USER ruling 1; G2, G8) | basis for every provider package | ai/DecisionProvider.h (all new hooks pre-declared with goldfish defaults: `EdictOrder`, `DefenderPermanentValue`, `OpponentTargetOrder`, `OffersOpponentWipeAbility`, `TuckRemovalX`, the response menus, the Deluge / Quake X hooks), ai/DecisionProviders.{h,cpp} (`SelectDuelProvider`; move the Devil / land-timing / fetch-mode / block-prune switches in, per duel-provider.md B.1), new `ai/duel/DuelBase.h` + `ai/duel/<Deck>Duel.{h,cpp}` (17, empty), duel/DuelRunner.cpp (per-side instance with the profile, stamped before the mulligan), runner/BatchRunner.cpp (`provider` key + both mulligan cache keys, duel-provider.md B.3) | Duel identity: empty duel classes = today's duels, byte for byte. Unit: profile bits for EE and 3 opponents | after WP1, WP2; **parallel with WP3** | 0 by itself. **DONE** (wip/duel-wp11 a8afc2278 + d01e3bc6b): identity 12/12 goldfish/control jobs and 32/32 base8 duels byte-identical (digest, avg/round, units); units 36/36 test_duel* pass. Profile thresholds (Q1 default (a), decklist, per copy): sweepers = a mass creature-removal param or Wave + Opalescence; exile = removal that skips the graveyard (tuck counts); small = >= 1/3 of creatures toughness <= 2; art_ench = >= 8 nonland art/ench or a provider-named lock piece. Default manifest provider = duel. Toxic Deluge has no param yet (UC sweepers=0 until WP13) |
| **WP12a** Engine value gates -> provider hooks (G2) | R2-36, R2-38 (usefulness), R2-43, R2-44 + the 248-site audit list | ai/TurnSolver.cpp, core/SpellEffects.h, core/GameEngine.cpp (Orchard trigger at the mana-tap site on a duel side; goldfish keeps the deck's every-turn model unless the USER says otherwise) | Unit: Ajani 0 offered at 35 life vs an opposing creature; Fulminator offered vs an opposing nonbasic; Orchard gifts only when tapped; War-Riders pay vs sacrifice both searched. Goldfish identity (each hook's default = today). Duel A/B: CL, LFE, CG | after WP9, WP11 | down |
| **WP12b** E7 target axes | R2-39, R2-41, R2-42, R2-31, R2-45 + round-1 E7 rows (Inferno Titan, Scourge / Tempest, Fiery Justice, Glorybringer exert) | core/SpellEffects.h, ai/TurnSolver.cpp, ai/AIEngine.cpp | Unit per card: the creature axis admits Searing Blood; Rift Bolt off suspend gets a searched pin; Flinger may kill a blocker; Fury allocates over creatures. Goldfish identity (axes are opened only by duel providers). Duel A/B: BRN, MRW, 1DB, GNT, DRG, LFE, AL | after WP12a | down |
| **WP18** Duel-class soundness and completeness restorations (widen-only, not USER-ruled; one sub-package per deck file, all **parallel** with each other and with WP3-WP12) | R2-46 (AL), R2-40 + R2-51 (BRN / 1DB / MRW / DRG / GNT axis on, Volley exception d), R2-52 + R2-53 (MIL), R2-54 + R2-55 (CG), R2-59 (MER), R2-60 (SPI), R2-61 (STO), R2-49 (DuelBase opponent-target value order, searched where it is a decision; Bilbo's Slime exclusion lifted), R2-65 (DuelBase keeps Dominance off), duel-provider.md B.2 item 3 (Mill NeverCast, CG DominanceOpponentBoard) | own `ai/duel/<Deck>Duel.cpp` each; `ai/duel/DuelBase.h` for R2-49 / R2-65 | Unit per hook. Duel A/B per deck | after WP11 (R2-40's axis needs WP12b for Blood) | down (AL most) **WP18a DONE (wip/duel-wp18a 024f59ccc + 7e3487014)**: R2-40, R2-46, R2-49, R2-51, R2-65. Units 4490/4490; goldfish/control 25/25 byte-identical vs the wp11 tip; WP11 duel subset 22/32 identical to base8, all 10 diffs in A/B decks (CG, CL, MER, MIL, STO, UC, BDS identical). A/B vs base8 (150 paired duels per deck, EE win rate new-old, se, flips ->EE/->opp), 1350 jobs: AL -0.020 (0.020), BRN +0.000 (0.013), DRG +0.000 (0.009), LFE -0.013 (0.009), GNT +0.007 (0.007), MRW +0.000 (0.009), 1DB -0.007 (0.007), PD +0.000 (0.000), SPI -0.007 (0.012); TOTAL -0.004 (0.004), flips 9 ->EE / 15 ->opp; units 1.000x. |

**WP18b part DONE** (wip/duel-wp18b af33350bc: R2-52/53 MIL, R2-54/55 CG, R2-59 MER, R2-60 SPI, R2-61 STO, B.2 item 3 for Mill NeverCast + CG DominanceOpponentBoard; goldfish/control identity 23/23; units 4490/4490; 850-duel A/B vs base8 total EE +0.007 se 0.008, 27 to EE / 21 to opp, no deck beyond 1.5 se). Not done: B.2 item 3 Stompy decided pick -> contenders (wp16 area).

**WP2 result (2026-12-06, `wip/duel-wp2` `83b050947`).** Paired duel A/B: NEW arm (the WP2 binary) against base8 (frozen
`cb4cf3339b8c`, the same jobs, seeds and cards.json), 60 pairs per opponent deck and 150 for Giants, 990 pairs. EE win
by round 12. Every deck except three was byte-identical in all 60 games. Giants: 129/150 identical, EE 60.7% -> 59.3%,
-1.3 pp (se 1.3), 1 game to EE / 3 to Giants (Greaves' shroud now counts). Cyclone: 55 identical, 0 win flips (5 games end
a round sooner). Spirits: 58 identical, 0 flips. All decks: -0.2 pp (se 0.2), 1/3. Two moved games were replayed with the
duel log, and both are the stale-Wave defect. Spirits `e007_g05n` r5: Skyclave Apparition exiled the Wave in main 1,
and the old binary still exiled 3 attackers with it. Cyclone `e030_g11` r4: annihilator destroyed the Wave before the
window (the R2-8 order, WP4), and the old binary still exiled Emrakul with it. Goldfish + control identity (the s11
`gf.json` set, old vs new): all 12 job digests and `.wins` identical. Units: 3 new in `test/unit/test_duel.cpp`
(Greaves attacker not exilable, in both the attacker's state and the mirrored lookahead; a destroyed Wave pays nothing
and live counters net out spends; Force of Vigor's mana after land destruction and after a tap). Not covered here:
R2-4's protection from colours (G1's helper; `FadeExileTargetLegal` picks it up when WP1 adds it there).

### Phase 2: USER-ruled provider changes

| WP | Covers | Files | Tests | After / parallel | EE direction |
|---|---|---|---|---|---|
| **WP13** Toxic Deluge: implement the card (mtg-rules skill first), then the Cyclone duel rule (ruling 2) | R2-30, R2-57 (on Q5's default) | cards/data/cards.json, cards/CardDatabase.h (pay-X-life additional cost; -X/-X-all-creatures until EOT), core/SpellEffects.h (resolver; deaths via SBA), ai/TurnSolver.cpp (X candidates from the provider hook), `ai/duel/CycloneDuel.cpp` (pruned iff no opposing creature, Opalescence bodies counting; X = max opposing toughness, plus a lower breakpoint only when it spares own creatures X_all kills; companion ranks un-deadened) | Unit: life paid (not damage); -X/-X on both sides; an indestructible Ulamog dies; Emrakul's shuffle fires; crosses as Dies. **Goldfish Cyclone byte-identical** (the goldfish prune, USER ruling 2026-10-27, stands). Duel A/B: UC | after WP3 (Dies), WP12b (engine chain) | down vs UC |
| **WP14** Annihilator and Vexing Devil: searched defender choice + EE lock-piece valuation | R2-7 (choice quality), R2-47 | duel/DuelChannel.cpp (DefenderLeaf reads `DefenderPermanentValue`), `ai/duel/EnchantedEveningDuel.cpp` | Unit: EE keeps Opalescence / Enchanted Evening / a Wave with counters over lands; it does not chump with Presence when a vanilla body is available. **DONE** on `wip/duel-wp14-liveonly`: full Release units 4555/4555, 3,728,569 assertions; matched Release A/B vs base9 2350/2350, Cyclone +3/150 (3/0 flips), Stompy +0/150 (3/3), all other opponent win rates unchanged, total +3 games / 2350 (+0.13 pp, paired SE 0.13 pp). The broader `wip/duel-wp14` version was +1/2350 (7/6 flips); narrowing removes its main-phase lookahead valuation and restores baseline wins vs Dragons, Merfolk and PD. All three Cyclone gains replayed byte-identically. All six Stompy batch winner flips vanished on isolated replay: base9 and the narrowed variant produced byte-identical `.wins` matching the narrowed full batch, so those full-batch flips are execution-context sensitivity rather than a causal WP14 effect. | after WP4, WP11; **parallel with WP15-WP16** | up |
| **WP14a** EE Wave-spend valuation (VERIFY8 search-quality) + A5 tutor arms + A6 cast-order draft | VERIFY8 SEARCH-QUALITY; R2-47 (partial: Wave exiles only) | duel/DuelChannel.{h,cpp} (ChumpAwareTurns, DefenderLeaf, SearchWaveBlocks, LookaheadOpponentCombat, new LeafWavesOf / ReturnStatsOf; t_leaf_wave_left deleted -> t_leaf_waves), duel/DuelRunner.cpp (RespCtx::wave_all, RespLeafWaves, CombatResponse, BlockHook), core/DuelHooks.h (t_ee_tutor, t_ee_cast_draft), ai/DecisionProviders.cpp (EE TutorCandidates arms, EE CastOrderRank draft), runner/BatchRunner.cpp (ee_tutor / ee_cast keys) | **DONE (Wave returns) 985406f87, wip/duel-wp14a.** Units 4493/4493; goldfish+control identity vs WP3 20/20. Duel A/B vs WP3 (EE side A; opponents have keep tables, EE none): ALL +0.024 (se 0.008, n=1140); critter +0.111 (0.043), elementals +0.133 (0.036), giants +0.067 (0.032), stompy +0.033 (0.047), dragons +0.017, merfolk -0.011 (0.040), creature_giving -0.017, spirits -0.022 (0.035), the burns/cyclone 0. Replays: critter flip = OLD drained the Wave to 0 and the creatures returned (VERIFY8); elementals flip = OLD's permanent counter price over-held counters and died; merfolk e005_g16 (-) traced to a tutor choice: W skipped Grove on turn 2, tutored Enchanted Evening over Parallax Wave on turn 3, and died on turn 4 without a Wave; OLD tutored and cast Wave, then won on turn 9 (no Wave-counter or response bug). A5 arms (measurement only, default off): after -0.002 (0.009), ahead -0.006 (0.011). A6 draft (mana Auras, then Exploration first; default off; USER review): 0.000, 20/540 games moved. Handoff: logs/duel/duel-wp14a-handoff.md | after WP3, parallel with WP4 | up |
| **WP15** PD duel class (rulings 8, 9) | R2-48, R2-50, R2-49 (PD picks) | `ai/duel/PreventDamageDuel.cpp`; ai/TurnSolver.cpp (TOP_X / TOP_K become provider hooks; goldfish PD keeps them, byte-identical) | Unit: Wish offers Shriekmaw only with an opposing creature, and Slime only with an opposing artifact / enchantment. X candidates = {kill all opposing; largest keeping own alive; best projected own life next turn (spell damage + lifegain triggers + projected opposing attack)}. PD goldfish identity. Duel A/B: PD | after WP7 (gain events for the life projection), WP12b (TurnSolver), WP11 | down vs PD |
| **WP16** Giants / Stompy / LFE rulings 5, 7, 10 | R2-62, R2-63, R2-58 | `ai/duel/GiantsDuel.cpp`, `StompyDuel.cpp`, `LandfallElementalsDuel.cpp` | Unit: Pyroclasm kept while an opposing creature has toughness <= 2 (Q6 may widen this to the profile); Vaultborn in the pool vs `exile_removal`; Harbinger offers Fury vs `small_creatures` and Breaker vs `relies_on_art_ench`. Duel A/B: GNT, STO, LFE | after WP11; **parallel with WP14, WP15** | down (small). **DONE** (wip/duel-wp16 6e755f101, f505ae6c0, 58d6eb466): units 148/148 (test_duel*, giants, stompy, lfe files); goldfish/control identity 18/18 jobs (Giants/Stompy/LFE + s11 set) and 26/26 base8 duels of the other decks byte-identical; paired A/B vs base8 (150 pairs per deck, EE win-rate new-old): LFE +0.013 se 0.009 (2 flips to EE, 0 to LFE; 142/150 duels identical), GNT +0.000 se 0.013 (2/2; 101 identical), STO +0.000 (150/150 identical). Shared-file touch: two protected goldfish-false hooks (GiantsProvider::SweeperLive, StompyProvider::TutorOffersRefillBody); the three classes append the profile bits to DuelMulliganKey |
| **WP17** Ghalta hold-back subset (ruling 6) | R2-34 | core/SpellEffects.h (put subset), ai/TurnSolver.cpp (subset enumeration, identity-folded by name), `ai/duel/StompyDuel.cpp` (offered iff `has_sweepers`) | Unit: hold-back variants offered only vs a sweeper profile; same-name cards folded. STO goldfish identity (USER RULING 2026-09-17 "Put all" stands in goldfish). Duel A/B: STO | after WP16, WP15 (TurnSolver) | down (small) |
| **WP20** Creature Giving gifts + Forbidden Orchard as printed (round-2 Q4, USER 2026-12-06) | R2-43, R2-44, Q4 (iii) + (iv) | core/DuelHooks.h (t_orchard_tap, t_gift_pin), core/SpellEffects.h (Orchard tap-model helpers; War-Riders pin read), ai/ManaPayment.cpp (TapForCostShared gift after the committed payment), ai/TurnSolver.cpp (batch-prepay gift; rollout untap twin), core/GameEngine.cpp (UntapStep), core/LandSearch.h + ai/LandPlay.cpp (no on-play spawn), ai/DecisionProvider.h (DuelGiftAlwaysTaken), ai/duel/CreatureGivingDuel.*, duel/DuelRunner.* (EndOfTurnGifts; SearchFetchCrack -> SearchBoundary), runner/BatchRunner.cpp (manifest "gifts", [duel-cost] gd=) | test_duel_wp20.cpp | after WP18b | **DONE** (wip/duel-wp20 55376e40c + bf4518f0a): units WP20 5/5, duel 61/61; identity vs WP18b 28/28 goldfish/control (every Orchard deck, with and without profile) + 12/12 non-CG base8 duels. A/B 300 CG duels vs EE (base8's 150 + 150 new seeds), old = WP18b binary: EE 0.660 -> 0.683, delta +0.023 se 0.022 (->EE 25, ->CG 18); on the base8 150 vs base8 itself +0.040 se 0.040. 496 boundary decisions: 385 searched (309 Orchard gift-only taps held, 39 War-Riders upkeeps sacrificed), 111 pruned to gift by a watcher; gifts CG->EE 2532 -> 2117; CG CPU/duel 31.1 -> 46.0 s (boundary search 5.8 s/duel). Replays of 3 flipped games: no double gift (one Spirit per Orchard per round), flips are play-divergence chains. Direction pro-EE, not significant |

**WP21 DONE (2026-12-06, commit c5aab6b4a on wip/duel-wp21): the USER's fetch ruling + SearchFetchCrack CRN.** USER,
verbatim: "Fetch-land should be possible to prune in most cases. We only need to worry about life if we need the mana
this turn, need more colours and are against a deck that threatens our life total in the early-mid game."
* Duel fetch mode 3 `ruled` (manifest default; `searched` / `top1` / `basic` stay as arms): `DuelBase::DuelFetchTargets`
  -> `duelprov::RuledFetchPrune` (ai/duel/DuelProviders.cpp), reached from `NarrowOnPlayFetch`. All targets stay searched
  only when (a) the line cracks now (the timing fold holds a fetch whose land the line does not need; the end-of-
  opponent's-turn crack sets `t_fetch_off_turn`), (b) a target meets a missing hand colour requirement no basic target
  meets, (c) the opponent profile's new `pressures_life`. Otherwise one target: (a) false -> most-colours land (tapped,
  no shock life); (b) false -> the basic meeting the most needs; (c) false -> most-colours land (paid: used now). Hold
  stays an option wherever it was. The fetched shock's pay/tapped choice: under the timing model it IS hold-vs-crack-now
  (crack now = paid, end-step crack = tapped), searched as before; no separate pin.
* `pressures_life` (OpponentProfile, not in Bits()/mulligan key) = >= 12 copies of: non-mana-dork creature MV <= 2 with
  power >= 1; nonland noncreature MV <= 3 that can damage a player; repeating player damage (Eidolon / Spellshock /
  Manabarbs). Agent's proposed threshold. Set for: 1 Drop Burn (41), Burn (28), Creature Giving (15), Critter Lifegain
  (28), Merfolk (29), Modern RW Burn (41), Prevent Damage (13), Spirits (18). Not set: EE (0), Anti-Lifegain (2),
  Breaching (0), Dragons (4), Giants (4), Landfall Elementals (9), Mill (0), Stompy (0), Cyclone (0).
* SearchFetchCrack: each candidate's library is ordered by ONE keyed shuffle (`Library::ShuffleByKey`) = the uncracked
  library shuffled once, the fetched land removed (common random numbers); was a per-candidate Fisher-Yates.
* Known gap: a HELD fetch cracked mid-turn by the lookahead's crack-first plans uses the pick axis
  (`AppendHeldFetchCrackFirstPlans`, every pick) and a Courser top-of-library fetch uses `FetchCandidates`; neither
  reads the ruled prune.
* Tests: units 4487/4487 (new test/unit/test_duel_fetch.cpp); goldfish/control identity 20/20 jobs + .wins identical
  vs the wip/duel-wp11 binary (wp1/ident/gf.json); duel A/B vs base8 (old arm reused), 1,440 duels = 90 base8 jobs x 16
  decks (EE holds 8 fetches + 4 Temple Garden, so every matchup can move), b100: EE 32.9% -> 33.5%, paired delta
  +0.006 (se 0.005), 29 duels to EE / 20 to the opponent, 1,117 byte-identical. Per deck (delta, se): antilife +.011
  (.011), breaching 0, burn +.011 (.011), creature_giving +.011 (.030), critter +.011 (.011), cyclone 0 (.022), dragons
  +.022 (.022), elementals +.011 (.019), giants +.033 (.029), merfolk 0 (.016), mill +.022 (.032), modernrwburn 0, onedrop
  0, pd 0 (.022), spirits -.011 (.025), stompy -.022 (.016). CPU per duel (both sides) 67.7 -> 55.4 s (-18%); end-step
  crack search CPU 9.09 -> 4.02 s per duel. `build/scratch/duel/wp21/summary.txt` (moved jobs listed there).

WP16 LFE replay audit (2026-12-07): both EE gains, `B8__elementals__e073_g12` and `e175_g12`, reproduce byte-for-byte against the frozen base8 and WP16 binaries in isolated one-game runs with and without action traces (`build/scratch/duel/wp16/replay_lfe2/`). In `e073`, the first LFE decision changes on turn 1: base8 casts Flamekin Harbinger and tutors another Harbinger, then wins on turn 6; WP16 casts Aether Vial, tutors Risen Reef with a later Harbinger, and EE wins on turn 11. In `e175`, the first divergence is LFE turn 2: base8 casts Harbinger and tutors Brushfire Elemental, then wins on turn 5; WP16 delays Harbinger to turn 3, tutors Risen Reef, and EE wins on turn 8. Neither WP16 line tutors or casts the newly offered Fury or Foundation Breaker. These gains come from indirect search-choice changes under the WP16 policy; the traces show no illegal state transition.

### Phase 3: LOW items

| WP | Covers | Files | Tests | After / parallel | EE direction |
|---|---|---|---|---|---|
| **WP19a** Engine LOW | R2-5 (Daxos look-back), R2-33 (planeswalker attack + Loyalty message), R2-32 (Apex Altisaur fights) | core/SpellEffects.h, ai/Blocking.cpp, core/GameEngine.cpp, duel/DuelChannel.cpp (Loyalty), cards.json | Unit per card. Goldfish identity (or a play change with GT for STO if Apex moves goldfish: its fights hit goldfish spawns) | after WP17 | about 0 |
| **WP19b** Channel LOW | R2-22 (copiable values), R2-24 (real library order for the active side's REAL state, determinised only at search roots; ExileName covers the graveyard and shuffles) | duel/DuelChannel.{h,cpp}, duel/DuelRunner.cpp | Unit. Duel A/B: MER, MIL | after WP10 | about 0 |
| **WP19c** Card data / docs | R2-35 (Hornet Queen note), stale "inert vs passive" notes on R2-rows' cards | cards/data/cards.json (notes only), docs | `cards.json` loads; card-note lint | **parallel with anything** not touching cards.json | 0 |
| **WP19d** Provider LOW | R2-64 (Heliod target picks searched in the duel class, identity-folded) | `ai/duel/CritterLifegainDuel.cpp` | Unit. Duel A/B: CL | after WP11; parallel | about 0 | **DONE** (wip/duel-wp18b af33350bc; lifelink-GRANT target searched; CL A/B 150/150 byte-identical; counter target still a single pick).
| **WP19e** Provider MED | R2-37 (USER Q3: Unexpectedly Absent in the CL duel class; tuck channel verb), R2-64 rest (Heliod counter target: needs engine axis, not done) | `ai/duel/CritterLifegainDuel.*`; shared: SpellEffects.h (TuckPermanentIntoLibrary, TuckTargetIndex), TurnSolver.cpp (tuck X + target variants, gate), AIEngine.cpp, EffectHandler.cpp, DecisionProvider.h (TuckRemovalX signature), duel/DuelChannel.* (TUCK message, tuck decks read the library) | Unit (test_duel_wp19e.cpp). Goldfish identity. Duel A/B: CL | after WP19d | up for CL vs EE |
| **WP22** Onboarding X1 / X4 / X11 (duel-deck-onboarding.md 3.2) -- **DONE** 258fa71ee (branch wip/duel-wp22, base wip/duel-wp11) | X1: an empty duel class + registry row for all 52 provider classes that had none (69 = `AllDecisionProviderInstances()`, subclasses each their own: LifegainHeliodCombo, MartyrLifegain, WhiteKnights, CreatureBurn, Elves, AccomplishedAlchemist ...). X4: `cant_block` / `aura_grants_cant_block` (blocking-only keys) on Gravecrawler, Bloodghast, Carrion Feeder, Gnarled Scarhide (+ bestowed face); `ctrlblock::CanBlock` honours them (CR 509.1b). X11 (R2-61 class, generalised): `DuelBase::UseLethalShortCircuit()` = false on every duel class; supersedes wip/duel-wp18b's StompyDuel copy (drop it at integration). The greedy beyond-horizon stop (MTG_GREEDY_LETHAL_STOP) is untouched | ai/duel/*Duel.{h,cpp} (52 new), DuelProviders.cpp, DuelBase.h, DecisionProviders.{h,cpp} (accessor), ai/Blocking.{h,cpp}, cards/CardDatabase.{h,cpp}, cards.json, CMakeLists.txt | Units: test_duel_wp22.cpp (3 cases) + test_duel_provider.cpp; full mtg-test 4487/4487. Goldfish/control identity 32/32 jobs (wp1 set + Zombies/Vampires/Minotaur/Melira Pod gf, profiled gf, ctrl). Duel identity X1: 50/50 non-gauntlet decks vs EE identical (both arms WP11 cards.json + MTG_NO_LETHAL_CUT=1). A/B X11 vs base8 (Stompy is the only gauntlet opt-in; X4 touches no gauntlet deck): 150 pairs, EE 0.260 -> 0.267, +0.007 se 0.015, 3 -> EE / 2 -> Stompy, 99 byte-identical, units +0.3% | after WP11 | about 0 |

WP19e other-deck reference check (2026-12-07): the 24-job identity set already included Angels, Kithkin, and Mill. Four additional six-game goldfish jobs for Kitty Equipment, Lifegain Heliod Combo, Martyr Lifegain, and White Knights were replayed with the frozen WP18b and WP19e binaries (`build/scratch/duel/wp19e/references/`); all 24 per-game win-turn/digest rows are byte-identical. This confirms unchanged autonomous goldfish behavior for all seven other decks holding Unexpectedly Absent. It does not exercise the human-play target choices.

**Ordering summary.**
* Engine and channel chain, in order: WP1 -> WP3 -> WP4 -> WP5 -> WP6 -> WP7 -> WP8 -> WP9 -> WP10 -> WP12a -> WP12b ->
  WP13 -> WP15 -> WP17 -> WP19a.
* WP2 runs beside WP1. WP11 runs beside WP3.
* Once WP11 lands, the provider lane (WP18's per-deck sub-packages, WP14's EE-file half, WP16, WP19d) runs in parallel
  with the chain.
* For the box: one build or A/B at a time under BOX.lock (CLAUDE.md "One big run at a time"). Parallel AGENTS can
  code in parallel. Their duel A/Bs queue, and each should be pooled with the next package's arms where the binaries
  allow.

## 6. USER-owned questions (each with a recommended default; work proceeds on the default)

**Q1. The opponent profile (rulings 6, 7, 8, 10; also Mill's Surgical ranking, R2-52).**
* Should "the opponent has sweepers / exile removal / small creatures / relies on artifacts-enchantments" come from:
  * (a) the opponent's DECKLIST card data, at duel setup. This is matchup knowledge, as a player who knows the
    opposing archetype has. Or:
  * (b) only cards the opponent has revealed THIS game (cast, on the battlefield, or in the graveyard)?
* (a) is what your wording ("known for removal", "plays small creatures", "relies on certain Artifacts or
  Enchantments") suggests. It is deterministic and cheap.
* (b) is the stricter no-hidden-information reading, but it is weak early in a game, when Ghalta and Natural Order
  decisions happen.
* **Default: (a)**, with agent-chosen thresholds reported alongside the first A/B:
  * `small_creatures` = at least 1/3 of the creature cards have toughness <= 2;
  * `relies_on_art_ench` = at least 8 nonland artifact / enchantment cards, or any card the deck's provider names as
    a lock or combo piece;
  * `has_sweepers` / `exile_removal` = any card carrying such a param.
* Under (a), EE counts as "has sweepers" (Wave + Opalescence) and "exile removal" (O-Ring, Wave).

**Q2. When EE sweeps in a duel (the EE sweep ruling, "Parallax Wave + Opalescence at the OPPONENT's end step").**
* Today the duel sweeps straight after EE's own turn (R2-11). That catches the opponent's EXISTING creatures before
  they attack, but misses creatures cast on its turn, which then block.
* Your ruling names the opponent's end step. Sweeping at EE's own end step is also legal, and the Wave returns with
  fresh counters each time, so it can be done at both.
* Options:
  * (a) only the opponent's end step, as ruled;
  * (b) a searched "sweep / hold" choice at BOTH end steps.
* **Default: (b)**, with the opponent's end step enumerated first. Under the no-greedy rule a single fixed slot is a
  pick the search does not make; (b) keeps your slot as the first choice.

**Q3. Unexpectedly Absent in the duel (your doctrine 2026-08-14: "Unexpectedly Absent we can just not cast for now").**
* The search never casts it (R2-37), and it is Critter Lifegain's only answer to Wave / Opalescence / Enchanted
  Evening.
* **Default:** in the CL duel class only, offer the cast against every opposing nonland permanent, with X searched
  over {0, 1, the library size}: X = 0 means they redraw it; a deep X is near-permanent. The goldfish keeps your
  doctrine unchanged.

**Q4. Creature Giving's gift rules in the duel.**
* Your goldfish rules:
  * land tutors fetch only Forbidden Orchard while one is in the library (`DecisionProviders.cpp:24246`);
  * the Orchard is modelled as tapped every turn ("per the deck's actual play");
  * Varchild's War-Riders' upkeep is always paid. Your own comment anticipated 1v1: "helpful ... for the future when
    we do 1v1".
* Now that gifts cross (E1), every one of these arms EE.
* **Default (duel class only; goldfish unchanged):**
  * the tutor list is Orchard first, then the generic land list;
  * the Orchard gift fires only when an Orchard is actually tapped (the source rank may hold it last);
  * War-Riders pay vs sacrifice is a searched upkeep pin.

**Q5. Cyclone's Long-Term Plans list in the duel** (your goldfish rule admits only Cyclone, Emrakul, Wraith and Song).
**Default:** append Toxic Deluge, once it is built, while the opponent controls a creature. Opalescence bodies count,
as in ruling 2.

**Q6. Ruling 5's condition: the board, or the deck?** You said *"Not if the opponent has small creatures."* The
recorded reading tests the BOARD: an opposing creature with toughness <= 2 is on the battlefield now. A cleanup
discard is about future turns, though, so "the opponent's deck plays small creatures" (the Q1 profile bit) is the other
reading. **Default: either one keeps Pyroclasm** (board OR profile). Against EE both are true once Opalescence is out.

**Already answered or not questions (for the record).**
* The Toxic Deluge X set (ruling 2), the Quake / Pyrohemia X set (ruling 9), the PD Wish list (ruling 8), Ghalta
  (ruling 6), Vaultborn (ruling 7) and Harbinger (ruling 10) are ruled.
* duel-provider.md Q9 (Stompy Natural Order contenders) is answered by ruling 7.
* Information: the EE lock-piece weights in DefenderLeaf (WP14) are agent defaults and will be reported with WP14's
  A/B. Sideboarding is not modelled (game 1 only).
