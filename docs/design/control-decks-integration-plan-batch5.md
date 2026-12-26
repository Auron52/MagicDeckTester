# Control decks: integration plan, batch-5 addendum (4 decks, 46 missing cards)

2026-12-25, planner pass over the batch-5 research. It extends `control-decks-integration-plan.md` (waves W0-W3, the E1-E31
fix track and the addendum's E32/E33/E5b). Inputs:
* `logs/control-decks/coverage-batch5.txt`;
* the 46 drafts `logs/control-decks/<Deck>/<card>.json`, cited below as `<Deck>/<slug>`;
* the group READMEs, all in `logs/control-decks/`:
  * `Braid of Fire/README-A.md` (Braid spells) and `README-B.md` (shared lands and blue cards);
  * `Confusion/README-C.md` (main deck) and `README-D.md` (sideboard);
  * `Esper Curse Control/README-E.md`;
  * `Reduce Cost Instants/README-F.md` (counters) and `README-G.md` (spells);
* `control-decks-checkpoint.md` (state at 2026-12-25 ~07:15);
* `control-decks-user-questions.md` (the consolidated open questions, cited by their IDs: X-n, AD-1, HUM-3 and so on).

Decks: **Braid of Fire** (BoF), **Confusion** (CF), **Esper Curse Control** (ECC) and **Reduce Cost Instants** (RCI).

## 0. What changed since the main plan, and how this addendum reads the waves

**The base moved.** The main plan was written against `feature/control-mode`, before any package existed. P1a..P20,
W1-1..W1-5 and the routing branch are now written and merged into **`wip/ctl-premerge`**. That branch compiles: e869c4072,
606 targets, with units at 5474/5477 on pm1. The W3 branches (r3, r45, r9, eot, ldf, off, modal, trig, hold) are merged
onto it in **`wip/w3-premerge`** (a665f3ca2), which has never been built. All 46 drafts read `wip/ctl-premerge` e869c4072.
None of them read `wip/w3-premerge`. So each wave keeps its name, but its test changes:

| Wave | Meaning in this addendum | Base for write-ahead |
|---|---|---|
| **W0** | data only: every clause the card needs is already a param the premerge binary reads | `wip/ctl-premerge` |
| **W1** | new C++ that no card outside the batch needs. It may build on ANY P1..P20 package, because they are all written. The batches are W1-6 .. W1-10 | `wip/ctl-premerge` |
| **W2** | a NEW shared package (P21 .. P27): one mechanism that several cards, decks or existing cards consume | `wip/ctl-premerge` |
| **W3** | needs the duel architecture on `wip/w3-premerge`. New W3 packages: **W3-X**, **W3-CC**, **W3-ZN** | `wip/w3-premerge` |

**Checked on `wip/w3-premerge` before planning** (the checkpoint lesson: verify a draft's claim against the tip the work
will land on):
* `MsgKind::Steal` exists (W3-modal, C8, 13 sites). It is a one-way take: the owner lends its card and replies with it.
  It is **not** an exchange, and it is not a "card enters from a library under the other player's control". The string
  "unsupported: control change" is still in `DuelChannel.cpp` on both premerge branches. So Confusion's exchange and Curse
  of Unbinding's steal EXTEND C8; they do not start it (W3-CC).
* W3-ldf's wire v2 exists: `MsgKind::GraveExile`, and `ZoneReadsOf` (6 sites). But `DuelChannel.cpp:3364` still runs
  `opp.graveyard.clear()`, so there is no public projection of the opponent's graveyard. README-D's E2 is therefore
  half-built. W3-ZN extends LDF's wire instead of designing a new one.
* X instants are still rejected by every duel window: `OpponentResponses.cpp:79`, `:92`, `:2553` and `:2563`, and
  `OwnInstantWindow.inc:262` and `:279`, each on `has_x`. This is W3-X.
* `UpkeepTutorOptions` exists (14 sites). None of `upkeep_mana_floated`, `untap_lands_on_resolve`, `overload_cost`,
  `improvise`, `pending_upkeep_draws`, `SpellUncounterableNow`, `PerformEnchantedPlayerUpkeep*` or
  `endstep_return_self_to_hand` exists on either branch. So every new core below is genuinely new.
* The `mtg-rules.md` undaunted text (README-G's E10) is **already fixed** (d162c352c).

**Numbering.** The plan's own addendum already uses E32, E33 and E5b, so batch-5 engine items start at **E34**. New
packages continue from the Braid drafts' own name P21 (README-A; README-B calls it SC2).

---

## 1. Every card: wave and package

46 unique cards. The decks they appear in are BoF, CF (main or side), ECC and RCI (main or side). "Duel half" names the
package that completes the card in the 1v1 duel, when that differs from the goldfish route.

### 1a. W0: data only (8 cards; no rebuild against the premerge binary)

| Card | Decks | Copies the shape of | Duel half | Checks |
|---|---|---|---|---|
| Glacial Fortress | BoF, ECC | Sulfur Falls (`checkland_subtypes [Plains, Island]`, `produces [W,U]`) | (none) | no printed subtypes, so no fetch finds it |
| Raffine's Tower | RCI | Zagoth / Raugrin Triome (Plains Island Swamp, `enters_tapped`, `cycling_cost {3}`) | end-step cycling exists on W3-eot | the RCI provider's fetch candidates must not drop it in human play |
| Spara's Headquarters | RCI | same (Forest Plains Island) | same | same |
| Great Furnace | CF side | Ancient Den (Artifact Land, `produces [R]`) | W3-CC (an artifact-land entrant for Confusion) | without an entry, `KarnWishPins` silently drops it from the -2 pool (README-D §1) |
| Supreme Verdict | ECC | Wrath of God's P2 `destroy_all_types ["Creature"]` + `cant_be_countered` | (none) | VERIFY: ResolveDestroyAll sends a stolen creature to its OWNER's graveyard (E55). P24 later routes its uncounterability through the one predicate |
| Cunning Wish | RCI | Living Wish with `tutor_types [Instant]` (`tutor_to_hand` + `wish_from_sideboard` + `exiles_self_on_resolve`) | already works in the end-step window (`IsInstantTutor`) | the side zone is the wish toolbox (Q-B5-2 / AD-1) |
| Exclude | RCI side | Dismiss (hard counter + `draw 1`) + W1-5 Muddle's `counter_target_spell_types ["Creature"]` | the I1 counter menus. The counter-with-extras case vs an uncounterable spell is P24 | faithfully dead in goldfish (the list casts no creature spells; no `goldfish_inert` needed). E9-F check: CtrKind::Hard reads `params.draw` in all three menus |
| Evacuation | RCI side | Whelming Wave (`bounce_all_creatures`) | **P23** (C7 duel instant mass bounce) | checked: neither resolution chain is gated on card type |

**W0 validation** is unchanged from the main plan §2, with one difference: the binary is the premerge build, not
`build/Release/mtg`. The steps are coverage-only, the card-field and cost audits, a `control_card_class.py` row per card,
probe lists under `logs/control-decks/probe/` (one pooled `--batch` through `box_lane.sh --slots 2`), and a smoke
byte-identity run.

### 1b. W1: self-contained C++ batches on the premerge base (24 cards)

| Batch | Cards (handler each needs) | Cores born here (single-batch consumers) | Fixes riding along (separate commits) | cpp items |
|---|---|---|---|---|
| **W1-6 Braid resolvers** (SpellEffects resolvers, CollectActions X branches, modal X) | **Starstorm** (`x_damage_all_creatures` through Rolling Earthquake's full-range {X} branch; cycling is data); **Impulse** (`cast_dig_mandatory` on the Silundi/Peer cast dig, sizer fold); **Sphinx's Revelation** (`draw_x_gain_life_x` on the draw_x template); **Comet Storm** ({X} burn + multikicker faces + `multikick_extra_targets`: a searched distinct target SET, `CS<t0>,...` pin, `PerformMultiTargetXDamage`); **Karn's Bastion** (`PermAbilityMode::TapProliferate` + the shared `ChooseProliferateSubset`); **Drown in Dreams** (P4 modal mask + `TargetPlayerDrawsX` / `TargetPlayerMillsX`, `modal_mill_x_multiplier 2`, X axis on modal casts = README-B SC4); **Expansion // Explosion** (the FIRST hand-castable split card: `split_face_name` / `split_parent_name` on the adventure route, card to the graveyard; Explosion = {X} burn + `cast_draw_equals_x`; Expansion = a P12 copy PRODUCER, `copy_target_spell_max_mv 4`, as a searched copy rider) | split-card hand faces; SC3 activated proliferate; SC4 modal X; SC6 opponent-library dealing for the mill-X modes | E48 (Muddle transmute reads ZoneManaValue), E49 (CastKeysX covers custom-template X), E50 (proliferate admits Braid's age counters). VERIFY: E19 (done in P11) reports a multikicked Comet Storm as X+2 | 46 |
| **W1-7 Confusion creatures** (end-step sweeps, any-player watchers, token protos, reducer walk) | **Glitterfang** (`endstep_return_self_to_hand "each"`, to the OWNER's hand = the S4 self-bounce core); **Fleeting Effigy** (`"controller"` form + existing firebreathing); **Reinforced Ronin** (`"controller"` form + `cycling_is_channel`, excluded from cycle watchers, reducers and Cyclone); **Norin the Wary** (any-player cast trigger, a NEW any-creature attack watcher, exile with a delayed return at the next end step under its owner = S5); **Genesis Chamber** (nontoken-creature-enters clause, intervening-if untapped, token for the entrant's controller; the S6 ARTIFACT TOKEN CORE: `BuildTokenProto` extra types); **The Great Henge** (`cost_less_greatest_power_own` in the P13 reducer walk, `tap_self_lifegain` mirroring `tap_self_damage` with a PayRollback entry, own-nontoken-enters counter + draw); **Cityscape Leveler** (cast and attack "destroy up to one nonland" triggers, a searched pin each; `CreatePowerstoneToken` with `mana_not_for_nonartifact_spells`; existing unearth) | S4, S5, S6, Powerstone + restricted mana (README-D E4), nonland tap-lifegain (README-D E5) | **E36** (token creation runs the enter cascade; Leveler's Powerstone needs it), **E46** (opponent-half end steps run the delayed-return and self-bounce sweeps) | 40 |
| **W1-8 Confusion sideboard artifacts** (PermAbilityModes, exile-as-cost, P7/P16 reuse) | **Treasure Vault** (artifact land + `{X}{X},{T}, sac: X Treasures`, the Gorilla Shaman X fan); **Relic of Progenitus** (two modes: tap = target player exiles one card of THEIR choice; `{1}`, exile self = exile all graveyards + draw); **The Stone Brain** (exile-as-cost sorcery activation; the name chosen on resolution through P16's Needle name apparatus; Extirpate over graveyard + hand + library, a draw per hand exile); **Portal to Phyrexia** (ETB: each opponent sacrifices 3 creatures of THEIR choice (Fleshbag rule in goldfish); upkeep: mandatory reanimation from ANY graveyard through P7's `reanimate_any_graveyard` + the Emeria route, Phyrexian subtype) | **exile-as-cost** (`PermAbilityExilesSelf`, never `SacrificeSourceAsCost`, so Karn's exile half sees the card: README-D E3) | E36 (Vault's Treasures), E43's goldfish side (opponent-graveyard reads in the search copies) | 28 |
| **W1-9 RCI tutors, reducers and the loop** (tutor filters, the P13 reducer walk, convoke, loop driver) | **Mystical Teachings** and **Waterlogged Teachings // Inundated Archive** (the S-FLASH pseudo type name `"Flash"` in `CardMatchesTypeName`; flashback exists; Legion Leadership MDFC shape, hybrid front pip); **Curtains' Call** (S-DESTROY-N: `kDestroyTypeCreature` + `destroy_target_count 2` on P1a's typed destroy route and the Force of Vigor pair pin `FV<a>,<b>`; **undaunted** = `OpponentHeads()` in `EffectiveSpellCostImpl`); **Whir of Invention** (Chord's X put-tutor generalised past creatures; **improvise** = convoke's artifact sibling, generic only; the put Anvil gets an imprint axis); **Sprout Swarm** (existing token + buyback face; **generic noncreature convoke**; the **Sprout Swarm loop driver** `ApplyBuybackTokenLoop` + `Action::loop_count`, the `ApplyBlinkLoop` precedent, CR 732 shortcut) | S-FLASH, undaunted, improvise, generic convoke, S-LOOP. All five are extension points of P13's unified reducer walk or of existing routes, each with ONE consumer in the repo today, so they are not separate W2 packages. If a later deck adds a second consumer, the code is already shared | **E39** (Whir's put Anvil imprints nothing), **E40** (Chord branch hard-codes creatures), **E41** (same-turn reducer credit misses put/later Anvils), **E54** (exact multi-target admission, pending Q-B5-13) | 24 |
| **W1-10 RCI counter kinds** (OpponentResponses counter kinds on I1's menus; analyzer) | **Perplex** (transmute is data; new `counter_unless_discards_hand` = CtrKind::DiscardHand: a synthesized answer beside "pay {N}" at cap 2, a `ResChoice` with `stops_counter` under W3; never offered against an empty hand (sound fold); `IsInteraction`) | **C2 counter type negation** (`CounterTargetTypeOk` switches to `DigFilterMatches`, so `["Card","-Creature"]` = noncreature; a loader check validates each type name). Its card, Unwind, lands with P22 | **E38** (keep-model analyzer goldfish-inert bucket, transmute case) | 7 |

W1-6 to W1-10 touch disjoint code areas. They run serially in the premerge integration worktree, so each build is
incremental, as in the main plan §3. Every new param is gated on the new cards, so existing decks must stay byte-identical
(gate I: smoke identity; gate D: the duel default digests).

### 1c. W2: new shared packages (P21 .. P27; 14 cards plus riders on cards elsewhere)

| Card | Package | Why it is shared |
|---|---|---|
| Braid of Fire | **P21** own-upkeep instant plan | the window serves every instant and instant-speed ability in BoF (Impulse, Explosion, Comet Storm, Revelation, Drown, Starstorm cycling, Karn's Bastion), absorbs the existing upkeep tutor window (Enlightened Tutor in BoF, RCI, Confusion and existing decks), and re-runs in P17's Paradox Haze steps |
| Rewind, Unwind, Snap, Frantic Search | **P22** untap lands on resolve | one param and one refund predicate shared by four cards in two zones; ~25 existing `etb_untap_lands` refund readers (Cloud of Faeries, Peregrine Drake) move onto the same predicate |
| Cyclonic Rift (+ Evacuation's duel half) | **P23** overload + instant mass bounce | the overload face is a new alternative-cost face on P4's kicked/entwine axis; C7's mass-bounce option is shared by Rift (overloaded) and Evacuation |
| Veil of Summer (+ the counter-with-extras riders of Rewind, Unwind, Exclude, Arcane Denial and the existing Dismiss) | **P24** the one "can't be countered" predicate | ~12 raw `cant_be_countered` reads collapse to one predicate that Veil's per-player lock also feeds (E42) |
| Arcane Denial | **P25** pending next-upkeep draws | a delayed-trigger state on Player that both worlds, both duel sides, the forecast and the keys must carry |
| Curse of Thirst, Cruel Reality, Curse of Surveillance, Curse of Unbinding (goldfish half), Curse of Fool's Wisdom | **P26** enchanted-player upkeep (EPU) set + curse draw hook | the trigger set fires on the ENCHANTED player's upkeep, across controllers and in P17's extra steps; `CursesAttachedTo` is shared by Thirst and Surveillance |
| Confusion in the Ranks | **P27** control exchange core (engine and goldfish half) | the exchange primitive, the any-side enter watcher on EVERY enter route, and the owner-vs-controller keys and readers. Its duel half is W3-CC, which also carries Curse of Unbinding's duel steal and the existing steals |

### 1d. W3: duel completion (cards whose last missing clause is duel-only)

No batch-5 card is W3-ONLY. Every card has a goldfish route in W0, W1 or W2. The duel halves go to three new W3 packages
plus existing W3 branches:

| W3 package | Duel halves of |
|---|---|
| **W3-X** end-of-turn X spells and own-instant families | Sphinx's Revelation, Drown in Dreams, Comet Storm, Explosion, Starstorm (sweep at AfterAttackers / AfterBlockers / EndStep), Stroke of Genius (existing card), Karn's Bastion (end-step proliferate), Impulse (cast dig at the end step), Whir (instant put-tutor; also closes Chord's off-turn gap), Sprout Swarm (instant token maker, incl. flash chump blockers), Frantic Search (searched discard pair in `CastOwnInstant`; re-priority after an own option), Mystical Teachings (end-step flashback = R7) |
| **W3-CC** duel control-change core (extends W3-modal's C8) | Confusion in the Ranks, Curse of Unbinding, the Confusion cross-side cards (Glitterfang, Effigy, Ronin, Norin, Genesis Chamber, The Great Henge after a swap), the gift Powerstone/Treasure tokens (Leveler, Vault); existing steals (Archmage's Charm, Kiora III, Nicol Bolas -2, Captivating Vampire, Expropriate) |
| **W3-ZN** opponent zones and defender choices (extends W3-ldf's wire v2) | Relic of Progenitus (both modes vs the opponent), The Stone Brain (graveyard + hand + library by name), Portal to Phyrexia (the defender's searched triple edict; reanimation from their graveyard); existing: Reanimate either graveyard (P7), Tormod's Crypt, Farewell's graveyard mode |
| existing W3 branches | Expansion's counterspell / burn copy (R3-R5 exchange, AnswerOptions); P22's projection untaps (r45 closures); P25's duel turn boundary (r45 ExchangeMenu); Veil's AfterCast "protect" option (r45); Curtains' Call off-turn (W3-off family, R-9); Evacuation (P23 builds its option on W3-eot's `OwnActionOptions`); Cyclonic Rift overloaded at EndStep / AfterAttackers (P23 on W3-eot); Cunning Wish (already works) |

### 1e. Summary per deck

| Deck | Missing | W0 | W1 | W2 | GF-complete after | Duel-complete after | Note |
|---|---|---|---|---|---|---|---|
| **Esper Curse Control** | 7 | 2 (Glacial Fortress, Supreme Verdict) | 0 | 5 (P26) | **P26** (+E55 owner routing) | P26 + **W3-CC** (Unbinding) + W3 r45 (Memory Lapse wars, existing) | the most separable: one new package on top of written ones |
| **Braid of Fire** | 10 | 1 (Glacial Fortress) | 7 (W1-6) | 2 (P21 Braid; P23 Rift) | W1-6 + **P21** + P23 | + **W3-X** (most of the instants' duel value) + W3-eot (Rift) | without P21 every Braid is blank: the deck has no engine |
| **Reduce Cost Instants** | 19 (14 main + 5 side) | 5 (Towers, Cunning Wish, Exclude, Evacuation) | 6 (W1-9 x5, W1-10 Perplex) + Sphinx's Revelation from W1-6 | 7 (P22 x4, P23 Rift, P24 Veil, P25 Arcane Denial) | W1-6, W1-9, W1-10, **P22, P23, P24, P25** | + W3-X, W3-r45 counter wars, W3-off (Curtains' Call) | duel-first; the goldfish kill is the 2-Anvil Sprout loop (Q-B5-12) |
| **Confusion** | 13 (6 main + 7 side) | 1 (Great Furnace) | 11 (W1-7 x7, W1-8 x4) | 1 (P27) | W1-7, W1-8, **P27** | **W3-CC** (a prerequisite for ANY duel run) + W3-ZN | proposed duel-only (Q-B5-1); until W3-CC every exchange in the duel is a silent no-op |

Unique cards by wave: **W0 8, W1 24** (W1-6 7, W1-7 7, W1-8 4, W1-9 5, W1-10 1; Sphinx's Revelation counted once, in
W1-6), **W2 14** (P21 1, P22 4, P23 1, P24 1, P25 1, P26 5, P27 1; Evacuation's duel half rides P23 but the card is counted in
W0), **W3-only 0**. 8 + 24 + 14 = 46.

---

## 2. New shared packages (W2 and W3): scope, DAG, size, test plan

### 2a. The DAG (edges onto existing packages and W3 branches)

```
existing, all written (merged in wip/ctl-premerge):        P4 modal ─┬─> P23 overload (Rift) ──────────────┐
  I1 counters, W1-1 (Boomerang/Sink bounce), W1-5 (Muddle)            │                                     │
  P13 reducer walk, P14 enchant-player, P17 upkeep steps,             └─> W1-6 Drown (modal X)              │
  P18 madness, P3 turn locks, P1a typed destroy, P7, P12, P16                                               │
                                                                                                            v
P17 ──> P21 own-upkeep plan (Braid) ──────────────(duel AfterCast hook)───────────────────────> W3-eot/r45
P13 ──> W1-9 (undaunted, improvise, convoke, loop)                                                          ^
I1 + W1-1 + W1-10 (C2) ──> P22 untap on resolve ───────────(projection untaps)───────────────> W3-r45 ─────┤
I1 + P3 ──> P24 uncounterable predicate + Veil ──────────────(ExchangeMenu reads)────────────> W3-r45      │
I1 ──> P25 next-upkeep draws (Arcane Denial) ────────────(turn boundary, forecast)───────────> W3-r45      │
P14 + P17 + P18 + P20 ──> P26 EPU curse set ──(Unbinding duel steal)──> W3-CC <── W3-modal (C8 Steal)     │
E36 + E45 ──> P27 exchange core (Confusion) ─────────────────────────> W3-CC                               │
P7 + P16 + W1-8 ──────────────────────────────────────────────────────> W3-ZN <── W3-ldf (wire v2)         │
W1-6 + W1-9 + W3-eot + W3-off + W3-r45 (window_x_op) + W3-modal ──────> W3-X ───────────────────────────────┘
```

Roots that can start now on `wip/ctl-premerge`: P21, P22 (its C2 edge is the small W1-10, or fold C2 into P22), P24, P25,
P26, P27, and P23. The W3 packages need `wip/w3-premerge` to compile first.

### 2b. Package table

| Pkg | Scope (design from the named draft) | Cards / consumers | Depends on | Size (cards / cpp items) | Test plan beyond the standard gates (units fail-without/pass-with, gate I, gate D, coverage-only, viewer audit, probe lists) |
|---|---|---|---|---|---|
| **P21 own-upkeep instant plan** (= SC2) | `BoF/braid-of-fire` + README-A §Shared cores 1. (1) Braid's payload `cumulative_upkeep_add_mana "R"` on the existing cumulative-upkeep loop (`PerformUpkeepCumulativeGifts`, generalised to both payloads). (2) At each own upkeep step, after that step's triggers and BEFORE the pool clear, a SEARCHED instant-speed plan: the TurnSolver plan enumeration restricted to instants with all their fans, cycling seeds, instant-speed activations (TapProliferate, fetchlands) and the Expansion rider. No land drop, no sorcery-speed cast, "do nothing more" first. (3) Executor pinned by the previous turn's crossing (the `scripted_upkeep_tutor` digit widened to a plan pin per upkeep-step ordinal); an unpinned step gets a live searched solve (the RealStutNode pattern); rollout = BoundaryFan digits per step; beyond the horizon only = the provider's upkeep playout order. (4) Paradox Haze steps re-run the cumulative upkeep (E35) and the plan. (5) The upkeep frame is priced through `ChargeDecisionUnits`, never capped. (6) The window's admission is Q-B5-3. Build order: a byte-identical refactor of `UpkeepTutorOptions` first, then widen the menu | Braid of Fire; every BoF instant; Karn's Bastion's upkeep line; the existing tutor-to-top window (absorbed) | P17 (per-step pins, `PerformP17AdditionalUpkeepSteps`); the existing upkeep tutor window; W3-eot/r45 for the duel AfterCast hook (E51) | 1 card / 6 own items + the window (the largest single item in batch 5, comparable to P17). E34, E35, E50, E51 ride in | (1) refactor commit byte-identical on smoke AND on the duel digests (the tutor window is used by existing decks); (2) unit: Braid {R} spent on an upkeep Impulse and gone before the draw (E34 fail-without); (3) unit: Haze + Braid gives pools k then k+1 and a Bastion activation in step 1 raises step 2 (E35 + E50); (4) executor == rollout on a pinned two-step plan; (5) an unpinned second step is searched, never defaulted (per-step pin unit, the P17 precedent); (6) the census of upkeep-frame width on a big Braid + Haze before the 3x-Hinata gate measurement; (7) d8 b0 recovery of every slower game in any deck the window moves |
| **P22 untap lands on resolve** (= C1) | `RCI/rewind` (full site list) + `RCI/frantic-search`. New param `untap_lands_on_resolve`; the body is the existing `EtbUntapLands`, applied only when the spell RESOLVES: in `CastAndResolveRemand` (goldfish counter rider), in the removal-bounce resolution + rollout twin (Snap), and in the instant/sorcery resolution tail (Frantic Search). ONE refund predicate replaces every `etb_untap_lands` read that treats it as a MANA REFUND (README-F calls it `LandUntapRefund`; the Frantic draft `UntapsLandsOnArrivalOrResolve`: **use `LandUntapRefund`**); ETB-trigger readers stay. Tap-ahead into float for the rider variant. Snap's C6 (`BounceScopeOf`: `bounce_target_permanent` + `targeting Creature` -> AnyCreature) rides here. Duel: untap our PROJECTIONS in X's state and mirror the untap in our state; every later window of the turn must see it. Viewer: the human untap chooser (Q-B5-11) | Rewind (4), Unwind (3), Snap (2), Frantic Search (3); the refund readers of Cloud of Faeries and Peregrine Drake | I1 (rider); W1-1 (Boomerang's bounce route for Snap); W1-10 (C2, Unwind's noncreature filter); W3-r45 for the duel closures and the owner-state replay; W3-eot for Frantic's discard pair (in W3-X) | 4 cards / ~18 items + the ~25-site refund census | (1) census list committed with the change: every `etb_untap_lands` reader classified refund vs trigger; (2) **byte-identity for Cloud of Faeries / Peregrine Drake decks** (a pure predicate rename for them); (3) unit: a countered Rewind untaps nothing; a resolved one untaps up to 4, yield order; (4) unit: under one Anvil, Rewind nets +2 and the planner's pool census credits it; (5) duel unit: after an opponent-turn Rewind, our projections in X's state are untapped and a later window that turn sees them |
| **P23 overload + instant mass bounce** (= SC5 + C7) | `BoF/cyclonic-rift` + `RCI/evacuation`. `overload_cost` synthesizes a "(Overloaded)" face on the kicked/Entwine axis (`KickedFaceFor`); the face cost replaces the printed cost, reducers apply (CR 601.2f), never offered on a free or other alt-cost cast (CR 118.9a); `PerformBounceAllOppNonland`; viewer verb "overload", not "kick". Single-target Rift reuses Sink into Stupor's mode (W1-1). Duel: one option class "instant mass bounce" in `OwnActionOptions` at EndStep and AfterAttackers with both closures (resolve bounces X's, resolve_own ours; tokens cease; bounced attackers leave combat), a predicate shared by overloaded Rift and Evacuation. Sound identity folds (default ON): no overloaded or single-target variant without an opposing nonland permanent unless a cast-count reader exists | Cyclonic Rift; Evacuation's duel half | P4 (entwine face route); W1-1 (Sink bounce); W3-eot (`OwnActionOptions`) for the duel half | 1 card (+1 duel half) / ~9 items | (1) unit: overloaded cost under Anvil = {4}{U}{U} reduced on the generic only; (2) unit: Isochron/free-cast route never offers the overloaded face; (3) duel unit: own-turn bounce crosses the channel (VERIFY first; if not, add the "return every nonland permanent you control" channel effect); (4) duel unit: Evacuation after attackers removes the attackers from combat (E61 verify); (5) paired duel A/B on the small set (Merfolk, Stompy are the targets) |
| **P24 the one "can't be countered" predicate + Veil** | `RCI/veil-of-summer` + README-F C3. (1) `SpellUncounterableNow(state, def, caster)`: every counter-legality read goes through it (E42; the list is in the Veil draft). (2) C3: a counter with extras (Rewind/Unwind untap, Exclude/Dismiss draw, Arcane Denial's delayed draws) still targets and resolves vs an uncounterable spell, with `counter = None`. (3) Veil's statics: `colors_cast_this_turn[2]` (cast spells only; copies do not count), a per-player can't-be-countered lock (`turn_player_locks2`, beside P3's `turn_player_locks`), `Permanent::temp_hexproof_from_colors` and player hexproof-from-colours read at every targeting site with the source's colours threaded through | Veil of Summer; the C3 riders of Rewind, Unwind, Exclude, Arcane Denial and the existing Dismiss (Counterspells); Supreme Verdict's uncounterability reads through it | I1 (counter menus); P3 (turn locks); W3-r45 (ExchangeMenu also reads it); W3-r45 for Veil's AfterCast "protect" option | 1 card / ~10 items + ~12 read sites | (1) refactor commit (the predicate alone) byte-identical on smoke and on the duel digests; (2) unit per read site: Veil's lock makes our next spell uncounterable in CounterOptions, AnswerOptions and ExchangeMenu; (3) unit: Exclude vs an uncounterable creature spell draws and does not counter; (4) unit: hexproof from blue/black stops a blue targeted spell at the targeting site and at resolution (608.2b); (5) unit: an Isochron copy does not set `colors_cast_this_turn` |
| **P25 pending next-upkeep draws** (= C5) | `RCI/arcane-denial`. `delayed_draw_next_upkeep` (caster) and `delayed_target_controller_may_draw_next_upkeep` (up to two, the drawer's choice). New Player fields `pending_upkeep_draws` / `pending_upkeep_may_draw` that ACCUMULATE; `ResolvePendingUpkeepDraws` at the top of `GameEngine::UpkeepStep` and at the same point in `SimulateEndAndStartNextTurn` (Asylum Visitor lockstep pattern). Duel: both sides' own states resolve at each turn's upkeep; the forecast applies them; memo and transposition keys include them | Arcane Denial | I1 (rider + menus); W3-r45 (ExchangeMenu, turn boundary) | 1 card / 7 items | (1) unit: executor == rollout with two Denials resolved in one turn (accumulation); (2) key unit: two states differing only in pending draws are NOT merged; (3) duel unit: the countered player's may-draw is decided by that player at its next upkeep, in its own process; (4) forecast unit: the next-turn simulation applies the draws (the draft's main quality risk) |
| **P26 enchanted-player upkeep (EPU) set + curse draw hook** | `ECC/*` + README-E §Shared cores 2-7. (1) `PerformEnchantedPlayerUpkeepCurses(state, enchanted, scope)` walks `ForEachAuraOnPlayer(enchanted)` across ALL controllers in Aura timestamp order (a sound identity fold, proved in README-E; no viewer prompt). Call sites in lockstep: the notional opponent upkeep (`RunTurnFrom`'s `opponent_turn` after Mogis/Ephara/Visitor; twin `SimulateEndAndStartNextTurn` ~92960); the active player's own upkeep (nonactive player's curses first, CR 603.3b); every Paradox Haze step (`PerformP17AdditionalUpkeepSteps`). (2) Duel scope: each trigger resolves in exactly ONE process on the real states (Surveillance in its controller's; Thirst, Cruel Reality, Unbinding in the enchanted player's), keyed on `m_duel_real_side && !InRolloutForCtrlInject()`. (3) `CursesAttachedTo` (subtype Curse only, any controller). (4) `cursedraw::OnActualDraw(state, drawer)` beside every `drawemblem::OnActualDraw` (HandEntry.h:523, OpponentDeck.h:301/:539; add the drawer argument); life gain through the recording helper so it crosses as `DuelLifeEv::Gain`. (5) the dealt goldfish library for Fool's Wisdom and Unbinding (E58). (6) madness for an enchant-player permanent: `chosen_player` from P18's `MadnessPin.target`, one variant per player. (7) the opponent-turn plan pin `scripted_opp_upkeep_draw` (the morph `scripted_eot_face_up` pattern) for Surveillance. (8) Cruel Reality's edict menu `EdictVictimClasses` + `OpponentEdictVictimOrder` (life LOSS, not damage). (9) Unbinding's goldfish steal with owner routing (E55) | Curse of Thirst, Cruel Reality, Curse of Surveillance, Curse of Fool's Wisdom, Curse of Unbinding (goldfish); Paradox Haze (Blue Lifegain) steps re-fire them | P14 (enchant_player, `chosen_player`, `CrossSideCard`); P17 (extra steps); P18 (`MadnessPin.target`); P20 (Thoughtseize self-target premise, E57); W3-CC for Unbinding's duel half | 5 cards / ~24 items | (1) unit: executor/rollout lockstep of the EPU walk at all three call sites; (2) duel unit: each EPU trigger fires ONCE per process (the README-E double-fire risk, all five drafts list it); (3) unit: a projected opponent draw in our real state does not drain twice (E63 verify); (4) unit: Thirst counts Curses only (Haze attached does not count); (5) unit: Surveillance's pin is consumed at the opponent upkeep whether or not the trigger fires; (6) goldfish: dealing the opponent a library changes ECC games only (decking becomes possible, intended); (7) Siren Stormtamer treats a player-targeting Aura spell as "targets you" (E59 verify, Merfolk is in the small set) |
| **P27 control exchange core** (engine + goldfish half) | `CF/confusion-in-the-ranks` + README-C §2-§3 (S1, S2). (1) `ExchangeControl(state, a, b, src)` beside `GainControlOfPermanent` (SpellEffects.h:69730): re-find both by number; void unless both are on the battlefield, under different controllers and still share a card type (CR 701.12b); swap `controller_index`; both summoning sick by control (CR 302.6) and removed from combat; no ETB; attachments stay. (2) `FireExchangeWatchers` on EVERY enter route (E45): the universal `FireEtbWatchers` cascade BEFORE its creature gate, `OnLandEntered`, the passive opponent's land drop, `MaterializeOpponentSpawns`, `ReturnExiledUntilLeaves`, token creation (E36). The ENTRANT's controller chooses; "shares a card type" uses ALL the entrant's types (an artifact land takes a land); mandatory when a legal target exists. (3) Searched targets: a `CX<n>,...` pin on every entering action, a turn-scoped `scripted_exchange_targets` for end-step entries; `RestrictExchangeCandidates` with SOUND folds only (`MTG_UNPRUNE=exchange`). (4) An explicit searched order for one controller's simultaneous enter triggers (Genesis Chamber vs Confusion; Portal's edict, a Henge draw). (5) The passive goldfish opponent as chooser (Q-B5-5). (6) Keys fold `controller != owner` (E47); audit "yours" readers that use `owner_index` (README-C F6); land-Aura mana keyed on the enchanted land's controller (E37) | Confusion in the Ranks; Mycosynth Lattice lines (P15, the colourless reader); every entrant in the Confusion list | P15 (Lattice makes permanents artifacts); P16 (Karn); E36, E45, E37, E47 ride in; W3-CC for the duel half | 1 card / ~10 items + ~6 enter routes | (1) **gate I on every deck**: the watcher is stamp-gated, so no existing deck's game may move (Gold Rush / Corsair Captain Treasure decks especially, for E36); (2) unit: a second Confusion trigger on one entrant is voided after the first swap; (3) unit: an artifact-land entrant takes an opposing land; (4) unit: Utopia Sprawl swapped away still gives our Forest its mana (E37); (5) unit: a swapped Glitterfang returns to its OWNER's hand at end step (with W1-7's S4); (6) key unit: two states differing only in a controller != owner pair are not merged; (7) census of exchange fan width with Chamber + Norin + 4 Confusions (README-C risk) |
| **W3-X end-of-turn X spells and own-instant families** (= SC1 extended) | README-A §Shared cores 2 + README-B SC1 + README-G E6. One family with one Option per X candidate (and per kick/target set): **XBurnOptions** (Comet Storm, Explosion; AfterAttackers / AfterBlockers / EndStep, and a lethal face shot at any window); **SweepOptions** (Starstorm, at AfterAttackers / AfterBlockers / EndStep); end-step **X draw** (Sphinx's Revelation, Stroke of Genius via `DrawXCandidates`; Drown's modal X modes, which needs R4 `window_x_op` lifted for the opponent-target modes); `spell_def` set so the active side may counter. Plus the own-instant families the drafts found missing: end-step TapProliferate (Bastion), cast-dig instants (Impulse), instant put-tutors (Whir, Chord), instant token makers (Sprout Swarm, flash chump blockers), Frantic Search's searched post-draw discard pair, end-step flashback (Mystical Teachings; that is R7's), re-priority after a resolved own option (E52) | the cards in §1d's W3-X row | W3-eot (`OwnActionOptions`, `OwnInstantWindow.inc`); W3-off (BurnOptions family, windows); W3-r45 (`window_x_op`, exchange); W3-modal (ModalOptions); W1-6, W1-9 | 0 own cards / ~12 items | (1) unit per family: offered at the named windows and never at others; (2) unit: an X candidate list equals the goldfish provider's for the same pool; (3) existing-deck move: Stroke of Genius becomes castable draw-go, a play change for its decks (duel A/B); (4) width census on a late Braid pool (the Comet Storm risk: sets x X reach a few hundred variants) |
| **W3-CC duel control-change core** (extends W3-modal's C8) | README-C S3 + README-E core 8 + the Archmage's Charm draft. The real object lives in its CONTROLLER's state; `owner_index` keeps the other side. A quiet `ControlChange` message (no leave event, no ETB); an exchange is ONE atomic pair; `ControlEnter` for a card that enters from its owner's library under the other side's control (Unbinding); departures of a controlled-not-owned permanent route to the OWNER's zone (hand, exile with Norin's marker, graveyard); a token that changes control crosses as the existing Gift; Confusion, Genesis Chamber, Norin, the self-bouncers and the Henge become `CrossSideCard`s; the non-active side's exchange choice through a new `duel::SearchExchangeChoice` (the SearchDevilKillChoice / EdictOrder precedent); Norin's return on the opponent's end step lands BEFORE their turn ends (README-C F7); DuelWire carries owner != controller (renumber `kVersion` after LDF and MODAL) | Confusion in the Ranks, Curse of Unbinding, the Confusion cross-side cards, gift Powerstones/Treasures; existing steals (Archmage's Charm, Kiora III, Nicol Bolas -2, Captivating Vampire, Expropriate) | W3-modal (C8 Steal); W3-ldf (wire v2, kVersion); P27; P26 (Unbinding) | 0 own cards / ~10 items + wire | (1) wire round-trip unit for ControlChange / ControlEnter / owner-return; (2) duel unit: an exchange is atomic across both processes (no half-swap state visible to a window); (3) duel unit: a swapped Glitterfang comes home at our end step; (4) **E44 moves existing duels** (Archmage's Charm steal and the others): paired duel A/B on the small set and the census; (5) the "unsupported: control change" log line must not appear in any census game |
| **W3-ZN opponent zones and defender choices** (extends W3-ldf) | README-D E2 + E6. A public projection of the opponent's graveyard (E43; replace `DuelChannel.cpp:3364`'s `clear()` with a PublicView projection); cross-side messages for: the owner exiles one card of its choice (Relic a), exile all graveyards (Relic b), exile by name over graveyard + hand + library with a hand reveal (Stone Brain, `t_extirpate_by_name`; feeds the Thoughtseize reveal projection), move a card from their graveyard to our battlefield (Portal; also P7 Reanimate). Portal's ETB triple edict through the annihilator defender hook made callable outside combat, creatures only, n = 3, searched by the defender | Relic, The Stone Brain, Portal to Phyrexia; existing Reanimate (P7), Tormod's Crypt, Farewell graveyard mode, Deathrite-style readers (LDF's own follow-up) | W3-ldf (GraveExile, ZoneReadsOf, kVersion); P7; P16 (name apparatus); W1-8 | 0 own cards / ~6 items + projection | (1) duel unit per message; (2) the opponent's choice in each is made in the opponent's process; (3) clairvoyance check: naming candidates come from the opponent's decklist, never its hidden hand (Q-B5-6); (4) existing-deck move: graveyard projection changes Reanimate / Crypt duel play (duel A/B) |

---

## 3. Engine-fix track: E34 onward (existing code that is wrong once these cards exist)

Validation is as in the main plan §4: each fix is its own commit, units fail-without / pass-with, smoke byte-identity for
the decks it must not touch, GT accepted for the decks it moves, and d8 b0 recovery of every slower game. Duel-only moves
get a paired duel A/B. Line numbers are from `wip/ctl-premerge` e869c4072 unless marked. **Verify each claim on the tip
it lands on before implementing** (the E11 lesson).

| ID | Defect | File / function | Why it is wrong | No-greedy? | Existing decks affected | Source | Rides in |
|---|---|---|---|---|---|---|---|
| **E34** | Braid's upkeep mana carries into main 1 | `src/ai/AIEngine.cpp` ~1890 and `src/ai/TurnSolver.cpp` ~93420: the end-of-upkeep clear `if (echo_processed && UpkeepFloatClearEnabled())` | the clear keys on echo processing under the stated premise "nothing else floats mana during upkeep". Braid floats {R} with no echo, so the pool survives into main 1 (CR 500.4: it empties at step end). Fix: a per-step latch `upkeep_mana_floated` in the condition (never keyed: it is false at every cross-phase boundary); clear after the P21 plan | no (correctness, both worlds) | none (no existing card floats upkeep mana) | BoF/braid-of-fire | P21 |
| **E35** | Paradox Haze's extra upkeep skips cumulative upkeep | `src/core/SpellEffects.h` `PerformUpkeepCumulativeGifts` (~39409) runs in the first upkeep step only; `PerformP17UpkeepTriggers` / `PerformP17AdditionalUpkeepSteps` (~40306) omit it | "at the beginning of your upkeep" triggers in every upkeep step (CR 500.8 additional steps). Latent for War-Riders (gift payload), required for Braid + Haze | no | latent: any deck holding both a cumulative-upkeep card and Paradox Haze (none today; Blue Lifegain holds Haze, so check its list) | BoF/braid-of-fire, README-A | P21 |
| **E36** | `CreateTreasureTokens` skips the enter cascade | `src/core/SpellEffects.h` `CreateTreasureTokens` (~43288) pushes tokens straight onto the battlefield; the new `CreatePowerstoneToken` must not copy that | "whenever an artifact enters" watchers (Confusion) never see Treasures or Powerstones. Fix: run the artifact-enter part of the cascade after each push, gated on a per-game artifact-enter-watcher stamp | no | byte-identical by the stamp; Gold Rush / Corsair Captain decks would move only if they held an artifact-enter watcher (they do not) | CF/treasure-vault, README-D E1 | W1-7 (first consumer: Leveler) / W1-8 |
| **E37** | Utopia Sprawl / Wild Growth mana keyed on the Aura's controller | `src/core/SpellEffects.h` `LandAuraBonusOfLandUncached` (:44831), the land-aura producers loop (:44893) and siblings (:44939, :45026, :45263): `a.controller_index != land.controller_index -> continue` | the cards say "its controller adds", meaning the ENCHANTED LAND's controller. Once a Sprawl is swapped away (Confusion's best free trade vs EE), our Forest wrongly loses the mana. Fix: key on host identity, safe for the per-side number spaces | no | byte-identical today (no control change exists); duel once W3-CC lands | CF/confusion-in-the-ranks (F1) | P27 |
| **E38** | the keep-model analyzer merges every goldfish-inert card into one dead bucket | `src/analyzer/EquivalenceDiscovery.cpp` goldfish_inert merge (~167-177) | a goldfish-inert card with a live from-hand ability is not dead: Perplex's transmute tutors the Anvil. Miscalculation and Forsake the Worldly (Unpredictable Cyclone) have live cycling. Fix now: exclude cards with `transmute_cost` (moves nothing). The cycling case changes Cyclone's keep buckets, hence its keep table: **Q-B5-10** | no | transmute: none; cycling: Unpredictable Cyclone (and Counterspells' Miscalculation) keep tables | RCI/perplex, README-F E8 | W1-10 |
| **E39** | Whir's put Anvil imprints nothing | `src/core/SpellEffects.h` ~20139 ("a put ... declines": the imprint pin rides the Anvil's own CAST); `PerformTutorToBattlefield` + its EffectHandler twin pass no `etb_kx` | the Anvil is Whir's only target in RCI, so Whir is useless. Fix: an imprint axis on Whir's variants and an `etb_kx` pass-through to the put permanent's `FireOwnEtbTriggers` | completeness (a line is unfindable; a default "decline" inside the window) | none (no existing put-tutor targets an imprint artifact) | RCI/whir-of-invention, README-G E1 | W1-9 |
| **E40** | the Chord put-tutor branch hard-codes creatures | `src/ai/TurnSolver.cpp` ~47921 `if (!lcard.IsCreature()) continue;` in the `tutor_to_battlefield_single && tutor_mv_max_is_x` branch | the type should come from `tutor_types` (Whir finds artifacts) | no | byte-identical for Chord of Calling / Green Sun's Zenith (they list Creature) | RCI/whir-of-invention, README-G E4 | W1-9 |
| **E41** | same-turn reducer credit misses some Anvils | `src/ai/TurnSolver.cpp` same-turn reducer credit / `pool_total` | an Anvil put by Whir (with a pinned imprint), or cast earlier in the same plan, must count as a reducer for later casts in that plan; otherwise the Sprout loop's precondition never becomes true mid-plan | completeness | audit: any existing deck that casts a reducer then a reduced spell in one plan (Medallion decks) must stay byte-identical | RCI/sprout-swarm, README-G E5 | W1-9 |
| **E42** | "can't be countered" is checked at ~12 raw sites | direct `params.cant_be_countered` reads in `src/ai/duel/OpponentResponses.cpp` (CounterOptions, AnswerOptions, CounterLegal), the W3 ExchangeMenu, `AIEngine`, `TurnSolver`, `DuelDefenderModel` (full list in RCI/veil-of-summer `cpp_changes[3]`) | one missed site leaves a counter that ignores Veil's lock (a silent duel mis-model). Also C3: a counter with an extra effect is not offered against an uncounterable spell, though it still resolves for its extra. Fix: `SpellUncounterableNow(state, def, caster)` + C3 | no | refactor: byte-identical; C3: Counterspells' Dismiss vs an uncounterable spell (none in the small set: expected identical) | RCI/veil-of-summer, README-F C3 | P24 |
| **E43** | the duel does not project the opponent's graveyard | `src/duel/DuelChannel.cpp` ~454 on premerge (`:3364` `opp.graveyard.clear()` on `wip/w3-premerge`); the "PublicView graveyard + a steal message" deferral noted at `SpellEffects.h` ~51079 | every opponent-graveyard clause is a silent no-op in the duel (Relic, Stone Brain, Portal; also Reanimate's either-graveyard, Tormod's Crypt, Farewell). W3-ldf added `GraveExile` and `ZoneReadsOf` but not the projection | no (missing capability) | duel: decks holding Reanimate, Tormod's Crypt, Farewell, graveyard readers (Deathrite) | CF/relic-of-progenitus, CF/portal-to-phyrexia, README-D E2 | W3-ZN |
| **E44** | a nontoken control change cannot cross the duel channel | `src/duel/DuelChannel.cpp` "unsupported: control change" (~786 on premerge; still present on `wip/w3-premerge`) | W3-modal's `MsgKind::Steal` is a one-way lend; an exchange (two atomic flips), a library card entering under the other side (Unbinding) and the owner-return on leaving are all missing | no | duel: Archmage's Charm steal, Kiora III, Nicol Bolas -2, Captivating Vampire, Expropriate | CF/confusion-in-the-ranks (S3), ECC/curse-of-unbinding (WP-C8) | W3-CC |
| **E45** | several enter routes skip the enter cascade | our land drop (`src/core/LandPlay.cpp:245`), the passive opponent's land drop (`ResolvePassiveOpponentLandTurn` / `OpponentLandEnters`), `MaterializeOpponentSpawns` (creature watchers only) | an artifact land (or any land under Lattice) entering must fire "artifact enters" watchers. Fix: run the exchange watcher there, stamp-gated and gated on the land being an artifact | no | byte-identical by the stamp | CF/confusion-in-the-ranks (F2) | P27 |
| **E46** | opponent-half end steps skip the delayed-return sweep | `PerformEndStepDelayedReturns` (Ilharg) is not called in `src/core/GameEngine.cpp` `OpponentEndStepHalf` (:361) / `RunDeferredOpponent*` or in the rollout's opponent lambda in `SimulateEndAndStartNextTurn` (:92724) | a delayed return armed during the opponent's turn never comes back there. The new S4 self-bounce and S5 Norin sweeps must run there too, including for OUR permanents that player 1 controls | no | latent: Ilharg's return is armed on our turn (verify by a grep for other delayed returns) | CF/norin-the-wary, CF/glitterfang (F3) | W1-7 |
| **E47** | transposition / dominance keys ignore controller != owner | `BuildSimKey` and the dominance keys | two states whose departures route to different zones (a stolen card bounces to its owner) get merged; also Norin's armed exile marker and `end_step_serial` while set | soundness | latent today for the existing steals (Kiora III / Archmage's Charm in goldfish have no target) | CF/confusion-in-the-ranks (F5) | P27 |
| **E48** | Muddle the Mixture's transmute reads the printed MV of a split card | `ApplyTransmute` -> `PerformTutor`'s exact-MV filter reads the entry's printed cost | a split card's MV off the stack is the combined MV (Expansion // Explosion = 6, CR 709.4), so a {X}-at-0 read of 4 is wrong for every transmute and exact-MV tutor. Fix: read `ZoneManaValue` | no | inert until the first split card (Commit // Memory's note: no off-stack reader was switched) | BoF/expansion-explosion | W1-6 |
| **E49** | `CastKeysX` may not key custom-template X casts | `src/ai/TurnSolver.cpp` cast keys `#XV` / `#Q` | if a custom-template {X} cast (Starstorm on the Rolling Earthquake branch) does not write `#XV`, two X variants fold into one plan (unsound). **Verify first**; fix if missing | soundness | any existing custom-template X spell (audit) | README-A | W1-6 |
| **E50** | proliferate's beneficial-candidate test refuses Braid's age counters | `src/core/SpellEffects.cpp` `ProliferateCandBeneficial` | an age counter on a cumulative-upkeep card whose payload ADDS mana is always beneficial (paying only adds mana; the deck provider's `DomAxis::AgeCounters` MoreDominates). Without it Bastion never offers the deck's best subset by default. A sound fold, default ON | no | none (no existing proliferate deck has an add-mana age counter) | BoF/karns-bastion (README-B item 3) | W1-6 |
| **E51** | upkeep casts do not open the duel AfterCast window | the `CastUpkeepTutor` path (`m_ai.CastUpkeepTutor` + `ResolveStack`) | a spell cast in our upkeep must open the opponent's AfterCast window like a main-phase cast, or the opponent can never counter it | no | duel: every deck that uses the upkeep tutor window (Enlightened Tutor lists) | README-A | P21 (duel half, after W3-r45) |
| **E52** | every duel own-instant window rejects X spells | `src/ai/duel/OpponentResponses.cpp` `IsInstantBurn` (:79, :92), `IsInstantDraw` (:2553, :2563); `src/ai/duel/OwnInstantWindow.inc` :262, :279 (line numbers on `wip/w3-premerge`) | X instants are never cast off-turn: Comet Storm, Explosion, Starstorm, Sphinx's Revelation, Drown, and the existing Stroke of Genius | completeness | duel: decks holding Stroke of Genius (existing) | README-A, README-B SC1 | W3-X |
| **E53** | Frantic Search's discard pair and re-priority in the end-step window | `CastOwnInstant` (no searched `post_draw_discard` pair; mirror the `put_back_from_hand` branch); the EndStep window driver (VERIFY whether a side may take another option after one resolves) | a fixed discard at the end step is an in-window default pick; no re-priority blocks Frantic -> Rewind chains | **YES** (the discard pick) | duel: existing looters cast at the end step (audit Careful Study / Faithless Looting decks) | RCI/frantic-search | W3-X |
| **E54** | an exact-two destroy is uncastable against a single creature | the S13 own-target prune for typed destroy in `src/ai/DecisionProviders.cpp` | your S13 prune was approved for single-target destroys. For an exact multi-target spec it removes the only legal pairing (one opposing creature + one of ours), so Curtains' Call can never be cast against a lone threat at any budget. Fix (pending **Q-B5-13**): for exact multi-target specs, admit our own creatures as filler when fewer opposing classes than `n_max` exist | completeness | none (no existing exact-2 destroy) | RCI/curtains-call, README-G E8 | W1-9 |
| **E55** | owner routing for an opponent-owned permanent we control is unverified | destroy-all (`ResolveDestroyAll`), SBA death, exile, bounce, tuck; the number-band classifiers at `SpellEffects.h:7917` and `:51102` | `SacrificePermanentAt` already routes to the owner. The other paths, and the classifiers that read the opponent's number band (100000+) as "the opponent's card / a token", must route a stolen card to its OWNER (Supreme Verdict on Unbinding's creatures; Confusion swaps) | no | latent for the existing steals | ECC/curse-of-unbinding, ECC/supreme-verdict | P26 (first consumer), re-checked in P27 |
| **E56** | `DeckTouchesOpponentZones` misses the new opponent-library params | `src/runner/GoldFishRunner.cpp` `DeckTouchesOpponentZones` (~670) and `DuelChannel::ReadsOpponentLibrary` (~157) | the passive opponent is dealt a library only for listed params. Without the new ones, Fool's Wisdom never drains, Unbinding finds nothing, and Drown's mill-X has no target. Also VERIFY whether Thoughtseize/Inquisition already cause the deal (they appear only in the free-turn lock gates, GoldFishRunner.cpp:765/:793) | no | none (new params only) | ECC/curse-of-fools-wisdom, ECC/curse-of-unbinding, BoF/drown-in-dreams (SC6) | P26 / W1-6 |
| **E57** | `OffersDiscardSelfTarget`'s premise is false | `src/ai/DecisionProviders.cpp` `OffersDiscardSelfTarget` (false for every list, "no card profits from its own discard") | Thoughtseize on ourselves pitching Curse of Fool's Wisdom to madness casts the 6-drop for B + 3B. Fix: offer the self target when the caster's hand (after the cast) holds a card with a madness cost. It ADDS lines (completeness), so it is not a prune question | completeness | none (no existing list with discard + madness permanents; Madness has no Thoughtseize) | ECC/curse-of-fools-wisdom | P26 |

**Verify-only items** (not defects until shown; each draft names a test):
* Siren Stormtamer's duel menu counts a player-targeting Aura spell as "targets you" (Merfolk vs ECC; P26).
* If our real-side `opponent_turn` runs a projected `EndOfTurnDraw`, Fool's Wisdom must skip it, or it double-counts
  (P26).
* An own-turn bounce crosses the duel channel (main-phase Rift; P23).
* Bounced attackers leave combat after an AfterAttackers response (Evacuation; P23).
* Hybrid {U/R} pays out of a floating {R} pool (Expansion with Braid mana; W1-6).
* Norin's delayed re-entry runs through the enter cascade (the Henge draw, Confusion; W1-7).
* CtrKind::Hard reads `params.draw` in CounterOptions, AnswerOptions and the W3 ExchangeMenu (Exclude; W0).
* A tutor shuffle clears known-top positions: Mystical Teachings resolving after Enlightened Tutor loses the Anvil on top
  (correct by the rules; W1-9 test only).
* The Pithing Needle hand-ability check stops Reinforced Ronin's channel (W1-7).
* Ratchet Bomb's end-step-only tick claim (existing; Appendix C) also covers the Confusion sideboard's Bomb.

**Done or not needed:** README-G E10 (the mtg-rules undaunted text) is fixed (d162c352c). README-D E8 (Karn +1 on our own
MV-0 artifact land) is a sound provider fold ("+1 with no target" strictly dominates), not an engine defect.

---

## 4. Separability and proposed order of work

### 4a. Which decks are separable

* **No batch-5 deck is W1-only.** Each needs at least one new W2 package for goldfish completeness. The main plan's
  "first fully separable deck" status (Pinger, Wizards) has no batch-5 counterpart.
* **Esper Curse Control is the closest.** It is 2 W0 cards plus ONE new package (P26), which builds entirely on written
  packages (P14, P17, P18, P20). Its goldfish clock (Misfortunes puts + EPU) is complete after P26. Only Curse of
  Unbinding's duel steal waits for W3.
* **Braid of Fire** needs W1-6 (self-contained, large) plus P21. P21 is the riskiest package in the batch: it is
  UpkeepTail ordering, the BoundaryFan and P17's per-step ordinals. P23 is small. Until P21 the deck is "a pile of X spells
  cast off lands", so measuring it earlier says nothing.
* **Reduce Cost Instants** needs the most: W1-6 (Revelation), W1-9, W1-10, then four packages (P22, P23, P24, P25). For
  goldfish only, W1-9 + P22 are what the kill needs (the Anvil + Sprout loop, the untap instants). P23/P24/P25 are cards
  that are dead or near-dead in goldfish (Rift, Veil, Denial's draws aside). It is a duel-first deck.
* **Confusion** is goldfish-buildable (W1-7, W1-8, P27). But its engine is duel-only, and **until W3-CC lands nothing it
  does in the duel works**. Every exchange is logged "unsupported", and a swapped Glitterfang never comes home. Treat W3-CC
  as a prerequisite for putting this deck in any duel run (README-C).

### 4b. Proposed order (given that P1-P20 and W1-1..W1-5 are written, and W3 is merged but unbuilt)

1. **Now, inference only (no box needed):**
   * the cast-order and discard drafts for the 4 decks (the checkpoint's next step). Braid's are already drafted in
     README-A, so they become Q-B5-7 / Q-B5-9; Confusion, ECC and RCI are owed;
   * a Scryfall check of the 46 drafts (`scryfall_check.py`, as for batches 1-4; agents B and D note a rate limit late in
     their runs);
   * `draft-index.json` refreshed with the batch-5 rows.
2. **W0-5 data (8 cards)** onto the premerge tip, once the premerge compile successor has a validated build
   (`premerge-compile-handoff-2.md`). It needs no build.
3. **Write-ahead, all off `wip/ctl-premerge` in parallel, uncompiled**, one agent per branch (the batch-1..4 pattern):
   W1-6, W1-7, W1-8, W1-9 + W1-10 (one agent), P26, P22, P24, P25, P23, P27, P21. Suggested priority, if agents are
   limited:
   * (a) **P26 and W1-6** first: the cheapest route to a goldfish-complete deck (ECC), and the biggest self-contained batch;
   * (b) **W1-9 + W1-10 + P22**: RCI's goldfish kill;
   * (c) **P21**, with a byte-identical `UpkeepTutorOptions` refactor as its first commit;
   * (d) **W1-7, W1-8, P27**;
   * (e) **P23, P24, P25**.
4. **Integration**, serially in the premerge worktree (incremental builds; 10-job bursts under the box locks, as in the
   checkpoint): W0-5 -> W1-6 -> W1-9/10 -> P26 -> P22 -> P21 -> W1-7 -> W1-8 -> P27 -> P23 -> P24 -> P25. Each engine-fix
   commit (E34-E57) rides with its package as a SEPARATE commit, validated as a play change.
5. **Per-deck readiness, goldfish:**
   * ECC after P26;
   * BoF after W1-6 + P21 + P23;
   * RCI after P22..P25;
   * Confusion after P27.

   For each, the analyze-deck route from Stage 3. The suite gate (3x Hinata) comes before any keep table for a
   goldfish-enabled deck. BoF must price its upkeep frames before the gate measurement (README-A cost risk). RCI's 20-60
   Saproling boards are a cost risk too (`RCI/sprout-swarm`).
6. **W3 packages**, after `wip/w3-premerge` compiles and validates. Write-ahead for W3-X, W3-CC and W3-ZN can start now off
   `wip/w3-premerge` (text-level, like the other W3 branches). Integration order: W3-CC first (it unblocks Confusion's duel
   at all, and Unbinding), then W3-X (most of BoF's and RCI's duel value), then W3-ZN.
7. **Duel validation** for all four decks: duels vs the small set in both seats, the duel Claude-play sweep (fanned out as
   the repo rule says), and USER references. Confusion and RCI are duel-first; their regression route is X-3's census tier
   if you adopt it.

---

## 5. USER questions for batch 5 (deduplicated against `control-decks-user-questions.md`; defaults taken; nothing waits)

Each item below either extends an existing question (cited) or is new. By the 2026-11-21 rule, these are NOT questions:
items still being researched, measured or built; items a rule already settles (listed after the questions); and proposed
lossy prunes that have no data yet (listed at the end).

### Extensions of existing questions (one answer covers both)

**Q-B5-1. Duel-only status for the batch-5 decks (extends X-2).**
* **Confusion** (README-C CF-C1): goldfish removes the deck's engine. The four Confusions are dead except on the Lattice
  and artifact-land lines, and Karn's static and Lattice's lock face nothing. Per-deck artifacts fitted to goldfish (the
  keep table, value leaf, cast order, discard buckets) would learn to throw back Confusion hands. **Default taken:
  duel-only** for evaluation (`decks/Confusion/Confusion.modes.json` `{"goldfish": false}`, the EE precedent). The
  goldfish path is still built correctly and serves as a play-correctness smoke.
* **Reduce Cost Instants**: the counters, Exclude, Evacuation, Curtains' Call and Veil are dead in goldfish, but the
  2-Anvil Sprout loop is a real goldfish kill. **Default:** goldfish-enabled until a probe shows whether its goldfish games
  mean anything (the X-2 treatment of RLD/Isochron).
* **Braid of Fire and ECC**: both have real goldfish kills (upkeep X burn; the curse clock). **Default:** goldfish-enabled.
* **Recommendation:** Confusion duel-only now. RCI after a probe.

**Q-B5-2. The side zone as a wish toolbox: Confusion (Karn -2) and RCI (Cunning Wish). Same shape as AD-1.**
* Confusion: all 13 side cards are artifacts, and they repeat main-deck cards (2 Lattice, Genesis Chamber). Premerge's
  `KarnWishPins` already treats the zone as the pool (README-D §1).
* RCI: all 15 side cards are instants (Cunning Wish's range). It holds the second Sprout Swarm, Nexus of Fate, Exclude,
  Snap, Evacuation and Frantic Search.
* **Default taken: (a) the toolbox**, each card a singleton reachable in every game, as for AD-1 and Living Wish. Under
  (b), 7 Confusion cards and every RCI side card never play.
* **Recommendation:** one answer to AD-1 covers all three decks.

**Q-B5-3. P21's admission: the own-upkeep instant window with no floating mana (new, but under the 12-22 prune rule;
README-A Q1).**
* The draft gates the window on floating upkeep mana (Braid) or a payable tutor-to-top instant. Without floating mana, an
  upkeep cast spends the same lands as a main-phase cast with less information. That makes it usually worse, but NOT
  provably dominated, and the loss is non-clairvoyant: an upkeep Impulse sees cards 1-4, a main-phase Impulse sees cards
  2-5. So a hard gate removes findable lines, which needs your agreement plus data.
* Ungated, every instant deck in the repo gets an extra upkeep frame every turn, a play change for every suite deck with
  instants.
* **Options:**
  * (a) the hard gate (lossy; data + your agreement);
  * (b) waves: the gated frames in wave 1, every other upkeep instant frame in wave 2, priced through
    `ChargeDecisionUnits` (inert at unlimited budget, so it satisfies the completeness rule), adopted as a play change with
    held-out A/Bs on the instant decks;
  * (c) (b) now, then measure whether wave 2 ever wins at d8 b0. If it never does, (a) becomes a data-backed prune for
    you to rule on.
* **Default taken for the write-ahead: (c).** Build the gate predicate as the wave-1 admission plus the wave-2 price, so
  either answer is a deletion, not a rewrite.

**Q-B5-4. Cursing ourselves in ECC (extends HUM-3).** P14 offers both players for every Curse, opponent first.
* For all five new curses, a self-curse is never good in this list. Thirst and Cruel Reality cost us life, Surveillance
  gives the opponent cards, Fool's Wisdom drains us, and Unbinding mills our creatureless library.
* **Default:** no prune (as P14 is built).
* **Recommendation:** the same answer as HUM-3. If you agree to HUM-3's prune (or class it as an "opponent never worse"
  fold), extend it to ECC's curses, and to Curse of Misfortunes / Overwhelming Splendor in this list.

**Q-B5-5. Main 1 vs main 2 for Braid of Fire (USER-owned; relates to X-1; README-A Q3).** The deck has no creatures and
nothing combat-dependent, so main 1 and main 2 are identical in goldfish.
* **Default:** every cast in main 1, a deck-level fold. Holding mana for the opponent's turn is hold-vs-deploy (R-4),
  which this does not change.
* For RCI, which runs convoke, `DeckUsesSecondMain` is auto-true. Its main-2 placement comes with its cast-order draft
  (owed).

### New questions

**Q-B5-6. The Stone Brain: what may it name in the duel? (README-D CF-SB-2).** The rules let a player name any card. The
AI must not read the opponent's hidden hand or library.
* **Default taken:** every name in the opponent's known decklist (OpponentProfile, the source the Pithing Needle draft
  uses), provider-ordered by threat, never dropped.
* **Alternative:** only names already seen in public zones this game. That is more conservative and much weaker.
* Your 12-11 ruling ("no hand reads; duels are non-clairvoyant about each side's own library") permits decklist knowledge.
  This asks whether naming from the decklist is fine.
* **ANSWERED (USER 2026-12-26):** "Yes, it is allowed to use both the decklist and cards it has seen due to reveals, cards
  returned to hand or library etc." -> menu = decklist names; known-location cards (revealed hand, bounced, put into
  library) may order the menu (still never reading unknown hidden cards).

**Q-B5-7. Braid of Fire cast order (USER-owned; full list, one card per position; README-A Q2).** It applies to
main-phase plans AND to the canonical order of the P21 upkeep plan. Expansion is a rider on the spell it copies, so it has
no position.
* **Order:**
  1. Braid of Fire
  2. Paradox Haze
  3. Semblance Anvil
  4. Muddle the Mixture (transmute)
  5. Enlightened Tutor
  6. Impulse
  7. Sphinx's Revelation
  8. Drown in Dreams
  9. Explosion
  10. Lightning Bolt
  11. Comet Storm
  12. Cyclonic Rift
  13. Starstorm
* **Beyond-horizon upkeep playout order** (the provider default):
  1. Explosion at the face
  2. Comet Storm at the face
  3. Sphinx's Revelation
  4. Impulse
  5. Starstorm cycling
  6. Karn's Bastion
  7. otherwise hold
* **Rationale:**
  * engine permanents first (Braid starts counting next upkeep, Haze doubles it, Anvil discounts the instants);
  * tutors and digs next;
  * draw before burn, with X burn last so its X takes what is left;
  * removal last (no attackers to clear).
* **Default:** this draft until you amend it. Unmeasured.

**Q-B5-8. Curse of Misfortunes put order in ECC (ORDER only; the put itself stays searched; README-E Q3).**
* **Order:**
  1. Cruel Reality
  2. Curse of Thirst
  3. Curse of Unbinding
  4. Curse of Fool's Wisdom
  5. Overwhelming Splendor
  6. Curse of Surveillance
* **Reason:** the biggest clock first, and Thirst early because every later put raises its damage.
* **Default:** this order (the beyond-horizon pick and the human's suggested pick).

**Q-B5-9. Braid of Fire discard buckets (USER-owned; README-A Q4).** Best kept first:
1. lands while under 6 on the battlefield
2. Braid of Fire (first copy)
3. Paradox Haze
4. Explosion
5. Comet Storm
6. Lightning Bolt
7. Sphinx's Revelation
8. Impulse
9. Enlightened Tutor
10. Semblance Anvil
11. Starstorm (a cycler)
12. Muddle the Mixture
13. Drown in Dreams
14. Cyclonic Rift (dead in goldfish)
15. extra Braids
16. extra lands

In the duel, Starstorm and Rift move up against creature decks. **Default:** this draft. (The RCI, Confusion and ECC bucket
drafts are owed; they come with their cast-order drafts.)

**Q-B5-10. The keep-model dead bucket for goldfish-inert cards with live cycling (E38; README-F Q4).** EquivalenceDiscovery
merges every goldfish-inert card into one dead bucket, including Miscalculation and Forsake the Worldly (Unpredictable
Cyclone), whose cycling is live.
* Fixing it changes Cyclone's keep buckets, hence its keep table (a USER-owned mulligan artifact).
* **Default:** fix only the transmute case now (Perplex; it moves nothing). Leave the cycling case for you.
* **Recommendation:** fix it at Cyclone's next keep-table regeneration, not as a standalone change.

**Q-B5-11. Which lands an untap-on-resolve effect untaps (P22; README-F Q1; drafts F and G disagree).** This covers Rewind,
Unwind, Snap and Frantic Search, plus Cloud of Faeries and Peregrine Drake.
* Engine play uses `EtbUntapLands`' yield order (highest per-tap yield first), treated as the mana-payment exemption.
* In RCI the lands differ in colour (karoos UB and GU, Raffine's Tower WUB, Spara's HQ GWU, shocks), so with three or more
  tapped lands the pick decides whether W (Revelation), B (Perplex, Curtains' Call) or G (Sprout Swarm) is available
  afterwards.
* **(i) Does your mana-payment exemption extend to this choice?** The alternative is searching the untap set by land
  identity class. **Default:** yes, exemption (today's behaviour for Cloud and Drake).
* **(ii) The human chooser:** build it (one click per tapped land, plus "done"; the yield-order pick as each default), or
  keep the disclosed gap. **Default:** build it. That closes a disclosed viewer gap and changes no engine play.

**Q-B5-12. RCI deck facts (only you know; README-G Q4).**
* Is the intended kill two Semblance Anvils imprinting instants plus buyback Sprout Swarm (unbounded Saprolings, ideally at
  the opponent's end step or in our main 2), with Nexus of Fate re-found by the Teachings for extra turns?
* **Default:** yes. Build the loop driver (W1-9, S-LOOP) and the Whir put-imprint (E39) first.
* Is there any imprint preference beyond "a goldfish-dead instant first"? **Default:** the search decides. The provider
  ORDER is goldfish-dead counters first, then Sprout Swarm, Nexus and the Teachings last.

**Q-B5-13. Curtains' Call against a single opposing creature (E54; README-G Q3).** Your S13 own-target prune (approved for
single-target destroys) makes an exact-two destroy uncastable against one threat at every budget.
* **Default taken:** for EXACT multi-target specs only, admit our own creatures as filler when fewer than 2 opposing
  classes exist. Which own creature is still searched, ordered cheapest first (a Saproling). This ADDS lines, and S13 is
  unchanged for single-target destroys.
* Confirm that this reading of S13 is what you intended.

**Q-B5-14. Perplex in goldfish: goldfish_inert or a self-target rider? (README-F Q3).** The draft follows the Memory Lapse
/ Miscalculation precedent (`goldfish_inert`). Unlike them, Perplex's self-target line is not empty: we discard our own
hand to fuel Dig Through Time's delve. That is weak, but not provably dominated, so `goldfish_inert` would remove a
non-clairvoyant line (the 12-22 rule).
* **Default taken:** offer it, as the existing goldfish self-target counter rider, choosing discard or not. This is the
  CS-4 shape, whose recommendation was also to offer.
* **Alternative:** `goldfish_inert`, which needs your agreement.

**Q-B5-15. Drown in Dreams in BoF: a finisher or card draw? (only you know; README-B Q2).** One copy.
* Is it meant as a deck-out finisher (mill 2X / draw-X at the opponent), or as an instant Stroke for ourselves?
* This only changes its cast-order and discard placement. Both modes and both targets are searched either way.
* **Default:** placed next to Sphinx's Revelation, as a draw spell.

**Q-B5-16. The passive goldfish opponent as a Confusion chooser (README-C CF-C2; matters only if Confusion keeps goldfish,
Q-B5-1).** On the Lattice line, the passive opponent's land drop is an artifact entrant, and the swap is mandatory.
* **Default taken:** adversarial. It takes the permanent our provider values most (deterministic, so executor and rollout
  agree).
* **Alternative:** benign (our lowest-value permanent).
* The passive opponent's Ancient Den / Tree of Tales (2 of the 50 pool lists) trigger the same case.

### Settled by a rule or a precedent (information, not questions)

* **Unbinding's duel half is built, not shipped partial** (README-E Q5). A partial is a known bug, and C8 is shared with
  three existing steals, so it goes into W3-CC.
* **Self-Thoughtseize for madness Fool's Wisdom** (README-E Q2) ADDS lines, so it is a completeness fix (E57), not a prune
  question. Inquisition's self target stays off (it cannot take an MV-6 card).
* **Goldfish "cast at the opponent's end step" collapses to our main 2 as a disclosed PARTIAL** (README-G Q2). This
  follows your Chord of Calling ruling of 2026-10-04. The only difference is cleanup timing for cards drawn at the end
  step. The duel gets the real windows (W3-X).
* **Perplex against an empty hand** (README-F Q5) is a rules fact: check it against the Scryfall rulings cache, not you.
  The default "may discard an empty hand and keep the spell" means Perplex is never cast against an empty hand.
* **Sound folds, ON:**
  * Braid's pay never prompted (paying only adds mana);
  * Comet Storm K = 0 in 1-head goldfish (K = 1 in 2HG);
  * Impulse's bottom order = look order;
  * "up to N lands" untapped in full, and never an opponent's land;
  * no overloaded or single-target Rift without an opposing nonland permanent;
  * no Bastion activation without a counter anywhere;
  * the EPU canonical order;
  * the end-step order (self-bounces before delayed returns within one controller);
  * Perplex never against an empty hand;
  * exchange identity folds;
  * Karn +1 never on our own MV-0 artifact land;
  * X = 0 of a draw/mill spell with no cast-count reader;
  * the Sprout loop's maximal iteration count (each free iteration only adds a 1/1). Its cap is a representation bound
    sized above lethal plus blockers.
* **Caps become prices** (the completeness rule): the P21 upkeep frame width; any Comet Storm set x X cap (identity classes
  first, price after).
* **Lattice main-deck with Confusion** (README-C): the search prices casting Lattice while Confusion is out. No prune is
  proposed.

### Proposed prunes: not questions until data exists

Each is default OFF and needs a held-out A/B plus a d8 b0 / DPE check before it is put to you:
* Drown in Dreams self-mill (README-B Q1);
* Curse of Surveillance "decline" offered only near decking or under a draw-punisher (README-E Q1);
* Arcane Denial "always draw the maximum unless the library holds 2 or fewer" (README-F Q2);
* P21 hard gate (Q-B5-3 (a));
* The Stone Brain dead in goldfish (claimed a goldfish-only dominance; verify the claim, and keep it out of the duel);
* the counter self-target riders of Rewind / Unwind / Arcane Denial in goldfish (README-F: no restriction until a census
  shows the width cost).

### Status, not questions

* Cast-order drafts owed for Confusion, ECC and RCI, and discard-bucket drafts owed for those three (the next inference
  step).
* The Scryfall check of the 46 drafts is owed.
* Re-verify Fleeting Effigy / Glitterfang / Norin power from `cards.json` once they are added. Agent D could not
  re-fetch them, and this changes only the Henge's typical cost estimate.
