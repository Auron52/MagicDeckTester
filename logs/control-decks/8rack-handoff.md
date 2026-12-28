# 8 Rack -- S1 (cards + routing) ledger / handoff (tag 8rack, branch wip/ctl-8rack)

Worktree `.claude/worktrees/8rack`, branched from origin/feature/control-mode 964e04b20. Plan:
`docs/design/analysis-8 Rack.md` (stages S1-S9, gaps G1-G8); card drafts `logs/control-decks/8 Rack/*.json`.

## What is built (S1)

| Pkg | Card(s) | Model | Tests (test/unit/test_8rack_cards.cpp) |
|---|---|---|---|
| R8-0 | Dakmor Salvage | basic_land, produces B, enters tapped, dredge 2 (existing dredge route) | dredge on a land |
| R8-H | Dismember | Fatal Push family (`destroy_target_creature_max_mv` = any) + `spell_target_minus_power/_tough` 5/5: an early shrink branch in ResolveCreatureRemovalAt (toughness-0 death beats indestructible); phyrexian pips fan 0/2/4 life, life-gated (existing post-pass); duel W3-OFF menus (PushSpell / PushActiveSpell) now fan the phyrexian life variants and admit the shrink family | kills an indestructible 5/5, 6/6 -> 1/1, life fan + gating |
| R8-G | Pack Rat | CDA Rats you control (an animated Mutavault counts: CreatureSubtypeCount + AnimatedAllTypes); `tap_discard_abilities` with `no_tap` + effect `token_copy_self`; the K activations of one main are ONE action (K x cost, a multiset discard pin joined by `kMultiDiscardSep`), one canonical source per name (identity fold); ActionAbilityTaps replaces PermAbilityTaps at the 17 sites; duel: one end-step activation per window (AbilityOptions) | P/T + Mutavault; K block + multiset pins; sick/tapped source; empty hand; rollout apply |
| R8-C | retrace land (Raven's Crime) | the discarded land is a SEARCHED axis: one graveyard-cast variant per distinct land name (decision space; was the provider's first land = an in-window greedy), carried on `Action::discard_name` -> `CastRiders::retrace_land` (rollout) and a `cast_from_graveyard` param (executor) | one variant per name; the pinned land is the one discarded |
| R8-B | Raven's Crime, Wrench Mind | owner-choice discard (`target_player_discards_owner_choice` N, `discard_owner_choice_unless_artifact`): OpponentDiscard.h OwnerChoiceDiscard -- the opponent's MODEL picks (goldfish cleanup policy / ChooseNonCleanupDiscardIndex; with an artifact it discards the artifact); the self target (provider-admitted: EightRackProvider says yes, 8R-4 default) is searched as name multisets (OwnerPickPin) plus the artifact alternative | opponent one variant + lockstep; self multisets + artifact alt; Wrench Mind 2 / artifact / short hand |
| R8-L | Liliana of the Veil | +1 `each_player_discards`: our card searched (ActivationDiscardClasses, the Chandra "@tda/" route + madness fan), the opponent's = OwnerChoiceDiscard via `g_owner_choice_discard_fn` (installed by OpponentDiscard.h). -2 `target_player_sacrifices_creature`: opponent = Portal to Phyrexia's body (its model; real duel defender via t_defender_pick); self target behind OffersEdictSelfTarget (default false, MTG_UNPRUNED / human re-open) with the victim pinned "@edict/N". -6 `piles_target_player_sacrifices`: our split searched over identity classes with the (A,B)=(B,A) fold, priced past 8 (ChargeDecisionUnits), one balanced representative outside the decision space; the opponent keeps the higher static-value pile (LilianaOpponentSacrificePile). Plan signatures now key "@tda/" / "@edict/" / "@piles/" pins + discard_name for loyalty actions (PwPinKeyed, both builders) | +1 empty hand; +1 searched in both worlds; -2 opponent model; self target + victim; -6 split fan + pile pick + walker at 0 |
| R8-R | The Rack, Shrieking Affliction | `etb_choose_player` (Stuffy Doll's route) + `upkeep_chosen_player_damage_hand_deficit` 3; `upkeep_each_opponent_lose_life_hand_at_most` 1 / `_amount` 3; both join the P26 EPU walk (PkuSourceFor; canonical order; EpuResolvesHere = the victim's process in a duel); duel cross-side keys (kWatch/kInert) + ArmCrossSide arms deck_has_player_auras; GoldFishRunner stamps it | damage/loss table at the opponent's upkeep; not on us; ETB choice |
| R8-E | Ensnaring Bridge | `static_attack_max_power_hand_size`; GameState bitfield `deck_has_attack_statics` (stamped; ArmCrossSide); BridgeForbidsAttack applied at DeclareAttackerIndices (both worlds), the executor's pins, the human duel ask and the rollout's PendingAttackDamage | both sides bound; hand-size cap; gate |

Routing: `EightRackProvider` (signature "The Rack" / "Shrieking Affliction", after Swamps) + `EightRackDuel`; test_ctl_routing row.
No other deck under decks/ holds any of the nine cards (checked tree, primary and wip/new-decks-20261228).

## Known gaps (named in the cards' oracle brackets)
- retrace: one graveyard cast per name per main.
- Pack Rat duel: one end-step activation per window; no after-attackers row; Mutavault block animation not offered.
- wrench_mind_owner_alt: the duel wire carries no owner-alternative field.
- Duel opponent discard (Raven's Crime / Wrench Mind / Liliana +1) is inert until the hidden-hand route (wip/duel-hiddenhand) lands; merge note: owner choice must run OUTSIDE its RealHandScope and call duelhook::g_record_owner_discard.
- liliana_piles_real_pick, liliana_piles_simultaneous, liliana_piles_wide_board (>64 permanents).
- rack_2hg_head / affliction_2hg_head.
- bridge_estimates (other lethal estimates, DefenderLeaf race clock = G3), bridge_duel_hand_count.
- TurnSolver evaluation read of the Rat CDA (~43025) does not count an animated Mutavault.

## Partial G2 / G3 work already in (DuelChannel.cpp DefenderLeaf)
- G2 partial: score_with adds `100 * PkuLossPerUpkeep` per side to the turn clocks (the Rack / Affliction drain at the CURRENT hand size).
- G3 partial: the race clock does not count a Bridge-forbidden attacker (`races = pw > 0 && !BridgeForbidsAttack`).

## Remaining stages
- S2 / G2: The Rack / Affliction clock in the duel forecast beyond the leaf (hand count per forecast upkeep, FC-HAND).
- S3 / G3: Ensnaring Bridge in the other lethal estimates (BeginCombatProjectedDamage, OpponentVisibleDamageThisTurn) and the public hand count on the wire.
- S4 / G4: Liliana loyalty in the duel leaf (MTG_DUEL_PW_LEAF is USER-owned, default off).
- S5 / G5: opponent-turn activations (Pack Rat in response to removal, more windows).

## Plan-signature keying (review fix, no greedy fold)
Without keys the new variants would fold into one plan (= a greedy pick). Both signature builders now key:
`#RL`+land on a retrace gy cast; `#PT`+player_target / `#OD`+pin on a gy targeted-discard cast; `#OD` on owner-choice
hand casts; `#Q`/`#D` on loyalty actions carrying "@tda/" / "@edict/" / "@piles/" pins (PwPinKeyed). PlanGroupKey: the
pinned retrace casts of one card name are one mutually-exclusive family.

## Build / validation status -- NOTHING COMPILED (USER 2026-12-28: no per-agent CPU work)
The burst build was cancelled by the parent; no syntax check, unit run or game ever ran on this code. Deferred to the
parent's combined-branch run:
1. Compile + full unit suite (test/unit/test_8rack_cards.cpp: 21 TEST_CASEs + the test_ctl_routing row). Every API the
   tests call was checked by reading, but expect some compile fixes.
2. Goldfish byte-identity: every new path is gated on card params / the new bitfield / provider hooks, so every deck
   should be byte-identical EXCEPT Treasure Hunt (Throes of Chaos retrace: the land is now a searched axis + #RL key) --
   the parent accepts that GT move. Check Hinata and one Mutavault/dredge-free deck for identity.
3. Duel sanity: 8 Rack vs Enchanted Evening / Stompy / Merfolk / Cyclone / Midrange Burn, a few games each, logs read
   (Rack damage at the opponent's upkeep, Bridge holding attackers, Liliana +1/-2 lines, Pack Rat end-step copies).
   Note: opponent discard is inert in duel until wip/duel-hiddenhand lands (opponent hand empty in our model).

## Open USER questions (defaults taken)
- 8R-0 duel-only marker: default control-mode only.
- 8R-L1 Liliana -2/-6 self-target prune: default opponent-only (OffersEdictSelfTarget false; MTG_UNPRUNED re-opens). Lossy in principle.
  CONFLICT: the common rules say a lossy prune is default OFF until data + USER agree; the brief's default said
  opponent-only. Followed the brief; flipping is one line (OffersEdictSelfTarget true in EightRackProvider). Targeting
  yourself with -2/-6 is almost never right for 8 Rack (no sac payoffs), so the expected loss is ~0.
- Wrench Mind goldfish artifact discard by the opponent model: default yes.
- Retrace fix: done (moves the Throes of Chaos goldfish GT -- parent accepts).
- 8R-4 self-target discard: EightRackProvider offers it (no prune).
- -6 pile choice policy: P8 Q12 (W0 adversarial default) extended to piles.
