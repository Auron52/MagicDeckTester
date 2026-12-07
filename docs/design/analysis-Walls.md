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

* **The three Walls-only payment / attack-hold heuristics of `da44b27c9`** (dork payer = cheapest attack loss, non-G land pays generic first, a mana creature stays home when its mana funds a bigger pump): ON, **unconditional** -- the A/B lever `MTG_WALLS_SWEEP_RULES` was DELETED 2026-12-02 after the held-out A/B (ON faster by 0.0067 d5, se 0.0019; 0.0220 2HG, se 0.0046; every ON-slower game recovers at d8 b0; see "Held-out A/B of the three sweep play rules"). Default play is byte-identical to the lever's ON arm; its =0 unit case went with it.
* **Discard bucket policy**: BUILT to the USER's 2026-12-02 ruling (`MTG_WALLS_BUCKET_DISCARD`, default ON; see "5i — Discard: USER ruling ... and the BUILT policy"); non-inferior on 4000 held-out games. Open for the USER: the 3-defender floor, the three interpretation notes, and that the "prune" is decided by index 0 under the shipped `MTG_DISCARD_NODE` + width 1.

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

**s6217031 gi30 (seed 6217001 block, gi30): the skipped T2 land drop, root-caused 2026-12-02** (single-game replays
with `MTG_FD_TRACE=1`, `build/scratch/walls/gsz/t3/`). Hand T2: Captain, Omens x2, Blossoms, Heath x2, Sphere, Jaddi;
Razorverge in play. At d5 b20 the T2 root reached **searched_depth=1** (31,080 units against an 18,000-unit decision
budget) and the line it committed was `pre:<pass>{land=<none>}` at an estimated **win T7** -- the horizon playout gave
"pass" and "Heath -> Breeding Pool + Omens" the same T7, and the tie fell to the pass. Real result T7. The same game at
**d5 b0 (unlimited, same depth)** plays Heath + Omens on T2 and wins **T6**, as does d8 b0. So it is **budget pricing**:
the line is findable at depth 5 the moment the budget allows a second searched turn; not a search hole (completeness
holds), and not the fetch's shuffle (the d5 b0 line cracks the same Heath). The "do nothing" root is offered as it must
be; what loses is a one-turn-deep estimate tie. No fix made: the general remedy is the budget/depth setting or a
development-preferring tie-break among equal in-horizon win estimates, an engine-wide change outside this deck.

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

### 5i — Discard: USER ruling (2026-12-02) and the BUILT policy

**USER ruling on the proposal, verbatim (2026-12-02):** *"4 mana is enough most of the time, so we should make this
specific to when we have enough. Also, we should not keep 4-5 mana and not have enough walls. I guess you said keep at
least 2 threats and maybe that is enough, but perhaps not. Shield Sphere is great and I would basically never discard
it because of the pure speed. Which threats are discarded should depend on how much mana we have out next turn,
because Tree for example is not good unless you happen to have 4 spare mana for it. Omens and Blossoms are also very
good because of the card draw. GSZ is quite good. It should be kept in most hands as it can get mana, Arcades and
other threats when you need them. We should prune it, by the way."* -- *"GSZ is also amazing with Battlements as you
don't even need the colours for it."* -- *"So Arcades can be played, for example, without white or blue."* Doubts (a)
one enabler bucket each and (b) Wall of Denial demoted without Arcades: no objection, kept as proposed; (c) GSZ vs
Tree: superseded by the GSZ ruling.

**Built** (`WallsProvider::CleanupDiscardCandidates` / `CleanupDiscardShedOrder` / `CleanupDiscardShedStable`, behind
`MTG_WALLS_BUCKET_DISCARD`, default ON, =0 -> the generic max-MV ranking; a heurarm job flag). Keep order, most kept
first (the shed order is its reverse, protected cards last):
* **Protected** -- every Shield Sphere and the FIRST GSZ: never a discard candidate unless every card in hand is
  protected (then GSZ before Sphere).
* **Enablers** -- one Formation while none is ours, one Arcades while none is ours.
* **Threat floor = 3 defenders** (battlefield defenders + Spheres in hand + kept walls), kept before mana. Why 3, not
  2: three toughness-4 walls (12) plus the +0/+1 pump is the smallest attacking shape of the sweep's on-curve kills
  (g4 T5: Blossoms + Omens + Battlement = 12, lethal); two walls (8) cannot threaten a T5 kill however much mana backs
  them -- the USER's "we should not keep 4-5 mana and not have enough walls".
* **Colour coverage** -- the fewest hand lands that add a colour the kept spells need and no board source makes: {G}
  always; {W} Omens / Captain / Denial; {U} Denial; {W}{U} for an Arcades in hand **unless a GSZ is in hand** (it puts
  Arcades on {G} + 4).
* **Mana to the target of 4** -- next turn's mana = our mana permanents (land 1, Birds 1, Battlement at its defender
  count) + one per kept hand mana card (a land is the drop). Lands first (more of W/U/G, then untapped), dorks by
  yield. Battlement is mana only while no enabler is ours / kept (and no GSZ can fetch Arcades), else a threat wall.
* **Threats**, by castability NEXT turn first: mana value <= next turn's mana (board + one land drop) minus the cheapest
  kept enabler's cost when none is ours, colours from the board or a hand land. Then value: Omens = Blossoms (card
  draw) > Tree (13) > Denial (8; last without Arcades) > Battlement > Jaddi (only with a Tree ours / in hand) > Captain
  > Jaddi. A second GSZ is a threat at its best reachable target ({G} + X generic, X = next turn's mana - 1 >= 2; the
  best green creature left in the library, Arcades while none is ours / kept), less one.
* **Surplus mana** above the target sheds first of all live cards (lands, a covered basic first, then dorks), after a
  **duplicate Arcades** and a **dead Formation** (one ours or kept).

**The prune (USER: "We should prune it"):** the candidate set is the first **three distinct names** of the
unprotected shed order (the generic rule returned the whole hand). Three: the policy's least certain boundary (surplus
mana vs. the weakest threat; the floor the USER doubted) sits in that window in a typical 8-card hand; the cards the
policy is sure about (enablers, floor, Sphere, first GSZ) are excluded. Distinct names because copies are the same
branch. **What actually searches it today: nothing beyond index 0** -- found while root-causing the A/B below: the
executor's out-of-band trial pass (`AIEngine::ChooseDiscard`) is retired by `MTG_DISCARD_NODE` (default ON since
2026-08-06), and the in-search axis (`Plan::discard_choice`) needs `CleanupDiscardSearchWidth() > 1` (kept at 1 as
briefed). So under the shipped settings the policy's own first shed decides, as for every other deck; the
`DecisionProvider.h` hook comment ("the executor ... trials exactly the returned indices") predates `MTG_DISCARD_NODE`
and is stale. `CleanupDiscardShedOrder` is the full order (multi-card sheds); not prefix-stable (next turn's mana reads
the hand), so a multi-card shed re-asks per card. Unit cases in `test/unit/test_walls_cards.cpp` (GSZ / Sphere
protected, second GSZ a threat, uncastable Tree first vs. castable at 4 spare, surplus lands then Birds above the
target, the drop kept below it, the 3-defender floor before mana, dead Formation / duplicate Arcades first, GSZ removes
Arcades' W/U coverage demand, =0 hatch == generic).

**Interpretation notes (agent; flag if wrong):** a colour-coverage land is kept even above the mana target (a fifth
land that is the only {U} for a hand Wall of Denial is not "surplus"); a surplus land sheds before a surplus Birds
(5i proposal order: the land's only use is mana we already have; Birds is also a body); a GSZ's cost is NOT reserved
as the enabler's when it is the only route (it can fetch a wall instead). **-> Answered by the USER, ruling 2 below.**

**Held-out A/B (2026-12-02, ONE pooled batch with the Task-A arms below; non-inferiority bar).** Seeds 6200001+ (d5)
/ 6700001+ (2HG), blocks of 50, arms innermost, play setting (profile, b20); `build/scratch/walls/abx/` (`gen.py`,
`cmp.py`, `main.err`). Arms paired per game: base (both levers ON) vs `bucket0` (`MTG_WALLS_BUCKET_DISCARD=0`).

| cell | n | base (policy ON) | policy OFF | delta OFF-ON (se) | policy ON slower / faster |
|---|---|---|---|---|---|
| walls d5 b20 | 3000 | 4.6797 | 4.6790 | -0.0007 (0.0005) | 2 / 0 |
| walls2hg d5 b20 | 1000 | 5.0950 | 5.0950 | 0 | 0 / 0 |

Reach (`MTG_SHED_STATS`, 600 games d5, policy ON): **5 real cleanup sheds** (all in one game stuck on two Plains),
74,127 rollout sheds, and the policy's first shed differs from the generic max-MV pick in **89.5%** of them -- so it
reshapes the rollout VALUES the search reads, and moves a real game ~1 in 1,500. Both slower games recover at
`--depth 8 --budget-ms 0` (batch `d8all`):
* **s6217001 gi30 (T6 -> T7).** At d5 b20 both arms skip the T2 land drop (two Windswept Heath held: playing one
  cracks and shuffles a library the clairvoyant search has read as good -- a fetch/clairvoyance artifact, not the
  policy; at d8 b0 the Heath is played T2) and reach T2 cleanup with 8 cards. The policy sheds Jaddi Offshoot (beyond
  the floor; Omens / Blossoms rank first), the generic sheds a Wall of Omens (max MV). The next fetch cracks differ,
  so the draws differ. d8 b0 with the policy ON: **T6** (recovers).
* **s6255001 gi12 (T4 -> T5).** No real discard: the policy changes the ROLLOUT sheds, so T2's near-tie between
  "Omens + Sphere" and "Sphere + Battlement" flips; Omens' draw advances the library. d8 b0 policy ON: **T4**.

**Smoke (`433a84e5c` source, `regression.sh --smoke`, NOT accepted):** 265 configs unchanged; only Walls keys move,
both at the same score: `walls_smoke_d0_s1001` 5.7750 (digest 95a4bc3a -> 9cbd1235; d0 play-changed 5, slower 0) and
`walls2hg_smoke_d5_s1001` 5.1600 (digest 45d01ae2 -> a1e75f39; gi2 T6 both: Perimeter Captain cast T5 instead of T2,
same kept hand and draws). walls d3 / d5 smoke unchanged. Searched slower 0 / faster 0. To accept with the next
landing (the parent's call).

Verdict: non-inferior (2 slower in 4,000 paired games, both recovered at d8 b0; the 5i bound already capped the axis
at ~0.003 turns/game). The 5i doubts and the agent interpretation notes above are the USER's to confirm.


### 5i — Discard: USER ruling 2 (2026-12-02) on the interpretation notes, and the Birds castability fix

USER (verbatim), answering the notes above (1 = the 3-defender floor / colour-coverage keep, 2 = surplus land before
surplus Birds, the GSZ cost note): *"1. That sounds fine to me. 2. A spare land should be discarded before a spare
birds unless we have no other lands in hand (land drops are usually better than acceleration creatures in that
situation because we get the mana right away) or the colours for the land are important. (connecting in with your
first point) The policy should not set aside mana for GSZ early when it is multiple turns out, but should later when we
have free space in hand."*

BUILT (`WallsBuildShedPlan`, under the same `MTG_WALLS_BUCKET_DISCARD` lever):
* **Floor + coverage keep: confirmed** as built (no change).
* **Last land kept over a surplus Birds:** a surplus land still sheds before a surplus dork, except when NO land is kept
  for coverage or the target -- then the best surplus land (the first in the land sort) is kept ahead of the surplus
  dorks; further surplus lands still shed first. The colour clause is the coverage keep.
* **GSZ's cost set aside only when close and with room:** with no enabler ours or kept and the first GSZ the only route
  to Arcades (one in the library), its cost ({G} + X = 5) becomes the enabler reserve AND the mana target (5 instead of
  4) only when next turn's mana (board + the land drop) is within one source of it (>= 4) and board + hand defenders
  reach the 3-defender floor ("free space in hand", connected to point 1). Earlier: target 4, threats judged without it.
* **Birds castability (fix, noted by the previous agent):** a dork in hand counts toward the mana target only if it can
  be CAST next turn (its pips from the board or a hand land -- Birds and Battlement both need {G} -- and its mana value
  within next turn's mana). One that cannot is not mana: it counts nothing and sheds before the surplus mana.
* Unit cases (`test/unit/test_walls_cards.cpp`): Birds with no {G} anywhere sheds first / a green land makes it mana
  again; the last land kept over Birds / a second land still sheds first; GSZ reserve when close with room, not without
  room, not when multiple turns out; two older expectations updated to the ruling (surplus Plains -> Birds -> Forest;
  Forest -> Birds -> Fountain).

## Mulligan generation prep (2026-12-02) -- bucket proposal AWAITING USER

Nothing installed: no `Walls.buckets.json`, no `expected_buckets`, no `mull_gen_*` written (all USER-gated or
written by `mullgen.sh run` itself). Scratch: `logs/walls-mull/`.

* **Discovery** (play settings d5 b20, 400 probes, threshold 0.01, equiv_seed 20260701): 22 names -> **K=21**; only
  the fetch class (Windswept Heath + Flooded Strand) merges. Nearest-neighbour distances: Temple Garden ~
  Razorverge Thicket 0.0275; Forest ~ Temple Garden 0.030; Breeding Pool ~ Temple Garden 0.035; Plains ~ Hallowed
  Fountain 0.035; Wall of Omens ~ Wall of Blossoms 0.040; Boseiju ~ Forest 0.0475; Formation ~ Arcades 0.1125;
  Jaddi ~ Captain 0.115.
* **Generation setting** (`mullgen_finalize.py --skip-k`, measure only): PICK **d1 b1** -- rho 0.989, fidelity
  1.000 vs the d5 b20 reference, 9,873 units/rollout = 0.27x play. Timed: 4,608 d1 b1 rollouts in 86 s wall /
  2,032 core-s (0.44 core-s per rollout, ~60 rollouts/s on 32 cores).
* **Size per tier** (cells = compositions of 1..7 cards, both play/draw; hours = rough: floor ~3.7 rollouts per
  cell, fast ~5.5x floor, the ratio the scout projections of past decks show; the run's own floor-pass
  `GEN-TIME PROJECTION` is authoritative):

| tier | merges | K | cells | fast (rough) |
|---|---|---|---|---|
| 0 | none (discovered) | 21 | 1,643,992 | ~155 h (6.5 d) |
| 1 | {Temple Garden, Razorverge Thicket}, {Forest, Boseiju} | 19 | 895,840 | ~84 h (3.5 d) |
| 2 | tier 1 + {Wall of Omens, Wall of Blossoms} | 18 | 630,812 | ~59 h (2.5 d) |
| 3 | tier 2 + {Hallowed Fountain, Breeding Pool} | 17 | 512,416 | ~48 h (2.0 d) |

  Why each merge, and what it costs: (1) Temple Garden and Razorverge are both untapped G/W on turns 1-3 (shock 2
  life vs fastland after 3 lands -- goldfish life is near-free); Forest and Boseiju are both untapped {G}
  (Boseiju's channel is a deferred no-target; a second Boseiju dies to the legend rule, a 2-copy edge).
  (2) Omens and Blossoms are the same 0/4 cantrip defender for {1}{W} vs {1}{G}; the real differences are the
  colour and that GSZ (X=2) can fetch only Blossoms. (3) Fountain and Pool are the two 1-of blue shocks (W/U vs G/U)
  -- blue is scarce (Fountain, Pool, Spara's HQ, Strand, Birds) and both Arcades and Wall of Denial need it, so
  they are grouped by the blue they carry, not merged into Plains/Temple Garden as nearest-neighbour suggests.
  Not proposed: Plains+Fountain (merging would hide Fountain's blue), Jaddi+Captain (0.115, far),
  Formation/Arcades (0.11, enablers).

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

### Held-out A/B of the three sweep play rules (2026-12-02, `MTG_WALLS_SWEEP_RULES`)

USER 2026-12-02: *"Testing it is not a bad idea, but the ideas seem reasonable."* Lever `MTG_WALLS_SWEEP_RULES`
(default ON, heurarm job flag; =0 -> `WallsProvider::ManaSourceRank` / `ManaSourceHoldValue` / `ShouldAttackWith`
defer to `DeckProvider` exactly). =0 replays the sweep repros at the pre-fix numbers (g4 T5 **9**, g15 T8 **19**, g1
T4 **9**; ON: 12 / 27-28 / 10). One pooled batch (with the discard arms), held-out seeds 6200001+ / 6700001+, arms
innermost, play setting d5 b20, 61,093 core-s / 36 min on 32 threads:

| cell | n | rules ON | rules OFF | delta OFF-ON (se) | ON faster / ON slower |
|---|---|---|---|---|---|
| walls d5 b20 | 3000 | **4.6797** | 4.6863 | +0.0067 (0.0019) | 26 / 6 |
| walls2hg d5 b20 | 1000 | **5.0950** | 5.1170 | +0.0220 (0.0046) | 22 / 0 |

Unwon unchanged (10 / 10 d5, 1 / 1 2HG). **All six ON-slower games recover at `--depth 8 --budget-ms 0`** to the OFF
arm's turn (s6201001 gi17 T5, s6212001 gi48 T4, s6217001 gi36 T5, s6221001 gi30 T5, s6238001 gi3 T5, s6253001 gi35
T4). Mechanism, from single-game replays (`build/scratch/walls/abx/rep/`): none diverges at a payment or attack the
rules decide directly; the first difference is a near-tie pick at T1-T3 (which land T1 -- Heath vs Spara's HQ vs
Razorverge; Captain vs Battlement T2; Formation vs GSZ-for-Battlement T3 in gi17), reached because the rules change
the rollout values the search compares, after which fetch / GSZ shuffles give the two arms different draws. Budget
starvation on a near-tie, recovered by depth. **Verdict: the three rules are a clear gain (2HG ~5 se, d5 ~3.5 se);
recommend keeping them ON** and deleting the lever (the parent's / USER's call).

### GSZ fetch: census, USER ruling, prune and held-out A/B (2026-12-02)

**Census first (task: "GSZ heuristics if that has a notable branching factor and cost").** Turn census
(`MTG_TURN_CENSUS`, new columns `enum_xtut` / `enum_xtut_x1..x4` = emitted plans holding a Chord-class cast, by X;
diagnostic, census units byte-identical to the uninstrumented binary over 8,884 rows), d5 b20, held-out seeds 7100001+
(960 games) / 2HG 7600001+ (480), 32 single-threaded processes (`build/scratch/walls/gsz/`):

| cell | real roots | roots holding GSZ | their share of units | emitted plans with a GSZ cast | X<=1 / X=2 / X=4 |
|---|---|---|---|---|---|
| d5 b20 | 3,086 | 49.4% | 61.1% | **22.9%** (1.98M of 8.66M) | 54% / 36% / 10% |
| 2HG d5 b20 | 1,815 | 49.6% | 63.7% | **22.8%** (1.83M of 8.01M) | 49% / 37% / 14% |

At roots holding a GSZ the GSZ plans are 34-47% of everything emitted on T1-T4, and those roots cost 1.3x (T1), 1.6x
(T2), 2.2-2.6x (T3), 2.8-3.1x (T4) the units of same-turn roots without one. Notable by the decision rule.
**Sound folds: none beyond the existing X > MV fold.** Every pair of targets leaves a different library, and GSZ's
shuffle is read by the clairvoyant search, so no cross-target pair is pointwise dominated.
Real-play fetches in the pre-change engine (640 logged games, seeds 7400001+, 349 GSZ casts): Arcades 107, Birds 74,
Blossoms 45, Battlement 41, **Jaddi 32 (~9%, in ~5% of games, many of them T2 X=1)**, Tree 13, none 13, 25 ambiguous.

**USER ruling (verbatim, 2026-12-02):** *"3. Prune it, I was talking about the fetch decision, yes. It looks less crazy
than I was thinking, though. There are only 6 targets max. I would say Jaddi Offshoot would rarely be the target you
want and birds isn't great when we have good mana. Overgrown Battlement is not worth it when we have a significant
amount of mana out, but is pretty good earlier. Arcades is a good choice unless he is out already or easily playable
from hand. (getting a second copy is bad in that case) Wall of Blossoms is a good choice once other pieces are in place
and we don't have the mana available for Tree of Redemption. Tree of Redemption is good when we have Arcades or
Assault formation out and are able to afford the mana."* -- and: *"Yeah, honestly Jaddi may be possible to fully prune.
That one is tough to say. The others are situational for the most part."*

**BUILT** (`WallsProvider::PutTargetPolicy` / `PutTargetOk`, the house tutor-target mechanism, search only; full
thresholds in the code comment): M = mana out (every mana permanent), A = mana available now (+1 for an open land
drop). Birds only while M < 4 ("good mana" = the discard policy's 4); Battlement only while M < 5 ("significant" =
GSZ-for-Arcades/Tree money); Arcades not while one is ours (`MTG_WALLS_GSZ_LEGEND`) or castable from hand ({W}{U}{G}
among board + hand lands, M + drop >= 4); Blossoms only with Formation/Arcades ours and no affordable Tree (A < 5 or none
in library); Tree only with Formation/Arcades ours; Jaddi only with an enabler ours and A < 3. If the rules leave nothing
GSZ can pay for while something exists, they withdraw. **This is a HARD restriction at every budget** (`PutTargetOk`
is a gate; only human play and `MTG_UNPRUNED`'s Tutor gate un-narrow it) -- the engine has no per-variant wave inside
one hand card (group waves are per hand-card group, and the root candidate loop aborts and rolls back a pass instead of
keeping an ordered prefix), so an ordering would buy nothing and a staged admission would be new engine work.
The legend fold is dominated in expectation (a live card + 5 mana for a shuffle and one dead Arcades out of the
library) but not pointwise in the clairvoyant engine, so it is a lever too (default ON).

**Held-out A/B** (one pooled batch, arms innermost, d5 b20 3,000 games / 2HG 1,000, seeds 7300001+ / 7800001+,
`build/scratch/walls/gsz/ab/`; arms: `all0` = pre-change, `legend`, `rules` = legend + rules, `nojaddi` = legend +
never Jaddi, rules off):

| comparison | d5 delta (se), slower / faster | 2HG delta (se), slower / faster | units vs all0 (d5 / 2HG) |
|---|---|---|---|
| legend vs all0 | 0 (identical games) | **-0.0020** (0.0014), 0 / 2 | 0.999 / 0.997 |
| rules vs legend | **-0.0033** (0.0029), 33 / 42 | **-0.0070** (0.0057), 13 / 20 | **0.778 / 0.775** |
| nojaddi vs legend | +0.0023 (0.0020), 21 / 14 | -0.0040 (0.0028), 2 / 6 | 0.934 / 0.926 |

Unwon unchanged in every arm (12 d5, 4 2HG). **Reading:** the USER's rules remove ~22% of the search's units and ~20%
of CPU and are non-inferior (faster in both cells, within ~1.2 se) -> **left ON**; the default is the USER's call. The
legend fold is tiny and never slower -> ON. Never-Jaddi saves ~7% units but is mixed (d5 slightly slower, 2HG slightly
faster, both ~1.2-1.4 se) -> **left OFF** for the USER to decide on these numbers.

**Census after (default levers, same seeds):** GSZ plans 22.9% -> **15.0%** of emitted plans (d5), 22.8% -> **13.4%**
(2HG); d5 census units 31.8M -> 23.5M.

**d8 b0 recovery (69 slower games, each replayed with the ARM's flags; `ab/d8.err`):** 45 recover, **24 do not**
(21 rules, 3 nojaddi) -- expected of a hard restriction: the faster line used a fetch the
arm forbids, so no budget finds it. Root cause, from logged replays of all 24 (`build/scratch/walls/gsz/nrec/`):
* **13 of 21 rules games: an EARLY Wall of Blossoms (GSZ X=2 on T2/T3, no enabler out yet).** The rule admits Blossoms
  only "once other pieces are in place"; early, the 0/4 + draw is what digs to the enabler and makes the T4 kill.
* **5 of 21: Tree of Redemption on T3 before any enabler is out, then Arcades T4** (two GSZs, or GSZ + a cast). The
  rule admits Tree only with Formation/Arcades already on the battlefield.
* **3 of 21 + all 3 nojaddi: an early Jaddi (T2/T3 X=1)** -- a cheap defender that counts toward the kill.
**Proposed amendment (agent; the USER's call):** admit Blossoms without an enabler (keep "not when an affordable Tree
is the better X" once an enabler is out), and admit Tree when an enabler is in HAND or a second GSZ can fetch Arcades
next turn ("pieces in place" by next turn). Not yet measured -- the next step is the same pooled A/B with an
`amended` arm. The 62 rules-faster games and the -22% units stand regardless.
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
counts from the float. BUILT later the same day: see "Float-funded main-1 toughness pump" below. (At the time: not built, out of this change's scope, and it moves autonomous play: needs the usual A/B and GT
accept); the WallsProvider payer avoids floating Battlement mana where Birds / a land can pay, so the hole should be rare.

Tests: `test/unit/test_walls_cards.cpp` ("Walls viewer: ..." cases: both-worlds apply with a hand-tapped Birds, atomic
unaffordable no-op, liveness / `{T}` / pay scope, CheckLine `teampump=` vs `act=`); `test/scenarios/
walls_human_formation_pump_birds_tap.json` (MTG_HUMAN_PLAY, end to end: tap Birds, pump, two grants, lethal T4) and
`walls_human_formation_pump_unaffordable.json`; `test/viewer_linebuild_check.js` (`checkTeamPumpVerb`).

## Float-funded main-1 toughness pump (2026-12-02, wip/walls-fix)

Closes the "case (2)" hole named in the viewer section above: mana FLOATED in main 1 (Overgrown Battlement's GGGG paying
a single {G}) empties when the phase ends (CR 500.4), so the combat converter (`ApplyFirebreathing`) can never spend it
on Formation's +0/+1, and the search had no main-phase pump to spend it on. It is a COMPLETENESS fix (a line the
search could not reach at any budget), so there is no lever: it ships on, validated as a play change.

* `TurnSolver.cpp` CollectActions, the float-funded team-pump branch ("A TOUGHNESS-ONLY stacking pump"): admits
  `team_pump_power > 0 || (team_pump_tough > 0 && is_pre_combat && state.deck_has_toughness_damage)`. Eval stays 5000
  for a power pump; k for the toughness-only case.
* `WallsProvider::MainPhaseTeamPumpCounts`: counts 1 .. min(affordable, ceil(float / 3)) when a float exists and we
  have an untapped, non-sick creature to attack with. A count past that is paid wholly from untapped mana the combat
  converter can still spend, so it is the same line.
* Site-9 key `kActTeamPumpFloat = 226` (CollectActivationKeys): a float beside a live toughness-only pump, pre-combat,
  under `deck_has_toughness_damage` (value `min(float, pump MV) << 40`). A plan that leaves a float therefore re-plans
  onto it. The root still offers the idle pass: the float continuation list holds the empty plan #0
  (MTG_SITE9_TRACE).
* `cards.json` Assault Formation bracket note, clause (3), updated.
* Scenario `test/scenarios/walls_float_funds_formation_pump.json`: opponent at 22, Formation cast off Battlement's
  GGGG, float pays the pump. Base binary: 21 damage (opp at 1), FAIL. Fixed: 23 damage, `PASS (win by turn 5)`.
* Unit tests (`test/unit/test_walls_cards.cpp`, "Walls float pump: ..."): provider counts, CollectActionsForTest
  emission, the site-9 key.
* Minor, left as is: the branch's `have = turn_pool(); have.AddPool(state.floating_mana)` counts the float twice
  (AvailableManaPool already holds it when FloatLeftoverManaEnabled). This predates the change (Ezuri) and only
  loosens `afford`; the provider caps by ceil(float / 3) anyway.
* Held-out A/B PREPARED, not run (`base` vs `cur` below).

## viewer_validate_check: s9_gi8 T3 "SEARCH-CANNOT-PAY" was the check, not the engine (2026-12-02)

`test/viewer_validate_check.js` read the reference's recorded pick as an ARRAY POSITION (`d.plans[ch]`). A saved plan
list is a ranked top slice with gaps (141 of 304 plans saved; `MTG_PLAY_PLANS_CAP`). The human's pick was plan INDEX 47,
"land=Plains; cast: Wall of Omens, Wall of Blossoms" (payable: Omens first grows Battlement to 2). Array slot 47 holds
index 62, "GSZ X=0 (fail to find), Omens, GSZ X=0, Blossoms", a plan already labelled `known_drops` (6 mana needed, 5
reachable). So the oracle was right that index 62 has no payment. The fix anchors on each plan's `index` field, the way
`viewer_protocol_check.py` already does (positional only for pre-index references). No engine change.
Walls only, same binary: OLD 16 accept / 13 choose / 1 unsupported, search 15 yes / **1 NO**; NEW **26 accept / 15
choose**, 0 REGRESSION, search **26 yes / 0 NO** (picks beyond the saved slice were silently skipped before and are now
validated). `viewer_protocol_check.py --strict --only Walls` (fixed binary): 8 ok, 2 repaired (stale indices), 0 beaten /
drift / diverged / enum-gap / contract-fail; 0 stateless fallbacks in 163 steps.
**Full (all-deck) run of the index-anchored check** (`build/scratch/walls-fix/vvc_all.txt`, vs the last full run before
the fix, `build/scratch/formation-pump/validate_check.log`, same 1,020 refs): accept 4,739 -> 5,035, choose 462 -> 519,
unsupported 2 -> 0, search 4,338 yes / 1 NO -> 4,641 yes / **0 NO**, REGRESSION 14 -> 21. The REGRESSION set changed in
three ways:
* **3 Boars entries vanished** (s3_gi2 T5, s4_gi3 T2 and T3). The positional read had rebuilt the wrong plans for them.
* **9 new Kitty_Equipment entries were a second check defect, now FIXED.** Picks such as index 11419 lie far beyond the
  200-plan saved slice, so the positional read never reached them. Each was an "equip all free" ACTIVATION of an
  on-board Puresteel Paladin / Sram (action `verb: equipallfree`, `host: 41`). The plan's `casts` field holds the
  HOST's name, so vvc's hand path rebuilt it as `cast=Puresteel Paladin`: a {W}{W} hardcast of the copy in hand with
  every land tapped. vvc now rebuilds it the way the viewer queues the host click (`kind: 'activate', verb:
  'equipallfree'`, encodes `equipallfree=<host>`). Kitty_Equipment alone: old script 176 accept / 0 REGRESSION; new
  script before this branch, 9 REGRESSION; with it, **283 accept / 1 choose / 0 REGRESSION**, search 261 yes / 0 NO.
* **1 new Shadowborn_Apostle entry** (s7_gi6 T4, index 123 in a 48-plan slice, so newly reached). It is the same
  `legal_not_enumerated` Lake-of-the-Dead line shape as the 5 pre-existing Shadowborn entries.
**Confirming full run with both fixes** (`build/scratch/walls-fix/vvc_all2.txt`): **5,044 accept**, 519 choose, 0
unsupported, 14 fails, of which **12 REGRESSION**. Search: **4,650 yes / 0 NO**. The 12 are the 11 pre-existing
entries (Landfall_Elementals s9 T3/T4, Morph s1/s7/s9, Red_Elementals s8, Shadowborn_Apostle s2/s3/s4/s6/s10) plus
the newly reached Shadowborn s7_gi6 T4. Before the fix the same refs gave 14 REGRESSION; Walls has 0.
The baseline (`test/viewer_validate_baseline.txt`) was NOT updated. The remaining REGRESSIONs predate this change
(11 of them) or belong to the same known Shadowborn class. They are for the owners of those decks; rebaselining here
would hide them. "8 baseline known-fail(s) now pass" is unchanged from before the fix.

## GSZ fetch: amended arm, USER rulings 2-4, never-Jaddi re-test (2026-12-02)

**USER rulings (verbatim, 2026-12-02), answering the amendment proposed above:**
* *"Early GSZ typically you would go for Birds, Overgrown Battlement or Wall of Blossoms depending on what you need. The
  acceleration is good, but if you are missing important pieces outside of mana the Wall of Blossoms should be better.
  Birds is when you are really mana constrained or stuck unable to play certain colors. That said, you may also want to
  save the GSZ for Arcades. That is not an uncommon line."*
* *"For never Jaddi I would test it more. If it doesn't cause problems then we should use it because it is a prune."*
* *"Overgrown Battlement is a big deal to drop early, especially if you have a second GSZ to use for Arcades or other
  pieces like Tree of Redemption."*
* *"I don't generally think battlement after 5 mana will be good, because it enters with summoning sickness."*

**The amended arm, `MTG_WALLS_GSZ_AMENDED` (default OFF, an A/B arm; acts only with `MTG_WALLS_GSZ_RULES` on),
`WallsProvider::PutTargetPolicy`:**
* **Early Wall of Blossoms**: admitted before an enabler is out (confirmed by the first ruling). With an enabler out, the
  rules arm's "not when an affordable Tree is in the library" still applies.
* **Birds colour clause** (new, from "stuck unable to play certain colors"): at good mana (M >= 4, where the rules skip
  Birds), Birds stays admitted while a nonland card in hand has a {W}, {U} or {G} pip that no source makes. The sources
  are the board, plus hand lands while the land drop is open.
* **Tree with the enabler "in place by next turn"**: kept as proposed (not addressed by the USER). Tree is admitted
  when an Assault Formation or Arcades is in HAND. It is also admitted when a second GSZ is in hand, an Arcades is in
  the library, and mana out + a land in hand reaches 5.
* **"Save the GSZ for Arcades" needs no code.** Not casting GSZ is always a searched option (the search branches over
  holding every card, and the idle pass is offered at every root), and Arcades is admitted unless one is ours or
  castable from hand.
* **Battlement: no change.** The rules arm's "Battlement only while M < 5" is the early drop the third ruling asks for,
  and the fourth ruling confirms the cut-off. The second-GSZ follow-up the third ruling mentions is already searched:
  Arcades and Tree stay admitted for the second GSZ. A check made before the fourth ruling arrived: in the 21 rules-arm
  d8 b0 non-recoveries, the faster line fetched Battlement in exactly 1 game (s7301001 gi18, T2 X=2, ~2 mana out, which
  the rules arm also fetched). **0 games fetched Battlement at mana out >= 5.**
* Unit tests: "Walls GSZ fetch, amended arm: ..." (default OFF equals the rules arm; early Blossoms; Tree with Formation
  in hand; a second GSZ + Arcades in library with 5 vs 4 mana next turn; the Birds colour clause: Wall of Denial with
  four Forests admits Birds, a Hallowed Fountain in hand with the drop open does not, the same with the drop used does,
  a mono-G hand does not; rules off: the amendment adds nothing).

**Never-Jaddi (`MTG_WALLS_GSZ_NO_JADDI`, default OFF).** Per the second ruling, the A/B doubles its sample, and it
becomes the default if it causes no problems. The adoption bar is the usual one: no deck-level slowdown on the held-out
sample, and the slower games checked at d8 b0. The default flips only after that run.

### Held-out A/B (PREPARED, NOT RUN -- the parent runs it in a box gap)

Everything is in `/workspaces/MagicDeckTester/build/scratch/walls-fix/ab/`: `gen.py`, `cmp.py`, `d8gen.py`, `run.sh`,
and the manifests. Seeds d5 b20 8300001+ / 2HG (life 30, 2 heads) d5 b20 8800001+, +1000 per block, 50 games per block,
disjoint from every earlier Walls run.
* FIXED binary (`bin/mtg.fixed-7614a19d`), `manifest.fixed.json`, **480 jobs** (24,000 games), arms innermost
  per block. Blocks 0-59 d5 / 0-19 2HG: `cur`, `amended`, `nojaddi`, `amended_nojaddi`. Extension blocks 60-119 d5 /
  20-39 2HG: `cur`, `nojaddi`. Per arm: `cur` and `nojaddi` 6,000 d5 + 2,000 2HG; `amended` and `amended_nojaddi`
  3,000 + 1,000.
* BASE binary (`bin/mtg.base-4a7d50af`, src of c3f508274, no float pump), `manifest.base.json`, **80 jobs** (4,000
  games): `base` on blocks 0-59 / 0-19.
* Pairs (`cmp.py`): base -> cur (float pump), cur -> amended, cur -> nojaddi, amended -> amended_nojaddi. `d8gen.py`
  replays every slower game at d8 b0 with its arm's flags on the fixed binary.
* Expected cost, from the earlier GSZ A/B's rules arm (d5 3.5 core-s/game, 2HG 6.0): fixed ~99k core-s (~52 min on 32
  threads), base ~16.5k core-s (~9 min), plus a d8 b0 tail. Two binaries need two batches. That barrier cannot be
  avoided without a lever, and the float pump is a completeness fix, so it gets no lever.

## Jaddi: the cheapest defender -- root cause of the GSZ A/B losses, and the fixes (2026-12-02)

**The A/B it explains** (`build/scratch/walls-fix/ab/`, d5 b20 held-out, avg win turn): nojaddi vs cur d5 +0.0018
(se 0.0008, 17 slower / 6 faster), 2HG +0.0015 (se 0.0017, 7 / 4), d8 b0 recovery 11 of 24; amended vs cur d5 -0.0060
(se 0.0025, 38 faster / 20 slower), 2HG +0.0050 (se 0.0041, 11 / 6), recovery 25 of 31. Every slower game was replayed
on both arms with game logs (`build/scratch/walls-jaddi/logs/`, `replay.sh`, `gsz.py`, `div.py`, `jctx.py`).

**Mechanism (all 13 nojaddi non-recoveries, and 4 of the 6 amended ones).** In each, cur's winning line spends the
turn's LAST two mana on GSZ X=1 -> Jaddi Offshoot. Jaddi is the only DEFENDER at mana value <= 1; Birds, the other X=1
target, is not a defender and attacks for 0 under Arcades. So for two mana it adds a 0/3 body that attacks for 3 the
next turn under the enabler arriving then (and +1 to Overgrown Battlement's mana; with Arcades already out, it also
draws). The board/hand condition, read off the logs (`jctx.py`): no mana source untapped after the fetch; the fetch is
the last cast of the turn, usually after the mid-turn re-solve that follows a wall's ETB draw; an Arcades in hand or one
GSZ away (often the same GSZ, shuffled back and redrawn). Examples: d5 s8370001 gi12 T3 (Omens, Sphere, Blossoms, GSZ
X=1 -> Jaddi; T4 GSZ -> Arcades attacks for exactly 17 = 4+6+4+3; nojaddi fetched a second Birds and dealt 10); 2HG
s8828001 gi23 T3 (Arcades from hand, then GSZ X=1 -> Jaddi with the last two: Jaddi draws, attacks T4). How the rules
let it through: with no enabler out the rules skip Jaddi, but at two mana every payable target (Birds at M >= 4, Jaddi)
is skipped, so the rules WITHDRAW and Jaddi is offered; never-Jaddi took it out of the withdraw too.

**The amended arm's 6 non-recoveries.** 4 are the same Jaddi need, through a different door: the amended additions are
applied BEFORE the withdraw, so an added payable target suppresses it and removes what the rules arm offers.
* s8325001 gi14 (direct): M = 4, two mana left, Wall of Denial in hand with no blue source. The Birds colour clause
  kept Birds, the rules no longer withdrew, and Jaddi was gone (amended fetched Birds; cur fetched Jaddi, won T4).
* s8353001 gi24, s8339001 gi8, 2HG s8811001 gi17 and s8815001 gi41: cur's win is the same last-two-mana Jaddi fetch
  (all four also fail under nojaddi); the arms part at T1/T2 at b20.
* s8300001 gi21 (not Jaddi): cur cast GSZ X=4 -> Arcades on T3 with an Arcades castable in HAND (rules: "not while one
  is castable from hand"), reached through the withdraw at M = A = 5. The amended early Blossoms was payable, so no
  withdraw and no GSZ -> Arcades. The win needs Arcades on T3 and the GSZ shuffle (T4 draws Assault Formation), a
  clairvoyant line. s8333001 gi11 (recovered) is the same shape.
* **The 2HG loss** (11 slower / 6 faster): 4 of the 11 are the Jaddi need (s8809001 gi10, s8811001 gi17, s8812001 gi48,
  s8815001 gi41, the two non-recoveries among them); the other 7 part at T1/T2 (fetchland and first-drop choices)
  and recover at d8 b0, i.e. budget allocation at b20 under a wider menu.

**Fixes (`WallsProvider::PutTargetPolicy`):**
* **Amended arm (`MTG_WALLS_GSZ_AMENDED`, DEFAULT ON 2026-12-03 -- the USER: *"We can adopt them assuming that the cost is still reduced overall from these prunes."*):** the additions (early Blossoms,
  Tree with the enabler next turn, the Birds colour clause) are applied AFTER the withdraw, which now reads the rules
  arm's own skips. The amended set therefore CONTAINS the rules arm's at every root; it can only add targets.
* **Narrowed never-Jaddi (`MTG_WALLS_GSZ_NO_JADDI`):** Jaddi is pruned only where a 0/4 defender dominates it -- A >= 3
  (GSZ can pay X = 2), a Wall of Blossoms or Overgrown Battlement in the library, and the one mana Jaddi saves buys
  nothing: no sum s of the other hand spells' costs (a second GSZ counts at X = 1 / 2 / 4) with A - W - 2 <= s <= A - 2,
  W = the untapped walls' mana (Overgrown Battlement's, which costs an attacker to spend). Kept: A <= 2 (J1), the
  spare mana spent (J2: Birds + Jaddi at 3, Arcades + Jaddi at 6, two GSZs, Arcades + Jaddi with the Battlement left
  to attack), no 0/4 left (J3).
* Unit tests (`test/unit/test_walls_cards.cpp`): "Walls GSZ fetch, narrowed never-Jaddi: ..." (A = 3 empty hand pruned;
  Birds in hand kept; A = 2 kept; Arcades at 6 kept, at 7 pruned; Arcades at 8 with a Battlement's 2 kept, from lands
  alone pruned; two GSZs kept, one pruned; no 0/4 in the library kept; default ON) and in the amended case: the colour-stuck Birds and the early Blossoms no longer suppress the withdraw, and
  the amended set contains the rules set on five boards.

**Measured (2026-12-03; `build/scratch/walls-jaddi/ab/`: the same 480-job seed layout as the first A/B, one binary
per arm pair -- `bin/mtg.jaddi-6d2715e1a`; cur and amended jobs are digest-identical to `mtg.jaddi-d6da1bc14`, checked on
four jobs, so the cur/amended games of the first, superseded run are reused; d5 b20 held-out, avg win turn):**

| comparison | d5 (n) | 2HG (n) | slower / faster | d8 b0 recovery | units |
|---|---|---|---|---|---|
| narrowed never-Jaddi vs cur | -0.0002, se 0.0002 (6000) | 0.0000 (2000) | d5 0 / 1, 2HG 0 / 0 | no slower game | -0.12% / -0.13% |
| amended (adds only) vs cur | **-0.0037, se 0.0023** (3000) | **-0.0020, se 0.0032** (1000) | d5 19 / 30, 2HG 4 / 6 | **23 of 23** | +6.8% / +5.4% |
| amended + narrowed never-Jaddi vs amended | 0.0000 (3000) | 0.0000 (1000) | 0 / 0 | -- | -0.16% / -0.08% |

* The 19 non-recoveries of the first A/B (13 never-Jaddi, 6 amended), replayed at d8 b0 with the new rules
  (`build/scratch/walls-jaddi/pre_d8.*`): **19 of 19 recover**.
* One intermediate version (J2 as an EXACT sum, `d6da1bc14`) lost d5 s8302001 gi18 (cur 5 -> 6): T4 Arcades from hand +
  GSZ X=1 -> Jaddi with 8 mana, Overgrown Battlement left untapped to attack for 4. Blossoms beside Arcades would have
  tapped the Battlement. Hence W (the untapped walls' mana) in J2. That run was stopped and the never-Jaddi arms re-run.
* **Never-Jaddi (narrowed) is ON by default** (`EnvOn("MTG_WALLS_GSZ_NO_JADDI", true)`): it meets the bar (net <= 0 in
  both formats, no slower game) and removes a little search (USER: *"If it doesn't cause problems then we should use it
  because it is a prune."*). It moves play only where Jaddi was offered and pruned, so the suite's Walls keys may move: a
  play change, accepted through the normal flow at landing.
* **The amended arm now meets the adoption bar** (net better in both formats, every slower game recovers at d8 b0), at
  +5-7% search units. It stays default OFF: adopting it is the USER's call.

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
| Green Sun's Zenith | Chord branch: one variant per (distinct green library creature, X = its MV); X > MV folded (dominated); self-shuffle modelled; fail-to-find offered autonomously only when a provider says the cast is a payoff (never here), to a human at every X | the bracket's "In this list: Dina / Tamanoa" sentence describes ANOTHER deck (stale cross-reference, harmless). Walls targets: Birds / Jaddi X=1, Blossoms / Battlement X=2, Tree / Arcades X=4. **Fetch narrowed by `WallsProvider::PutTargetPolicy` (2026-12-02, see "GSZ fetch"):** no 2nd Arcades (`MTG_WALLS_GSZ_LEGEND`), the USER's situational target rules (`MTG_WALLS_GSZ_RULES`), the NARROWED never-Jaddi (`MTG_WALLS_GSZ_NO_JADDI`, default ON since 2026-12-03: Jaddi only where it is the cheapest defender that fits, see "Jaddi: the cheapest defender"); search only, a hard restriction at every budget. |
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
| `CleanupDiscardCandidates` / `CleanupDiscardShedOrder` (`MTG_WALLS_BUCKET_DISCARD`, default ON) | the cleanup shed: the 5i bucket policy as ruled by the USER 2026-12-02 (protected Sphere + first GSZ, enablers, 3-defender floor, colour coverage, mana to 4, threats by castability next turn then value, surplus mana / duplicates / dead Formation first) | PRUNE to three distinct names; under `MTG_DISCARD_NODE` + width 1 index 0 decides (a heuristic pick, as for every deck) | a wrong first shed; fires ~1 real cleanup in 400 games (5i bound ~0.003 turns/game) |
| `PutTargetPolicy` / `PutTargetOk` (`MTG_WALLS_GSZ_LEGEND` ON, `MTG_WALLS_GSZ_RULES` ON pending the USER, `MTG_WALLS_GSZ_NO_JADDI` ON, narrowed (2026-12-03), `MTG_WALLS_GSZ_AMENDED` ON (2026-12-03)) | Green Sun's Zenith's fetch: which library creature the put axis offers (USER 2026-12-02 rules; thresholds in "GSZ fetch") | RESTRICT (a gate at every budget; human play and `MTG_UNPRUNED`'s Tutor gate un-narrow) | a fetch the rules exclude is unfindable by the search (lossy by construction -- the A/B and d8 b0 recovery are the evidence) |
| `MainPhaseTeamPumpCounts` (2026-12-02, wip/walls-fix) | the counts of Formation's {2}{G} +0/+1 offered in main 1 off a FLOAT: 1 .. min(affordable, ceil(float / 3)), only with an attacker | RESTRICT counts (a count past ceil(float/3) is paid from untapped mana the combat converter still spends: the same line) | nothing beyond the dominance argument; the idle pass stays offered |
| inherited: combat converter `ApplyFirebreathing` | spends leftover mana on Formation's {2}{G} pump in combat | attack/payment exemption | pump amount is asked in human play (`firebreathe`) |

### 4. Play-viewer auto-resolved decisions

From the 5h audit (40 driven games, seed 9001): every Walls decision a human makes surfaces (`firebreathe` = Formation's {2}{G} pump amount, `land_entry`, `legend_keep` = Arcades' legend rule, `target` = Formation's grant target over the full legal set, `tutor_etb` = GSZ). **Auto-resolved for the human: only whether Birds of Paradise / a Formation-granted Overgrown Battlement attacks** -- `WallsProvider::ShouldAttackWith` decides it (no `MayDeclineAttack` creature in the list), see the hook table above. Mana payment is the standing auto-payer.

<!-- verify_deck:begin (generated -- do not edit inside) -->
## Last verification (2026-12-02)

`verify_deck.py decks/Walls/Walls.cod --write-ledger` -> **PASS**

| Gate | Status | Blocking | Summary |
|---|---|---|---|
| coverage | PASS | yes | all 22 cards full (missing=0, partial=0) |
| card_costs | PASS | yes | all mana costs match Scryfall (cost/cmc only) |
| card_fields | PASS | yes | 973 cards match snapshot (cost/PT/types/keywords); 20 allowlisted divergence(s) |
| clause_ledger | SKIP | no | covered by coverage+bracket-notes+oracle-diff |
| regression_tiers | PASS | yes | in all 3 suite tiers with GT (walls) |
| viewer | PASS | yes | self-guard + surface sweep clean |
| viewer_wiring | PASS | yes | 5 type(s) wired (emitter + GUI): firebreathe, land_entry, legend_keep, target, tutor_etb |
| mismatch | PASS | yes | no nonconv/fd-diverge across seeds [7001, 8001] x 60 games (both arms completed) |
| play_invariants | PASS | yes | 8 game(s)/204 decisions: determinism+integrity+progress hold |
| claude_sweep | PASS | yes | Claude-play sweep recorded, 0 unresolved flags |
| suite | PASS | yes | suite gate: Walls is regression key `walls` |
| provider_policy | PASS | yes | every expected provider policy is implemented (or none applies) |

### Pending user sign-off (block the gate until fixed OR approved below)
_none_ -- every blocking gate is green or already signed off.

### Stage 6a disclosure (deferrals + not-yet-built checks)
- coverage deferral -- Wall of Blossoms: ETB draw = etb_self_draw 1 (forced, untargeted, a real draw) in the shared FireOwnEtbTriggers cascade. Defender read by CanAttackFull: it attacks only under Arcades, the Strategist or Assault Formation's {G} grant, then for its toughness.
- coverage deferral -- Wall of Omens: ETB draw = etb_self_draw 1 (forced, untargeted, a real draw) in the shared FireOwnEtbTriggers cascade. Defender read by CanAttackFull: it attacks only under Arcades, the Strategist or Assault Formation's {G} grant, then for its toughness.
- coverage deferral -- Wall of Denial: Shroud ENFORCED via Keyword::Shroud in CreatureHasShroud: Assault Formation's {G} grant cannot target it, so it attacks only under Arcades, the Strategist. PARTIAL: flying is inert -- the goldfish opponent never blocks.
- coverage deferral -- Shield Sphere: PARTIAL -- goldfish deferral, user-approved 2026-12-01: the block trigger never fires -- the goldfish opponent never attacks, so this creature never blocks. Defender read by CanAttackFull: it attacks only under Arcades or Assault Formation's {G} grant, for its toughness 6.
- coverage deferral -- Assault Formation: All three clauses modelled. (1) own_creatures_toughness_damage: AssignsCombatDamageByToughness / CombatDamageOf at every combat-damage site (executor, rollout, lethal projections, attack pricing, the payer's hold value). (2) defender_attack_grant_cost -> PermAbilityMode::GrantAttackDespiteDefender: no {T}, repeatable; the activation COUNT is searched, the targets are the top K by combat damage (a sound dominance fold vs the passive goldfish -- DefenderGrantUsefulTargets); shroud (Wall of Denial), summoning-sick, tapped and already-able bodies are never useful targets; the grant runs last in the trailing pass. Human play: the full legal target set. (3) team_pump_cost {2}{G} +0/+1: spent from leftover mana by the combat converter (ApplyFirebreathing), priced per attacker as its toughness gain when it assigns damage by toughness; the +0/+1 on non-attackers is never read.
- coverage deferral -- Green Sun's Zenith: Chord of Calling without convoke: tutor_to_battlefield_single + tutor_mv_max_is_x + tutor_types [Creature
- coverage deferral -- Perimeter Captain: PARTIAL -- goldfish deferral, user-approved 2026-12-01: the block trigger never fires -- the goldfish opponent never attacks, so no creature of ours ever blocks. Defender read by CanAttackFull: it attacks only under Arcades or Assault Formation's {G} grant, for its toughness 4.
- coverage deferral -- Arcades, the Strategist: Draw: own_creature_enters_draw 1 filtered by enters_watch_keywords [Defender
- coverage deferral -- Overgrown Battlement: Scaled mana dork, keyword form (mana_per_creature_keyword Defender): one tap yields {G} x the live count of creatures YOU control with defender, itself included, tapped or summoning-sick ones too (ScaledDorkCount via ScaledDorkCountsCard at every scaled-dork site). The {T} is not usable while summoning sick. Tapping for mana and attacking are mutually exclusive (no vigilance); which sources pay is the mana-payment exemption, whose hold value prices this body by its toughness when it assigns damage by toughness.
- coverage deferral -- Boseiju, Who Endures: {T}: Add {G} modelled (basic_land, produces G). Legendary supertype carried so EnforceLegendRule applies (deck runs 1 copy; not reachable by Glittering Wish, which fetches only multicolored cards). CHANNEL [PARTIAL -- goldfish deferral, user-approved 2026-10-05
- coverage deferral -- Windswept Heath: REAL battlefield fetchland (Boars I1, 2026-11-13; the Wooded Foothills / Arid Mesa shape): its entry and searched activation are separate decisions; the activation pays 1 life and sacrifices this land as costs, then searches Forest or Plains (by CURRENT subtype, so a Stomping Ground or a basic Forest qualifies) and shuffles. It cannot tap for mana. Instant-speed activation is collapsed to our searched main-phase activation slots. Keeps a W/B/R/G `produces` ONLY so a copy in HAND counts as a flexible colour source for fixing heuristics (the Scalding Tarn / Misty Rainforest shape; its Forest/Plains-typed targets reach those colours via duals); a fetchland on the battlefield has no mana ability (EffectiveProducesFor). 2026-11-22: Boars I1 had moved the hint to a separate hand_fixing_produces key that only Creature Giving's cleanup-discard cover read, so every other land-drop / fixing reader saw a Heath in hand as colourless and held it behind a dual or basic (Five Colour d0, Anti-Lifegain, Creature Giving regressions; docs/design/heath-produces-2026-11-22.md).
- coverage deferral -- Spara's Headquarters: The Zagoth Triome shape: produces G/W/U, enters_tapped, cycling_cost {3}. Its Forest / Plains / Island subtypes make it a legal Windswept Heath and Flooded Strand target.
- coverage deferral -- Flooded Strand: REAL battlefield fetchland (the Arid Mesa / Wooded Foothills model): its entry and its searched activation are separate decisions -- it may be held on the battlefield and cracked in a later main, and (the engine; SpiritsProvider DECLINES the hold by default since 2026-11-14 -- USER: "we should drop the fetch hold. It isn't helpful here." -- MTG_SPIRITS_NO_FETCH_HOLD=0 restores it) where a provider keeps the hold, the crack-on-play variants are offered BESIDE it, one per target, so a Strand played this turn can find a land that pays for this main's casts (FetchCrackOnPlayOffered). A Strand already HELD on the battlefield may be cracked FIRST to pay for a cast in the same main: the crack-first plans are priced on the post-crack board, one per pick (AppendHeldFetchCrackFirstPlans; docs/design/held-fetch-crack-then-cast-hole.md, FIXED 2026-11-13). The activation pays 1 life and sacrifices this land as costs, then searches a Plains or Island card (in the Spirits list: Plains, Island, Hallowed Fountain, Godless Shrine = Plains Swamp, Watery Grave = Island Swamp; the pick is searched, LandSearchPicks) and shuffles. The fetched shock land resolves its own pay-2-or-tapped choice as it enters. It cannot tap for mana. Instant-speed activation is collapsed to our searched main-phase activation slots (against the passive opponent a crack at the opponent's end step is equivalent to one in our next main before anything is cast, minus the draw information, so the main-phase slot weakly dominates). `produces` stays EMPTY (no hand colour hint): a W/U hint was measured with the 2026-11-22 Windswept Heath restore -- Spirits d0 -259 and Sea Creatures -224 turn-games, but Worldfire +17 / +60 over two 50k held-out samples, so it is not adopted under the every-deck bar (USER decision pending; docs/design/heath-produces-2026-11-22.md).
- coverage deferral -- Tree of Redemption: PermAbilityMode::ExchangeLifeToughness, a searched main-phase plan action ({T}, single emission, not while summoning sick; it and attacking are mutually exclusive). At resolution T = the Tree's live toughness (base + pumps + counters + lords + Auras), L = your life: your life becomes T (a GainLife event, or a life LOSS -- never damage) and the Tree's BASE toughness becomes L (layer 7b, written onto the permanent's card -- the Trench Gorger precedent, DefHasMutableBasePT -- so pumps still apply on top, ruling 2018-03-16). If you can't gain life the exchange does nothing. The only fold is the pure no-op L == base == live toughness; whether and when to exchange is SEARCHED.
- coverage deferral -- Jaddi Offshoot: landfall_lifegain 1 (the Courser of Kruphix param): one GainLife event per land entering under your control, played or put (OnLandEntered), so a fetchland and the land it fetches are two events. Life matters in this list through Tree of Redemption's exchange and the shock / fetch life payments.
- fetch hold review -- Windswept Heath (hold modelled), Flooded Strand (hold modelled); record the provider timing policy in the deck analysis
- allowlisted divergence -- Wanderwine Prophets [keywords]: Champion is modeled by champion_merfolk with linked exile, return, sacrifice if no champion, and searched human choice. The engine has no generic cham
- allowlisted divergence -- Galerider Sliver [keywords]: Keyword-lord: 'Sliver creatures you control have flying' grants flying to your Slivers INCLUDING itself, so the card functionally has flying (modeled 
- allowlisted divergence -- Striking Sliver [keywords]: Keyword-lord: grants first strike to your Slivers incl. itself (modeled self-innate). First strike is inert in goldfishing (no blockers). See oracle b
- allowlisted divergence -- Cloudshredder Sliver [keywords]: Keyword-lord: grants flying+haste to your Slivers incl. itself. Flying self-innate + inert in goldfishing; haste additionally granted to other Slivers
- allowlisted divergence -- Haytham Kenway [keywords]: 'Protection from Assassins' is a real keyword but inert in goldfishing (no Assassins in play); the protection-to-other-Knights is an anthem grant, not
- allowlisted divergence -- Goblin Piledriver [keywords]: 'Protection from blue' is a real keyword but inert in goldfishing (the passive opponent has no blue sources or blockers to target); the attack-trigger
- allowlisted divergence -- Progenitus [keywords]: 'Protection from everything' is a real keyword but inert in goldfishing (the passive opponent never targets, blocks, or damages); the graveyard shuffl
- allowlisted divergence -- Bloom Tender [keywords]: Scryfall lists 'vivid' in keywords -- a data quirk (no rules-meaningful innate keyword on this card); the each-color-among-permanents mana ability is 
- allowlisted divergence -- Auriok Champion [keywords]: 'Protection from black and from red' is a real keyword but inert in goldfishing on all four DEBT axes (the passive opponent never damages, targets, bl
- allowlisted divergence -- Brightcap Badger [mana_cost]: ADVENTURE CARD (CR 715), authored as TWO entries -- 'Brightcap Badger' (the {3}{G} 3/4 creature face) and 'Fungus Frolic' (the {2}{G} instant half). S
- allowlisted divergence -- Fungus Frolic [mana_cost]: The ADVENTURE HALF of Brightcap Badger // Fungus Frolic -- see the Brightcap Badger entry. Scryfall's combined mana_cost is '{3}{G} // {2}{G}'; the in
- allowlisted divergence -- Fungus Frolic [P/T]: An Instant has no power or toughness. Scryfall reports 3/4 because it describes the COMBINED card, whose creature face is the 3/4 Brightcap Badger. Gi
- allowlisted divergence -- Mycoloth [keywords]: 'Devour 2' is a real keyword and is FULLY MODELLED -- but via the `devour` CardParam, not via Keyword::Devour. The engine's Keyword enum deliberately 
- allowlisted divergence -- Brutal Cathar [keywords]: Transforming DFC (Brutal Cathar // Moonrage Brute): Scryfall reports CARD-LEVEL keywords for both faces. The front face's only keyword is Daybound, mo
- allowlisted divergence -- Moonrage Brute [keywords]: Transforming DFC back face: Scryfall's card-level keywords include the front's Daybound and the layout's Transform; Nightbound is modelled structurall
- allowlisted divergence -- Bloodline Keeper [keywords]: Transforming DFC (Bloodline Keeper // Lord of Lineage): Scryfall reports CARD-LEVEL keywords for both faces (Flying, Transform). Transform is the layo
- allowlisted divergence -- Lord of Lineage [keywords]: Transforming DFC back face: Scryfall's card-level keywords include the layout's Transform; the back face carries no transform of its own (transform_fr
- allowlisted divergence -- Emrakul, the Aeons Torn [keywords]: 'Protection from spells that are one or more colors' is a real keyword but INERT here (PROVISIONAL, ledger Q12): nothing in a goldfish game targets, d
- allowlisted divergence -- Garruk's Harbinger [keywords]: 'Hexproof from black' is a real keyword but INERT here (PROVISIONAL, user sign-off pending; disclosed in the card's bracket): the passive goldfish opp
- allowlisted divergence -- Bloated Contaminator [keywords]: Toxic and Proliferate are not engine keywords (the loader has no tag for either): toxic 1 is the toxic param (ApplyToxicPoison, both combat damage-ste
- oracle_text advisory -- Dauntless Dourbark: oracle_text diverges (similarity 0.68); scryfall="Dauntless Dourbark's power and toughness are each equal to the number of Forests you control plus the number o
- oracle_text advisory -- Timber Protector: oracle_text diverges (similarity 0.46); scryfall='Other Treefolk creatures you control get +1/+1.\nOther Treefolk and Forests you control have indestructible.'
- oracle_text advisory -- Heartwood Storyteller: oracle_text diverges (similarity 0.66); scryfall="Whenever a player casts a noncreature spell, each of that player's opponents may draw a card."
- oracle_text advisory -- Great Oak Guardian: oracle_text diverges (similarity 0.58); scryfall='Flash (You may cast this spell any time you could cast an instant.)\nReach\nWhen this creature enters, creatur
- oracle_text advisory -- Lord of the Undead: oracle_text diverges (similarity 0.50); scryfall='Other Zombie creatures get +1/+1.\n{1}{B}, {T}: Return target Zombie card from your graveyard to your hand.'
- oracle_text advisory -- Lord of the Accursed: oracle_text diverges (similarity 0.48); scryfall='Other Zombies you control get +1/+1.\n{1}{B}, {T}: All Zombies gain menace until end of turn.'
- oracle_text advisory -- Gravecrawler: oracle_text diverges (similarity 0.57); scryfall="This creature can't block.\nYou may cast this card from your graveyard as long as you control a Zombie."
- oracle_text advisory -- Deeproot Pilgrimage: oracle_text diverges (similarity 0.55); scryfall='Whenever one or more nontoken Merfolk you control become tapped, create a 1/1 blue Merfolk creature token with
- oracle_text advisory -- Svyelun of Sea and Sky: oracle_text diverges (similarity 0.73); scryfall='Svyelun has indestructible as long as you control at least two other Merfolk.\nWhenever Svyelun attacks, draw 
- oracle_text advisory -- Wanderwine Prophets: oracle_text diverges (similarity 0.11); scryfall='Champion a Merfolk (When this enters, sacrifice it unless you exile another Merfolk you control. When this lea
- oracle_text advisory -- Arid Mesa: oracle_text diverges (similarity 0.43); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Mountain or Plains card, put it onto the battl
- oracle_text advisory -- Decimator of the Provinces: oracle_text diverges (similarity 0.22); scryfall="Emerge {6}{G}{G}{G} (You may cast this spell by sacrificing a creature and paying the emerge cost reduced by t
- oracle_text advisory -- End-Raze Forerunners: oracle_text diverges (similarity 0.15); scryfall='Vigilance, trample, haste\nWhen this creature enters, other creatures you control get +2/+2 and gain vigilance
- oracle_text advisory -- Flinthoof Boar: oracle_text diverges (similarity 0.17); scryfall='This creature gets +1/+1 as long as you control a Mountain.\n{R}: This creature gains haste until end of turn.
- oracle_text advisory -- Herald of Ilharg: oracle_text diverges (similarity 0.24); scryfall='Trample\nWhenever you cast a creature spell, put two +1/+1 counters on this creature. If that spell has mana v
- oracle_text advisory -- Herald's Horn: oracle_text diverges (similarity 0.26); scryfall="As this artifact enters, choose a creature type.\nCreature spells you cast of the chosen type cost {1} less to
- oracle_text advisory -- Ilharg, the Raze-Boar: oracle_text diverges (similarity 0.21); scryfall="Trample\nWhenever Ilharg attacks, you may put a creature card from your hand onto the battlefield tapped and a
- oracle_text advisory -- Raggadragga, Goreguts Boss: oracle_text diverges (similarity 0.23); scryfall='Each creature you control with a mana ability gets +2/+2.\nWhenever a creature you control with a mana ability
- oracle_text advisory -- Gideon, Ally of Zendikar: oracle_text diverges (similarity 0.10); scryfall='+1: Until end of turn, Gideon becomes a 5/5 Human Soldier Ally creature with indestructible that\'s still a pl
- oracle_text advisory -- Basri, Tomorrow's Champion: oracle_text diverges (similarity 0.15); scryfall="{W}, {T}, Exert Basri: Create a 1/1 white Cat creature token with lifelink. (An exerted creature won't untap d
- oracle_text advisory -- Goblin Guide: oracle_text diverges (similarity 0.60); scryfall="Haste\nWhenever this creature attacks, defending player reveals the top card of their library. If it's a land 
- oracle_text advisory -- Light Up the Stage: oracle_text diverges (similarity 0.69); scryfall='Spectacle {R} (You may cast this spell for its spectacle cost rather than its mana cost if an opponent lost li
- oracle_text advisory -- Crystalline Sliver: oracle_text diverges (similarity 0.61); scryfall="All Slivers have shroud. (They can't be the targets of spells or abilities.)"
- oracle_text advisory -- Galerider Sliver: oracle_text diverges (similarity 0.41); scryfall='Sliver creatures you control have flying.'
- oracle_text advisory -- Striking Sliver: oracle_text diverges (similarity 0.31); scryfall='Sliver creatures you control have first strike. (They deal combat damage before creatures without first strike
- oracle_text advisory -- Cloudshredder Sliver: oracle_text diverges (similarity 0.48); scryfall='Sliver creatures you control have flying and haste.'
- oracle_text advisory -- Hibernation Sliver: oracle_text diverges (similarity 0.49); scryfall='All Slivers have "Pay 2 life: Return this permanent to its owner\'s hand."'
- oracle_text advisory -- Cavern of Souls: oracle_text diverges (similarity 0.40); scryfall="As this land enters, choose a creature type.\n{T}: Add {C}.\n{T}: Add one mana of any color. Spend this mana o
- oracle_text advisory -- Unclaimed Territory: oracle_text diverges (similarity 0.15); scryfall='As this land enters, choose a creature type.\n{T}: Add {C}.\n{T}: Add one mana of any color. Spend this mana o
- oracle_text advisory -- Secluded Courtyard: oracle_text diverges (similarity 0.21); scryfall='As this land enters, choose a creature type.\n{T}: Add {C}.\n{T}: Add one mana of any color. Spend this mana o
- oracle_text advisory -- Mutavault: oracle_text diverges (similarity 0.56); scryfall="{T}: Add {C}.\n{1}: This land becomes a 2/2 creature with all creature types until end of turn. It's still a l
- oracle_text advisory -- Aether Vial: oracle_text diverges (similarity 0.35); scryfall='At the beginning of your upkeep, you may put a charge counter on this artifact.\n{T}: You may put a creature c
- oracle_text advisory -- Reliquary Tower: oracle_text diverges (similarity 0.44); scryfall='You have no maximum hand size.\n{T}: Add {C}.'
- oracle_text advisory -- Dwarven Hold: oracle_text diverges (similarity 0.23); scryfall='This land enters tapped.\nYou may choose not to untap this land during your untap step.\nAt the beginning of y
- oracle_text advisory -- Mercadian Bazaar: oracle_text diverges (similarity 0.26); scryfall='This land enters tapped.\n{T}: Put a storage counter on this land.\n{T}, Remove any number of storage counters
- oracle_text advisory -- Rushwood Grove: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.\n{T}: Put a storage counter on this land.\n{T}, Remove any number of storage counters
- oracle_text advisory -- Hollow Trees: oracle_text diverges (similarity 0.34); scryfall='This land enters tapped.\nYou may choose not to untap this land during your untap step.\nAt the beginning of y
- oracle_text advisory -- Tinder Farm: oracle_text diverges (similarity 0.16); scryfall='This land enters tapped.\n{T}: Add {G}.\n{T}, Sacrifice this land: Add {R}{W}.'
- oracle_text advisory -- Maze of Ith: oracle_text diverges (similarity 0.23); scryfall='{T}: Untap target attacking creature. Prevent all combat damage that would be dealt to and dealt by that creat
- oracle_text advisory -- Drop of Honey: oracle_text diverges (similarity 0.26); scryfall="At the beginning of your upkeep, destroy the creature with the least power. It can't be regenerated. If two or
- oracle_text advisory -- Fall of the Titans: oracle_text diverges (similarity 0.19); scryfall='Surge {X}{R} (You may cast this spell for its surge cost if you or a teammate has cast another spell this turn
- oracle_text advisory -- Temple of Epiphany: oracle_text diverges (similarity 0.60); scryfall='This land enters tapped.\nWhen this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Thundering Falls: oracle_text diverges (similarity 0.63); scryfall='({T}: Add {U} or {R}.)\nThis land enters tapped.\nWhen this land enters, surveil 1. (Look at the top card of y
- oracle_text advisory -- Land's Edge: oracle_text diverges (similarity 0.51); scryfall='Discard a card: If the discarded card was a land card, this enchantment deals 2 damage to target player or pla
- oracle_text advisory -- Throes of Chaos: oracle_text diverges (similarity 0.06); scryfall='Cascade (When you cast this spell, exile cards from the top of your library until you exile a nonland card tha
- oracle_text advisory -- Tournament Grounds: oracle_text diverges (similarity 0.37); scryfall='{T}: Add {C}.\n{T}: Add {R}, {W}, or {B}. Spend this mana only to cast a Knight or Equipment spell.'
- oracle_text advisory -- Dauntless Bodyguard: oracle_text diverges (similarity 0.55); scryfall='As this creature enters, choose another creature you control.\nSacrifice this creature: The chosen creature ga
- oracle_text advisory -- Venerable Knight: oracle_text diverges (similarity 0.52); scryfall='When this creature dies, put a +1/+1 counter on target Knight you control.'
- oracle_text advisory -- Acclaimed Contender: oracle_text diverges (similarity 0.45); scryfall='When this creature enters, if you control another Knight, look at the top five cards of your library. You may 
- oracle_text advisory -- Knight Exemplar: oracle_text diverges (similarity 0.27); scryfall='First strike (This creature deals combat damage before creatures without first strike.)\nOther Knight creature
- oracle_text advisory -- Valiant Knight: oracle_text diverges (similarity 0.18); scryfall='Other Knights you control get +1/+1.\n{3}{W}{W}: Knights you control gain double strike until end of turn.'
- oracle_text advisory -- Kinsbaile Cavalier: oracle_text diverges (similarity 0.05); scryfall='Knight creatures you control have double strike.'
- oracle_text advisory -- Marshal of Zhalfir: oracle_text diverges (similarity 0.49); scryfall='Other Knights you control get +1/+1.\n{W}{U}, {T}: Tap another target creature.'
- oracle_text advisory -- Haytham Kenway: oracle_text diverges (similarity 0.53); scryfall='Protection from Assassins\nOther Knights you control get +2/+2 and have protection from Assassins.\nWhen Hayth
- oracle_text advisory -- Adeline, Resplendent Cathar: oracle_text diverges (similarity 0.76); scryfall="Vigilance\nAdeline's power is equal to the number of creatures you control.\nWhenever you attack, for each opp
- oracle_text advisory -- Accorder Paladin: oracle_text diverges (similarity 0.33); scryfall='Battle cry (Whenever this creature attacks, each other attacking creature gets +1/+0 until end of turn.)'
- oracle_text advisory -- Silverblade Paladin: oracle_text diverges (similarity 0.25); scryfall='Soulbond (You may pair this creature with another unpaired creature when either enters. They remain paired for
- oracle_text advisory -- Niv-Mizzet, the Firemind: oracle_text diverges (similarity 0.16); scryfall='Flying\nWhenever you draw a card, Niv-Mizzet deals 1 damage to any target.\n{T}: Draw a card.'
- oracle_text advisory -- Niv-Mizzet, Parun: oracle_text diverges (similarity 0.23); scryfall="This spell can't be countered.\nFlying\nWhenever you draw a card, Niv-Mizzet deals 1 damage to any target.\nWh
- oracle_text advisory -- Curiosity: oracle_text diverges (similarity 0.16); scryfall='Enchant creature\nWhenever enchanted creature deals damage to an opponent, you may draw a card.'
- oracle_text advisory -- Tandem Lookout: oracle_text diverges (similarity 0.38); scryfall='Soulbond (You may pair this creature with another unpaired creature when either enters. They remain paired for
- oracle_text advisory -- Hero of Bladehold: oracle_text diverges (similarity 0.50); scryfall='Battle cry (Whenever this creature attacks, each other attacking creature gets +1/+0 until end of turn.)\nWhen
- oracle_text advisory -- Windswept Heath: oracle_text diverges (similarity 0.18); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Forest or Plains card, put it onto the battlef
- oracle_text advisory -- Marsh Flats: oracle_text diverges (similarity 0.32); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Plains or Swamp card, put it onto the battlefi
- oracle_text advisory -- Bloodstained Mire: oracle_text diverges (similarity 0.32); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Swamp or Mountain card, put it onto the battle
- oracle_text advisory -- Wooded Foothills: oracle_text diverges (similarity 0.27); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Mountain or Forest card, put it onto the battl
- oracle_text advisory -- Grove of the Burnwillows: oracle_text diverges (similarity 0.20); scryfall='{T}: Add {C}.\n{T}: Add {R} or {G}. Each opponent gains 1 life.'
- oracle_text advisory -- Ignoble Hierarch: oracle_text diverges (similarity 0.56); scryfall='Exalted (Whenever a creature you control attacks alone, that creature gets +1/+1 until end of turn.)\n{T}: Add
- oracle_text advisory -- Skyshroud Cutter: oracle_text diverges (similarity 0.38); scryfall="If you control a Forest, rather than pay this spell's mana cost, you may have each other player gain 5 life."
- oracle_text advisory -- Plague Drone: oracle_text diverges (similarity 0.70); scryfall='Flying\nRot Fly — If an opponent would gain life, that player loses that much life instead.'
- oracle_text advisory -- Aria of Flame: oracle_text diverges (similarity 0.78); scryfall='When this enchantment enters, each opponent gains 10 life.\nWhenever you cast an instant or sorcery spell, put
- oracle_text advisory -- Fiery Justice: oracle_text diverges (similarity 0.54); scryfall='Fiery Justice deals 5 damage divided as you choose among any number of targets. Target opponent gains 5 life.'
- oracle_text advisory -- Swords to Plowshares: oracle_text diverges (similarity 0.17); scryfall='Exile target creature. Its controller gains life equal to its power.'
- oracle_text advisory -- Invigorate: oracle_text diverges (similarity 0.52); scryfall="If you control a Forest, rather than pay this spell's mana cost, you may have an opponent gain 3 life.\nTarget
- oracle_text advisory -- Reverent Silence: oracle_text diverges (similarity 0.38); scryfall="If you control a Forest, rather than pay this spell's mana cost, you may have each other player gain 6 life.\n
- oracle_text advisory -- Idyllic Tutor: oracle_text diverges (similarity 0.30); scryfall='Search your library for an enchantment card, reveal it, put it into your hand, then shuffle.'
- oracle_text advisory -- Enlightened Tutor: oracle_text diverges (similarity 0.32); scryfall='Search your library for an artifact or enchantment card, reveal it, then shuffle and put that card on top.'
- oracle_text advisory -- Forbidden Orchard: oracle_text diverges (similarity 0.22); scryfall='{T}: Add one mana of any color.\nWhenever you tap this land for mana, target opponent creates a 1/1 colorless 
- oracle_text advisory -- Reflecting Pool: oracle_text diverges (similarity 0.26); scryfall='{T}: Add one mana of any type that a land you control could produce.'
- oracle_text advisory -- Izzet Signet: oracle_text diverges (similarity 0.05); scryfall='{1}, {T}: Add {U}{R}.'
- oracle_text advisory -- Ponder: oracle_text diverges (similarity 0.14); scryfall='Look at the top three cards of your library, then put them back in any order. You may shuffle.\nDraw a card.'
- oracle_text advisory -- Preordain: oracle_text diverges (similarity 0.27); scryfall='Scry 2, then draw a card. (To scry 2, look at the top two cards of your library, then put any number of them o
- oracle_text advisory -- Expressive Iteration: oracle_text diverges (similarity 0.45); scryfall='Look at the top three cards of your library. Put one of them into your hand, put one of them on the bottom of 
- oracle_text advisory -- Crackle with Power: oracle_text diverges (similarity 0.17); scryfall='Crackle with Power deals five times X damage to each of up to X targets.'
- oracle_text advisory -- Remand: oracle_text diverges (similarity 0.12); scryfall="Counter target spell. If that spell is countered this way, put it into its owner's hand instead of into that p
- oracle_text advisory -- Memory Lapse: oracle_text diverges (similarity 0.69); scryfall="Counter target spell. If that spell is countered this way, put it on top of its owner's library instead of int
- oracle_text advisory -- Distorting Wake: oracle_text diverges (similarity 0.34); scryfall="Return X target nonland permanents to their owners' hands."
- oracle_text advisory -- Icy Blast: oracle_text diverges (similarity 0.64); scryfall="Tap X target creatures.\nFerocious — If you control a creature with power 4 or greater, those creatures don't 
- oracle_text advisory -- Hinata, Dawn-Crowned: oracle_text diverges (similarity 0.31); scryfall='Flying, trample\nSpells you cast cost {1} less to cast for each target.\nSpells your opponents cast cost {1} m
- oracle_text advisory -- Izzet Boilerworks: oracle_text diverges (similarity 0.38); scryfall="This land enters tapped.\nWhen this land enters, return a land you control to its owner's hand.\n{T}: Add {U}{
- oracle_text advisory -- Orzhov Basilica: oracle_text diverges (similarity 0.38); scryfall="This land enters tapped.\nWhen this land enters, return a land you control to its owner's hand.\n{T}: Add {W}{
- oracle_text advisory -- Soulfire Eruption: oracle_text diverges (similarity 0.28); scryfall="Choose any number of target creatures, planeswalkers, and/or players. For each of them, exile the top card of 
- oracle_text advisory -- Magma Opus: oracle_text diverges (similarity 0.46); scryfall='Magma Opus deals 4 damage divided as you choose among any number of targets. Tap two target permanents. Create
- oracle_text advisory -- Reality Spasm: oracle_text diverges (similarity 0.20); scryfall='Choose one —\n• Tap X target permanents.\n• Untap X target permanents.'
- oracle_text advisory -- Ornithopter of Paradise: oracle_text diverges (similarity 0.13); scryfall='Flying\n{T}: Add one mana of any color.'
- oracle_text advisory -- Gamble: oracle_text diverges (similarity 0.22); scryfall='Search your library for a card, put that card into your hand, discard a card at random, then shuffle.'
- oracle_text advisory -- Irencrag Feat: oracle_text diverges (similarity 0.10); scryfall='Add seven {R}. You can cast only one more spell this turn.'
- oracle_text advisory -- Pyretic Ritual: oracle_text diverges (similarity 0.05); scryfall='Add {R}{R}{R}.'
- oracle_text advisory -- Seething Song: oracle_text diverges (similarity 0.08); scryfall='Add {R}{R}{R}{R}{R}.'
- oracle_text advisory -- Desperate Ritual: oracle_text diverges (similarity 0.18); scryfall="Add {R}{R}{R}.\nSplice onto Arcane {1}{R} (As you cast an Arcane spell, you may reveal this card from your han
- oracle_text advisory -- Dragonlord Kolaghan: oracle_text diverges (similarity 0.53); scryfall='Flying, haste\nOther creatures you control have haste.\nWhenever an opponent casts a creature or planeswalker 
- oracle_text advisory -- Karrthus, Tyrant of Jund: oracle_text diverges (similarity 0.37); scryfall='Flying, haste\nWhen Karrthus enters, gain control of all Dragons, then untap all Dragons.\nOther Dragon creatu
- oracle_text advisory -- Ruby Medallion: oracle_text diverges (similarity 0.17); scryfall='Red spells you cast cost {1} less to cast.'
- oracle_text advisory -- Lotus Bloom: oracle_text diverges (similarity 0.23); scryfall='Suspend 3—{0} (Rather than cast this card from your hand, pay {0} and exile it with three time counters on it.
- oracle_text advisory -- Rite of Flame: oracle_text diverges (similarity 0.21); scryfall='Add {R}{R}, then add {R} for each card named Rite of Flame in each graveyard.'
- oracle_text advisory -- Scourge of Valkas: oracle_text diverges (similarity 0.32); scryfall='Flying\nWhenever this creature or another Dragon you control enters, it deals X damage to any target, where X 
- oracle_text advisory -- Lathliss, Dragon Queen: oracle_text diverges (similarity 0.31); scryfall='Flying\nWhenever another nontoken Dragon you control enters, create a 5/5 red Dragon creature token with flyin
- oracle_text advisory -- Utvara Hellkite: oracle_text diverges (similarity 0.24); scryfall='Flying\nWhenever a Dragon you control attacks, create a 6/6 red Dragon creature token with flying.'
- oracle_text advisory -- Dragonstorm: oracle_text diverges (similarity 0.16); scryfall='Search your library for a Dragon permanent card, put it onto the battlefield, then shuffle.\nStorm (When you c
- oracle_text advisory -- Apex of Power: oracle_text diverges (similarity 0.15); scryfall='Exile the top seven cards of your library. Until end of turn, you may cast spells from among them.\nIf this sp
- oracle_text advisory -- Slippery Bogle: oracle_text diverges (similarity 0.41); scryfall="Hexproof (This creature can't be the target of spells or abilities your opponents control.)"
- oracle_text advisory -- Gladecover Scout: oracle_text diverges (similarity 0.76); scryfall="Hexproof (This creature can't be the target of spells or abilities your opponents control.)"
- oracle_text advisory -- Kor Spiritdancer: oracle_text diverges (similarity 0.53); scryfall='This creature gets +2/+2 for each Aura attached to it.\nWhenever you cast an Aura spell, you may draw a card.'
- oracle_text advisory -- Light-Paws, Emperor's Voice: oracle_text diverges (similarity 0.74); scryfall='Whenever an Aura you control enters, if you cast it, you may search your library for an Aura card with mana va
- oracle_text advisory -- Ethereal Armor: oracle_text diverges (similarity 0.33); scryfall='Enchant creature\nEnchanted creature gets +1/+1 for each enchantment you control and has first strike.'
- oracle_text advisory -- Rancor: oracle_text diverges (similarity 0.68); scryfall="Enchant creature\nEnchanted creature gets +2/+0 and has trample.\nWhen this Aura is put into a graveyard from 
- oracle_text advisory -- Daybreak Coronet: oracle_text diverges (similarity 0.35); scryfall='Enchant creature with another Aura attached to it\nEnchanted creature gets +3/+3 and has first strike, vigilan
- oracle_text advisory -- Armadillo Cloak: oracle_text diverges (similarity 0.77); scryfall='Enchant creature\nEnchanted creature gets +2/+2 and has trample.\nWhenever enchanted creature deals damage, yo
- oracle_text advisory -- Hyena Umbra: oracle_text diverges (similarity 0.52); scryfall='Enchant creature\nEnchanted creature gets +1/+1 and has first strike.\nUmbra armor (If enchanted creature woul
- oracle_text advisory -- Spirit Mantle: oracle_text diverges (similarity 0.66); scryfall='Enchant creature\nEnchanted creature gets +1/+1 and has protection from creatures.'
- oracle_text advisory -- Spider Umbra: oracle_text diverges (similarity 0.40); scryfall='Enchant creature\nEnchanted creature gets +1/+1 and has reach. (It can block creatures with flying.)\nUmbra ar
- oracle_text advisory -- Ancestral Mask: oracle_text diverges (similarity 0.59); scryfall='Enchant creature\nEnchanted creature gets +2/+2 for each other enchantment on the battlefield.'
- oracle_text advisory -- Alpha Authority: oracle_text diverges (similarity 0.54); scryfall="Enchant creature\nEnchanted creature has hexproof and can't be blocked by more than one creature."
- oracle_text advisory -- Gryff's Boon: oracle_text diverges (similarity 0.75); scryfall='Enchant creature\nEnchanted creature gets +1/+0 and has flying.\n{3}{W}: Return this card from your graveyard 
- oracle_text advisory -- Audacity: oracle_text diverges (similarity 0.59); scryfall="Enchant creature\nEnchanted creature gets +2/+0 and has trample. (It can deal excess combat damage to the play
- oracle_text advisory -- All That Glitters: oracle_text diverges (similarity 0.57); scryfall='Enchant creature\nEnchanted creature gets +1/+1 for each artifact and/or enchantment you control.'
- oracle_text advisory -- Spirit Link: oracle_text diverges (similarity 0.47); scryfall='Enchant creature (Target a creature as you cast this. This card enters attached to that creature.)\nWhenever e
- oracle_text advisory -- Lion Umbra: oracle_text diverges (similarity 0.77); scryfall='Enchant modified creature (Equipment, Auras its controller controls, and counters are modifications.)\nEnchant
- oracle_text advisory -- Brushland: oracle_text diverges (similarity 0.28); scryfall='{T}: Add {C}.\n{T}: Add {G} or {W}. This land deals 1 damage to you.'
- oracle_text advisory -- Branchloft Pathway: oracle_text diverges (similarity 0.07); scryfall='{T}: Add {G}.'
- oracle_text advisory -- Darkbore Pathway: oracle_text diverges (similarity 0.07); scryfall='{T}: Add {B}.'
- oracle_text advisory -- Goblin King: oracle_text diverges (similarity 0.31); scryfall='Other Goblins get +1/+1 and have mountainwalk.'
- oracle_text advisory -- Goblin Chieftain: oracle_text diverges (similarity 0.41); scryfall='Haste (This creature can attack and {T} as soon as it comes under your control.)\nOther Goblin creatures you c
- oracle_text advisory -- Goblin Warchief: oracle_text diverges (similarity 0.52); scryfall='Goblin spells you cast cost {1} less to cast.\nGoblins you control have haste.'
- oracle_text advisory -- Goblin Piledriver: oracle_text diverges (similarity 0.43); scryfall="Protection from blue (This creature can't be blocked, targeted, dealt damage, or enchanted by anything blue.)\
- oracle_text advisory -- Goblin Matron: oracle_text diverges (similarity 0.66); scryfall='When this creature enters, you may search your library for a Goblin card, reveal that card, put it into your h
- oracle_text advisory -- Mogg War Marshal: oracle_text diverges (similarity 0.56); scryfall='Echo {1}{R} (At the beginning of your upkeep, if this came under your control since the beginning of your last
- oracle_text advisory -- Siege-Gang Commander: oracle_text diverges (similarity 0.58); scryfall='When this creature enters, create three 1/1 red Goblin creature tokens.\n{1}{R}, Sacrifice a Goblin: This crea
- oracle_text advisory -- Skirk Prospector: oracle_text diverges (similarity 0.31); scryfall='Sacrifice a Goblin: Add {R}.'
- oracle_text advisory -- Krenko, Mob Boss: oracle_text diverges (similarity 0.43); scryfall='{T}: Create X 1/1 red Goblin creature tokens, where X is the number of Goblins you control.'
- oracle_text advisory -- Pashalik Mons: oracle_text diverges (similarity 0.52); scryfall='Whenever Pashalik Mons or another Goblin you control dies, Pashalik Mons deals 1 damage to any target.\n{3}{R}
- oracle_text advisory -- Rundvelt Hordemaster: oracle_text diverges (similarity 0.36); scryfall="Other Goblins you control get +1/+1.\nWhenever this creature or another Goblin you control dies, exile the top
- oracle_text advisory -- Goblin Lackey: oracle_text diverges (similarity 0.56); scryfall='Whenever this creature deals damage to a player, you may put a Goblin permanent card from your hand onto the b
- oracle_text advisory -- Muxus, Goblin Grandee: oracle_text diverges (similarity 0.46); scryfall='When Muxus enters, reveal the top six cards of your library. Put all Goblin creature cards with mana value 5 o
- oracle_text advisory -- Goblin Chainwhirler: oracle_text diverges (similarity 0.24); scryfall='First strike\nWhen this creature enters, it deals 1 damage to each opponent and each creature and planeswalker
- oracle_text advisory -- Twinshot Sniper: oracle_text diverges (similarity 0.50); scryfall='Reach\nWhen this creature enters, it deals 2 damage to any target.\nChannel — {1}{R}, Discard this card: It de
- oracle_text advisory -- Stingscourger: oracle_text diverges (similarity 0.71); scryfall="Echo {3}{R} (At the beginning of your upkeep, if this came under your control since the beginning of your last
- oracle_text advisory -- Hunted Phantasm: oracle_text diverges (similarity 0.34); scryfall="This creature can't be blocked.\nWhen this creature enters, target opponent creates five 1/1 red Goblin creatu
- oracle_text advisory -- Suture Priest: oracle_text diverges (similarity 0.49); scryfall='Whenever another creature you control enters, you may gain 1 life.\nWhenever a creature an opponent controls e
- oracle_text advisory -- Massacre Wurm: oracle_text diverges (similarity 0.38); scryfall='When this creature enters, creatures your opponents control get -2/-2 until end of turn.\nWhenever a creature 
- oracle_text advisory -- Soul Warden: oracle_text diverges (similarity 0.15); scryfall='Whenever another creature enters, you gain 1 life.'
- oracle_text advisory -- Essence Warden: oracle_text diverges (similarity 0.24); scryfall='Whenever another creature enters, you gain 1 life.'
- oracle_text advisory -- City of Brass: oracle_text diverges (similarity 0.13); scryfall='Whenever this land becomes tapped, it deals 1 damage to you.\n{T}: Add one mana of any color.'
- oracle_text advisory -- Defense of the Heart: oracle_text diverges (similarity 0.43); scryfall='At the beginning of your upkeep, if an opponent controls three or more creatures, sacrifice this enchantment, 
- oracle_text advisory -- Sylvan Scrying: oracle_text diverges (similarity 0.47); scryfall='Search your library for a land card, reveal it, put it into your hand, then shuffle.'
- oracle_text advisory -- Crop Rotation: oracle_text diverges (similarity 0.42); scryfall='As an additional cost to cast this spell, sacrifice a land.\nSearch your library for a land card, put that car
- oracle_text advisory -- Varchild's War-Riders: oracle_text diverges (similarity 0.58); scryfall='Cumulative upkeep—Have an opponent create a 1/1 red Survivor creature token. (At the beginning of your upkeep,
- oracle_text advisory -- Azorius Chancery: oracle_text diverges (similarity 0.38); scryfall="This land enters tapped.\nWhen this land enters, return a land you control to its owner's hand.\n{T}: Add {W}{
- oracle_text advisory -- Tree of Tales: oracle_text diverges (similarity 0.15); scryfall='{T}: Add {G}.'
- oracle_text advisory -- Misty Rainforest: oracle_text diverges (similarity 0.15); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Forest or Island card, put it onto the battlef
- oracle_text advisory -- Verdant Catacombs: oracle_text diverges (similarity 0.26); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Swamp or Forest card, put it onto the battlefi
- oracle_text advisory -- Scalding Tarn: oracle_text diverges (similarity 0.16); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for an Island or Mountain card, put it onto the batt
- oracle_text advisory -- Cosmic Spider-Man: oracle_text diverges (similarity 0.33); scryfall='Flying, first strike, trample, lifelink, haste\nAt the beginning of combat on your turn, other Spiders you con
- oracle_text advisory -- Mana Cannons: oracle_text diverges (similarity 0.44); scryfall='Whenever you cast a multicolored spell, this enchantment deals X damage to any target, where X is the number o
- oracle_text advisory -- Ancient Cornucopia: oracle_text diverges (similarity 0.43); scryfall="Whenever you cast a spell that's one or more colors, you may gain 1 life for each of that spell's colors. Do t
- oracle_text advisory -- Two-Headed Hellkite: oracle_text diverges (similarity 0.26); scryfall='Flying, menace, haste\nWhenever this creature attacks, draw two cards.'
- oracle_text advisory -- Progenitus: oracle_text diverges (similarity 0.28); scryfall="Protection from everything\nIf Progenitus would be put into a graveyard from anywhere, reveal Progenitus and s
- oracle_text advisory -- Faeburrow Elder: oracle_text diverges (similarity 0.36); scryfall='Vigilance\nThis creature gets +1/+1 for each color among permanents you control.\n{T}: For each color among pe
- oracle_text advisory -- Bloom Tender: oracle_text diverges (similarity 0.52); scryfall='Vivid — {T}: For each color among permanents you control, add one mana of that color.'
- oracle_text advisory -- Deathrite Shaman: oracle_text diverges (similarity 0.46); scryfall='{T}: Exile target land card from a graveyard. Add one mana of any color. (Activate only as an instant.)\n{B}, 
- oracle_text advisory -- Lightning Greaves: oracle_text diverges (similarity 0.18); scryfall="Equipped creature has haste and shroud. (It can't be the target of spells or abilities.)\nEquip {0}"
- oracle_text advisory -- Maelstrom Archangel: oracle_text diverges (similarity 0.31); scryfall='Flying\nWhenever this creature deals combat damage to a player, you may cast a spell from your hand without pa
- oracle_text advisory -- Jared Carthalion: oracle_text diverges (similarity 0.60); scryfall="+1: Create a 3/3 Kavu creature token with trample that's all colors.\n−3: Choose up to two target creatures. F
- oracle_text advisory -- Nicol Bolas, Planeswalker: oracle_text diverges (similarity 0.21); scryfall="+3: Destroy target noncreature permanent.\n−2: Gain control of target creature.\n−9: Nicol Bolas deals 7 damag
- oracle_text advisory -- Oko, Thief of Crowns: oracle_text diverges (similarity 0.42); scryfall='+2: Create a Food token. (It\'s an artifact with "{2}, {T}, Sacrifice this token: You gain 3 life.")\n+1: Targ
- oracle_text advisory -- Garth One-Eye: oracle_text diverges (similarity 0.34); scryfall="{T}: Choose a card name that hasn't been chosen from among Disenchant, Braingeyser, Terror, Shivan Dragon, Reg
- oracle_text advisory -- Black Lotus: oracle_text diverges (similarity 0.36); scryfall='{T}, Sacrifice this artifact: Add three mana of any one color.'
- oracle_text advisory -- Braingeyser: oracle_text diverges (similarity 0.03); scryfall='Target player draws X cards.'
- oracle_text advisory -- Terror: oracle_text diverges (similarity 0.32); scryfall="Destroy target nonartifact, nonblack creature. It can't be regenerated."
- oracle_text advisory -- Shivan Dragon: oracle_text diverges (similarity 0.32); scryfall='Flying\n{R}: This creature gets +1/+0 until end of turn.'
- oracle_text advisory -- Regrowth: oracle_text diverges (similarity 0.46); scryfall='Return target card from your graveyard to your hand.'
- oracle_text advisory -- Unite the Coalition: oracle_text diverges (similarity 0.21); scryfall="Choose five. You may choose the same mode more than once.\n• Target permanent phases out.\n• Target player dra
- oracle_text advisory -- Disenchant: oracle_text diverges (similarity 0.21); scryfall='Destroy target artifact or enchantment.'
- oracle_text advisory -- Mirrorwing Dragon: oracle_text diverges (similarity 0.42); scryfall='Flying\nWhenever a player casts an instant or sorcery spell that targets only this creature, that player copie
- oracle_text advisory -- Zada, Hedron Grinder: oracle_text diverges (similarity 0.57); scryfall='Whenever you cast an instant or sorcery spell that targets only Zada, copy that spell for each other creature 
- oracle_text advisory -- Goblin Instigator: oracle_text diverges (similarity 0.32); scryfall='When this creature enters, create a 1/1 red Goblin creature token.'
- oracle_text advisory -- Fists of Flame: oracle_text diverges (similarity 0.36); scryfall="Draw a card. Until end of turn, target creature gains trample and gets +1/+0 for each card you've drawn this t
- oracle_text advisory -- Luxurious Libation: oracle_text diverges (similarity 0.24); scryfall='Target creature gets +X/+X until end of turn. Create a 1/1 green and white Citizen creature token.'
- oracle_text advisory -- Fortifying Draught: oracle_text diverges (similarity 0.33); scryfall='You gain 2 life. Target creature gets +X/+X until end of turn, where X is the amount of life you gained this t
- oracle_text advisory -- Gold Rush: oracle_text diverges (similarity 0.36); scryfall='Create a Treasure token. Until end of turn, up to one target creature gets +2/+2 for each Treasure you control
- oracle_text advisory -- Ancestral Anger: oracle_text diverges (similarity 0.52); scryfall='Target creature gains trample and gets +X/+0 until end of turn, where X is 1 plus the number of cards named An
- oracle_text advisory -- Oracle's Restoration: oracle_text diverges (similarity 0.10); scryfall='Target creature you control gets +1/+1 until end of turn. You draw a card and gain 1 life.'
- oracle_text advisory -- Expedite: oracle_text diverges (similarity 0.29); scryfall='Target creature gains haste until end of turn.\nDraw a card.'
- oracle_text advisory -- Impolite Entrance: oracle_text diverges (similarity 0.18); scryfall='Target creature gains trample and haste until end of turn.\nDraw a card.'
- oracle_text advisory -- Scale the Heights: oracle_text diverges (similarity 0.49); scryfall='Put a +1/+1 counter on up to one target creature. You gain 2 life. You may play an additional land this turn.\
- oracle_text advisory -- Twinflame: oracle_text diverges (similarity 0.42); scryfall="Strive — This spell costs {2}{R} more to cast for each target beyond the first.\nChoose any number of target c
- oracle_text advisory -- Gruul Turf: oracle_text diverges (similarity 0.39); scryfall="This land enters tapped.\nWhen this land enters, return a land you control to its owner's hand.\n{T}: Add {R}{
- oracle_text advisory -- Kazandu Refuge: oracle_text diverges (similarity 0.50); scryfall='This land enters tapped.\nWhen this land enters, you gain 1 life.\n{T}: Add {R} or {G}.'
- oracle_text advisory -- Rootbound Crag: oracle_text diverges (similarity 0.43); scryfall='This land enters tapped unless you control a Mountain or a Forest.\n{T}: Add {R} or {G}.'
- oracle_text advisory -- Colossus Hammer: oracle_text diverges (similarity 0.25); scryfall='Equipped creature gets +10/+10 and loses flying.\nEquip {8} ({8}: Attach to target creature you control. Equip
- oracle_text advisory -- Loxodon Warhammer: oracle_text diverges (similarity 0.36); scryfall='Equipped creature gets +3/+0 and has trample and lifelink.\nEquip {3}'
- oracle_text advisory -- Shadowspear: oracle_text diverges (similarity 0.54); scryfall='Equipped creature gets +1/+1 and has trample and lifelink.\n{1}: Permanents your opponents control lose hexpro
- oracle_text advisory -- Grafted Wargear: oracle_text diverges (similarity 0.52); scryfall='Equipped creature gets +3/+2.\nWhenever this Equipment becomes unattached from a permanent, sacrifice that per
- oracle_text advisory -- O-Naginata: oracle_text diverges (similarity 0.49); scryfall='This Equipment can be attached only to a creature with power 3 or greater.\nEquipped creature gets +3/+0 and h
- oracle_text advisory -- Ancient Den: oracle_text diverges (similarity 0.02); scryfall='{T}: Add {W}.'
- oracle_text advisory -- Bone Saw: oracle_text diverges (similarity 0.29); scryfall='Equipped creature gets +1/+0.\nEquip {1} ({1}: Attach to target creature you control. Equip only as a sorcery.
- oracle_text advisory -- Paradise Mantle: oracle_text diverges (similarity 0.10); scryfall='Equipped creature has "{T}: Add one mana of any color."\nEquip {1}'
- oracle_text advisory -- Cathar's Shield: oracle_text diverges (similarity 0.17); scryfall='Equipped creature gets +0/+3 and has vigilance.\nEquip {3} ({3}: Attach to target creature you control. Equip 
- oracle_text advisory -- Accorder's Shield: oracle_text diverges (similarity 0.23); scryfall="Equipped creature gets +0/+3 and has vigilance. (Attacking doesn't cause it to tap.)\nEquip {3} ({3}: Attach t
- oracle_text advisory -- Kite Shield: oracle_text diverges (similarity 0.52); scryfall='Equipped creature gets +0/+3.\nEquip {3} ({3}: Attach to target creature you control. Equip only as a sorcery.
- oracle_text advisory -- Spidersilk Net: oracle_text diverges (similarity 0.22); scryfall='Equipped creature gets +0/+2 and has reach. (It can block creatures with flying.)\nEquip {2} ({2}: Attach to t
- oracle_text advisory -- Golem-Skin Gauntlets: oracle_text diverges (similarity 0.17); scryfall='Equipped creature gets +1/+0 for each Equipment attached to it.\nEquip {2} ({2}: Attach to target creature you
- oracle_text advisory -- Skateboard: oracle_text diverges (similarity 0.19); scryfall='When this Equipment enters, tap target permanent.\nEquipped creature gets +1/+0 and has haste.\nEquip {1} ({1}
- oracle_text advisory -- Dragonfire Blade: oracle_text diverges (similarity 0.17); scryfall='Equipped creature gets +2/+2 and has hexproof from monocolored.\nEquip {4}. This ability costs {1} less to act
- oracle_text advisory -- Deconstruction Hammer: oracle_text diverges (similarity 0.17); scryfall='Equipped creature gets +1/+1 and has "{3}, {T}, Sacrifice Deconstruction Hammer: Destroy target artifact or en
- oracle_text advisory -- Sram, Senior Edificer: oracle_text diverges (similarity 0.08); scryfall='Whenever you cast an Aura, Equipment, or Vehicle spell, draw a card.'
- oracle_text advisory -- Cid, Freeflier Pilot: oracle_text diverges (similarity 0.13); scryfall='Equipment and Vehicle spells you cast cost {1} less to cast.\nJump — During your turn, Cid has flying.\n{2}, {
- oracle_text advisory -- Sigarda's Aid: oracle_text diverges (similarity 0.14); scryfall='You may cast Aura and Equipment spells as though they had flash.\nWhenever an Equipment you control enters, yo
- oracle_text advisory -- Dwalin, Weaponmaster: oracle_text diverges (similarity 0.12); scryfall='First strike\nWhenever Dwalin enters or attacks, put a hone counter on each Equipment you control. (Each hone 
- oracle_text advisory -- Ardenn, Intrepid Archaeologist: oracle_text diverges (similarity 0.17); scryfall='At the beginning of combat on your turn, you may attach any number of Auras and Equipment you control to targe
- oracle_text advisory -- Umezawa's Jitte: oracle_text diverges (similarity 0.47); scryfall="Whenever equipped creature deals combat damage, put two charge counters on Umezawa's Jitte.\nRemove a charge c
- oracle_text advisory -- Kor Duelist: oracle_text diverges (similarity 0.43); scryfall='As long as this creature is equipped, it has double strike. (It deals both first-strike and regular combat dam
- oracle_text advisory -- Puresteel Paladin: oracle_text diverges (similarity 0.34); scryfall='Whenever an Equipment you control enters, you may draw a card.\nMetalcraft — Equipment you control have equip 
- oracle_text advisory -- Balan, Wandering Knight: oracle_text diverges (similarity 0.30); scryfall='First strike\nBalan has double strike as long as two or more Equipment are attached to it.\n{1}{W}: Attach all
- oracle_text advisory -- Armored Skyhunter: oracle_text diverges (similarity 0.49); scryfall='Flying\nWhenever this creature attacks, look at the top six cards of your library. You may put an Aura or Equi
- oracle_text advisory -- Kemba, Kha Regent: oracle_text diverges (similarity 0.34); scryfall='At the beginning of your upkeep, create a 2/2 white Cat creature token for each Equipment attached to Kemba.'
- oracle_text advisory -- Stoneforge Mystic: oracle_text diverges (similarity 0.44); scryfall='When this creature enters, you may search your library for an Equipment card, reveal it, put it into your hand
- oracle_text advisory -- Unexpectedly Absent: oracle_text diverges (similarity 0.28); scryfall="Put target nonland permanent into its owner's library just beneath the top X cards of that library."
- oracle_text advisory -- Boros Garrison: oracle_text diverges (similarity 0.34); scryfall="This land enters tapped.\nWhen this land enters, return a land you control to its owner's hand.\n{T}: Add {R}{
- oracle_text advisory -- Elvish Archdruid: oracle_text diverges (similarity 0.38); scryfall='Other Elf creatures you control get +1/+1.\n{T}: Add {G} for each Elf you control.'
- oracle_text advisory -- Priest of Titania: oracle_text diverges (similarity 0.28); scryfall='{T}: Add {G} for each Elf on the battlefield.'
- oracle_text advisory -- Immaculate Magistrate: oracle_text diverges (similarity 0.16); scryfall='{T}: Put a +1/+1 counter on target creature for each Elf you control.'
- oracle_text advisory -- Joraga Warcaller: oracle_text diverges (similarity 0.31); scryfall='Multikicker {1}{G} (You may pay an additional {1}{G} any number of times as you cast this spell.)\nThis creatu
- oracle_text advisory -- Allosaurus Shepherd: oracle_text diverges (similarity 0.22); scryfall="This spell can't be countered.\nGreen spells you control can't be countered.\n{4}{G}{G}: Until end of turn, ea
- oracle_text advisory -- Taunting Elf: oracle_text diverges (similarity 0.13); scryfall='All creatures able to block this creature do so.'
- oracle_text advisory -- Elvish Clancaller: oracle_text diverges (similarity 0.33); scryfall='Other Elves you control get +1/+1.\n{4}{G}{G}, {T}: Search your library for a card named Elvish Clancaller, pu
- oracle_text advisory -- Galadhrim Brigade: oracle_text diverges (similarity 0.32); scryfall='Squad {1}{G} (As an additional cost to cast this spell, you may pay {1}{G} any number of times. When this crea
- oracle_text advisory -- Leaf-Crowned Visionary: oracle_text diverges (similarity 0.22); scryfall='Other Elves you control get +1/+1.\nWhenever you cast an Elf spell, you may pay {G}. If you do, draw a card.'
- oracle_text advisory -- Marwyn, the Nurturer: oracle_text diverges (similarity 0.31); scryfall="Whenever another Elf you control enters, put a +1/+1 counter on Marwyn.\n{T}: Add an amount of {G} equal to Ma
- oracle_text advisory -- Arbor Elf: oracle_text diverges (similarity 0.03); scryfall='{T}: Untap target Forest.'
- oracle_text advisory -- Wirewood Lodge: oracle_text diverges (similarity 0.11); scryfall='{T}: Add {C}.\n{G}, {T}: Untap target Elf.'
- oracle_text advisory -- Worldly Tutor: oracle_text diverges (similarity 0.41); scryfall='Search your library for a creature card, reveal it, then shuffle and put the card on top.'
- oracle_text advisory -- Mirri's Guile: oracle_text diverges (similarity 0.44); scryfall='At the beginning of your upkeep, you may look at the top three cards of your library, then put them back in an
- oracle_text advisory -- Call of the Wild: oracle_text diverges (similarity 0.52); scryfall="{2}{G}{G}: Reveal the top card of your library. If it's a creature card, put it onto the battlefield. Otherwis
- oracle_text advisory -- Hornet Queen: oracle_text diverges (similarity 0.41); scryfall='Flying, deathtouch\nWhen this creature enters, create four 1/1 green Insect creature tokens with flying and de
- oracle_text advisory -- Terastodon: oracle_text diverges (similarity 0.21); scryfall='When this creature enters, you may destroy up to three target noncreature permanents. For each permanent put i
- oracle_text advisory -- Elderscale Wurm: oracle_text diverges (similarity 0.53); scryfall='Trample\nWhen this creature enters, if your life total is less than 7, your life total becomes 7.\nAs long as 
- oracle_text advisory -- Craterhoof Behemoth: oracle_text diverges (similarity 0.44); scryfall='Haste\nWhen this creature enters, creatures you control gain trample and get +X/+X until end of turn, where X 
- oracle_text advisory -- Worldspine Wurm: oracle_text diverges (similarity 0.39); scryfall="Trample\nWhen this creature dies, create three 5/5 green Wurm creature tokens with trample.\nWhen Worldspine W
- oracle_text advisory -- Vaultborn Tyrant: oracle_text diverges (similarity 0.47); scryfall="Trample\nWhenever this creature or another creature you control with power 4 or greater enters, you gain 3 lif
- oracle_text advisory -- Natural Order: oracle_text diverges (similarity 0.38); scryfall='As an additional cost to cast this spell, sacrifice a green creature.\nSearch your library for a green creatur
- oracle_text advisory -- Turntimber Symbiosis: oracle_text diverges (similarity 0.45); scryfall='Look at the top seven cards of your library. You may put a creature card from among them onto the battlefield.
- oracle_text advisory -- Boros Reckoner: oracle_text diverges (similarity 0.12); scryfall='Whenever this creature is dealt damage, it deals that much damage to any target.\n{R/W}: This creature gains f
- oracle_text advisory -- Burning-Fist Minotaur: oracle_text diverges (similarity 0.12); scryfall='First strike\n{1}{R}, Discard a card: This creature gets +2/+0 until end of turn.'
- oracle_text advisory -- Deathbellow Raider: oracle_text diverges (similarity 0.16); scryfall='This creature attacks each combat if able.\n{2}{B}: Regenerate this creature.'
- oracle_text advisory -- Fanatic of Mogis: oracle_text diverges (similarity 0.39); scryfall='When this creature enters, it deals damage to each opponent equal to your devotion to red. (Each {R} in the ma
- oracle_text advisory -- Gnarled Scarhide: oracle_text diverges (similarity 0.34); scryfall="Bestow {3}{B} (If you cast this card for its bestow cost, it's an Aura spell with enchant creature. It becomes
- oracle_text advisory -- Kragma Warcaller: oracle_text diverges (similarity 0.33); scryfall='Minotaur creatures you control have haste.\nWhenever a Minotaur you control attacks, it gets +2/+0 until end o
- oracle_text advisory -- Neheb, the Worthy: oracle_text diverges (similarity 0.25); scryfall='First strike\nOther Minotaurs you control have first strike.\nAs long as you have one or fewer cards in hand, 
- oracle_text advisory -- Rageblood Shaman: oracle_text diverges (similarity 0.35); scryfall='Trample\nOther Minotaur creatures you control get +1/+1 and have trample.'
- oracle_text advisory -- Ragemonger: oracle_text diverges (similarity 0.45); scryfall='Minotaur spells you cast cost {B}{R} less to cast. This effect reduces only the amount of colored mana you pay
- oracle_text advisory -- Rakdos Carnarium: oracle_text diverges (similarity 0.36); scryfall="This land enters tapped.\nWhen this land enters, return a land you control to its owner's hand.\n{T}: Add {B}{
- oracle_text advisory -- Sethron, Hurloon General: oracle_text diverges (similarity 0.34); scryfall='Whenever Sethron or another nontoken Minotaur you control enters, create a 2/3 red Minotaur creature token.\n{
- oracle_text advisory -- Slaughter-Priest of Mogis: oracle_text diverges (similarity 0.21); scryfall='Whenever you sacrifice a permanent, this creature gets +2/+0 until end of turn.\n{2}, Sacrifice another creatu
- oracle_text advisory -- Atsushi, the Blazing Sky: oracle_text diverges (similarity 0.43); scryfall='Flying, trample\nWhen Atsushi dies, choose one —\n• Exile the top two cards of your library. Until the end of 
- oracle_text advisory -- Inferno of the Star Mounts: oracle_text diverges (similarity 0.35); scryfall="This spell can't be countered.\nFlying, haste\n{R}: Inferno of the Star Mounts gets +1/+0 until end of turn. W
- oracle_text advisory -- Dragon Tempest: oracle_text diverges (similarity 0.34); scryfall='Whenever a creature you control with flying enters, it gains haste until end of turn.\nWhenever a Dragon you c
- oracle_text advisory -- Urza's Incubator: oracle_text diverges (similarity 0.15); scryfall='As this artifact enters, choose a creature type.\nCreature spells of the chosen type cost {2} less to cast.'
- oracle_text advisory -- Mind Stone: oracle_text diverges (similarity 0.25); scryfall='{T}: Add {C}.\n{1}, {T}, Sacrifice this artifact: Draw a card.'
- oracle_text advisory -- Fire Diamond: oracle_text diverges (similarity 0.11); scryfall='This artifact enters tapped.\n{T}: Add {R}.'
- oracle_text advisory -- Dragonspeaker Shaman: oracle_text diverges (similarity 0.15); scryfall='Dragon spells you cast cost {2} less to cast.'
- oracle_text advisory -- Glorybringer: oracle_text diverges (similarity 0.46); scryfall="Flying, haste\nYou may exert this creature as it attacks. When you do, it deals 4 damage to target non-Dragon 
- oracle_text advisory -- Haven of the Spirit Dragon: oracle_text diverges (similarity 0.32); scryfall='{T}: Add {C}.\n{T}: Add one mana of any color. Spend this mana only to cast a Dragon creature spell.\n{2}, {T}
- oracle_text advisory -- Nest Invader: oracle_text diverges (similarity 0.27); scryfall='When this creature enters, create a 0/1 colorless Eldrazi Spawn creature token. It has "Sacrifice this token: 
- oracle_text advisory -- Young Pyromancer: oracle_text diverges (similarity 0.28); scryfall='Whenever you cast an instant or sorcery spell, create a 1/1 red Elemental creature token.'
- oracle_text advisory -- Undercellar Myconid: oracle_text diverges (similarity 0.39); scryfall='Whenever this creature enters or dies, create a 1/1 green Saproling creature token.\n{T}: Add one mana of any 
- oracle_text advisory -- Frontline Heroism: oracle_text diverges (similarity 0.39); scryfall='When this enchantment enters, create a 1/1 red Soldier creature token with haste.\nWhenever you cast a spell t
- oracle_text advisory -- Adarkar Wastes: oracle_text diverges (similarity 0.29); scryfall='{T}: Add {C}.\n{T}: Add {W} or {U}. This land deals 1 damage to you.'
- oracle_text advisory -- Caves of Koilos: oracle_text diverges (similarity 0.68); scryfall='{T}: Add {C}.\n{T}: Add {W} or {B}. This land deals 1 damage to you.'
- oracle_text advisory -- Yavimaya Coast: oracle_text diverges (similarity 0.68); scryfall='{T}: Add {C}.\n{T}: Add {G} or {U}. This land deals 1 damage to you.'
- oracle_text advisory -- Llanowar Wastes: oracle_text diverges (similarity 0.68); scryfall='{T}: Add {C}.\n{T}: Add {B} or {G}. This land deals 1 damage to you.'
- oracle_text advisory -- Conservatory: oracle_text diverges (similarity 0.64); scryfall='This land enters tapped.\n{T}: Add {G} or {W}.\n{4}, {T}: Investigate. (Create a Clue token. It\'s an artifact
- oracle_text advisory -- Shivan Gorge: oracle_text diverges (similarity 0.28); scryfall='{T}: Add {C}.\n{2}{R}, {T}: Shivan Gorge deals 1 damage to each opponent.'
- oracle_text advisory -- Mariposa Military Base: oracle_text diverges (similarity 0.26); scryfall='You may have this land enter tapped. If you do, you get two rad counters.\n{T}: Add {C}.\n{5}, {T}: Draw a car
- oracle_text advisory -- Eldrazi Displacer: oracle_text diverges (similarity 0.47); scryfall="Devoid (This card has no color.)\n{2}{C}: Exile another target creature, then return it to the battlefield tap
- oracle_text advisory -- Emiel the Blessed: oracle_text diverges (similarity 0.48); scryfall="{3}: Exile another target creature you control, then return it to the battlefield under its owner's control.\n
- oracle_text advisory -- Cloud of Faeries: oracle_text diverges (similarity 0.25); scryfall='Flying\nWhen this creature enters, untap up to two lands.\nCycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Peregrine Drake: oracle_text diverges (similarity 0.22); scryfall='Flying\nWhen this creature enters, untap up to five lands.'
- oracle_text advisory -- Wild Growth: oracle_text diverges (similarity 0.50); scryfall='Enchant land\nWhenever enchanted land is tapped for mana, its controller adds an additional {G}.'
- oracle_text advisory -- Cryptolith Rite: oracle_text diverges (similarity 0.05); scryfall='Creatures you control have "{T}: Add one mana of any color."'
- oracle_text advisory -- Overgrowth: oracle_text diverges (similarity 0.61); scryfall='Enchant land\nWhenever enchanted land is tapped for mana, its controller adds an additional {G}{G}.'
- oracle_text advisory -- Fertile Ground: oracle_text diverges (similarity 0.49); scryfall='Enchant land\nWhenever enchanted land is tapped for mana, its controller adds an additional one mana of any co
- oracle_text advisory -- Trace of Abundance: oracle_text diverges (similarity 0.34); scryfall="Enchant land\nEnchanted land has shroud. (It can't be the target of spells or abilities.)\nWhenever enchanted 
- oracle_text advisory -- Training Grounds: oracle_text diverges (similarity 0.49); scryfall="Activated abilities of creatures you control cost {2} less to activate. This effect can't reduce the mana in t
- oracle_text advisory -- Eladamri's Call: oracle_text diverges (similarity 0.61); scryfall='Search your library for a creature card, reveal that card, put it into your hand, then shuffle.'
- oracle_text advisory -- Stroke of Genius: oracle_text diverges (similarity 0.04); scryfall='Target player draws X cards.'
- oracle_text advisory -- Vexing Shusher: oracle_text diverges (similarity 0.05); scryfall="This spell can't be countered.\n{R/G}: Target spell can't be countered."
- oracle_text advisory -- Essence Depleter: oracle_text diverges (similarity 0.13); scryfall='Devoid (This card has no color.)\n{1}{C}: Target opponent loses 1 life and you gain 1 life. ({C} represents co
- oracle_text advisory -- Dimensional Infiltrator: oracle_text diverges (similarity 0.14); scryfall="Devoid (This card has no color.)\nFlash\nFlying\n{1}{C}: Target opponent exiles the top card of their library.
- oracle_text advisory -- Living Wish: oracle_text diverges (similarity 0.08); scryfall='You may reveal a creature or land card you own from outside the game and put it into your hand. Exile Living W
- oracle_text advisory -- Aether Hub: oracle_text diverges (similarity 0.08); scryfall='When this land enters, you get {E} (an energy counter).\n{T}: Add {C}.\n{T}, Pay {E}: Add one mana of any colo
- oracle_text advisory -- Maelstrom Wanderer: oracle_text diverges (similarity 0.34); scryfall='Creatures you control have haste.\nCascade, cascade (When you cast this spell, exile cards from the top of you
- oracle_text advisory -- Annoyed Altisaur: oracle_text diverges (similarity 0.50); scryfall='Reach, trample\nCascade (When you cast this spell, exile cards from the top of your library until you exile a 
- oracle_text advisory -- Sakashima's Protege: oracle_text diverges (similarity 0.28); scryfall='Flash\nCascade (When you cast this spell, exile cards from the top of your library until you exile a nonland c
- oracle_text advisory -- Boarding Party: oracle_text diverges (similarity 0.62); scryfall='Haste\nCascade (When you cast this spell, exile cards from the top of your library until you exile a nonland c
- oracle_text advisory -- Breaching Dragonstorm: oracle_text diverges (similarity 0.26); scryfall="When this enchantment enters, exile cards from the top of your library until you exile a nonland card. You may
- oracle_text advisory -- Call Forth the Tempest: oracle_text diverges (similarity 0.40); scryfall="Cascade, cascade (When you cast this spell, exile cards from the top of your library until you exile a nonland
- oracle_text advisory -- Creative Technique: oracle_text diverges (similarity 0.33); scryfall='Demonstrate (When you cast this spell, you may copy it. If you do, choose an opponent to also copy it.)\nShuff
- oracle_text advisory -- Dwarven Ruins: oracle_text diverges (similarity 0.09); scryfall='This land enters tapped.\n{T}: Add {R}.\n{T}, Sacrifice this land: Add {R}{R}.'
- oracle_text advisory -- Svyelunite Temple: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.\n{T}: Add {U}.\n{T}, Sacrifice this land: Add {U}{U}.'
- oracle_text advisory -- Hickory Woodlot: oracle_text diverges (similarity 0.24); scryfall='This land enters tapped with two depletion counters on it.\n{T}, Remove a depletion counter from this land: Ad
- oracle_text advisory -- Melira, Sylvok Outcast: oracle_text diverges (similarity 0.34); scryfall="You can't get poison counters.\nCreatures you control can't have -1/-1 counters put on them.\nCreatures your o
- oracle_text advisory -- Vizier of Remedies: oracle_text diverges (similarity 0.55); scryfall='If one or more -1/-1 counters would be put on a creature you control, that many -1/-1 counters minus one are p
- oracle_text advisory -- Kitchen Finks: oracle_text diverges (similarity 0.44); scryfall="When this creature enters, you gain 2 life.\nPersist (When this creature dies, if it had no -1/-1 counters on 
- oracle_text advisory -- Murderous Redcap: oracle_text diverges (similarity 0.51); scryfall="When this creature enters, it deals damage equal to its power to any target.\nPersist (When this creature dies
- oracle_text advisory -- Carrion Feeder: oracle_text diverges (similarity 0.28); scryfall="This creature can't block.\nSacrifice a creature: Put a +1/+1 counter on this creature."
- oracle_text advisory -- Bloodthrone Vampire: oracle_text diverges (similarity 0.26); scryfall='Sacrifice a creature: This creature gets +2/+2 until end of turn.'
- oracle_text advisory -- Recruiter of the Guard: oracle_text diverges (similarity 0.35); scryfall='When this creature enters, you may search your library for a creature card with toughness 2 or less, reveal it
- oracle_text advisory -- Ranger of Eos: oracle_text diverges (similarity 0.33); scryfall='When this creature enters, you may search your library for up to two creature cards with mana value 1 or less,
- oracle_text advisory -- Severance Priest: oracle_text diverges (similarity 0.40); scryfall="Deathtouch\nWhen this creature enters, target opponent reveals their hand. You may choose a nonland card from 
- oracle_text advisory -- Birthing Pod: oracle_text diverges (similarity 0.25); scryfall="({G/P} can be paid with either {G} or 2 life.)\n{1}{G/P}, {T}, Sacrifice a creature: Search your library for a
- oracle_text advisory -- Chord of Calling: oracle_text diverges (similarity 0.25); scryfall="Convoke (Your creatures can help cast this spell. Each creature you tap while casting this spell pays for {1} 
- oracle_text advisory -- Reveillark: oracle_text diverges (similarity 0.22); scryfall="Flying\nWhen this creature leaves the battlefield, return up to two target creature cards with power 2 or less
- oracle_text advisory -- Felidar Guardian: oracle_text diverges (similarity 0.18); scryfall="When this creature enters, you may exile another target permanent you control, then return that card to the ba
- oracle_text advisory -- Voice of Resurgence: oracle_text diverges (similarity 0.32); scryfall='Whenever an opponent casts a spell during your turn and when this creature dies, create a green and white Elem
- oracle_text advisory -- Scavenging Ooze: oracle_text diverges (similarity 0.23); scryfall='{G}: Exile target card from a graveyard. If it was a creature card, put a +1/+1 counter on this creature and y
- oracle_text advisory -- Ravenous Chupacabra: oracle_text diverges (similarity 0.18); scryfall='When this creature enters, destroy target creature an opponent controls.'
- oracle_text advisory -- Reclamation Sage: oracle_text diverges (similarity 0.16); scryfall='When this creature enters, you may destroy target artifact or enchantment.'
- oracle_text advisory -- Celes, Rune Knight: oracle_text diverges (similarity 0.25); scryfall='When Celes enters, discard any number of cards, then draw that many cards plus one.\nWhenever one or more othe
- oracle_text advisory -- Drifting Meadow: oracle_text diverges (similarity 0.33); scryfall='This land enters tapped.\n{T}: Add {W}.\nCycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Polluted Mire: oracle_text diverges (similarity 0.33); scryfall='This land enters tapped.\n{T}: Add {B}.\nCycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Smoldering Crater: oracle_text diverges (similarity 0.33); scryfall='This land enters tapped.\n{T}: Add {R}.\nCycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Blasted Landscape: oracle_text diverges (similarity 0.30); scryfall='{T}: Add {C}.\nCycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Fetid Pools: oracle_text diverges (similarity 0.39); scryfall='({T}: Add {U} or {B}.)\nThis land enters tapped.\nCycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Irrigated Farmland: oracle_text diverges (similarity 0.39); scryfall='({T}: Add {W} or {U}.)\nThis land enters tapped.\nCycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Canyon Slough: oracle_text diverges (similarity 0.39); scryfall='({T}: Add {B} or {R}.)\nThis land enters tapped.\nCycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Sheltered Thicket: oracle_text diverges (similarity 0.39); scryfall='({T}: Add {R} or {G}.)\nThis land enters tapped.\nCycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Scattered Groves: oracle_text diverges (similarity 0.39); scryfall='({T}: Add {G} or {W}.)\nThis land enters tapped.\nCycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Glittering Massif: oracle_text diverges (similarity 0.39); scryfall='({T}: Add {R} or {W}.)\nThis land enters tapped.\nCycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Festering Thicket: oracle_text diverges (similarity 0.39); scryfall='({T}: Add {B} or {G}.)\nThis land enters tapped.\nCycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Capital City: oracle_text diverges (similarity 0.11); scryfall='{T}: Add {C}.\n{1}, {T}: Add one mana of any color.\nCycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Forsake the Worldly: oracle_text diverges (similarity 0.22); scryfall='Exile target artifact or enchantment.\nCycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Fluctuator: oracle_text diverges (similarity 0.17); scryfall='Cycling abilities you activate cost {2} less to activate.'
- oracle_text advisory -- Drannith Stinger: oracle_text diverges (similarity 0.26); scryfall='Whenever you cycle another card, this creature deals 1 damage to each opponent.\nCycling {1} ({1}, Discard thi
- oracle_text advisory -- Hollow One: oracle_text diverges (similarity 0.20); scryfall="This spell costs {2} less to cast for each card you've cycled or discarded this turn.\nCycling {2} ({2}, Disca
- oracle_text advisory -- Unearth: oracle_text diverges (similarity 0.24); scryfall='Return target creature card with mana value 3 or less from your graveyard to the battlefield.\nCycling {2} ({2
- oracle_text advisory -- Scrying Sheets: oracle_text diverges (similarity 0.28); scryfall='{T}: Add {C}.\n{1}{S}, {T}: Look at the top card of your library. If that card is snow, you may reveal it and 
- oracle_text advisory -- Skred: oracle_text diverges (similarity 0.23); scryfall='Skred deals damage to target creature equal to the number of snow permanents you control.'
- oracle_text advisory -- Coldsteel Heart: oracle_text diverges (similarity 0.11); scryfall='This artifact enters tapped.\nAs this artifact enters, choose a color.\n{T}: Add one mana of the chosen color.
- oracle_text advisory -- Abominable Treefolk: oracle_text diverges (similarity 0.35); scryfall="Trample\nAbominable Treefolk's power and toughness are each equal to the number of snow permanents you control
- oracle_text advisory -- Arcum's Astrolabe: oracle_text diverges (similarity 0.25); scryfall='({S} can be paid with one mana from a snow source.)\nWhen this artifact enters, draw a card.\n{1}, {T}: Add on
- oracle_text advisory -- Frost Augur: oracle_text diverges (similarity 0.39); scryfall="{S}, {T}: Look at the top card of your library. If it's a snow card, you may reveal it and put it into your ha
- oracle_text advisory -- Ice-Fang Coatl: oracle_text diverges (similarity 0.21); scryfall='Flash\nFlying\nWhen this creature enters, draw a card.\nThis creature has deathtouch as long as you control at
- oracle_text advisory -- Jorn, God of Winter: oracle_text diverges (similarity 0.10); scryfall='Whenever Jorn attacks, untap each snow permanent you control.'
- oracle_text advisory -- Kaldring, the Rimestaff: oracle_text diverges (similarity 0.17); scryfall='{T}: You may play target snow permanent card from your graveyard this turn. If you do, it enters tapped.'
- oracle_text advisory -- Marit Lage's Slumber: oracle_text diverges (similarity 0.35); scryfall="Whenever Marit Lage's Slumber or another snow permanent you control enters, scry 1.\nAt the beginning of your 
- oracle_text advisory -- Rimefeather Owl: oracle_text diverges (similarity 0.26); scryfall="Flying\nRimefeather Owl's power and toughness are each equal to the number of snow permanents on the battlefie
- oracle_text advisory -- Rimescale Dragon: oracle_text diverges (similarity 0.29); scryfall="Flying\n{2}{S}: Tap target creature and put an ice counter on it. ({S} can be paid with one mana from a snow s
- oracle_text advisory -- Soul's Attendant: oracle_text diverges (similarity 0.12); scryfall='Whenever another creature enters, you may gain 1 life.'
- oracle_text advisory -- Auriok Champion: oracle_text diverges (similarity 0.11); scryfall='Protection from black and from red\nWhenever another creature enters, you may gain 1 life.'
- oracle_text advisory -- Ocelot Pride: oracle_text diverges (similarity 0.12); scryfall="First strike, lifelink\nAscend (If you control ten or more permanents, you get the city's blessing for the res
- oracle_text advisory -- Serra Ascendant: oracle_text diverges (similarity 0.21); scryfall='Lifelink (Damage dealt by this creature also causes you to gain that much life.)\nAs long as you have 30 or mo
- oracle_text advisory -- Ajani's Pridemate: oracle_text diverges (similarity 0.09); scryfall='Whenever you gain life, put a +1/+1 counter on this creature.'
- oracle_text advisory -- Voice of the Blessed: oracle_text diverges (similarity 0.26); scryfall='Whenever you gain life, put a +1/+1 counter on this creature.\nAs long as this creature has four or more +1/+1
- oracle_text advisory -- Daxos, Blessed by the Sun: oracle_text diverges (similarity 0.18); scryfall="Daxos's toughness is equal to your devotion to white. (Each {W} in the mana costs of permanents you control co
- oracle_text advisory -- Archangel of Thune: oracle_text diverges (similarity 0.24); scryfall='Flying\nLifelink (Damage dealt by this creature also causes you to gain that much life.)\nWhenever you gain li
- oracle_text advisory -- Heliod, Sun-Crowned: oracle_text diverges (similarity 0.13); scryfall="Indestructible\nAs long as your devotion to white is less than five, Heliod isn't a creature.\nWhenever you ga
- oracle_text advisory -- Ranger-Captain of Eos: oracle_text diverges (similarity 0.12); scryfall="When this creature enters, you may search your library for a creature card with mana value 1 or less, reveal i
- oracle_text advisory -- Ajani, Strength of the Pride: oracle_text diverges (similarity 0.27); scryfall='+1: You gain life equal to the number of creatures you control plus the number of planeswalkers you control.\n
- oracle_text advisory -- Apex Altisaur: oracle_text diverges (similarity 0.17); scryfall="When this creature enters, it fights up to one target creature you don't control.\nEnrage — Whenever this crea
- oracle_text advisory -- World War Hulk: oracle_text diverges (similarity 0.17); scryfall='(As this Saga enters and after your draw step, add a lore counter. Sacrifice after III.)\nI — The next red or 
- oracle_text advisory -- Ghalta, Stampede Tyrant: oracle_text diverges (similarity 0.17); scryfall='Trample\nWhen Ghalta enters, put any number of creature cards from your hand onto the battlefield.'
- oracle_text advisory -- Lyra Dawnbringer: oracle_text diverges (similarity 0.11); scryfall='Flying\nFirst strike (This creature deals combat damage before creatures without first strike.)\nLifelink (Dam
- oracle_text advisory -- Youthful Valkyrie: oracle_text diverges (similarity 0.08); scryfall='Flying\nWhenever another Angel you control enters, put a +1/+1 counter on this creature.'
- oracle_text advisory -- Bishop of Wings: oracle_text diverges (similarity 0.10); scryfall='Whenever an Angel you control enters, you gain 4 life.\nWhenever an Angel you control dies, create a 1/1 white
- oracle_text advisory -- Righteous Valkyrie: oracle_text diverges (similarity 0.15); scryfall="Flying\nWhenever another Angel or Cleric you control enters, you gain life equal to that creature's toughness.
- oracle_text advisory -- Seraph Sanctuary: oracle_text diverges (similarity 0.12); scryfall='When this land enters, you gain 1 life.\nWhenever an Angel you control enters, you gain 1 life.\n{T}: Add {C}.
- oracle_text advisory -- Resplendent Angel: oracle_text diverges (similarity 0.11); scryfall='Flying\nAt the beginning of each end step, if you gained 5 or more life this turn, create a 4/4 white Angel cr
- oracle_text advisory -- Legion Angel: oracle_text diverges (similarity 0.07); scryfall='Flying\nWhen this creature enters, you may reveal a card you own named Legion Angel from outside the game and 
- oracle_text advisory -- Serra the Benevolent: oracle_text diverges (similarity 0.16); scryfall='+2: Creatures you control with flying get +1/+1 until end of turn.\n−3: Create a 4/4 white Angel creature toke
- oracle_text advisory -- Giada, Font of Hope: oracle_text diverges (similarity 0.11); scryfall='Flying, vigilance\nEach other Angel you control enters with an additional +1/+1 counter on it for each Angel y
- oracle_text advisory -- Saproling Burst: oracle_text diverges (similarity 0.13); scryfall='Fading 7 (This enchantment enters with seven fade counters on it. At the beginning of your upkeep, remove a fa
- oracle_text advisory -- Shroofus Sproutsire: oracle_text diverges (similarity 0.06); scryfall='Trample\nWhenever a Saproling you control deals combat damage to a player, create that many 1/1 green Saprolin
- oracle_text advisory -- Slimefoot, the Stowaway: oracle_text diverges (similarity 0.05); scryfall='Whenever a Saproling you control dies, Slimefoot deals 1 damage to each opponent and you gain 1 life.\n{4}: Cr
- oracle_text advisory -- Vitaspore Thallid: oracle_text diverges (similarity 0.11); scryfall='At the beginning of your upkeep, put a spore counter on this creature.\nRemove three spore counters from this 
- oracle_text advisory -- Deathspore Thallid: oracle_text diverges (similarity 0.10); scryfall='At the beginning of your upkeep, put a spore counter on this creature.\nRemove three spore counters from this 
- oracle_text advisory -- Sporecrown Thallid: oracle_text diverges (similarity 0.22); scryfall="Each other creature you control that's a Fungus or Saproling gets +1/+1."
- oracle_text advisory -- Tukatongue Thallid: oracle_text diverges (similarity 0.13); scryfall='When this creature dies, create a 1/1 green Saproling creature token.'
- oracle_text advisory -- Yavimaya Sapherd: oracle_text diverges (similarity 0.06); scryfall='When this creature enters, create a 1/1 green Saproling creature token.'
- oracle_text advisory -- Deathbloom Thallid: oracle_text diverges (similarity 0.05); scryfall='When this creature dies, create a 1/1 green Saproling creature token.'
- oracle_text advisory -- The Mycotyrant: oracle_text diverges (similarity 0.18); scryfall='Trample\nThe Mycotyrant\'s power and toughness are each equal to the number of creatures you control that are 
- oracle_text advisory -- Simic Growth Chamber: oracle_text diverges (similarity 0.21); scryfall="This land enters tapped.\nWhen this land enters, return a land you control to its owner's hand.\n{T}: Add {G}{
- oracle_text advisory -- Psychotrope Thallid: oracle_text diverges (similarity 0.22); scryfall='At the beginning of your upkeep, put a spore counter on this creature.\nRemove three spore counters from this 
- oracle_text advisory -- Concordant Crossroads: oracle_text diverges (similarity 0.01); scryfall='All creatures have haste.'
- oracle_text advisory -- Brightcap Badger: oracle_text diverges (similarity 0.12); scryfall='Each Fungus and Saproling you control has "{T}: Add {G}."\nAt the beginning of your end step, create a 1/1 gre
- oracle_text advisory -- Fungus Frolic: oracle_text diverges (similarity 0.10); scryfall='Create two 1/1 green Saproling creature tokens. (Then exile this card. You may cast the creature later from ex
- oracle_text advisory -- Spore Swarm: oracle_text diverges (similarity 0.06); scryfall='Create three 1/1 green Saproling creature tokens.'
- oracle_text advisory -- Saproling Migration: oracle_text diverges (similarity 0.13); scryfall='Kicker {4} (You may pay an additional {4} as you cast this spell.)\nCreate two 1/1 green Saproling creature to
- oracle_text advisory -- Doubling Season: oracle_text diverges (similarity 0.28); scryfall='If an effect would create one or more tokens under your control, it creates twice that many of those tokens in
- oracle_text advisory -- Parallel Lives: oracle_text diverges (similarity 0.13); scryfall='If an effect would create one or more tokens under your control, it creates twice that many of those tokens in
- oracle_text advisory -- Primal Vigor: oracle_text diverges (similarity 0.15); scryfall='If one or more tokens would be created, twice that many of those tokens are created instead.\nIf one or more +
- oracle_text advisory -- Beastmaster Ascension: oracle_text diverges (similarity 0.17); scryfall='Whenever a creature you control attacks, you may put a quest counter on this enchantment.\nAs long as this enc
- oracle_text advisory -- Thallid: oracle_text diverges (similarity 0.17); scryfall='At the beginning of your upkeep, put a spore counter on this creature.\nRemove three spore counters from this 
- oracle_text advisory -- Thallid Shell-Dweller: oracle_text diverges (similarity 0.13); scryfall='Defender\nAt the beginning of your upkeep, put a spore counter on this creature.\nRemove three spore counters 
- oracle_text advisory -- Sporesower Thallid: oracle_text diverges (similarity 0.12); scryfall='At the beginning of your upkeep, put a spore counter on each Fungus you control.\nRemove three spore counters 
- oracle_text advisory -- Utopia Mycon: oracle_text diverges (similarity 0.12); scryfall='At the beginning of your upkeep, put a spore counter on this creature.\nRemove three spore counters from this 
- oracle_text advisory -- Mycoloth: oracle_text diverges (similarity 0.14); scryfall='Devour 2 (As this creature enters, you may sacrifice any number of creatures. It enters with twice that many +
- oracle_text advisory -- Lightstall Inquisitor: oracle_text diverges (similarity 0.17); scryfall='Vigilance\nWhen this creature enters, each opponent exiles a card from their hand and may play that card for a
- oracle_text advisory -- Lyra, Archangel of Dawn: oracle_text diverges (similarity 0.06); scryfall='Flying\nWhenever you gain life, put a +1/+1 counter on each Angel you control.'
- oracle_text advisory -- Sunrise Sovereign: oracle_text diverges (similarity 0.10); scryfall='Other Giant creatures you control get +2/+2 and have trample.'
- oracle_text advisory -- Stinkdrinker Daredevil: oracle_text diverges (similarity 0.11); scryfall='Giant spells you cast cost {2} less to cast.'
- oracle_text advisory -- Giant Harbinger: oracle_text diverges (similarity 0.14); scryfall='When this creature enters, you may search your library for a Giant card, reveal it, then shuffle and put that 
- oracle_text advisory -- Risen Reef: oracle_text diverges (similarity 0.15); scryfall="Whenever this creature or another Elemental you control enters, look at the top card of your library. If it's 
- oracle_text advisory -- Flamekin Harbinger: oracle_text diverges (similarity 0.15); scryfall='When this creature enters, you may search your library for an Elemental card, reveal it, then shuffle and put 
- oracle_text advisory -- Foundation Breaker: oracle_text diverges (similarity 0.17); scryfall="When this creature enters, you may destroy target artifact or enchantment.\nEvoke {1}{G} (You may cast this sp
- oracle_text advisory -- Fulminator Mage: oracle_text diverges (similarity 0.07); scryfall='Sacrifice this creature: Destroy target nonbasic land.'
- oracle_text advisory -- Pyroclasm: oracle_text diverges (similarity 0.05); scryfall='Pyroclasm deals 2 damage to each creature.'
- oracle_text advisory -- Hamletback Goliath: oracle_text diverges (similarity 0.09); scryfall="Whenever another creature enters, you may put X +1/+1 counters on this creature, where X is that creature's po
- oracle_text advisory -- Borderland Behemoth: oracle_text diverges (similarity 0.06); scryfall='Trample\nThis creature gets +4/+4 for each other Giant you control.'
- oracle_text advisory -- Inferno Titan: oracle_text diverges (similarity 0.13); scryfall='{R}: This creature gets +1/+0 until end of turn.\nWhenever this creature enters or attacks, it deals 3 damage 
- oracle_text advisory -- Surtland Flinger: oracle_text diverges (similarity 0.18); scryfall="Whenever this creature attacks, you may sacrifice another creature. When you do, this creature deals damage eq
- oracle_text advisory -- Tectonic Giant: oracle_text diverges (similarity 0.16); scryfall='Whenever this creature attacks or becomes the target of a spell an opponent controls, choose one —\n• This cre
- oracle_text advisory -- Metallic Mimic: oracle_text diverges (similarity 0.17); scryfall='As this creature enters, choose a creature type.\nThis creature is the chosen type in addition to its other ty
- oracle_text advisory -- Smokebraider: oracle_text diverges (similarity 0.12); scryfall='{T}: Add two mana in any combination of colors. Spend this mana only to cast Elemental spells or activate abil
- oracle_text advisory -- Incandescent Soulstoke: oracle_text diverges (similarity 0.10); scryfall='Other Elemental creatures you control get +1/+1.\n{1}{R}, {T}: You may put an Elemental creature card from you
- oracle_text advisory -- Fury: oracle_text diverges (similarity 0.13); scryfall='Double strike\nWhen this creature enters, it deals 4 damage divided as you choose among any number of target c
- oracle_text advisory -- Adaptive Automaton: oracle_text diverges (similarity 0.23); scryfall='As this creature enters, choose a creature type.\nThis creature is the chosen type in addition to its other ty
- oracle_text advisory -- Corsair Captain: oracle_text diverges (similarity 0.18); scryfall='When this creature enters, create a Treasure token. (It\'s an artifact with "{T}, Sacrifice this token: Add on
- oracle_text advisory -- Dire Fleet Captain: oracle_text diverges (similarity 0.17); scryfall='Whenever this creature attacks, it gets +1/+1 until end of turn for each other attacking Pirate.'
- oracle_text advisory -- Goblin Tomb Raider: oracle_text diverges (similarity 0.09); scryfall='As long as you control an artifact, this creature gets +1/+0 and has haste.'
- oracle_text advisory -- Forerunner of the Coalition: oracle_text diverges (similarity 0.22); scryfall='When this creature enters, you may search your library for a Pirate card, reveal it, then shuffle and put that
- oracle_text advisory -- Staunch Crewmate: oracle_text diverges (similarity 0.33); scryfall='When this creature enters, look at the top four cards of your library. You may reveal an artifact or Pirate ca
- oracle_text advisory -- Malcolm, the Eyes: oracle_text diverges (similarity 0.26); scryfall='Flying, haste\nWhenever you cast your second spell each turn, investigate. (Create a Clue token. It\'s an arti
- oracle_text advisory -- Siren Stormtamer: oracle_text diverges (similarity 0.16); scryfall='Flying\n{U}, Sacrifice this creature: Counter target spell or ability that targets you or a creature you contr
- oracle_text advisory -- Daring Buccaneer: oracle_text diverges (similarity 0.09); scryfall='As an additional cost to cast this spell, reveal a Pirate card from your hand or pay {2}.'
- oracle_text advisory -- Kitesail Larcenist: oracle_text diverges (similarity 0.17); scryfall='Flying, ward {1}\nWhen this creature enters, for each player, choose up to one other target artifact or creatu
- oracle_text advisory -- Spirebluff Canal: oracle_text diverges (similarity 0.33); scryfall='This land enters tapped unless you control two or fewer other lands.\n{T}: Add {U} or {R}.'
- oracle_text advisory -- Blackcleave Cliffs: oracle_text diverges (similarity 0.33); scryfall='This land enters tapped unless you control two or fewer other lands.\n{T}: Add {B} or {R}.'
- oracle_text advisory -- Battlefield Forge: oracle_text diverges (similarity 0.18); scryfall='{T}: Add {C}.\n{T}: Add {R} or {W}. This land deals 1 damage to you.'
- oracle_text advisory -- Karplusan Forest: oracle_text diverges (similarity 0.43); scryfall='{T}: Add {C}.\n{T}: Add {R} or {G}. This land deals 1 damage to you.'
- oracle_text advisory -- Tarnished Citadel: oracle_text diverges (similarity 0.28); scryfall='{T}: Add {C}.\n{T}: Add one mana of any color. This land deals 3 damage to you.'
- oracle_text advisory -- Grand Coliseum: oracle_text diverges (similarity 0.53); scryfall='This land enters tapped.\n{T}: Add {C}.\n{T}: Add one mana of any color. This land deals 1 damage to you.'
- oracle_text advisory -- Ancient Tomb: oracle_text diverges (similarity 0.17); scryfall='{T}: Add {C}{C}. This land deals 2 damage to you.'
- oracle_text advisory -- Manabarbs: oracle_text diverges (similarity 0.12); scryfall='Whenever a player taps a land for mana, this enchantment deals 1 damage to that player.'
- oracle_text advisory -- Tamanoa: oracle_text diverges (similarity 0.13); scryfall='Whenever a noncreature source you control deals damage, you gain that much life.'
- oracle_text advisory -- Rhox Faithmender: oracle_text diverges (similarity 0.37); scryfall='Lifelink (Damage dealt by this creature also causes you to gain that much life.)\nIf you would gain life, you 
- oracle_text advisory -- Vito, Thorn of the Dusk Rose: oracle_text diverges (similarity 0.16); scryfall='Whenever you gain life, target opponent loses that much life.\n{3}{B}{B}: Creatures you control gain lifelink 
- oracle_text advisory -- Dina, Soul Steeper: oracle_text diverges (similarity 0.21); scryfall="Whenever you gain life, each opponent loses 1 life.\n{1}, Sacrifice another creature: Dina gets +X/+0 until en
- oracle_text advisory -- Bilbo, Birthday Celebrant: oracle_text diverges (similarity 0.24); scryfall='If you would gain life, you gain that much life plus 1 instead.\n{2}{W}{B}{G}, {T}, Exile Bilbo: Search your l
- oracle_text advisory -- Purity: oracle_text diverges (similarity 0.24); scryfall="Flying\nIf noncombat damage would be dealt to you, prevent that damage. You gain life equal to the damage prev
- oracle_text advisory -- Spellshock: oracle_text diverges (similarity 0.09); scryfall='Whenever a player casts a spell, this enchantment deals 2 damage to that player.'
- oracle_text advisory -- Pyrohemia: oracle_text diverges (similarity 0.11); scryfall='At the beginning of the end step, if no creatures are on the battlefield, sacrifice this enchantment.\n{R}: Th
- oracle_text advisory -- Rolling Earthquake: oracle_text diverges (similarity 0.08); scryfall='Rolling Earthquake deals X damage to each creature without horsemanship and each player.'
- oracle_text advisory -- Beseech the Queen: oracle_text diverges (similarity 0.20); scryfall="({2/B} can be paid with any two mana or with {B}. This card's mana value is 6.)\nSearch your library for a car
- oracle_text advisory -- Green Sun's Zenith: oracle_text diverges (similarity 0.17); scryfall="Search your library for a green creature card with mana value X or less, put it onto the battlefield, then shu
- oracle_text advisory -- Dimir House Guard: oracle_text diverges (similarity 0.25); scryfall="Fear (This creature can't be blocked except by artifact creatures and/or black creatures.)\nSacrifice a creatu
- oracle_text advisory -- Shriekmaw: oracle_text diverges (similarity 0.26); scryfall="Fear (This creature can't be blocked except by artifact creatures and/or black creatures.)\nWhen this creature
- oracle_text advisory -- Timeless Witness: oracle_text diverges (similarity 0.29); scryfall="When this creature enters, return target card from your graveyard to your hand.\nEternalize {5}{G}{G} ({5}{G}{
- oracle_text advisory -- Acidic Slime: oracle_text diverges (similarity 0.25); scryfall='Deathtouch (Any amount of damage this deals to a creature is enough to destroy it.)\nWhen this creature enters
- oracle_text advisory -- Ageless Entity: oracle_text diverges (similarity 0.03); scryfall='Whenever you gain life, put that many +1/+1 counters on this creature.'
- oracle_text advisory -- Selesnya Sanctuary: oracle_text diverges (similarity 0.06); scryfall="This land enters tapped.\nWhen this land enters, return a land you control to its owner's hand.\n{T}: Add {G}{
- oracle_text advisory -- Blossoming Sands: oracle_text diverges (similarity 0.06); scryfall='This land enters tapped.\nWhen this land enters, you gain 1 life.\n{T}: Add {G} or {W}.'
- oracle_text advisory -- Verdant Sun's Avatar: oracle_text diverges (similarity 0.05); scryfall="Whenever this creature or another creature you control enters, you gain life equal to that creature's toughnes
- oracle_text advisory -- Feed the Clan: oracle_text diverges (similarity 0.04); scryfall='You gain 5 life.\nFerocious — You gain 10 life instead if you control a creature with power 4 or greater.'
- oracle_text advisory -- Nourish: oracle_text diverges (similarity 0.03); scryfall='You gain 6 life.'
- oracle_text advisory -- Eternal Witness: oracle_text diverges (similarity 0.13); scryfall='When this creature enters, you may return target card from your graveyard to your hand.'
- oracle_text advisory -- Elvish Harbinger: oracle_text diverges (similarity 0.20); scryfall='When this creature enters, you may search your library for an Elf card, reveal it, then shuffle and put that c
- oracle_text advisory -- Ezuri, Renegade Leader: oracle_text diverges (similarity 0.16); scryfall='{G}: Regenerate another target Elf.\n{2}{G}{G}{G}: Elf creatures you control get +3/+3 and gain trample until 
- oracle_text advisory -- Scholar of Athreos: oracle_text diverges (similarity 0.13); scryfall='{2}{B}: Each opponent loses 1 life. You gain life equal to the life lost this way.'
- oracle_text advisory -- Brindle Boar: oracle_text diverges (similarity 0.05); scryfall='Sacrifice this creature: You gain 4 life.'
- oracle_text advisory -- Weather the Storm: oracle_text diverges (similarity 0.14); scryfall='You gain 3 life.\nStorm (When you cast this spell, copy it for each spell cast before it this turn.)'
- oracle_text advisory -- Utopia Sprawl: oracle_text diverges (similarity 0.21); scryfall='Enchant Forest\nAs this Aura enters, choose a color.\nWhenever enchanted Forest is tapped for mana, its contro
- oracle_text advisory -- Crab Umbra: oracle_text diverges (similarity 0.16); scryfall='Enchant creature\n{2}{U}: Untap enchanted creature.\nUmbra armor (If enchanted creature would be destroyed, in
- oracle_text advisory -- Staff of Domination: oracle_text diverges (similarity 0.09); scryfall='{1}: Untap this artifact.\n{2}, {T}: You gain 1 life.\n{3}, {T}: Untap target creature.\n{4}, {T}: Tap target 
- oracle_text advisory -- Galvanic Alchemist: oracle_text diverges (similarity 0.18); scryfall='Soulbond (You may pair this creature with another unpaired creature when either enters. They remain paired for
- oracle_text advisory -- Seedcradle Witch: oracle_text diverges (similarity 0.08); scryfall='{2}{G}{W}: Target creature gets +3/+3 until end of turn. Untap that creature.'
- oracle_text advisory -- Trufflesnout: oracle_text diverges (similarity 0.15); scryfall='When this creature enters, choose one —\n• Put a +1/+1 counter on this creature.\n• You gain 4 life.'
- oracle_text advisory -- Heroes' Reunion: oracle_text diverges (similarity 0.01); scryfall='Target player gains 7 life.'
- oracle_text advisory -- Rest for the Weary: oracle_text diverges (similarity 0.05); scryfall='Target player gains 4 life.\nLandfall — If you had a land enter the battlefield under your control this turn, 
- oracle_text advisory -- Accomplished Alchemist: oracle_text diverges (similarity 0.03); scryfall='{T}: Add one mana of any color.\n{T}: Add X mana of any one color, where X is the amount of life you gained th
- oracle_text advisory -- Blighted Steppe: oracle_text diverges (similarity 0.04); scryfall='{T}: Add {C}.\n{3}{W}, {T}, Sacrifice this land: You gain 2 life for each creature you control.'
- oracle_text advisory -- Wellwisher: oracle_text diverges (similarity 0.02); scryfall='{T}: You gain 1 life for each Elf on the battlefield.'
- oracle_text advisory -- Nykthos Paragon: oracle_text diverges (similarity 0.03); scryfall='Whenever you gain life, you may put that many +1/+1 counters on each creature you control. Do this only once e
- oracle_text advisory -- Blossoming Bogbeast: oracle_text diverges (similarity 0.05); scryfall='Whenever this creature attacks, you gain 2 life. Then creatures you control gain trample and get +X/+X until e
- oracle_text advisory -- Genesis Wave: oracle_text diverges (similarity 0.06); scryfall="Reveal the top X cards of your library. You may put any number of permanent cards with mana value X or less fr
- oracle_text advisory -- Champion of the Parish: oracle_text diverges (similarity 0.11); scryfall='Whenever another Human you control enters, put a +1/+1 counter on this creature.'
- oracle_text advisory -- Field Marshal: oracle_text diverges (similarity 0.12); scryfall='Other Soldier creatures get +1/+1 and have first strike. (They deal combat damage before creatures without fir
- oracle_text advisory -- Thalia, Guardian of Thraben: oracle_text diverges (similarity 0.06); scryfall='First strike\nNoncreature spells cost {1} more to cast.'
- oracle_text advisory -- Thalia's Lieutenant: oracle_text diverges (similarity 0.12); scryfall='When this creature enters, put a +1/+1 counter on each other Human you control.\nWhenever another Human you co
- oracle_text advisory -- Rick, Steadfast Leader: oracle_text diverges (similarity 0.16); scryfall="As Greymond, Avacyn's Stalwart enters, choose two abilities from among first strike, vigilance, and lifelink.\
- oracle_text advisory -- Esper Sentinel: oracle_text diverges (similarity 0.14); scryfall="Whenever an opponent casts their first noncreature spell each turn, draw a card unless that player pays {X}, w
- oracle_text advisory -- Coppercoat Vanguard: oracle_text diverges (similarity 0.17); scryfall='Each other Human you control gets +1/+0 and has ward {1}. (Whenever it becomes the target of a spell or abilit
- oracle_text advisory -- Recruitment Officer: oracle_text diverges (similarity 0.17); scryfall='{3}{W}: Look at the top four cards of your library. You may reveal a creature card with mana value 3 or less f
- oracle_text advisory -- Jirina, Dauntless General: oracle_text diverges (similarity 0.09); scryfall="When Jirina enters, exile target player's graveyard.\nSacrifice Jirina: Humans you control gain hexproof and i
- oracle_text advisory -- Harbin, Vanguard Aviator: oracle_text diverges (similarity 0.08); scryfall='Flying\nWhenever you attack with five or more Soldiers, creatures you control get +1/+1 and gain flying until 
- oracle_text advisory -- General Kudro of Drannith: oracle_text diverges (similarity 0.19); scryfall="Other Humans you control get +1/+1.\nWhenever General Kudro or another Human you control enters, exile target 
- oracle_text advisory -- Cathar Commando: oracle_text diverges (similarity 0.06); scryfall='Flash\n{1}, Sacrifice this creature: Destroy target artifact or enchantment.'
- oracle_text advisory -- Brutal Cathar: oracle_text diverges (similarity 0.10); scryfall='Whenever this creature enters or transforms into Brutal Cathar, exile target creature an opponent controls unt
- oracle_text advisory -- Moonrage Brute: oracle_text diverges (similarity 0.22); scryfall='First strike\nWard—Pay 3 life.\nNightbound (If a player casts at least two spells during their own turn, it be
- oracle_text advisory -- King Darien XLVIII: oracle_text diverges (similarity 0.17); scryfall='Other creatures you control get +1/+1.\n{3}{G}{W}: Put a +1/+1 counter on King Darien and create a 1/1 white S
- oracle_text advisory -- Fortified Beachhead: oracle_text diverges (similarity 0.26); scryfall='As this land enters, you may reveal a Soldier card from your hand. This land enters tapped unless you revealed
- oracle_text advisory -- Silent Clearing: oracle_text diverges (similarity 0.10); scryfall='{T}, Pay 1 life: Add {W} or {B}.\n{1}, {T}, Sacrifice this land: Draw a card.'
- oracle_text advisory -- Waterlogged Grove: oracle_text diverges (similarity 0.11); scryfall='{T}, Pay 1 life: Add {G} or {U}.\n{1}, {T}, Sacrifice this land: Draw a card.'
- oracle_text advisory -- Adelbert Steiner: oracle_text diverges (similarity 0.02); scryfall='Lifelink\nAdelbert Steiner gets +1/+1 for each Equipment you control.'
- oracle_text advisory -- Adaptive Omnitool: oracle_text diverges (similarity 0.07); scryfall='Equipped creature gets +1/+1 for each artifact you control.\nWhenever equipped creature attacks, look at the t
- oracle_text advisory -- Kíli the Resourceful: oracle_text diverges (similarity 0.07); scryfall='Storied (If you control three or more artifacts, legendaries, and/or Sagas, you have an enduring story for the
- oracle_text advisory -- Almost Perfect: oracle_text diverges (similarity 0.20); scryfall='Enchant creature\nEnchanted creature has base power and toughness 9/10 and has indestructible.'
- oracle_text advisory -- Arcanum Wings: oracle_text diverges (similarity 0.15); scryfall='Enchant creature\nEnchanted creature has flying.\nAura swap {2}{U} ({2}{U}: Exchange this Aura with an Aura ca
- oracle_text advisory -- Boseiju, Who Endures: oracle_text diverges (similarity 0.38); scryfall='{T}: Add {G}.\nChannel — {1}{G}, Discard this card: Destroy target artifact, enchantment, or nonbasic land an 
- oracle_text advisory -- Botanical Sanctum: oracle_text diverges (similarity 0.29); scryfall='This land enters tapped unless you control two or fewer other lands.\n{T}: Add {G} or {U}.'
- oracle_text advisory -- Bruna, Light of Alabaster: oracle_text diverges (similarity 0.24); scryfall='Flying, vigilance\nWhenever Bruna attacks or blocks, you may attach to it any number of Auras on the battlefie
- oracle_text advisory -- Colossification: oracle_text diverges (similarity 0.14); scryfall='Enchant creature\nWhen this Aura enters, tap enchanted creature.\nEnchanted creature gets +20/+20.'
- oracle_text advisory -- Eldrazi Conscription: oracle_text diverges (similarity 0.39); scryfall='Enchant creature\nEnchanted creature gets +10/+10 and has trample and annihilator 2. (Whenever it attacks, def
- oracle_text advisory -- Glittering Wish: oracle_text diverges (similarity 0.06); scryfall='You may reveal a multicolored card you own from outside the game and put it into your hand. Exile Glittering W
- oracle_text advisory -- Indrik Umbra: oracle_text diverges (similarity 0.38); scryfall='Enchant creature\nEnchanted creature gets +4/+4 and has first strike, and all creatures able to block it do so
- oracle_text advisory -- Mother of Runes: oracle_text diverges (similarity 0.13); scryfall='{T}: Target creature you control gains protection from the color of your choice until end of turn.'
- oracle_text advisory -- Mythic Proportions: oracle_text diverges (similarity 0.40); scryfall='Enchant creature\nEnchanted creature gets +8/+8 and has trample.'
- oracle_text advisory -- Open the Armory: oracle_text diverges (similarity 0.21); scryfall='Search your library for an Aura or Equipment card, reveal it, put it into your hand, then shuffle.'
- oracle_text advisory -- Prodigious Growth: oracle_text diverges (similarity 0.26); scryfall='Enchant creature\nEnchanted creature gets +7/+7 and has trample.'
- oracle_text advisory -- Seaside Citadel: oracle_text diverges (similarity 0.15); scryfall='This land enters tapped.\n{T}: Add {G}, {W}, or {U}.'
- oracle_text advisory -- Skycloud Expanse: oracle_text diverges (similarity 0.06); scryfall='{1}, {T}: Add {W}{U}.'
- oracle_text advisory -- Somberwald Sage: oracle_text diverges (similarity 0.12); scryfall='{T}: Add three mana of any one color. Spend this mana only to cast creature spells.'
- oracle_text advisory -- Unflinching Courage: oracle_text diverges (similarity 0.43); scryfall='Enchant creature\nEnchanted creature gets +2/+2 and has trample and lifelink. (Damage dealt by the creature al
- oracle_text advisory -- Linvala, Shield of Sea Gate: oracle_text diverges (similarity 0.31); scryfall="Flying\nAt the beginning of combat on your turn, if you have a full party, choose target nonland permanent an 
- oracle_text advisory -- Troyan, Gutsy Explorer: oracle_text diverges (similarity 0.15); scryfall='{T}: Add {G}{U}. Spend this mana only to cast spells with mana value 5 or greater or spells with {X} in their 
- oracle_text advisory -- Detention Sphere: oracle_text diverges (similarity 0.25); scryfall="When this enchantment enters, you may exile target nonland permanent not named Detention Sphere and all other 
- oracle_text advisory -- Steel of the Godhead: oracle_text diverges (similarity 0.31); scryfall="Enchant creature\nAs long as enchanted creature is white, it gets +1/+1 and has lifelink. (Damage dealt by the
- oracle_text advisory -- Auroral Procession: oracle_text diverges (similarity 0.07); scryfall='Return target card from your graveyard to your hand.'
- oracle_text advisory -- Reborn Hope: oracle_text diverges (similarity 0.10); scryfall='Return target multicolored card from your graveyard to your hand.'
- oracle_text advisory -- Rampaging Baloths: oracle_text diverges (similarity 0.14); scryfall='Trample\nLandfall — Whenever a land you control enters, create a 4/4 green Beast creature token.'
- oracle_text advisory -- Mossborn Hydra: oracle_text diverges (similarity 0.13); scryfall="Trample (This creature can deal excess combat damage to the player or planeswalker it's attacking.)\nThis crea
- oracle_text advisory -- Scythecat Cub: oracle_text diverges (similarity 0.16); scryfall='Trample\nLandfall — Whenever a land you control enters, put a +1/+1 counter on target creature you control. If
- oracle_text advisory -- Scute Swarm: oracle_text diverges (similarity 0.15); scryfall="Landfall — Whenever a land you control enters, create a 1/1 green Insect creature token. If you control six or
- oracle_text advisory -- Moraug, Fury of Akoum: oracle_text diverges (similarity 0.17); scryfall="Each creature you control gets +1/+0 for each time it has attacked this turn.\nLandfall — Whenever a land you 
- oracle_text advisory -- Avenger of Zendikar: oracle_text diverges (similarity 0.21); scryfall='When this creature enters, create a 0/1 green Plant creature token for each land you control.\nLandfall — When
- oracle_text advisory -- Omnath, Locus of Rage: oracle_text diverges (similarity 0.20); scryfall='Landfall — Whenever a land you control enters, create a 5/5 red and green Elemental creature token.\nWhenever 
- oracle_text advisory -- Phylath, World Sculptor: oracle_text diverges (similarity 0.19); scryfall='When Phylath enters, create a 0/1 green Plant creature token for each basic land you control.\nLandfall — When
- oracle_text advisory -- Courser of Kruphix: oracle_text diverges (similarity 0.17); scryfall='Play with the top card of your library revealed.\nYou may play lands from the top of your library.\nLandfall —
- oracle_text advisory -- Khalni Heart Expedition: oracle_text diverges (similarity 0.19); scryfall='Landfall — Whenever a land you control enters, you may put a quest counter on this enchantment.\nRemove three 
- oracle_text advisory -- Akoum Hellhound: oracle_text diverges (similarity 0.15); scryfall='Landfall — Whenever a land you control enters, this creature gets +2/+2 until end of turn.'
- oracle_text advisory -- Brushfire Elemental: oracle_text diverges (similarity 0.26); scryfall="Haste\nThis creature can't be blocked by creatures with power 2 or less.\nLandfall — Whenever a land you contr
- oracle_text advisory -- Rampant Growth: oracle_text diverges (similarity 0.16); scryfall='Search your library for a basic land card, put that card onto the battlefield tapped, then shuffle.'
- oracle_text advisory -- Search for Tomorrow: oracle_text diverges (similarity 0.26); scryfall='Search your library for a basic land card, put it onto the battlefield, then shuffle.\nSuspend 2—{G} (Rather t
- oracle_text advisory -- Cultivate: oracle_text diverges (similarity 0.24); scryfall='Search your library for up to two basic land cards, reveal those cards, put one onto the battlefield tapped an
- oracle_text advisory -- Evolving Wilds: oracle_text diverges (similarity 0.11); scryfall='{T}, Sacrifice this land: Search your library for a basic land card, put it onto the battlefield tapped, then 
- oracle_text advisory -- Terramorphic Expanse: oracle_text diverges (similarity 0.11); scryfall='{T}, Sacrifice this land: Search your library for a basic land card, put it onto the battlefield tapped, then 
- oracle_text advisory -- Myriad Landscape: oracle_text diverges (similarity 0.25); scryfall='This land enters tapped.\n{T}: Add {C}.\n{2}, {T}, Sacrifice this land: Search your library for up to two basi
- oracle_text advisory -- Primeval Titan: oracle_text diverges (similarity 0.16); scryfall='Trample\nWhenever this creature enters or attacks, you may search your library for up to two land cards, put t
- oracle_text advisory -- Radiant Fountain: oracle_text diverges (similarity 0.12); scryfall='When this land enters, you gain 2 life.\n{T}: Add {C}.'
- oracle_text advisory -- Haunted Fengraf: oracle_text diverges (similarity 0.12); scryfall='{T}: Add {C}.\n{3}, {T}, Sacrifice this land: Return a creature card at random from your graveyard to your han
- oracle_text advisory -- Temple of Abandon: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.\nWhen this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Temple of Deceit: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.\nWhen this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Temple of Enlightenment: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.\nWhen this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Temple of Malady: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.\nWhen this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Temple of Malice: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.\nWhen this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Temple of Mystery: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.\nWhen this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Temple of Plenty: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.\nWhen this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Temple of Triumph: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.\nWhen this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Zhalfirin Void: oracle_text diverges (similarity 0.74); scryfall='When this land enters, scry 1. (Look at the top card of your library. You may put that card on the bottom.)\n{
- oracle_text advisory -- Crystal Grotto: oracle_text diverges (similarity 0.39); scryfall='When this land enters, scry 1.\n{T}: Add {C}.\n{1}, {T}: Add one mana of any color.'
- oracle_text advisory -- Rumble Arena: oracle_text diverges (similarity 0.44); scryfall='Vigilance\nWhen this land enters, scry 1. (Look at the top card of your library. You may put it on the bottom.
- oracle_text advisory -- The Grey Havens: oracle_text diverges (similarity 0.24); scryfall='When The Grey Havens enters, scry 1.\n{T}: Add {C}.\n{T}: Add one mana of any color among legendary creature c
- oracle_text advisory -- Galadriel of Lothlórien: oracle_text diverges (similarity 0.24); scryfall='Whenever the Ring tempts you, if you chose a creature other than Galadriel as your Ring-bearer, scry 3.\nWhene
- oracle_text advisory -- Clifftop Retreat: oracle_text diverges (similarity 0.37); scryfall='This land enters tapped unless you control a Mountain or a Plains.\n{T}: Add {R} or {W}.'
- oracle_text advisory -- Furycalm Snarl: oracle_text diverges (similarity 0.31); scryfall="As this land enters, you may reveal a Mountain or Plains card from your hand. If you don't, this land enters t
- oracle_text advisory -- Steelshaper's Gift: oracle_text diverges (similarity 0.18); scryfall='Search your library for an Equipment card, reveal that card, put it into your hand, then shuffle.'
- oracle_text advisory -- Swiftblade Vindicator: oracle_text diverges (similarity 0.27); scryfall="Double strike (This creature deals both first-strike and regular combat damage.)\nVigilance (Attacking doesn't
- oracle_text advisory -- Lizard Blades: oracle_text diverges (similarity 0.11); scryfall="Double strike\nEquipped creature has double strike.\nReconfigure {2} ({2}: Attach to target creature you contr
- oracle_text advisory -- Magnetic Theft: oracle_text diverges (similarity 0.04); scryfall="Attach target Equipment to target creature. (Control of the Equipment doesn't change.)"
- oracle_text advisory -- Forge Anew: oracle_text diverges (similarity 0.09); scryfall='When this enchantment enters, return target Equipment card from your graveyard to the battlefield.\nDuring you
- oracle_text advisory -- Raubahn, Bull of Ala Mhigo: oracle_text diverges (similarity 0.07); scryfall="Ward—Pay life equal to Raubahn's power.\nWhenever Raubahn attacks, attach up to one target Equipment you contr
- oracle_text advisory -- Speaker of the Heavens: oracle_text diverges (similarity 0.16); scryfall="Vigilance, lifelink (Attacking doesn't cause this creature to tap. Damage dealt by this creature also causes y
- oracle_text advisory -- Path to Exile: oracle_text diverges (similarity 0.12); scryfall='Exile target creature. Its controller may search their library for a basic land card, put that card onto the b
- oracle_text advisory -- Sulfur Falls: oracle_text diverges (similarity 0.27); scryfall='This land enters tapped unless you control an Island or a Mountain.\n{T}: Add {U} or {R}.'
- oracle_text advisory -- Gitaxian Probe: oracle_text diverges (similarity 0.16); scryfall="({U/P} can be paid with either {U} or 2 life.)\nLook at target player's hand.\nDraw a card."
- oracle_text advisory -- Generator Servant: oracle_text diverges (similarity 0.15); scryfall='{T}, Sacrifice this creature: Add {C}{C}. If any of that mana is spent on a creature spell, it gains haste unt
- oracle_text advisory -- Brainstorm: oracle_text diverges (similarity 0.07); scryfall='Draw three cards, then put two cards from your hand on top of your library in any order.'
- oracle_text advisory -- Legion Lieutenant: oracle_text diverges (similarity 0.11); scryfall='Other Vampires you control get +1/+1.'
- oracle_text advisory -- Vampire of the Dire Moon: oracle_text diverges (similarity 0.37); scryfall='Deathtouch (Any amount of damage this deals to a creature is enough to destroy it.)\nLifelink (Damage dealt by
- oracle_text advisory -- Falkenrath Pit Fighter: oracle_text diverges (similarity 0.11); scryfall='{1}{R}, Discard a card, Sacrifice a Vampire: Draw two cards. Activate only if an opponent lost life this turn.
- oracle_text advisory -- Stromkirk Condemned: oracle_text diverges (similarity 0.15); scryfall='Discard a card: Vampires you control get +1/+1 until end of turn. Activate only once each turn.'
- oracle_text advisory -- Voldaren Estate: oracle_text diverges (similarity 0.35); scryfall='{T}: Add {C}.\n{T}, Pay 1 life: Add one mana of any color. Spend this mana only to cast a Vampire spell.\n{5},
- oracle_text advisory -- Bloodghast: oracle_text diverges (similarity 0.19); scryfall="This creature can't block.\nThis creature has haste as long as an opponent has 10 or less life.\nLandfall — Wh
- oracle_text advisory -- Stromkirk Captain: oracle_text diverges (similarity 0.11); scryfall='First strike\nOther Vampire creatures you control get +1/+1 and have first strike.'
- oracle_text advisory -- Drana, Liberator of Malakir: oracle_text diverges (similarity 0.14); scryfall='Flying, first strike\nWhenever Drana deals combat damage to a player, put a +1/+1 counter on each attacking cr
- oracle_text advisory -- Mavren Fein, Dusk Apostle: oracle_text diverges (similarity 0.14); scryfall='Whenever one or more nontoken Vampires you control attack, create a 1/1 white Vampire creature token with life
- oracle_text advisory -- Vampire Socialite: oracle_text diverges (similarity 0.26); scryfall="Menace (This creature can't be blocked except by two or more creatures.)\nWhen this creature enters, if an opp
- oracle_text advisory -- Falkenrath Gorger: oracle_text diverges (similarity 0.27); scryfall="Each Vampire creature card you own that isn't on the battlefield has madness. The madness cost is equal to its
- oracle_text advisory -- Markov Baron: oracle_text diverges (similarity 0.26); scryfall="Convoke (Your creatures can help cast this spell. Each creature you tap while casting this spell pays for {1} 
- oracle_text advisory -- Asylum Visitor: oracle_text diverges (similarity 0.33); scryfall="At the beginning of each player's upkeep, if that player has no cards in hand, you draw a card and you lose 1 
- oracle_text advisory -- Captivating Vampire: oracle_text diverges (similarity 0.12); scryfall='Other Vampire creatures you control get +1/+1.\nTap five untapped Vampires you control: Gain control of target
- oracle_text advisory -- Bloodline Keeper: oracle_text diverges (similarity 0.12); scryfall='Flying\n{T}: Create a 2/2 black Vampire creature token with flying.\n{B}: Transform this creature. Activate on
- oracle_text advisory -- Lord of Lineage: oracle_text diverges (similarity 0.17); scryfall='Flying\nOther Vampire creatures you control get +2/+2.\n{T}: Create a 2/2 black Vampire creature token with fl
- oracle_text advisory -- Kessig Wolf Run: oracle_text diverges (similarity 0.07); scryfall='{T}: Add {C}.\n{X}{R}{G}, {T}: Target creature gets +X/+0 and gains trample until end of turn.'
- oracle_text advisory -- Harrow: oracle_text diverges (similarity 0.19); scryfall='As an additional cost to cast this spell, sacrifice a land.\nSearch your library for up to two basic land card
- oracle_text advisory -- Explosive Vegetation: oracle_text diverges (similarity 0.29); scryfall='Search your library for up to two basic land cards, put them onto the battlefield tapped, then shuffle.'
- oracle_text advisory -- Nature's Lore: oracle_text diverges (similarity 0.19); scryfall='Search your library for a Forest card, put that card onto the battlefield, then shuffle.'
- oracle_text advisory -- Three Visits: oracle_text diverges (similarity 0.18); scryfall='Search your library for a Forest card, put it onto the battlefield, then shuffle.'
- oracle_text advisory -- Vernal Bloom: oracle_text diverges (similarity 0.14); scryfall='Whenever a Forest is tapped for mana, its controller adds an additional {G}.'
- oracle_text advisory -- Gauntlet of Power: oracle_text diverges (similarity 0.19); scryfall='As this artifact enters, choose a color.\nCreatures of the chosen color get +1/+1.\nWhenever a basic land is t
- oracle_text advisory -- Nissa, Who Shakes the World: oracle_text diverges (similarity 0.25); scryfall='Whenever you tap a Forest for mana, add an additional {G}.\n+1: Put three +1/+1 counters on up to one target n
- oracle_text advisory -- Kalonian Hydra: oracle_text diverges (similarity 0.15); scryfall='Trample\nThis creature enters with four +1/+1 counters on it.\nWhenever this creature attacks, double the numb
- oracle_text advisory -- Garruk, Primal Hunter: oracle_text diverges (similarity 0.20); scryfall='+1: Create a 3/3 green Beast creature token.\n−3: Draw cards equal to the greatest power among creatures you c
- oracle_text advisory -- Primordial Hydra: oracle_text diverges (similarity 0.24); scryfall='This creature enters with X +1/+1 counters on it.\nAt the beginning of your upkeep, double the number of +1/+1
- oracle_text advisory -- Voracious Hydra: oracle_text diverges (similarity 0.21); scryfall="Trample\nThis creature enters with X +1/+1 counters on it.\nWhen this creature enters, choose one —\n• Double 
- oracle_text advisory -- Neverwinter Hydra: oracle_text diverges (similarity 0.29); scryfall='As this creature enters, roll X d6. It enters with a number of +1/+1 counters on it equal to the total of thos
- oracle_text advisory -- Steelbane Hydra: oracle_text diverges (similarity 0.16); scryfall='This creature enters with X +1/+1 counters on it.\n{2}{G}, Remove a +1/+1 counter from this creature: Destroy 
- oracle_text advisory -- Gargos, Vicious Watcher: oracle_text diverges (similarity 0.23); scryfall="Vigilance\nHydra spells you cast cost {4} less to cast.\nWhenever a creature you control becomes the target of
- oracle_text advisory -- Skyshroud Claim: oracle_text diverges (similarity 0.26); scryfall='Search your library for up to two Forest cards, put them onto the battlefield, then shuffle.'
- oracle_text advisory -- Martyr of Sands: oracle_text diverges (similarity 0.06); scryfall='{1}, Reveal X white cards from your hand, Sacrifice this creature: You gain three times X life.'
- oracle_text advisory -- Walking Ballista: oracle_text diverges (similarity 0.06); scryfall='This creature enters with X +1/+1 counters on it.\n{4}: Put a +1/+1 counter on this creature.\nRemove a +1/+1 
- oracle_text advisory -- Abiding Grace: oracle_text diverges (similarity 0.11); scryfall='At the beginning of your end step, choose one —\n• You gain 1 life.\n• Return target creature card with mana v
- oracle_text advisory -- Emeria, the Sky Ruin: oracle_text diverges (similarity 0.19); scryfall='This land enters tapped.\nAt the beginning of your upkeep, if you control seven or more Plains, you may return
- oracle_text advisory -- Brainsurge: oracle_text diverges (similarity 0.09); scryfall='Draw four cards, then put two cards from your hand on top of your library in any order.'
- oracle_text advisory -- Street Wraith: oracle_text diverges (similarity 0.26); scryfall="Swampwalk (This creature can't be blocked as long as defending player controls a Swamp.)\nCycling—Pay 2 life. 
- oracle_text advisory -- Unpredictable Cyclone: oracle_text diverges (similarity 0.31); scryfall="If a cycling ability of another nonland card would cause you to draw a card, instead exile cards from the top 
- oracle_text advisory -- Curator of Mysteries: oracle_text diverges (similarity 0.16); scryfall='Flying\nWhenever you cycle or discard another card, scry 1.\nCycling {U} ({U}, Discard this card: Draw a card.
- oracle_text advisory -- Emrakul, the Aeons Torn: oracle_text diverges (similarity 0.14); scryfall="This spell can't be countered.\nWhen you cast this spell, take an extra turn after this one.\nFlying, protecti
- oracle_text advisory -- Ulamog, the Ceaseless Hunger: oracle_text diverges (similarity 0.15); scryfall='When you cast this spell, exile two target permanents.\nIndestructible\nWhenever Ulamog attacks, defending pla
- oracle_text advisory -- Ulamog, the Infinite Gyre: oracle_text diverges (similarity 0.31); scryfall='When you cast this spell, destroy target permanent.\nIndestructible\nAnnihilator 4 (Whenever this creature att
- oracle_text advisory -- Long-Term Plans: oracle_text diverges (similarity 0.09); scryfall='Search your library for a card, then shuffle and put that card third from the top.'
- oracle_text advisory -- Toxic Deluge: oracle_text diverges (similarity 0.13); scryfall='As an additional cost to cast this spell, pay X life.\nAll creatures get -X/-X until end of turn.'
- oracle_text advisory -- Lord of Atlantis: oracle_text diverges (similarity 0.47); scryfall="Other Merfolk get +1/+1 and have islandwalk. (They can't be blocked as long as defending player controls an Is
- oracle_text advisory -- Master of the Pearl Trident: oracle_text diverges (similarity 0.63); scryfall="Other Merfolk creatures you control get +1/+1 and have islandwalk. (They can't be blocked as long as defending
- oracle_text advisory -- Vodalian Hexcatcher: oracle_text diverges (similarity 0.39); scryfall='Flash\nOther Merfolk you control get +1/+1.\nSacrifice a Merfolk: Counter target noncreature spell unless its 
- oracle_text advisory -- Phantasmal Image: oracle_text diverges (similarity 0.58); scryfall='You may have this creature enter as a copy of any creature on the battlefield, except it\'s an Illusion in add
- oracle_text advisory -- Cosi's Trickster: oracle_text diverges (similarity 0.38); scryfall='Whenever an opponent shuffles their library, you may put a +1/+1 counter on this creature.'
- oracle_text advisory -- Sink into Stupor: oracle_text diverges (similarity 0.58); scryfall="Return target spell or nonland permanent an opponent controls to its owner's hand."
- oracle_text advisory -- Dark Ritual: oracle_text diverges (similarity 0.04); scryfall='Add {B}{B}{B}.'
- oracle_text advisory -- Demonic Tutor: oracle_text diverges (similarity 0.21); scryfall='Search your library for a card, put that card into your hand, then shuffle.'
- oracle_text advisory -- Diabolic Intent: oracle_text diverges (similarity 0.25); scryfall='As an additional cost to cast this spell, sacrifice a creature.\nSearch your library for a card, put that card
- oracle_text advisory -- Culling the Weak: oracle_text diverges (similarity 0.13); scryfall='As an additional cost to cast this spell, sacrifice a creature.\nAdd {B}{B}{B}{B}.'
- oracle_text advisory -- Lake of the Dead: oracle_text diverges (similarity 0.14); scryfall="If this land would enter, sacrifice a Swamp instead. If you do, put this land onto the battlefield. If you don
- oracle_text advisory -- Profane Tutor: oracle_text diverges (similarity 0.27); scryfall='Suspend 2—{1}{B} (Rather than cast this card from your hand, pay {1}{B} and exile it with two time counters on
- oracle_text advisory -- Shadowborn Apostle: oracle_text diverges (similarity 0.17); scryfall='A deck can have any number of cards named Shadowborn Apostle.\n{B}, Sacrifice six creatures named Shadowborn A
- oracle_text advisory -- Abhorrent Overlord: oracle_text diverges (similarity 0.24); scryfall='Flying\nWhen this creature enters, create a number of 1/1 black Harpy creature tokens with flying equal to you
- oracle_text advisory -- Reaper from the Abyss: oracle_text diverges (similarity 0.15); scryfall='Flying\nMorbid — At the beginning of each end step, if a creature died this turn, destroy target non-Demon cre
- oracle_text advisory -- Sire of Insanity: oracle_text diverges (similarity 0.14); scryfall='At the beginning of each end step, each player discards their hand.'
- oracle_text advisory -- Jetmir, Nexus of Revels: oracle_text diverges (similarity 0.40); scryfall='Creatures you control get +1/+0 and have vigilance as long as you control three or more creatures.\nCreatures 
- oracle_text advisory -- Thrumming Stone: oracle_text diverges (similarity 0.17); scryfall='Spells you cast have ripple 4. (Whenever you cast a spell, you may reveal the top four cards of your library. 
- oracle_text advisory -- Chariot of Victory: oracle_text diverges (similarity 0.45); scryfall='Equipped creature has first strike, trample, and haste.\nEquip {1}'
- oracle_text advisory -- Voyaging Satyr: oracle_text diverges (similarity 0.13); scryfall='{T}: Untap target land.'
- oracle_text advisory -- Surrak and Goreclaw: oracle_text diverges (similarity 0.63); scryfall='Trample\nOther creatures you control have trample.\nWhenever another nontoken creature you control enters, put
- oracle_text advisory -- Nylea, God of the Hunt: oracle_text diverges (similarity 0.54); scryfall="Indestructible\nAs long as your devotion to green is less than five, Nylea isn't a creature. (Each {G} in the 
- oracle_text advisory -- Extraplanar Lens: oracle_text diverges (similarity 0.51); scryfall='Imprint — When this artifact enters, you may exile target land you control.\nWhenever a land with the same nam
- oracle_text advisory -- Horn of Greed: oracle_text diverges (similarity 0.27); scryfall='Whenever a player plays a land, that player draws a card.'
- oracle_text advisory -- Howling Mine: oracle_text diverges (similarity 0.37); scryfall="At the beginning of each player's draw step, if this artifact is untapped, that player draws an additional car
- oracle_text advisory -- Thraben Inspector: oracle_text diverges (similarity 0.26); scryfall='When this creature enters, investigate. (Create a Clue token. It\'s an artifact with "{2}, Sacrifice this toke
- oracle_text advisory -- Squadron Hawk: oracle_text diverges (similarity 0.19); scryfall='Flying\nWhen this creature enters, you may search your library for up to three cards named Squadron Hawk, reve
- oracle_text advisory -- Curious Farm Animals: oracle_text diverges (similarity 0.10); scryfall='When this creature dies, you gain 3 life.\n{2}, Sacrifice this creature: Destroy up to one target artifact or 
- oracle_text advisory -- Kami of False Hope: oracle_text diverges (similarity 0.09); scryfall='Sacrifice this creature: Prevent all combat damage that would be dealt this turn.'
- oracle_text advisory -- Enduring Innocence: oracle_text diverges (similarity 0.20); scryfall="Lifelink\nWhenever one or more other creatures you control with power 2 or less enter, draw a card. This abili
- oracle_text advisory -- Lurrus of the Dream-Den: oracle_text diverges (similarity 0.23); scryfall='Companion — Each permanent card in your starting deck has mana value 2 or less. (If this card is your chosen c
- oracle_text advisory -- Careful Study: oracle_text diverges (similarity 0.27); scryfall='Draw two cards, then discard two cards.'
- oracle_text advisory -- Faithless Looting: oracle_text diverges (similarity 0.59); scryfall='Draw two cards, then discard two cards.\nFlashback {2}{R} (You may cast this card from your graveyard for its 
- oracle_text advisory -- Purphoros, God of the Forge: oracle_text diverges (similarity 0.60); scryfall="Indestructible\nAs long as your devotion to red is less than five, Purphoros isn't a creature.\nWhenever anoth
- oracle_text advisory -- Mystic Retrieval: oracle_text diverges (similarity 0.49); scryfall='Return target instant or sorcery card from your graveyard to your hand.\nFlashback {2}{R} (You may cast this c
- oracle_text advisory -- Magus of the Bazaar: oracle_text diverges (similarity 0.22); scryfall='{T}: Draw two cards, then discard three cards.'
- oracle_text advisory -- Cephalid Coliseum: oracle_text diverges (similarity 0.62); scryfall='{T}: Add {U}. This land deals 1 damage to you.\nThreshold — {U}, {T}, Sacrifice this land: Target player draws
- oracle_text advisory -- Golgari Grave-Troll: oracle_text diverges (similarity 0.53); scryfall='This creature enters with a +1/+1 counter on it for each creature card in your graveyard.\n{1}, Remove a +1/+1
- oracle_text advisory -- Stinkweed Imp: oracle_text diverges (similarity 0.64); scryfall='Flying\nWhenever this creature deals combat damage to a creature, destroy that creature.\nDredge 5 (If you wou
- oracle_text advisory -- Life from the Loam: oracle_text diverges (similarity 0.68); scryfall='Return up to three target land cards from your graveyard to your hand.\nDredge 3 (If you would draw a card, yo
- oracle_text advisory -- Keranos, God of Storms: oracle_text diverges (similarity 0.58); scryfall="Indestructible\nAs long as your devotion to blue and red is less than seven, Keranos isn't a creature.\nReveal
- oracle_text advisory -- Mogis, God of Slaughter: oracle_text diverges (similarity 0.58); scryfall="Indestructible\nAs long as your devotion to black and red is less than seven, Mogis isn't a creature.\nAt the 
- oracle_text advisory -- Klothys, God of Destiny: oracle_text diverges (similarity 0.65); scryfall="Indestructible\nAs long as your devotion to red and green is less than seven, Klothys isn't a creature.\nAt th
- oracle_text advisory -- Ephara, God of the Polis: oracle_text diverges (similarity 0.57); scryfall="Indestructible\nAs long as your devotion to white and blue is less than seven, Ephara isn't a creature.\nAt th
- oracle_text advisory -- Phenax, God of Deception: oracle_text diverges (similarity 0.65); scryfall='Indestructible\nAs long as your devotion to blue and black is less than seven, Phenax isn\'t a creature.\nCrea
- oracle_text advisory -- Wild Defiance: oracle_text diverges (similarity 0.21); scryfall='Whenever a creature you control becomes the target of an instant or sorcery spell, that creature gets +3/+3 un
- oracle_text advisory -- Berserk: oracle_text diverges (similarity 0.25); scryfall='Cast this spell only before the combat damage step.\nTarget creature gains trample and gets +X/+0 until end of
- oracle_text advisory -- Temur Battle Rage: oracle_text diverges (similarity 0.33); scryfall='Target creature gains double strike until end of turn.\nFerocious — That creature also gains trample until end
- oracle_text advisory -- Might of Old Krosa: oracle_text diverges (similarity 0.33); scryfall='Target creature gets +2/+2 until end of turn. If you cast this spell during your main phase, that creature get
- oracle_text advisory -- Vines of Vastwood: oracle_text diverges (similarity 0.44); scryfall="Kicker {G} (You may pay an additional {G} as you cast this spell.)\nTarget creature can't be the target of spe
- oracle_text advisory -- Legion Leadership: oracle_text diverges (similarity 0.11); scryfall="Until end of turn, double target creature's power and it gains first strike."
- oracle_text advisory -- Spellskite: oracle_text diverges (similarity 0.18); scryfall='{U/P}: Change a target of target spell or ability to this creature. ({U/P} can be paid with either {U} or 2 li
- oracle_text advisory -- Blistering Firecat: oracle_text diverges (similarity 0.21); scryfall='Trample, haste\nAt the beginning of the end step, sacrifice this creature.\nMorph {R}{R} (You may cast this ca
- oracle_text advisory -- Hystrodon: oracle_text diverges (similarity 0.31); scryfall='Trample\nWhenever this creature deals combat damage to a player, you may draw a card.\nMorph {1}{G}{G} (You ma
- oracle_text advisory -- Den Protector: oracle_text diverges (similarity 0.37); scryfall="Creatures with power less than this creature's power can't block it.\nMegamorph {1}{G} (You may cast this card
- oracle_text advisory -- Fire-Lit Thicket: oracle_text diverges (similarity 0.36); scryfall='{T}: Add {C}.\n{R/G}, {T}: Add {R}{R}, {R}{G}, or {G}{G}.'
- oracle_text advisory -- Drogskol Captain: oracle_text diverges (similarity 0.25); scryfall="Flying\nOther Spirit creatures you control get +1/+1 and have hexproof. (They can't be the targets of spells o
- oracle_text advisory -- Supreme Phantom: oracle_text diverges (similarity 0.17); scryfall='Flying\nOther Spirits you control get +1/+1.'
- oracle_text advisory -- Shacklegeist: oracle_text diverges (similarity 0.17); scryfall="Flying\nThis creature can block only creatures with flying.\nTap two untapped Spirits you control: Tap target 
- oracle_text advisory -- Spirit of the Labyrinth: oracle_text diverges (similarity 0.08); scryfall="Each player can't draw more than one card each turn."
- oracle_text advisory -- Flooded Strand: oracle_text diverges (similarity 0.12); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Plains or Island card, put it onto the battlef
- oracle_text advisory -- Geist of Saint Traft: oracle_text diverges (similarity 0.23); scryfall="Hexproof (This creature can't be the target of spells or abilities your opponents control.)\nWhenever Geist of
- oracle_text advisory -- Lingering Souls: oracle_text diverges (similarity 0.16); scryfall='Create two 1/1 white Spirit creature tokens with flying.\nFlashback {1}{B} (You may cast this card from your g
- oracle_text advisory -- Patrician Geist: oracle_text diverges (similarity 0.14); scryfall='Flying\nOther Spirits you control get +1/+1.\nSpells you cast from your graveyard cost {1} less to cast.'
- oracle_text advisory -- Mausoleum Wanderer: oracle_text diverges (similarity 0.19); scryfall="Flying\nWhenever another Spirit you control enters, this creature gets +1/+1 until end of turn.\nSacrifice thi
- oracle_text advisory -- Skyclave Apparition: oracle_text diverges (similarity 0.28); scryfall="When this creature enters, exile up to one target nonland, nontoken permanent you don't control with mana valu
- oracle_text advisory -- White Orchid Phantom: oracle_text diverges (similarity 0.21); scryfall='Flying, first strike\nWhen this creature enters, destroy up to one target nonbasic land. Its controller may se
- oracle_text advisory -- Usher of the Fallen: oracle_text diverges (similarity 0.09); scryfall='Boast — {1}{W}: Create a 1/1 white Human Warrior creature token. (Activate only if this creature attacked this
- oracle_text advisory -- Millicent, Restless Revenant: oracle_text diverges (similarity 0.16); scryfall='Affinity for Spirits (This spell costs {1} less to cast for each Spirit you control.)\nFlying\nWhenever Millic
- oracle_text advisory -- Zhur-Taa Druid: oracle_text diverges (similarity 0.11); scryfall='{T}: Add {G}.\nWhenever you tap this creature for mana, it deals 1 damage to each opponent.'
- oracle_text advisory -- Spark Elemental: oracle_text diverges (similarity 0.46); scryfall="Trample, haste (This creature can deal excess combat damage to the player or planeswalker it's attacking. This
- oracle_text advisory -- Ball Lightning: oracle_text diverges (similarity 0.53); scryfall="Trample (This creature can deal excess combat damage to the player or planeswalker it's attacking.)\nHaste (Th
- oracle_text advisory -- Flamekin Bladewhirl: oracle_text diverges (similarity 0.12); scryfall='As an additional cost to cast this spell, reveal an Elemental card from your hand or pay {3}.'
- oracle_text advisory -- Sunspine Lynx: oracle_text diverges (similarity 0.19); scryfall="Players can't gain life.\nDamage can't be prevented.\nWhen this creature enters, it deals damage to each playe
- oracle_text advisory -- Hellspark Elemental: oracle_text diverges (similarity 0.13); scryfall='Trample, haste\nAt the beginning of the end step, sacrifice this creature.\nUnearth {1}{R} ({1}{R}: Return thi
- oracle_text advisory -- Nova Chaser: oracle_text diverges (similarity 0.12); scryfall='Trample\nChampion an Elemental (When this enters, sacrifice it unless you exile another Elemental you control.
- oracle_text advisory -- Thunderkin Awakener: oracle_text diverges (similarity 0.17); scryfall="Haste\nWhenever this creature attacks, choose target Elemental creature card in your graveyard with toughness 
- oracle_text advisory -- Mogg Maniac: oracle_text diverges (similarity 0.31); scryfall='Whenever this creature is dealt damage, it deals that much damage to target opponent or planeswalker.'
- oracle_text advisory -- Spiteful Sliver: oracle_text diverges (similarity 0.17); scryfall='Sliver creatures you control have "Whenever this creature is dealt damage, it deals that much damage to target
- oracle_text advisory -- Nomads en-Kor: oracle_text diverges (similarity 0.11); scryfall='{0}: The next 1 damage that would be dealt to this creature this turn is dealt to target creature you control 
- oracle_text advisory -- Shaman en-Kor: oracle_text diverges (similarity 0.13); scryfall='{0}: The next 1 damage that would be dealt to this creature this turn is dealt to target creature you control 
- oracle_text advisory -- Stuffy Doll: oracle_text diverges (similarity 0.14); scryfall='Indestructible\nAs this creature enters, choose a player.\nWhenever this creature is dealt damage, it deals th
- oracle_text advisory -- Guilty Conscience: oracle_text diverges (similarity 0.13); scryfall='Enchant creature\nWhenever enchanted creature deals damage, this Aura deals that much damage to that creature.
- oracle_text advisory -- Screaming Nemesis: oracle_text diverges (similarity 0.27); scryfall="Haste\nWhenever this creature is dealt damage, it deals that much damage to any other target. If a player is d
- oracle_text advisory -- Blasphemous Act: oracle_text diverges (similarity 0.20); scryfall='This spell costs {1} less to cast for each creature on the battlefield.\nBlasphemous Act deals 13 damage to ea
- oracle_text advisory -- Chain Reaction: oracle_text diverges (similarity 0.41); scryfall='Chain Reaction deals X damage to each creature, where X is the number of creatures on the battlefield.'
- oracle_text advisory -- Loran's Escape: oracle_text diverges (similarity 0.10); scryfall='Target artifact or creature gains hexproof and indestructible until end of turn. Scry 1.'
- oracle_text advisory -- Worn Powerstone: oracle_text diverges (similarity 0.15); scryfall='This artifact enters tapped.\n{T}: Add {C}{C}.'
- oracle_text advisory -- Flooded Grove: oracle_text diverges (similarity 0.16); scryfall='{T}: Add {C}.\n{G/U}, {T}: Add {G}{G}, {G}{U}, or {U}{U}.'
- oracle_text advisory -- Hedge Maze: oracle_text diverges (similarity 0.22); scryfall='({T}: Add {G} or {U}.)\nThis land enters tapped.\nWhen this land enters, surveil 1. (Look at the top card of y
- oracle_text advisory -- Spawning Kraken: oracle_text diverges (similarity 0.20); scryfall='Whenever a Kraken, Leviathan, Octopus, or Serpent you control deals combat damage to a player, create a 9/9 bl
- oracle_text advisory -- Koma, World-Eater: oracle_text diverges (similarity 0.19); scryfall="This spell can't be countered.\nTrample, ward {4}\nWhenever Koma deals combat damage to a player, create four 
- oracle_text advisory -- Serpent of Yawning Depths: oracle_text diverges (similarity 0.29); scryfall="Krakens, Leviathans, Octopuses, and Serpents you control can't be blocked except by Krakens, Leviathans, Octop
- oracle_text advisory -- Lorthos, the Tidemaker: oracle_text diverges (similarity 0.24); scryfall="Whenever Lorthos attacks, you may pay {8}. If you do, tap up to eight target permanents. Those permanents don'
- oracle_text advisory -- Whelming Wave: oracle_text diverges (similarity 0.13); scryfall="Return all creatures to their owners' hands except for Krakens, Leviathans, Octopuses, and Serpents."
- oracle_text advisory -- Kiora Bests the Sea God: oracle_text diverges (similarity 0.23); scryfall="(As this Saga enters and after your draw step, add a lore counter. Sacrifice after III.)\nI — Create an 8/8 bl
- oracle_text advisory -- Summon: Leviathan: oracle_text diverges (similarity 0.22); scryfall="(As this Saga enters and after your draw step, add a lore counter. Sacrifice after III.)\nI — Return each crea
- oracle_text advisory -- Hullbreaker Horror: oracle_text diverges (similarity 0.12); scryfall="Flash\nThis spell can't be countered.\nWhenever you cast a spell, choose up to one —\n• Return target spell yo
- oracle_text advisory -- Brinelin, the Moon Kraken: oracle_text diverges (similarity 0.14); scryfall="When Brinelin enters and whenever you cast a spell with mana value 6 or greater, you may return target nonland
- oracle_text advisory -- Sin, Unending Cataclysm: oracle_text diverges (similarity 0.15); scryfall="Flying, trample\nAs Sin enters, remove all counters from any number of artifacts, creatures, and enchantments.
- oracle_text advisory -- Trench Gorger: oracle_text diverges (similarity 0.18); scryfall='Trample\nWhen this creature enters, you may search your library for any number of land cards, exile them, then
- oracle_text advisory -- Maze's End: oracle_text diverges (similarity 0.30); scryfall="This land enters tapped.\n{T}: Add {C}.\n{3}, {T}, Return this land to its owner's hand: Search your library f
- oracle_text advisory -- Azorius Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.\n{T}: Add {W} or {U}.'
- oracle_text advisory -- Boros Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.\n{T}: Add {R} or {W}.'
- oracle_text advisory -- Dimir Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.\n{T}: Add {U} or {B}.'
- oracle_text advisory -- Golgari Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.\n{T}: Add {B} or {G}.'
- oracle_text advisory -- Gruul Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.\n{T}: Add {R} or {G}.'
- oracle_text advisory -- Izzet Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.\n{T}: Add {U} or {R}.'
- oracle_text advisory -- Orzhov Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.\n{T}: Add {W} or {B}.'
- oracle_text advisory -- Rakdos Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.\n{T}: Add {B} or {R}.'
- oracle_text advisory -- Selesnya Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.\n{T}: Add {G} or {W}.'
- oracle_text advisory -- Simic Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.\n{T}: Add {G} or {U}.'
- oracle_text advisory -- Planar Nexus: oracle_text diverges (similarity 0.39); scryfall="This land is every nonbasic land type. (Nonbasic land types include Cave, Desert, Gate, Lair, Locus, Mine, Pow
- oracle_text advisory -- Guild Summit: oracle_text diverges (similarity 0.35); scryfall='When this enchantment enters, you may tap any number of untapped Gates you control. Draw a card for each Gate 
- oracle_text advisory -- Gates Ablaze: oracle_text diverges (similarity 0.28); scryfall='Gates Ablaze deals X damage to each creature, where X is the number of Gates you control.'
- oracle_text advisory -- Archdruid's Charm: oracle_text diverges (similarity 0.45); scryfall="Choose one —\n• Search your library for a creature or land card and reveal it. Put it onto the battlefield tap
- oracle_text advisory -- Gond Gate: oracle_text diverges (similarity 0.19); scryfall='Gates you control enter untapped.\n{T}: Add {C}.\n{T}: Add one mana of any color that a Gate you control could
- oracle_text advisory -- Exploration: oracle_text diverges (similarity 0.12); scryfall='You may play an additional land on each of your turns.'
- oracle_text advisory -- Burgeoning: oracle_text diverges (similarity 0.20); scryfall='Whenever an opponent plays a land, you may put a land card from your hand onto the battlefield.'
- oracle_text advisory -- Manabond: oracle_text diverges (similarity 0.32); scryfall='At the beginning of your end step, you may reveal your hand and put all land cards from it onto the battlefiel
- oracle_text advisory -- Amulet of Vigor: oracle_text diverges (similarity 0.10); scryfall='Whenever a permanent you control enters tapped, untap it.'
- oracle_text advisory -- Thran Portal: oracle_text diverges (similarity 0.33); scryfall='This land enters tapped unless you control two or fewer other lands.\nAs this land enters, choose a basic land
- oracle_text advisory -- Gateway Plaza: oracle_text diverges (similarity 0.24); scryfall='This land enters tapped.\nWhen this land enters, sacrifice it unless you pay {1}.\n{T}: Add one mana of any co
- oracle_text advisory -- Sea Gate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.\nAs this land enters, choose a color other than blue.\n{T}: Add {U} or one mana of th
- oracle_text advisory -- Manor Gate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.\nAs this land enters, choose a color other than green.\n{T}: Add {G} or one mana of t
- oracle_text advisory -- Cliffgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.\nAs this land enters, choose a color other than red.\n{T}: Add {R} or one mana of the
- oracle_text advisory -- Citadel Gate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.\nAs this land enters, choose a color other than white.\n{T}: Add {W} or one mana of t
- oracle_text advisory -- Black Dragon Gate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.\nAs this land enters, choose a color other than black.\n{T}: Add {B} or one mana of t
- oracle_text advisory -- The Black Gate: oracle_text diverges (similarity 0.37); scryfall="As The Black Gate enters, you may pay 3 life. If you don't, it enters tapped.\n{T}: Add {B}.\n{1}{B}, {T}: Cho
- oracle_text advisory -- Heap Gate: oracle_text diverges (similarity 0.29); scryfall='{T}: Add {C}.\n{1}, {T}: Add one mana of any color.\n{1}, {T}, Tap an untapped Gate you control: Create a Trea
- oracle_text advisory -- Baldur's Gate: oracle_text diverges (similarity 0.22); scryfall='{T}: Add {C}.\n{2}, {T}: Add X mana of any one color, where X is the number of other Gates you control.'
- oracle_text advisory -- Basilisk Gate: oracle_text diverges (similarity 0.28); scryfall='{T}: Add {C}.\n{2}, {T}: Target creature gets +X/+X until end of turn, where X is the number of Gates you cont
- oracle_text advisory -- Talon Gates of Madara: oracle_text diverges (similarity 0.20); scryfall='When this land enters, up to one target creature phases out.\n{T}: Add {C}.\n{1}, {T}: Add one mana of any col
- oracle_text advisory -- Vexing Devil: oracle_text diverges (similarity 0.11); scryfall='When this creature enters, any opponent may have it deal 4 damage to them. If a player does, sacrifice this cr
- oracle_text advisory -- Golgari Rot Farm: oracle_text diverges (similarity 0.27); scryfall="This land enters tapped.\nWhen this land enters, return a land you control to its owner's hand.\n{T}: Add {B}{
- oracle_text advisory -- Copperline Gorge: oracle_text diverges (similarity 0.34); scryfall='This land enters tapped unless you control two or fewer other lands.\n{T}: Add {R} or {G}.'
- oracle_text advisory -- Graven Cairns: oracle_text diverges (similarity 0.25); scryfall='{T}: Add {C}.\n{B/R}, {T}: Add {B}{B}, {B}{R}, or {R}{R}.'
- oracle_text advisory -- Lotus Vale: oracle_text diverges (similarity 0.25); scryfall="If this land would enter, sacrifice two untapped lands instead. If you do, put this land onto the battlefield.
- oracle_text advisory -- Scorched Ruins: oracle_text diverges (similarity 0.50); scryfall="If this land would enter, sacrifice two untapped lands instead. If you do, put this land onto the battlefield.
- oracle_text advisory -- Lotus Field: oracle_text diverges (similarity 0.14); scryfall='Hexproof\nThis land enters tapped.\nWhen this land enters, sacrifice two lands.\n{T}: Add three mana of any on
- oracle_text advisory -- Blood Sun: oracle_text diverges (similarity 0.09); scryfall='When this enchantment enters, draw a card.\nAll lands lose all abilities except mana abilities.'
- oracle_text advisory -- Fastbond: oracle_text diverges (similarity 0.19); scryfall="You may play any number of lands on each of your turns.\nWhenever you play a land, if it wasn't the first land
- oracle_text advisory -- Grim Tutor: oracle_text diverges (similarity 0.17); scryfall='Search your library for a card, put that card into your hand, then shuffle. You lose 3 life.'
- oracle_text advisory -- Diabolic Revelation: oracle_text diverges (similarity 0.16); scryfall='Search your library for up to X cards, put those cards into your hand, then shuffle.'
- oracle_text advisory -- Dimir Machinations: oracle_text diverges (similarity 0.33); scryfall="Look at the top three cards of target player's library. Exile any number of those cards, then put the rest bac
- oracle_text advisory -- Keldon Champion: oracle_text diverges (similarity 0.35); scryfall='Haste\nEcho {2}{R}{R} (At the beginning of your upkeep, if this came under your control since the beginning of
- oracle_text advisory -- Keldon Marauders: oracle_text diverges (similarity 0.26); scryfall='Vanishing 2 (This creature enters with two time counters on it. At the beginning of your upkeep, remove a time
- oracle_text advisory -- Flame Javelin: oracle_text diverges (similarity 0.18); scryfall="({2/R} can be paid with any two mana or with {R}. This card's mana value is 6.)\nFlame Javelin deals 4 damage 
- oracle_text advisory -- Browbeat: oracle_text diverges (similarity 0.04); scryfall='Any player may have Browbeat deal 5 damage to them. If no one does, target player draws three cards.'
- oracle_text advisory -- Goblin Fireslinger: oracle_text diverges (similarity 0.07); scryfall='{T}: This creature deals 1 damage to target player or planeswalker.'
- oracle_text advisory -- Vulshok Sorcerer: oracle_text diverges (similarity 0.06); scryfall='Haste\n{T}: This creature deals 1 damage to any target.'
- oracle_text advisory -- Cinder Pyromancer: oracle_text diverges (similarity 0.10); scryfall='{T}: This creature deals 1 damage to target player or planeswalker.\nWhenever you cast a red spell, you may un
- oracle_text advisory -- Teetering Peaks: oracle_text diverges (similarity 0.11); scryfall='This land enters tapped.\nWhen this land enters, target creature gets +2/+0 until end of turn.\n{T}: Add {R}.'
- oracle_text advisory -- Worldfire: oracle_text diverges (similarity 0.09); scryfall="Exile all permanents. Exile all cards from all hands and graveyards. Each player's life total becomes 1."
- oracle_text advisory -- Keldon Halberdier: oracle_text diverges (similarity 0.38); scryfall='First strike\nSuspend 4—{R} (Rather than cast this card from your hand, you may pay {R} and exile it with four
- oracle_text advisory -- Mystical Tutor: oracle_text diverges (similarity 0.31); scryfall='Search your library for an instant or sorcery card, reveal it, then shuffle and put that card on top.'
- oracle_text advisory -- Personal Tutor: oracle_text diverges (similarity 0.40); scryfall='Search your library for a sorcery card, reveal it, then shuffle and put that card on top.'
- oracle_text advisory -- Overmaster: oracle_text diverges (similarity 0.36); scryfall="The next instant or sorcery spell you cast this turn can't be countered.\nDraw a card."
- oracle_text advisory -- Mistrise Village: oracle_text diverges (similarity 0.40); scryfall="This land enters tapped unless you control a Mountain or a Forest.\n{T}: Add {U}.\n{U}, {T}: The next spell yo
- oracle_text advisory -- Garruk's Packleader: oracle_text diverges (similarity 0.12); scryfall='Whenever another creature you control with power 3 or greater enters, you may draw a card.'
- oracle_text advisory -- Krosan Warchief: oracle_text diverges (similarity 0.12); scryfall='Beast spells you cast cost {1} less to cast.\n{1}{G}: Regenerate target Beast.'
- oracle_text advisory -- Questing Beast: oracle_text diverges (similarity 0.34); scryfall="Vigilance, deathtouch, haste\nQuesting Beast can't be blocked by creatures with power 2 or less.\nCombat damag
- oracle_text advisory -- Thragtusk: oracle_text diverges (similarity 0.18); scryfall='When this creature enters, you gain 5 life.\nWhen this creature leaves the battlefield, create a 3/3 green Bea
- oracle_text advisory -- Cragplate Baloth: oracle_text diverges (similarity 0.15); scryfall="Kicker {2}{G}\nThis spell can't be countered.\nHexproof, haste\nIf this creature was kicked, it enters with fo
- oracle_text advisory -- Kaheera, the Orphanguard: oracle_text diverges (similarity 0.34); scryfall="Companion — Each creature card in your starting deck is a Cat, Elemental, Nightmare, Dinosaur, or Beast card. 
- oracle_text advisory -- Contested Cliffs: oracle_text diverges (similarity 0.11); scryfall='{T}: Add {C}.\n{R}{G}, {T}: Target Beast creature you control fights target creature an opponent controls. (Ea
- oracle_text advisory -- Elder Gargaroth: oracle_text diverges (similarity 0.14); scryfall='Reach, vigilance, trample\nWhenever this creature attacks or blocks, choose one —\n• Create a 3/3 green Beast 
- oracle_text advisory -- Garruk's Harbinger: oracle_text diverges (similarity 0.19); scryfall='Hexproof from black\nWhenever this creature deals combat damage to a player or planeswalker, look at that many
- oracle_text advisory -- Migloz, Maze Crusher: oracle_text diverges (similarity 0.18); scryfall='Migloz enters with five oil counters on it.\n{1}, Remove an oil counter from Migloz: It gains vigilance and me
- oracle_text advisory -- Nykthos, Shrine to Nyx: oracle_text diverges (similarity 0.28); scryfall='{T}: Add {C}.\n{2}, {T}: Choose a color. Add an amount of mana of that color equal to your devotion to that co
- oracle_text advisory -- Bloated Contaminator: oracle_text diverges (similarity 0.18); scryfall='Trample\nToxic 1 (Players dealt combat damage by this creature also get a poison counter.)\nWhenever this crea
- oracle_text advisory -- Woodland Bellower: oracle_text diverges (similarity 0.21); scryfall='When this creature enters, you may search your library for a nonlegendary green creature card with mana value 
- oracle_text advisory -- Sunpetal Grove: oracle_text diverges (similarity 0.34); scryfall='This land enters tapped unless you control a Forest or a Plains.\n{T}: Add {G} or {W}.'
- oracle_text advisory -- Oblivion Ring: oracle_text diverges (similarity 0.17); scryfall="When this enchantment enters, exile another target nonland permanent.\nWhen this enchantment leaves the battle
- oracle_text advisory -- Enchantress's Presence: oracle_text diverges (similarity 0.10); scryfall='Whenever you cast an enchantment spell, draw a card.'
- oracle_text advisory -- Sterling Grove: oracle_text diverges (similarity 0.19); scryfall="Other enchantments you control have shroud. (They can't be the targets of spells or abilities.)\n{1}, Sacrific
- oracle_text advisory -- Enchanted Evening: oracle_text diverges (similarity 0.10); scryfall='All permanents are enchantments in addition to their other types.'
- oracle_text advisory -- Opalescence: oracle_text diverges (similarity 0.18); scryfall='Each other non-Aura enchantment is a creature in addition to its other types and has base power and base tough
- oracle_text advisory -- Calming Verse: oracle_text diverges (similarity 0.15); scryfall="Destroy all enchantments you don't control. Then if you control an untapped land, destroy all enchantments you
- oracle_text advisory -- Force of Vigor: oracle_text diverges (similarity 0.21); scryfall="If it's not your turn, you may exile a green card from your hand rather than pay this spell's mana cost.\nDest
- oracle_text advisory -- Parallax Wave: oracle_text diverges (similarity 0.21); scryfall="Fading 5 (This enchantment enters with five fade counters on it. At the beginning of your upkeep, remove a fad
- oracle_text advisory -- Scurry Oak: oracle_text diverges (similarity 0.52); scryfall='Evolve (Whenever a creature you control enters, if that creature has greater power or toughness than this crea
- oracle_text advisory -- Generous Ent: oracle_text diverges (similarity 0.46); scryfall='Reach\nWhen this creature enters, create a Food token. (It\'s an artifact with "{2}, {T}, Sacrifice this token
- oracle_text advisory -- Wall of Blossoms: oracle_text diverges (similarity 0.23); scryfall='Defender\nWhen this creature enters, draw a card.'
- oracle_text advisory -- Wall of Omens: oracle_text diverges (similarity 0.23); scryfall='Defender\nWhen this creature enters, draw a card.'
- oracle_text advisory -- Wall of Denial: oracle_text diverges (similarity 0.39); scryfall="Defender, flying\nShroud (This creature can't be the target of spells or abilities.)"
- oracle_text advisory -- Shield Sphere: oracle_text diverges (similarity 0.29); scryfall='Defender\nWhenever this creature blocks, put a -0/-1 counter on it.'
- oracle_text advisory -- Perimeter Captain: oracle_text diverges (similarity 0.37); scryfall='Defender\nWhenever a creature you control with defender blocks, you may gain 2 life.'
- oracle_text advisory -- Assault Formation: oracle_text diverges (similarity 0.36); scryfall="Each creature you control assigns combat damage equal to its toughness rather than its power.\n{G}: Target cre
- oracle_text advisory -- Arcades, the Strategist: oracle_text diverges (similarity 0.53); scryfall="Flying, vigilance\nWhenever a creature you control with defender enters, draw a card.\nEach creature you contr
- oracle_text advisory -- Overgrown Battlement: oracle_text diverges (similarity 0.20); scryfall='Defender\n{T}: Add {G} for each creature you control with defender.'
- oracle_text advisory -- Tree of Redemption: oracle_text diverges (similarity 0.15); scryfall="Defender\n{T}: Exchange your life total with this creature's toughness."
- oracle_text advisory -- Jaddi Offshoot: oracle_text diverges (similarity 0.33); scryfall='Defender\nLandfall — Whenever a land you control enters, you gain 1 life.'
- oracle_text advisory -- Spara's Headquarters: oracle_text diverges (similarity 0.50); scryfall='({T}: Add {G}, {W}, or {U}.)\nThis land enters tapped.\nCycling {3} ({3}, Discard this card: Draw a card.)'
- clause_ledger: no dedicated per-clause artifact. Its function -- every oracle clause modeled/inert/deferred -- is covered by coverage(partial hard-stop) + bracket-note deferrals + viewer oracle cross-check + audit_card_fields oracle-diff. A dedicated ledger is deferred (high per-card cost, marginal added rigor).
- play advisory -- seed 8001 gi 0: repeated main-phase menu at turn 5: driver passed a repeatable action cycle
- play advisory -- seed 8001 gi 1: repeated main-phase menu at turn 5: driver passed a repeatable action cycle
- play advisory -- seed 8001 gi 2: repeated main-phase menu at turn 5: driver passed a repeatable action cycle
- play advisory -- seed 8001 gi 3: repeated main-phase menu at turn 5: driver passed a repeatable action cycle
- claude_sweep recorded at commit 3b90de64b (HEAD 3868fe683a65); re-run if play changed since (play_invariants + smoke digests track play live).

<!-- verify_deck:end -->

## Amended GSZ rules adopted (2026-12-03)

USER (2026-12-03): *"I guess those amended rules seem reasonable. We can adopt them assuming that the cost is still
reduced overall from these prunes."* Cost check (landed binary 94da8b6ac, one pooled batch, 50-game jobs at b20,
d5 seeds 8300001+b*1000 b<30, 2HG 8800001+b*1000 b<10 life 30 / 2 heads; `build/scratch/walls-amend-cost/`):

| cell | arm | avg win turn | search units | vs no prune |
|---|---|---|---|---|
| d5 (1500 g) | no prune (RULES=0, NO_JADDI=0) | 4.6640 | 130.56M | -- |
| d5 | default (rules + narrowed never-Jaddi) | 4.6540 | 105.21M | -19.4% |
| d5 | amended | 4.6520 | 111.49M | -14.6% |
| 2HG (500 g) | no prune | 5.0960 | 71.44M | -- |
| 2HG | default | 5.0940 | 55.07M | -22.9% |
| 2HG | amended | 5.0880 | 58.33M | -18.4% |

The prunes still cut cost in both formats with the amended additions, so `MTG_WALLS_GSZ_AMENDED` is DEFAULT ON
(`=0` restores the rules arm alone).

## Artifacts (2026-12-07, wip/artifacts-land)

* **Keep table:** `mullgen.sh run decks/Walls fast` (K=19, gen setting d1 b1, src tree `ed2619b23`, worktree
  `walls-gen`). Paired keep A/B -0.1615t (4/4 seeds, t -24.0), confounded bottoming A/B -0.0529t (9/9, t -8.5);
  VALIDATION PASSED.
  Overnight rows were expanded to the FULL set first (d5 play rows 300 -> 425, walls2hg 75 -> 100) and accepted with the table absent (0 games changed,
  20 keys re-defined across the three decks landed together). Adoption attribution (`test/keep_adoption_attribution.py`,
  OFF/ON replays pooled into one batch per arm, both sides reproducing their baselines), mull count / bottom /
  order-only / residue: smoke 637/115/3/0; regression 751/137/1/2; overnight 5476/1083/26/8. The 10 same-hand
  Walls games each reproduce their table-off play digest when replayed singly under the table with
  `MTG_EXHAUSTIVE_BOTTOM=0` (the single-game control reproduces the run's digest): bottoming-method residue. GT accepted in all three tiers.
* **Value leaf:** `valueleaf.sh run decks/Walls` (queue `logs/vlq_walls` in the gen worktree). Phase E.5 adopted
  nothing -- every candidate is a cost-for-quality TRADE, the USER's call: staged learned leaf -0.03050t (t -11.27)
  at 1.331x units; nlesc -0.01788 at 1.192x; nlfit -0.01750 at 1.136x; emul -0.00513 at 1.128x. The staged model
  ships inert as `Walls.value.DISABLED.json`. Phase E.8 ADOPTED the sparse heuristic ladder (`Walls.value.json` =
  `{"value_play": {"ladder": "sparse"}}`): 8 seeds x 500 paired games, net -4 turns (4 earlier / 0 later, t -2.00),
  units 0.9763x, 3952/4000 digest-identical. No E.7 play setting (play rows stay d5 b20). The sidecar's
  `value_play` replaces the profile's mull-gen keys wholesale (Beasts has the same shape).
  Suite: smoke 0 win-turn moves, regression 0, overnight 1 game faster; GT accepted in all three tiers.
