# Walls — deck analysis ledger

Deck: `decks/Walls/Walls.cod` (60 cards, Bant defender / toughness-damage). Worktree `.claude/worktrees/walls`,
branch `wip/walls`, forked from `3b90de64b` (2026-12-01). Scryfall JSON for the new cards:
`build/scratch/walls/scry/*.json` (primary checkout's build volume).

## Decklist

4 Wall of Blossoms, 4 Wall of Omens, 3 Wall of Denial, 4 Shield Sphere, 4 Assault Formation, 4 Green Sun's Zenith,
4 Birds of Paradise, 2 Perimeter Captain, 4 Arcades the Strategist, 4 Overgrown Battlement, 1 Tree of Redemption,
1 Jaddi Offshoot; lands: 2 Temple Garden, 3 Razorverge Thicket, 2 Boseiju, 1 Hallowed Fountain, 1 Breeding Pool,
2 Forest, 3 Plains, 4 Windswept Heath, 2 Flooded Strand, 1 Spara's Headquarters (21 lands).

## Stage 1 — coverage (2026-12-01)

Missing (11): Wall of Blossoms, Wall of Omens, Wall of Denial, Shield Sphere, Assault Formation, Perimeter Captain,
Arcades the Strategist, Overgrown Battlement, Spara's Headquarters, Tree of Redemption, Jaddi Offshoot.
Already implemented: Green Sun's Zenith, Birds, Temple Garden, Razorverge Thicket, Boseiju, Hallowed Fountain,
Breeding Pool, Forest, Plains, Windswept Heath, Flooded Strand. No sideboard.
`fetch_hold_review`: Windswept Heath + Flooded Strand, hold modelled — review owed at Stage 4/5.

Engine state found: `Keyword::Defender` exists and blocks attacking (`Permanent.h` CanAttack). NOT present:
toughness-as-combat-damage, "can attack as though it didn't have defender", per-defender mana, defender-ETB draw,
life/toughness exchange.

## Key interactions (read before implementing)

* Assault Formation's toughness rule covers EVERY creature you control; Arcades' covers only defenders. Arcades also
  lets defenders attack for free; Formation needs `{G}` per defender per turn and TARGETS.
* **Wall of Denial has shroud** -> Formation cannot target it; it attacks only under Arcades. Shroud is NOT inert here.
* Overgrown Battlement: tapping for mana and attacking are mutually exclusive (no vigilance).
* Tree of Redemption 0/13: `{T}` exchange (summoning sick applies) vs attacking — mutually exclusive in a turn. The
  exchange sets toughness (layer 7b) and is permanent; Formation's `+0/+1` is layer 7c on top. Jaddi lifegain feeds it.
* Defenders cast this turn are summoning sick; nothing in the deck grants haste.
* GSZ reaches green creatures only: Blossoms, Battlement, Tree, Jaddi, Birds, Arcades (not Omens/Denial/Sphere/Captain).
* Arcades is legendary (4 copies) -> legend rule.

## Stage 2 — cards (status)

Integrator pass 2026-12-01 (branch `wip/walls`). Shared engine work: `AssignsCombatDamageByToughness` /
`CombatToughnessOf` / `CombatDamageOf` / `ToughnessDamageAssembly` (SpellEffects.h) at every combat-damage site
(Combat.cpp single-step, two-step and the replay lower bound; TurnSolver `PendingAttackDamageImpl`,
`CollectAttackingManaSources`, the `CountAttack*Pump` deltas, the Gods mass-mill attack term; SpellEffects
`AttackersCombatDamage`, `OpponentVisibleDamageThisTurn`, `LargestAttackerScore`, `CombatLethalNow`,
`TeamPumpLethalCount`, the untap-pump count, `AuraHostKeyCreatureSwing`; DecisionProviders `AttackPowerOf`,
`ManaSourceHoldValue`, `HoldManaSourceForCollapsedMain`, the tap-pinger attack gate), gated on the deck constant
`GameState::deck_has_toughness_damage` (stamped in GoldFishRunner). `CombatPowerOf` itself stays power.
`DefenderMayAttack` (temp flag OR an own `defenders_can_attack` permanent) in both `CanAttackFull` overloads;
`Permanent::CanAttack` honours the temp flag only. `Permanent::temp_attack_despite_defender` follows
`temp_vigilance`'s lockstep (both cleanup resets, every key/hash/fold, Dominance boundary assertion, ManaPayment
verify, main.cpp scenario loader).

| card | tier | status | viewer bucket | notes |
|---|---|---|---|---|
| Wall of Blossoms | 1 | done | none (forced draw) | `vanilla_creature` + `etb_self_draw 1` |
| Wall of Omens | 1 | done | none | same |
| Wall of Denial | 2 | done | none | new `Keyword::Shroud`, enforced in `CreatureHasShroud`; flying bracket-noted inert |
| Shield Sphere | 1 | done (PROVISIONAL deferral) | none | {0} creature; block trigger deferred (never blocks) |
| Perimeter Captain | 1 | done (PROVISIONAL deferral) | none | block-lifegain trigger deferred (never blocks) |
| Assault Formation | 3 | done | A: grant target = `target` (loyalty chooser, full legal set); grant count = `main_phase`; pump = `firebreathe` | `own_creatures_toughness_damage`; `PermAbilityMode::GrantAttackDespiteDefender` (K searched, top-K fold, last in trailing pass); +0/+1 via the combat converter (R1) |
| Arcades, the Strategist | 3 | done | A: `legend_keep` | `own_creature_enters_draw` + new `enters_watch_keywords`; `own_defenders_toughness_damage`; `defenders_can_attack` |
| Overgrown Battlement | 2 | done | none (payment exemption) | new `mana_per_creature_keyword`; `ScaledDorkCountsCard` at every scaled-dork site (incl. the enumeration mana ceiling, which also credits a GSZ put) |
| Tree of Redemption | 3 | done | A: `main_phase` (`act=`) | new {T} `PermAbilityMode::ExchangeLifeToughness`, fully searched (identity no-op not offered); base on the card (`DefHasMutableBasePT`), reset to printed on entry |
| Jaddi Offshoot | 1 | done | none | `landfall_lifegain 1` |
| Spara's Headquarters | 1 | done | A: `cycle` | triome shape (`produces` GWU, `enters_tapped`, `cycling_cost {3}`) |

## Approved deferrals

USER 2026-12-01: *"Sure, those can remain unmodelled for the time being."*

* **Shield Sphere** -- "Whenever this creature blocks, put a -0/-1 counter on it": not modelled. The goldfish
  opponent never attacks, so we never block and the trigger can never fire.
* **Perimeter Captain** -- "Whenever a creature you control with defender blocks, you may gain 2 life": not
  modelled, same reason.

## Provisional decisions (awaiting USER sign-off)

(none)

* Inert-by-construction notes (not deferrals of a choice): flying on Arcades and Wall of Denial (no blockers).

## Play verification (2026-12-01, verify agent)

Logs: `build/scratch/walls/verify/` (build volume). Batch repro in this runner is `--seed $((S+gi)) --game-index gi`
(NOT `gi%10`). The per-game JSON logs the grant only as a generic ABILITY row (no target) and does not log Arcades'
enter draws; the play events (`--claude-play ... --choices 1 --choices-then-auto`) show both.

* Fixed `a5b738d48`: the generic `ManaSinkActivationCounts` capped Formation's grant at K <= 3, so one Formation could
  never let a 4th defender attack (scenario `test/scenarios/walls_formation_four_grants.json`, 14 of 17 before).
  Twin Formations folded to the oldest copy (sound identity fold; removed "Formation x3 + Formation x3" waste).
* Fixed `cf0c43685`: a planned grant with no USEFUL target (its body tapped earlier in the plan by the Tree's exchange or
  Battlement paying) is a clean no-op instead of a paid {G}.
* Confirmed: grants fire (~100 per 100 d3 games), never on Wall of Denial or a sick wall; granted walls deal toughness;
  the {2}{G} +0/+1 pump adds exactly +1 per toughness-dealer; Tree exchange happens (sanity s777008 gi8: exchange T4,
  Tree 16 + Blossoms 4 = exact T5 kill); Shield Sphere cast whenever drawn and useful; Arcades draws on a GSZ-put Tree;
  legend rule keeps the non-sick Arcades; Battlement yields the live defender count.
* Harness (no profile, seeds 880001 d3 b20 x100 / 880501 d5 b40 x60, after both fixes): `[nonconv]` 0, `[fd-diverge]` 0.
  d3 99/100 won, avg 4.74 (pre-fix 4.73: gi15 T5->T6, recovers T5 at d8 b0); d5 60/60, avg 4.5667 (unchanged).

## Regression suite (Stage 4-bis / 5j, 2026-12-01)

* **Cost gate** (`suite_gate.py --cost decks/Walls`, one pooled regression run of walls + hinata, Release):
  walls **8265 ms/game** (worst shape `walls2hg_regression_d5_b20`) vs hinata **7007 ms/game** in the same run =
  **1.18x** (limit 3x) -> PASS. `suite_gate.py --require` passes.
* **Rows** (`cb7be1131`; ENTRY shape copied from Stuffy Doll; no `value_play` block, so the d5 rows are d5 b20):
  smoke d0 1000 / d3 50 b10 / d5 100 b20 / walls2hg d5 25; regression d0 1000 / d3 50 / d5 2x150 / walls2hg d5 75 +
  budget-0 backstop s30071 (d3, d5, 5 games); overnight ENTRY set d0 4x2000 / d3 125 / d5 4x300 / walls2hg d5 4x75 +
  backstop s30151. walls2hg because Tree of Redemption exchanges your life with its toughness (30 team life).
* **Backstop screen**: 16 5-game blocks (30001..30151 step 10) at d3/d5 b0, abandon_units 2e6. The budget-0 tail is
  heavy (24 of 160 games hit the cap); 30071 and 30151 were the cheapest clean blocks (slowest game ~9 s).
* **Walls cost per tier** (pre-fix binary, core-s): smoke 949, regression 2069, overnight 7513.
* **GT status**: regression GT accepted in `cb7be1131` on the PRE-FIX binary (d0 5.8820, d3 4.8400, d5 4.6867 /
  4.6267, walls2hg 5.1200, backstops 4.0000). Smoke and overnight were run but NOT accepted: a Walls play fix
  (the payer tapping a Formation-granted attacker) is landing first. All three tiers are to be re-run and accepted after
  it; the steps are in `logs/walls/suite-handoff.md`.

## Stage 5 verdicts

(not run)
