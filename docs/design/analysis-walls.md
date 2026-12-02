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

## Claude-play sweep findings (2026-12-01/02, fix agent)

Sweep: 16 games, `logs/walls/sweep-results.jsonl` (seed 950000+gi, profile attached, AI benchmark d5 b200). Fix commit
`da44b27c9` (all changes are `WallsProvider` overrides, so no other deck can move). Repros were re-mapped onto the
fixed binary by plan CONTENT (`build/scratch/walls/fix/remap.py`), since plan indices shift once play changes.

1. **BUG, FIXED -- the payer spent a Formation attacker (g4 T5, g15 T8).** Root cause: the generic creature band
   ranks a SCALED dork first on an attack turn (`GenericProvider::ManaSourceRank`: F=64 for the scaler, F+1 for a
   flat dork -- "one big body pays what N flat bodies would"), so a {G} grant took Overgrown Battlement (a granted or
   grantable 4-damage attacker under Formation) over Birds (1 damage). The hold value never ran: the two had
   different ranks. The autonomous K-block grant payment (`PayRepeatActivation` -> `TapForCostDirect`) reads the same
   rank, so it made the same choice whenever a block reached the creature band; in the autonomous world Battlement's
   GGG usually funds the +0/+1 pump instead, which is why the verify pass saw no lost kill. Fix:
   `WallsProvider::ManaSourceRank` puts every band dork at F+1 (a plan casting the scaler's food keeps F+2) and
   `ManaSourceHoldValue` orders them pre-combat by attack loss, spending the cheapest-loss subset of the band that
   covers the bill net of untapped lands (so "Battlement pays GGG" still wins when Birds cannot cover it). And a
   green-preserving land rule: within a plain-land tier a land that cannot make {G} pays first (Plains 9 before
   Forest 10; g15's Formation generic took a Forest and the fifth grant had no green land left). Replays: g4 T5
   Birds pays the third grant, Wall of Blossoms + Omens + Battlement attack for **12 = lethal, T5** (was 9, T6);
   g15 T8 Plains pays the generic, **27 damage, T8 kill** (was 19, T9). Unit tests in `test_walls_cards.cpp`.
2. **NOT A TAP LEAK -- a 0-damage combat attack (g4 T2).** No payment ran (`MTG_TAPDBG`: no Birds tap). Birds (0/1, no
   Formation yet) was declared by the attack-everything default and tapped by combat; a 0-damage attack writes no
   combat event, so it looked like a leak. Fixed anyway as a heuristic: `WallsProvider::ShouldAttackWith` keeps a mana
   creature home when its swing deals 0 (no non-power value), so it keeps its mana for main 2.
3. **g3 (human T4 vs search T5): a MULLIGAN difference, not search.** The 7-card hand the human kept (GSZ x2,
   Arcades, Formation, Battlement, Shield Sphere, Boseiju; on the draw) is mulliganed by the AI (`ai_choice 0`; Walls
   has no keep table yet -- the default mulligan rule). Autonomous: T5 at d5 b200 AND at d8 b0 (both mulligan to 6),
   before and after the fix. From the KEPT hand (`--choices 1 --choices-then-auto`): **T4 at d5 b200 and at d8 b0**,
   before and after. Neither budget starvation nor a search hole; it belongs to the mulligan-profile stage.
4. **Unpayable plan offered (g7 T3): LABELLED, not a bug.** "land=Plains; cast: Arcades, Wall of Blossoms" counts
   Battlement's growth from the Blossoms (the enumeration's flat ceiling: 6 mana), but no order pays it (Arcades needs
   {W}{U} from Plains / Spara's HQ, Blossoms needs Forest + one of them, Battlement yields 2 before Blossoms and 3
   only after). The menu ALREADY says so: `declared_order_payability: known_drops`, `drops: ["Wall of Blossoms"]`
   (human drop probe), and the viewer renders it with the red drop warning. The house rule is to keep and label such
   plans (deleting them was measured wrong twice: `g_order_drop_label`). The search's valuation applies the plan, so
   the dropped cast is never credited (fd-diverge 0 below). The player overlooked the label.
5. **Birds swung instead of funding the +0/+1 pump (g1 T4): FIXED.** The attack declaration (a standing greedy
   exemption) declared Birds, so the converter (`ApplyFirebreathing`) had 2 lands for a 3-mana pump. Fix in the
   provider's attack heuristic (`WallsProvider::ShouldAttackWith`): with L untapped non-attacking mana and the
   attack-capable dorks D (loss l, yield y), hold the h cheapest dorks that maximise
   `-sum l + floor((L + sum y)/3) x (other toughness attackers + |D| - h)`. g1 T4 now **10** (Blossoms 5 + Battlement 5)
   instead of 9. Scenario `test/scenarios/walls_birds_funds_formation_pump.json` (FAILS on the old binary: 9 of 10).
6. **Viewer plan cap: the HUMAN viewer hides nothing.** `MTG_PLAY_PLANS_CAP` (200) only caps the emitted menu
   (`plans_hidden` says so); the viewer assembles lines by clicking and validates them engine-side against the FULL
   list (`--validate-line` / CheckLine), the grant COUNT is one `act=` per click with the phase re-prompting
   (DECISIONS.md row), and GSZ's X / target is the human's own pick. Claude-play agents can pass
   `MTG_PLAY_PLANS_CAP=0` to see every plan. Nothing to fix.
7. **Second Assault Formation (g11 T4): WASTED, FIXED.** Formation's toughness rule is one static and its grant / pump
   repeat off the first copy, so a second copy does nothing. It was cast because `ComboCardValue` priced it like the
   first (plan value summed two full gains). Now a Formation is worth 0 while one is ours, and `PlanListAdmit` folds a
   plan that casts a redundant copy (sound dominance, live only with <= 6 cards in hand so a cleanup discard can't be
   the reason to cast it; never in human play). g11 replay: no double Formation, still T5.

**Validation (binary of `da44b27c9`):** `scripts/unit_par.sh` 4419/4419 PASS; Walls unit cases 12/12 (229 asserts);
both `walls_*` scenarios PASS (681/681 in smoke's sanity gate). Harness, no profile, same seeds as the verify pass
(scratch `build/scratch/walls/fix/h/`, per-game vs `build/scratch/walls/verify/*3`):
* d3 b20 x100 (s880001): 99/100, avg **4.7300** (was 4.7400) -- 1 faster (s880091 T5->T4), 0 slower;
  `MTG_FLAG_NONCONV=1` `[nonconv]` 0; `MTG_FD_ORACLE=1` `fd-diverge` 0 (same per-game result).
* d5 b40 x60 (s880501): 60/60, avg **4.5500** (was 4.5667) -- 1 faster (s880511 T5->T4), 0 slower; `[nonconv]` 0,
  `fd-diverge` 0.
* Smoke (`regression.sh --smoke`, not accepted): 263 configs unchanged, searched and d0 **play-changed=0**; the 4 Walls
  keys are NEW (walls d0 5.7750, d3 4.7200, d5 4.6000, walls2hg d5 5.1600). The Walls REGRESSION GT accepted in
  `cb7be1131` was taken on the pre-fix binary and is now stale for the walls keys -- re-run and accept with the
  other tiers (`logs/walls/suite-handoff.md`).
* Information: the human viewer does not ASK whether Birds attacks (Walls has no `MayDeclineAttack` creature); the
  attack-vs-pump hold above decides it in human play too, and the firebreathe (pump amount) prompt still asks.

## Claude-play sweep
- commit: `3b90de64b`+wip/walls at `43d9eb0b8` (sweep played on the binary with the Formation K / twin-fold fixes; the
  payer/attack-hold fixes in `da44b27c9` came from its findings)
- seeds: 950000 games: 16 (gi 0-15, `--seed 950000+gi --game-index gi`, AI benchmark d5 b200), Sonnet player agents
- flags: 0 unresolved
- Results: 9 ties, 6 Claude slower (own play / GSZ shuffle / mulligan path), 1 Claude faster (g3: the AI mulligans the
  hand the player kept; from that hand the search also wins T4 -- a keep-table matter, see findings above).
- Real defect found and fixed: g4 + g15, the payer tapped a Formation-granted Overgrown Battlement for a later grant
  while Birds sat untapped (`da44b27c9`). g1 Birds attack-vs-pump fixed in the same commit; g11 redundant second
  Formation fixed. Note-level, dismissed with reason: grant target list includes summoning-sick / already-granted
  defenders (legal, full-legal-set human-play rule); g7 unpayable plan is already labelled `known_drops`; plan-list
  cap is claude-play menu only (viewer builds lines by click). Per-game records: `logs/walls/sweep-results.jsonl`.
