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
| Assault Formation | 3 | done | A: grant target = `target` (loyalty chooser, full legal set); grant count = `main_phase`; pump = `main_phase` (`teampump=`, human play, main 1, payable by a hand tap) AND `firebreathe` (leftover mana at combat) | `own_creatures_toughness_damage`; `PermAbilityMode::GrantAttackDespiteDefender` (K searched, top-K fold, last in trailing pass); +0/+1 via the combat converter (R1); human-play main-phase pump = `ActivatePump` mode 9 (2026-12-02, below) |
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

* **The three Walls-only payment / attack-hold heuristics of `da44b27c9`** (dork payer = cheapest attack loss, non-G land pays generic first, a mana creature stays home when its mana funds a bigger pump): ON and baked into the accepted GT; checked on the sweep / verification seeds only (no held-out A/B). Agent default: keep ON.
* **Discard bucket policy** (5i proposal below): NOT implemented; the axis is bounded at ~0.003 turns/game.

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
* **GT status**: all three tiers accepted on the FIXED binary (`da44b27c9`) in `ffc363a9b`
  (`regression.sh --smoke --regression --overnight --accept --deck=walls,walls2hg`; the diff touches only walls keys;
  `check_gt_logs.py` 0 stale). smoke d0 5.7750 / d3 4.7200 / d5 4.6000 / 2hg 5.1600; regression d0 5.7990 / d3 4.8200 /
  d5 4.6867, 4.6267 / 2hg 5.1067, backstops 4.0000; overnight d0 5.8205 5.7765 5.7285 5.7650 / d3 4.6960 /
  d5 4.6367 4.6233 4.6533 4.7033 / 2hg 5.0533 5.0667 5.2133 5.0933, backstop 4.4000. (The earlier pre-fix regression
  accept in `cb7be1131` is superseded.)

## Stage 5 verdicts

Stage 5 verification agent, 2026-12-02 (binary of `da44b27c9` = HEAD:src `87b4f3ce0`; scratch `build/scratch/walls/s5/`).

### 5c2 — horizon-honest tie-break (`GradesNoWinLeaf`, default ON)

`scripts/leaf_tiebreak_check.py decks/Walls/Walls.cod` at PLAY settings (`[play] depth=5 budget=20ms source=default
provider=Walls`), both arms in one pooled batch (PGO binary, byte-identical to Release).
* Run 1 (12 blocks x 1000, seeds 1000000+): 12,000 paired games, **11 changed (0.092%)**, net **-9 turns** (worse 2,
  better 9); halves -4 / -5. Verdict NO SIGN AT THIS SAMPLE (below the 20-change floor); suggested `--blocks 24`.
* Run 2 (`--blocks 24`, seeds 3400000+, PGO of src `87b4f3ce0`): 24,000 paired games, **20 changed (0.083%)**, net **-7 turns** (worse 7, better 13); halves -1 / -6, same sign. **VERDICT: KEEP THE DEFAULT (ON)** -- the tie-break lowers Walls' average; tiny binding rate, so the stakes are small either way. Nothing for the USER (default-ON lever, measured helpful).

### 5h — play-viewer decision surface

`scripts/audit_viewer_decisions.py decks/Walls/Walls.cod decks/Walls/Walls.profile.json` (40 driven games, seed 9001):
expected types `firebreathe, land_entry, legend_keep, target, tutor_etb` -- **all surfaced; 5h PASS**. No HARD MISS, no
SELF-GUARD failure, no DRIVER failure, **no UNVERIFIED card** (so no `--verify-card` run was owed).
Oracle-text advisories (2), triaged:
* *Boseiju, Who Endures* -- "Destroy target artifact, enchantment, or nonbasic land": the channel ability, a
  USER-approved goldfish deferral (2026-10-05): no legal target ever exists, so it cannot be activated. Disclosed (6a).
* *Assault Formation* -- "{G}: Target creature with defender can attack": MODELLED (`defender_attack_grant_cost`); the
  `target` decision is the grant's target and it surfaced in the sweep (full legal set in human play). Regex match on
  a modelled clause; nothing owed.

### Fetch-hold review (Stage 1 `fetch_hold_review`: Windswept Heath x4, Flooded Strand x2)

**Correction to the brief's premise:** WallsProvider does NOT keep the battlefield hold. It derives from DeckProvider,
which inherits the ROOT default `DecisionProvider::ConsiderFetchHold = false` (USER 2026-11-14: *"We shouldn't fetch
hold for the decks. Only very specific decks care about the hold."*). So autonomously a Heath / Strand **cracks on
play**, searching ONE target (`OnPlayFetchWidth` = 1, the `FETCH_RANK_PIPS` order); the hold is kept only at life <= 3
(`FetchResolvesOnPlay`). Human play offers every target AND an explicit hold (`HumanFetchHoldVariant`), and
`MTG_UNPRUNE=fetch` offers the hold beside every crack-on-play target -- the skill's "human play and the unpruned audit
must still offer it" holds with no Walls code. How other decks decline it: SpiritsProvider and SeaCreatures override
`ConsiderFetchHold` false under `MTG_SPIRITS_NO_FETCH_HOLD` (default ON); AntiLifegain / FiveColour hard-wire false;
Mill / Morph opt IN. Walls simply inherits the decline.

States that could earn the hold here (none needs the fetched land's mana this turn, which crack-on-play gives):
1. **Tree of Redemption exchange turn.** The exchange makes the Tree's toughness your LIFE. A fetch cracked on play
   pays its 1 life (and a fetched shock's 2, if untapped) BEFORE the exchange -> the Tree is 1 (3) smaller for every
   later swing. Holding the fetch and cracking it after the exchange would keep that life on the Tree. Needs: the Tree
   unsick (1 copy + 4 GSZ), the fetch as that turn's land drop, and no need for its mana before combat.
2. **Jaddi Offshoot (landfall lifegain 1).** Cracking after Jaddi is cast the same turn turns one landfall into +1
   life -- which matters ONLY through a later Tree exchange (+1 Tree toughness).
3. **Shuffle timing.** GSZ shuffles; nothing in the list reads or sets the library top, so a deferred shuffle has value
   only to a CLAIRVOYANT search (it knows the order) -- the USER's clairvoyance exception, not a reason to branch.
4. **Information from a later draw** (Omens / Blossoms / Arcades draws before choosing the colour): real for a human,
   worth nothing to the clairvoyant search, which already knows the draw when it picks the target.
5. **Next land drop:** a held fetch is still one land on the battlefield; it adds nothing a crack-on-play does not.

Measurement (no code change; `MTG_UNPRUNE=fetch` is process-wide, so it ran as a SECOND process CONCURRENTLY with the
shed batch below -- one heavy slot, no wave barrier): the unpruned arm offers the hold AND every crack-on-play target,
so it is an UPPER bound on what the fetch-timing/target pruning costs Walls. Same seeds/cells as the shed batch's base
arm (4410001 / 4510001 x 150, d3 b10 and d5 b20):

| cell | base avg | unpruned-fetch avg | delta | worse / better | unwon | units vs base |
|---|---|---|---|---|---|---|
| d3 b10 (300) | 4.6200 | 4.6133 | **-0.0067** | 8 / 7 | 1 -> 0 | **2.4x** (41.0M vs 17.2M) |
| d5 b20 (300) | 4.6133 | 4.6200 | **+0.0067** | 10 / 5 | 1 -> 0 | **2.1x** (57.3M vs 27.7M) |

Pooled: net 0 turns over 600 paired games, 30 games moved in both directions -- noise from a 2.1-2.4x wider search
under the same budget, no sign.

**The one unwon game, s4510001 gi40 (unwon -> T5 in the unpruned arm), replayed single-game at d3 b10 (`build/scratch/walls/s5/rep/`):** base plays Windswept Heath T2 and cracks it on play (shuffle); the unpruned arm plays Boseiju T1 / Thicket T2 / Heath T3, HOLDS it, cracks it T5. Base then draws no Assault Formation, Arcades or GSZ (12 enablers) through T8, so no wall can ever attack -- the game is unwinnable; the unpruned arm, never having shuffled before T5, draws Formation off the original library order and kills T5 (21 damage). So the swing is SHUFFLE TIMING read by a clairvoyant search (state 3 above), not a real value of holding the fetch. Side note: with no enabler reachable, base passes T4-T8 without casting Tree / Shield Sphere -- a horizon tie (the bodies are worth 0 until an enabler arrives, and none does within max_turns), harmless here.
**Verdict: the hold does not earn its branch for Walls; the inherited decline (crack on play, root default) stands.**
No lever was added. Nothing for the USER to decide unless they want the narrow Tree-exchange state examined further.

### 5i — discard: BOUND first

`MTG_SHED_WORST=1` (the rollout cleanup sheds the WORST-ranked card) paired against default, ONE pooled batch
(`build/scratch/walls/s5/ab/shed.json`: 2 arms x 2 cells x 2 seed blocks x 150, `ignore_play_profile`):

| cell | base | SHED_WORST | delta | worse / better | digests |
|---|---|---|---|---|---|
| d3 b10 (300) | 4.6200 | 4.6233 | +0.0033 | 1 / 0 | s4410001 identical |
| d5 b20 (300) | 4.6133 | 4.6167 | +0.0033 | 1 / 0 | s4410001 identical |

No ranking can be worth more than best-vs-worst, so the whole cleanup-discard axis is bounded at **~0.003 turns/game
(one game in 300 per cell)**; the stage-4b evidence pass saw 1 real cleanup shed in 400 games. **The axis is worthless
for this deck** -- the bucket policy below is doctrine, not a measurable gain, and its validation bar is
non-inferiority.

### 5i — Discard: BUCKET-POLICY PROPOSAL (authored, NOT implemented; awaiting USER approval)

**Current rule (inherited):** `DecisionProvider::CleanupDiscardCandidates` base -- highest-MV non-staged card first.
In Walls that pitches **Arcades (MV 4) and Tree of Redemption (MV 4) first** and keeps a fourth land or a third Birds --
backwards for a deck whose whole damage comes from Arcades / Formation. The stakes are small (bound below), but the
skill requires an authored policy for every deck.

**Proposed buckets** (quota-first; permanent quotas NET OF BOARD; sub-quotas fungible upward inside a parent; return
ONE index through `CleanupDiscardRankingWithOrder` so staged / required-piece protection stays engine-enforced):

1. **Enablers -- one bucket per piece, quota 1 each, net of board** (combo-piece shape).
   * *Assault Formation*: quota 1 while none is on our battlefield; once one is ours, every Formation in hand is DEAD
     (the toughness rule is one static, the grant / pump repeat off the first copy -- the same fact as the sweep-g11
     fold) and sheds FIRST.
   * *Arcades*: quota 1 while none is ours; a second copy (in hand beside a kept one, or with one on board) is a
     legend-rule duplicate -> shed first after a dead Formation.
   * *GSZ as a flexible tutor* is a promotion, not its own bucket: while NO enabler is on board or kept, one GSZ fills
     the empty Arcades slot (it fetches Arcades at X=4). Otherwise GSZ sits in Threats at the value of its best
     reachable target given the mana (X=4 Tree / Arcades, X=2 Battlement / Blossoms), i.e. distance-to-playable = the
     mana it needs, X+1.
2. **Mana -- lands vs dorks**, parent quota = enough sources that board + hand reach 5 mana (Arcades = 4, GSZ for
   Arcades / Tree = 5), at most 2 lands held in hand beyond that early.
   * *Lands*: colour coverage first -- the minimal set that with the board covers G (every sink), W (Omens, Captain,
     Arcades, Denial) and U (Arcades, Denial); then land drops. Among surplus lands shed a basic whose colour is already
     covered before a dual / fetch / triome; a fetchland counts as a source of its fetchable colours.
   * *Dorks*: Birds (any colour, 1 mana) kept while board sources < 4; **Overgrown Battlement is dual-role** --
     counted in Mana while no enabler is on board/kept (it is only a scaled dork then), in Threats otherwise (a 0/4
     toughness attacker AND G x defenders).
3. **Threats -- the catch-all, ordered by the damage the body will assign** (its toughness under an enabler), with
   distance-to-playable inside the bucket:
   Tree of Redemption (13, + the exchange) > Wall of Denial (8; **only under Arcades** -- shroud blocks Formation's
   grant, so with Formation but no Arcades on board/kept it drops to the bottom) > Shield Sphere (6, {0}: always
   castable, never far) > Wall of Omens = Wall of Blossoms (4 + a card) > Overgrown Battlement (4 + mana) > Perimeter
   Captain (4) > Jaddi Offshoot (3; promoted above Captain only while a Tree is on board / kept) > Birds (1).
   Threat floor: keep at least 2 threats before any surplus Mana.

**Shed order** (overflow only, most expendable first): dead Formation (one is ours) -> duplicate Arcades -> surplus
basic land of a covered colour -> surplus other land -> surplus Birds -> lowest Threat by the rank above (Denial-
without-Arcades, Jaddi, Captain ...) -> GSZ beyond the first -> ... -> an enabler last.

**Doubts flagged for the USER:** (a) whether Formation and Arcades should be ONE "enabler" bucket of quota 1 (either
turns the walls on) rather than one each -- I chose one EACH because they stack (Formation pumps and grants; Arcades
attacks free and draws) and the sweep's fastest kills used both; (b) Wall of Denial's demotion without Arcades;
(c) whether GSZ should outrank Tree (it can fetch Tree or Arcades but costs one more mana).

**Validation plan on approval:** `WallsProvider::CleanupDiscardCandidates` behind default-on `MTG_WALLS_BUCKET_DISCARD`
(=0 -> the generic ranking), rule-vs-searched labels (zero regret), then the smoke / regression / overnight accept flow
(non-inferiority).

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

## Viewer: Formation's {2}{G} pump as a main-phase activation (2026-12-02)

USER 2026-12-02: *"I didn't see the option to use assault formations second ability in the viewer, though, that
might be a mistake."* and, on keeping Birds of Paradise home to pay for the pump: *"Okay, then use it before? nothing
in here can only be used in combat to my knowledge."*

**Before:** the +0/+1 existed only as the combat converter (`AIEngine::Firebreathe` -> `ApplyFirebreathing`, leftover
mana after attackers are declared; the human's `firebreathe` prompt appears only when that leftover is > 0). None of the
ten Walls references ever got the prompt, and there was no main-phase activation, so a human could neither pump in
main 1 paying with a chosen source (a hand-tapped Birds, `tap=`, main-phase only) nor use the ability at all when the
prompt did not appear.

**Now (generic, every `team_pump_cost` card whose pump is not already a searched main-phase activation -- Assault
Formation, Lathliss, Ezuri, Fortified Beachhead):** in HUMAN play only (`HumanPlayActive()`), main 1 offers the team
pump as `Action::Kind::ActivatePump` mode 9 (`kHumanTeamPumpMode`, `src/core/SpellEffects.h`): ONE activation per
action, payable (probed on a scratch copy through the real payment), applied as mode 2 so the +P/+T lands in
`temp_power_bonus` / `temp_tough_bonus` until end of turn and reaches `CombatToughnessOf` in combat. Line verb
`teampump=<source>` (`LineSpec::team_pumps`, always its own verb -- `act=Assault Formation` stays the {G} grant), board
picker label `{2}{G}: creatures you control get +0/+1 until end of turn`, `repeatable` (each extra click is its own
segment; the phase re-prompts and re-offers it while mana remains). A hand tap pays first (floating mana is spent before
anything is tapped). A Beachhead's `{T}` is tapped before the mana is paid and untapped if the payment fails. A
non-creature source (Formation, a land) pays WITHOUT `CreatureAbilityPayScope` (no creature-only Courtyard mana). The
combat prompt is unchanged: it reads the live pool, so it still offers pumps from whatever mana is LEFT after main 1 --
nothing is counted twice. Main 2 does not offer it (a P/T pump after combat changes nothing in a goldfish).

**Autonomous play is byte-identical:** mode 9 is never enumerated outside human play (rollouts run under
`HumanPlaySuppress`), and the pay-scope / `{T}` changes are inert for every pre-existing pump source (all creatures).

**Should the SEARCH also own a main-phase pump? Not built -- reasoning for the USER.** In a goldfish the pump's only
readers are combat damage (Formation's toughness) and Tree of Redemption's exchange (pumping first moves +1 into LIFE,
which nothing in this list reads). So a main-1 pump is dominated by the same pump at combat EXCEPT in two cases: (1) the
mana is spent on an attacker -- Birds attacking cannot pay -- which is the attack decision, already owned by
`WallsProvider::ShouldAttackWith` (Birds stays home when its mana buys more +0/+1 than its swing; fixture
`walls_birds_funds_formation_pump.json`); (2) mana FLOATED in main 1 (Overgrown Battlement's GGG paying a single {G}
leaves {G}{G} that empties at the end of the phase, CR 500.4) -- the converter cannot spend it. Case (2) is the one real
completeness hole, and the engine already has the shape for it: the float-funded `MainPhaseTeamPumpCounts` emission
(Ezuri, AccomplishedAlchemist C2b) -- but that branch requires `team_pump_power > 0`, so Formation's +0/+1 is excluded.
The fix would be to admit a toughness-only pump there under `deck_has_toughness_damage` and have `WallsProvider` propose
counts from the float. Not built (out of this change's scope, and it moves autonomous play: needs the usual A/B and GT
accept); the WallsProvider payer avoids floating Battlement mana where Birds / a land can pay, so the hole should be rare.

Tests: `test/unit/test_walls_cards.cpp` ("Walls viewer: ..." cases: both-worlds apply with a hand-tapped Birds, atomic
unaffordable no-op, liveness / `{T}` / pay scope, CheckLine `teampump=` vs `act=`); `test/scenarios/
walls_human_formation_pump_birds_tap.json` (MTG_HUMAN_PLAY, end to end: tap Birds, pump, two grants, lethal T4) and
`walls_human_formation_pump_unaffordable.json`; `test/viewer_linebuild_check.js` (`checkTeamPumpVerb`).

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

## Stage 6a — Encoded heuristics & assumptions disclosure (2026-12-02, compiled from the code at `bf4103cd3`)

Sources read: `WallsProvider` (`src/ai/DecisionProviders.h` class block + `DecisionProviders.cpp` "WallsProvider"
sections), `DecisionProvider.h` defaults it inherits, `FetchResolvesOnPlay` / `NarrowOnPlayFetch`,
`GoldFishRunner::DeckUsesSecondMain`, the Walls cards' `cards.json` oracle brackets. Routing: `SelectDecisionProvider`
returns `g_walls` FIRST on the deck's own `walls` signature (Formation's grant / Arcades' defender-attack static /
Battlement's keyword-scaled mana), above `anti` (fetchlands) and `stompy` (scaled dork).

### 1. Global assumptions in force

| assumption | source | classification | what it costs / why safe |
|---|---|---|---|
| Passive goldfish opponent: never attacks, blocks, casts, gains/prevents life | engine | global | Walls is a defensive deck played as a pure race: Shield Sphere / Perimeter Captain block triggers, Wall of Denial / Arcades flying and every wall's real job (blocking) are worth 0. The win turn measures the **toughness-damage clock only** -- a goldfish number, not this deck's real-game strength. |
| Clairvoyant search over a known library (deterministic shuffle) | engine | global | GSZ's shuffle and the fetch shuffle are "known" to the search; the wall ETB draws / Arcades draws are known in advance. |
| First-main only (no post-combat main) | `DeckUsesSecondMain`: no Walls param is in its whitelist | global | Formation's {2}{G} pump is spent IN combat by the converter, so a main 2 has nothing to add except casting with mana a held dork kept (the `ShouldAttackWith` hold keeps a 0-damage Birds home for exactly that, and there is no main 2 to use it -- it is still correct: an attacking Birds deals 0). |
| Play settings: d5 b20 (suite rows; no `value_play` block, no value leaf, no keep table) | profile / `regression_cases.sh` | global | Mulligans use the DEFAULT rule (`stop_at 4`, `max_lands 5`, `min_lands 1`, `two_drop` curve check) until the mulligan-profile stage; sweep g3 showed one T4 hand the default mulligans away. |
| `GradesNoWinLeaf` ON (inherited default) | `DecisionProvider.h:2054` | global (5c2-measured) | see 5c2 verdict above. |

### 2. Card-modeling simplifications (every bracket note, summarised; full text in `cards.json`)

| card | bracket (summary) | inert? |
|---|---|---|
| Wall of Blossoms / Wall of Omens | ETB draw = `etb_self_draw 1`, forced; defender attacks only under Arcades / Formation's grant, for toughness | fully modelled |
| Wall of Denial | shroud ENFORCED (Formation cannot grant it -> attacks only under Arcades); flying inert | flying inert (no blockers) |
| Shield Sphere | block trigger (-0/-1 counter) NOT modelled -- USER-approved deferral 2026-12-01 | inert: never blocks |
| Perimeter Captain | block lifegain NOT modelled -- USER-approved deferral 2026-12-01 | inert: never blocks (would feed Tree in a real game) |
| Assault Formation | all three clauses modelled; grant COUNT searched, targets = top K by combat damage (sound dominance fold vs the passive goldfish); pump spent from leftover mana by the combat converter (autonomous) -- a HUMAN may also activate it in main 1 (`teampump=`, mode 9); the +0/+1 on non-attackers never read | the pump-in-combat is the standing attack/payment exemption (see 3) |
| Arcades | enter-draw filtered on Defender (cast or put); toughness static + defenders-can-attack; legend rule; flying inert | flying inert |
| Overgrown Battlement | {G} x live defender count (tapped / sick included); tap-for-mana vs attack mutually exclusive | fully modelled |
| Tree of Redemption | exchange SEARCHED (single emission, not while sick); base toughness written at layer 7b; only the pure identity no-op is folded | fully modelled |
| Jaddi Offshoot | `landfall_lifegain 1`, a fetch + its fetched land are two events | fully modelled |
| Green Sun's Zenith | Chord branch: one variant per (distinct green library creature, X = its MV); X > MV folded (dominated); self-shuffle modelled; fail-to-find offered autonomously only when a provider says the cast is a payoff (never here), to a human at every X | the bracket's "In this list: Dina / Tamanoa" sentence describes ANOTHER deck (stale cross-reference, harmless). Walls targets: Birds / Jaddi X=1, Blossoms / Battlement X=2, Tree / Arcades X=4. |
| Boseiju, Who Endures | channel NOT modelled -- no legal target (opponent has no artifact/enchantment/nonbasic land); USER-approved deferral 2026-10-05 | inert (Arcades would discount it; still no target) |
| Windswept Heath / Flooded Strand | real battlefield fetchlands; instant-speed crack collapsed to our main-phase slots; Strand's bracket mentions the Spirits list | see 3 (hold declined) |
| Spara's Headquarters | triome shape (enters tapped, cycling {3}) | fully modelled |

### 3. WallsProvider hooks (every override) + inherited generic narrowing that shapes Walls

| hook | what it decides | classification | what it could cost |
|---|---|---|---|
| `ActivationOrderRank` | Formation's {G} grant runs LAST in the trailing pass | ORDER (premise of the grant's dominance fold) | nothing: an order among activations of one plan; the fold needs every {T}/payment done first |
| `OrderDefenderAttackGrantTargets` | grant targets ordered most damage, no own {T}, m_number (= the base) | ORDER only | nothing (the K count is searched, the targets are the top-K useful ones -- a sound fold vs a passive opponent) |
| `ComboCardValue` | greedy value of walls / Formation / Arcades in the d0 runner and beyond-horizon playout (EvalCard prices printed power, so every wall would be 0) | playout heuristic (permitted greedy site only) | the playout's ranking: shapes rollout VALUES, never removes a searched line. A second Formation is worth 0 once one is ours. |
| `ManaSourceRank` | all mana creatures share one rank (F+1; a plan casting the scaler's food keeps it F+2); within a plain-land tier a land that cannot make {G} pays first | payment heuristic (standing exemption) | order only; the complete backtracker remains the fallback. Could mis-order if a list adds a non-green repeatable sink. |
| `ManaSourceHoldValue` | pre-combat: spend the cheapest-attack-loss subset of dorks that covers the bill net of lands | payment heuristic (standing exemption) | heuristic subset (no lookahead beyond `LineDemandAfterPayment`); fixed g4 T5 / g15 T8 |
| `ShouldAttackWith` | a mana creature stays home when its swing deals 0, or when holding it funds extra +0/+1 team pumps worth more than its swing (closed-form h-maximiser) | attack heuristic (standing exemption) | **also decides it in HUMAN play** -- the viewer does not ask whether Birds / a granted Battlement attacks (no `MayDeclineAttack` creature here). A misjudged hold costs its swing (1 for Birds, 4-5 for Battlement). |
| `PlanListFilterLive` / `PlanListAdmit` | a plan casting a SECOND Assault Formation (one ours, or two in one plan) is removed when hand <= 6 | PRUNE -- sound dominance fold (the plan minus the cast is in the list) | nothing while nothing counts enchantments / casts; a list that adds such a payoff must drop it. Never in human play. |
| `Certificate` | NotAssessed | -- | no winless-turn certificate |
| inherited: `ConsiderFetchHold` = false (root default, USER 2026-11-14) | Heath / Strand CRACK ON PLAY autonomously (hold only at life <= 3) | PRUNE (USER-ruled default) | the hold lines (see fetch_hold_review); human play and `MTG_UNPRUNE=fetch` keep the hold |
| inherited: `OnPlayFetchWidth` = 1 | the land-drop crack searches ONE target (top of the `FETCH_RANK_PIPS` order) | PRUNE (measured, agent default pending the USER's ruling since 2026-11-14) | a second target (e.g. Breeding Pool vs Temple Garden for a U pip next turn); the search is clairvoyant, so the alternatives are mostly clairvoyance |
| inherited: cleanup discard = max-MV first | `CleanupDiscardCandidates` base rule | heuristic | ranks Arcades / Tree (MV 4) FIRST to pitch -- backwards for this deck; see the 5i proposal (1 real cleanup shed in 400 games, so the stakes are tiny) |
| inherited: combat converter `ApplyFirebreathing` | spends leftover mana on Formation's {2}{G} pump in combat | attack/payment exemption | pump amount is asked in human play (`firebreathe`) |

### 4. Play-viewer auto-resolved decisions

From the 5h audit (40 driven games, seed 9001): every Walls decision a human makes surfaces (`firebreathe` = Formation's {2}{G} pump amount, `land_entry`, `legend_keep` = Arcades' legend rule, `target` = Formation's grant target over the full legal set, `tutor_etb` = GSZ). **Auto-resolved for the human: only whether Birds of Paradise / a Formation-granted Overgrown Battlement attacks** -- `WallsProvider::ShouldAttackWith` decides it (no `MayDeclineAttack` creature in the list), see the hook table above. Mana payment is the standing auto-payer.
