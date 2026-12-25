# W1-4 handoff 3 (write-ahead batch: permanents, statics, triggers, copy) -- 2026-12-24

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/ctl-w1-4`, branch `wip/ctl-w1-4` (pushed; base `wip/ctl-w1`
39638cb25). NOT BUILT (write-ahead rule). Briefs that bind you: `logs/control-decks/write-ahead-brief.md` ->
`logs/control-decks/w1-1-agent-brief.md`; earlier handoffs `w1-4-handoff.md`, `w1-4-handoff-2.md` (E-items, rulings,
first-compile checklist -- all still valid). Helper (uncommitted, under logs/): `logs/control-decks/w1-4-tools/
add_cards.py <wt> <spec.json>`; this session's specs beside it (shrine/ratchet/crypt/aetherflux/atemsis/gitrog.json).
Test prefix `W1-4 `. Commit per card; push only `wip/ctl-w1-4`. Git commits on the 9p mount take ~1-2 min: run them with
`run_in_background` and wait.

## Done since handoff 2
| Commit | What |
|---|---|
| 3fdb5c3af | **Artifact-activation mechanism**: 5 PermAbilityModes appended LAST (SacCounterDamage, TapChargeSelf, SacDestroyNonlandMvCharge, SacExileGraveyard, PayLifeDamage -- only the last is {T}-less). ONE liveness predicate `W14ActivationLive` (TurnSolver, beside the PermAbilityMode static_assert) behind the Bp availability bits, the site-9 keys `kActW14*` = 228..232, and the out-of-band emitter `EmitW14ArtifactActivations` (called beside Karakas's in CollectActions). Targets on `Action::sac_victim_id` through `CounterPingTargetPinScope` (`IsW14TargetedMode`, Permanent.h; both trailing passes) -- 0 = opponent, -1 = self, >0 = m_number. Plan signatures (both builders) + PlanDomKey tag them. Resolvers in SpellEffects.h ("W1-4 RESOLVERS", before ApplyPermAbility); target sets `W14AnyTargetDamageTargets` / `W14CryptTargets` / `W14RatchetDestroySet` before PermAbilitySourceLive. PutChargeCounters (doubler-aware). Viewer labels + JSON (main.cpp), PermAbilityLabel, audit + control_card_class rows. |
| 75b3dcc9b | **Shrine of Burning Rage** card + new test file `test/unit/test_ctl_w1_4_artifact.cpp` (in CMakeLists). |
| 79f463cab | **Ratchet Bomb** card + tests. |
| b00979339 | **Tormod's Crypt** card + tests (current Oracle: "Exile target player's graveyard."). |
| 4eeedfd3a, d3421363c | **Aetherflux Reservoir** card + tests; then the self-kill fold (never offer a payment leaving life <= 0; goldfish has no own death). |
| 7e6d05b16 | **Atemsis, All-Seeing**: loot = existing Magus TapDraw params; `damage_to_opp_hand_distinct_mv_lose` -> Combat.cpp `FireCombatDamageHandMvAltWin` (after both FireCombatDamageDrawGrants call sites) -> SpellEffects.h `ResolveHandMvAltWin` / `CountDistinctHandManaValues`. |
| 5b6e8faa9 | **Thalia and The Gitrog Monster**: `attack_sac_creature_or_land_draw` -> SpellEffects.h `FireAttackSacGitrog` (called first inside `FireAttackSacFling`, captured==nullptr only) on the EXISTING fling pin; TurnSolver Gitrog fan-out (beside the fling fan-out, same gate) over `GitrogVictimClasses`. static_extra_land_drops 1. Enter-tapped static DEFERRED (oracle bracket). |
| 1b8d447cc | **Lashwrithe WIP** (no card row): `equip_scale_per_land_subtype` / `_power_per_land` / `_tough_per_land` in AuraBonusFor + EquipAttachDeltaFor (+ the PowerDeltaCanPriceEquip / power-rank carve-outs, the negative-scaler gate); `living_weapon` in FireOwnEtbTriggersBody (Germ via CreateTokens, then `equipped_to`). |

## Remaining, in order
1. **Lashwrithe: the {B/P}{B/P} equip cost**, then the card + tests. Equip is generic-only (`equip_cost_generic`, ~25
   readers: `grep -rn equip_cost_generic src` -- TurnSolver ~23007/30185/30216/30299/42564/51364-51682, SpellEffects.h
   ~7744-7799/21487-21870, DecisionProviders ~4492-4767/25209/53334/67703-68035, HeuristicArm.h, DecisionProvider.h,
   CardDatabase.cpp ~149-588/2296). Plan: add `std::optional<ManaCost> equip_cost` (parsed via ManaCostFromString,
   which already reads phyrexian pips), and a single helper `EquipCostOf(const CardParams&) -> ManaCost` (equip_cost if
   set, else {equip_cost_generic}) that every reader calls; then reuse the Birthing Pod PHYREXIAN machinery
   (`Action::phyrexian_life`, `ManaCost::StripPhyrexianForLife`, CollectActions' phyrexian post-pass -- extend it to
   `Action::Kind::Equip`; deduct the life after the mana payment in BOTH Equip apply sites, TurnSolver apply and
   AIEngine, gated life > phyrexian_life). Then cards.json (`equip_cost "{B/P}{B/P}"`, `is_equipment`, `living_weapon`,
   `equip_scale_per_land_subtype "Swamp"`, `_power_per_land 1`, `_tough_per_land 1`; draft
   `logs/control-decks/Swamps/lashwrithe.json`), scryfall row, tests (Germ created and attached in both worlds; +N/+N
   per Swamp live; a 0-Swamp Germ dies at SBA; equip variants mana / 2 life / 4 life).
2. **E3b** (own commit, moves Merfolk): unchanged from handoff 2 item 1 (Aether Vial put of Phantasmal Image resolves
   the copy UNPINNED in TurnSolver apply_vial and AIEngine deploy_via_vial; fan named / decline / rank variants on the
   ActivateVial action's enchant_target and key every Vial signature site -- re-grep).
3. Final report per the common brief (this session's material is below; merge it).

## USER rulings in force (verbatim)
* No greedy pick inside the search window; heuristics only in a provider to restrict/order (CLAUDE.md, 2026-09-30).
* "Prunes can definitely remove lines if the data shows them to be safe and I agree with the ruling." (2026-12-22)
* Completeness: a budget may re-price work, never make a line unfindable at unlimited budget (2026-10-06). A cap on an
  enumeration is a budget PRICE, never a hard gate.
* Sound identity/dominance folds may live in the engine and default ON.
* Wizards legend rule: "Yeah, I think it's fine to just keep the card when you have a legend. I don't think there is
  any benefit to keeping the token in the deck." / "Technically that should probably be a provider prune rather than
  a forced decision, though, since it is possible some other deck could have a reason to keep the token."
* Plan section 8 settled: Squee's "may" and the Atemsis reveal decline are sound folds (ON).

## Folds / choices taken this session (report them; none is a lossy prune)
* Any-target damage (Shrine, Aetherflux): face + opposing creature/planeswalker identity classes + own creatures only
  when their death pays (SelfSacHasDeathPayoff, not indestructible) -- the CounterPing own-creature rule; own face never.
* Tormod's Crypt: both graveyards empty -> only the opponent target (identity).
* Aetherflux: a payment leaving life <= 0 is never offered (self-kill dominance).
* Ratchet Bomb: NO prune of a self-only detonate (ordered last). Shrine at 0 counters is still offered (complete).
* Gitrog: mandatory, no decline; identity-folded victim classes; a stale pin falls back to the ranked front.

## First-compile checklist additions (this session)
* Permanent.h: 5 enum values + `IsW14TargetedMode` (after IsTurnFaceUpMode); PermAbilityTaps exclusion.
* TurnSolver.cpp: `W14ActivationLive` / `CardHasW14Activation` / `kW14Modes` right after the static_assert (uses
  CanTapNow -- check it is declared above ~7044); Bp bits use `pool.Total()`; CollectActivationKeys' kW14Keys loop;
  `EmitW14ArtifactActivations` (before the Shadowborn emitter; uses EffectiveActivationCost(state, me, src.card, cost),
  HumanPlayActive, W14* helpers); Gitrog fan-out (before "SEARCHED TECTONIC GIANT MODE"; TRACE macro, Plan fields).
* SpellEffects.h: PutChargeCounters (after PutHoneCounters); FireOnCastTriggers additions (cast_def.card.HasColor(Color),
  GainLife); upkeep charge loop at the top of PerformUpkeepDrawLossAndSelfReturn; W14* target helpers before
  PermAbilitySourceLive (LandfallTargetLinks / LandfallTargetFoldKey / SelfSacHasDeathPayoff / FaceDownRealDef /
  kAbilitySelfTarget); resolvers (SacrificeSourceAsCost, DealPermanentAbilityDamage 5-arg call relying on the default
  defer_sba, DestroyRemoveTogether / DestroyFireTogether, SelfHasLost from DamageEvents.h); `CountDistinctHandManaValues`
  / `ResolveHandMvAltWin` (before CountTreasuresControlled); `GitrogVictimClasses` / `FireAttackSacGitrog` (before
  FireAttackSacFlingImpl's forward decl; forward-declares SacrificeLandAt; uses DeclaredSpan, g_play_sacrifice_chooser,
  TrickDraw); the CountControlledLandsWithSubtype forward decl before AuraBonusFor; the living-weapon block in
  FireOwnEtbTriggersBody (CreateTokens 9-arg form).
* Combat.cpp: `FireCombatDamageHandMvAltWin` (static, before RefindCombatSources).
* main.cpp: the W1-4 tag lines (ternary of two string literals) and JSON (`JsonStr(os, std::string)`).
* CardDatabase.h: `std::optional<Color> cast_color_charge_counter` (Color from core/Card.h); CardDatabase.cpp parse uses
  the static ColorFromString / ManaCostFromString (both defined above BuildParamsFromJson).
* Tests: `-tc='W1-4*'` (test_ctl_w1_4_artifact.cpp: Shrine x3, Ratchet x2, Crypt x2, Aetherflux x2, Atemsis x3,
  Gitrog x2). Byte-identity: every card commit is param-gated on cards no suite deck holds; only E3 / E24 / E12 / E13 /
  E22 move anything (handoff 1).

## Open points for the USER (defaults taken)
* Duel instant-speed windows for Shrine / Ratchet Bomb / Tormod's Crypt / Aetherflux are DEFERRED (main phase only,
  like Karakas). Default: defer until the duel own-side opponent-turn option family exists.
* Thalia and The Gitrog Monster's "opponents' creatures and nonbasic lands enter tapped" is NOT modelled (duel only).
  Default: defer; it needs a replacement check at every duel-opponent entry route.
* Atemsis: non-combat damage does not trigger the reveal; the duel defender does not price the alt-win threat when
  choosing blocks. Default: disclosed gaps.
* Gitrog shares the fling pin (no deck holds both cards). Default: ship; a dedicated pin if a deck ever holds both.
