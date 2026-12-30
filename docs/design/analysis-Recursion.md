# Analysis ledger: Recursion

Deck: `decks/Recursion/Recursion.cod` (USER, 2026-12-24; the primary checkout's copy stays untracked, this worktree
carries a copy). Worktree `.claude/worktrees/recursion`, branch `recursion-analysis` (LOCAL), off
origin/phase-1-2-deck-analyzer a995b08f1; REBASED 2026-12-25 onto `laststand-analysis` 3ca0e0dda (needs its
discard-set machinery: DiscardSetCandidates / ResolveDiscardSetFromHand / DiscardSetPick). Last Stand must land first. USER asked for "most of the inference" in the 7 hours from ~00:45 UTC
2026-12-25.

## Stage 1 -- coverage (2026-12-25)

No sideboard. Missing (12): Squee, Goblin Nabob; Krovikan Horror; Master of Death; Buried Alive; Cathartic Reunion;
Fateful Showdown; Firestorm; Conflagrate; Collective Defiance; Cavalier of Flame; Ivory Tower; Dragonskull Summit.

Present and `full`: Faithless Looting, Reliquary Tower, Rakdos Carnarium, Sol Ring, Blood Crypt, Steam Vents,
Mountain, Bloodstained Mire, Arid Mesa (fetch hold modelled; fetch-hold review owed per Stage 1
`fetch_hold_review.required`).

Note: the Last Stand branch (`laststand-analysis`, LOCAL, not landed) carries `MTG_DISCARD_SET_FOLD` (unordered
discard for every simultaneous draw-then-discard, e.g. Faithless Looting). This branch is off origin and does not
have it; whichever lands second rebases onto the other.

## Stage 2 -- research fan-out (started 2026-12-25)

Drafts land in `logs/recursion/drafts/<group>.md`:

| Group | Cards | Status |
|---|---|---|
| A recursion creatures | Squee, Goblin Nabob; Krovikan Horror; Master of Death | DRAFTED |
| B discard-X / hand-size burn | Firestorm, Conflagrate, Fateful Showdown | DRAFTED |
| C draw/discard + tutor | Cathartic Reunion, Buried Alive, Collective Defiance, Cavalier of Flame | DRAFTED |
| D lands + deck plan | Ivory Tower, Dragonskull Summit; re-verify Faithless Looting, Reliquary Tower, Rakdos Carnarium; goldfish win plan, discard decisions, second main | DRAFTED |

Integration is serial (one integrator), after the drafts.

### Stage 2 drafts -- headline findings (2026-12-25)

- Graveyard ORDER is a real decision (Krovikan Horror: "a creature card directly above it"). Every state key treats
  the graveyard as a multiset; simultaneous graveyard events take code-loop order. Needs: a graveyard-order reader
  bit + ordered key fold (state key, dominance key `ai/Dominance.h`, mana oracle), every simultaneous graveyard event
  wrapped as one batch with a chosen order, a `gy_order` viewer decision. Last Stand's `MTG_DISCARD_SET_FOLD`
  (unordered) must stand down for decks with a graveyard-order reader.
- Sacrifices run after a plan's spells, so "sac Horror, then Looting a Squee onto it" is unexpressible. Default fix: a
  mid-turn re-solve when a Horror becomes the uncovered top graveyard card (the alternative, sacrifices in the cast
  order, is a USER-owned cast-order decision).
- Discard-X (Firestorm: X = cards discarded; Conflagrate flashback {R}{R} + discard X) and discard-N costs (Cathartic
  Reunion) need one shared cast-time discard axis on the Last Stand discard-set machinery, with its own pin.
- "Discard Conflagrate/Squee as a cost, then use it from the graveyard the same main" is unfindable today (no re-solve
  when a card lands in the graveyard) -- fix via the same-main flashback pending-candidate pattern.
- Collective Defiance: escalate is {1} (not a discard). Cavalier of Flame: Celes's ETB rummage is an in-window engine
  heuristic (SpellEffects.h ~17941) -> delete and search it (moves Melira Pod's play; GT accept). New
  `dies_trigger_damage_per_gy_land`; ~11 `dies_trigger_damage > 0` readers must accept it.
- Ivory Tower is a {1} artifact (upkeep gain max(0, hand-4)), after the Squee/Master upkeep returns. Self-damage /
  life payments must arm `own_death_live` so the search cannot self-target Firestorm for free.
- Second main needed (attack, then sac the attacker to Krovikan; Cavalier haste). Not detected today.
- Routing: today AntiLifegainProvider (fetches) or GoblinsProvider (sac outlet); needs its own RecursionProvider.
- Fetch hold earns nothing (no landfall); keep the default no-hold.
- Kill estimate T5 median (T4-T7). Cost risk vs 0.65x Hinata: HIGH (big hands widen every enumeration).

### Integration plan (serial)

- I1: graveyard-order foundation + re-solve + `gy_order` decision + DISCARD_SET_FOLD stand-down; Squee, Master of
  Death, Krovikan Horror; Ivory Tower, Dragonskull Summit; RecursionProvider + routing; second-main detection.
- I2: shared cast-time discard axis; Cathartic Reunion, Firestorm, Conflagrate flashback, Fateful Showdown, Buried
  Alive, Collective Defiance, Cavalier of Flame (incl. the Celes rummage deletion).
- Then 2d review, cost/field audits, Stage 3 coverage, 4a routing check.

## I1 integration (2026-12-25, integrators I1 + I1b)

| Commit | What |
|---|---|
| 85732b026 | Graveyard-order foundation: `GyR_GraveyardOrder` reader bit + `deck_reads_gy_order`; ordered suffix key folds (sim key, dominance, mana oracle); DISCARD_SET_FOLD / flashback-copy fold stand-downs; put-back discards land in SELECTED order; `GyShuffleBatch` arrangement hook (human `gy_order`, provider canonical at cleanup only); `gy_order` viewer decision; cards.json for Squee, Krovikan Horror, Master of Death, Ivory Tower, Dragonskull Summit |
| f72b3c743 | Unparsed `Surveil` keyword dropped from Master; the order-dominance unit model gates later creature arrivals (the canonical order is NOT dominant only when no creature arrival follows) |
| 7e54ce783 | Engine behaviour: Squee / Master upkeep returns (both worlds); Krovikan end-step return at OUR and the OPPONENT's end step (both worlds); Ivory Tower after the returns; the RECURSION RETURN AXIS (Master's pay-1-life and the Horror's our-end-step may, searched through spare bits of the Emeria next-upkeep pin); Krovikan victim fan (per distinct victim incl. itself) + own-creature lethal ping target (`KP<n>`); Master's creature-ETB surveil with searched disposition twins; `own_death_live` armed by Master's life cost; second main for the Horror + outlet pair; unit tests |

| 00e5ace76 | `RecursionProvider` (Generic behaviour, Certificate NotAssessed) routed at the TOP of DetectDecisionProvider on `endstep_return_self_gy_if_creature_above` / `upkeep_return_self_gy_to_hand` (beats `goblin` and `anti`); routing unit test |

Verification (I1b):
- Unit: `test_recursion_gy_order.cpp` (7 cases) + `test_recursion_returns.cpp` (9 cases): 16/16, 1459 assertions (quicktest).
- Byte-identity, one pooled `--batch` per binary, 2 threads, `MTG_PGO=0 MTG_RSS_CAP_GB=12`, 10 games each of Gods
  (Faithless Looting flashback), Spirits (Lingering Souls flashback), Goblins (Siege-Gang sac outlet) at d5 b20 (seed
  7001): base 4c0c0aee3 vs 85732b026+f72b3c743 AND vs 7e54ce783 -- identical digests, units and per-game logs
  (goblins 3.4000 / 43444b2c69a70ce8, spirits 4.4000 / 6f920b845afb93fb, gods 5.4000 / 7168d76f60acb2bd). The provider
  commit routes only on params no other card carries.
- Sanity (Recursion, 6 games d3 b10, 2 threads, cap 4 GB, seed 9101, BEFORE I2's spells exist): no crash; 1 win (T8),
  5 no-win within the turn cap (expected: Showdown, Conflagrate, Firestorm, Defiance, Reunion, Buried Alive and
  Cavalier are unimplemented); 4 slow games (33-112 s, 0.3-0.95M units). The T8 game shows Master's surveil binning,
  Master/Squee/Horror returns, Ivory Tower gains and Krovikan pings.

Remaining I1 scope (owed, see `logs/recursion/i1b-handoff.md`): the mid-turn re-solve when a Horror becomes the
uncovered top card; the surveil bin-ORDER axis; the return axis at breakpoint continuations; axis / re-solve /
put-back-order / CR 608.2n unit tests.

USER questions (defaults taken, nothing blocked):
1. Cleanup discard's graveyard ORDER = the provider's canonical arrangement (default) -- OK, or search it?
2. Krovikan's our-end-step may is SEARCHED (pin bit 14) when the return would force a cleanup discard (default
   decline); costs up to x2 base plans at roots with a Horror in reach and no Reliquary Tower. OK on cost?
3. Master's pay-1-life is SEARCHED (pin bits 12-13; default pay while alive); up to x4 base plans with two Masters in
   reach. OK on cost, or a sound life bound first?
4. INFO: Goblins has the same attack-then-sacrifice second-main gap; left alone (GT).
5. INFO: Krovikan's human target prompt is asked only in graveyard-order decks (Siege-Gang's viewer unchanged).

Decisions taken (defaults; see USER questions):
- Squee's may: always returned (dominant, draft A s1). Horror at the opponent's end step: always accepted (draft A 4.6).
- Horror at OUR end step: accepted when the return forces no cleanup discard (identity with accepting at the
  opponent's end step); otherwise default decline, and the searched pin bit accepts now.
- Master's may: default pay iff life > cost; the searched pin bit declines (per copy, 2 ordinals; a 3rd copy takes the
  default). Searched in every non-continuation root where a Master is in graveyard / hand / battlefield.
- Krovikan victims: one per distinct (name, token-ness, ready-to-attack); ping targets: the opponent or an own
  creature the ping kills. Non-lethal own targets and our own face are folded as weakly dominated (sound for this list).

## I2 integration (2026-12-25, integrator I2)

| Card | What was built | Tests | Deviations |
|---|---|---|---|
| (shared) | `src/core/CastDiscard.h`: the CAST-TIME DISCARD AXIS. A cast that discards as a cost carries an ordered NAME package (bottom first) in `Action::pitch_name` (already a cast rider: recorded, replayed, folded into every signature). CollectActions fans the count X (when X is free) x name multisets (provider-ordered by `PutBackRanking`) x class-distinct graveyard ARRANGEMENTS, the latter only when `deck_reads_gy_order` and `gyorder::BatchOrderObservable` say the order can matter. The copy-cap / hand-pin-stale / gy-copy surplus checks count package names. The rollout keeps one unpinned cast per X (candidate 0 at apply = playout policy beyond the horizon); human play is unpinned (discard chooser card by card, `gy_order` panel for the batch). Payment discards inside one `GyShuffleBatch` with madness; the spell lands on top (CR 608.2n). | `test_recursion_cast_discard.cpp` (packages with/without an order reader) | No lossy prune (USER-owned keep buckets NOT applied). |
| Cathartic Reunion | `spell_discard_cost: 2`; uncastable with fewer than 2 other cards; pairs x arrangements | pairs, rollout == executor, gy order with Reunion on top, 1-other-card uncastable | -- |
| Firestorm | `cast_discard_x`; X searched 0..hand; target SETS pinned as `@xt/..` in `tutor_target` (face / head2 / self / creatures, by identity class, face-swap dominance, self only while X < life, own-creature-only sets); arms `own_death_live`; lethal collapse (once face damage >= life, one variant, no larger X) | X 0..2, targets, life totals, own-creature set, lethal collapse | X = 0 kept (a legal "discard nothing" cast that can still kill a 1-toughness creature) |
| Conflagrate | flashback `{R}{R}` + discard X (`flashback_discard_x`), no X mana; graveyard variants grouped per graveyard COPY (`cast_card_number`, `PlanGroupKey` -11000000 base) so the copy prefix fold stands down; a pending flashback is emitted for a hand Conflagrate when another cast-discard source exists, and the gy-cast dependency order credits package discards, so "discard it, then flash it back" in one main is findable. Hand cast `{X}{X}{R}` unchanged. | flashback X 0..3, exiled, no X mana; Firestorm-discards-Conflagrate then flashback in one plan | Divided damage = all to the opponent's face (D-1, CLOSED by the USER 2026-12-28: face) |
| Fateful Showdown | damage = hand size (counted on resolution, the spell is on the stack); discard hand then draw that many (`ResolveDiscardHandDrawThatMany`, one batch); `ParamKeyedDrawClass` (draw breakpoint + deferred acquisition re-solve, like Soulfire) | 3 damage, hand 3, graveyard 4 | The whole-hand discard ORDER is the code order inside the batch -- NOT searched yet (owed) |
| Routing | `RecursionProvider` also on >= 2 of the burn signatures (`cast_discard_x` / `flashback_discard_x` / `damage_equals_hand_size`) | routing test (I1b) | one signature alone does not route (a single Firestorm in a burn deck keeps its provider) |
| Buried Alive | `search_creatures_to_graveyard: 3` (a custom route, NOT the `tutor_to_top` path: none of its ~75 readers sees it). The cast pins an ordered package in `tutor_target` (`castdiscard::EntombPackages`: name multisets of 0-3 library creatures, larger first -- an order only, the fail-to-find stays -- times `ObservableArrangements` with Buried Alive on top). One `GyShuffleBatch` with graveyard-entry triggers, then the shuffle (always). Rollout / human play: one unpinned cast (candidate 0 / the viewer's multi-pick + `gy_order`). Signature `#BA`. | 11 packages without a reader, 19 with; every package resolves in the pinned order with the spell on top; rollout == executor | -- |
| Collective Defiance / Cavalier of Flame (+ Celes deletion) | NOT built in I2 -- see `logs/recursion/i2-handoff.md` | -- | -- |

Sound folds added (default ON, no flag -- identity folds):
- `gyorder::ObservableKey` (GraveyardOrder.h): the graveyard splits at SEPARATORS (nontoken noncreature cards that can
  never leave) into independent segments; only the ordered classes from each segment's lowest reader to its end, plus
  open/sealed, can ever matter. Arrangements of a batch fold to one per key. A 7-other-card Firestorm fan went from
  3750 to 368 packages (128 name multisets).
- Firestorm: identity target classes, face-swap dominance, self only while X < life, lethal collapse.
- Plan-signature keys `#FS` / `#CD` / `#BA`: without them the name-only dedup kept the first variant per cast (found by
  the unit tests: Firestorm's own-creature set and Conflagrate's X 0..2 were unfindable).

Commits (I2): aad04d54d (axis + Reunion / Firestorm / Conflagrate / Showdown), 0adb53866 (routing), 96386c1f2 (tests),
e211f45f1 (Buried Alive + the shared `ObservableArrangements`).

Verification (I2):
- Unit (quicktest: `test_recursion_cast_discard.cpp` + `test_recursion_returns.cpp` + `test_recursion_gy_order.cpp`):
  23/23 cases, 2227 assertions.
- Byte-identity, one pooled `--batch` per binary, 2 threads each, `MTG_PGO=0 MTG_RSS_CAP_GB=12`, 8 games each at budget
  20 (seed 7001) of Gods, Spirits, Goblins, Melira Pod, Landfall Elementals, Last Stand (no profile), Creature Burn:
  base 00e5ace76 vs aad04d54d+ AND vs e211f45f1 -- identical digests, units and per-deck win files (goblins
  3.3750 / 39e92b7414c20956, gods 5.2500 / f78d282b1e519377, lfe 4.3750 / 3db228aa2887ce77, cburn 5.1250 /
  8a9f7a3675e772a6, laststand 5.3750 / 2b396b0eb404745b, melira 4.7500 / 13012f2a5fb02de1, spirits 4.3750 /
  d34cc0eb3bbfa138). No deck moved (Melira Pod moves only once the Celes deletion lands -- not built).
- Sanity (Recursion, 6 games d3 b10, seed 9101): before Buried Alive (aad04d54d..96386c1f2, 2 threads, cap
  4 GB): no crash, 4 wins (all T7) + 2 no-win, avg 7.6667, digest 1ce7a8bd1205446e, 11.07M units, 929 s wall; slow
  games gi 0 (123 s, 1.31M), gi 2 (190 s, 1.11M), gi 4 (504 s, 7.03M), gi 5 (67 s, 1.02M). AFTER Buried Alive
  (e211f45f1): gi 4 (seed 9105) alone EXCEEDS the 4 GB RSS cap within ~170 s, single-threaded (aborted, rc 137);
  completed before it: gi 0 T8 (166 s, 1.41M), gi 2 T6 (660 s for only 0.98M units), gi 3 T8 (71 s, 1.64M). OPEN
  DEFECT, first item of `logs/recursion/i2-handoff.md`: with creatures (readers) put into the graveyard, discard
  batches become order-observable far more often, and with an OPEN reader on top every ordered run of
  non-separators at the batch bottom is a distinct key (6 such cards: 1957 keys per multiset), so the complete fan
  explodes; `ObservableArrangements` also enumerates every class permutation and copies the graveyard per
  permutation (per-node cost, uncounted by units).

USER questions (I2; defaults taken, nothing blocked):
6. D-1: Conflagrate's divided damage goes ALL to the opponent's face (default). Split among creatures/players -- search
   it, or keep? **CLOSED by the USER 2026-12-28: keep face** (ruling recorded in the I21 + I22 section).
7. FAN SIZE / COST: the axis is complete (no lossy prune; the Recursion keep buckets are your unapproved draft and are
   NOT applied). Conflagrate's flashback fan grows ~2^hand (graveyard orders are folded soundly); the sanity's heaviest
   game is ~7M units at d3 b10 (I1b's worst ~0.95M). Default: keep it complete and look for more SOUND folds /
   budget-priced admission waves. Do you want a lossy restriction measured (e.g. your keep buckets as a provider
   RESTRICT), or waves only?
8. INFO: Firestorm X = 0 is kept (a legal cast that discards nothing and deals no damage; it can still be a line, e.g.
   for a cast trigger). Self-targeting is offered only while X < our life.
9. INFO: RecursionProvider now also routes on >= 2 of the burn signatures (Firestorm, Conflagrate flashback, Showdown);
   one alone keeps a burn deck's own provider.
10. INFO: Buried Alive is a custom route (`search_creatures_to_graveyard`), not the `tutor_to_top` package path the draft
    proposed, so none of the ~75 to-top readers can mistake it for a library stack. Its package order (larger first) is
    an ORDER only.

## I3 integration (2026-12-25, integrator I3)

| Item | What was built | Tests | Deviations / notes |
|---|---|---|---|
| Memory blowup (seed 9105 gi 4) | ROOT CAUSE (gdb at 2.7 GB + `MTG_TRACE`): cast-discard packages were fanned in CollectActions, so the odometer built the CROSS PRODUCT of two discard spells' packages (Conflagrate flashback X 0..10 next to Firestorm X 0..6 with an open Krovikan Horror on top: 527,566 base plans at one node, +1.58M recursion-axis clones; `Plan(Plan&&)` in `vector::_M_range_insert` in AppendSubdecisionAxes under an `AIEngine::BottomCards` playout). FIX: CollectActions offers each cast-discard base UNPINNED (one per X / target set); a post-dedup per-plan axis ("THE CAST-DISCARD PACKAGE AXIS", end of AppendSubdecisionAxes) pins every discard site of a plan JOINTLY (cast discard on `pitch_name`; Buried Alive entomb and the ETB rummage on `tutor_target`), DFS with per-name copy accounting and pending-flashback need pruning, rank-major BUDGET-STAGED admission (`MTG_CD_PKG_WAVE_W`, default 2, the `MTG_GY_PKG_WAVE` precedent; complete at an unlimited budget), billed through `PlanListPricePer` (RecursionProvider: `MTG_RECURSION_PLAN_PRICE` default ON, per 4; inert at unlimited budget). Lazy put-back fans stay LAZY (twin fans): the first cut materialised them, expanding Faithless Looting's put-back fans (272 clones per plan) to 210K-440K plans per node and a 2.4 GB peak. Gate: deck trait `deck_has_cast_discard`. `gyorder::KeyScanner` makes `ObservableArrangements` scan the old graveyard once. | joint split of two discard casts in one plan | Twin fans list variants variant-major, eager materialisation member-major: `MTG_PB_LAZY_CANDS_VERIFY` would report an ORDER difference (same set) on Recursion nodes with both |
| Collective Defiance | `collective_defiance_modal` + `escalate_cost {1}` (`ApplyEscalate` in every cost builder: rescue walk, apply_one, AIEngine). Masks 1..7 x every targetable creature (each creature its own target; no identity fold), modes in printed order (wheel = `ResolveDiscardHandDrawThatMany`, 4 to the creature, 3 to the opponent); the wheel only with other hand cards. Opponent creatures only via `OffersOpponentCreatureDamageTarget` (RecursionProvider: `MTG_RECURSION_DEFIANCE_OPP_CREATURE` default OFF -- a dominance fold in goldfish). Signature `#CV`. Routing bit 8. | card data; one plan per (mask, creature); no wheel with an empty hand; rollout == executor | Opponent wheel / planeswalker target not offered (goldfish-inert); creature targets cast earlier in the same plan not offered; the free-cast escalate path (ManaPayment) not wired (no free-cast source in the deck) |
| Cavalier of Flame | cards.json entry (6/5, `{1}{R}` team pump +1/+0 haste, ETB rummage any number then draw that many, dies: X = lands in our graveyard to each opponent and each creature -- the goldfish part: each opponent). `dies_trigger_damage_per_gy_land` in the dies block and every "pays" reader (SpellEffects 5, DecisionProviders 3, TurnSolver 2). Routing bit 16. | card data; ETB packages (4 sets); dies -> 3 damage with 3 lands | -- |
| Celes ETB rummage (DELETED from the window) | The in-engine "lands beyond two" pick no longer decides a searched cast: a cast's discard set is a package (axis site kind 2, any size, the creature not on top). An entry with no package (Birthing Pod / Vial put, playout beyond the horizon) takes `DecisionProvider::EtbRummagePick` (default = the old rule). | Cavalier ETB package test | Put-path ETB (Pod / Vial) still takes the provider default, not a searched pin (USER question 11) |

| Whole-hand discard ORDER (Showdown, Defiance wheel) | Axis site kind 3: the graveyard order of the hand thrown away, where gyorder says it is observable (`ObservableArrangements`, the spell on top). Options = arrangements of the hand LEFT at resolution (plan casts and other sites' packages removed), so the site walks last with a per-combination width; unobservable = unpinned (code order). Pin on `tutor_target` (Showdown: the prefix before its fixed-burn pin). Unnamed (drift) cards go first, then the pinned order; no provider arrangement over a pin. | >= 2 orders with a reader, each resolving as pinned, rollout == executor; no pin without a reader | Simultaneous DEATHS (combat, sweepers) not done |

Commits (I3): 8588d85df (axis + Defiance + Cavalier + Celes deletion + tests), 6d8eaaf3a (lazy fans stay lazy),
01449ce20 (whole-hand discard order).

Verification (I3):
- Unit (quicktest, the three recursion test files): 29/29 cases, 2950 assertions.
- Blowup repro, seed 9105 gi 4, d3 b10, single thread, `MTG_RSS_CAP_GB=4`: before I3 > 4 GB (aborted);
  first axis cut 2.4 GB peak, 168 s; final: **peak RSS 298 MB, 138 s, 6.54M units, win T6**.
- Byte-identity (one pooled batch per binary, 2 threads, `MTG_PGO=0`, cap 12; 8 games each at budget 20, seed
  7001; old = e211f45f1 binary, new = 8588d85df): Gods, Spirits, Goblins, Landfall Elementals, Last Stand,
  Creature Burn IDENTICAL (digest, units, win files). **Melira Pod MOVED as expected** (Celes casts now
  searched): digest 13012f2a5fb02de1 and win file identical on these 8 games, units 137,130 -> 151,424 (+10.4%).
  GT NOT accepted.
- Same byte-identity result at 6d8eaaf3a (i3b) and 01449ce20 (i3c): six decks identical, Melira Pod units 151,424.
- Sanity (Recursion 6 games d3 b10 seed 9101, 2 threads, cap 4; box shared, ~2x contended in i3c):
  6d8eaaf3a: avg 7.3333 (gi 0 / gi 2 no-win), digest 9ef3905392f9d123, 12.17M units, 376 s; worst gi 4 T6 6.54M
  165 s, gi 2 no-win 2.56M 101 s. 01449ce20 (order searched): **avg 6.6667, all six win** (T8 T7 T6 T6 T6 T7),
  digest 455bd73da61ee4bb, 11.03M units, 1186 s; worst gi 2 T6 **663 s for 0.79M units**, gi 4 T6 7.52M 356 s,
  gi 0 T8 1.25M 88 s. No game near the 4 GB cap (gi 4 alone: 298 MB peak). OPEN: gi 2's wall per unit is a
  per-node cost the units do not bill -- suspect (unverified) `gyorder::Arrangements` enumerating whole-hand class
  permutations in `WholeHandOrders` / `ObservableArrangements`; profile it first (handoff item 3).

USER questions (I3; defaults taken, nothing blocked):
11. Cavalier / Celes PUT path (Birthing Pod, Aether Vial): the ETB discard there takes the provider default
    (`EtbRummagePick` = lands beyond two), not a searched pin (the Kitesail precedent: a put carries no cast rider).
    Default: keep; search it via a put-path pin only if you want it.
12. `MTG_RECURSION_PLAN_PRICE` (default ON, 1 unit per 4 package variants): a RE-PRICING (inert at an unlimited budget)
    that makes the package admission waves bind. It moves Recursion's budgeted play only. Default ON.
13. Collective Defiance: opponent-creature targets are folded (`MTG_RECURSION_DEFIANCE_OPP_CREATURE` OFF -- goldfish
    opponents have no relevant creatures), the opponent-wheel and planeswalker targets are not offered (goldfish-inert),
    and a creature cast earlier in the same plan is not a target. Default: keep.
14. INFO: a Cavalier ETB discarding Conflagrate does not make a same-main flashback a pending candidate (only cast
    discards credit that), and Defiance's free-cast escalate path is not wired (no free-cast source in the deck).
15. INFO: Melira Pod's play is expected to move (Celes casts now searched); on the 8 byte-identity games its outcomes
    are unchanged (+10.4% units). GT not accepted.

## I4 integration (2026-12-25, integrator I4)

| Item | What was built | Tests | Notes |
|---|---|---|---|
| Per-node cost (seed 9103 gi 2: 663 s / 0.79M units) | PROFILED (`./build.sh profile`, perf): **89.6% of the game in the cast-discard axis's `walk`**, not in `gyorder::Arrangements` (0.5%). Root cause: the rank-major admission called `walk(P, k)` for every rank k = 1..max_w for every plan, and each call (a) rebuilt `best` (the pending-flashback bound: O(sum of widths x uses)) and (b) iterated v = 0..k at the last site to find v == k -- quadratic in a site's width (Firestorm / Conflagrate / Cavalier package lists run to thousands), all unbilled. FIX (exact, same combinations in the same order): `best` once per plan; a branch that has not hit the shell yet and whose later sites cannot reach index k takes only v == k; plans whose widest site is <= k skip the shell. Plus `castdiscard::ArrangementStream`: the whole-hand ORDER options are pulled lazily (Has(i)) from an exact DFS in the same lexicographic class order with a visited-node cut (scanner state + classes left: the completions' keys depend on nothing else), so a site walked to rank 1 never enumerates 40,320 permutations; the option index widened to uint32 (a 9-card hand passes 65,535). | stream == I3 reference list, same order, 120 randomized batches; lazy prefix == full list | sound folds only; nothing collapsed |
| Simultaneous deaths (Firestorm) + CR 704.3 / 608.2n | Lethal damage a resolving Firestorm / Collective Defiance deals now kills by SBA AFTER the spell is in the graveyard (`DeferSpellDeaths` scope in `ResolveFirestormTargets` / `ApplyCollectiveDefiance`; `FlushDeferredSpellDeaths` at the end of `EffectHandler::Resolve` and after apply_one's instant/sorcery zone move; the rollout's early SBA is skipped while a kill is owed). Before: each creature died mid-resolution, so a killed Krovikan Horror lay UNDER the spell (sealed by a separator) -- a rules defect. The order of the deaths is SEARCHED: `FirestormWithDeathOrders` follows each target set with its other observable death orders (ArrangementStream over the dying cards, the spell below), pinned as the order of our creature ids in the `@xt/` pin (OrderSuffixByNumbers at the flush). | Firestorm K+S both orders, rollout == executor; Defiance kill on top | Card-path scoped (only Recursion runs these cards); the deferral is not gated on the reader bit (rules-correct everywhere) |
| Master of Death surveil bin ORDER | Apply side BUILT (`TopDisposition::bin_reverse`, `kSurveilBinReverse` = 64 on the scry pin: candidate k's binned cards enter in reverse look order). The enumerator's twin set (every candidate twinned; surveil 2 -> 5 twins, 4 of them identity duplicates) was WITHDRAWN: on the final config it alone turned seed 9103 gi 2 (I3: T6) into a no-win (kill-switch bisect: no-FS-orders and no-defer arms unwon at ~116 s / 1.82-1.92M units, no-bin arm back on I3's line). Still owed, in the exact shape: offer a reverse candidate only where it can differ (>= 2 binned, distinct names, order observable), inside TopDispositionCandidates, enumerator sized off the count. | apply-side test (reverse twin bins reversed); enumerator offers no reverse pin | |
| Horror mid-turn re-solve | BUILT, MEASURED, **REVERTED** (still owed). `kActOpenReaderTop` (an order reader as the uncovered top of our graveyard = a board-level site-9 key in `SnapshotActivatableAbilities` / `PostEntryActivationPending`) + a `PlanOpensBreakpoint` site-9 mark for a plan holding a sacrifice while we control a reader. On the 6-game sanity it turned two wins into no-wins: seed 9101 gi 0 T8 -> unwon, seed 9103 gi 2 T6 -> unwon (avg 6.6667 -> 7.3333, units 11.03M -> 14.47M). A one-binary bisect with per-change kill switches pinned it to this item alone (gi 0: every other arm unwon at 1.54M units, this one off -> T8 at 1.255M, the I3 figure). Mechanism, so far: at the real T6 root NO site-9 variant applies (the trace shows none on that board); the T6 pick moves from Fateful Showdown + attack to Looting-flashback + two Horror pings, so the change enters through the deeper SEARCHED turns (T7/T8 nodes) of the T6 search. Not yet root-caused (lockstep of a T7/T8 continuation vs budget dilution). | (test removed with the code) | next: trace the T7 node values under the T6 search (`MTG_SITE9_TRACE=7`, `MTG_FS_ROOT_DUMP`), and the d8 b0 recovery check of gi 0 / gi 2 with the mark on |
| Lazy == eager (`MTG_PB_LAZY_CANDS_VERIFY`) | The order difference CAN change play: the m1 enumeration memo's key does not fold laziness, so a list stored by an eager caller can be served to a lazy one in the same epoch (and `MTG_PB_LAZY_CANDS=0` must play identically). Made EXACT: lazy fans are visited at their block's list position and admit member by member (same cut point, same bills as the materialised members); twins of a fan whose members took <= 1 variant stay one lazy twin fan (a prefix), otherwise they are materialised member-major (`lz->Edit`). | seed 9106 gi 5: MISMATCH=0 over 18,137 lists / 1.61M entries | the first verify run's mismatch (full=2012 lazy=8216, also on the I3 binary) was a VERIFIER artefact: the axes bill the budget and the full re-run started from the spent budget; the verifier now rewinds it (`SearchBudget::RestoreUsedForVerify`, diagnostic only) |
| Owed pin tests | Looting lands on top of its discards (CR 608.2n), both orders of its discard pair reachable, rollout == executor; surveil bin-order test. | | |
| Walk cost, second shape | Exact dead-state memo in the walk: a subtree's leaves depend only on (site, hit, counts used), so a leaf-free subtree is never re-walked within a walk. The base-finding walk was 93.9% of gi 2 on I3's line after the first fix. | gi 2 on the then-current config: 1,922,258 units with and without the memo | gi 2 is still 535 s (below) -- not closed |

Commits: `7f297aca6` (I4 main), `fc74b0165` (site-9 revert + verifier rewind), `b536c9c48` (dead-state memo + surveil twin
withdrawal).

### I4 verification (final tree `b536c9c48`)

- Unit tests: full `mtg-test` 5,492 cases / 3,904,545 assertions, 0 failed.
- Byte identity, one pooled batch per binary, MTG_PGO=0 (Gods, Spirits, Goblins, Landfall Elementals, Last Stand,
  Creature Burn, Melira Pod): JOB LINES IDENTICAL to the I3 arm -- Melira Pod unchanged from I3's measurement.
- Sanity, Recursion 6 games d3 b10, 2 threads, MTG_RSS_CAP_GB=4: **6/6, avg 6.6667** (I3: 6/6, 6.6667), every game's
  outcome = I3's (gi 0 and gi 2 with I3's digests), 13.13M units (I3 11.03M), 1,206 s (contended; I3 1,186 s), peak RSS
  **3.28 GB** (I3-era runs ~1.76 GB). Worst games: gi 4 T6 9.27M units 504 s (I3 7.52M 356 s); gi 2 T6 1.01M 535 s
  (I3 0.79M 663 s); gi 0 T8 1.26M 85 s.
- Intermediate rows (for the record): with site 9 + bin twins 4/6 avg 7.3333 14.47M; site 9 reverted 5/6 avg 7.1667.

USER questions (I4; defaults taken, nothing blocked):
16. The Krovikan Horror mid-turn re-solve (an I1 owed item) was built, measured worse (two sanity games lost their win),
    and REVERTED. Default: it stays owed until it is root-caused (the loss enters through the T7/T8 searched nodes of the
    T6 search, not the root) and passes the d8 b0 recovery check. Say if you want it shipped differently.
17. Master of Death's bin-order twins (I1 owed) were withdrawn for the same reason (seed 9103 gi 2). Default: re-offer
    them only in the exact shape (a reverse candidate where it can differ). Say if you want the wider set measured
    instead.
18. INFO: Firestorm / Collective Defiance deaths now follow CR 704.3 / 608.2n for every deck, not only graveyard-order
    decks; outside Recursion nothing runs those cards in the suite (byte identity holds).

## Discard buckets + cast prune (USER rulings 2026-12-25)

Verbatim copy of `logs/recursion/drafts/buckets-v3.md` (the agreed draft v3 and every USER ruling, verbatim), committed
so it is in git. Built by I5 (see the I5 section below).

### Recursion discard buckets, draft v3 (2026-12-25; USER corrections to v2 applied; to be built after I4)

#### USER rulings, verbatim

**Asking for the draft (2026-12-25).** *"The purpose of Conflagrate is essentially a finisher for when we have a large hand and we
should usually look for lines like that rather than fiddling around with middling damage. But yes, we should have a
bucket setup for this deck. In this case we are happy enough to discard Krovikan Horror with Squee or Master of Death
on top. This means that there are actually cards are prioritized for discarding over any others. Krovikan Horror is
not great when you don't have another creature to discard, though."*

**On draft v2 (2026-12-25).** *"That mostly makes sense except that we need to properly bucket the hand. We cannot hold on to
6 mana at the start. I would recommend holding 1 Buried Alive (if we have less than 4 recurring creatures), keep at
least 2 cycle cards, preferring to keep at least one that cycles the whole hand (preferably Fateful Showdown for the
damage) and another that cycles a couple of cards like Cathartic Reunion (preferably) or Faithless Looting. Then we
should keep at least 4 mana and up to 6 if we have space. Firestorm might rarely be worth keeping if there are a
number of creature targets on the board, since it only costs R and can also hit face. For the single discard Squee
should go first, as it is truly a free discard and recurs, but you do have a point about the rare case where
Conflagrate wants to go to the graveyard. In that case it is fine to take the other. I guess 2 life is okay, though
we could even make it 1 in goldfishing unless we are concerned about fetches. Maybe if we don't need the mana. Lone
Krovikan should be kept until you get something to discard it with. Everything in the deck discards at least 2 cards,
so you just need a Squee or Master of death to pair with it. As a side note, Buried Alive search target prunes are
easy. You always get Krovikan and Squee of the number that would allow them all to return to your hand (needs to have
at least one squee or master of death as a fallback) and aim for even numbers of Krovikan and Squee so they can be
paired while preferring to have one more squee than one more krovikan."*

**On K1 (2026-12-25).** *"No, some of these may be in hand. So it is these creatures in either."*

**On lone Krovikan and Buried Alive pairing (2026-12-25).** *"I guess if we have some way to put something on top that
could work, but generally we should avoid dumping Krovikan like that. It is actually quite a loss for us to waste it,
though rarely you may need to waste it to save another Krovikan. That is another usage of the Cavalier when we are short
on Squee or Master of Death. For the pairing to be clear I mean that if you have more Krovikans in hand or returnable
from the graveyard you get more Squee and if you have more squee you get more krovikan. The purpose is to ensure we can
pair them in hand so we can do multiple discard clumps and to ensure that we don't drain the library of cards that can
return Krovikan in the case we play another Buried Alive."*

**Clarification (2026-12-25).** *"No, the Cavalier comment I made was not about its ability. It was that it can be used as a substitute discard to save a Krovikan."*

**Cavalier vs Krovikan (2026-12-25).** *"Yes, I would give up the Cavalier because getting the engine online is difficult without the recurring creatures that are the decks' namesake."*

**Reliquary Tower (2026-12-25).** *"As a side note, Reliquary Tower is useful in the deck, but a lot less crucial than it might appear until late. The reason is that you can just discard any extra recurring creatures to make space."*
*"I think it should be above other lands once you have your colours, but that is about it."*
*"Granted that probably still usually means we keep it, since we only really require 2 red and 1 black."*
*"If we keep any extra colours we should probably keep more red, since Buried Alive is the only black card we cast."*

**Cast prune (2026-12-25).** *"Also, I would prune casting our recurring creatures, except maybe rarely a Master of Death when we stall out and the opponent is low?"*
*"Arguably Krovikan as well in the same situation. The idea would be that the opponent is low and we have no engine cards left, so we put out some small creatures to finish them off. However, this isn't worth it at all, in my opinion, if we have ways to use the engine instead."*
*"Yeah, I don't think Squee is necessary, though I guess we could do a quick projection when going into this mode and decide if Squee moves up the clock. In that case we could cast him. So, for example, we have 5 mana a Krovikan out (because we stalled) and the opponent is at 3. In that situation we probably want to cast Squee and sacrifice it to Krovikan for lethal."*
*"The main idea here is to heavily restrict when these are cast so as not to waste any signficant search effort while allowing the corner cases to still function as they should."*
*"Actually in my example, you wouldn't have needed the Squee as you can Sacrifice Krovikan to itself. It should be 4 life, in which case you would need the Krovikan attack, sacrificing Squee and Krovikan itself. This would cost 5 mana to play the squee and sacrifice both."*

#### Scope
One shed order feeds every "which cards" choice:
- the cleanup discard;
- Faithless Looting (2) and Cathartic Reunion (2);
- Firestorm (X) and the Conflagrate flashback (X);
- Cavalier of Flame's enter-the-battlefield discard (any number).

HOW MANY stays searched (Firestorm X, Conflagrate X, Cavalier's count). The buckets pick WHICH. Fateful Showdown
discards the whole hand, so it has no choice.

#### Tier F: discard first (free or helpful)
1. **Squee**, each copy: truly free and recurs.
2. **Krovikan Horror, paired**: only when the same discard puts Squee or Master directly above it.
3. **Master of Death**, while our life stays above the floor after paying:
   - floor 1 when no fetch or shock life payment is still needed for mana;
   - floor 2 otherwise.
4. **Conflagrate** (hand copy).

For a SINGLE discard, Squee goes first. The exception: when Conflagrate wants the graveyard (next turn's flashback
would be lethal), Conflagrate goes first.

#### Tier L: shed next
In this order:
1. Ivory Tower: a second copy, or any copy once one is on the battlefield; then the first copy.
2. Mana beyond 6.
3. A second Buried Alive, or any Buried Alive once 4+ recurring creatures are in the graveyard and hand combined.
4. Cycle cards beyond the two kept in K2.
5. Firestorm, unless K6 keeps it.
6. RARE, when no Squee or Master is available to pair: a Krovikan is saved by discarding another creature card
   directly on top of it. That creature is either Cavalier of Flame (a substitute discard: the Cavalier is given up
   to save the Krovikan) or another Krovikan (one Krovikan given up to save another). The Krovikan saved is either a
   lone one on top of the graveyard or a hand Krovikan in the same discard. Otherwise a Krovikan is never discarded
   without a creature going on top of it: dumping one alone is a real loss.
   When both are available, give up the Cavalier (USER: the recurring creatures are the engine).

#### Keep buckets
Within the list, the lower one sheds first.
- **K1 Buried Alive ×1**, while fewer than 4 recurring creatures are in the graveyard AND hand combined. Recurring =
  Squee, Master, a hand Krovikan, or a RETURNABLE graveyard Krovikan (a creature card directly above it). A lone
  graveyard Krovikan does not count.
- **K2 Two cycle cards:**
  - One whole-hand cycler: Fateful Showdown (preferred, for the damage) > Collective Defiance (wheel mode) >
    Cavalier of Flame.
  - One small cycler: Cathartic Reunion (preferred) > Faithless Looting.
  - If one kind is missing, the second slot takes the best remaining cycler of either kind.
- **K3 Mana, at least 4:**
  - Count board mana plus hand lands; Sol Ring and Carnarium count 2.
  - Reliquary Tower: once our colours are covered (2 red sources + 1 black source, counting the battlefield and the lands kept), it ranks
    above every other land; before that, it comes after the coloured sources. No hand-size promotion beyond that:
    extra recurring creatures are simply discarded to make room.
  - Other lands, until coverage: the land that fills the missing colour. Black is needed once, for Buried Alive (the
    only black card we cast), so a B source counts only until we have one.
  - Beyond coverage, extra coloured mana is counted as RED; no second black source is kept for its own sake. Every
    land here except Reliquary Tower makes red (Blood Crypt, Summit and Carnarium make black too), so this mostly
    decides ties: Carnarium (2+ lands on the battlefield, 2 mana) > Mountain / Blood Crypt / Summit / Steam Vents >
    fetch (with a target left).
- **K4 Lone Krovikan Horror**: kept until a discard can pair it with Squee or Master. Note: a 1-card cleanup
  discard cannot pair it, so it stays.
- **K5 Mana from 5 up to 6**, if space.
- **K6 Firestorm**, only with 2+ creature targets on the battlefield (X up to 1 face + creatures, for {R}).

**Lethal promotion:** a payoff (Showdown, Defiance, Firestorm, a lethal-X Conflagrate) that is lethal this turn or
next goes ahead of every bucket.

#### Graveyard order within one discard
- Krovikan goes at the bottom with Squee directly above it (Master if no Squee).
- Otherwise, the canonical arrangement.

#### Buried Alive targets (provider RESTRICT, USER-directed)
**Every pick must be able to return.** Each picked Krovikan needs a creature card directly above it, and the top
card must be Squee or Master (the fallback).

**Balance the pairs.** Count both sides across the hand and the graveyard:
- K = Krovikans in hand + returnable graveyard Krovikans.
- S = Squees + Masters in hand + in the graveyard.

Then pick toward K = S:
- More Krovikans than Squee/Master: take more Squee.
- More Squee/Master than Krovikans: take more Krovikan.
- Balanced: take a pair, plus one extra Squee rather than an extra Krovikan.

A lone Krovikan already on top of the graveyard takes a Squee first (it then becomes returnable).

**Why.** Pairs in hand allow several discard clumps, and balancing keeps Squees in the library for a later Buried
Alive (never drain the cards that can return Krovikan).

**Limits.** Limited by what is still in the library. Master stands in for Squee only when no Squee is left. Count =
up to 3, under the all-return condition.

#### Cast prune for the recurring creatures (provider RESTRICT, USER-directed; autonomous play only)
- **Squee is never cast from hand, except in the finishing situation below**, and there only when it moves up the
  clock.
  - USER example (corrected): opponent at 4, a Krovikan on the battlefield (we stalled), 5 mana. Krovikan attacks
    for 2. Cast Squee ({2}{R}), sacrifice Squee to Krovikan ({1}): 1 damage. Then sacrifice Krovikan to ITSELF
    ({1}): the last point. Krovikan can sacrifice itself as the cost and still deals the damage (last known
    information).
  - Implementation: in the finishing situation, Squee's cast is ADMITTED to the search, which only picks it when it
    reaches the kill sooner. No separate projection.
  - Cheap gate on admission: Krovikan on the battlefield with {1} left after the cast, OR the opponent's life within
    the next turn's attacks.
- **Master of Death and Krovikan Horror are cast only in the finishing situation, which needs BOTH:**
  - the opponent is low: life <= 6 (a first guess, for the USER to refine); and
  - no way to use the engine is left:
    - no engine card in hand: Showdown, Defiance, Firestorm, Conflagrate, Cathartic Reunion, Faithless Looting,
      Buried Alive, Cavalier;
    - and no flashback available in the graveyard: Faithless Looting, Conflagrate.

  The idea: put out small creatures to finish a low opponent. It is not worth it while the engine can be used
  instead.
- **Consequence:** the battlefield Krovikan sac-ping line only arises in the finishing situation.
- **Human play** keeps every cast.
- **Design intent (USER):** heavily restrict these casts, so no significant search effort goes to them, while the
  corner cases still work. So the finishing check must be CHEAP: a hand and graveyard scan plus the opponent's
  life, evaluated once per root. It runs in CollectedActionAllowed, before any plan is built, so outside the corner
  case the casts never enter the fan at all.

#### Conflagrate X (the finisher)
The flashback X stays searched, admitted in budget waves:
- **Wave 1:** X = lethal, and X = the whole hand.
- **Wave 2:** every other X, admitted while budget remains.

Complete at unlimited budget. Divided damage goes all to the opponent's face (D-1).

## I5 integration (2026-12-25, integrator I5): the USER's discard buckets, Buried Alive restrict, Conflagrate waves, cast prune, main 2

All five are RecursionProvider rules, each default ON behind its own lever (`EnvOn(..., true)` + a heurarm slot, so a
manifest job can turn one off), autonomous play only: `HumanPlayActive()` and `DecisionUnpruned()` keep every option.
Mechanism is generic (card params: `endstep_return_self_gy_if_creature_above`, the upkeep-return params,
`flashback_discard_x`, `cast_discard_x`, `sac_creature_outlet` + `sac_outlet_damage`, `dies_trigger_damage(_per_gy_land)`),
scoped by the provider (only Recursion selects RecursionProvider).

| Lever (default ON) | What was built | Tests (`test_recursion_buckets.cpp`) |
|---|---|---|
| `MTG_RECURSION_DISCARD_BUCKETS` | New provider hook `DiscardBucketPick(s, controller, n, excluded, must, bottom_first)`: the spec's F / L / K buckets (draft v3 above) produce the n cards to discard, in graveyard order (Krovikan bottom, Squee directly above, Master if no Squee; otherwise canonical). Consulted at every "which cards" site: the cast-discard axis (kind 0 cast discards: Reunion, Firestorm X, Conflagrate flashback X; kind 2 ETB rummage: Cavalier) offers ONE package per count instead of the complete package list (HOW MANY stays searched: one option per count for Cavalier, the plan's X for the others); the executor's unpinned `PayCastDiscard`; Faithless Looting's resolution (`ResolvePutBackFromHand`, plus `PutBackSingleCandidate`); the cleanup discard (`CleanupDiscardCandidates` = the first shed, `CleanupDiscardShedOrder`); `GraveyardArrangement` = the bucket arrangement. Krovikan pairing is 1:1 (each Krovikan in a discard has its own Squee/Master directly above). Lethal promotion: Showdown lethal if hand >= opp life, Defiance if opp <= 3, Firestorm if hand >= opp life, Conflagrate if a hand cast {X}{X}{R} next turn is lethal. | F1, F2 pairing + order, F3 floor, F4 and the Conflagrate-wants-gy exception, L1/L2/K2/K3, L6 save rule (K+Cav, lone gy K + Cav, K+K), K1, K4 + cleanup candidate, excluded/must, axis = one package (lever off: the complete list), Looting resolution, arrangement |
| `MTG_RECURSION_ENTOMB_RESTRICT` | New hook `EntombPick(s, controller, max_count, bottom_first)` feeding `castdiscard::EntombPackages`: K = hand Krovikans + returnable graveyard Krovikans (+1 for a lone Krovikan on top, which takes a Squee first), S = Squee + Master in hand and graveyard; the largest feasible total <= 3 that keeps every pick returnable, minimising abs(K + k - (S + s)), ties to more Squee; Master only when no Squee is left in the library; nothing returnable = fail to find. | {K,S,S}, {K,K,S}, {S,S,S}, gy K+S, Master stand-in, empty with only Krovikans, single package, lone top Krovikan |
| `MTG_RECURSION_CONFLAG_WAVES` | New hook `FlashbackDiscardXWaves`; in CollectActions' cast-discard X loop a graveyard (flashback) X that is neither lethal nor the whole hand is skipped once `DecisionBudget()->Exhausted()`. Unlimited budget (`DecisionBudget() == nullptr`) admits every X. | unlimited {0..5}; exhausted -> whole hand only; opp 3 -> lethal X; fresh budget -> all |
| `MTG_RECURSION_CAST_PRUNE` | `CollectedActionAllowed`: a CastFromHand of a recurring creature (Squee, Master, Krovikan) is admitted only in the finishing situation (opp life <= 6, no engine card in hand, no graveyard card with a flashback cost). Squee additionally needs its cheap gate: a sacrifice-damage outlet on the battlefield with mana >= Squee's MV + 1 (untapped sources + an open land drop), OR opp life <= the printed power of our creatures + Squee's. | admission cases, lever off, the Squee gate through EnumerateMainPlans |
| `MTG_RECURSION_M2_KROVIKAN` | Replaces the I1b full second main (`DeckUsesSecondMain`'s Horror + outlet clause is OFF for RecursionProvider while the lever is on) with the restricted post-combat main (the Spirits / Angels shape: `RestrictedSecondMainLive / Admits`). Main 2 opens only when Krovikan sacrifices can be LETHAL this turn by an over-estimating bound: pings = min(our creatures incl. the Krovikan itself, untapped mana + open land drop) x outlet damage, plus death-trigger damage (Cavalier: X = land cards in our graveyard, + every body that could die first); it offers only the outlet activations (plus mana and the land drop, as the restricted main does) and the pass; otherwise main 2 is the pass. Main 1 unchanged. | live cases incl. Cavalier, Admits, DeckUsesSecondMain off with the lever / on without |

USER rulings for main 2, verbatim (2026-12-25): *"Can we have this deck run just the second main or is there a drawback
to doing so? The Krovikan ability wants to be second main for sure."* *"I guess the alternative then would be to do
everything first main and only the sacrifice in the second main. That might be easier."* *"(and that would only show up if
Krovikan is out)"* *"Yeah, that loss is not big because we only really want to do the sacrifice if we are winning with
it."* Plus the lethal-only refinement: main 2 is searched only when Krovikan sacrifices can be lethal this turn (cheap
over-estimate), otherwise it is the pass.

Known residual loss (main 2, accepted by the USER above): a main-2 discard after a Krovikan self-sacrifice can no longer
re-pair it with a Squee, because main 2 offers only the sacrifices.

Rules check (USER correction to the Squee example): Krovikan Horror can sacrifice ITSELF to its own ability and still
deals the damage (`ApplySacCreatureOutlet` with source == victim: opp 20 -> 19 in test_recursion_returns, 4 -> 3 in the
new test). No defect. The USER's corrected example (opp 4, Krovikan on the battlefield, 5 mana, Squee in hand) is a
full-turn unit test (main 1, combat, main 2 through the engine's own phase drivers): the AI kills that turn with every
lever ON, at unlimited budget and at 50 ms. With the main-2 lever on, Squee's cast can only happen in main 1 (main 2
offers only the sacrifices); the test checks the kill, not which main each sacrifice lands in.

### I5 verification (integrators I5 + I5b; final tree `7701eee96` + this ledger)

Commits: `086b4bcee` (spec copied above), `373353e90` (the five rules + tests), `15c45576f` (option lookup no longer
quadratic in the plan count), `9be125e9e` (no complete kind 0 / kind 2 lists while buckets are live; rank-loop visit list
compacted), `7701eee96` (I5b: the seed 9103 gi 2 memory fix, below). Every fix is exact.

**Seed 9103 gi 2 memory blowup (buckets ON) -- ROOT CAUSE AND FIX (`7701eee96`).** Temporary axis probes (the plan count
at every block of AppendSubdecisionAxes) showed the list was already **511,164 plans ENTERING the function** at the T7
rollout node, so no subdecision axis was at fault: the axes only copied an oversized base list (the gdb stack's
`Plan::Plan(const&)` was the recursion return axis cloning it). `MTG_AXIS_TRACE_DUMP` showed the base plans were
Firestorm variants: on a 15-card hand (Reliquary Tower kept; 2 Krovikan, 3 Squee, 2 Master, Cavalier in hand),
`FirestormTargetClasses(pending=true)` made EVERY creature card in hand a target class ("our creature cards in hand a
same-plan cast may land"), and I4's `FirestormWithDeathOrders` multiplied each set by the death orders of those cards.
With `MTG_RECURSION_CAST_PRUNE` on, Squee / Master / Krovikan have no collected cast at all, so a set naming one of them
fails `FirestormTargetsLegal` at apply and the cast is skipped: every such variant was DEAD. The handoff's guess was half
right (the buckets keep the creatures and the hand grows past 7), but the fan was Firestorm's pending targets in
CollectActions, not an axis.
Fix (exact fold): `FirestormTargetClasses` / `FirestormTargetSets` take the names of the node's collected CastFromHand
actions (after the provider filter) and skip pending hand classes outside them; a hand creature with no collected cast
cannot reach the battlefield in any plan built from that collection. Removes only dead variants, so nothing becomes
unfindable at any budget. Test: `test_recursion_buckets.cpp` "Firestorm never targets a hand creature whose cast the
prune removed" (prune on: no set names the hand Squee; prune off: one does). Result: **gi 2 T5, 9.4 s, 278 MB peak**
(I4: T6, 535 s; before the fix: past the 4 GB cap in ~60 s).

**Sanity, Recursion seed 9101, 6 games, d3 b10, ignore_play_profile, ONE pooled batch (7 arms, 4 threads,
MTG_RSS_CAP_GB=12, MTG_PGO=0), binary `7701eee96`.** Win turn per game (gi 0..5), -1 = unwon:

| Arm | gi 0 | gi 1 | gi 2 | gi 3 | gi 4 | gi 5 | avg | units | game-ms (sum) |
|---|---|---|---|---|---|---|---|---|---|
| I4 (`b536c9c48`) | 8 | 7 | 6 | 6 | 6 | 7 | 6.6667 | 13,126,027 | 1,206,236 |
| **rec_new (all five levers ON)** | **6** | 8 | **5** | 7 | 6 | **6** | **6.3333** | **1,809,015** | **155,724** |
| rec_alloff (all five OFF) | 8 | 7 | 6 | 6 | 6 | 7 | 6.6667 | 10,855,393 | 1,247,396 |
| rec_nobuckets | 6 | 7 | 8 | 8 | 6 | 7 | 7.0000 | 5,377,679 | 3,036,952 |
| rec_noentomb | 5 | 8 | 6 | 6 | 6 | 6 | 6.1667 | 2,346,528 | 212,709 |
| rec_nowaves | 6 | 8 | 5 | 7 | 6 | 6 | 6.3333 | 2,035,729 | 190,356 |
| rec_nocastprune | -1 | 8 | 7 | 6 | 6 | 6 | 7.0000 | 4,845,034 | 434,128 |
| rec_nom2 | 6 | 7 | 6 | 7 | 6 | 5 | 6.1667 | 2,423,738 | 329,991 |

- rec_new: avg 6.6667 -> 6.3333, **units 7.3x fewer**, game wall 7.7x less; slowest game gi 4 (867,517 units, 74 s; I4
  9.27M / 504 s). I4's gi 2 (535 s) is now T5 in ~10 s; I4's gi 4 (9.27M units) is 0.87M.
- rec_alloff: gi 0-3 and gi 5 have I4's exact digests. gi 4 keeps T6 at 7.00M units (I4 9.27M) with a new digest: that is
  the I5b fold (a creature cast not collected at a node -- e.g. a Main2-classified cast dropped pre-combat -- removes its
  dead pending targets). The pre-fix binary (`9be125e9e`) reproduces I4 exactly on that game (digest 009cb9b70629455c,
  9,270,796 units), so the five levers OFF are inert as designed.
- rec_nowaves has rec_new's digest (same play; the waves skip work only, 2.04M vs 1.81M units).
- rec_nobuckets is the slow arm (5.38M units, 3,037 s game wall; gi 0 1,208 s and gi 2 1,454 s, RSS 9.1 GB while both
  were in flight): with the buckets OFF the complete discard lists come back (the latent base exposure in Q25).

**Games slower than I4 under the shipped config (rec_new), root-caused** (single-game re-runs with `--log-dir`, plus
per-lever OFF single games):
- **gi 1 (seed 9102), I4 T7 -> T8: search noise, not a lost line.** The first difference is the T1 pick: I4 plays
  Bloodstained Mire + Ivory Tower, rec_new plays Mountain. No lever restricts a land drop or Ivory Tower, so I4's T1 plan
  is still on the menu; the d3 b10 search VALUES it differently because the buckets (one package per count in the
  rollouts) and the restricted main 2 change the future turns it evaluates. It takes both: buckets OFF reproduces I4's
  game exactly (digest d919bf62033a7d2f), and main-2 OFF plays I4's T1-T5 and wins T7. On rec_new's line the T3
  Firestorm X=2 (a bucket-F pair: Krovikan + Squee) moves the fetch to T3, the draws change, and Cavalier of Flame
  ({2}{R}{R}{R}) lands on T6 instead of T5 (T5 had 4 lands). Nothing the levers restrict was needed for I4's line.
- **gi 3 (seed 9104), I4 T6 -> T7: two USER-ruled restrictions are responsible, each enough alone.**
  1. `MTG_RECURSION_CAST_PRUNE`: I4's line casts Master of Death from hand on T4 (opponent at 17) as an attacker and
     kills on T6 with Cavalier of Flame's pumps (15 damage). The cast-prune-OFF single game wins T6 the same way (Master
     cast T3, attacking 3 per turn beside Firestorm + two Defiances). The prune admits Master only in the finishing
     situation (opponent <= 6 AND no engine left). On I4's T4 the "no engine" half HELD (hand: Reliquary Tower,
     Mountain, Squee; no flashback in the graveyard); only the opponent's 17 life kept it out. Proposed amendment (Q22).
  2. `MTG_RECURSION_ENTOMB_RESTRICT`: rec_new's T3 Buried Alive takes Krovikan, Krovikan, Squee (the balance rule);
     all three return to hand and T4 does nothing (7-card hand, no discard outlet). The restrict-OFF single game takes
     Cavalier + Squee + Squee and wins T6 through two Fateful Showdowns. This is the USER's rule working as written
     ("You always get Krovikan and Squee"; "I would give up the Cavalier"), reported as one data point.
- Per-lever OFF arms (diagnostics, not shipped): games slower than I4 there (rec_nobuckets gi 2 / gi 3, rec_nocastprune
  gi 0 unwon / gi 1 / gi 2, rec_noentomb gi 1, rec_nom2 gi 3) are NOT root-caused individually; each arm differs from
  rec_new by one lever and rec_new wins every one of those games at or before I4 except gi 1 / gi 3 above. Owed if any
  lever's default is reconsidered.

**Byte identity, final binary `7701eee96`** (Gods, Spirits, Goblins, Landfall Elementals, Last Stand, Creature Burn, Melira
Pod; 8 games each, one pooled batch, 3 threads, MTG_PGO=0): job lines (minus ms/cpu) IDENTICAL to I4's, and all seven
`.wins` files byte-identical.

**Unit tests:** `mtg-test-recursion` 58/58 cases, 12,343 assertions. Full `mtg-test` (built with `--target mtg-test` on `7701eee96`): **5,516 cases / 3,907,058 assertions, 0 failed**.

USER questions (I5; defaults already in effect, nothing blocked):
19. Finishing-situation opponent-life threshold for the recurring-creature casts: the spec's "first guess" 6. Default 6.
20. Krovikan pairing inside one discard is 1:1 (each Krovikan gets its own Squee / Master directly above it).
    Default 1:1.
21. Master of Death floor: discard k Masters only while life - k >= floor (1, or 2 while a fetch / shock payment is
    still needed). Default as built.
22. **Cast prune, seed 9104 gi 3 (above):** I4's T6 line cast Master of Death as an attacker with the opponent at 17 while
    no engine card was left in hand or graveyard. Proposed amendment: admit a Master / Krovikan cast whenever the "no
    engine left" half of the finishing situation holds, at ANY opponent life (the mana has no other use then); keep the
    life <= 6 test only as the Squee gate. NOT measured yet (one 6-game sanity cannot resolve it); default: the rule as
    you wrote it stays ON unchanged.
23. Lethal promotion approximations: Showdown / Firestorm lethal when hand >= opponent life; Defiance when the opponent
    <= 3; Conflagrate when a hand cast {X}{X}{R} next turn is lethal. Default as built.
24. Whole-hand discards (Fateful Showdown, Defiance's wheel) keep their SEARCHED graveyard order (I3 kind 3); the buckets
    do not restrict them. Default: keep searched.
25. Human play: the viewer's then-auto uses DeckUsesSecondMain (the restricted main 2 under the lever); the human's own
    mains are unchanged. Default as built.
26. INFO: the Conflagrate wave makes CollectActions' list budget-dependent (the I3 package-wave precedent; an enumeration
    memo could serve a pre-exhaustion list). INFO: with the buckets OFF the complete discard lists (Cavalier's ETB list on
    a 9-card hand) can reach gigabytes (latent base exposure; rec_nobuckets peaked at 9.1 GB with two such games in
    flight). INFO: Firestorm's pending own-creature targets still fan per hand creature WHEN those casts are admitted
    (prune OFF, or the finishing situation); exact, but a large creature hand there is a residual width.
27. INFO (incident): I5 ran `pkill -x ninja` at ~12:10 UTC to stop its own build, which may have killed other sessions'
    ninja builds. Since then builds are stopped by process group only.

## I6 integration (2026-12-25, integrator I6): Q22 amendment, pooled lever A/B, per-lever root causes, cost vs Hinata

Commits: `a3ae8500c` (two default-OFF levers + a trace fix), and this ledger section.

**Built (both default OFF, each an `EnvOn` lever + heurarm slot, gated on the Recursion provider / the graveyard-order
reader bit, so no other deck can move):**
- `MTG_RECURSION_CAST_PRUNE_ANY_LIFE` (the Q22 amendment, an agent proposal): with `MTG_RECURSION_CAST_PRUNE` on, a Master
  of Death / Krovikan Horror cast is admitted whenever the "no engine left" half of the finishing situation holds (no
  engine card in hand, no flashback card in the graveyard), at ANY opponent life. Squee's gate is unchanged (it still
  needs the opponent at <= 6). Test: `test_recursion_buckets.cpp` "Q22 amendment" (seed 9104 gi 3's shape at opponent 17;
  engine card in hand / Looting or Conflagrate in the graveyard still block; Squee still blocked at 17, admitted at 4).
- `MTG_RECURSION_HORROR_RESOLVE` (the I4 Krovikan Horror site-9 re-solve, re-offered behind a lever for measurement):
  `OpenReaderTopKey` + the `PlanOpensBreakpoint` sacrifice mark exactly as in `7f297aca6`. Test: the board key appears
  only with the lever on, and not when a creature card covers the Horror.
- `MTG_BOTTOM_TRIAL_TRACE` (diagnostic only): the `[btrial]` line's `u=` list now ends with the trial's final units, so
  `u.back() - u.front()` is the trial's whole cost. Used below to split each game's units into bottom trials and the
  real game.
- Unit tests: `mtg-test-recursion` 60/60 cases, 12,643 assertions.

**A/B method.** Fresh seeds 41000..41059 (never used before; the ledger had 7001 and 9101..9110), `game_index` = offset,
per-job `"flags"` in ONE manifest per pool, `--game-log-dir` (+ `MTG_DUMP_UNITS=1` per-game units, `MTG_BOTTOM_TRIAL_TRACE=1`).
Settings: **d3 b10, `ignore_play_profile`** -- the deck has NO profile yet (`decks/Recursion/` holds only the decklist),
so d3 b10 (the I5 sanity setting) is its play setting today. Binary `i6/bin-ab/mtg` = `a3ae8500c`'s source (built before
the test-only edit), `MTG_PGO=0`, `MTG_RSS_CAP_GB=12`. Box contended throughout (load ~32 on 24 cores; other sessions'
builds and batches), so ms is indicative only; units are deterministic.

**Memory forced two pools (a deviation from one pooled run, stated):** the buckets-OFF, all-OFF and cast-prune-OFF arms
exceed the 12 GB cap with 2-3 of their games in flight (the first single-pool launch died in 7 min at 13.3 GB with three
`rec_nobuckets` games running; cast-prune-OFF games gi 18 + gi 21 together re-aborted five resumes in a row). So: a LIGHT
pool (7 Recursion arms + Hinata, 3 threads) and then a HEAVY pool (buckets-OFF and all-OFF at 30 games, cast-prune-OFF at
60, plus a base-at-b20 diagnostic arm and the 7-deck identity jobs, 2 threads), both with `--resume` partials and a
driver that replays the games in flight at an RSS abort ALONE at 1 thread (`skip_games` in the main job; results merged).
`rec_nom2` gi 16 exceeds 12 GB even ALONE (unplayable under the cap), so that arm has n = 59.

| Arm (d3 b10) | n | won | avg | diff vs base | sd | se | better / worse / same | units / game | real-game units / game | ms (sum) |
|---|---|---|---|---|---|---|---|---|---|---|
| **rec_base (all five ON)** | 60 | 59 | 6.4500 | -- | -- | -- | -- | 556,535 | 195,453 | 2,767,574 |
| rec_nom2 (`M2_KROVIKAN` OFF: full main 2) | 59* | 59 | 6.1356 | **-0.3220** | 0.819 | 0.107 | 20 / 7 / 32 | 1,008,704 | 380,406 | 3,968,545 |
| rec_noentomb (`ENTOMB_RESTRICT` OFF) | 60 | 59 | 6.4500 | +0.0000 | 0.611 | 0.079 | 7 / 9 / 44 | 827,406 | 301,839 | 3,659,971 |
| rec_nowaves (`CONFLAG_WAVES` OFF) | 60 | 59 | 6.4500 | +0.0000 | 0.184 | 0.024 | 1 / 1 / 58 | 627,963 | 222,276 | 2,082,367 |
| rec_anylife (base + Q22 amendment ON) | 60 | 59 | 6.4333 | -0.0167 | 0.225 | 0.029 | 2 / 1 / 57 | 524,913 | 189,842 | 2,506,221 |
| rec_horror (base + Horror re-solve ON) | 60 | 59 | 6.4500 | 0 (same digest) | 0 | 0 | 0 / 0 / 60 | 556,527 | 195,456 | 2,469,984 |
| rec_nocastprune (`CAST_PRUNE` OFF; heavy pool) | 59* | 57 | 6.4915 | +0.0339 | 0.946 | 0.123 | 16 / 16 / 27 | 948,276 | 322,773 | 4,119,026 |
| rec_base_b20 (diagnostic: base at b20; heavy pool) | 60 | 60 | 6.3833 | -0.0667 | 0.406 | 0.052 | 5 / 2 / 53 | 827,199 | 267,799 | 4,352,654 |
| rec_nobuckets (`DISCARD_BUCKETS` OFF; heavy pool) | 3** | 2 | 8.0000 | +1.3333 | 1.528 | 0.882 | 0 / 2 / 1 | 1,789,561 | 1,001,454 | -- |
| rec_alloff (all five OFF; heavy pool) | 0** | -- | -- | -- | -- | -- | -- | -- | -- | -- |

(** the buckets-OFF arms did not finish: gi 1 of rec_nobuckets ran 34 min ALONE at 1 thread (up to 6 GB) without
finishing, after aborting two 2-thread attempts at 13+ GB; the arm was stopped at 21:00 UTC with 3 games done (base on
the same 3: 6.67 avg, 0.98M units/game) and all-OFF never started. * n = 59: the one game that exceeds 12 GB alone is excluded from both sides of the pairing. Unwon games count as
turn 9. "real-game" = game units minus its bottom-trial units; 15 of 60 games mulligan with bottom trials, 129 trials, ~64% of
every arm's units.)

Artefacts (build volume, regenerable): `build/scratch/claude/recursion/i6/ab/` -- `manifest.json` (light),
`manifest_heavy.json`, `heavy2.py` (the rescue driver), `logs-light/`, `logs-heavy/` (`.wins` / `.units` / partials),
`traces-light/`, `traces-heavy/` (per-game JSON), `analyze.py` / `hog.py` (the tables), `../tools/firstdiv.py`,
`gdiff.py`, `bapicks.py` (divergence and Buried Alive picks); census in `i6/census/`, Horror replays in `i6/horror/`.

### Per-lever root causes (evidence for the USER; no lever was turned off)

Method: for every arm with games faster than base, the per-game traces (`--game-trace-dir`, both arms, same seed and
game index) were compared: the first divergence, and whether the faster line contains an action the lever forbids
(clause named) or only actions the lever permits (search noise or search modelling).

- **`MTG_RECURSION_M2_KROVIKAN` (main 2 = lethal Krovikan sacrifices only): OFF is FASTER, -0.322 turns (20 better / 7
  worse / 32 same, se 0.107, t ~ -3.0), at 1.81x units (1.95x real-game units).** The only lever with a clear quality
  cost. Mechanism: with the full second main the deck uses main 2 in 28 of 29 traced games -- casting sorcery-speed draw
  and burn spells there (Reunion, Buried Alive, Fateful Showdown + the drawn land, Firestorm, Conflagrate). Those casts
  are themselves permitted in main 1 under the lever (no combat interaction: no attackers in these lines), and in every
  traced faster game (10 of 10 inspected, gi 33-59) the FIRST divergence is a main-1 choice on T1-T3 (Ivory Tower or not,
  which land, Looting vs Firestorm) that the lever permits. So the faster line is not one the lever forbids action by
  action; what the lever removes is the second SEARCH ROOT per turn (a fresh decision with its own budget after main 1's
  draws are known), and the turn model inside the rollouts that has it. It is NOT raw budget: base at b20 (1.49x units) gains only -0.067
  (5 / 2 / 53), and the full main 2 at b10 still beats base-at-b20 by -0.254 (se 0.112, 20 / 7). Leading hypothesis (not
  verified): the restricted main 2 also shapes the TURN MODEL the rollouts value future turns with, so every root's
  valuation of "do X now" is made against weaker future turns; the full main 2 re-plans each turn once main 1's draws
  are known. The USER's rationale ("do
  everything first main and only the sacrifice in the second main") assumed main 2 adds nothing but the sacrifice; the
  measurement says it adds a turn's re-plan. Clause: "Main 2 is searched only while a battlefield Krovikan has something
  to sacrifice ... offers only Krovikan's sacrifice activations ... and the pass."
- **`MTG_RECURSION_ENTOMB_RESTRICT`: OFF = +0.000 (7 better / 9 worse / 44 same, se 0.079) at 1.49x units.** Of the 7
  faster games, 6 contain a Buried Alive pick the rule forbids: gi 18 (Krovikan, Master, Master with a Squee left: "Master
  stands in for Squee only when no Squee is left"), gi 19 and gi 37 (Cavalier of Flame picked, top card not Squee/Master:
  "Every pick must be able to return ... the top card must be Squee or Master"), gi 28 and gi 45 (Krovikan-heavy /
  Master-heavy splits against the balance: "pick toward K = S"), gi 33 (Krovikan + Master, two cards, with Squees left);
  gi 41 picked the same package the rule picks (noise). But every first divergence is on T1-T3, BEFORE the Buried Alive
  cast (the rollouts' picks change the root values), and the 9 slower games mirror them: no net effect. The rule is
  quality-neutral and saves a third of the units.
- **`MTG_RECURSION_CONFLAG_WAVES`: OFF = +0.000 (1 / 1 / 58, se 0.024) at 1.13x units.** A re-pricing: complete at an
  unlimited budget, and at b10 it changes 2 games of 60 by one turn each way. Keep.
- **`MTG_RECURSION_CAST_PRUNE`: OFF = +0.034 (16 / 16 / 27, se 0.123) at 1.70x units (n = 59: gi 18 exceeds 12 GB even
  alone with the prune off, the Firestorm pending-target width of Q26).** Of the 6 traced faster games, 4 cast a recurring
  creature the prune forbids (gi 40 Squee + Master T4, gi 50 Krovikan T4, gi 54 Master T3, gi 58 Master T4, all with the
  opponent at 20: "Master of Death and Krovikan Horror are cast only in the finishing situation"); gi 38 and gi 59 cast
  none (noise). The traced SLOWER games also cast them (gi 47, 48, 53, 55), so casting creatures early is a wash on
  average. The base arm casts NO recurring creature in 60 games: the finishing situation (opponent <= 6 AND no engine)
  never arose.
- **Q22 amendment `MTG_RECURSION_CAST_PRUNE_ANY_LIFE` (ON vs base): -0.017 (2 better / 1 worse / 57 same, se 0.029) at
  0.94x units.** Both faster games are the amendment's own mechanism: gi 40 (Master cast T4 at opponent 20, win T5 vs
  T6) and gi 54 (Master T3 + Krovikan T4, T6 vs T7) -- the same two games the prune-OFF arm wins faster, so the amendment
  recovers them at LOWER cost than turning the prune off. The slower game (gi 10, T7 -> T8) has no recurring cast at all;
  its first divergence is the T1 land drop (search noise). It casts a recurring creature in 4 games (5 casts).
- **`MTG_RECURSION_HORROR_RESOLVE` (ON vs base): identical play on all 60 games (same job digest), units -481 in total.**
  Inert under the I5 rules (below).
- **`MTG_RECURSION_DISCARD_BUCKETS`: OFF is WORSE and intractable here.** 3 finished games: +1.33 (0 better / 2 worse:
  gi 2 T6 -> unwon, gi 3 T7 -> T8), 1.83x units per game, 2.9x real-game units, and gi 1 did not finish in 34 min alone
  (the complete discard lists of Q26). I5's 6-game sanity agrees in sign (buckets OFF 7.00 vs 6.33). No buckets-OFF game
  was faster than base, so there is no forbidden-line case to root-cause; the I5 note stands (its one faster game, seed
  9102, was search noise). The all-OFF arm could not be measured on this box under a 12 GB cap.

### Cost vs Hinata (task 4; same light pool, units deterministic)

Hinata ran in the SAME light pool at its suite shapes (`ignore_play_profile`, its profile + keep table + value leaf,
seeds 41000..41059). Hinata plays no bottom trials (keep table). Recursion has no keep table, so every mulligan plays
its bottoms as full trial games; the USER bar excludes that.

| | units / game (all) | bottom-trial units | REAL-game units / game | ms / game (all, contended) |
|---|---|---|---|---|
| Recursion base (all five rules ON), d3 b10 | 556,535 | 64.9% (15 games, 129 trials) | **195,453** (median 137,832) | 46.1 s |
| Hinata d3 b10 | 65,412 | 0 | 65,412 | 10.2 s |
| Hinata d5 b30 (its max suite shape) | 105,076 | 0 | 105,076 | 15.2 s |

**Real-game ratio: 2.99x Hinata at the same shape (d3 b10), 1.86x Hinata's max shape (d5 b30). The 0.65x bar is NOT met**
(it needs <= 42.5K units/game at d3 b10, or <= 68.3K against d5 b30). By wall time the real game is ~16 s/game
(Recursion's units cost 0.083 ms each vs Hinata's 0.144-0.155 ms: cheaper nodes), i.e. ~1.6x / ~1.07x Hinata; also over
the bar either way. Nothing about mulligans, keep policy or play settings was changed.

**Where the real-game work goes** (`MTG_TURN_CENSUS`, the three heaviest real games, single-threaded, reproduce the batch
exactly: gi 55 721K units, gi 3 634K, gi 31 491K): the cost is in a handful of DECISIONS that overrun the 9,000-unit
decision budget 12-28x, on T3-T6:
- `plan_price` (the plan-list build price, `DecisionProvider::PlanListPricePer`; billed by the cast-discard package axis
  and the plan-list pricing) owns 84-98% of the T5/T6 decisions that end with only 4-13 root candidates (gi 55 T5 249K
  units, gi 3 T6 164K, gi 31 T6 183K): millions of plans materialised and priced for a menu that folds to a dozen. Lead:
  the whole-hand discards' searched graveyard order (kind 3, Fateful Showdown / Collective Defiance wheel, Q24) on 8-10
  card hands with several Krovikans and Squees, or the Firestorm / Conflagrate X packages; not yet pinned to one site.
- `la_cand` / `rollout_step` on T2-T4 roots with 27K-76K candidates (gi 55 T4 76,431 candidates / 169K units, gi 31 T4
  73,474 / 148K).
- The real-game cost is broad, not a tail: the top 5 games are 23% of real-game units.
So the next perf step is to pin `plan_price` per site on those decisions (sound folds only) -- it is per-decision waste,
not a few pathological games.

### I4 leftovers

- **(a) Krovikan Horror mid-turn re-solve (I4 Q16):** re-offered as `MTG_RECURSION_HORROR_RESOLVE` (default OFF) and
  measured in the pool: **identical play on all 60 games** (same job digest as base). I4's two losses (seed 9101 gi 0,
  seed 9103 gi 2) were replayed singly on this tree with the lever on and off: identical game logs (T6 and T5, both
  wins). Root cause of the inertness: the re-solve needs a Krovikan sacrificed (or uncovered) mid-plan, and under the I5
  cast prune a Krovikan is never on the battlefield (0 recurring casts in 60 base games) and main 2 is the restricted
  sacrifice-only main. So the d8 b0 recovery check has nothing to recover on this tree; I4's losses came from the I4-era
  full search, not from anything still reachable. It could become live again only if Krovikan casts are admitted more
  often (the Q22 amendment casts one Krovikan in 60 games; prune OFF casts several) -- not measured in combination.
- **(b) Master of Death surveil bin-order twins (Q17):** not built. Under the cast prune Master is cast 0 times in 60 base
  games (3 times with the Q22 amendment), and an order difference needs >= 2 binned cards one of which is a Krovikan
  that is not then covered. The exact shape also cannot be decided at enumeration (the binned cards are unknown until
  the surveil resolves: sizing the twins off them would be clairvoyant), so it belongs inside TopDispositionCandidates
  (shared core, every deck's scry/surveil). Cost/benefit says leave it owed.

### Byte identity

Binary `a3ae8500c` (the two new levers default OFF, the trace fix), pooled inside the heavy batch (2 threads, `MTG_PGO=0`,
`--game-trace-dir` on): Gods, Spirits, Goblins, Landfall Elementals, Last Stand, Creature Burn, Melira Pod, 8 games each
at seed 7001 -- every job line (played / avg / digest / units) equals I5b's (`7701eee96`), and all seven `.wins` files are
byte-identical. (Also shows that tracing does not move play.)

### USER questions (I6; defaults in effect, nothing blocked)

28. **Main 2 (`MTG_RECURSION_M2_KROVIKAN`, your rule): measured WORSE.** With the full second main (lever OFF) the deck
    wins -0.322 turns faster on 59 paired held-out games (20 better / 7 worse, se 0.107), at 1.81x the units. Giving the
    shipped rule the same extra budget instead (base at b20: 1.49x units) buys only -0.067, and the full main 2 still
    beats it by -0.254 (se 0.112): the gain is not budget. The deck uses the full main 2 in 28 of 29 traced games for its
    sorcery-speed draw / burn spells; every faster game first diverges at a main-1 choice the rule permits, so what your
    rule removes is the second searched decision per turn (a re-plan once main 1's draws are known, and the rollouts' turn
    model that has it), not an action. Proposed amendment (not built, not measured): open the full main 2 also when main
    1 drew cards this turn (a new-options trigger, like the engine's draw breakpoints), keeping it restricted otherwise.
    Default: your rule stays ON unchanged. Do you want the amendment built and measured, or the full main 2 restored?
29. **Q22 amendment (`MTG_RECURSION_CAST_PRUNE_ANY_LIFE`, built, default OFF): -0.017 (2 better / 1 worse / 57 same,
    se 0.029) at 0.94x units.** Both gains are the amendment's mechanism (an early Master of Death attacker with no
    engine left, gi 40 and gi 54) and are the same two games the prune-OFF arm wins faster; the one loss is search noise
    (no creature cast in it). Small sample of effect (4 games cast a recurring creature). Default: OFF (your rule as
    written). Turn it on?
30. **Cast prune (your rule):** OFF = +0.034 (16 / 16), 1.70x units, and one game (gi 18) exceeds 12 GB with the prune
    off. Neutral in quality, large in cost. Default: ON (no change). INFO.
31. **Buried Alive restrict (your rule):** OFF = +0.000 (7 / 9), 1.49x units; 6 of the 7 faster games contain a pick the
    rule forbids, mirrored by the slower ones. Neutral in quality, a third cheaper. Default: ON. INFO.
32. **Conflagrate X waves:** OFF = +0.000 (1 / 1), 1.13x units. Default: ON. INFO.
33. **Discard buckets (your rule):** OFF is worse on the 3 games that finished (+1.33) and not runnable (a single game
    past 34 min / 6 GB). Default: ON. INFO.
34. **Cost gate: Recursion does NOT meet the 0.65x real-game bar** (2.99x Hinata at d3 b10, 1.86x Hinata's d5 b30, real
    game only, all five rules ON). Per the suite rule this makes getting under the bar the first goal before the
    generators; the census points at `plan_price` (plan-list pricing in the cast-discard package axis) on T5/T6 decisions
    that fold to 4-13 candidates, and 27K-76K-candidate roots on T2-T4. Default: next integrator does sound perf work
    there; no mulligan / keep / play-setting change. INFO unless you want a different order.
35. **Krovikan Horror re-solve (Q16) and Master surveil bin twins (Q17):** both are inert or unreachable under your cast
    prune (0 Krovikan / Master casts in 60 base games; the re-solve lever changes no game). Default: the re-solve stays
    behind its default-OFF lever (it may matter if Q29 or Q28 make Krovikan casts / main-2 sacrifices common); the bin
    twins stay owed. Say if you want either closed instead.
36. INFO: memory. The buckets-OFF, all-OFF, cast-prune-OFF and main-2-OFF arms cannot run three games at once under a
    12 GB cap, and two games (main-2-OFF gi 16, cast-prune-OFF gi 18) exceed 12 GB ALONE. Every USER rule therefore also
    acts as a memory guard on this deck; the latent widths behind them (complete discard lists, Firestorm pending targets,
    the full main 2) remain and would need exact folds before any of those rules could be relaxed.

## I7 integration (2026-12-25, integrator I7): Q28 mechanism, Firestorm fold, the USER's discard COUNT prune, cost

Commits (local, branch `recursion-analysis`, not pushed): `4ab9a58e6` (Firestorm opponent-creature fold + the discard
COUNT prune + the Q28 playout diagnostics + unit tests), `e082e1dd9` (Q28: `MTG_RECURSION_M2_WINDOW_FULL` lever + the
`MTG_RECURSION_DX_EXEC_M2` executor diagnostic), and this ledger. Every measurement: seeds 41000..41059, d3 b10,
`ignore_play_profile`, `MTG_PGO=0`, pooled `mtg --batch`, `MTG_RSS_CAP_GB=12`; paired by game; turn 9 = not won.

### USER rulings for I7 (verbatim, relayed by the coordinator 2026-12-25)

- "I think we could prune the number of cards discarded as well."
- "Essentially keep highly useful cards and pitch junk." "(or recurring cards of course)"
- "And for conflagrate go for lethal as usual."
- Revision 2 (the rule as built): a DISCARD-AND-DRAW (Cavalier of Flame's ETB) discards exactly |F u L| (count 0 only when
  F and L are both empty); a PURE-COST discard (Firestorm X, the Conflagrate flashback X) is offered only the smallest
  lethal X (when reachable) and |F| (the recurring cards; capped at Firestorm's legal targets). Not offered: the whole
  hand, |F u L| for a pure cost, a budget wave. Reunion / Looting stay fixed at 2; lethal promotion and
  DiscardBucketPick's card choice and graveyard order are unchanged.
- "we can play around with the prune and see what counterexamples we run into" (anticipated, NOT built unless a measured
  slower game shows it: with no engine left, pitching extra junk into a non-lethal burn spell).
- "Future 1v1 of course is different for Firestorm. There is it primarily used to torch the board and often you want to
  pitch additional junk and maybe even a useful card or two to do so."
- "As a side note we should allow hitting ourselves if the additional target + card speeds up lethal."
- "(in 1v1 games this is probably even more common to get the extra damage against all creatures)"
- On the life floor (life - X stays >= 1, or >= 2 while a fetch / shock payment is still needed): "Yes, of course.
  Generally I don't think it will be an issue, but perhaps in the most extreme of cases it would be."

### What was built

- **`MTG_RECURSION_COUNT_PRUNE`** (heurarm slot, USER-directed, **default ON**, =0 restores every count; human play
  keeps every count). `DecisionProvider::DiscardCountPrune` returns |F| and |F u L| from the bucket rule
  (`BucketSet`, iterated to a fixpoint on the post-discard hand size). Cavalier's per-plan package builder takes the one
  count; the cast-discard X loop offers the smallest lethal X and |F|.
  - **Goldfish scope.** The pure-cost Firestorm prune applies only while the opposing board is PASSIVE. The goldfish
    opponent spawns 4/4 tokens (numbers >= 500000, named "<P/T> Creature") from about T3, so "the opponent controls no
    creatures" is never literally true here; the gate is `castdiscard::OpponentBoardPassive` (every opposing creature /
    planeswalker is such a spawn). A real opposing creature keeps every X searched.
  - **Self-target.** The engine already allowed the controller as a Firestorm target (target class -1, legal while
    X < life); a test pins it (`FirestormTargetsLegal`). Under the prune a lethal X keeps self-targeting sets only while
    life - X >= the floor (1, or 2 while `LifeForManaPending`).
- **`MTG_RECURSION_FS_OPP_FREE`** (heurarm slot, sound, **default ON**): with a passive opposing board, the opponent's
  creatures are one interchangeable target class for Firestorm, and targeting US is offered only once every opposing
  creature is targeted (an exact dominance: in a goldfish a spawn has no effect, so hitting it or ourselves differs
  only in our life). In the gi 3 census 39.5% of all plans held such a dominated self-target set.
- **Q28 instruments (default OFF):** `MTG_RECURSION_DX_PLAYOUT_M2`, `MTG_RECURSION_DX_NO_PLAYOUT_M2` (the playout's
  post-combat main beyond the horizon), `MTG_RECURSION_DX_EXEC_M2` (env only: the executor plays a full searched main-2
  root while every search keeps the restricted model), and `MTG_RECURSION_M2_WINDOW_FULL` (the window's FUTURE simulated
  turns model a full main 2; the real turn and the playout keep your rule).
- Tests (`test_recursion_buckets.cpp`, section 6): the fold, the counts (f = 2, fl = 5; with the Squee's slot excluded
  0 / 3), Firestorm X menus ({2}; opponent at 1 -> {1}; no recurring card -> {0}; a real creature -> several X; lever off
  -> {0,1,2}), the Conflagrate flashback X ({0}; opponent at 3 -> {0,3}; with a Squee -> {1}), Cavalier's package (one
  size per hand: 3, or 2 when the plan also casts an Ivory Tower), the self-targeting lethal X and its life floor.
  `mtg-test-recursion` 66/66.

### Measurements (binary `4ab9a58e6`; Hinata at its suite shapes in the same pool)

| arm | n | avg | vs base | se | better/worse/same | units / game (all) | REAL-game units / game |
|---|---|---|---|---|---|---|---|
| base (I6 tree behaviour, fold + prune OFF) | 60 | 6.4500 | -- | -- | -- | 556,535 | 195,453 |
| + Firestorm fold | 60 | 6.4333 | -0.017 | 0.050 | 3 / 3 / 54 | 542,637 (0.98x) | 191,832 (0.98x) |
| + count prune (= shipped defaults) | 59 | 6.2034 | **-0.254** | 0.104 | 18 / 5 / 36 | 427,603 (0.76x) | **136,078 (0.70x)** |

The prune alone (vs the fold arm): **-0.237** (se 0.104, 19 better / 6 worse / 34 same), 0.78x units. rec_base is
byte-identical to I6's base on all 60 games. Real-game units exclude bottom-trial games (the USER bar); on the common
59 games base is 195,663 -> 136,078 = 0.695x. **gi 41 is excluded from the prune arm**: see the memory hazard below.

**Root cause of the prune's 6 slower games** (gi 15, 16, 22, 35, 36, 37, vs the fold arm): every one first diverges at a
T1 / T2 land or Ivory Tower choice -- no pruned decision is on the table there (no Firestorm, Conflagrate flashback or
Cavalier cast). The prune re-prices the later turns' lists, the budget-starved T1 search (most rollouts return "no win
by T8") re-ranks near-tied T1 plans, and the games then diverge by draws. None of the faster arm's lines in those games
used an X the prune forbids. **The USER's anticipated counterexample (extra junk into a non-lethal burn spell) did not
appear**; it was not built.

**Memory hazard exposed (gi 41, prune ON; pre-existing, not the prune's own site).** The game exceeds 4 GB alone
(12 GB with three others) in about 60 s. Stack sample: `castdiscard::ArrangementStream::Advance` <- the whole-hand site's
`DynOpts::Has` <- `AppendSubdecisionAxes` <- `BpDeriveContinuationList` <- `BpEnumEntryFor` <- `ApplyPlanLive` (the
EXECUTOR's breakpoint continuation list). State: T6, a 16-card hand under Reliquary Tower, the plan casts three
Faithless Lootings and Fateful Showdown is pending. The executor derives the continuation list with no decision budget
(`DecisionBudget() == nullptr`), so the package rank loop never cuts (`cd_b != nullptr && Exhausted()` is the only cut)
and walks EVERY observable graveyard order of the whole-hand discard (`dyn_more` keeps the loop going while any
whole-hand stream has another option). With ~10 name classes in the hand that is millions of arrangements, each with
its `visited_` / `keys_` / encoded-option entry. The prune only changed the trajectory into this state; the whole-hand
site is not pruned. Fix owed (lockstep-safe): the executor replay needs only the ranks up to the continuation the
search chose (the list is rank-major, so a budgeted list is a prefix of the complete one); a lazy replay bounded at that
rank removes the hazard without changing any list. Not built in I7.

### Cost vs Hinata (task 2 / Q34)

Hinata (re-run in the same pool; `.wins` and `.units` byte-identical to I6): d3 b10 65,412 units / game; d5 b30 105,076.

| | REAL-game units / game | vs Hinata d3 b10 | vs Hinata d5 b30 |
|---|---|---|---|
| I6 base | 195,453 | 2.99x | 1.86x |
| I7 shipped defaults (fold + count prune) | 136,078 | **2.08x** | **1.30x** |

**The 0.65x bar is still NOT met** (it needs <= 42.5K at d3 b10, or <= 68.3K against d5 b30). Byte identity: the seven
other decks (Gods, Spirits, Goblins, Melira Pod, Landfall Elementals, Last Stand, Creature Burn; 8 games each at seed
7001) are byte-identical to I6 in `.wins` and `.units`.

### Q28 -- the main-2 rule: mechanism

Decomposition (pre-I7 tree, vs I6 base; 59-60 games each):

| arm | what differs from your rule | vs base | se | b / w / s | units |
|---|---|---|---|---|---|
| rule OFF (I6) | full main 2 everywhere | -0.322 | 0.107 | 20 / 7 / 32 | 1.79x |
| full main 2 in the real game + window, none in the playout | | -0.288 | 0.103 | 24 / 8 / 27 | 1.89x |
| full main 2 ONLY in the playout beyond the horizon | | -0.117 | 0.101 | 12 / 7 / 41 | 0.94x |
| the executor plays a full main-2 root, every search keeps your rule (`DX_EXEC_M2`) | | **0.000** | 0.041 | 3 / 3 / 54 | 1.09x |

On the I7 tree (prune ON, vs the shipped defaults; 58-59 games):

| arm | vs shipped | se | b / w / s | real-game units |
|---|---|---|---|---|
| rule OFF | **-0.155** | 0.098 | 18 / 9 / 31 | 2.65x |
| `MTG_RECURSION_M2_WINDOW_FULL` (future window turns full, real turn + playout keep your rule) | -0.052 | 0.108 | 16 / 12 / 30 | 2.63x |

What this shows:
- The gain is NOT the leaf playout (I6's hypothesis): removing the playout's main 2 keeps almost all of it (-0.288),
  and giving the playout alone a main 2 buys a third (-0.117).
- It is NOT the extra real root either: the executor's full main-2 root changes nothing (54 / 60 same) because a main 1
  planned under your rule has already played everything.
- It is NOT the window's model of future turns: that lever costs as much as the full main 2 and buys -0.05.
- So the gain needs the CURRENT turn's main 2 both modelled and played: main 1 commits part of the turn and the rest is
  re-searched at a fresh root after combat. In the full-main-2 arm, 75 of the 90 turns with a main-2 cast had NO draw in
  main 1 (main-2 casts: Fateful Showdown 43, Conflagrate 16, Firestorm 13, Cathartic Reunion 13, Buried Alive 10,
  Faithless Looting 10, ...), so a "re-open main 2 after a main-1 draw" amendment (I6's proposal) would miss most of it.
  The faster games' first divergences are T1 / T2 land and Ivory Tower choices; under your rule the search skipped the
  T1 / T2 land drop in four of them (gi 4, 6, 9, 41; in gi 9 it kept 8 cards to discard Squee at cleanup).
- With the count prune ON the full main 2 is worth less (-0.155 vs -0.322) for 2.65x the real-game units.

Amendment the mechanism points to (NOT built, owed): keep everything in main 1 (your rule) but give the real turn its
second searched root, i.e. an executor RE-SOLVE inside main 1 after the first committed spell (the remainder re-planned
from the actual post-spell state), the way the engine already re-solves after a draw. It needs a breakpoint site in the
plan-continuation machinery (`PlanOpensBreakpoint`), which did not fit in I7. The window lever is the measured
alternative and is not worth its cost.

### Deferred 1v1 items (record; not built)

- **Firestorm as a board wipe.** The pure-cost Firestorm count prune is goldfish-only; against a real opposing board
  every X stays searched (USER: "Future 1v1 of course is different for Firestorm. There is it primarily used to torch
  the board and often you want to pitch additional junk and maybe even a useful card or two to do so."). The 1v1 rule
  for pitching extra cards into a board-wipe X is to be designed with the 1v1 work.
- **Self-targeting for the extra target.** In 1v1 the extra X from hitting ourselves matters against every creature,
  not just for lethal (USER: "(in 1v1 games this is probably even more common to get the extra damage against all
  creatures)"). The goldfish build only offers self-targeting inside the lethal X and above the life floor.
- `MTG_RECURSION_FS_OPP_FREE` is goldfish-only by construction (it needs every opposing creature to be a passive spawn).

### USER questions (I7; defaults in effect, nothing blocked)

37. **Count prune (`MTG_RECURSION_COUNT_PRUNE`, your rule, revision 2): -0.237 turns vs the same tree without it (se
    0.104, 19 better / 6 worse / 34 same on 59 games), 0.78x units, real-game cost 0.70x.** Every slower game first
    diverges at a T1 / T2 land or Ivory Tower choice that the prune does not touch (search noise); your anticipated
    counterexample did not appear. One game (gi 41) is unrunnable with it on (the executor-side memory hazard above,
    in a site the prune does not change). Default: ON as you directed. Keep it?
38. **Q28: the full main 2 still measures better, but by less: -0.155 (se 0.098, 18 / 9) at 2.65x the real-game units
    on the I7 tree.** The gain comes from re-planning the current turn's remainder at a second root (not the playout,
    not the extra executor root, not the window model). Proposed amendment within your rule: a main-1 re-solve after the
    first committed spell (not built). Default: your rule stays ON; the window lever stays OFF (-0.052 at 2.63x).
    Should the next integrator build the main-1 re-solve and measure it?
39. **Cost gate: Recursion is now 2.08x Hinata at d3 b10 (1.30x Hinata's d5 b30), down from 2.99x / 1.86x; the 0.65x bar
    is still not met.** Default: the next integrator continues sound perf work (the repeated enumeration of identical
    plan lists on T5/T6, the two-Firestorm cross products, the unbudgeted whole-hand order replay that blows gi 41);
    no mulligan / keep / play-setting change. INFO unless you want a different order.
40. INFO: `MTG_RECURSION_FS_OPP_FREE` (sound fold, default ON) measured -0.017 (3 / 3 / 54) at 0.98x real-game units. Its
    goldfish premise is "every opposing creature is a passive spawn" because the goldfish opponent does spawn 4/4
    tokens; any real creature turns it off.

### I7 verification

`mtg-test-recursion` 66/66 after each code change; the full `mtg-test` (built at `e082e1dd9`) 5,524 / 5,524 test cases,
3,908,068 assertions. No engine run of I7's is left running.

## I8 integration (2026-12-26, integrator I8): gi 41 memory hazard, cost, return-axis wave

### What was built

| commit | change | default |
|---|---|---|
| `d9823f763` | **gi 41 fix: record-playback probe package cap** (`MTG_PROBE_CD_CAP`, `MTG_PROBE_CD_CAP_N` = 20000; `TurnSolver::ProbeCdCapScope`). Plus an `MTG_AXIS_TRACE_DUMP=2` diagnostic that names the differing fields of a repeated printed plan line (print only). | ON (exact: see below) |
| `12de92d16` | `MTG_RECURSION_RETURN_WAVE` (heurarm `RECURSION_RETURN_WAVE`): the recursion return axis (Master of Death's upkeep return bits, Krovikan Horror's own-end-step bit) emits its non-default codes only while the decision budget is not `Exhausted()`. With no budget installed (unlimited) every code is emitted, so no line becomes unfindable. Unit test in `test_recursion_buckets.cpp`. | OFF (Q41) |

### gi 41 memory hazard: root cause and fix

Caught with `gdb -batch -ex "catch syscall exit_group"` on the RSS-cap exit. The caller is NOT the executor's own apply
(I7's reading). It is `apply_playback`'s record-playback PROBE in `AIEngine.cpp`, which runs `ApplyPlanLive` on a copy
under `CopyApplyIsolation`. The probe's caches start empty and no decision budget is installed. So every breakpoint
continuation list along the plan is re-derived unbudgeted, and the whole-hand discard-order site (Fateful Showdown,
16-card hand) walks every observable arrangement. I7's proposed "replay only the chosen prefix" fix is not exact:
the package axis output is NOT rank-major (bases first, then each plan's variants grouped, then sorted), so a
rank-bounded list is not a prefix of the complete one.

The fix: inside the probe only, the cast-discard package admission stops after `MTG_PROBE_CD_CAP_N` admitted packages
when no budget is installed. A probe that hits the cap reports it, and `apply_playback` then takes the playback
route: the real apply replays the search's recorded segments, which is the route that game already used whenever the
probe could not reproduce the plan. Where the old code completed without reaching the cap, play is unchanged. Any game
that reaches the cap died at the RSS cap on the old code. Real (non-probe) derivations are never capped.

Byte identity (bin `d9823f763`, against I7's run): Gods, Spirits, Goblins, Landfall Elementals, Last Stand, Creature
Burn, Melira Pod (8 games each), Hinata d3 b10 and d5 b30 (60 each): `.wins` and `.units` byte-identical. Recursion's
59 common games are identical, and the cap fired 7 times in the batch without moving any of them. **gi 41 now
completes: won T6, 407,853 units.**

### Count prune re-measured with gi 41 (60 games, shipped defaults)

Avg 6.200. vs the I7 fold arm: **-0.233** (se 0.102, 19 / 6 / 35). vs the I6 base: -0.250 (se 0.103, 18 / 5 / 37).

### Cost vs Hinata, interleaved (one pooled batch, one-game jobs alternating Recursion / Hinata / Recursion+wave; 41000-41059 d3 b10)

| arm | REAL-game units / game | vs Hinata d3 b10 (65,412) | vs Hinata d5 b30 (105,076) | CPU ms / game (incl. bottom trials) vs Hinata d3 b10 |
|---|---|---|---|---|
| shipped defaults | 140,608 | **2.15x** | 1.34x | 3.51x |
| + `MTG_RECURSION_RETURN_WAVE` | 111,494 | **1.70x** | 1.06x | 2.43x |

Shipped defaults and Hinata reproduce the identity run's units exactly. I7's 2.08x was over 59 games; gi 41 (407,853
units) accounts for the rise. **The 0.65x bar (<= 42.5K) is still NOT met.**

### Where the remaining cost is (census + profile, gi 37 / 15 / 31)

- CPU profile (Profile build, gi 37): flat. The top entries are operator new 3.2%, CollectActions 2.9%,
  BuildSimKeyBase 2.3%, ApplyPlanDirectBody 1.8%, BucketSet 1.8%. The cost is breadth, not a hot function.
- Census: gi 37 is 479,880 units over 7 decisions. plan_price 192,661, la_cand 171,406, rollout_step 54K,
  greedy_fallback 54K. T5 alone is 225K. Heavy decisions overrun the 9,000-unit budget ~25x, because every candidate at
  every nested `SolveWithLookahead` node pays its la_cand unit and its rollout.
- Axis trace (gi 37): the cast-discard package axis adds 0 variants (the buckets and the count prune collapse it).
  Lists are 32-1,808 plans (T5: 1,250 lists / 109,667 plans; T6: 2,168 lists / 229,161 plans). The largest T5 list is
  688 = 26 action sequences x 4 lands x 8. **The x8 is the recursion RETURN AXIS**: `MTG_TRACE=recursionaxis` shows
  24,787 base plans -> 155,203 with return codes (x7.3), mostly `master=2 horror=1` (8 codes per plan). The DUP-PRINT
  diagnostic confirms that the repeated lines differ only in those bits.
- The codes are live in the heavy states (a 13-card hand makes the cleanup discard certain, so Master in hand or in the
  graveyard really differs), so a sound fold buys little there. Hence the budget wave (`12de92d16`).
- Ruled out: the cleanup `discard_choice` (Recursion's `CleanupDiscardSearchWidth` is 1). Two-Firestorm orders are not
  an identity (the graveyard order differs).

### Return wave: quality (paired, 60 games, same batch)

vs shipped defaults: **-0.033 turns** (se 0.033, 3 better / 1 worse / 56 same), 0.79x real-game units.
- Faster: gi 22 (7 -> 6), gi 37 (7 -> 6), gi 46 (6 -> 5).
- Slower: **gi 55 (5 -> 6)**. First divergence is the T2 upkeep. The shipped arm declined Master of Death's return
  (a non-default code: Master stays in the graveyard), then played Sol Ring + Buried Alive and won T5. With the wave,
  that decline code was past the exhausted budget at that decision, so Master returned for 1 life; the line went Sol
  Ring + Faithless Looting and won T6. This is the cost a re-pricing is allowed to have: the line is still found at a
  larger budget.
- Caveat before any adoption: the enumeration and breakpoint caches do not key on budget exhaustion, so a list derived
  after the budget ran out can be served later in the same game at a point where the budget has room. Play stays
  deterministic per (deck, seed, depth, budget), but the cache capacity then shapes which codes are seen (the "caches
  must not change units" rule). Conflagrate waves share this shape. Check it before any adoption.

### Q28: now a defect hunt (USER ruling 2026-12-26; not started in I8)

USER, verbatim: "I consider it a bug if we have to open main 2 just to reconsider options." The re-plan lever is NOT to
be built. The question is why main 1's search does not find (or misvalues) the line a fresh post-combat search finds.
USER refinement, verbatim: "Unless it is truly something relevant to going after combat (like the Krovikan Horror
Sacrifice) it should be either considered by the original line or after a breakpoint. We often seem to use the second
main as a crutch to fix issues with our line or breakpoint handling." Each main-2 win is to be classed as (a) genuinely
post-combat (Krovikan sacrifice), (b) new information mid-main-1 (a breakpoint-handling defect) or (c) no new
information (a line enumeration / valuation defect), and (b) and (c) fixed at the source. USER: "I mean yes it is true that some variance is also expected from searching
lines differently, but this sounds like it is beyond that to me." So the main-2-OFF arm's SLOWER games are classified
the same way as the noise baseline (faster vs slower class counts side by side). This is first in line for the next integrator (`logs/recursion/i8-handoff.md`).

### Q28 defect hunt: first pass (I8, continued)

Classification of every main-2-casting turn of the rule-OFF arm (I7 `q28b` job `rec_nom2n`, 59 games) against the
shipped arm (I8 `ident` `rec_new`), by the USER's classes: (a) genuinely post-combat (Krovikan sacrifice), (b) a draw
in main 1 earlier in the same turn, (c) no new information in main 1. Games: 19 faster / 9 slower / 31 same.

| rule-OFF games | (a) | (b) | (c) | main-2-casting turns / game |
|---|---|---|---|---|
| faster (19) | 0 | 5 | 18 | 1.21 |
| slower (9, the noise baseline) | 0 | 0 | 6 | 0.67 |
| same (31) | 0 | 6 | 25 | 1.00 |

- No main-2 win is class (a): the rule-OFF arm never activated Krovikan in main 2 on these seeds.
- (b) appears only in the faster and same games (5 faster, 0 slower): gi 15 T6, gi 22 T6, gi 28 T6, gi 46 T4, gi 58 T4.
  In each, main 1 cast Faithless Looting (or Showdown + Looting), drew, and main 2 then cast Showdown / Firestorm /
  Buried Alive. That is the breakpoint-after-draw case.
- (c) is mostly an EMPTY main 1 followed by the whole turn in main 2. **Fateful Showdown is in 17 of the faster games'
  main-2 casts** (3 in the slower games). The faster-only combinations are "Showdown, then a follow-up":
  - Showdown + Conflagrate (gi 7 T6, gi 25 T6);
  - Showdown + Firestorm (gi 42 T5, gi 54 T5);
  - Showdown + Looting (gi 14 T5);
  - Showdown x2 (gi 6 T6);
  - Showdown + Ivory Tower x2 (gi 41 T4);
  - Showdown + Sol Ring (gi 58 T6).

  Showdown discards the hand and draws that many. So the follow-up needs either the card just drawn or a flashback of
  a card Showdown just discarded (Conflagrate). In main 1 that line needs Showdown's draw to open a breakpoint whose
  continuation list holds the follow-up. Those turns are really (b) INSIDE the line, not "no new information".
  Leading hypothesis for I9: the post-Showdown continuation (in particular Conflagrate flashed back after Showdown
  discarded it) is missing from, or ranked out of, main 1's breakpoint list. The enumerator's same-main flashback
  covers a Conflagrate discarded as a COST (Firestorm, Conflagrate, Reunion); Showdown discards it as an EFFECT.
- The first divergence is T1 / T2 in 15 of the 19 faster games, before any main-2 cast. `MTG_FS_ROOT_DUMP=1` on gi 25
  T1, d3 b10:
  - The two arms scan the same 6 plans.
  - In the rule-OFF arm, "Mountain, pass (main 2: Firestorm X0)" tails at win T6, but "Mountain: Firestorm X0" (the
    same end-of-turn state) tails at 9 (no win).
  - In the shipped arm every tail is 9.
  - At an unlimited budget the rule-OFF arm's deepening passes give both plans T6 in one pass, while the shipped arm
    never gets below T7.

  So the T1 gap is not the current turn's main 2. It is the FUTURE turns' main-2 lines (the window), i.e. the same
  Showdown-follow-up lines that main 1 cannot express. That fits I7's finding that the gain needs the main-2 lines both
  modelled and played.

### Cache invariance of the budget waves (I8, continued; coordinator task)

Rule: caches must never change units or a decision. Bin `12de92d16`, 41000-41029, one-game jobs, each config compared
with the default-cache run:

| config | shipped defaults | + RETURN_WAVE | count prune OFF (Conflagrate waves live) |
|---|---|---|---|
| every plan memo off (`MTG_NO_BP_ENUM_CACHE=1 MTG_ENUM_MEMO=0`) | 30 / 30 identical | 30 / 30 identical | 29 / 30; gi 6 same play, **+102 units with caches on** |
| small caches (`MTG_PLAN_CACHE_KB=256 MTG_ENUM_MEMO_CAP=64`) | 30 / 30 | 30 / 30 | 30 / 30 |

- Both waves read the budget through `SearchBudget::Exhausted()`, which the existing `MTG_CACHE_READ_GUARD` already
  tracks:
  - a derivation that read `Exhausted()` == true is never stored (`read_cut`);
  - a stored entry that read the budget is refused once the context reads cut (`ContextCutNow`).
  So a list built after exhaustion is not served where budget remains, and the reverse is refused too. The caveat I8
  raised earlier is already handled by the engine.
- The gi 6 diff is NOT the waves. With count prune OFF **and** `MTG_RECURSION_CONFLAG_WAVES=0` the same game still
  reads 1,891,225 units with caches on vs 1,891,123 off, with identical play. So a pre-existing cache-units dependence
  sits in a path only the count-prune-OFF menus reach (shipped play does not move: shipped defaults are invariant
  above). Owed: localise it (`MTG_BP_ENUM_VERIFY`, `MTG_PLAN_CACHE_COST_VERIFY` on gi 6 with
  `MTG_RECURSION_COUNT_PRUNE=0`).
- **The Conflagrate waves are unreachable under the shipped count prune.** In `CollectActions` the wave test is the
  `else` branch of `cp_count >= 0`, and the count prune answers for every autonomous flashback X while the buckets are
  live. The waves act only with the count prune OFF or the buckets not live.

### USER rulings after I8's measurements (2026-12-26, verbatim; to be built by I9)

- "Why have a return choice? Just heuristically prune that and always bring them back."
- "Naturally we should not bring Master of Death back if it would kill us, but that is pretty much it." (the USER's
  only guard: Master's 1 life is not paid at life 1)
- "Same with Squee of course."

The always-return prune (Master, Krovikan, Squee; default ON, human play keeps the choice) supersedes
`MTG_RECURSION_RETURN_WAVE`, which stays default OFF. **Q41 is withdrawn.**

### USER questions (I8; defaults in effect, nothing blocked)

41. WITHDRAWN (superseded by the USER's always-return prune). Was: **`MTG_RECURSION_RETURN_WAVE` (agent proposal, a budget re-pricing, complete at unlimited budget): -0.033 turns (se
    0.033, 3 / 1 / 56) at 0.79x real-game units (Recursion 2.15x -> 1.70x Hinata d3 b10).** The one slower game is a
    Master decline that the spent budget postponed. Default: OFF until you decide; the cache-keying caveat above gets
    checked before any adoption. Adopt it?

### I8 verification

`mtg-test-recursion` 68/68 (13,621 assertions) after each code change; full `mtg-test` (built at `12de92d16`) 5,526 / 5,526
test cases, 3,908,336 assertions. No engine run of I8's is left running.

## I9 integration (2026-12-26, integrator I9): always-return prune, cache-units fix, Q28 playout continuation (refuted)

Every measurement: seeds 41000..41059, d3 b10, `ignore_play_profile`, `MTG_PGO=0`, pooled `mtg --batch` of one-game jobs,
`MTG_RSS_CAP_GB=12`; paired by game; turn 9 = not won. Scratch: `build/scratch/claude/recursion/i9/`.

### USER rulings for I9 (verbatim)

- "Why have a return choice? Just heuristically prune that and always bring them back."
- "Naturally we should not bring Master of Death back if it would kill us, but that is pretty much it."
- "Same with Squee of course."

### Always-return prune (`5769747dd`)

`MTG_RECURSION_ALWAYS_RETURN` (heurarm `RECURSION_ALWAYS_RETURN`, USER-directed, **default ON**; =0 restores the searched
may). New hook `DecisionProvider::AlwaysTakesSelfRecursionReturns` (Recursion: lever on and autonomous; human play and
`MTG_UNPRUNED` keep the choice). Under it the recursion return axis emits no Master / Krovikan codes, the resolution
ignores the decline / accept pin bits, and Krovikan Horror returns at OUR end step even when a cleanup discard follows.
- **The USER's guard** ("Naturally we should not bring Master of Death back if it would kill us"): Master's 1 life is not
  paid at life 1. That was already the resolution's default (`PerformUpkeepSelfReturn` pays only while life > cost), so
  the guard needs no new code; a unit test pins it.
- **Squee** was already always returned (a dominance fold in `PerformUpkeepSelfReturn`, flag independent: Squee's may was
  never a pin). The flag does not change Squee; a unit test pins "returned with the lever on and off".
- `MTG_RECURSION_RETURN_WAVE` is superseded and stays default OFF (with the prune on, the axis has no code left to wave).
- Tests (`test_recursion_buckets.cpp`): the axis emits no code (and emits them again at =0); Master's decline bit is
  ignored, life 1 keeps it, life 2 pays to 1; Krovikan returns at our end step with 7 cards in hand (=0: declines);
  Squee returns either way. The I8 RETURN_WAVE test now pins the prune off. `mtg-test-recursion` 69/69.

| arm (one pooled batch, interleaved with Hinata d3 b10) | avg | vs shipped | se | better / worse / same | REAL-game units / game | vs Hinata d3 b10 (65,412) | vs Hinata d5 b30 (105,076) |
|---|---|---|---|---|---|---|---|
| shipped before I9 (prune =0) | 6.2000 | -- | -- | -- | 140,608 | 2.15x | 1.34x |
| **+ always-return (new default)** | **6.1667** | **-0.033** | 0.047 | 5 / 3 / 52 | **102,953 (0.73x)** | **1.57x** | **0.98x** |

The =0 arm is byte-identical to I8's shipped run (`.wins` and `.units`, all 60 Recursion games and Hinata). The 0.65x bar
(<= 42.5K real-game units / game at d3 b10) is still NOT met.

**Every slower game, root-caused:**
- **gi 55 (5 -> 6): the coordinator's hypothesis is REFUTED, but the game is a real counterexample.** After T1 the
  graveyard was [Bloodstained Mire, Krovikan Horror, Master of Death, Faithless Looting]: Master did sit directly above a
  Krovikan, but that Krovikan had already returned at T1's end step in both arms, so returning Master at the T2 upkeep
  stranded nothing. The real mechanism: at the T2 upkeep the hand was 8 with no Reliquary Tower in play. The searched
  arm declined Master (life 17), played Sol Ring + Buried Alive and won T5. The prune returned Master (life 16), the hand
  stayed over 7, and Master was the T2 cleanup discard -- 1 life paid to put Master back on top of the graveyard, and the
  T2 line changed to Sol Ring + Faithless Looting; won T6. Counterexample: **returning Master is dominated when the hand
  is already at the maximum and no maximum-hand-size permanent is out** (the returned card, or another, is discarded at
  that turn's cleanup). Not built (USER: no exception unless asked) -- Q42.
- **gi 0 (6 -> 7): the opening hands differ.** The bottom pick is chosen by playing each candidate bottom out at play
  settings, and the prune changes those trial games (play, not the mulligan policy). From the different hand the games
  diverge at the T1 land.
- **gi 24 (5 -> 6): a T2 main-1 re-ranking.** The searched arm cast Cathartic Reunion pitching Squee + Master; the prune
  arm played a land and cast it at T3. No return decision was played differently (both arms returned Master at the
  next upkeep). The axis's Master codes were in the searched arm's T2 list (Master in hand), so the list shrank and the
  budget-starved T2 ranking moved -- the I7 shape.
- Faster: gi 15, 22, 37, 41, 46 (first divergence T1-T3, by the same re-pricing).

### Cache-units dependence: found and fixed (`d69358676`)

I8's open item: gi 6 with the count prune OFF (and the Conflagrate waves off) played the same game with +102 units
when the enum memo was on (`MTG_ENUM_MEMO=0` gave the low number; `MTG_NO_BP_ENUM_CACHE` and `MTG_PLAN_PRICED_LEDGER`
did not matter). Localised with `MTG_PRICED_TRACE_UNITS` over the first differing decision (a bottoming trial, T3):
- The memo-on run paid ONE extra charge, `plan_price` n=102, for a 408-plan main-1 list that the memo-off run never
  built. The memo itself never hit (`[enum-memo] hits=0`), so the extra list was a RE-SOLVE, not a cache answer.
- Cause: `cachecharge::Scope::Done` decided its own entry's storability with the COUNTED `SearchBudget::Exhausted()`. On a
  spent decision budget that bumps `budgetbind::t_reads` and `t_binds`. The rollout m1 memo refuses to store a solve
  under which `t_binds` moved, so with the enum memo on (whose miss path runs a Scope) that memo dropped a rollout main 1
  it stored with the memo off; the next visit re-solved it and paid the list price again. An inner cache's own
  bookkeeping decided an outer cache's storability, and so the game's units followed the inner cache's switch.
- Fix: `Done()` reads `ExhaustedQuiet()` (dec_cut / gr_cut decide only whether THIS entry is kept, never what was
  returned), and the enum memos' store gates read the priced ceiling quietly (`PricedExceededQuiet`) for the same
  reason. No lever: it is a correctness fix (caches must not change units, USER 2026-10-30). Unit test
  `CacheChargeDoneQuietForTest` (a Scope that charged a spent budget closes with no read and no bind counted).
- Validation (bin = the fix): count prune OFF, 41000-41029, **30 / 30 games identical (units and turns) with every plan
  memo off** (gi 6 included). Shipped defaults vs the always-return commit: the 7-deck identity set (Gods, Spirits,
  Goblins, Landfall Elementals, Last Stand, Creature Burn, Melira Pod; 8 games each) and Hinata d3 b10 / d5 b30 (60 each)
  **byte-identical**; Recursion 58 / 60 identical, **gi 30 and gi 40 same play with fewer units** (897,798 -> 897,639;
  408,805 -> 408,527): the same dropped-entry re-solve, now stored. It is generic engine code, so other decks can move
  the same way (fewer units, same play) on games outside the identity set.

### Q28: the playout continuation hypothesis -- REFUTED, reverted

I8's lead: beyond the horizon a greedy playout turn's continuation after any non-self-return breakpoint is EMPTY, so a
playout never uses a card drawn that main, and under the USER's rule nothing (no main 2) recovers it. Built as "the
playout's HorizonLeaf greedy plays the continuation of every breakpoint class" (beyond the horizon only; an A/B hatch),
measured in one pooled batch (always-return on, 60 games, + Hinata d3 b10):

| comparison | mean | se | better / worse | real-game units / game |
|---|---|---|---|---|
| main-2 OFF vs the rule, before (always-return commit) | **-0.203** | 0.076 | 15 / 4 | 171,529 vs 102,953 |
| the rule: continuation patch vs before | **+0.100** | 0.074 | 4 / 10 | 126,942 vs 102,953 (1.23x) |
| main-2 OFF: continuation patch vs before | +0.017 | 0.051 | 4 / 5 | -- |
| main-2 OFF vs the rule, with the patch | -0.300 | 0.076 | 18 / 2 | 159,786 vs 126,942 |
| Hinata d3 b10: patch vs before | +0.017 | 0.017 | 0 / 1 | -- |

Worse and dearer for the rule, no effect on main-2 OFF: the gap WIDENED. Reverted (not committed). With always-return the
gap is -0.203 (I8, before always-return: -0.155).

**Where the T6 line actually comes from (gi 25, T1, `--budget-ms 0`, `MTG_FS_ROOT_DUMP=1`; deterministic):**

| arm | best T1 tail | note |
|---|---|---|
| the rule | 7 | every land plan 9 at d3 b10; "(defer)" (no land, nothing) reads 8 there, which is why the shipped T1 skips its land drop and discards Ivory Tower at cleanup |
| main-2 OFF | 6 | |
| the rule + `MTG_RECURSION_DX_PLAYOUT_M2` | 7 | |
| the rule + `MTG_RECURSION_M2_WINDOW_FULL` | 6 | |
| the rule + the continuation patch (d3 b10) | 8 | |

`MTG_FS_ROOT_DUMP_SIM` on the rule and on WINDOW_FULL (same root, unlimited):
- Under the rule the playout plays NO post-combat main (0 playout main-2 lines). Under WINDOW_FULL it plays 186,465:
  **WINDOW_FULL also opens the playout's main 2** for rollouts launched from a window turn, so its I7 measurement
  (-0.052) was window + playout, not the window alone as its description says.
- Of the 105 rollouts that win T6 under WINDOW_FULL, 47 end with a main-2 `Conflagrate(x9)` FLASHBACK (the one read in
  full: main 1 `Collective Defiance(x4) + Conflagrate(x12)` cast Conflagrate from hand to put the opponent at 9, main 2
  flashed it back for the kill). Under
  the rule the greedy playout main 1 never follows a Conflagrate it just cast with that Conflagrate's flashback (0 such
  main-1 plans in either dump), and there is no main 2, so the kill is unreachable and the T1 estimates read 7-9.
- The real game can do it in main 1 (rule-OFF gi 47 cast Conflagrate twice in one MAIN_1). The gap is the GREEDY
  playout's main 1, which is not a fixpoint: a card that becomes castable only after the plan resolves (a flashback of a
  card the plan cast or discarded) waits for a main 2 the rule removed. That is the USER's "main 2 as a crutch" inside
  the playout.

**Lead for the next integrator (not built in I9):** let the greedy playout's main 1 (beyond the horizon, HorizonLeaf)
continue to a fixpoint: after its plan resolves, re-solve main 1 and apply until the plan is empty (bounded). It is
generic (every deck without a full main 2 plays its playout this way), so it needs a heurarm slot, one pooled batch over
Recursion (rule and main-2 OFF) plus the identity decks, and a held-out A/B on every deck that moves. Expect at most
I7's playout share of the gap (-0.117 of -0.322); the rest is the window / real turn, still unlocalised.

### USER questions (I9; defaults in effect, nothing blocked)

42. **Always-return counterexample (gi 55):** returning Master of Death while the hand is already at 7 or more with no
    maximum-hand-size permanent out pays 1 life to discard a card (often Master itself) at that turn's cleanup; it cost
    gi 55 a turn. Add that exception to your always-return rule? Default: no (your rule as given, only the life-1 guard).

### I9 verification

`mtg-test-recursion` after each code change (70 / 70, 14,087 assertions at `d69358676`); full `mtg-test` (target built at
`9d0da9eb5`, src = `d69358676`) 5,528 / 5,528 test cases, 3,908,802 assertions. No engine run of I9's is left running.


## I10 integration (2026-12-26, integrator I10): Q28 breakpoint fix, WINDOW_FULL fix, Q29 / Q37 / Q42 validation, cost

Measurements: one pooled `mtg --batch` (`g2`, binary `e20c8b573`, 4 threads, `MTG_RSS_CAP_GB=12`, `MTG_PGO=0`) of
one-game jobs, arms interleaved; held-out seeds 42000..42199 at d3 b10 `ignore_play_profile` unless stated; turn 9 =
not won. Scratch: `build/scratch/claude/recursion/i10/`.

### USER rulings relayed for I10 (verbatim, 2026-12-26)

- Q42 (always-return Master at a full hand): "I don't see why this would particularly change the line? Does this happen
  on a larger set of games or is it unrecoverable for some reason? Is the 1 life crucial in this case somehow?"
  (coordinator: investigate the gi 55 mechanism, recovery at d8 b0, frequency on a larger held-out set; build no
  exception)
- Q29 (`MTG_RECURSION_CAST_PRUNE_ANY_LIFE`): "Let's test further, but if it is consistently an improvement then I suppose
  so." (coordinator: 200 games from 42000 on current defaults; root-cause slower games; flip ON if consistently better)
- Q37 (`MTG_RECURSION_COUNT_PRUNE`): "Sure, let's turn it on and perhaps validate a bit more just to be sure." (keep ON;
  validate on the same set with an OFF arm)
- Cost bar shape: "I guess comparing play settings of the deck to play settings on Hinata is the primary thing. They
  don't need to be the same settings, but what we ship for the deck." PRIMARY ratio = Recursion at its shipped play
  setting (no `value_play` block: the play row d5 b20) vs Hinata at its shipped play row (`value_play` depth at b30),
  real-game units excluding bottoming; d3 b10 vs d3 b10 is secondary.

### Q28: breakpoint site 9 opens on a newly castable flashback (`e20c8b573`, `MTG_BP_GY_FLASHBACK`, default ON)

The defect (the USER's 2026-09-19 rule, "It is exactly when there are NEW OPTIONS TO CONSIDER"): a flashback card that
reaches our graveyard mid-main -- Firestorm's X pitch, a flashback's discard X, Master of Death's surveil, a Conflagrate
cast from hand -- is a new castable option, and no breakpoint opened for it. The only way to cast it that turn was a
full main 2: literally "main 2 as a crutch". Two fixtures, both T5 at d3 b0 before (T4 only with the full main 2, the
flashback cast in MAIN_2), both T4 in MAIN_1 now:
`recursion_firestorm_pitch_conflagrate_flashback_same_main`, `recursion_master_surveil_conflagrate_flashback_same_main`.

Mechanism: new activation keys `kActGyFlashback` (a castable, affordable flashback card in our graveyard) and
`kActGyFlashbackHand` (the plan-start hand, so the same-main B1 pending flashback of a hand card does not re-open).
The gate (`PostEntryActivationPending`) fires on a graveyard flashback key missing from the plan-start snapshot, and
stands down after a hand entry during the plan (the draw's own breakpoint re-decides). The fan-out mark
(`PlanOpensBreakpoint`) is scoped to casts that can land a flashback card with no draw (`CastMayLandGyFlashback`); the
first, broad version cost Gods +27% units with identical play, the scoped one is byte-identical there (below).
Residual hole (recorded in the code): a B1-eligible hand card discarded by a no-draw cost keeps its hand key.

Not built: the generic X menu offers only max X, so "Conflagrate from hand at a small X, then its {R}{R} flashback" is
pruned by the provider (a max-X cast leaves no mana for the flashback); the original fixture for it still reads T5.

`MTG_RECURSION_M2_WINDOW_FULL` (fixed in the same commit): nested rollouts restored the INHERITED `uses_second_main` as
the deck's own, so the playout beyond the horizon played a full main 2 as well (I9's finding). The outermost rollout now
records the deck's values (`wfbase`), so the lever opens the window only, as its description says.

Follow-up (`5725d5c04`): the fan-out mark fired for every discard-X / surveil cast whatever the zone held, so a
Firestorm over three Mountains fanned 7 site-9 variants that could never open (`mtg-test-recursion` caught it: 3
cases, per-X counts 7 instead of 1). The cost discards now need a flashback card in hand (not the cast), the surveil
one in the library. `mtg-test-recursion` 70/70 (14,087 assertions); scenarios 799/799 on `5725d5c04`.

### Whole-hand discard order: the largest plan lists at the play setting (`9e22c2d52`, lever DEFAULT OFF)

Census at Recursion's shipped play setting (d5 b20; seeds 42007 / 42003; `MTG_TURN_CENSUS`): `plan_price` is 75% of the
units (seed 42007: 217,967 of 292,240; one T6 decision 73,575 plan-price units with 0 candidates scored). The new
diagnostic `MTG_AXIS_CENSUS_GROUPS` (default off) names it: ONE Collective Defiance cast fanned to 8,119 graveyard
orders and Fateful Showdown to 4,056 -- I3's whole-hand discard ORDER site (kind 3), every observable arrangement of the
hand they throw away. That is the Q24 site ("keep searched" was the default; no USER answer recorded).

Built as a measured LOSSY lever for the USER, not adopted: `MTG_RECURSION_WHOLE_HAND_ORDER` (heurarm
`RECURSION_WHOLE_HAND_ORDER`, new hook `DecisionProvider::WholeHandDiscardOrderSingle`; Recursion: lever on and buckets
live, so never in human play or under `MTG_UNPRUNED`). The site offers option 0 only: the buckets' arrangement (your
"Graveyard order within one discard": Krovikan at the bottom with Squee directly above, Master if no Squee, otherwise
canonical), made class-canonical so it is always the option kept. Lever OFF is byte-identical (unit totals equal).

| seed (d5 b20) | units, searched order | units, lever | win turn |
|---|---|---|---|
| 42007 | 292,240 | 97,305 (0.33x) | 6 / 6 |
| 42003 | 206,531 | 155,903 (0.75x) | 6 / 6 |

With the lever the lists are broad and small (seed 42007: 8,119 lists, 262,079 plans, widest sequence 53); plan_price is
still ~70% of units because every node prices its list, so what is left is node count, not one exploding axis. The
held-out quality A/B and the play-setting cost of the lever are in `g4` (below).

### Q42 (always-return at a full hand): gi 55 mechanism

Seed 41055 gi 55, prune-off (`MTG_RECURSION_ALWAYS_RETURN=0`) vs always-return, both on the current tree:

| setting | prune-off | always-return |
|---|---|---|
| d3 b10 | T5 | T6 |
| d3 b40 (4x) / b160 (16x) | T5 / T5 (identical games) | T6 / T6 (identical games) |
| d5 b20 (Recursion's play setting) | T5 | T6 (the same game as at d3) |

d8 b0 and d3 b0 whole games do not fit the 4 GB single-game cap (d3 b0 died at 4.26 GB), so 4x/16x budget and the play
depth stand in for "recovery at d8 b0": neither arm moves.

What changes the line: not the 1 life. Life never falls below 9 in either game and no decision reads it (Master's only
guard is life 1). The T5 line is Summit + Sol Ring + Buried Alive on T2, then Firestorm, Defiance + Looting, and on T5 a
Conflagrate flashback for X = 14 that needs FOURTEEN cards in hand. Prune-off declines Master's return on T3 and T4 and
takes it on T5, so Master arrives exactly when the hand count is the damage. Always-return brings Master back on T2
with 8 cards in hand; Krovikan's end-step return then forces a cleanup discard (Master), and the T2 root picks
Summit + Sol Ring + Looting flashback. At that root every Buried Alive line's tail reads 9 (no win by T8) under
always-return, while under prune-off ONE of the four return-code variants of Summit + Buried Alive reads 5. The
`MTG_FS_ROOT_DUMP_SIM` trace of the always-return tails shows why: the greedy playout beyond the horizon recycles the
creatures into an ever larger hand (Krovikans, Squees, Master; the cast prune never casts them) and passes whole turns
holding them, never assembling the hand-size kill. So the T5 line is found only through one lucky return-code variant
whose playout happens to time the hand; always-return removes the variant, not the line. It is a playout-quality
limit (the same family as Q28's playout gap), not an unrecoverable state and not the life.

Frequency (preliminary, `g2` on `e20c8b573`, 78 paired games 42000..): 3 games (gi 31, 57, 70) have a Master upkeep
return at a hand of 7+ (no Reliquary Tower) discarded at that cleanup; always-return vs prune-off on them: 6/6, 5/6,
6/6 (always-return is faster in one, never slower). The final count on 200 games is `g4`.

### Preliminary held-out results (`g2`, binary `e20c8b573`, 77-78 paired games from 42000, d3 b10; superseded by `g4`)

`g2` was stopped at 633 of 1,566 jobs when `5725d5c04` changed the site-9 fan-out (every arm is paired on the same
binary, so these comparisons stand as a first sample):

| comparison | n | mean | se | better / worse | real units / game |
|---|---|---|---|---|---|
| fix OFF (`MTG_BP_GY_FLASHBACK=0`) vs ON | 78 | +0.051 | 0.036 | 2 / 6 | 1.036x |
| main-2 OFF vs the rule (Q28 success test) | 77 | -0.078 | 0.082 | 20 / 12 | 1.79x |
| Q29 `MTG_RECURSION_CAST_PRUNE_ANY_LIFE=1` vs default | 78 | +0.026 | 0.018 | 0 / 2 | 0.996x |
| Q37 count prune OFF vs ON | 78 | +0.244 | 0.078 | 6 / 20 | 1.25x |
| always-return OFF vs ON | 78 | 0.000 | 0.041 | 5 / 5 | 1.50x |

Recursion at its play setting (d5 b20, 100 games, `e20c8b573`): 164,045 real-game units per game (512,323 with the
bottoming trials, which are 68% of all units and excluded). Hinata's play row had not run when `g2` stopped.

### g4: the full measurement on `5725d5c04` (done)

One pooled batch, 6 threads, 1,765 jobs, seeds 42000+g, binary `5725d5c04`, paired by game, turn 9 = not won.

| comparison (d3 b10 unless stated) | n | mean | se | better / worse | real units / game |
|---|---|---|---|---|---|
| **whole-hand lever ON vs OFF** | 200 | **-0.115** | 0.026 | 24 / 2 | 49,877 vs 112,949 (**0.44x**) |
| **whole-hand lever ON vs OFF, d5 b20 (play setting)** | 100 | **-0.170** | 0.040 | 18 / 1 | 81,489 vs 177,159 (**0.46x**) |
| main-2 OFF vs the rule (Q28 test) | 200 | -0.105 | 0.044 | 46 / 23 | 1.72x |
| WINDOW_FULL (fixed: window only) vs the rule | 60 | -0.117 | 0.086 | 15 / 6 | 1.79x |
| Q28 fix OFF vs ON | 100 | +0.010 | 0.017 | 1 / 2 | 0.99x |
| Q29 any-life ON vs default | 200 | -0.015 | 0.013 | 3 / 1 | 0.979x |
| Q37 count prune OFF vs ON | 200 | +0.145 | 0.043 | 19 / 42 | 1.197x |
| always-return OFF vs ON | 200 | -0.040 | 0.030 | 22 / 14 | 1.572x |

**Cost vs Hinata (the USER's PRIMARY shape: each deck at its shipped play setting, real-game units, bottoming
excluded; 100 games each):** Recursion d5 b20 177,159 / Hinata (value_play d5, b30) 69,946 = **2.53x** (bar 0.65x).
With the whole-hand lever: 81,489 = **1.17x**. Secondary, d3 b10: 3.27x, with the lever 1.41x.

Identity: Gods, Spirits, Shades, CMC Burn, Treasure Hunt byte-identical to `g2` (Gods equals the fix-OFF arm: the
scoped mark no longer touches it).

Findings:
- **The whole-hand lever is better AND cheaper at both settings.** Its slower games: gi 81 (both settings) first
  diverges at the T1 land (Blood Crypt vs Mountain), before any whole-hand discard exists -- a re-ranked root, not a
  lost line; gi 131 (d3) not yet read. Presented to the USER (Q24 / Q43); default stays OFF until answered.
- **Q28: main 2 OFF still beats the rule** (-0.105, t 2.4; I9 -0.203, I8 -0.155). The breakpoint fix is correct but
  small at d3 b10 (+0.010 when removed). The remaining gap is unlocalised; WINDOW_FULL (window only now) recovers about
  the same (-0.117, n 60), so it is in the real turn's window, not only the playout. Next: read m2off's faster games.
- **Q29:** -0.015 (3 better / 1 worse) here, +0.026 (0 / 2) in `g2`: not consistent, so the default is NOT flipped.
  The one slower game (gi 9) is slower in four other arms too (cpoff, aroff, wf, anylife): the base arm is the outlier.
- **Q37:** count prune validated (+0.145 without it, 1.2x units); its 19 games that are faster WITHOUT the prune are not
  root-caused yet.
- **Q42c:** 7 of 200 games show the pattern (Master returned at a hand of 7+, no Tower, discarded at that cleanup);
  always-return vs prune-off on them +0.286 (0 better / 2 worse: gi 90 7 vs 6, gi 133 6 vs 5). Over all 200,
  always-return is -0.040 vs prune-off (not significant) at 0.64x the units.

### USER questions (I10; defaults in effect, nothing blocked)

43. **Whole-hand discard order (Q24 amended): use your bucket graveyard order for Fateful Showdown and the Collective
    Defiance wheel instead of searching every order?** Measured: -0.115 turns at d3 b10 (24 better / 2 worse) and
    -0.170 at the play setting (18 / 1), at 0.44-0.46x the units; it takes the PRIMARY cost ratio from 2.53x to 1.17x
    Hinata. Recommended: ON. Default until you answer: OFF (searched).
42. (still open) Always-return exception at a full hand: 7 of 200 games show it, 2 of them a turn slower than
    prune-off; the mechanism is the playout's weakness, not the life (above). No exception built.

## I11 integration (2026-12-26, integrator I11): the graveyard order RULE (Q24), cost diagnosis, Q28 budget test

Scratch: `build/scratch/claude/recursion/i11/` (binary `bin1` = `727300e2a`). Threads: 5 at most (shared box).

### USER rulings on Q24 (2026-12-26, verbatim)

- "The only order that matters when the whole hand or a set of cards go into the graveyard is creatures above Krovikan.
  Hence I would put Krovikans first and then other creatures and then other cards."
- "Or perhaps the other way around if you wish, with non-creatures at the bottom, Krovikans next and finally the rest
  of the creatures, just in case we don't have a spell going on top."
- "In which case, we might be able to guard Krovikans that don't have creatures on top or a spell resolving on top."
  (meaning still being clarified with the USER; nothing built on it)

### Q24: the order check, and what changed (`727300e2a`)

The arrangement g4 measured (I10's lever, `recrules::BucketArrangement` = `gyorder::CanonicalArrangement` plus Squee /
Master first in the creature run) was NOT the USER's order: with a non-Krovikan creature in the batch it was
Krovikans, creatures, then the non-creatures ON TOP; with none, non-creatures then Krovikans. The USER's order puts
the non-creatures at the BOTTOM. Built (default ON, `MTG_RECURSION_GY_ORDER_RULE`, heurarm `RECURSION_GY_ORDER_RULE`;
the I10 lever `MTG_RECURSION_WHOLE_HAND_ORDER` is removed):

- `BucketArrangement` = non-creatures (bottom), Krovikans, then Squee, Master, the other creatures (top); within a class
  the arrival order. ONE exception, the USER's FIRST order: when an OPEN Krovikan already tops the graveyard and the
  batch holds a creature card, the creatures go first (they cover it) and the non-creatures last. The second order
  would seal that Krovikan under a non-creature; the first is never worse there (with another creature in the batch
  every Krovikan is covered; with none, one Krovikan is sealed either way). This is the one case where the code shows
  the second order worse; reported to the USER.
- EVERY simultaneous batch in our graveyard takes it when the batch closes (`ArrangeGraveyardEvent`, new hook
  `DecisionProvider::GraveyardOrderByRule`): whole-hand discards (Fateful Showdown, Collective Defiance's wheel), cast-cost
  discards (Firestorm, Conflagrate's flashback, Cathartic Reunion), Faithless Looting's discard, Cavalier's ETB
  rummage, cleanup discards, Master of Death's surveil bins (their order was never searched: "OWED" in I4), simultaneous
  deaths (Firestorm / Defiance kills), Buried Alive. Every searched order site offers ONE option
  (`castdiscard::ObservableArrangementStream` -> Single; `FirestormWithDeathOrders` adds no death-order variants).
  Human play keeps the gy_order panel; `MTG_UNPRUNED` keeps every order; `=0` restores the searched orders.
- Sequential single-card arrivals (Krovikan's sacrifice victim, then a pinged creature) are separate events and stay
  searched (they are not "a set of cards" going in together).
- No other card in the deck reads graveyard order: the only order reader in the engine is the param
  `endstep_return_self_gy_if_creature_above` (Krovikan Horror); Squee / Master's upkeep returns, Cavalier's death
  trigger (land cards in the graveyard), the flashbacks and Buried Alive read presence or counts only (checked in
  `cards.json` and `GraveyardOrder.h`).
- Where the engine stacks the resolving spell (rules check, CR 608.2n / 704.3): Fateful Showdown, Collective Defiance,
  Cathartic Reunion and Faithless Looting land ON TOP of their own discards; creatures Firestorm / Defiance kill land
  on top of the spell (state-based actions after resolution); a flashback Conflagrate / Looting is exiled, so nothing
  lands on its discards; Cavalier's ETB rummage and cleanup discards have nothing landing on them. Correct as built.
- Tests: `mtg-test-recursion` 71/71 (14,228 assertions; the arrangement test rewritten to the USER's order, plus the
  open-Krovikan case and a rule test: one option, the batch closes in the rule's order, `=0` searches again). Identity
  decks (Gods, Spirits, Shades, CMC Burn, Treasure Hunt) byte-identical to g4 (digests and units).

### Exposed-Krovikan frequency ("guard"; census on g4's traces, old arrangement)

At every MAIN_2 snapshot (the board the end step's Krovikan check reads), each Krovikan in our graveyard classed by the
card directly above it (`i11/expo.py`):

| arm (g4) | Krovikan-turns | creature above | sealed (non-creature above) | exposed top |
|---|---|---|---|---|
| base d3 b10 (200 games) | 725 | 625 | 97 | 3 (3 games) |
| lever d3 b10 | 707 | 616 | 88 | 3 |
| play d5 b20 (100) | 371 | 315 | 53 | 3 |
| lever d5 b20 | 366 | 327 | 36 | 3 |

An exposed top Krovikan at the end step is rare (3 games in 200). The common miss is a Krovikan SEALED by the spell
that discarded it: of base's 97 sealed Krovikan-turns, Cathartic Reunion 27, Faithless Looting 24, Collective Defiance
19, Fateful Showdown 8 (the spell lands on its own discards), lands 14. A "guard" of the exposed top Krovikan would
touch ~1.5% of games; the census on the new arrangement is in g5's traces.

### g5: the rule, held-out (binary `727300e2a`, one pooled batch, 4 threads, 605 jobs, seeds 42000+g)

| comparison | n | mean | se | better / worse | real units / game |
|---|---|---|---|---|---|
| **rule ON vs OFF, d3 b10** | 200 | **-0.105** | 0.029 | 25 / 4 | 49,587 vs 114,028 (**0.435x**) |
| **rule ON vs OFF, d5 b20 (play setting)** | 100 | **-0.150** | 0.048 | 19 / 3 | 82,132 vs 181,759 (**0.452x**) |

Against I10's bucket-order lever (g4, same seeds, the binaries differ only by this change): d3 6.070 vs 6.055, play
5.880 vs 5.850 -- the USER's order and the bucket order measure the same within noise, at the same cost.

Slower games, every one root-caused: the play-setting three (gi 39, 65, 81) first diverge at T1 / T2 MAIN_1 (a land
drop or a T1 Looting), before any multi-card batch exists -- a re-ranked root, not a lost line. At 4x / 16x budget
(d5 b80 / b320; d8 b0 does not fit the 4 GB single-game cap for this deck): gi 39 rule 6 / 6 (= rule off), gi 65 rule
5 / 5 (rule off 6 / 6: the rule is now FASTER), gi 81 rule 7 / 6 (rule off 7 / 7). All recover. The fourth d3 game,
gi 131, also diverges at the T1 land (Mire vs Reliquary Tower) and recovers: 5 / 5 at d3 b40 / b160 with the rule
(= rule off 5 / 5). Every slower game recovers.

Identity: Gods, Spirits, Shades, CMC Burn, Treasure Hunt byte-identical to g4 (digest and units).

Exposed-Krovikan census on the new order (g5 traces, same method as above): rule d3 696 Krovikan-turns, 610 covered,
83 sealed, 3 exposed top (3 games of 200); play 365 / 327 / 35 / 3. Sealed by the resolving spell: Cathartic Reunion
33, Faithless Looting 21, Collective Defiance 18, Fateful Showdown 3 (d3). The exposed top Krovikan stays a ~1.5%-of-games
event; a "guard" would act there, and on the sealed-by-its-own-spell Krovikans (about 12% of Krovikan-turns), which
no arrangement can cover (the spell always lands last, CR 608.2n).

### Cost vs Hinata (the USER's PRIMARY shape)

Recursion d5 b20 with the rule: **82,132 real units / game vs Hinata's play row 69,946 = 1.174x** (bar 0.65x;
Hinata is byte-identical to g4, so g4's `hplay` row stands). Without the rule it was 2.53x. Secondary (d3 b10, first
100 games): 1.40x.

The metric question (for the USER): by WALL time per game in the same pool (g4, the 79 games with no bottoming trial
in either arm), the bucket-order lever arm was **0.556x** Hinata's play row (rule-off 0.896x), while units say 1.12x.
Recursion's units include the I3 plan-list price (one unit per four materialised plans, `PlanListPricePer`), a
virtual charge Hinata does not carry, and per-unit CPU differs across deck shapes (the value leaf). So by wall time
the deck is already under the bar; by units it is 1.17x.

Where Recursion's units go now (census, d5 b20, rule ON; three games with no bottoming trial, gi 36 / 15 / 6:
147K / 126K / 110K units, six decisions each): `plan_price` 64K / 56K / 60K (44-54%), rollouts ~40%, candidate scoring
the rest. Single decisions run 22K-64K units against an 18,000-unit budget: at T4 / T5 the plan-list price ALONE is
~17K (about 69K plans materialised) with only ~1,000-3,000 candidates scored, so the enumeration nearly exhausts the
decision before the search scores anything. `MTG_AXIS_CENSUS_GROUPS`: 7.8K-10K plan lists per game, ~27 plans per list;
about 70% of plans carry a land drop, and each land-carrying sequence has 5-8 land variants (the distinct lands in
hand, the fetch targets, defer). The land choices are real decisions (Reliquary Tower vs a coloured source vs a fetch),
so no sound fold is evident there; the next step is a factorisation or a budget-staged admission of the land variants
(a re-pricing, inert at an unlimited budget) -- designed, not built.

### Q37 (count prune): the 19 games faster WITHOUT the prune (g4)

- 5 of the 19 (gi 8, 35, 136, 158, 194) keep a DIFFERENT opening hand: the bottoming trials play whole games under each
  arm's settings, so the prune changes which card is bottomed. Not an in-game line (1 of the 42 slower games has the
  same cause).
- 13 first diverge at T1 MAIN_1 (land choice / a T1 Looting): re-ranked roots.
- The two later divergences: gi 8 (T2; it is also one of the different-hand games) stays base 7 / prune-off 6 at 4x and
  16x budget -- the hand differs, so no budget closes it; gi 72 (T6: Cavalier + Sol Ring vs Cavalier + Firestorm) is 7 / 7
  at 4x and 16x: prune-off's T6 at b10 was noise.
- No lost line found; the prune stays ON (USER ruling).

### Q28 (main-2 gap) reading, g4's 46 games main 2 OFF wins

32 of the 46 first diverge at T1 MAIN_1, 14 at T2-T4 MAIN_1, none in a main 2: the main-2-OFF arm's FULL main 2
changes the whole search (its rollouts and its window play a main 2, and every turn gets a second root with a fresh
budget), not one main-2 cast main 1 could not reach. Its own main 2 casts are mostly Fateful Showdown (often the turn's
last spell), which main 1 can cast as its last action too. Given the census above (the enumeration eats most of a
decision's budget), the working hypothesis is that main 2 helps by being a SECOND BUDGET per turn. g6 tests it: base at
1.5x and 2x budget (d3 b15 / b20) against main 2 OFF at b10, 200 held-out games each, rule ON (running; see the handoff).

### USER questions (I11; defaults in effect, nothing blocked)

44. **The cost bar's metric.** Units (deterministic; Recursion's include the plan-list price) put Recursion at 1.17x
    Hinata at the play setting; wall time per game in the same pool puts it at ~0.56x. Which does the 0.65x bar mean?
    Default until you answer: units (the stricter), and the cost work continues.
45. **One corner of the Q24 order.** When an OPEN Krovikan already tops the graveyard and the new set holds a creature,
    the rule uses your FIRST order (Krovikans, then creatures, then the rest) so the old Krovikan is covered; everywhere
    else it uses the second (non-creatures at the bottom). Say if you want the second order there too.
46. (open from I10, Q42) Always-return exception at a full hand: no exception built.
- Q24 "guard": being clarified with you by the coordinator; nothing built. Data: an exposed top Krovikan at the end
  step occurs in ~1.5% of games; a Krovikan sealed by the spell that discarded it in ~12% of Krovikan-turns.
- Decisions taken under standing rulings (status, not questions): the graveyard order rule is ON by your Q24 ruling
  (g5: -0.105 / -0.150, slower games recover); Q29 any-life stays OFF (not consistent across g2 / g4); Q37 count prune
  stays ON.

## I12 integration (2026-12-26, integrator I12): g6 (the main-2 "second budget" test), the land-option wave

Scratch: `build/scratch/claude/recursion/i12/` (analysis tools copied from i11; `xan3.py` pairs two batch tags across
directories, `miss.py` counts missed land drops, `rdan.py` reads T1 root dumps). Threads: 4 at most (shared box).

### g6: main 2's gain is NOT a second budget (Q28)

g6 (binary `727300e2a`, the rule ON, d3, seeds 42000+g, 200 games per arm) paired with g5's `rule` arm (same binary,
same seeds, b10):

| arm vs base b10 (g5 `rule`) | mean | se | better / worse | real units / game (vs base 49,587) |
|---|---|---|---|---|
| main 2 OFF (full main 2), b10 | **-0.115** | 0.040 | 40 / 19 | 53,747 (**1.08x**) |
| base at b15 | -0.025 | 0.015 | 7 / 2 | 65,748 (1.33x) |
| base at b20 | -0.055 | 0.019 | 13 / 2 | 79,613 (1.61x) |

- Doubling the budget buys half the gap (-0.055 of -0.115) at 1.6x the units, while the full main 2 buys all of it at
  1.08x. The games differ too: of main 2 OFF's 40 faster games only 6 are also faster at b20 (4 at b15), and b15 / b20
  against main 2 OFF leave almost the same 36-38 slower games. The gap is not budget.
- Where it is (gi 65, the largest: base 8 / main 2 OFF 5; base still 8 at b15 / b20): the base arm plays NO land on T1
  or T2 with Steam Vents, Mountain, Carnarium and Reliquary Tower in hand, and discards to hand size instead.
  `MTG_FS_ROOT_DUMP=1` at T1, d3 b10: under the rule every T1 plan's tail reads 9 (no win in the rollout) and val 0,
  so the tie falls to the last plan scanned, "(defer)"; under main 2 OFF the same plans read 8 / 7 / 9 / 9 and Steam
  Vents is chosen. `MTG_FS_ROOT_DUMP_SIM` shows why: the greedy playouts under the rule play only main 1 and never kill
  by turn 8 (the I9 finding: the playout's main 1 is not a fixpoint, and a card that becomes castable after its plan
  resolves waits for a main 2 the rule removed).
- Missed land drops (a turn before the win turn with a land in hand at the draw and no land played), 200 games:
  base 39 in 28 games, base b15 36 in 25, base b20 37 in 26, main 2 OFF 25 in 16. Budget does not fix it.
- T1 root census (`MTG_FS_ROOT_DUMP=1`, d3 b10, games 0-59, both arms; `i12/rd/`): the best T1 tail under the rule is
  no-win (9) in 13 of 60 games and the histogram is shifted late (5:5, 6:16, 7:17, 8:9, 9:13); under main 2 OFF it is
  no-win in 4 of 60 (5:7, 6:28, 7:21, 9:4). The rule's rollouts give the root fewer distinctions to choose on, and the
  ties fall to scan order. This is the playout model, not the window's budget.
- **Conclusion (Q28):** the remaining main-2 gap is the GREEDY PLAYOUT beyond the horizon, which under the USER's
  restricted main 2 plays a weaker turn than the real game can (I9's finding, now quantified at the root). It is not a
  second budget, and not a line the window cannot reach. The fix is I9's lead (the playout's main 1 continued to a
  fixpoint, beyond the horizon only: generic, needs a heurarm slot and a held-out A/B on every deck that moves); it is
  not built in I12 (the coordinator put the Krovikan rule and the cost work first).

### The Krovikan "guard": the USER's ruling and the two-card cover (`MTG_RECURSION_KROV_COVER2`, heurarm, DEFAULT ON)

USER, verbatim (2026-12-26, relayed by the coordinator): "1. Yes, I meant the covered later primarily, but you are also
right that Faithless looting could be flashed back and we could get the krovikan back by dropping a creature on top. b)
is closest to what I was referring to, but the point is that we try our best to put creatures on top and, if we can't do
that, we try our best to have it be the top card in the graveyard so there is some chance of recovering it. I'm not
saying we need to make any big changes, just that we should follow the order I mentioned for creatures going to the
graveyard and also choose the creatures to discard from each effect so that Krovikans can be covered. So if there is a
faithless looting for example we try to discard Krovikan and then Squee or Master of Death on top. This is to utilize the
Krovikans effectively and to retain as many squee and master of death as we can for future discards in the turn, since
we might need them to cover more Krovikans" -- and: "Of course the one cover per krovikan is just when you discard 2
cards. If there are more we just go back to the more general order mentioned."

What the code already did (checked): the ORDER is I11's rule (non-creatures bottom, Krovikans, other creatures on top),
so an uncoverable Krovikan already ends as the top card of its batch; a flashback spell is exiled (nothing lands on its
discards) and a non-flashback discard spell lands on top of its own discards (CR 608.2n; I11, "Where the engine stacks
the resolving spell"). `gyorder::CreatureCardDirectlyAbove` counts ANY creature card, so in one batch stacked Krovikans
cover each other and one Squee on top covers them all.

**The bucket change (draft, for the USER):** Tier F gains one item AHEAD of F1, for discards of EXACTLY TWO cards:
- **F0 (two-card discard, a Krovikan in hand):** the Krovikan plus ONE cover -- Squee, else Master of Death while our life
  stays at its floor after paying -- the cover directly above it. Spare Squees / Masters stay in hand.
- Everything else unchanged: a single discard is still Squee first (Conflagrate first when its flashback is lethal next
  turn); 3+ cards and whole-hand effects use the general buckets (F1 every Squee, F2 Krovikans paired, ...) and the order.

The only two-card hands where the pick changes: two or more Squees (or a Squee and a Master) with a Krovikan. Before:
F1 took every Squee first, so {Squee, Squee, Krovikan} discarded both Squees and held the Krovikan (K4). Now: Krovikan +
Squee, one Squee kept. (With one Squee and a Krovikan the old pick was already Krovikan + Squee.)

### How much of the 1.17x is the plan-list price (Q44 context)

From the I11 census (d5 b20, rule ON, gi 36 / 15 / 6; `MTG_TURN_CENSUS`): `u_plan_price` is 44% / 45% / 54% of the
units (the larger c1 set: 41% / 59%). Counting the SAME play without that charge, Recursion's play row would read about
1.174 x (1 - 0.47) = **~0.62x** Hinata (range ~0.54x-0.66x over the census games), against 1.17x with it. Hinata's
provider bills no plan price, and its leaf-shape tree work is largely uncharged, so the two unit totals are not priced
alike. Caveat: the price is not a free accounting line at a binding budget -- it is what makes each decision Exhausted()
early, so a run with the price off would spend the freed budget on rollouts and read MORE units than 0.62x (units per
decision are about the budget plus the overrun). By wall time per game the deck was ~0.56x (I11).

Per-decision shape (gi 36, `MTG_P16_TRACE=1`, one pass record per decision: units / horizon-rollout units / status):
T3 = H1 1,052 + H2 63,187 (62,237 inside horizon rollouts, status 0: the H2 pass ran to completion at 3.5x the whole
18,000 budget); T4 = H1 21,969 (21,938 in rollouts). Nearly all units are horizon-rollout work, and each rollout step
pays a depth-1 lookahead with a full priced plan list (~8 units of price per step vs 1 for the step itself). Overrun
(units above the 18,000 budget per decision) is 28-44% of a game's units in the census games.

### The land-option wave (`MTG_LAND_OPTION_WAVE`, heurarm, DecisionProvider::LandOptionWave, Recursion opt-in, DEFAULT ON)

The I11 design, built: every land representative re-enumerates the casts on its own board, so the land fan multiplies
each list. Once the decision budget is SPENT, an m1 list admits only the first W land representatives
(`MTG_LAND_WAVE_W`, default 2: the d0 greedy land first, then hand order -- the `MTG_LAND_FAN_CAP` order) plus the
deferred drop; the rest wait for a budget that is not spent. A budget-staged admission order: inert at an unlimited
budget (DecisionBudget() is nullptr) and before exhaustion, so nothing is unfindable at --budget-ms 0 and a larger
budget reaches more lists whole. Read once per list; Exhausted() books a bind, so no budget-armed memo stores beneath a
waved list (the MTG_GY_PKG_WAVE argument). Human play and the unpruned audit keep every land. Test:
"Recursion land-option wave" (whole when unlimited or open, two lands + defer once spent, whole with the lever off).

### L2: the land-option wave and the two-card cover, held-out (binary `da5047f99`, one pooled batch, 4 threads, 965 jobs)

Seeds 42000+g; each lever measured against its own OFF arm in the same batch (the other lever ON in both):

| comparison | n | mean | se | better / worse | real units / game |
|---|---|---|---|---|---|
| land wave ON vs OFF, d5 b20 (play) | 100 | +0.020 | 0.025 | 1 / 2 | 72,436 vs 76,588 (**0.946x**) |
| land wave ON vs OFF, d3 b10 | 200 | +0.000 | 0.016 | 4 / 3 | 46,099 vs 49,109 (**0.939x**) |
| two-card cover ON vs OFF, d5 b20 | 100 | -0.010 | 0.027 | 4 / 3 | 72,436 vs 78,238 (0.926x) |
| two-card cover ON vs OFF, d3 b10 | 200 | +0.020 | 0.025 | 9 / 12 | 46,099 vs 45,818 (1.006x) |

- Identity: both levers OFF (30 games per setting) is byte-identical to g5's `rplay` / `rule` (digest and units); Gods,
  Spirits, Shades, CMC Burn and Treasure Hunt byte-identical to g5.
- Land wave telemetry (whole batch): 188,646 lists waved, 269,537 land options deferred. CPU per game 0.94x (d5) /
  0.94x (d3) in the same batch.
- Both levers vs both OFF (first 30 games): real units 0.894x (d5) / 0.907x (d3).
- **PRIMARY cost (d5 b20, both ON, the new defaults): 72,436 / 69,946 = 1.036x Hinata** (was 1.174x; bar 0.65x).
  Secondary d3 b10: ~1.28x (1.40x scaled by 44,473 / 48,583 on the first 100 games). By wall time, ~0.51x (I11's 0.556x
  scaled by the in-batch CPU ratio 0.925; a cross-batch estimate, no Hinata job in L2).
- Slower games: land wave gi 20 (6 -> 7), 84 (7 -> unwon) at BOTH settings plus gi 104 at d3; first divergence T2 MAIN_1
  (gi 84: Summit + Reunion instead of Looting + Reliquary Tower) -- a root re-ranked by different rollout estimates (the
  root's own list is built before exhaustion). Cover: d5 gi 20 / 24 / 40, d3 12 games; first divergence T1 MAIN_1 in
  every d5 game (Firestorm vs not, a Looting) -- again root re-rankings, before any two-card discard. Same kept hands in
  every arm. Recovery at 4x / 16x budget: batch `r1` (results below).

### r1: every slower game recovers (lever ON / OFF win turn; 1x, 4x, 16x budget; same binary, one pooled batch)

| setting, lever | gi: 1x / 4x / 16x |
|---|---|
| d5 (b20 / b80 / b320), land wave | 20: 7/6, 6/6, 6/6 -- 84: 9/7, 9/7, **7/8** |
| d5, two-card cover | 20: 7/6, 6/6, 6/6 -- 24: 7/6, 6/6, 5/6 -- 40: 7/6, 5/6, 5/6 |
| d3 (b10 / b40 / b160), land wave | 20: 7/6, 7/6, 6/6 -- 84: 9/7, 9/7, 7/7 -- 104: 7/6, 7/6, 6/6 |
| d3, two-card cover | 20: 7/6, 7/6, 6/6 -- 24: 7/6, 7/6, 5/6 -- 36: 7/6, 6/6, 6/6 -- 82: 7/6, 6/6, 6/6 -- 104: 7/6, 7/7, 6/6 -- 107: 7/6, 7/7, 6/6 -- 110: 7/6, 6/6, 6/6 -- 111: 8/7, 6/7, 6/7 -- 127: 6/5, 6/5, 5/5 -- 175: 6/5, 6/5, 5/5 -- 179: 6/5, 6/5, 5/5 -- 191: 8/6, 6/6, 6/6 |

At 16x every lever-ON game is no worse than its OFF arm (several are better: cover gi 24 / 40 / 111, land wave gi 84 at
d5). gi 84 under the land wave stays unwon at 4x at both depths and recovers at 16x: the wave defers land options in
the rollouts that rank T2, and at 4x the budget still exhausts before those lists. Both levers stay ON (the land wave a
sound-shape re-pricing, the cover the USER's rule).

### USER questions (I12; defaults in effect, nothing blocked)

- **The two-card cover draft** (above, "The bucket change"): built as F0 for discards of exactly two cards, default ON
  as your rule; measured -0.010 (d5) / +0.020 (d3, 9 better / 12 worse), every slower game recovers at 16x budget, and
  0.93x units at the play setting. Say if the draft is not what you meant.
- Open from I11 (no new data): Q44 (units vs wall for the 0.65x bar; units now read 1.036x, wall ~0.51x), Q45 (the
  open-Krovikan corner uses your first order), Q42 / 46 (no always-return exception built).
- Status, not questions: the land-option wave is ON (a re-pricing: 0.94x units, quality within noise, every slower game
  recovers). Q28: the remaining main-2 gap is the greedy playout (I9's fixpoint lead is the next quality step).

## I13 integration (2026-12-26, integrator I13): cost toward 0.65x (units), the playout fixpoint and no-win tie-break

Scratch: `build/scratch/claude/recursion/i13/` (`run.sh` pooled driver at 4 threads, `probe.sh` single game, `census/run.sh`,
analysis `xan3.py` / `real.py` copied from i12; manifests `mkk1.py`, `mkk2.py`). Threads: 4 at most (shared box).
Cost tooling: `e8d1cf496` (batch `bottom_msec=` / `bottom_work=`) cherry-picked as `858b4f28f` so the CPU ratio excludes
bottoming the same way the unit ratio does.

USER rulings for I13 (verbatim): Cost-bar currency (Q44 ANSWERED, 2026-12-26): "The 0.65 is preferably wall time, but on
this box we should use work units because of contention." So on this box the gated figure is UNITS, with ms reported
beside them.

### The rollout kill-only turn for a restricted main 2 (`6560a257b`, `MTG_LEAF_KILL_ONLY_RM2`, heurarm, DEFAULT ON)

Where the units went after I12 (`MTG_ROLLOUT_STATS`, d5 b20, gi 36): 57-63% of the game's units were spent on SLACK-0
rollout turns (a rollout's last turn before its cutoff, where only a this-turn kill can change its answer) that the
kill-only identity (`MTG_LEAF_KILL_ONLY`) left OFF, reason "no searched m2": `KillOnlyNoM2Parity` excluded every deck
with `MayOpenRestrictedSecondMain`, i.e. Recursion's USER main-2 (Krovikan sacrifice) rule. The identity needs the
candidate's own evaluation and the rollout's replay of the pick to run the same turn. With a restricted main 2 they do,
exactly as with a searched one: SolveWithLookahead's candidate loop opens the post-combat main on `second_main ||
UntapSecondMainLive || ProviderSecondMainLive` of the post-combat state (ApplySecondMainInSearch) and the rollout's
per-turn loop on the same predicates (SolveSecondMainInSearch), a pure function of that state, both through the searched
m2. The new gate keeps the old exclusions of the rollout-only Omnitool dig, Jorn and extra combats. A sound identity
fold, so it defaults ON. It is generic: every restricted-main-2 deck moves (Beasts, Sea Creatures, Angels, Clerics,
Colossus Hammer, Martyr Lifegain, Creature Burn, Blood Sun, Spirits, Donate, Coin Flip), so landing it means accepting
their smoke / regression GT as a play change.

- `MTG_LEAF_KILL_ONLY_VERIFY` (forked reference, d5 b20, gi 6 / 15 / 20): 551 forks, 0 MISMATCHES. Unit test "Leaf
  kill-only RM2" (Recursion board: a summoning-sick Krovikan + Squee, one Mountain; the main-2 ping kills at opponent
  life 1): armed by default, same answer as the full solve; =0 never arms.
- gi 36: units 124,457 -> 100,830, same win turn; `units_after_budget_spent` 36,426 -> 13,168.
- k1 (binary `858b4f28f`+`6560a257b` src, one pooled batch, 4 threads, seeds 42000+g, paired with I12's L2 = the lever
  OFF; identity: 20 games with `MTG_LEAF_KILL_ONLY_RM2=0` are byte-identical to L2's `bp`, digest and units):

| setting | n | mean | better / worse | real units / game (vs OFF) |
|---|---|---|---|---|
| d5 b20 (play) | 100 | 0.000 | 0 / 0 | 67,865 vs 72,436 (**0.937x**) |
| d3 b10 | 200 | -0.015 (se 0.009) | 3 / 0 | 43,111 vs 46,099 (0.935x) |

- **PRIMARY cost after RM2: 67,865 / 69,946 = 0.970x Hinata (units)**; by CPU in the same batch with bottoming
  excluded (`bottom_msec`): 5,398 / 11,872 ms per game = **0.455x**. Secondary d3 b10: 43,111 units.

### Where the units go after RM2: the SAME continuation list re-derived within one rollout step

- Plan-list price by context (`[pprice]`, print-only under `MTG_ROLLOUT_STATS`, gi 66): 74.6% of the price is paid on
  breakpoint-continuation lists inside rollouts on kill-only turns (4,281 lists), 14.9% on bp lists in other rollout
  turns. The plan price is 64% of gi 36's units after RM2.
- `MTG_BP_REENUM_CENSUS` (gi 66, play-neutral, units identical 43,001): 5,979 derivations, **4,565 repeats of the same
  key** (122K of 131K odometer visits). Why they were not cached: `0x230` = charged decision units + budget read +
  unstorable, i.e. `MTG_CACHE_HIT_CHARGE` mode 1 refuses to store ANY computation that charged a unit, and the plan
  price is such a charge. So on Recursion the shared bp cache stores almost nothing and every lookup re-derives (and
  re-charges).
- Repeat CONTEXT (new split `[bp-reenum-ctx]`): 3,891 of the 4,565 repeats follow the previous derivation of the key
  in the **same rollout turn step** (107K odometer visits), 273 in the same decision but another rollout, 371 in the FS
  tree with no rollout step between. The kill-only turn's plans share a cantrip prefix and each re-derives the
  identical post-draw list.
- Ceiling (NOT adoptable, a diagnostic): `MTG_CACHE_HIT_CHARGE=0` (every cache hit free, residency-dependent, the
  pre-2026-10-29 pricing), 24 games d5 b20, 1 thread: real units 0.675x, CPU 0.707x, win turns 2 better / 0 worse. So
  the re-derivation is roughly a third of the game's units.
- The fix being measured: `MTG_BP_STEP_MEMO` (heurarm, built as an arm): a thread-local memo of uncut lists the shared
  cache refused, cleared at every (decision, rollout call, rollout step) change, served without re-charging where a
  recompute would not be cut. A fixed part of the algorithm in the USER's 2026-10-30 sense (constant per thread,
  deterministic eviction, no pool), so it may save units; that makes it a play change (A/B + GT accept).

### k2: the overrun ceiling, the playout fixpoint and the no-win board tie-break (binary `039f3a614` src, one pooled batch, 3 threads, 620 jobs)

Paired with k1 (`bp` = d5 b20, `b3` = d3 b10, same seeds 42000+g); identity: 20 games with no lever are byte-identical
to k1 `bp` (digest and units).

| arm | setting | n | mean | better / worse | real units (vs k1) |
|---|---|---|---|---|---|
| `MTG_PASS_EST_CEILING` | d5 b20 | 100 | 0.000 | 0 / 0 | 1.000x (byte-identical) |
| `MTG_PASS_EST_CEILING` | d3 b10 | 100 | 0.000 | 0 / 0 | 1.000x |
| `MTG_PLAYOUT_M1_FIXPOINT` | d5 b20 | 100 | **+0.060** (se 0.066) | 10 / 17 | 1.041x |
| `MTG_PLAYOUT_M1_FIXPOINT` | d3 b10 | 100 | **+0.060** (se 0.066) | 14 / 22 | 0.962x |
| `MTG_LEAF_TB_BOARD` | d5 b20 | 100 | 0.000 | 2 / 2 | 1.041x |
| `MTG_LEAF_TB_BOARD` | d3 b10 | 100 | 0.000 | 2 / 2 | 1.002x |

- The overrun ceiling is INERT after RM2 (overrun is now 2-10% of a game): deleted (it lived in `039f3a614`).
- The playout's main-1 fixpoint (I9's Q28 lead) fixes the I12 case (gi 65: 8 -> 5 at both settings) but is worse
  overall at both settings. The worse games are spread (d3: 22 games, mostly +1 turn); the first divergence is often the
  T1 land (gi 50: the fixpoint arm plays Mountain where the base fetches Blood Crypt with Arid Mesa, then wins a turn
  later). A stronger greedy playout changes which plans tie, not only which plans win. Deleted (retrievable from
  `039f3a614`); the Q28 gap stays open (see the USER questions).
- The no-win board tie-break (`MTG_LEAF_TB_BOARD`, existing lever) moves 4 games each way and costs units. Left OFF.

### k3: the step memo (`ad488b808`, `MTG_BP_STEP_MEMO` per job, one pooled batch, 4 threads, 420 jobs)

Paired with k1 (memo OFF = the committed play). Identity: 20 games memo OFF byte-identical to k1 `bp`. Thread
invariance: gi 66 alone at 1 thread and inside the 4-thread batch both read 20,200 units.

| arm | n | mean | better / worse | real units / game | CPU ms / game (bottoming excluded) | same digest |
|---|---|---|---|---|---|---|
| Recursion d5 b20 (play) | 100 | **-0.050** (se 0.039) | 6 / 3 | 67,865 -> 50,243 (**0.740x**) | 5,398 -> 4,676 (0.866x) | 57 |
| Recursion d3 b10 | 200 | **-0.045** (se 0.022) | 12 / 4 | 43,111 -> 33,248 (0.771x) | 3,540 -> 3,199 (0.904x) | 144 |
| Hinata play (b30) | 100 | 0.000 | 0 / 0 | 69,946 -> 69,405 (0.992x) | 11,872 -> 11,052 (0.931x) | 100 |

- **PRIMARY with the memo ON on both decks: 50,243 / 69,405 = 0.724x Hinata (units)** (was 0.970x); CPU 4,676 / 11,052
  = 0.423x.
- The memo is generic. Hinata's play is unchanged (100/100 digests) with 0.8% fewer units, so other decks whose
  continuation derivations charge units (equip route, AA route walk, canon-wave bill, plan price) will move too: a play
  change to accept at landing.

r2, every slower game under the step memo (memo ON / OFF win turn at 4x and 16x budget, same binary, one pooled batch):

| game | 1x OFF / ON | 4x ON / OFF | 16x ON / OFF |
|---|---|---|---|
| d5 gi 27 | 5 / 6 | 6 / 6 | **5** / 5 |
| d5 gi 57 | 5 / 6 | **5** / 5 | 5 / 5 |
| d5 gi 75 | 5 / 6 | **5** / 6 | 5 / 5 |
| d3 gi 12 | 5 / 6 | **5** / 6 | 5 / 5 |
| d3 gi 109 | 6 / 7 | 7 / 7 | 7 / 6 |
| d3 gi 140 | 6 / 7 | **6** / 7 | 6 / 6 |
| d3 gi 185 | 5 / 6 | 6 / 6 | **5** / 6 |

- Six of seven recover by 16x. d3 gi 109 does not: 7 at 4x and 16x with the memo; it reads **6 at 64x (b640)** and at
  b0 (where the memo is inert by construction: nothing is charged, so the shared cache stores everything). The memo is
  an identity fold, so it cannot hide a line; what moves is where the freed budget is spent. Reported as the one
  exception to the 4x/16x bar.

What still binds after the step memo (turn census, 8 games, `census/c2-*`): 16 of 35 real decisions still use >= 17K
units (74% of the units). In gi 81, T1-T4 each ran ONE pass, H1 (depth 1), and it alone consumed the whole budget
(18.5-20.7K units, nearly all leaf = rollout units): the depth-1 pass does not complete. There the plan price is still
39% of the units, now on bp lists in rollouts of OTHER rollout calls of the same decision: `[bp-reenum-ctx]` gi 81
with the step memo: 3,336 of 3,729 remaining same-key repeats are same-decision / another rollout (89K of 113K
odometer visits). Next arm: `MTG_BP_DECISION_MEMO` (the same memo, scoped to the decision; fixed 4,096-entry clear).

### k4: the memo scoped to the decision (`e1fd4dc0e`, `MTG_BP_STEP_MEMO` + `MTG_BP_DECISION_MEMO` per job, one pooled batch, 4 threads, 420 jobs)

Check: 20 games step memo only are byte-identical to k3 `smd5` (digest and units). gi 81 alone: 86,039 (step) ->
69,258 units (decision scope), same win turn.

| arm (vs k1, memo OFF) | n | mean | better / worse | real units / game | same digest |
|---|---|---|---|---|---|
| Recursion d5 b20 (play) | 100 | **-0.080** (se 0.042) | 9 / 3 | 67,865 -> 49,995 (**0.737x**) | 52 |
| Recursion d3 b10 | 200 | **-0.050** (se 0.024) | 15 / 6 | 43,111 -> 32,401 (0.752x) | 132 |
| Hinata play (b30) | 100 | 0.000 | 0 / 0 | 69,946 -> 69,405 (0.992x) | 100 |
| d5 b20 vs the step memo alone (k3) | 100 | -0.030 (se 0.026) | 3 / 1 | 50,243 -> 49,995 (0.995x) | |

- **PRIMARY with both memos ON on both decks: 49,995 / 69,405 = 0.720x Hinata (units).** CPU (bottoming excluded)
  5,185 / 13,103 ms = 0.396x; this batch's Hinata CPU read 10% above k1's on identical play (13,103 vs 11,872 ms), so
  the box was contended and the ms figures carry that noise; units do not.
- The decision scope buys quality, not units: the per-game units barely move against the step memo (0.995x) while the
  turns improve (-0.030). The units saved inside a binding decision are re-spent in the same decision. The cost bar
  is now held by the BINDING decisions: on T1-T4 of many games the depth-1 pass (H1) alone exhausts the 18K budget
  and is cut (gi 81: 18.5-20.7K per decision), so the decision costs the budget plus its overrun whatever the per-node
  price is. Reaching 0.65x needs either that H1 completes (roughly 2x cheaper rollouts or fewer root plans) or a
  smaller post-exhaustion overrun (gi 81: up to 2.7K units, 15% of the budget, per binding decision).

r3, every slower game under both memos (ON at 4x / 16x; OFF from r2, or run here for d3 gi 27 / 138):

| game | 1x OFF / ON | 4x ON / OFF | 16x ON / OFF |
|---|---|---|---|
| d5 gi 27 | 5 / 6 | **5** / 6 | 5 / 5 |
| d5 gi 57 | 5 / 6 | **5** / 5 | 5 / 5 |
| d5 gi 75 | 5 / 6 | **5** / 6 | 5 / 5 |
| d3 gi 12 | 5 / 6 | **5** / 6 | 5 / 5 |
| d3 gi 27 | 5 / 6 | 6 / 6 | **5** / 5 |
| d3 gi 109 | 6 / 7 | 7 / 7 | 7 / 6 |
| d3 gi 138 | 7 / 8 | 8 / 7 | **7** / 8 |
| d3 gi 140 | 6 / 7 | **6** / 7 | 6 / 6 |
| d3 gi 185 | 5 / 6 | **5** / 6 | 5 / 6 |

- Eight of nine recover by 16x. d3 gi 109 is the same exception as under the step memo (see r2; at b0 the memos are
  inert by construction, and the game reads 6 there). With both memos it reads **6 at 64x (b640)** too.

### USER questions (I13; defaults in effect, nothing blocked)

- **The continuation memo (`MTG_BP_STEP_MEMO`, `MTG_BP_DECISION_MEMO`): adopt it ON?** It is an identity fold (same
  key, uncut, so the same list) that serves a repeat WITHOUT re-charging its units. Your 2026-10-30 rule allows a memo
  whose hit saves units when it is "a fixed part of the algorithm: a constant size per thread, never derived from
  RAM/cores/workers, no cross-thread pool, deterministic eviction", and this one is (thread-local, cleared on the
  decision epoch and at a fixed 4,096 entries; 1-thread vs 4-thread units identical). It is still a deliberate
  exception to hit-equals-miss, so I left both default OFF and ask. Data: d5 b20 -0.080 turns (9 / 3), 0.737x units;
  d3 b10 -0.050 (15 / 6), 0.752x; Hinata's play unchanged (100 / 100 games), 0.992x units; 8 of 9 slower games
  recover by 16x, the ninth at 64x / b0. Recommendation: ON (both). It is generic, so landing it re-accepts GT for
  every deck that moves.
- **The 0.65x bar (units) is not met: 0.720x with the memos, 0.970x without.** Status, with the lead: the binding
  decisions (the depth-1 pass alone exhausts the 18K budget on T1-T4 of many games) now hold the cost, so per-node
  savings are re-spent inside the decision. Next: the post-exhaustion overrun of a cut pass, then cheaper rollouts.
  By CPU (bottoming excluded) Recursion is already at ~0.40-0.42x Hinata.
- **Plan-price calibration** (yours to decide, data in): before the memos Recursion billed ~12.6 units per CPU-ms
  against Hinata's ~5.9 (the plan price `PlanListPricePer` = 1 unit per 4 plans, calibrated on Shades). With the memos
  the gap narrows (0.720x units vs ~0.40x CPU). A per-deck price would move the units ratio directly; I have not
  changed it.
- Carried from I12, no new data: the two-card cover draft (built as F0, default ON as your rule), Q45 (the
  open-Krovikan corner uses your first order), Q42 / 46 (no always-return exception built). Q44 is answered (units on
  this box).
- Status, not questions: RM2 is ON and generic (11 other restricted-main-2 decks move: GT accept at landing). The Q28
  gap (the greedy playout) stays open: the playout main-1 fixpoint measured worse (+0.060 at both settings) and was
  deleted; the next design is a graded no-win leaf at the FS root.

## I14 integration (2026-12-26, integrator I14): the post-budget overrun (pass budget stop), Q28 fallback census

Scratch: `build/scratch/claude/recursion/i14/` (`run.sh` / `probe.sh` / `census/run.sh` copied from i13; `p16an.py`
overrun split per pass from `[p16]` lines; `cost.py` real units + CPU excluding `bottom_msec` per arm; `xan3.py` pairs
against I13's `k1` / `k4` batches, symlinked in). Threads: 4 at most (shared box). Base arms are I13's k1 (memos OFF)
and k4 (both memos ON): same src apart from print-only diagnostics, and 20 identity games here are byte-identical to
k1 `bp` (digest and units).

### Where the post-budget units go (`[p16]` census, d5 b20, 40 games, `c0` + `s1`; real games only)

`[p16]` lines now carry the batch job name and `tr=` (inside a traced bottom trial), so real and trial decisions split.
A decision "overruns" by its units past the 18,000 limit; nearly all of it is a pass that STARTED under the budget and
ran to completion (the ladder's overrun ceiling is 25 x the budget; a started pass never stops at the limit):

| arm (real games) | units past the limit (share of units) | by the pass that crossed the limit |
|---|---|---|
| Recursion memos OFF | 11.8% | H1 6.4%, H2 5.0%, H3+ 0.4% |
| Recursion memos ON (c0, trials included) | 14.9% | H2 77% of it, H3 13%, H1 6% |
| Hinata play (b30) | **38%** | its sampled-gate `X` passes (X2 20.7%, X1 14.7%) |

- The H1 overrun cannot be cut (no completed pass to fall back on). In 114 of 131 deeper passes that crossed the
  limit (memos ON) the pass ended at the same win turn as the pass below; 13 better, 4 worse.
- Hinata's ladder is the sampled gate (`X` records), a different path: the lever below does not touch it (Hinata
  byte-identical), so it moves only the numerator of the cost ratio.

### `MTG_PASS_BUDGET_STOP` (`6fbb156a9`, heurarm, built DEFAULT OFF as an arm)

A top-level ladder pass k >= 2 (main loop and the b1/b2/b3 path), started by the gate on an estimate, gets the budget
limit as its overrun ceiling: it stops where the budget is spent and the decision commits the last completed pass
(the anytime rule keeps a strictly better proven win). Pass 1 untouched. A re-pricing: an unlimited budget never
reaches it, a larger budget lets the same pass complete. Generic (every deck whose ladder is the H ladder moves).
Example (gi 23 T3): H1 answered from the cache in 39 units, so the gate admitted H2 on 39 x growth; H2 needed 20,200
and found win 5; stopped at 18,017 the decision kept H1's win-6 line.

s1 (binary `6fbb156a9`, one pooled batch, 4 threads, 420 jobs, seeds 42000+g, paired with k1 / k4):

| arm | n | mean | better / worse | real units / game | CPU ms / game (bottoming excl.) |
|---|---|---|---|---|---|
| d5 b20, memos OFF: PBS vs k1 | 100 | **+0.040** (se 0.024) | 1 / 5 | 67,865 -> 63,815 (0.940x) | 4,229 |
| d5 b20, memos ON: PBS vs k4 | 100 | -0.010 (se 0.022) | 3 / 2 | 49,995 -> 44,227 (**0.885x**) | 3,621 |
| Hinata play, PBS (memos OFF / ON) | 100 | 0.000 | 0 / 0 | 1.000x (byte-identical) | 9,716 / 9,760 |

- **PRIMARY, memos + PBS on both decks: 44,227 / 69,405 = 0.637x Hinata units** (under the 0.65x bar); CPU in the same
  batch 3,621 / 9,760 = 0.371x. Memos OFF + PBS: 63,815 / 69,946 = 0.912x.
- With PBS the remaining overrun is H1 only: 1.8% of units with the memos, 6.1% without.
- s2 (same binary, one pooled batch, 4 threads, 828 jobs) completes the sample: d5 games 100-199 for all four arms
  (bp, pb, dm5, pbm), d3 b10 200 games for both PBS arms, and the 4x / 16x recovery of the s1 slower games.

**Combined d5 b20, 200 games (s1 + s2 paired against k1 / k4 for 0-99 and the s2 baselines for 100-199):**

| arm | n | mean | better / worse | real units / game | slower games (base -> lever) |
|---|---|---|---|---|---|
| PBS, memos OFF vs none | 200 | **+0.030** (se 0.017) | 3 / 9 | 69,482 -> 65,687 (0.945x) | 18, 23, 36, 78, 90, 119, 137, 191, 195 |
| PBS + memos vs memos | 200 | **0.000** (se 0.014) | 4 / 4 | 50,969 -> 45,288 (0.889x) | 23, 90, 151, 191 |

**d3 b10, 200 games (s2 vs k1 / k4, `ignore_play_profile`):**

| arm | n | mean | better / worse | real units / game | CPU ms / game | slower |
|---|---|---|---|---|---|---|
| PBS, memos OFF vs none | 200 | +0.015 (se 0.011) | 1 / 4 | 43,111 -> 40,656 (0.943x) | 3,540 -> 3,694 | 18, 43, 119, 137 |
| PBS + memos vs memos | 200 | +0.015 (se 0.011) | 1 / 4 | 32,401 -> 29,119 (0.899x) | 3,088 -> 3,138 | 8, 18, 36, 119 |

The d3 CPU columns did not fall with the units (the box is contended, so CPU ms is noisy, and the cut passes are the
cheap end of each decision); units are the gate on this box (USER).

**Recovery (s2, lever ON vs OFF at 4x / 16x budget, d5):** PBS memos OFF: gi 18, 36, 78 recover at 4x, gi 23 at 16x,
**gi 90 does not recover** (PBS 6 at 4x and at 16x, OFF 5). PBS + memos: gi 23 recovers at 16x, gi 90 at 4x. s3 (same binary): d5 pbm gi 151 and 191 recover at 4x (6 = memos-only arm at 4x and 16x);
d3 pbm gi 18, 36, 119 recover at 4x and gi 8 at 16x (7 at 4x vs 6, 6 at 16x). **Every PBS + memos slower game, d5 and
d3, recovers by 16x.** The only non-recovery is PBS ALONE gi 90 (not proposed; not root-caused).

Reading: PBS is a re-price that is neutral WITH the memos (0.000 on 200 games, 4 / 4) and worse without them (+0.030,
3 / 9). It moves Recursion's d5 cost from 0.720x (memos alone) to **0.637x Hinata units** (the s1 interleaved pairing, games 0-99;
Hinata ran only on those). Without the memos it buys 0.97x -> 0.91x and costs quality, so it is not proposed alone.

### Q28: the executor FALLBACK is rare in real games

When every FS root plan reads no-win, the FS commits nothing and the executor runs a FALLBACK SolveWithLookahead on a
fresh full budget (the "second search"). Census, 40 real games d5 b20 (`MTG_FD_TRACE`): 4 fallbacks in 2 games (gi 31
T1; gi 39 T1-T3). Bottom TRIAL games fall back far more often (98 of the 102 seen), but they are excluded from the cost
bar. So at the play setting the FS root's no-win ties rarely reach the second search; the Q28 gap is elsewhere.

### d3 gi 109 under the memos (I13's one exception to the 4x / 16x bar): root cause

Read off I13's r2 / r3 records (no new run): the memo-OFF arm itself is not monotone in budget on this game. OFF reads
6 at 1x, **7 at 4x** and 6 at 16x; ON reads 7 / 7 / 7 and 6 at 64x and at b0. The memos are an identity fold (same key,
uncut, same list), so they change no computed answer, only how far a finite budget reaches; at 4x the OFF arm lands on
the same 7 the ON arm reads at 1x. The 1x OFF 6 is a budget-path accident, not a line the memo arm cannot find (it finds
it at 64x and unbudgeted). No defect to fix.

### Q28 at the play setting (s3, d5 b20, memos + PBS on both arms, 200 games)

`m2off` = `MTG_RECURSION_M2_KROVIKAN` OFF (full main 2) paired against `pbm` (the USER's restricted main 2), games
0-199 (s1 + s2 pbm): **-0.030 turns (se 0.037), 31 better / 25 worse**, at **1.25x units** (45,288 -> 56,602 real
units / game; CPU 6,109 ms / game). The mean gap at d5 is under one se (Q28 was measured at d3 before), but 56 of 200
games change by a turn in either direction: the full main 2 is a different search, not a uniform improvement. The gap
mechanism is therefore per game, to be read by diffing the game logs of the 31 better games (`logs-s3/` vs
`logs-s1`/`logs-s2` pbm). Main 2 is the USER's rule; nothing changed.

## I15 integration (2026-12-26, integrator I15): memo SIZE (USER ruling), cross-deck data, Q28 at d5

Scratch: `build/scratch/claude/recursion/i15/` (`run.sh` / `run2.sh` pooled drivers at 3 threads, `mkx.py` suite-deck
manifests at each deck's shipped play setting = profile + the d5 row's budget, `scr.py` screen reader, `q28/` root
dumps). Threads: 3 at most (shared box).

### USER rulings for I15 (verbatim, relayed by the coordinator 2026-12-26)

- On the continuation memos: "We can't break "the hit charges what a miss would" for the shared cache. That was an
  intention design decision to keep games consistent everywhere. However, it sounds like your approach is more of a
  per-thread cache. In that case we should be evaluating what size we need. If you have already done that then let me
  know what size this requires."
- Follow-up: "That will be the big question mark, though. We cannot afford a huge per-thread cache."
- Follow-up: "But realistically I don't know why we need to test different numbers of threads that much. This is more
  of a thread specific size that we need to figure out."
- Coordinator's reading: the SHARED bp cache keeps hit == miss, never changed; the per-thread memos are acceptable in
  principle as a fixed part of the algorithm; the deliverable is ONE per-thread size (entries and MB) with the units and
  quality it buys; memory per thread is the deciding constraint; lead with the step memo; never derive the cap from
  RAM, cores or threads; one 1-thread vs 3-thread identity check only.
- Box cap (USER, relayed): 8 threads in total on this box (12 only when landing); I15's own runs stay at 3.

### Task 0: the memo SIZE (census + sweep; `b008d799f` census and caps, binary `bin4` = that src + the byte cap)

Shared cache unchanged (code check, `BpEnumEntryFor`): the memo is consulted only AFTER the shared bp cache missed or
refused, and stores only a list the shared cache refused (`bp_cost.uncut && !bp_cost.storable`); it never writes to the
shared cache and never changes its charging. A memo hit calls `NoteChargingSubsearch`, so every enclosing cacheable
computation is unstorable exactly as it is after a charging miss (mode 1 refuses anything that charged): the shared
cache's contents and its hit == miss pricing are the same with the memo on or off.

New knobs (sweep only; defaults byte-identical: 20 games `id4096` / `idstep` here equal I13's k4 `dm5` / k3 `smd5` in
digest and units, at 3 threads against k3 / k4's 4 threads): per-job `bp_memo_cap` (decision-memo entry cap, 0 = none,
default 4096) and `bp_memo_cap_kb` (a SIZE-based byte cap for either scope: a store that would pass it clears the memo
first; an entry larger than the cap alone is not kept). Sizes are `EntBytesSized`: element counts x sizeof (Plan 880 B,
Action 680 B), the map node, the lazy layout. The stored copy is copy-constructed, so its vectors' capacity equals
their size and the size-based figure is the real heap footprint (plus allocator headers). `MTG_BP_MEMO_CENSUS=1`
(print-only) reports per job: entries and KB per scope (median / p90 / max), peak entries / KB per thread, bytes per
entry, stores / hits / clears. Its KB figures are taken from the derivation's scratch list (capacity-based) and so
OVERSTATE the stored copy by up to ~1.5x; the byte-capped arms are bounded by their cap by construction.

Census (Recursion, 10 games each from seed 43000; trial games included, since they hold memory too):

| scope | scopes | entries / scope med / p90 / max | KB / scope med / p90 / max | bytes / entry avg / max |
|---|---|---|---|---|
| step memo, d5 b20 | 44,442 | 2 / 6 / 1,040 | 21 / 165 / 17,981 | 23 K / 1.06 M |
| decision memo (no cap), d5 b20 | 478 | 60 / 604 / 1,529 | 571 / 11,930 / 23,303 | 18 K / 1.06 M |
| step memo, d3 b10 | 26,573 | 1 / 6 / 971 | 21 / 157 / 9,910 | 24 K / 1.06 M |
| decision memo (no cap), d3 b10 | 425 | 47 / 327 / 975 | 440 / 6,954 / 12,473 | 19 K / 1.06 M |

Other decks (4 games each at the shipped play setting, decision memo uncapped): Hinata stores NOTHING (0 entries; its
derivations are all storable in the shared cache); Accomplished Alchemist 6 entries / 163 KB; Five Colour 20 / 79 KB;
Shades max 390 entries / 1.3 MB; **Buyback max 8,213 entries / 23 MB** (small entries, 3.2 KB avg, but many). The step
memo is NOT small in the worst case: its median step holds 2 lists (21 KB), but a rare step holds ~1,000 (18 MB), and
one game of the 20-game identity set peaked at ~50 MB.

Sweep (Recursion d5 b20, games 0-59, seeds 42000+g, one pooled batch `sw2`, paired with I13's k1 `bp` = memos OFF and
k4 `dm5` = both memos at the old 4,096-entry cap; real units exclude bottoming):

| arm | per-thread bound | mean vs OFF (se) | better / worse | real units / game (vs OFF) | vs 4,096 entries |
|---|---|---|---|---|---|
| step only, 512 KB | 0.5 MB | -0.017 (0.029) | 2 / 1 | 58,672 (0.867x) | 1.226x |
| step only, 2 MB | 2 MB | -0.017 (0.038) | 3 / 2 | 51,716 (0.764x) | 1.081x |
| decision, 2 MB | 2 MB | **-0.083 (0.055)** | 6 / 2 | 50,496 (0.746x) | 1.055x |
| decision, 8 MB | 8 MB | -0.067 (0.052) | 5 / 2 | 47,934 (0.708x) | 1.002x |
| decision, 64 entries | ~42 MB peak seen | -0.067 | 5 / 2 | 48,700 (0.719x) | 1.018x |
| decision, 256 entries | ~141 MB peak seen | -0.067 | 5 / 2 | 47,961 (0.709x) | 1.002x |
| decision, 1,024 entries | ~157 MB peak seen | -0.067 | 5 / 2 | 47,849 (0.707x) | 1.000x |
| decision, no cap | ~157 MB peak seen | -0.067 | 5 / 2 | 47,845 (0.707x) | 1.000x |

Readings: an ENTRY cap does not bound memory (entries run 1 KB to 1 MB), so the cap must be in bytes. At the same
bytes the decision scope beats the step scope (2 MB: 0.746x vs 0.764x, -0.083 vs -0.017), because its window holds the
lists the step memo throws away at every step change. The 4,096-entry cap never fired at d5 b20 (0 clears), i.e. the
committed memo was in effect unbounded (up to ~157 MB in the worst game).

The curve (decision scope, byte cap; `sw3` adds 1 MB / 4 MB, `sw4` = LRU eviction under the cap, binary `bin5`; same
games 0-59, same pairing). Share of the saving = (1 - units ratio) / (1 - 0.707), the unbounded memo's ratio:

| per-thread cap | clear-all: units vs OFF (share) | LRU: units vs OFF (share) | mean vs OFF, better / worse |
|---|---|---|---|
| 1 MB | 0.804x (67%) | 0.781x (75%) | -0.083, 5 / 1 (both) |
| 2 MB | 0.746x (87%) | 0.742x (88%) | -0.083, 6 / 2 (both) |
| 4 MB | 0.728x (93%) | **0.718x (96%)** | -0.067, 5 / 2 (both) |
| 8 MB | 0.708x (100%) | -- | -0.067, 5 / 2 |
| none (~16 MB median, ~157 MB worst) | 0.707x | -- | -0.067, 5 / 2 |

- Quality is flat across every cap (the same 5-6 better / 1-2 worse games); only units move.
- LRU eviction buys 1-8 points of the saving over clear-all at the same bytes (most at 1 MB, ~3 points at 4 MB).
- The step scope alone is dominated: at 2 MB it keeps 0.764x vs the decision scope's 0.746x, and uncapped it is NOT
  small (rare steps hold ~1,000 lists, ~50 MB in the worst game seen).
- Size accounting note: the size formula includes `sizeof` the map node, so adding the LRU bookkeeping fields to `Ent`
  (bin5) moved the clear points slightly (gi 1 at 2 MB: 41,435 -> 41,432 units). The constant must be chosen with the
  final formula frozen. Census neutrality and thread invariance: gi 1 at 2 MB on bin4 reads 41,435 units at 1 thread
  without the census and at 3 threads with it.

**Recommendation (USER decision: the size):** ONE memo, decision scope, a fixed per-thread size cap with LRU eviction:
**6 MB** (the smallest size that keeps Recursion under the 0.65x bar with PBS: 0.647x; ~97% of the saving), or 4 MB if
6 MB is too large (96% of the saving, but 0.652x with PBS). Fallback without LRU: 8 MB clear-all (0.645x). The separate step-scope memo is not needed (the decision scope subsumes it).
Hinata stores nothing in it (0 bytes); Buyback, the largest other user, is bounded by the same 4 MB.

### Q28 at the play setting: the 31 games a full main 2 wins (s3 `m2off` vs s1 / s2 `pbm`, d5 b20, memos + PBS both arms)

Tools: `i15/q28/` (`div.py` first divergence, `m2stat.py` main-2 action census, `one.sh` + `census.sh` root dump at the
divergence turn for both arms, `rdpar.py`). Every single-game replay reproduces its batch game (same win turn).

1. **The divergence is the same shape in the better and the worse games.** First divergence: better 18 at T1, 5 at T2,
   5 at T3, 1 at T4, 1 at T6 (1 in a main 2: gi 57); worse 18 at T1, 3 at T2, 3 at T3, 1 at T4 (1 in a main 2: gi 20).
   Nearly all are a T1 / T2 land or Faithless Looting / Ivory Tower choice in MAIN_1, before any main 2 has happened.
2. **What the full main 2 actually does is the same in every class.** Main-2 actions per game: better 1.61, worse 1.76,
   unchanged games 1.65 (Fateful Showdown 107 of the unchanged games' casts, then Firestorm, Conflagrate, Cathartic
   Reunion). None uses information main 1 lacked (goldfish combat reveals nothing); the main-2 kills follow a main-1
   draw (gi 12 T5: main 1 Fateful Showdown, main 2 Firestorm for the kill), i.e. the breakpoint's job.
3. **The mechanism is the SEARCH's model of later turns, not the real turn's main 2.** Root dump at the divergence
   decision (52 of the 56 games parse; the last completed pass of that turn's first decision):

| class | arm | best root tail (mean) | root plans reading no-win | roots all no-win |
|---|---|---|---|---|
| m2off better (30) | rule (`pbm`) | 6.83 | 81% | 3 |
| | full main 2 | **6.00** | 66% | 0 |
| m2off worse (22) | rule | 6.77 | 75% | 2 |
| | full main 2 | 6.68 | 66% | 0 |

   The plan LIST at the root is the same in both arms (gi 12: the same five T1 plans); what differs is the value the
   search gives the same plan. In the better games the full-main-2 search sees a line about one turn faster (6.00 vs
   6.83, matching the one-turn gain); in the worse games both see about the same best (6.68 vs 6.77) and the full-main-2
   arm loses to ordinary search variance. gi 12 (T1, rollout trace `MTG_FS_ROOT_DUMP_SIM`): under the rule 359 of 369
   playouts below the root never win by T8 (97%); with the full main 2, 425 of 512 (83%), and the extra wins come from
   the playout's main 2 casting what its main-1 draws made castable (T7 main 1 Fateful Showdown, main 2 Collective
   Defiance x4 for opponent life 2). Under the rule the greedy playout's main 1 never follows its own draws (I9 / I12's
   non-fixpoint), so the plans' tails read "no win" and the root choice falls to the no-win tie-break.
4. At d5 b20 the net gap is within noise (-0.030, se 0.037, 31 / 25): the full main 2 is a different search, better in
   some games and worse in others, not a uniform gain.

**Proposed first-search fix (not built):** the greedy playout beyond the horizon should do what the real executor does
after a mid-turn draw: open a breakpoint when its main-1 plan brought NEW options into hand or a castable flashback into
the graveyard (the USER's 2026-09-19 breakpoint rule, "exactly when there are NEW OPTIONS TO CONSIDER"), and re-solve
main 1 once per such event. I13's playout fixpoint re-solved main 1 unconditionally up to K times and measured +0.060
(se 0.066) at both settings (n 100, within one se, deleted); the draw-gated version is narrower and principled. It is
generic (every deck without a full main 2 plays its playout this way), so it needs a heurarm slot and a held-out A/B on
every deck that moves. Main 2 itself is the USER's rule and is unchanged.

### Cross-deck data for the memo (4 MB, LRU) and PASS_BUDGET_STOP (binary `bin5` = `7fbb0a557` src)

**Screen** (`x1`, binary `bin2`, 3 games per suite deck at its shipped play setting, seeds 61000+g, OFF vs memos (old
uncapped shape) vs memos + PBS): 43 of 81 decks byte-identical in digest AND units on both arms (incl. Hinata, Snow,
Stuffy Doll, Clerics, CMC Burn, Green Stompy, Modern Auras, Zombies, Storage Lands); 2 moved play in 3 games (Buyback,
Five Colour); 33 changed units only (the memo saves units on decisions whose budget does not bind, so play is unchanged
there). The A/B took every deck whose units moved by >= 0.5% or whose play moved (31 decks).

**A/B** (`x2`, one pooled batch, 3 threads, 4,712 jobs; held-out seeds 52000+g; n by cost: 60 / 30 / 16 games; arms OFF,
`m` = the memo at 4 MB LRU, `mp` = memo + PBS; Recursion on seeds 42000+g games 0-99 paired with I13 k1 `bp` = OFF):

| deck | n | memo: mean (se), b / w, real units | memo + PBS: mean (se), b / w, real units | play moved (m / mp) |
|---|---|---|---|---|
| **Recursion** | 100 | **-0.080 (0.042), 9 / 3, 0.748x** | **-0.090 (0.045), 11 / 4, 0.666x** | -- |
| Accomplished Alchemist | 60 | -0.017, 1 / 0, 0.954x | -0.017, 1 / 0, 0.954x | 1 / 1 |
| Auras | 60 | 0, 0.790x | 0, 0.790x | 0 / 0 |
| Beasts | 16 | 0, 0.973x | 0, 0.945x | 0 / 0 |
| Boars | 60 | 0, 0.890x | 0, 0.799x | 0 / 0 |
| Bruna | 60 | 0, 0.996x | 0, 0.939x | 0 / 1 |
| Buyback | 30 | -0.033, 1 / 0, 0.886x | -0.033, 1 / 0, 0.767x | 2 / 6 |
| Creature Giving | 60 | 0, 0.997x | 0, 1.046x | 0 / 1 |
| Creatureless Burn | 16 | 0, 1.000x | 0, 0.954x | 0 / 0 |
| Critter Lifegain | 60 | 0, 0.968x | 0, 0.968x | 0 / 0 |
| Donate | 30 | 0, 0.999x | 0, 0.986x | 0 / 1 |
| Eldrazi Displacer Flicker | 60 | -0.017, 1 / 0, 0.935x | 0, 0.920x | 1 / 0 |
| Landfall Elementals | 60 | 0, 0.985x | 0.000 (0.024), 1 / 1 (gi 38), 0.814x | 0 / 4 |
| Firebreathing | 16 | 0, 0.975x | 0, 0.975x | 0 / 0 |
| Five Colour | 30 | 0, 0.996x | 0, 0.766x | 0 / 0 |
| Gods | 16 | 0, 0.968x | 0.000 (0.091), 1 / 1 (gi 0), 0.586x | 0 / 2 |
| Jumbo Cactuar | 60 | 0, 0.584x | 0, 0.584x | 0 / 0 |
| Keep Mana | 60 | 0, 0.985x | 0, 0.753x | 0 / 2 |
| Kitty Equipment | 60 | 0, 1.000x | 0, 0.888x | 0 / 0 |
| Landfall | 60 | 0, 0.969x | 0, 0.969x | 1 / 1 |
| Lifegain Heliod Combo | 60 | 0, 0.996x | 0, 0.996x | 0 / 0 |
| Maze's End | 30 | 0, 0.984x | 0, 0.861x | 1 / 1 |
| Merfolk Turns | 60 | 0, 1.000x | 0, 0.892x | 0 / 0 |
| Midrange Burn | 60 | 0, 0.975x | 0, 0.975x | 0 / 0 |
| Mill | 60 | 0, 0.989x | 0, 0.909x | 0 / 2 |
| 1 Drop Burn | 60 | 0, 0.772x | 0, 0.772x | 0 / 0 |
| Prevent Damage | 60 | 0, 1.000x | +0.017 (0.017), 0 / 1 (gi 42), 0.650x | 0 / 4 |
| Shades | 30 | -0.033, 1 / 0, 0.833x | -0.033, 1 / 0, 0.796x | 1 / 1 |
| Shadowborn Apostle | 60 | 0, 0.901x | 0, 0.695x | 0 / 4 |
| Vampires | 60 | 0, 0.949x | 0, 0.595x | 0 / 0 |
| Walls | 30 | 0, 0.935x | 0, 0.902x | 0 / 0 |
| Wellwisher Elves | 60 | 0, 0.816x | 0, 0.814x | 0 / 0 |

(A deck's "0" = 0.000 with no game changed by a turn. "Play moved" = games whose digest differs from OFF.)

- Every deck's aggregate is net <= 0 on both arms except Prevent Damage + PBS (+0.017, one game, gi 42); Elementals and
  Gods + PBS are 0.000 net (one game each way). Recursion's three memo-slower games (27, 57, 75) are I13's known ones.
- **Recursion PRIMARY at 4 MB LRU + PBS: 45,221 real units / game (games 0-99) / Hinata 69,405 = 0.652x** (the uncapped
  memo + PBS read 44,227 = 0.637x; the 4 MB cap costs +2.2% units). Hinata is byte-identical under both levers (it
  stores nothing in the memo; PBS does not touch its X ladder).

**x3** (same binary, 2 threads; Recursion games 0-99 seeds 42000+g, paired with k1 `bp`):

| memo size + PBS | mean vs OFF (se), b / w | real units / game | PRIMARY (/ Hinata 69,405) |
|---|---|---|---|
| uncapped (I14 `pbm`) | -0.010 vs memos (I14) | 44,227 | 0.637x |
| 8 MB clear-all | -0.090 (0.045), 11 / 4 | 44,790 | **0.645x** |
| 6 MB LRU | -0.090 (0.045), 11 / 4 | 44,906 | **0.647x** |
| 4 MB LRU | -0.090 (0.045), 11 / 4 | 45,221 | 0.652x (over the bar by 0.2%) |

Identical win turns in all three capped arms (same 11 better / 4 worse games). So the bar needs >= 6 MB per thread with
LRU (or 8 MB clear-all); 4 MB is 0.002 over.

**Recovery of every slower game** (lever ON / OFF win turn; `x3`, one pooled batch):

| game | 1x OFF / ON | 4x ON / OFF | 16x ON / OFF |
|---|---|---|---|
| Elementals gi 38 (+PBS) | slower by 1 | **4** / 4 | 4 / 4 |
| Gods gi 0 (+PBS) | slower by 1 | **5** / 5 | 5 / 5 |
| Prevent Damage gi 42 (+PBS) | slower by 1 | 6 / 5 | **5** / 5 |
| Recursion gi 23 (+PBS) | slower by 1 | 6 / 6 | 5 / 5 |
| Recursion gi 27 (memo; +PBS) | 5 / 6 | **5** / 6; 5 / 6 | 5 / 5 |
| Recursion gi 57 (memo; +PBS) | 5 / 6 | **5** / 5; 6 / 5 | 5 / 5 |
| Recursion gi 75 (memo; +PBS) | 5 / 6 | **5** / 6; 5 / 6 | 5 / 5 |

Every slower game recovers by 16x (d8 b0 not run: these Recursion games already take 10-20 minutes at 16x with bottoming).
Identity at 1 vs 3 threads (4 MB LRU + PBS, Recursion games 0-5, `t1` vs `x2`): digests and units identical.

**Decks that would need GT accepted if adopted** (play moved in the A/B; generic levers, so every deck whose decisions
bind can move): memo alone: Accomplished Alchemist, Buyback, Eldrazi Displacer Flicker, Landfall, Maze's End, Shades
(plus Recursion, not in the suite). Memo + PBS adds: Bruna, Creature Giving, Donate, Landfall Elementals, Gods, Keep Mana,
Mill, Prevent Damage, Shadowborn Apostle. The 43 screen-identical decks (Hinata among them) need nothing; the other
units-only decks may move on seeds not sampled, so landing re-runs smoke / regression and accepts what moves.

## I16 integration (2026-12-27, integrator I16): PBS opt-in, the frozen memo size, d8 b0 recovery, Q28 playout breakpoint rule

Scratch: `build/scratch/claude/recursion/i16/` (`run.sh` pooled driver; `d8/` single-game d8 b0 repros, `one.sh` /
`q.sh`; `id/` identity manifests + `idchk.py`; `mkq.py` Q28 manifests; `rc/` the Q28 root-cause runs). Threads: 3 at
most, builds included (MTG_BUILD_JOBS=2 beside one engine thread, or engine runs paused).

### USER rulings for I16 (verbatim, relayed by the coordinator 2026-12-27)

- Q28 (2026-12-26): "I consider it a bug if we have to open main 2 just to reconsider options." and "Unless it is truly
  something relevant to going after combat (like the Krovikan Horror Sacrifice) it should be either considered by the
  original line or after a breakpoint. We often seem to use the second main as a crutch to fix issues with our line or
  breakpoint handling."
- Open USER decisions carried: the memo SIZE (recommended 6 MB LRU, one decision-scoped memo) and whether
  PASS_BUDGET_STOP is generic or a Recursion-only opt-in. Both are now one-line flips (below).

### 1. PASS_BUDGET_STOP: the per-deck opt-in route (`DecisionProvider::PassBudgetStopOptIn`)

- `MTG_PASS_BUDGET_STOP` unset: the stop runs where the provider opts in (`RecursionProvider` only) AND the decision
  memo is on (`MTG_BP_DECISION_MEMO`): I14 measured the stop only beside the memo (0.000 net, 200 games) and worse
  without it (+0.030, 3 / 9), so the opt-in never runs it alone. `=1` every deck, `=0` no deck; the per-job heurarm flag
  wins over both. Generic default stays OFF; every other deck is byte-identical by construction.
- The flips: Recursion-only = adopt the memo (nothing else to change); generic = `PassBudgetStopOptIn()` returns true
  in the base `DecisionProvider` (then every deck gets it with the memo, exactly the `mp` arm of the I15 A/B).

### 2. The memo's size, frozen (`bpstepmemo`, TurnSolver.cpp)

- ONE memo: `MTG_BP_DECISION_MEMO` alone is the whole candidate shape (decision scope, cleared on the decision epoch;
  the step memo is implied). Its bound is a named constant, `kBpMemoBytes = 6 MiB` per thread, with LRU eviction
  (`kBpMemoLru = true`). Still DEFAULT OFF until the USER rules on the size; adopting it is flipping that one flag.
- The size formula is FROZEN (`EntBytesFrozen`): element counts times LITERAL weights, never `sizeof()` or
  `capacity()`. The weights are the 7fbb0a557 sizes (Linux x86-64 GCC), read off the compiler (a `-fsyntax-only` probe
  over TurnSolver.cpp): map node 992 (pair<const Key, Ent> 976 + two links), Plan 880, Action 680 (actions,
  breakpoint_actions, the lazy action pool), human pre-tap 104, every pin / target / bp_pre / prophets slot 4,
  would_drop name 32; the lazy layout's size_t vectors 8, int vectors 4, fan_kind 1; the order's perm / fan_bp_base 4.
  So it reproduces the I15 sweep's clear points exactly, does not move when Plan / Action / Ent change, and is the same
  on every platform (MSVC's sizeof differs; the old formula would have evicted at different points on Windows). What it
  depends on, stated in the code: those literals and the element counts of the fields it names; a field added later is
  not counted until a term is added (a play change, measured as one).
- Sweep knobs: the 4,096-ENTRY cap (`bp_memo_cap`, `MTG_BP_DECISION_MEMO_CAP`) is deleted (an entry count bounds
  nothing; the manifest key is accepted only as 0 so the I15 manifests replay, any other value aborts the parse).
  `bp_memo_cap_kb` / `MTG_BP_MEMO_CAP_KB` and `bp_memo_lru` / `MTG_BP_MEMO_LRU` stay as DIAGNOSTIC overrides of the fixed
  size; `MTG_BP_STEP_MEMO` alone stays as a DIAGNOSTIC (the I13 step scope, uncapped unless the KB override).
- Play is byte-identical with the defaults (the memo is OFF), and the I15 arms replay exactly (identity check below).

### 3. The formal recovery bar: every slower game at `--depth 8 --budget-ms 0` (binary `bin5` = 7fbb0a557 src)

Single-game repros (`d8/`, one-job manifests cut from I15's `x2` jobs: same seed, game_index, deck, profile and arm flags,
with `depth 8`, `budget_ms 0`, and `ignore_play_profile` for the decks with a value_play depth; 1 thread each,
`MTG_RSS_CAP_GB=4`). At an unlimited budget the pass budget stop is inert (`Unlimited()` returns at once), so the `mp`
run also stands for the memo-only (`m`) arm of gi 27 / 57 / 75.

| game | play setting: base / lever | d8 b0 (lever arm) | recovers | wall (bottoming) |
|---|---|---|---|---|
| Landfall Elementals gi 38 (memo + PBS) | 4 / 5 | **4** | yes | 13 s |
| Prevent Damage gi 42 (memo + PBS) | 5 / 6 | **5** | yes | 15 s |
| Gods gi 0 (memo + PBS) | 5 / 6 | **5** | yes | 7 s |
| Recursion gi 23 (memo + PBS) | 5 / 6 | **5** | yes | 8 s |
| Recursion gi 27 (memo; memo + PBS) | 5 / 6 | **5** | yes | 33 s |
| Recursion gi 57 (memo; memo + PBS) | 5 / 6 | **5** | yes | 1,410 s (1,237 s bottom trials) |
| Recursion gi 75 (memo; memo + PBS) | 5 / 6 | **5** | yes | 38 s |

Every slower game of the memo and memo + PBS arms recovers at d8 b0 (all within the 4 GB single-game cap; gi 57's
mulligan bottom trials are 88% of its wall). The earlier "d8 b0 does not fit 4 GB" note (I7 / I11) was about other games
on older trees.

### Identity check for 1 and 2 (`id1`, binary `binA` = the I16 src, one pooled batch, 2 threads, 99 jobs): 99 / 99 identical

Digest AND units against I15's rows (`idchk.py`):

- Prevent Damage (gi 0-6, 42), Gods (0-7), Landfall Elementals (0-6, 38): the `off`, `m` (memo 4 MB LRU) and `mp`
  (+ the generic flag) arms of `x2`, 72 jobs: identical. The opt-in is present and moves none of them.
- Hinata, 3 games (seeds 61000+g, shipped setting) on `binA` vs `bin5`: identical.
- Recursion (gi 0-3, 23, 27, 57, 75): the memo flags WITHOUT the PBS flag (the opt-in supplies it) == `x2 mp`; the
  memo flags with `MTG_PASS_BUDGET_STOP` false == `x2 m`; `MTG_BP_DECISION_MEMO` alone (no knobs: the 6 MiB LRU
  constant, the frozen formula, the opt-in) == `x3 pl6m` (6 MB LRU + PBS). So the frozen formula reproduces the I15 clear
  points, and adopting the memo is exactly the measured "6 MB LRU + PBS" row (0.647x Hinata).

### 4. Q28 first-search fix: the playout's breakpoint rule (`MTG_PLAYOUT_BP_RESOLVE`, heurarm, DEFAULT OFF while measured)

**Why I13's unconditional fixpoint lost (root cause).** `MTG_PLAYOUT_BP_RESOLVE_ALL=1` (diagnostic, whole process) is
I13's fixpoint made generic: re-solve main 1 after every playout plan and apply whatever the greedy finds, up to 4 times.
On Recursion it reproduces I13's `k2 bpfxp` games exactly (17 / 17 digests of the worse games). Its counters
(`MTG_PLAYOUT_BP_STATS`, the 17 games it made worse, d5 b20): 203,753 re-solves, 132,628 empty, 71,125 applied, and
**31,147 of the applied plans (44%) used no new option**: they cast OLD cards the first greedy plan had declined. Such a
plan is the first plan's sibling that the first solve already ranked below the plan it chose (the `MTG_BP_NEW_ONLY`
argument); applying it afterwards overrules the playout's own choice on a board that has nothing new, so the playout
becomes "spend everything" rather than "follow the draws". That re-ranks which root plans tie (I13's gi 50: Mountain
vs Arid Mesa on T1), not which win.

The gated rule (new options only, plan applied only if it uses one; binary `binA`) on the SAME games:

| game set (from I13's k2, d5 b20) | n | unconditional (ALL) vs base | gated vs base | applied re-solves that used no new option |
|---|---|---|---|---|
| the fixpoint's worse games | 17 | +19 turns (17 worse) | **+6** (6 worse, 11 recover) | ALL 31,147 of 71,125; gated 0 (8,574 found and dropped) |
| the fixpoint's better games | 10 | -13 turns | **-9** (gi 24, 38, 40, 59, 65 (8 -> 5), 69 kept) | ALL 23,284 of 48,171; gated 0 |

So 13 of the unconditional version's 19 lost turns came from the old-only applications; the gate removes them and keeps
most of the gain. (Real units on the worse set: ALL 1.244x, gated 1.143x of base.)

**The gated rule (`aafb46893` + `0df285f82`).** Beyond the horizon only (`turn_depth <= 0`, the HorizonLeaf playout),
after main 1's plan: if it brought NEW options -- a card that entered the hand whose name is not still held from before
and whose cost the total available mana covers (site 9's castable-now test), a drawn land while a drop is left, or a
flashback that became castable in our graveyard (`GyFlashbackKeys`, site 9's own key; a flashback the plan-start
enumerator already offered as a same-main pending cast is not new) -- re-solve main 1 once (greedy) and apply that plan
ONLY IF it uses a new option; repeat per new event, at most 4 times. Generic (every deck's playout); a searched turn is
untouched; main 2 unchanged. Unit test `test_playout_bp_resolve.cpp` (mtg-test-recursion and mtg-test): Looting draws
Collective Defiance with the opponent at 3 -- OFF wins T6, ON wins T5 in the same main; nothing new (two Mountains) ->
identical playouts. 90 / 90 Recursion unit tests pass; all 799 scenarios pass with the rule ON (`binA`).

**q2 (binary `binB` = `0df285f82` src, one pooled batch, 2-3 threads, 801 jobs).**

Recursion (seeds 42000+g, paired against I13's `k1` = the committed play, and I15's `x3 pl6m` for the memo arm; real
units exclude bottom trials):

| arm | n | mean (se) | better / worse | real units / game | slower games |
|---|---|---|---|---|---|
| d5 b20, rule vs committed (k1 `bp`) | 100 | **-0.010 (0.061)** | 9 / 11 | 67,865 -> 69,960 (1.031x) | 0, 4, 6, 13, 35, 37, 41, 42, 57, 74, 97 |
| d3 b10, rule vs committed (k1 `b3`) | 100 | **-0.040 (0.065)** | 14 / 14 | 42,533 -> 42,284 (0.994x) | 0, 4, 13, 18, 23, 35, 37, 41, 53, 57, 62, 73, 94, 97 |
| d5 b20, memo (6 MiB) + PBS + rule vs memo + PBS (`pl6m`) | 100 | +0.010 (0.044) | 9 / 10 | 44,906 -> 44,714 (0.996x) | 4, 10, 13, 35, 37, 40, 41, 42, 74, 97 |
| identity: no flags vs k1 (10 d5 + 5 d3 games) | 15 | 0 | 0 / 0 | identical digests and units | -- |

(The identity rows also confirm the opt-in's coupling: Recursion with no memo runs no PBS.)

Suite screen (3 games per deck, seeds 61000+g, shipped play setting, off vs rule): 48 decks byte-identical (digest and
units), 29 units-only (mostly +0-3%; Maze's End +16%, Modern Auras +5%, Coinflip +5%, Donate +4.5%), 4 moved play:
Buyback (0 turns), Hinata (0 turns, but its seed-61000 g0 game took 8.6x units on a changed line), Mill (-1 turn), Niv
(-1 turn). Hinata held-out cost probe (`hin10`, seeds 62000+g, 10 games): no game moved, real units 1.028x.

Reading so far: the gated rule removes the unconditional version's damage (13 of its 19 lost turns) and is neutral on
Recursion at both settings (within one se, more games better than worse at d3), at ~+3% units at d5 (memo arm 0.996x).
The adoption measurement is running (below).

Note (I16): the PBS-alone gi 90 non-recovery (I14) is now moot by construction: the opt-in never runs the stop without
the decision memo, and `MTG_PASS_BUDGET_STOP=1` (every deck, memo or not) is not a proposed setting.

## I17 integration (2026-12-27, integrator I17): the rule's held-out A/B (q3), d8 b0 recovery, root cause, the drawn-land fix

### q3: the gated rule, held-out (binary `binB` = `0df285f82` src, one pooled batch, 2 threads, 1,040 jobs, seeds 52000+g)

Per deck, rule ON vs OFF at the shipped play setting (b20; real units exclude bottom trials):

| deck | n | dturn (ON - OFF) | better / worse | moved | real units |
|---|---|---|---|---|---|
| Buyback | 60 | **-2** | 2 / 0 | 4 | 0.971x |
| Donate | 30 | **-2** | 2 / 0 | 3 | 1.217x |
| Mill | 60 | **-1** | 2 / 1 (gi 1: 5 -> 6) | 7 | 1.061x |
| Hinata | 60 | 0 | 0 / 0 | 2 | 1.046x |
| Snow | 30 | 0 | 0 / 0 | 1 | 1.055x |
| Coinflip | 30 | 0 | 0 / 0 | 1 | 1.03x |
| Modern Auras | 30 | 0 | 0 / 0 | 0 | 1.001x |
| Walls | 30 | 0 | 0 / 0 | 0 | 0.989x |
| Maze's End | 30 | **+1** | 0 / 1 (gi 4: 4 -> 5) | 6 | 1.082x |
| Niv-Mizzet | 60 | **+1** | 0 / 1 (gi 21: 4 -> 5) | 3 | 0.987x |
| Recursion d5 b20 (`h5g` vs `h5off`) | 100 | **+3** (mean +0.030, se 0.052) | 10 / 14 | 64 | 0.999x |

Sum over the ten suite decks -3; with Recursion 0. Maze's End, Niv and Recursion are above the net <= 0 bar.
(Recursion across every arm measured so far: q2 d5 -1, q2 d3 -4, q2 memo arm +1, q3 d5 +3.)

### d8 b0 recovery (the formal bar)

- `i16/d8q` (q2's 17 slower games, rule ON, d8 b0): **17 / 17 recover** (gi 0, 4, 6, 13, 18, 23, 35, 37, 41, 42, 53, 57,
  62, 73, 74, 94, 97; the longest, gi 35, took 46 min).
- `i17/d8r` (q3's slower games, rule ON, `binB`, d8 b0; recovery = d8 b0 turn <= q3's OFF turn):
  Recursion **14 / 14 recover** (gi 3, 9, 20, 23, 32, 42, 47, 55, 65, 66, 69, 71, 78, 87; 2 s to 17 min each);
  Niv gi 21 recovers (4); Mill gi 1 recovers (5); **Maze's End gi 4 does not (d8 b0 = 5 vs OFF's 4)**.
- Maze's End gi 4 is not a line either arm can find: **OFF at d8 b0 also plays T5** (binC, rule off), and it makes the
  same T1 choice as the rule (Gruul Guildgate, not Maze's End). OFF's b20 T4 runs through a T3 Maze's End fetch (a
  library search, so a shuffle) and the T4 Guild Summit / Sylvan Scrying draws after it; OFF's own deep search does not
  take that line (not verified why; the post-shuffle draws are the likely reason), and with more budget OFF abandons it
  too (b80: T5). Read as a lucky baseline, not a rule loss.

### Root cause of the worse games (single-game repros, game-log diffs, root dumps)

None of the three worse games examined is the rule playing a worse line; each is a root decision that sits on a tie or on
a budget-starved estimate, and the rule moves it by changing what the playouts cost or which no-win board they end on:

- **Recursion gi 23 (5 -> 6): budget re-pricing.** First divergence T3: OFF plays Bloodstained Mire + Buried Alive (tail
  5 at the root, won T5); ON reads that same root plan as no-win (tail 9) and plays Arid Mesa + Collective Defiance (tail
  6). At b40 the rule ON finds Buried Alive -> 5 and wins T5 (both arms at b40 and b80: T5). The T5 line is inside the
  searched window; the ON arm's playouts cost more per node (the re-solves), so at b20 it completes fewer passes and the
  line is not reached. Cost at d3 b0 on this game: 25.0 s -> 30.6 s; `[playout-bp]` plans 9,260, events 7,385, applied
  3,954, old-only 696, **empty 2,735 (37% of re-solves)**.
- **Maze's End gi 4 (4 -> 5): OFF's T4 is a shallow-pass estimate that OFF itself abandons.** First divergence T1: OFF
  plays Maze's End (tail 5), ON Gruul Guildgate (Maze's End reads 9). OFF at b80 runs a deeper pass in which Maze's End
  reads 9 and Gruul 5, and plays T5, the ON result. The rule changed a T1 playout that Sylvan Scrying (a library shuffle)
  sits in, so the downstream draws differ.
- **Niv gi 21 (4 -> 5): the no-win tie-break.** Every T1 root plan reads no-win (tail 9). The choice falls to the leaf
  tie-break, which the rule changes through the playouts' end boards; the two arms Ponder differently and the draws
  diverge from T1.

### A defect found in the rule: a DRAWN LAND was never played (fixed in I17)

The rule lists "a drawn land while a drop is left" as a new option, but a depth-0 plan does not carry its land
(`land_decided` false: the executor's greedy land fallback plays it when the plan is applied). So a re-solve whose new
option was the land read as EMPTY (no actions, no `land_to_play`) or as old-only, and was never applied: the event cost a
re-solve and the drawn land waited a turn with the drop unused -- exactly the "wait for the next turn" defect the rule
exists to remove. The depth-0 solve also does not count a fallback land's mana, so "apply the plan anyway" is not enough
(first attempt: the unit test below still read T6 -- the re-solve planned nothing, the land went down, and the Defiance it
paid for was by then an old card). Fix (`PlayoutBpNewOptions` `land_ev`): when a drop is left and every land in hand
entered during the plan (so the greedy fallback can only play a new land), play the drop first, as the executor's
fallback would, then re-solve on the board with its mana; that plan is {land, X}, the `MTG_BP_NEW_ONLY` continuation (it
uses the new card), so it is applied even when X is an old card. Not when the first plan decided its land explicitly (a
declined drop stands). Unit test added
(`test_playout_bp_resolve.cpp`: three Mountains, drop open, Looting draws a Mountain and Collective Defiance; OFF T6,
ON T5). Measurement below.

Unit tests 91 / 91 (`mtg-test-recursion`), scenarios **799 / 799 with the amended rule ON** (`binC` = `4e95b9511` src).

### a1 / a2: the amended rule, held-out (binary `binC` = `4e95b9511` src; one pooled batch each, 2 + 1 threads)

`a1` = the rule ON for q3's full game sets (seeds 52000+g), paired against q3's OFF rows; 32 OFF rows re-run on `binC`
are byte-identical to `binB` (digest and units), so the pairing holds. `a2` = new seeds, both arms in the batch
(Recursion gi 100-199, Maze's End gi 30-89, Niv gi 60-119).

| deck | a1 (q3 seeds) vs OFF | vs the unamended rule | a2 (new seeds) | all held-out, amended rule |
|---|---|---|---|---|
| Buyback | -2 (2 / 0), 0.981x | identical | -- | **-2** / 60 |
| Donate | -2 (2 / 0), 1.217x | identical | -- | **-2** / 30 |
| Mill | -1 (2 / 1: gi 1 5 -> 6), 1.050x | 3 digests moved, 0 turns | -- | **-1** / 60 |
| Maze's End | **-1** (2 / 1: gi 4), 0.940x | -2 turns (10 moved) | -2 (3 / 1: gi 83 5 -> 6), 1.071x | **-3** / 90 |
| Hinata, Snow, Coinflip, Modern Auras, Walls | 0 | identical | -- | 0 |
| Niv-Mizzet | +1 (0 / 1: gi 21), 0.987x | identical | +2 (1 / 2: gi 85 5 -> 7, gi 97 5 -> 6), 1.036x | **+3** / 120 |
| Recursion d5 b20 | +3 (10 / 14), 0.999x | identical (the land fix never fires there) | 0 (11 / 11), **0.900x** | **+3** / 200 (21 / 25), mean +0.015 |

All decks together: **-2**. Recursion at d3 b0 (`a1`, 40 games, both arms): **no win turn changes** (6 digests moved),
units 0.992x -- at unlimited budget the rule is neutral on Recursion and slightly cheaper.

d8 b0 for the amended rule's new slower games (`i17/d8s`, `binC`): Maze's End gi 83 recovers (5), Niv gi 85 (5 -> 7)
and gi 97 recover (5), and **all 11 of a2's Recursion slower games recover** (gi 104 7, 110 5, 113 5, 117 5, 129 5, 141 6,
148 6, 155 5, 164 5, 191 6, 198 5; each <= its OFF turn; 5 s to 30 min, I18 read).

### Niv gi 85 (5 -> 7): what moves

T1: OFF plays Island and holds Preordain (root tail 5), ON casts Preordain T1 (Island-hold reads 6, Preordain 6; the tie
goes to Preordain). Not budget: ON still reads the hold line 6 at b40 and b80 (OFF 5 at both); d8 b0 recovers (5).
OFF's 5 comes from a node at T5 (board with Curiosity) whose playout casts Ponder in main 1, draws Niv-Mizzet, and kills
in the playout's MAIN 2 (Niv-Mizzet + Ponder). Under the rule the searched tree never reaches that node: the playouts'
values at T2-T4 re-rank the searched choices. Niv has a full playout main 2, so the rule moves a drawn card's cast from
the greedy main 2 into a greedy main-1 re-solve; the remaining open lead is whether that re-solve picks a worse plan
than the main-2 solve would on the same board (not yet isolated: it needs the T5 board as a fixture with both arms).

### Status (I17)

- The rule does not yet meet the per-deck bar: Recursion +3 / 200 and Niv +3 / 120 (both within one se of 0; Maze's
  End moved from +1 to -3 with the land fix and more games). Every slower game examined is a tie, a no-win tie-break, or
  a budget re-pricing, and every slower game recovers at d8 b0 except Maze's End q3 gi 4, whose OFF baseline itself
  plays T5 at d8 b0.
- `MTG_PLAYOUT_BP_RESOLVE` stays DEFAULT OFF.

## I18 integration (2026-12-27, integrator I18): the memo made generic, the playout rule's Niv root cause and scope

Scratch: `build/scratch/claude/recursion/i18/` (`run.sh` pooled driver, `mkv1.py` the memo validation manifest,
`pairs.py` within-run off vs g per deck; binaries `binD` = `41d101b08` src).

### 1. The decision memo, GENERIC (`41d101b08`; USER 2026-12-27 default taken by the coordinator)

- A sixth tier-1 ledger category, `bpmemo` (`core/Tier1Ledger.h`): fixed **6 MB per thread** (`MTG_TIER1_BPMEMO_MB`;
  0 = unbounded, diagnostic), LRU, counted by the memo's frozen literal-weight formula (`EntBytesFrozen`, never
  `sizeof`), cleared on the decision epoch AND explicitly per game (`ClearPerGameCaches` -> `bpstepmemo::ClearPerGame`).
  `MTG_TIER1=0` does not change it (it has no legacy bound). The ledger total is now **86 MB per thread** (tt 8, fsl 16,
  m1memo 8, gamelc 24, mana 24, bpmemo 6), inside the USER's 50-100 MB range; plus the 24 MB in-win cache as before.
- `MTG_BP_DECISION_MEMO` **default ON for every deck** (`=0` / per-job `false` turns it off). PASS_BUDGET_STOP stays the
  Recursion opt-in (it runs only beside the memo, so Recursion's shipped shape is unchanged: memo + PBS).
- Residency depends only on the thread's own game (the epoch is thread-local; the size formula is literal), so play is
  the same at any thread count and on any machine.
- Unit tests 91 / 91 (`mtg-test-recursion`, memo ON).

**v1: the generic memo, held-out** (binary `binD` = `41d101b08` src, one pooled batch, 2 threads, 3,409 jobs, seeds
56000+g; arms `off` = per-job `MTG_BP_DECISION_MEMO` false, `g` = the new defaults; every deck of the I15 `x2` set at
its shipped play setting, n by cost 60 / 30 / 16; Recursion d5 b20 and Hinata b30 100 games each on the SAME seeds):

| deck | n | dturn (g - off) | better / worse | play moved | real units g / off |
|---|---|---|---|---|---|
| **Recursion** (memo + PBS opt-in) | 100 | **-10** (mean -0.100, se 0.036) | 10 / 1 (gi 48: 6 -> 7) | 37 | **0.607x** |
| Jumbo Cactuar | 60 | -1 | 1 / 0 | 1 | 0.546x |
| Eldrazi Displacer Flicker, Maze's End, Shades | 60 / 30 / 30 | 0 | 0 / 0 | 1 each | 0.883x / 0.928x / 0.628x |
| the other 26 decks | | 0 | 0 / 0 | 0 | 0.856x (Buyback) to 1.000x; Hinata 0.999x |
| Gods | 16 | 0 | 0 / 0 | 0 | **1.175x** (one game, below) |

- **Every deck net <= 0.** The one slower game is Recursion gi 48 (d8 b0 replay below).
- **Recursion PRIMARY (memo + PBS, the new defaults): 43,990 real units / game vs Hinata 70,858 (same batch, same 100
  seeds) = 0.621x** (bar 0.65x). Memo off: 72,460 / 70,898 = 1.022x. CPU (bottoming excluded) 0.355x Hinata.
- **Gods gi 0: units 218,938 -> 434,411 with play, digest and wall unchanged** (239 s both arms): the deck's aggregate
  1.175x is this one game (every other Gods game is identical in units). Not a play change; noted as a cost anomaly
  (likely the memo hit's `NoteChargingSubsearch` keeping an enclosing computation out of a free-hit cache, so it is
  recomputed and charged), not yet root-caused.
- **PD gi 42 under GENERIC PBS (memo default + `MTG_PASS_BUDGET_STOP`) at d8 b0: T5** = OFF's turn (recovers; the I16
  4 MB run also read 5). The open PBS-generic USER question now has its recovery data.
- GT that moves when this lands (play moved here): Recursion (not in the suite), Jumbo Cactuar, Eldrazi Displacer
  Flicker, Maze's End, Shades; the I15 list adds Accomplished Alchemist, Buyback, Landfall on other seeds. Landing re-runs
  smoke / regression and accepts what moves.

### 2. The playout rule (Q28): Niv gi 85 root cause, a defect that disabled the drawn-land path, the amended rule (`448deec62`)

Still DEFAULT OFF (the bar is the USER's; I17 read Niv +3 / 120 and Recursion +3 / 200).

- **Niv gi 85: the I17 lead is refuted.** The T5 board (OFF's win=5 playout start) as a fixture
  (`test_playout_bp_resolve.cpp`, three library orders): the playout reads **5 under both arms** -- the rule's main-1
  re-solve does fire (3 events, 3 applied) and does not lose the kill. What moves is one level up: in the first T3
  rollout of the Island-hold scan, the T4 playout solve picks **"Saprazzan Skerry: Curiosity"** (Signet + Preordain left
  for main 2, after the Curiosity combat draw) under OFF, which reaches the T5 kill, and **"Saprazzan Skerry: Signet +
  Preordain + Curiosity"** in main 1 under the rule. Niv has a FULL playout main 2: a card main 1 draws is already
  considered in the same turn, after combat and with what combat drew. The rule there removes no "wait a turn" defect;
  it only moves casts ahead of the combat draw. That is the USER's exception ("truly something relevant to going after
  combat"). **Amendment (scope): the rule runs only where the playout has no full post-combat main** (`second_main`
  false; `MTG_PLAYOUT_BP_RESOLVE_M2DECKS=1` restores the I17 scope as a diagnostic). Niv, Buyback, Donate, Modern
  Auras and Hinata are full-main-2 decks (probe: 0 rule plans), so they are byte-identical to OFF by construction
  (Buyback's and Donate's -2 go with it). The rule stays active on Mill, Snow, Coinflip, Walls, Maze's End and Recursion.
- **A defect in the rule, found with `MTG_PLAYOUT_BP_TRACE=1` (print-only) on Recursion gi 23: hand cards are name-only
  placeholders** (`DeckLoader::MakePlaceholder`, empty type mask; the zone-card trap), so the rule's raw `c.IsLand()` was
  false for every land in hand. Consequences in real play: (a) I17's drawn-land path (`land_ev`) NEVER fired (the unit
  test passed because it builds cards from full definitions); (b) every drawn land passed the non-land branch as a
  ZERO-cost "castable" spell, so it was a new option even with no land drop left. On gi 23 (d5 b20) land-only events
  (Bloodstained Mire, Reliquary Tower, Rakdos Carnarium, Mountain) were the largest group of re-solves and came back
  empty or old-only nearly every time: re-solves charged for nothing, which is the "budget re-pricing" I17 saw.
  Fix: `ZoneCard(c).IsLand()`. A placeholder-card unit test now covers it.
- **Amendment (lands): a land is a new option only as `land_ev`** (every land in hand new, drop open, the first plan
  left its land to the fallback): it is played first and the re-solve runs on its mana. A new land while an old land is
  still held is not one (the turn's land play already passed on a land, and a depth-0 re-solve plans no land).
  `MTG_PLAYOUT_BP_LAND_NAME=1` restores the old land-name rule (diagnostic).
- gi 23, d5 b20, the rule ON: re-solves 3,246 -> 2,346, empty 1,169 -> 246, old-only 310 -> 152, drawn lands played
  333 (was 0). The game still reads 6 (OFF 5; recovers at b40 and at d8 b0, I17).
- Tests: 5 / 5 playout-rule cases (the two new ones: the Niv board, the placeholder drawn land).

## I19 integration (2026-12-27, integrator I19)

Scratch `build/scratch/claude/recursion/i19/` (`one.sh <manifest> <tag> <bin> [ENV=V...]`: one thread, 4 GB cap, game
traces; `binH` = `448deec62` src + print-only diagnostics below).

### Recursion gi 48 (the memo's one slower game, v1 6 -> 7): RECOVERS at d8 b0 (6)
- I18's replay (`i18/d8/rec48`) read **no win** (wt=-1, 123 s, 1.47M units) -- but it ran with **provider=AntiLifegain**
  (its `[play]` line): it was launched outside the worktree, so the deck resolved to another provider. Not a memo result.
- Re-run from the worktree (`[play] ... provider=Recursion`), seed 56048 gi 48, d8 b0: **memo ON 6** under binD (the I18
  memo src), binG and binH, all digest `c0589818505a7a45`, 22,146 units, ~3 s; **memo OFF 6**, same digest. At b0 the memo
  makes no hit on this game (MTG_BP_MEMO_VERIFY below: 0 verified hits). Recovers (<= 6).
- Lesson: check the `[play] provider=` line of every single-game repro; run them from the worktree (`one.sh` cds there).

### Scenarios (binH, memo default ON): 799 / 799 pass; with MTG_PLAYOUT_BP_RESOLVE=1: 799 / 799 pass.

### Diagnostic added: MTG_BP_MEMO_VERIFY=1 (print-only)
Every memo hit re-derives the list (muted, channels isolated) and compares (SameBpListExact); prints `[bp-memo-verify]
same=N DIFF=N` and the first 12 DIFFs with the first differing plan.

### Gods gi 0 (seed 56000, b20): units 218,938 -> 434,411 under the memo, same play -- ROOT-CAUSED, not a memo defect
- **The memo's lists are exact:** MTG_BP_MEMO_VERIFY=1 on this game, **8,777 verified hits, 0 DIFF**.
- **Where the units go** (MTG_ROLLOUT_STATS; new print-only `MTG_LA_BIG_PASS=<units>`, one line per SolveWithLookahead
  pass that charged >= <units>): the whole +215K is `la_cand` (35K -> 254K) and `units_after_budget_spent` (88K -> 307K),
  all inside the **T2 decision** (game work 26.8K -> 243.2K; its decision-budget units 16.4K vs 18.1K; its wall FELL,
  63-97 s OFF vs 28-48 s ON over three runs). By pass context (threshold 50): memo ON has **112 nested rollout-turn
  passes under an EXHAUSTED non-decision budget** (limit 9,000, gate off, not overrun) totalling **224,408 units**; OFF
  has 7 (10,996). Every one is T6, depth 1, pass 0, FS nest 4, 700-3,466 candidates at one `la_cand` unit each.
- **The candidates** (`MTG_LA_CAND_DUMP=2000`): Life from the Loam's full physical-copy target menu (C(15,3) = 455
  triples per land/cantrip prefix). The Gods provider's same-name merge (`MTG_GODS_LOAM_SAME_NAME`, DecisionProviders
  ~35120) is deliberately OFF here because Magus of the Bazaar is in the full-search root (its documented exception).
- **Mechanism:** a memo hit charges nothing, so the nested sub-budget stays merely exhausted, below its overrun
  ceiling; the nested bail (`MTG_LA_NESTED_BAIL`) trips only on Overrun, and a gate-less pass has no overrun guard, so
  the walk keeps entering T6 rollout turns and applying the whole Loam fan at one unit per candidate (each rollout
  returning at its first turn-step). OFF re-derives, charges, and reaches the overrun bail sooner. The units are real
  (cheap) applies, not a billing artefact; wall is unchanged or lower.
- **Not fixed** (no memo defect). The waste is the pre-existing "nested pass after exhaustion" family (Donate's
  MTG_NESTED_EXH_PUTBACK is the precedent shape: a budget-staged admission, inert at unlimited budget). A Loam-fan analogue
  would be a play change on Gods and touches the Magus exception, so it is a USER-owned option, not done here.

### p1: the amended playout rule (448deec62, MTG_PLAYOUT_BP_RESOLVE) ON vs OFF -- FAILS the bar on Recursion (stays OFF)
One pooled batch (binG, 2 threads, 880 jobs, seeds 57000+g; I18 launched it). `pairs.py i18/p1.out`:

| deck | n | dturn (ON - OFF) | better / worse | play moved | real units ON / OFF |
|---|---|---|---|---|---|
| **Recursion** d5 b20 | 200 | **+9** (mean +0.045, se 0.033) | 17 / 26 | 129 | 1.016x |
| Maze's End | 60 | -4 | 5 / 1 (gi 38) | 21 | 0.925x |
| Mill | 60 | -1 | 1 / 0 | 4 | 1.022x |
| Snow, Coinflip, Walls | 30 each | 0 | 0 / 0 | 0 / 3 / 1 | 1.039x / 1.002x / 1.015x |
| Hinata (identity: full main 2) | 30 | 0 | 0 / 0 | 0 | 1.000x |

- Shape on Recursion: the worse games are the FAST ones (17 of 26 are OFF 5 -> 6; gi 31 is 4 -> 5), the better games
  the slow ones (OFF 6-9 -> one turn sooner).
- gi 31 (4 -> 5): the games split at T1 -- OFF Mountain + Sol Ring (T4 kill), ON Arid Mesa (fetch Blood Crypt) + Sol
  Ring. Not budget starvation: ON's T1 decision spent MORE (12,419 vs 2,873 units) and committed DEEPER (d2 vs d1;
  rollout-stats id_depth 2:4 vs 1:2 2:1); the rule fired 736 times in the game's playouts (586 applied, 292 land uses).
- **d8 b0 (`i19/d8p1`, binG, rule ON, the 26 slower Recursion games): 26 / 26 recover** (turn <= p1's OFF turn). So the
  rule fails only the other half of the bar: Recursion's net +9 / 200 at the shipped d5 b20.
- **At an unlimited budget the rule is neutral on every changed game.** `i19/b0ch` (binG, 3 threads): the 35 Recursion
  games whose p1 turn moved (17 better / 26 worse, minus the 8 with mulligan bottom trials), both arms at d5 **b0**:
  **every game the same turn under ON and OFF (sum 0), 32 / 35 identical digests, units 1.009x**; and b0 is at least as
  good as BOTH p1 arms in every game (e.g. gi 12 7/8 -> 6/6, gi 104 9/8 -> 7/7). So no line is made unfindable, and the
  whole +9 lives in the budgeted search's shape at d5 b20 (shallow committed depths that lean on the playout).
- **gi 31 at the root (MTG_FS_ROOT_DUMP=1 + _SIM, binI):** T1 pass-1 tails: OFF Mesa+Sol Ring **6**, Mountain+Sol Ring
  **5** (picks Mountain, real game T4); ON Mesa **5**, Mountain **9** (= cut: Mesa's 5 became the cutoff and no Mountain
  rollout beat it), so ON picks Mesa (real game T5). The rule's tails are BETTER playouts, not broken ones: in OFF's
  Mountain rollouts a land drawn by a T3 Faithless Looting is never played (no land in hand at main-1 start, no
  playout main 2: the drop is lost), while ON plays it (land_ev) and casts Cavalier a turn sooner (rollout win 7 -> 6).
  The better tail for Mesa simply arrived first and set the cutoff. No rule defect found this time; the loss is the
  evaluation shift of a better playout at shallow committed depth.

## I20 integration (2026-12-27, integrator I20)
Binary `i19/binJ` = commit 9b8296ec2 src (the half-rule arms; built by I19's chained build2, since build1 had missed
the HeuristicArm.h change and lacked the arm names). Scratch `build/scratch/claude/recursion/i20/`.

### p2: the playout rule split into halves (binJ, seeds 57000+g = p1's seeds, one pooled batch, 3 threads)
`i20/p2read.py` (I19's reader, amended: p1.out carries resume-replay duplicate lines with cpu=0 and bottom_work=0 that
overwrote the real `off` lines, so I19's units column for `off` included mulligan bottom-trial work; play columns
were unaffected). Identity: 20/20 `idoff` digests equal p1's OFF (binJ vs binG).

| deck | n | land half: dturn, better/worse, moved, units | spell half: dturn, better/worse, moved, units | joint rule (p1) |
|---|---|---|---|---|
| **Recursion** | 200 | **-4**, 6/2 (gi 31, 80), 36, 1.006x | **+8**, 17/25, 131, 0.997x | +9, 17/26 |
| Maze's End | 60 | -2, 2/0, 10, 0.891x | -1, 2/1 (gi 38), 15, 0.867x | -4, 5/1 (gi 38) |
| Mill | 60 | -1, 1/0, 3, 1.006x | 0, 0/0, 3, 0.990x | -1 |
| Snow / Walls | 30 | 0 / 0 (moved 0 / 0), 1.001x / 0.971x | 0 / 0, 1.038x / 0.952x | 0 |
| Coinflip | 20 | 0, moved 1, 1.000x | 0, moved 0, 1.002x | 0 |

- **The spell half carries the whole Recursion loss** (25 of the joint rule's 26 slower games are spell-half games);
  the drawn-land half alone is net negative on every deck.
- **d8 b0 recovery, land half:** gi 31 -> **4** (OFF 4; digest = the joint rule's d8 b0 digest), gi 80 -> **5** (OFF 5).
  Both recover. **Maze's End gi 38 (joint rule ON) at d8 b0 -> 7** (OFF budgeted 7; the d8 b0 digest equals OFF's
  budgeted digest): recovers.
- Because the half was SELECTED on these seeds, it is confirmed on fresh seeds below before it is called a candidate.

### Gods gi 0 note (information)
The 112 nested passes' 224,408 units are 25 x 9,000 - 592, i.e. the nested sub-budget's proportional overrun ceiling
(`kOverrunBudgetMult` = 25): under the memo the walk runs to that ceiling, while OFF stops near 11K for a reason not
pinned down (would need a new print-only diagnostic). No budget-side fix attempted; the Magus exception and the Loam
menu are untouched (USER-owned).

### h1: held-out confirmation of the land half (binJ, seeds **64000+g**, fresh; OFF vs land interleaved in one pooled batch, 3 threads) -- FAILS the bar
`i20/h1read.py` (880 jobs; units exclude bottom trials; the readers now also parse Coinflip's extra-turn fields, which
had silently dropped 10 of its 30 games in I19's p2read).

| deck | n | dturn (land - OFF) | better / worse | moved | units | wall |
|---|---|---|---|---|---|---|
| **Recursion** | 200 | **+1** | 2 / 3 (gi 33, 57, 152) | 23 | 0.994x | 1.029x |
| **Maze's End** | 60 | **+2** | 0 / 2 (gi 37, 47) | 11 | 0.993x | 0.978x |
| Mill | 60 | -2 | 3 / 1 (gi 23) | 6 | 0.987x | 1.006x |
| Snow | 30 | 0 | 1 / 1 (gi 25) | 2 | 0.993x | 1.034x |
| Coinflip / Walls / Hinata | 30 each | 0 | 0 / 0 | 0 | 1.012x / 1.000x / 1.000x | |

- So the land half, picked on p1's seeds, does NOT hold on fresh seeds (Recursion and Maze's End net positive). It is
  not a candidate; the playout rule (both halves) stays DEFAULT OFF.
- **d8 b0, the held-out slower games (land arm):** Recursion gi 33 -> 5 (OFF budgeted 6), gi 57 -> 5 (5), gi 152 -> 5
  (5); Maze's End gi 37 -> 6 (6), gi 47 -> 4 (4, = OFF's digest); Mill gi 23 -> 4 (4, = OFF's digest); Snow gi 25 -> 7
  (7). **7 / 7 recover.** No line is made unfindable; every loss is budgeted search shape.
- **Mechanism, Mill gi 23 (OFF 4, land 5; MTG_FS_ROOT_DUMP=1 + _SIM):** the T1 roots differ. OFF: Delta+crack+Ruin Crab
  tail 6, then Darkslick + Ruin Crab tail **4** (a T4 Visions -> Fractured Sanity rollout), picked. Land: the
  Delta+crack+Ruin Crab tail improves to **5** (its rollout now plays the land Visions draws), so the cutoff is tighter when
  Darkslick + Ruin Crab is searched; that subtree spends its share on 47 t4 rollouts, **40 of them a fetch-target fan**
  (Delta cracked for Island 12 / Swamp 10 / Watery Grave 18; 14 distinct states once the fetched land is merged), and
  never reaches the T4 win; it reads 9 (cut) and the plain-Delta line (5) is picked. Same family as gi 31 (I19): a better
  playout for a sibling sets the cutoff first, and the true-best subtree is budget-starved. The waste it exposes is the
  per-deck fetch-target fan (MTG_FETCH_FAN_CAP / MTG_FETCH_PICKS_* exist), a USER-owned narrowing, not touched here.
- **Maze's End gi 47 (OFF 4, land 5):** diverges at T2 after Sea Gate + Exploration: OFF uses the extra drop on Maze's
  End, land leaves it unused (plays it T3). Not dissected further (the T2 dump only covers the first passes).
- **Where this leaves Q28's playout rule:** joint rule +9 (p1), spell half +8 (p2), land half -4 on the selection seeds
  but +1 / +2 on fresh seeds. Every slower game of every arm recovers at d8 b0 (26 + 2 + 1 + 7), and d5 b0 is neutral, so
  the rule never makes a line unfindable; its losses are the budgeted search shape reacting to better playouts (a
  sibling's improved tail tightens the cutoff before the true-best subtree, which is then starved by a wide fan). No
  rule-level amendment is indicated by the two dissected games; the next lever is the starving fans themselves (Mill's
  fetch-target fan; Maze's End's post-Exploration drop at T2 still to dissect), each a per-deck narrowing for the USER.

## I21 + I22 integration (2026-12-28, integrators I21 then I22): Stage 4 profile, Stage 5d sweep fixes, A/Bs, gate, suite entry

### Commits (branch recursion-analysis, LOCAL)
- `271c53a63` (I21) Stage 5h/2d-bis: viewer auditor MANIFEST gets the deck's six surfaced params; three params classified
  INERT: `escalate_cost`, `damage_equals_hand_size`, `dies_trigger_damage_per_gy_land` (provisional at I21; **SIGNED OFF by
  the USER 2026-12-28**, ruling below).
- `3138ff9d8` (I21) Stage 4 baseline profile (`analyze_deck.py --analyzer-seed 21001`; card scores over 1000 d5 games; no
  hand-score gate; land window 1-5; curve_check two_drop; NO keep table).
  **Analyzer cost-aggregate diagnostic (reframe A/B): COST_NEUTRAL** ("reframe neither helps nor hurts within noise --
  cost interactions are already handled by the base aggregate's generic credits"). The discard analysis that follows it
  is report-only (the USER's discard buckets are already adopted); I22 stopped the analyzer after the verdict, so the
  discard analysis was NOT run (recorded as un-run, no decision rests on it).
- `09cad3516` (I21) Stage 5d sweep fixes A (Firestorm pending-target pins need the cast, ordered first), D (Buried Alive
  human pick in the rollout's apply), E (`graveyard_order_bottom_first` in claude-play JSON), F/G (note wording).
- `f24541919` (I22) sweep flags J / K / B / C / L fixed (below). `mtg-test-recursion` 98/98, 16,013 assertions. I21's own
  unit case for fix A never compiled (a doctest compound expression) and checked the LISTED order and opponent life (a
  set of our own creatures only leaves the opponent at 20); I22 repaired it to check that the Firestorm left the hand.

### The I22 rules fixes (each verified against .claude/skills/mtg-rules.md; all inert for decks without the card shapes)
- **J (CR 704.5j, seed 71011 T8):** a Firestorm target set named a battlefield Squee AND the hand Squee the plan casts;
  the legend rule leaves one before Firestorm is cast, so "X=4" was silently the plan without Firestorm. Fix: one target
  per own legendary name (`castdiscard::TargetClass::legend`, `FirestormTargetSets`, `FirestormTargetCount`). Identity
  fold. Repro menu 212 -> 208 plans, none naming both Squees.
- **K (CR 602.2, same game):** "Firestorm X=4 at face / you / Squee / Krovikan Horror, then Horror: sac 1 -> 1" killed
  the Horror and still paid the ping's {1}. Fix: (a) the apply checks the outlet's source is on the battlefield and a
  legal victim exists BEFORE paying (`SacCreatureOutletSourceLive`, `SacBurstVictimCount`, `ApplyPlanDirectBody`), and
  (b) the enumeration refuses a Firestorm that kills an outlet's source together with that outlet's activation (the
  trailing pass runs after the casts; `SubsetHasMissingFirestormPendingTarget`). Repro: only legal pairings remain.
- **C (seed 71000 T7):** a Krovikan "sac 2" burst paid {2} up front; a human sacrificing the Horror first lost {1}. Fix:
  when a burst cannot complete (a human picks the victims, or the canonical victims are fewer than its count) each
  activation is paid as it is activated and the burst stops at the first impossible one; a burst that completes keeps
  the single payment (byte-identical; the canonical order sacrifices the source last).
- **B (seeds 71001 / 71012):** a cast-discard X (Firestorm, Conflagrate flashback) above the cards the same plan leaves.
  Fix: `SubsetOverclaimsCastDiscardX`, an order-free upper bound (hand, less the spell, less each other hand cast and
  its cast-time discards, plus each other action's net draws as if first). Identity fold; pre bit `cd_x`. Residual,
  stated in the sweep brief: the plan's LAND drop is not in the subset, so X made unpayable only by the land drop is
  still offered (the cast is then skipped at apply).
- **L (seed 71016 T6, round-3 sweep, uncertain -> fixed):** "Fateful Showdown, Buried Alive" discarded the Buried Alive
  before its cast. Fix: a whole-hand discard (Showdown; Defiance's wheel mode) is applied after the plan's other hand
  casts (`ManaPayment ApplyWholeHandDiscardOrder`). The claude-play menu still LISTS the enumerated order (as for fix A's
  Firestorm), the apply orders it.
- Not fixed, by design or cosmetic: H (a queued plan keeps asking decisions after the opponent is dead mid-plan; rules-
  correct until the spell finishes resolving, win turn unchanged), I (Defiance summaries hide the mode mask), the Buried
  Alive sac_tutor note's wording.

### A/Bs (Recursion d5 b20 = the play setting, 200 held-out games, seeds 73000+g, game_index g; pinned 3 CPUs, MTG_PGO=0)
Scratch: `build/scratch/claude/recursion/i21/{abold,s5b}.out`, `.../i22/abL.out`; reader `.../i22/abread2.py`.
- **Fix A (I21, `09cad3516`) vs pre-fix (`13e075ceb` src):** n=200, **net -5 turns** (8 faster / 4 slower, 48 moved),
  units 0.988, avg 6.045 -> 6.020. Slower g7 5->6, g31 6->7, g39 5->6, g119 5->6.
- **I22 fixes (`f24541919`, binary binL) vs fix A:** n=200, **net -7 turns** (19 faster / 12 slower, 96 moved), units
  0.965, avg 6.020 -> 5.985. Slower: g15, g20 (5->7), g24, g38, g57, g89, g95, g112, g118, g123 (4->5), g131, g185.
- Combined vs pre-fix: 6.045 -> 5.985 (-12 turns / 200). provider=Recursion on every game (the deck's own provider; the
  fixes touch no provider selection).
- **d8 b0 recovery (binL, the final binary):** fix A's four slower games all recover (g7 5, g31 6, g39 5, g119 5 = their
  pre-fix turns). **I22's twelve all recover** (I23, `build/scratch/claude/recursion/i22/r8b.out`, seeds 73000+g, game_index g):
  g15 6, g20 5, g24 6, g38 6, g57 5, g89 5, g95 5 (fix-A turn 6: better), g112 5, g118 6, g123 4, g131 6, g185 5 -- each at
  or below its fix-A turn. Units 10k..3.17M per game (g24 the largest). The adoption bar's recovery half holds for both A/Bs.
- Other decks: J, B, L are Recursion-only by card shape (cast_discard_x / flashback_discard_x / spell_discard_cost /
  whole-hand discards exist only in this deck). K's liveness check and C's per-activation burst touch every sac-outlet
  deck (14; burst damage outlets: Goblins and Recursion) but are byte-identical wherever the activation can happen as
  enumerated. Checked with a smoke run over the 24 outlet-deck smoke cases on binL (in progress at the handoff): 15
  finished, 10 identical to GT; melira d3/d5, melira2hg d5, martyr d5, martyr2hg d5 differ from GT. melira d3 on binNew
  (the pre-I22 binary) gives the SAME digest as binL (237154638042bd2f), so at least that drift predates I22 (the
  worktree GT is stale for Melira); the others still need their binNew run.
  **Result (I23, smoke1 finished):** 48 jobs (24 outlet-deck cases x their depths), **42 identical to GT, 6 differ**:
  melira d3 / d5, melira2hg d5, martyr d3 / d5, martyr2hg d5 (audit: searched slower 0, faster 2, 18 same-score play
  changes; d0 0). All six re-run on binNew (pre-I22, `i21/binNew`; one pooled batch `build/scratch/claude/recursion/i23/
  newcmp.{json,out}`, 2 threads) give **byte-identical digests to binL** -> **K and C move no other deck**; the I22 fixes
  are Recursion-only in effect. The six drifts predate I22 and are the two generic play changes already recorded in this
  ledger: Melira Pod = the Celes ETB rummage deleted from the search window (searched, Stage 2 / I3), Martyr Lifegain =
  the restricted-main-2 kill-only leaf + searched RM2 gate (I13 section; Martyr is in its moved-deck list). Both are
  owed a GT accept at landing (the parent's landing smoke/regression), not an I22 A/B. smoke1 was NOT accepted.
- **Scenarios on binL: 799 / 799 pass.**

### USER rulings 2026-12-28 (relayed by the coordinator; VERBATIM)
1. Viewer INERT params (`escalate_cost`, `damage_equals_hand_size`, `dies_trigger_damage_per_gy_land`): *"6. Those sound
   fine."* -> SIGNED OFF; the PROVISIONAL wording is dropped from `scripts/audit_viewer_decisions.py` and this ledger.
2. Conflagrate divided damage (D-1): *"5. Face is fine in my opinion. It's unlikely targeting Cavalier is worth it."* ->
   D-1 CLOSED: autonomous play keeps all of Conflagrate's damage on the opponent's face (the human keeps `divide`). No
   code change.
3. Cost bar measure: *"As I said, wall time is preferred, but we need an approach that can work under contention as
   well. Regarding the reprice let's wait on that and find out how it would work after we have dealt with the current
   decks. I'll admit that A is kind of an issue. We probably shouldn't allow that. Potentially we could do a wall or CPU
   time sanity check on the bar just to make sure we aren't getting messed up by using units or something else that
   doesn't effectively track wall time."* -> the Recursion gate reports units (the gate's currency) AND CPU time per
   real game vs Hinata from the same batch. Repricing units (the plan-list price exchange rate) is deferred.
   CORRECTION, same day (VERBATIM): *"To be clear, the sanity check is not guaranteed to be 0.65 because of contention,
   but I think we'll assume that it should not be above some other number like 0.8 or 0.9 without there being an issue
   at least worthy of a re-measure."* -> (I22/I23 read this as "units at 0.65x is the gate, CPU/wall a sanity check".
   **SUPERSEDED 2026-12-28 by the USER's later ruling below: WALL is the gate.**)
   LATER THE SAME DAY (VERBATIM): *"I think I already answered this. The real gate is wall time, but we give some leeway
   on those numbers if there is contention. We may use units or some other measure (CPU time?) for the situation where
   there is contention."* / *"So, essentially, the expectation would be that the deck will still be faster than Hinata
   even in the worst case."* / *"But, to be clear, this is only when running under contention. If we can get more
   accurate wall numbers and find they pass the 0.65 bar we just stop."* -> implemented as suite_gate v6 (`6fcf1d44dc`,
   branch costbar-sanity, not landed): DEFAULT = real wall ms/game <= 0.65x Hinata, a pass is final; `--contended` =
   units <= 0.65x plus the time sanity check (>= 1.0x fails, >= 0.8x re-measure). Recursion's reading in both modes is
   in the I24 section.

## Claude-play sweep (Stage 5d; Opus agents; seeds 71000-71017, 18 games, --max-turns 8 --reveal 6)
commit: `f24541919` (the commit that resolves every flag; the rounds ran on the pre-fix binary, `09cad3516`, and binJ)
seeds: 71000-71017; games: 18
flags: 0 unresolved (rules defects A, D, E, F, G, J, K, B, C and L are fixed; the four open notes below are not defects:
H and I are rules-correct / cosmetic, the Buried Alive note is wording, and B's land-drop residual offers a plan whose
cast is then dropped at apply with `dropped_reasons`, which plays as the plan without that cast)
AI (d5 b20 benchmark) / Claude win turn: 71000 6/8, 71001 5/6, 71002 5/5, 71003 6/7, 71004 5/6, 71005 6/6, 71006 5/7,
71007 5/5, 71008 5/6 (round 1, pre-fix binary); 71009 6/6, 71010 5/6, 71011 6/none, 71012 6/7, 71013 5/6, 71014 6/6
(round 2, `09cad3516`); 71015 5/5, 71016 6/6, 71017 6/6 (round 3, binJ = `09cad3516` + I22's J/K/B/C fixes, before L).
Claude never beat the search; it tied on 7 of 18.
Flags: round 1 A, D, E, F, G fixed in `09cad3516`; round 2 J, K, B, C fixed and round 3's uncertain L fixed in
`f24541919`. **Unresolved: 0 rules defects.** Left as notes: H (decisions asked after the opponent is dead mid-plan,
rules-correct, win turn unchanged), I (Defiance summaries hide the mode mask), the Buried Alive sac_tutor note's wording,
and B's land-drop residual (an X made unpayable only by the plan's land drop is still listed; the cast is skipped).
Round 3 met none of fixes 5-8 in play (no Firestorm / Krovikan outlet line arose); they are covered by the unit tests.

## I24 integration (2026-12-28, integrator I24): verify_deck, play_invariants wiring, the cost gate (v6), suite entry

### verify_deck.py (full run by I23, pinned, finished 12:30 UTC; `build/scratch/claude/recursion/i23/vd.out`)
PASS coverage (21/21 full), card_costs, card_fields (1111 match, 25 allowlisted), viewer (self-guard + surface sweep),
viewer_wiring (12 types: bounce, discard, divide, gy_order, gy_return_one, land_entry, legend_keep, rummage, sac_tutor,
surveil, target, tutor_etb), mismatch (no nonconv / fd-diverge over seeds 7001 / 8001 x 60 games, both arms),
provider_policy. SKIP clause_ledger (covered). FAIL regression_tiers + suite (not in the suite yet; the entry is below).
FAIL play_invariants: 6 PENDING "unknown decision type" items, `gy_order` (seed 7001 gi 0-3, step 16) and `rummage`
(seed 8001 gi 0-1, step 32): those two frame types had never been reached by the checker. SKIP claude_sweep: the sweep
record had no `flags: N unresolved` line.

**Fixed (I24):**
- `scripts/play_invariants.py`: `gy_order` and `rummage` are known types with a per-type HARD frame check
  (`FRAME_CHECKS`). `gy_order` (the owner arranges a simultaneous graveyard event in ANY order; asked while >= 2 cards
  remain, bottom first): `away_zone` is graveyard, >= 2 cards, one option per remaining card in `looked` order (`top` =
  that card, `away` = the rest, no shuffle), default in range; reply = the default index. `rummage` ("discard any number,
  then draw that many [+ bonus]"; zero is legal): candidates = the hand, indices 0..n-1, n >= 1; `ai_set` is a set of
  distinct candidate indices, no larger than `max_puts`; each `def` flag is exactly membership in `ai_set`; reply = one
  0/1 per candidate from `def` (multi-consume, like `sac_tutor`). Unit test `test/play_invariants_test.py` (the two real
  frames from the failing run, each check passing them and catching 5-6 broken copies): OK.
- The sweep record now carries `commit:` / `seeds:` / `games:` / `flags: 0 unresolved`.
- **play_invariants re-run alone** (`play_invariants.py --seeds 7001,8001 --games 4`, as the gate runs it, pinned):
  **PASS, 8 games / 347 decisions, 0 hard, 0 advisories** (`build/scratch/claude/recursion/i24/pinv.out`).

### Cost gate (suite_gate v6, `6fcf1d44dc` on costbar-sanity, run by path) on I22's abL batch
Probe: `build/scratch/claude/recursion/i22/abL.{out,json,err}` (binL = `f24541919` src; pinned 3 CPUs, a heavily
contended box). The v6 script was staged with this worktree's `decks/` (`build/scratch/claude/recursion/i24/gate/`): run
straight from the costbar-sanity tree, the gate resolves a manifest's RELATIVE deck paths against that tree, so it
silently dropped rec_play / rec_d3b10 and read only the 200 absolute-path A/B games (0.619x wall / 0.819x units).
Staged, it reads all of Recursion's rows (300 play-setting games: rec__j 200 at seeds 73000+g, rec_play 100 at 72000).

| | Recursion d5 b20 (300 g) | Hinata d5 b30 (100 g) | ratio |
|---|---|---|---|
| real WALL ms / game (bottoming excluded) | 16,842.9 | 29,351.8 | **0.574x** |
| real units / game | 46,791 | 58,071 | **0.806x** |
| CPU ms / game (estimate: bottoming share prorated by wall; binL has no `bottom_cpu_msec=`) | 7,116 | 16,009 | 0.445x |
| wall / CPU over the play rows | 2.37 | 1.83 | |
| secondary d3 b10 (Recursion 100 g, Hinata 50 g): units / wall | | | 0.766x / 0.446x |

- **DEFAULT mode (wall, the gate): PASS, 0.574x <= 0.65x, final** (exit 0).
- **`--contended` mode: FAIL on units, 0.806x > 0.65x** (exit 4); its time sanity check (on wall, binL lacks the
  thread-CPU field) reads 0.574x, under the 0.8x re-measure line.
- Same seeds only (rec_play vs hin_play, seed 72000, 100 games each): wall 14,220 / 29,352 = 0.484x, units 45,282 /
  58,071 = 0.780x.
- Reading: the box was contended, but more against Recursion (wall/CPU 2.37) than Hinata (1.83), so a quiet box would
  move the wall ratio DOWN, toward the CPU estimate (0.445x); wall is the gate and it passes, so per the USER ("If we can
  get more accurate wall numbers and find they pass the 0.65 bar we just stop") the deck is added. The units ratio sits
  ~1.8x above CPU/wall: the plan-list price the USER called issue A ("I'll admit that A is kind of an issue") charges
  Recursion's decisions far more units than their time. I18's 0.621x units (same 100 seeds both decks, before the I22
  fixes) and this 0.806x differ mostly in Hinata's sample (70,858 there vs 58,071 here). Information for the USER; the
  repricing is deferred by the USER.

### Stage 6a -- encoded heuristics and assumptions (I21 draft, completed by I23 / I24; compiled from the code, cards.json and this ledger)

**1. Global engine assumptions in force**

| Assumption | Source | Effect on Recursion's numbers |
|---|---|---|
| One passive goldfish opponent at 20 life: never blocks, attacks, casts, gains or prevents life; its spawned bodies (4/4s) never act | engine | Krovikan pings, Firestorm and Conflagrate all go face; Defiance's creature mode and Firestorm's creature targets are folded (below) |
| Clairvoyant search over a known library (deterministic shuffle); the fetchland / Buried Alive shuffles are deterministic and lock-step | engine | the search sees Looting / Reunion / Showdown draws; a human does not |
| Play setting: d5 b20 (no `value_play` block, no value sidecar), decision memo 6 MB/thread (generic, ON), PASS_BUDGET_STOP (Recursion opt-in; generic vs Recursion-only is an open USER question) | `RecursionProvider`, `core/Tier1Ledger.h` | every Stage 5 number here is at d5 b20 unless named |
| Second main: RESTRICTED only (`MTG_RECURSION_M2_KROVIKAN`, `DeckUsesSecondMain` skips the Krovikan clause for this provider): the post-combat main opens only when an over-estimating bound says the Krovikan sacrifices can kill this turn, and admits only the damage-outlet activations | `RecursionProvider::RestrictedSecondMainLive / Admits` | USER ruling ("I consider it a bug if we have to open main 2 just to reconsider options"); known residual loss: a main-2 discard that re-pairs a sacrificed Krovikan with a Squee on top |
| Rollout beyond the horizon: the playout policy (greedy, permitted beyond the horizon only); the Q28 playout breakpoint rule (`MTG_PLAYOUT_BP_RESOLVE` and halves) stays DEFAULT OFF (failed held-out, I19/I20) | TurnSolver | a card a playout main 1 draws is not re-solved in that playout's turn |
| No mulligan keep table yet: every mulligan's bottom is chosen by full-game trials at play settings (bottoming is always on) | AIEngine::BottomCards | most of a game's CPU when it mulligans (excluded from the cost gate by rule) |
| Fetchlands: Arid Mesa's entry and activation are separate searched decisions (hold included); Bloodstained Mire cracks at the drop in autonomous play (`fetch_hold_human_only`, USER 2026-11-14) | cards.json | no landfall in the 60, so the hold buys nothing but a later shuffle/life timing; per-card generic policy, no Recursion provider policy (Stage 2 draft D: keep the default) |

**2. Card-modelling simplifications** (bracket notes; full text in cards.json)

| Card | Simplification | Inert? |
|---|---|---|
| Conflagrate | DIVIDED DAMAGE: autonomous play deals all X to the opponent's face; dividing onto our own creatures is offered only to the human (`divide`) | NOT proven inert: a split that kills our own Krovikan / Squee for value is unexpressible autonomously. D-1 CLOSED by the USER 2026-12-28 ("Face is fine in my opinion. It's unlikely targeting Cavalier is worth it."); see 8 below |
| Collective Defiance | the refresh on the OPPONENT and 3 damage to a planeswalker are not offered; escalate is the `escalate_cost` param, not a keyword | goldfish-inert (the opponent's hand and planeswalkers do not exist / matter) |
| Cavalier of Flame | an entry without a pin (only the playout here: nothing in the 60 puts it onto the battlefield) takes the provider's `EtbRummagePick` | beyond the horizon only (permitted greedy); cast entries search the discard set |
| Reliquary Tower | "modelled as a colorless land; no-maximum-hand-size effect implemented" | full |
| Rakdos Carnarium | the bounce choice: searched subdecision axis autonomously (`BounceKarooLand` consumes the pin; the bracket's "prefers an already-tapped land" is the unpinned default) | sound |
| Squee / Krovikan / Master returns | Squee's may = YES (dominance); Krovikan / Master: see ALWAYS RETURN below; Ivory Tower resolves after the returns (sound ordering fold, CR 603.3b) | Squee and Tower: sound; Krovikan / Master: USER-directed restriction |
| Krovikan victims / ping targets | one victim per distinct (name, token-ness, ready-to-attack); targets = the opponent or an own creature the ping kills (non-lethal own pings and our own face folded as weakly dominated) | sound for this list |
| Firestorm / Defiance | an opponent creature is a free target slot (`MTG_RECURSION_FS_OPP_FREE`, sound dominance, ON); Defiance's 4 to an opponent creature not offered (`MTG_RECURSION_DEFIANCE_OPP_CREATURE` off, sound dominance) | sound (goldfish-only by construction) |

**3. RecursionProvider hooks** (`src/ai/DecisionProviders.h` ~5189, `.cpp` ~31118-32110). All autonomous-only; human play and `MTG_UNPRUNED` keep every option.

| Hook / lever | Decides | Class | What it can miss / why safe |
|---|---|---|---|
| (1) DISCARD BUCKETS `MTG_RECURSION_DISCARD_BUCKETS` (DiscardBucketPick, CleanupDiscardCandidates / ShedOrder, PutBackSingleCandidate) | WHICH cards every discard throws away (cleanup, Looting, Reunion, Firestorm X, Conflagrate X, Cavalier ETB); HOW MANY stays searched | USER-directed pruning (lossy) | a discard outside the bucket answer (e.g. pitching a keep-bucket card for tempo); USER rulings 2026-12-25, incl. the Krovikan cover rule (two-card cover `MTG_RECURSION_KROV_COVER2`, ON) |
| (8) GRAVEYARD ORDER RULE `MTG_RECURSION_GY_ORDER_RULE` (GraveyardArrangement, GraveyardOrderByRule) | the order of every simultaneous batch in our graveyard: non-creatures at the bottom, then Krovikans, then other creatures (USER Q24) | USER-directed pruning (lossy) | an arrangement other than the rule's; measured -0.115 turns as a lever (I10) |
| (2) BURIED ALIVE `MTG_RECURSION_ENTOMB_RESTRICT` (EntombPick) | the ONE balanced all-return package (Krovikans paired with Squee / Master, prefer one more Squee) | USER-directed pruning (lossy) | any non-balanced or partial package |
| (6) DISCARD COUNT PRUNE `MTG_RECURSION_COUNT_PRUNE` (DiscardCountPrune) | how many: Cavalier ETB = |F u L|; Firestorm / Conflagrate X = the smallest lethal X or |F| | USER-directed pruning (lossy; Q37 "turn it on") | extra junk into a non-lethal burn (the anticipated counterexample, not built) |
| (4) CAST PRUNE `MTG_RECURSION_CAST_PRUNE` (CollectedActionAllowed) | Squee / Master / Krovikan cast from hand only in the finishing situation (opponent <= 6 life and no engine left; Squee's cheap gate) | USER-directed pruning (lossy) | an early creature cast for damage / a Krovikan outlet before the finish; Q29 `_ANY_LIFE` arm stays OFF (+0.026) |
| (7) ALWAYS RETURN `MTG_RECURSION_ALWAYS_RETURN` (AlwaysTakesSelfRecursionReturns) | Master / Krovikan / Squee always return when legal (Master not at life 1) | USER-directed pruning (lossy) | a decline that avoids a cleanup discard (Q42 / 46: no full-hand exception built) |
| (5) MAIN 2 = LETHAL KROVIKAN SACRIFICES ONLY `MTG_RECURSION_M2_KROVIKAN` | the restricted post-combat main (above) | USER-directed | above |
| (3) CONFLAGRATE FLASHBACK X WAVES `MTG_RECURSION_CONFLAG_WAVES` | admission order of the flashback X variants under a finite budget | re-pricing (complete at unlimited budget) | nothing at b0 |
| PLAN-LIST PRICE (`PlanListPricePer`, 1 unit / 4 plans, `MTG_RECURSION_PLAN_PRICE`) | bills plan materialisation into the budget | re-pricing | nothing at b0; it also makes Recursion's units carry an exchange rate Hinata's do not: units read 0.806x Hinata where wall reads 0.574x and CPU ~0.445x (I24 gate). The USER made WALL the gate (2026-12-28) and deferred the repricing |
| LAND-OPTION WAVE (`MTG_LAND_OPTION_WAVE`, opt-in, ON) | with the decision budget spent, a list keeps the first two land representatives and the deferred drop | re-pricing (budget-staged admission) | nothing at b0 |
| PASS BUDGET STOP (`PassBudgetStopOptIn`, Recursion-only) | a deeper ladder pass stops at the spent budget; the decision keeps the last completed pass | re-pricing | nothing at b0; generic vs Recursion-only is an OPEN USER question |
| FIRESTORM OPP-FREE / DEFIANCE OPP-CREATURE folds | above | sound dominance | nothing |
| Certificate | `NotAssessed`: hand-size burn and Krovikan pings are reach a turn-scoped certificate must count | -- | no proof-based pruning for this deck |

Generic engine changes this analysis made (default ON, every deck): the decision memo (6 MB/thread `bpmemo` tier, identity fold, exact by MTG_BP_MEMO_VERIFY); RM2 (restricted main 2) and the rollout kill-only turn for it (`MTG_LEAF_KILL_ONLY_RM2`); the Celes ETB rummage deleted from the search window (Melira Pod searched); the graveyard-order foundation (ordered key folds, Last Stand's `MTG_DISCARD_SET_FOLD` stands down for order-reading decks).

**4. Play-viewer decisions** -- see the 5h auditor result in this section's Stage 5 table. Surfaced: discard, gy_order, gy_return_one, divide, target, sac_tutor (Buried Alive multi-pick), surveil, rummage, bounce, land_entry, tutor_etb, legend_keep. Classified INERT and SIGNED OFF by the USER 2026-12-28 (see 7 below): `escalate_cost`, `damage_equals_hand_size`, `dies_trigger_damage_per_gy_land` (computed, no choice). Under `--claude-play` the cleanup discard and combat stay on the engine (protocol scope, not a viewer gap).

**5. I22 rules fixes (sweep flags J / K / C / B / L; `f24541919`)** -- each is a rules correction or an identity fold, not a lever

| Fix | Where | Class | What it can miss / why safe |
|---|---|---|---|
| J: one Firestorm target per own legendary name (CR 704.5j) | `castdiscard::TargetClass::legend`, `FirestormTargetSets`, `FirestormTargetCount` | identity fold (a set naming two Squees is the same plan as the set naming one: the legend rule leaves one before the cast) | nothing: the removed sets were never legal as listed |
| K: outlet liveness before paying (CR 602.2) and the enumeration refusing a Firestorm that kills an outlet's source with that outlet's activation | `SacCreatureOutletSourceLive`, `SacBurstVictimCount`, `ApplyPlanDirectBody`; `SubsetHasMissingFirestormPendingTarget` | liveness (apply) + identity fold (enumeration) | nothing: the refused pairing cannot be activated; byte-identical wherever the activation is legal as enumerated (14 outlet decks; the smoke1 check in the I21 + I22 section: K and C move no other deck) |
| C: per-activation burst payment when a burst cannot complete | Krovikan "sac N" burst | rules correction (payment follows the activations actually made) | a burst that completes keeps the single payment (byte-identical) |
| B: cast-discard X bounded by the cards the same plan leaves | `SubsetOverclaimsCastDiscardX`, pre bit `cd_x` | identity fold (order-free upper bound) | RESIDUAL: the plan's land drop is not in the subset, so an X made unpayable only by the land drop is still listed (the cast is skipped at apply) |
| L: a whole-hand discard (Fateful Showdown; Defiance's wheel mode) applied after the plan's other hand casts | `ManaPayment ApplyWholeHandDiscardOrder` | apply order (the plan's casts are not destroyed by its own wheel) | the claude-play menu still LISTS the enumerated order; the apply orders it |

**6. Fetch-hold disclosure.** Bloodstained Mire (4) cracks at the drop in autonomous play (`fetch_hold_human_only`, USER
2026-11-14: the hold is offered to a human only); Arid Mesa (1) entry and activation are separate searched decisions, hold
included. Recursion has NO provider fetch-timing policy (Stage 2 draft D: keep the generic default) and no landfall card,
so the hold buys only a later shuffle / life-payment timing.

**7. Viewer INERT params: SIGNED OFF (USER 2026-12-28, "Those sound fine.").** `escalate_cost` (Collective Defiance's
escalate is a cost param, the modes are surfaced), `damage_equals_hand_size` (Fateful Showdown: damage equal to the cards
in hand, computed at resolution, no choice), `dies_trigger_damage_per_gy_land` (Cavalier of Flame's dies trigger: damage
per land in the graveyard, computed, no choice).

**8. Conflagrate D-1: CLOSED (USER 2026-12-28, "Face is fine in my opinion. It's unlikely targeting Cavalier is worth
it.").** Autonomous play deals all of Conflagrate's divided damage to the opponent's face; the human keeps `divide`.

<!-- verify_deck:begin (generated -- do not edit inside) -->
## Last verification (2026-12-28)

`verify_deck.py decks/Recursion/Recursion.cod --write-ledger --json` -> **PASS**

| Gate | Status | Blocking | Summary |
|---|---|---|---|
| coverage | PASS | yes | all 21 cards full (missing=0, partial=0) |
| card_costs | PASS | yes | all mana costs match Scryfall (cost/cmc only) |
| card_fields | PASS | yes | 1111 cards match snapshot (cost/PT/types/keywords); 25 allowlisted divergence(s) |
| clause_ledger | SKIP | no | covered by coverage+bracket-notes+oracle-diff |
| regression_tiers | PASS | yes | in all 3 suite tiers with GT (recursion) |
| viewer | PASS | yes | self-guard + surface sweep clean |
| viewer_wiring | PASS | yes | 12 type(s) wired (emitter + GUI): bounce, discard, divide, gy_order, gy_return_one, land_entry, legend_keep, rummage, sac_tutor, surveil, target, tutor_etb |
| mismatch | PASS | yes | no nonconv/fd-diverge across seeds [7001, 8001] x 60 games (both arms completed) |
| play_invariants | PASS | yes | 8 game(s)/347 decisions: determinism+integrity+progress hold |
| claude_sweep | PASS | yes | Claude-play sweep recorded, 0 unresolved flags |
| suite | PASS | yes | suite gate: Recursion is regression key `recursion` |
| provider_policy | PASS | yes | every expected provider policy is implemented (or none applies) |

### Pending user sign-off (block the gate until fixed OR approved below)
_none_ -- every blocking gate is green or already signed off.

### Stage 6a disclosure (deferrals + not-yet-built checks)
- coverage deferral -- Squee, Goblin Nabob: UPKEEP GRAVEYARD-TO-HAND (upkeep_return_self_gy_to_hand): a graveyard ability (CR 113.6k), one trigger per copy in OUR graveyard as the upkeep begins (snapshotted; re-checked on resolution), resolved by the shared PerformUpkeepReturnSelfToHand that GameEngine::UpkeepTail and the rollout's SimulateEndAndStartNextTurn both call, before Ivory Tower's gain. The 'may' is YES by a sound dominance (a card in hand is never worse than the same card in the graveyard for this pool: the only graveyard reader of a Squee is Krovikan Horror's 'creature card directly above it', and every Horror it covers has already been offered its return at the preceding end steps). Human play: gy_return_one. Graveyard reader bit GyR_CreatureNames.
- coverage deferral -- Faithless Looting: Draw and post-draw discard use Careful Study's searched choice and human discard prompts. Flashback is a graveyard cast for {2}{R}; only that cast is exiled after leaving the stack.
- coverage deferral -- Reliquary Tower: Simplified: modelled as a colorless land; no-maximum-hand-size effect implemented.
- coverage deferral -- Ivory Tower: Upkeep lifegain (upkeep_lifegain_hand_minus 4): X = max(0, hand - 4) counted at RESOLUTION, after this upkeep's graveyard returns (Squee, Master of Death) -- we order our own upkeep triggers (CR 603.3b) and a return only raises the hand, so the Tower last is a sound fold; one trigger per copy; through GainLife (X <= 0 does nothing). Life matters through our own death (Master's life payment, fetch, shock, Firestorm self-damage), which this deck arms.
- coverage deferral -- Rakdos Carnarium: Karoo bounce land (the Izzet Boilerworks pattern): enters tapped, taps for 2 mana ({B}{R}), and on ETB returns one of your lands to hand -- BounceKarooLand prefers an already-tapped land so no mana is lost this turn. The returned land must be replayed, which is the real tempo cost and is modelled so the deck's mana is not over-rated.
- coverage deferral -- Buried Alive: search_creatures_to_graveyard: the cast carries an ordered NAME package of 0-3 library creature cards (castdiscard::EntombPackages: name multisets, larger first, times every graveyard ORDER that gyorder::ObservableKey can tell apart -- Krovikan Horror reads it); they enter the graveyard as ONE simultaneous event in that order (human play picks on the multi-pick and orders on gy_order), Buried Alive lands on top of them (CR 608.2n), then the library is shuffled even on a fail-to-find (2004-10-04 ruling: you may find 0-3).
- coverage deferral -- Fateful Showdown: damage_equals_hand_size: the non-staged hand count ON RESOLUTION (Showdown itself is on the stack, not counted). discard_hand_draw_that_many: every non-staged hand card is discarded as ONE simultaneous event through the shared discard hook (human play orders it on gy_order), then exactly that many CR-121 draws (a short library loses on the draw). With the target illegal on resolution nothing happens (CR 608.2b). Target = the searched fixed-burn target (the opponent / you / any creature).
- coverage deferral -- Collective Defiance: collective_defiance_modal: the cast carries a MODE MASK (chosen_x: bit0 we discard our hand and draw that many, bit1 4 damage to the creature on enchant_target, bit2 3 damage to the opponent) and pays escalate_cost once per mode beyond the first; one searched variant per (mask, creature). Modes resolve in printed order; the refresh's discards are one simultaneous graveyard event, the spell lands on top of them. Not offered (goldfish-inert): the refresh on the OPPONENT, 3 damage to an opponent planeswalker. Escalate is not a keyword the engine parses: it is the escalate_cost param.
- coverage deferral -- Cavalier of Flame: Pump: team_pump_* (the Sethron shape, every creature, haste as a searched main-phase activation). ETB: etb_discard_any_number with no bonus draw -- on a CAST the discarded set (zero included, graveyard order where Krovikan Horror can read it) is a searched package on the cast (the cast-discard package axis); an entry without a pin (a put, the playout) takes the provider's EtbRummagePick. Dies: dies_trigger_damage_per_gy_land -- X counted at resolution, each opponent (head-scaled); the goldfish opponent has no planeswalkers.
- coverage deferral -- Krovikan Horror: END-STEP GRAVEYARD RETURN, ORDER-READING (endstep_return_self_gy_if_creature_above): fires at EVERY end step -- ours (GameEngine::EndStep) and the opponent's notional one (the opponent_turn lambda), plus both rollout twins. The intervening-if is snapshotted as the step begins and re-checked at resolution (CreatureCardDirectlyAbove: the first nontoken card above it is a creature card; tokens skipped, CR 111.7). It sets the GyR_GraveyardOrder reader bit: every state key folds the ordered graveyard suffix from the lowest Horror up, and simultaneous graveyard events are arranged by their owner (core/GraveyardOrder.h; human play: gy_order). The may is YES (returning in any order is the same, and a card in hand dominates its graveyard copy except through cleanup -- see the ledger). OUTLET: sac_creature_outlet {1}, any creature you control including itself, 1 damage to any target.
- coverage deferral -- Bloodstained Mire: REAL battlefield fetchland for a HUMAN (Donate Stage 2, 2026-12-09; the Misty Rainforest / Windswept Heath shape): in the viewer its land drop offers every target to crack on play AND a hold, and a held Mire's activation pays 1 life and sacrifices it as costs, then searches a Swamp or Mountain card by CURRENT subtype (Watery Grave, a basic Swamp) and shuffles; it cannot tap for mana. AUTONOMOUS play has NO hold (USER 2026-11-14: 'Only very specific decks care about the hold'; the Misty ruling 2026-11-16): fetch_hold_human_only keeps the legacy immediate route at every life total (PerformFetch at the land drop: pulls the provider's FetchCandidates pick, that land enters resolving its own shock/tapped choice, pay 1 life, fetchland to graveyard), so Anti-Lifegain and Minotaur play exactly as before. Keeps a W/B/R/G `produces` ONLY so a copy in HAND counts as a flexible colour source for fixing heuristics (a global per-card hint: it omits U although in Donate it fetches Watery Grave -- left as is, changing it would move the other Mire decks); a fetchland on the battlefield has no mana ability (EffectiveProducesFor). 'Then shuffle' IS modelled (ShuffleAfterSearch, deterministic and lockstep), and a fail-to-find still shuffles (CR 701.19b, WhiffShuffle). Instant-speed activation is collapsed to the searched main-phase activation slots. A blocked or deferred activation leaves a real battlefield fetchland; its searched activation pays the life and sacrifices it only when those costs are legal.
- coverage deferral -- Firestorm: cast_discard_x: X = the number of cards discarded as the cost (shared cast-time discard axis, core/CastDiscard.h), 0 <= X <= min(other non-staged hand cards, distinct legal targets). EXACTLY X distinct targets (2008 ruling), searched as a target SET pinned on the action ("@xt/"): the opponent, the 2HG second head, you (only while X < your life), every creature / planeswalker on either side plus our creature cards in hand a same-plan cast may land. Sound folds only: identity classes, FACE-SWAP dominance (a set without the opponent's face that holds you / an opponent creature / the second head is dominated), and the lethal collapse. Sets of our own creatures only stay (killing a recursive creature is a real line). X damage to each target still legal on resolution (CR 608.2b). Self-damage arms own_death_live. Human play: X is the plan variant; the discards (`discard`), their order (gy_order) and the targets (`target`, X of them) are asked at the cast / resolution.
- coverage deferral -- Arid Mesa: REAL battlefield fetchland: its entry and searched activation are separate decisions. `produces` stays EMPTY (no hand colour hint): a W/R hint was measured with the 2026-11-22 Windswept Heath restore and cost Modern RW Burn d0 (+68 and +35 turn-games over two 50k held-out samples); docs/design/heath-produces-2026-11-22.md.
- coverage deferral -- Conflagrate: Hand cast: {X} DirectDamage, x_pips 2, damage_divided. FLASHBACK (flashback_discard_x): a graveyard cast for {R}{R} plus X discards and NO mana for X; X = the number discarded, searched with the discard package on the shared cast-time discard axis (core/CastDiscard.h), every X from 0 up (X = 0 still exiles it, which can uncover a Krovikan Horror). Exiled as it leaves the stack. DIVIDED DAMAGE (PROVISIONAL deferral D-1, USER question open): autonomous play deals all X to the opponent's face (the damage_divided model); dividing onto our own creatures is offered only to the human (`divide`).
- coverage deferral -- Cathartic Reunion: spell_discard_cost 2: an ADDITIONAL COST paid at the cast (CR 601.2h), through the shared cast-time discard axis (core/CastDiscard.h): WHICH two cards is a searched plan variant (an ordered name package on the action; distinct name multisets, times every graveyard ORDER only where it can matter -- Krovikan Horror), the provider only ORDERS them (PutBackRanking). The discards lie below Reunion in the graveyard (CR 608.2n). Uncastable with fewer than two OTHER non-staged cards in hand (2020 ruling). Human play: the `discard` decision card by card at the cast, then gy_order. Draw 3 = CR-121 draws (draw breakpoint).
- coverage deferral -- Master of Death: ETB SURVEIL 2 (etb_surveil on a creature; the binned cards are one simultaneous graveyard event, arranged per GyR_GraveyardOrder). UPKEEP RETURN (upkeep_return_self_gy_to_hand + upkeep_return_self_gy_life_cost 1): an intervening-if checked at upkeep start and on resolution, paid through lifechange (CR 119.4: not payable at 0 life). Human play: gy_return_one (alt: don't pay).
- fetch hold review -- Bloodstained Mire (hold modelled), Arid Mesa (hold modelled); record the provider timing policy in the deck analysis
- allowlisted divergence -- Wanderwine Prophets [keywords]: Champion is modeled by champion_merfolk with linked exile, return, sacrifice if no champion, and searched human choice. The engine has no generic cham
- allowlisted divergence -- Galerider Sliver [keywords]: Keyword-lord: 'Sliver creatures you control have flying' grants flying to your Slivers INCLUDING itself, so the card functionally has flying (modeled
- allowlisted divergence -- Striking Sliver [keywords]: Keyword-lord: grants first strike to your Slivers incl. itself (modeled self-innate). First strike is inert in goldfishing (no blockers). See oracle b
- allowlisted divergence -- Cloudshredder Sliver [keywords]: Keyword-lord: grants flying+haste to your Slivers incl. itself. Flying self-innate + inert in goldfishing; haste additionally granted to other Slivers
- allowlisted divergence -- Haytham Kenway [keywords]: 'Protection from Assassins' is a real keyword but inert in goldfishing (no Assassins in play); the protection-to-other-Knights is an anthem grant, not
- allowlisted divergence -- Goblin Piledriver [keywords]: 'Protection from blue' is a real keyword but inert in goldfishing (the passive opponent has no blue sources or blockers to target); the attack-trigger
- allowlisted divergence -- Progenitus [keywords]: 'Protection from everything' is a real keyword but inert in goldfishing (the passive opponent never targets, blocks, or damages); the graveyard shuffl
- allowlisted divergence -- Bloom Tender [keywords]: Scryfall lists 'vivid' in keywords -- a data quirk (no rules-meaningful innate keyword on this card); the each-color-among-permanents mana ability is
- allowlisted divergence -- Auriok Champion [keywords]: 'Protection from black and from red' is a real keyword but inert in goldfishing on all four DEBT axes (the passive opponent never damages, targets, bl
- allowlisted divergence -- Tourach, Dread Cantor [keywords]: 'Protection from white' is a real keyword but inert in goldfishing on all four DEBT axes (the passive opponent never casts, attacks or blocks; Black D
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
- allowlisted divergence -- Westvale Abbey [keywords]: Transforming DFC (Westvale Abbey // Ormendahl, Profane Prince): Scryfall reports CARD-LEVEL keywords for both faces (Flying, Lifelink, Indestructible,
- allowlisted divergence -- Ormendahl, Profane Prince [keywords]: Transforming DFC back face: Scryfall's card-level keywords include the layout's Transform; the back face carries no transform of its own (transform_fr
- allowlisted divergence -- Akroma, Angel of Fury [keywords]: Protection from white and blue is a printed keyword, but the passive opponent never targets, blocks, or damages Akroma. The engine has no generic Prot
- allowlisted divergence -- Collective Defiance [keywords]: Escalate is modeled by the escalate_cost param (paid once per mode beyond the first; the mode mask is one searched main_phase variant per (mask, creat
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
- oracle_text advisory -- Incinerate: oracle_text diverges (similarity 0.47); scryfall="Incinerate deals 3 damage to any target. A creature dealt damage this way can't be regenerated this turn."
- oracle_text advisory -- Ensnaring Bridge: oracle_text diverges (similarity 0.43); scryfall="Creatures with power greater than the number of cards in your hand can't attack."
- oracle_text advisory -- Flamebreak: oracle_text diverges (similarity 0.53); scryfall="Flamebreak deals 3 damage to each creature without flying and each player. Creatures dealt damage this way can
- oracle_text advisory -- Pyromancer Ascension: oracle_text diverges (similarity 0.70); scryfall='Whenever you cast an instant or sorcery spell that has the same name as a card in your graveyard, you may put
- oracle_text advisory -- Goblin Guide: oracle_text diverges (similarity 0.60); scryfall="Haste\nWhenever this creature attacks, defending player reveals the top card of their library. If it's a land
- oracle_text advisory -- Light Up the Stage: oracle_text diverges (similarity 0.69); scryfall='Spectacle {R} (You may cast this spell for its spectacle cost rather than its mana cost if an opponent lost li
- oracle_text advisory -- Crystalline Sliver: oracle_text diverges (similarity 0.61); scryfall="All Slivers have shroud. (They can't be the targets of spells or abilities.)"
- oracle_text advisory -- Galerider Sliver: oracle_text diverges (similarity 0.41); scryfall='Sliver creatures you control have flying.'
- oracle_text advisory -- Striking Sliver: oracle_text diverges (similarity 0.31); scryfall='Sliver creatures you control have first strike. (They deal combat damage before creatures without first strike
- oracle_text advisory -- Cloudshredder Sliver: oracle_text diverges (similarity 0.48); scryfall='Sliver creatures you control have flying and haste.'
- oracle_text advisory -- Hibernation Sliver: oracle_text diverges (similarity 0.49); scryfall='All Slivers have "Pay 2 life: Return this permanent to its owner\'s hand."'
- oracle_text advisory -- Cavern of Souls: oracle_text diverges (similarity 0.23); scryfall="As this land enters, choose a creature type.\n{T}: Add {C}.\n{T}: Add one mana of any color. Spend this mana o
- oracle_text advisory -- Unclaimed Territory: oracle_text diverges (similarity 0.15); scryfall='As this land enters, choose a creature type.\n{T}: Add {C}.\n{T}: Add one mana of any color. Spend this mana o
- oracle_text advisory -- Secluded Courtyard: oracle_text diverges (similarity 0.21); scryfall='As this land enters, choose a creature type.\n{T}: Add {C}.\n{T}: Add one mana of any color. Spend this mana o
- oracle_text advisory -- Mutavault: oracle_text diverges (similarity 0.56); scryfall="{T}: Add {C}.\n{1}: This land becomes a 2/2 creature with all creature types until end of turn. It's still a l
- oracle_text advisory -- Aether Vial: oracle_text diverges (similarity 0.35); scryfall='At the beginning of your upkeep, you may put a charge counter on this artifact.\n{T}: You may put a creature c
- oracle_text advisory -- Reliquary Tower: oracle_text diverges (similarity 0.44); scryfall='You have no maximum hand size.\n{T}: Add {C}.'
- oracle_text advisory -- Dwarven Hold: oracle_text diverges (similarity 0.16); scryfall='This land enters tapped.\nYou may choose not to untap this land during your untap step.\nAt the beginning of y
- oracle_text advisory -- Mercadian Bazaar: oracle_text diverges (similarity 0.11); scryfall='This land enters tapped.\n{T}: Put a storage counter on this land.\n{T}, Remove any number of storage counters
- oracle_text advisory -- Rushwood Grove: oracle_text diverges (similarity 0.11); scryfall='This land enters tapped.\n{T}: Put a storage counter on this land.\n{T}, Remove any number of storage counters
- oracle_text advisory -- Hollow Trees: oracle_text diverges (similarity 0.16); scryfall='This land enters tapped.\nYou may choose not to untap this land during your untap step.\nAt the beginning of y
- oracle_text advisory -- Tinder Farm: oracle_text diverges (similarity 0.16); scryfall='This land enters tapped.\n{T}: Add {G}.\n{T}, Sacrifice this land: Add {R}{W}.'
- oracle_text advisory -- Maze of Ith: oracle_text diverges (similarity 0.23); scryfall='{T}: Untap target attacking creature. Prevent all combat damage that would be dealt to and dealt by that creat
- oracle_text advisory -- Drop of Honey: oracle_text diverges (similarity 0.26); scryfall="At the beginning of your upkeep, destroy the creature with the least power. It can't be regenerated. If two or
- oracle_text advisory -- Fall of the Titans: oracle_text diverges (similarity 0.14); scryfall='Surge {X}{R} (You may cast this spell for its surge cost if you or a teammate has cast another spell this turn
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
- oracle_text advisory -- Silhana Ledgewalker: oracle_text diverges (similarity 0.61); scryfall="Hexproof (This creature can't be the target of spells or abilities your opponents control.)\nThis creature can
- oracle_text advisory -- Keen Sense: oracle_text diverges (similarity 0.28); scryfall='Enchant creature\nWhenever enchanted creature deals damage to an opponent, you may draw a card.'
- oracle_text advisory -- Dryad Arbor: oracle_text diverges (similarity 0.49); scryfall='(This land isn\'t a spell, it\'s affected by summoning sickness, and it has "{T}: Add {G}.")'
- oracle_text advisory -- Windswept Heath: oracle_text diverges (similarity 0.16); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Forest or Plains card, put it onto the battlef
- oracle_text advisory -- Marsh Flats: oracle_text diverges (similarity 0.27); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Plains or Swamp card, put it onto the battlefi
- oracle_text advisory -- Bloodstained Mire: oracle_text diverges (similarity 0.14); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Swamp or Mountain card, put it onto the battle
- oracle_text advisory -- Wooded Foothills: oracle_text diverges (similarity 0.23); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Mountain or Forest card, put it onto the battl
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
- oracle_text advisory -- Forbidden Orchard: oracle_text diverges (similarity 0.33); scryfall='{T}: Add one mana of any color.\nWhenever you tap this land for mana, target opponent creates a 1/1 colorless
- oracle_text advisory -- Reflecting Pool: oracle_text diverges (similarity 0.26); scryfall='{T}: Add one mana of any type that a land you control could produce.'
- oracle_text advisory -- Izzet Signet: oracle_text diverges (similarity 0.05); scryfall='{1}, {T}: Add {U}{R}.'
- oracle_text advisory -- Ponder: oracle_text diverges (similarity 0.14); scryfall='Look at the top three cards of your library, then put them back in any order. You may shuffle.\nDraw a card.'
- oracle_text advisory -- Preordain: oracle_text diverges (similarity 0.27); scryfall='Scry 2, then draw a card. (To scry 2, look at the top two cards of your library, then put any number of them o
- oracle_text advisory -- Expressive Iteration: oracle_text diverges (similarity 0.45); scryfall='Look at the top three cards of your library. Put one of them into your hand, put one of them on the bottom of
- oracle_text advisory -- Crackle with Power: oracle_text diverges (similarity 0.17); scryfall='Crackle with Power deals five times X damage to each of up to X targets.'
- oracle_text advisory -- Remand: oracle_text diverges (similarity 0.12); scryfall="Counter target spell. If that spell is countered this way, put it into its owner's hand instead of into that p
- oracle_text advisory -- Memory Lapse: oracle_text diverges (similarity 0.40); scryfall="Counter target spell. If that spell is countered this way, put it on top of its owner's library instead of int
- oracle_text advisory -- Distorting Wake: oracle_text diverges (similarity 0.34); scryfall="Return X target nonland permanents to their owners' hands."
- oracle_text advisory -- Icy Blast: oracle_text diverges (similarity 0.64); scryfall="Tap X target creatures.\nFerocious — If you control a creature with power 4 or greater, those creatures don't
- oracle_text advisory -- Hinata, Dawn-Crowned: oracle_text diverges (similarity 0.31); scryfall='Flying, trample\nSpells you cast cost {1} less to cast for each target.\nSpells your opponents cast cost {1} m
- oracle_text advisory -- Izzet Boilerworks: oracle_text diverges (similarity 0.38); scryfall="This land enters tapped.\nWhen this land enters, return a land you control to its owner's hand.\n{T}: Add {U}{
- oracle_text advisory -- Orzhov Basilica: oracle_text diverges (similarity 0.38); scryfall="This land enters tapped.\nWhen this land enters, return a land you control to its owner's hand.\n{T}: Add {W}{
- oracle_text advisory -- Soulfire Eruption: oracle_text diverges (similarity 0.28); scryfall="Choose any number of target creatures, planeswalkers, and/or players. For each of them, exile the top card of
- oracle_text advisory -- Magma Opus: oracle_text diverges (similarity 0.46); scryfall='Magma Opus deals 4 damage divided as you choose among any number of targets. Tap two target permanents. Create
- oracle_text advisory -- Reality Spasm: oracle_text diverges (similarity 0.21); scryfall='Choose one —\n• Tap X target permanents.\n• Untap X target permanents.'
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
- oracle_text advisory -- Rancor: oracle_text diverges (similarity 0.29); scryfall="Enchant creature\nEnchanted creature gets +2/+0 and has trample.\nWhen this Aura is put into a graveyard from
- oracle_text advisory -- Daybreak Coronet: oracle_text diverges (similarity 0.31); scryfall='Enchant creature with another Aura attached to it\nEnchanted creature gets +3/+3 and has first strike, vigilan
- oracle_text advisory -- Armadillo Cloak: oracle_text diverges (similarity 0.56); scryfall='Enchant creature\nEnchanted creature gets +2/+2 and has trample.\nWhenever enchanted creature deals damage, yo
- oracle_text advisory -- Hyena Umbra: oracle_text diverges (similarity 0.52); scryfall='Enchant creature\nEnchanted creature gets +1/+1 and has first strike.\nUmbra armor (If enchanted creature woul
- oracle_text advisory -- Spirit Mantle: oracle_text diverges (similarity 0.66); scryfall='Enchant creature\nEnchanted creature gets +1/+1 and has protection from creatures.'
- oracle_text advisory -- Spider Umbra: oracle_text diverges (similarity 0.40); scryfall='Enchant creature\nEnchanted creature gets +1/+1 and has reach. (It can block creatures with flying.)\nUmbra ar
- oracle_text advisory -- Ancestral Mask: oracle_text diverges (similarity 0.59); scryfall='Enchant creature\nEnchanted creature gets +2/+2 for each other enchantment on the battlefield.'
- oracle_text advisory -- Alpha Authority: oracle_text diverges (similarity 0.54); scryfall="Enchant creature\nEnchanted creature has hexproof and can't be blocked by more than one creature."
- oracle_text advisory -- Gryff's Boon: oracle_text diverges (similarity 0.75); scryfall='Enchant creature\nEnchanted creature gets +1/+0 and has flying.\n{3}{W}: Return this card from your graveyard
- oracle_text advisory -- Audacity: oracle_text diverges (similarity 0.59); scryfall="Enchant creature\nEnchanted creature gets +2/+0 and has trample. (It can deal excess combat damage to the play
- oracle_text advisory -- All That Glitters: oracle_text diverges (similarity 0.57); scryfall='Enchant creature\nEnchanted creature gets +1/+1 for each artifact and/or enchantment you control.'
- oracle_text advisory -- Spirit Link: oracle_text diverges (similarity 0.32); scryfall='Enchant creature (Target a creature as you cast this. This card enters attached to that creature.)\nWhenever e
- oracle_text advisory -- Lion Umbra: oracle_text diverges (similarity 0.69); scryfall='Enchant modified creature (Equipment, Auras its controller controls, and counters are modifications.)\nEnchant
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
- oracle_text advisory -- Misty Rainforest: oracle_text diverges (similarity 0.14); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Forest or Island card, put it onto the battlef
- oracle_text advisory -- Verdant Catacombs: oracle_text diverges (similarity 0.23); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Swamp or Forest card, put it onto the battlefi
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
- oracle_text advisory -- Imperious Perfect: oracle_text diverges (similarity 0.07); scryfall='Other Elves you control get +1/+1.\n{G}, {T}: Create a 1/1 green Elf Warrior creature token.'
- oracle_text advisory -- Dwynen, Gilt-Leaf Daen: oracle_text diverges (similarity 0.26); scryfall='Reach (This creature can block creatures with flying.)\nOther Elf creatures you control get +1/+1.\nWhenever D
- oracle_text advisory -- Pelt Collector: oracle_text diverges (similarity 0.21); scryfall="Whenever another creature you control enters or dies, if that creature's power is greater than this creature's
- oracle_text advisory -- Galadhrim Brigade: oracle_text diverges (similarity 0.32); scryfall='Squad {1}{G} (As an additional cost to cast this spell, you may pay {1}{G} any number of times. When this crea
- oracle_text advisory -- Leaf-Crowned Visionary: oracle_text diverges (similarity 0.22); scryfall='Other Elves you control get +1/+1.\nWhenever you cast an Elf spell, you may pay {G}. If you do, draw a card.'
- oracle_text advisory -- Marwyn, the Nurturer: oracle_text diverges (similarity 0.31); scryfall="Whenever another Elf you control enters, put a +1/+1 counter on Marwyn.\n{T}: Add an amount of {G} equal to Ma
- oracle_text advisory -- Arbor Elf: oracle_text diverges (similarity 0.08); scryfall='{T}: Untap target Forest.'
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
- oracle_text advisory -- Dimir Aqueduct: oracle_text diverges (similarity 0.20); scryfall="This land enters tapped.\nWhen this land enters, return a land you control to its owner's hand.\n{T}: Add {U}{
- oracle_text advisory -- Treasure Cruise: oracle_text diverges (similarity 0.15); scryfall='Delve (Each card you exile from your graveyard while casting this spell pays for {1}.)\nDraw three cards.'
- oracle_text advisory -- Dig Through Time: oracle_text diverges (similarity 0.23); scryfall='Delve (Each card you exile from your graveyard while casting this spell pays for {1}.)\nLook at the top seven
- oracle_text advisory -- Sethron, Hurloon General: oracle_text diverges (similarity 0.34); scryfall='Whenever Sethron or another nontoken Minotaur you control enters, create a 2/3 red Minotaur creature token.\n{
- oracle_text advisory -- Slaughter-Priest of Mogis: oracle_text diverges (similarity 0.21); scryfall='Whenever you sacrifice a permanent, this creature gets +2/+0 until end of turn.\n{2}, Sacrifice another creatu
- oracle_text advisory -- Atsushi, the Blazing Sky: oracle_text diverges (similarity 0.43); scryfall='Flying, trample\nWhen Atsushi dies, choose one —\n• Exile the top two cards of your library. Until the end of
- oracle_text advisory -- Inferno of the Star Mounts: oracle_text diverges (similarity 0.34); scryfall="This spell can't be countered.\nFlying, haste\n{R}: Inferno of the Star Mounts gets +1/+0 until end of turn. W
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
- oracle_text advisory -- Kitchen Finks: oracle_text diverges (similarity 0.33); scryfall="When this creature enters, you gain 2 life.\nPersist (When this creature dies, if it had no -1/-1 counters on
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
- oracle_text advisory -- Divinity of Pride: oracle_text diverges (similarity 0.11); scryfall='Flying, lifelink\nThis creature gets +4/+4 as long as you have 25 or more life.'
- oracle_text advisory -- Vampire Nighthawk: oracle_text diverges (similarity 0.42); scryfall='Flying\nDeathtouch (Any amount of damage this deals to a creature is enough to destroy it.)\nLifelink (Damage
- oracle_text advisory -- Phyrexian Obliterator: oracle_text diverges (similarity 0.19); scryfall="Trample\nWhenever a source deals damage to this creature, that source's controller sacrifices that many perman
- oracle_text advisory -- Phyrexian Arena: oracle_text diverges (similarity 0.12); scryfall='At the beginning of your upkeep, you draw a card and lose 1 life.'
- oracle_text advisory -- Tourach, Dread Cantor: oracle_text diverges (similarity 0.27); scryfall='Kicker {B}{B} (You may pay an additional {B}{B} as you cast this spell.)\nProtection from white\nWhenever an o
- oracle_text advisory -- Thoughtseize: oracle_text diverges (similarity 0.16); scryfall='Target player reveals their hand. You choose a nonland card from it. That player discards that card. You lose
- oracle_text advisory -- Hymn to Tourach: oracle_text diverges (similarity 0.11); scryfall='Target player discards two cards at random.'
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
- oracle_text advisory -- Pyroclasm: oracle_text diverges (similarity 0.14); scryfall='Pyroclasm deals 2 damage to each creature.'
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
- oracle_text advisory -- Kitesail Larcenist: oracle_text diverges (similarity 0.16); scryfall='Flying, ward {1}\nWhen this creature enters, for each player, choose up to one other target artifact or creatu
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
- oracle_text advisory -- Sanguine Bond: oracle_text diverges (similarity 0.20); scryfall='Whenever you gain life, target opponent loses that much life.'
- oracle_text advisory -- Exquisite Blood: oracle_text diverges (similarity 0.06); scryfall='Whenever an opponent loses life, you gain that much life.'
- oracle_text advisory -- Geralf's Messenger: oracle_text diverges (similarity 0.31); scryfall="This creature enters tapped.\nWhen this creature enters, target opponent loses 2 life.\nUndying (When this cre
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
- oracle_text advisory -- Speaker of the Heavens: oracle_text diverges (similarity 0.13); scryfall="Vigilance, lifelink (Attacking doesn't cause this creature to tap. Damage dealt by this creature also causes y
- oracle_text advisory -- Path to Exile: oracle_text diverges (similarity 0.12); scryfall='Exile target creature. Its controller may search their library for a basic land card, put that card onto the b
- oracle_text advisory -- Sulfur Falls: oracle_text diverges (similarity 0.27); scryfall='This land enters tapped unless you control an Island or a Mountain.\n{T}: Add {U} or {R}.'
- oracle_text advisory -- Gitaxian Probe: oracle_text diverges (similarity 0.15); scryfall="({U/P} can be paid with either {U} or 2 life.)\nLook at target player's hand.\nDraw a card."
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
- oracle_text advisory -- Garruk, Caller of Beasts: oracle_text diverges (similarity 0.16); scryfall='+1: Reveal the top five cards of your library. Put all creature cards revealed this way into your hand and the
- oracle_text advisory -- Liliana of the Dark Realms: oracle_text diverges (similarity 0.20); scryfall='+1: Search your library for a Swamp card, reveal it, put it into your hand, then shuffle.\n−3: Target creature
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
- oracle_text advisory -- Eye of Ugin: oracle_text diverges (similarity 0.17); scryfall='Colorless Eldrazi spells you cast cost {2} less to cast.\n{7}, {T}: Search your library for a colorless creatu
- oracle_text advisory -- Kozilek, Butcher of Truth: oracle_text diverges (similarity 0.32); scryfall='When you cast this spell, draw four cards.\nAnnihilator 4 (Whenever this creature attacks, defending player sa
- oracle_text advisory -- Ulamog, the Ceaseless Hunger: oracle_text diverges (similarity 0.15); scryfall='When you cast this spell, exile two target permanents.\nIndestructible\nWhenever Ulamog attacks, defending pla
- oracle_text advisory -- Ulamog, the Infinite Gyre: oracle_text diverges (similarity 0.31); scryfall='When you cast this spell, destroy target permanent.\nIndestructible\nAnnihilator 4 (Whenever this creature att
- oracle_text advisory -- Long-Term Plans: oracle_text diverges (similarity 0.09); scryfall='Search your library for a card, then shuffle and put that card third from the top.'
- oracle_text advisory -- Toxic Deluge: oracle_text diverges (similarity 0.06); scryfall='As an additional cost to cast this spell, pay X life.\nAll creatures get -X/-X until end of turn.'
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
- oracle_text advisory -- Voyaging Satyr: oracle_text diverges (similarity 0.09); scryfall='{T}: Untap target land.'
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
- oracle_text advisory -- Temur Battle Rage: oracle_text diverges (similarity 0.31); scryfall='Target creature gains double strike until end of turn.\nFerocious — That creature also gains trample until end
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
- oracle_text advisory -- Go for the Throat: oracle_text diverges (similarity 0.07); scryfall='Destroy target nonartifact creature.'
- oracle_text advisory -- Doom Blade: oracle_text diverges (similarity 0.10); scryfall='Destroy target nonblack creature.'
- oracle_text advisory -- Bloodchief's Thirst: oracle_text diverges (similarity 0.32); scryfall='Kicker {2}{B} (You may pay an additional {2}{B} as you cast this spell.)\nDestroy target creature or planeswal
- oracle_text advisory -- Consuming Vapors: oracle_text diverges (similarity 0.23); scryfall="Target player sacrifices a creature of their choice. You gain life equal to that creature's toughness.\nReboun
- oracle_text advisory -- Donate: oracle_text diverges (similarity 0.10); scryfall='Target player gains control of target permanent you control.'
- oracle_text advisory -- Illusions of Grandeur: oracle_text diverges (similarity 0.28); scryfall='Cumulative upkeep {2} (At the beginning of your upkeep, put an age counter on this permanent, then sacrifice i
- oracle_text advisory -- Abyssal Persecutor: oracle_text diverges (similarity 0.14); scryfall="Flying, trample\nYou can't win the game and your opponents can't lose the game."
- oracle_text advisory -- Innocent Blood: oracle_text diverges (similarity 0.10); scryfall='Each player sacrifices a creature of their choice.'
- oracle_text advisory -- Puca's Mischief: oracle_text diverges (similarity 0.21); scryfall='At the beginning of your upkeep, you may exchange control of target nonland permanent you control and target n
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
- oracle_text advisory -- Assault Formation: oracle_text diverges (similarity 0.31); scryfall="Each creature you control assigns combat damage equal to its toughness rather than its power.\n{G}: Target cre
- oracle_text advisory -- Arcades, the Strategist: oracle_text diverges (similarity 0.53); scryfall="Flying, vigilance\nWhenever a creature you control with defender enters, draw a card.\nEach creature you contr
- oracle_text advisory -- Overgrown Battlement: oracle_text diverges (similarity 0.20); scryfall='Defender\n{T}: Add {G} for each creature you control with defender.'
- oracle_text advisory -- Tree of Redemption: oracle_text diverges (similarity 0.15); scryfall="Defender\n{T}: Exchange your life total with this creature's toughness."
- oracle_text advisory -- Jaddi Offshoot: oracle_text diverges (similarity 0.33); scryfall='Defender\nLandfall — Whenever a land you control enters, you gain 1 life.'
- oracle_text advisory -- Spara's Headquarters: oracle_text diverges (similarity 0.50); scryfall='({T}: Add {G}, {W}, or {U}.)\nThis land enters tapped.\nCycling {3} ({3}, Discard this card: Draw a card.)'
- oracle_text advisory -- Master Apothecary: oracle_text diverges (similarity 0.17); scryfall='Tap an untapped Cleric you control: Prevent the next 2 damage that would be dealt to any target this turn.'
- oracle_text advisory -- Battletide Alchemist: oracle_text diverges (similarity 0.34); scryfall='If a source would deal damage to a player, you may prevent X of that damage, where X is the number of Clerics
- oracle_text advisory -- Soltari Visionary: oracle_text diverges (similarity 0.28); scryfall='Shadow (This creature can block or be blocked by only creatures with shadow.)\nWhenever this creature deals da
- oracle_text advisory -- Glowrider: oracle_text diverges (similarity 0.10); scryfall='Noncreature spells cost {1} more to cast.'
- oracle_text advisory -- Fiend Hunter: oracle_text diverges (similarity 0.14); scryfall="When this creature enters, you may exile another target creature.\nWhen this creature leaves the battlefield,
- oracle_text advisory -- Leonin Relic-Warder: oracle_text diverges (similarity 0.22); scryfall="When this creature enters, you may exile target artifact or enchantment.\nWhen this creature leaves the battle
- oracle_text advisory -- Ancestor's Prophet: oracle_text diverges (similarity 0.06); scryfall='Tap five untapped Clerics you control: You gain 10 life.'
- oracle_text advisory -- Westvale Abbey: oracle_text diverges (similarity 0.11); scryfall='{T}: Add {C}.\n{5}, {T}, Pay 1 life: Create a 1/1 white and black Human Cleric creature token.\n{5}, {T}, Sacr
- oracle_text advisory -- Ormendahl, Profane Prince: oracle_text diverges (similarity 0.07); scryfall='Flying, lifelink, indestructible, haste'
- oracle_text advisory -- Tavern Scoundrel: oracle_text diverges (similarity 0.73); scryfall='Whenever you win a coin flip, create two Treasure tokens. (They\'re artifacts with "{T}, Sacrifice this token:
- oracle_text advisory -- Frenetic Efreet: oracle_text diverges (similarity 0.59); scryfall="Flying\n{0}: Flip a coin. If you win the flip, this creature phases out. If you lose the flip, sacrifice this
- oracle_text advisory -- Well of Lost Dreams: oracle_text diverges (similarity 0.15); scryfall='Whenever you gain life, you may pay {X}, where X is less than or equal to the amount of life you gained. If yo
- oracle_text advisory -- Horizon Stone: oracle_text diverges (similarity 0.16); scryfall='If you would lose unspent mana, that mana becomes colorless instead.'
- oracle_text advisory -- Omnath, Locus of Mana: oracle_text diverges (similarity 0.22); scryfall="You don't lose unspent green mana as steps and phases end.\nOmnath gets +1/+1 for each unspent green mana you
- oracle_text advisory -- Wilderness Reclamation: oracle_text diverges (similarity 0.17); scryfall='At the beginning of your end step, untap all lands you control.'
- oracle_text advisory -- Autochthon Wurm: oracle_text diverges (similarity 0.69); scryfall="Convoke (Your creatures can help cast this spell. Each creature you tap while casting this spell pays for {1}
- oracle_text advisory -- Shadow of Mortality: oracle_text diverges (similarity 0.63); scryfall='If your life total is less than your starting life total, this spell costs {X} less to cast, where X is the di
- oracle_text advisory -- Kaboom!: oracle_text diverges (similarity 0.64); scryfall="Choose any number of target players or planeswalkers. For each of them, reveal cards from the top of your libr
- oracle_text advisory -- Calibrated Blast: oracle_text diverges (similarity 0.68); scryfall="Reveal cards from the top of your library until you reveal a nonland card. Put the revealed cards on the botto
- oracle_text advisory -- Krosan Verge: oracle_text diverges (similarity 0.48); scryfall='This land enters tapped.\n{T}: Add {C}.\n{2}, {T}, Sacrifice this land: Search your library for a Forest card
- oracle_text advisory -- Blast of Genius: oracle_text diverges (similarity 0.54); scryfall="Choose any target. Draw three cards, then discard a card. Blast of Genius deals damage equal to the discarded
- oracle_text advisory -- Draco: oracle_text diverges (similarity 0.66); scryfall='Domain — This spell costs {2} less to cast for each basic land type among lands you control.\nFlying\nDomain —
- oracle_text advisory -- Earthquake Dragon: oracle_text diverges (similarity 0.53); scryfall='This spell costs {X} less to cast, where X is the total mana value of Dragons you control.\nFlying, trample\n{
- oracle_text advisory -- Awakening: oracle_text diverges (similarity 0.18); scryfall='At the beginning of each upkeep, untap all creatures and lands.'
- oracle_text advisory -- Capsize: oracle_text diverges (similarity 0.65); scryfall="Buyback {3} (You may pay an additional {3} as you cast this spell. If you do, put this card into your hand as
- oracle_text advisory -- Spell Burst: oracle_text diverges (similarity 0.73); scryfall='Buyback {3} (You may pay an additional {3} as you cast this spell. If you do, put this card into your hand as
- oracle_text advisory -- Memory Crystal: oracle_text diverges (similarity 0.32); scryfall='Buyback costs cost {2} less.'
- oracle_text advisory -- Semblance Anvil: oracle_text diverges (similarity 0.74); scryfall='Imprint — When this artifact enters, you may exile a nonland card from your hand.\nSpells you cast that share
- oracle_text advisory -- Whispers of the Muse: oracle_text diverges (similarity 0.66); scryfall='Buyback {5} (You may pay an additional {5} as you cast this spell. If you do, put this card into your hand as
- oracle_text advisory -- Nirkana Revenant: oracle_text diverges (similarity 0.11); scryfall='Whenever you tap a Swamp for mana, add an additional {B}.\n{B}: This creature gets +1/+1 until end of turn.'
- oracle_text advisory -- Crypt Ghast: oracle_text diverges (similarity 0.17); scryfall='Extort (Whenever you cast a spell, you may pay {W/B}. If you do, each opponent loses 1 life and you gain that
- oracle_text advisory -- Exsanguinate: oracle_text diverges (similarity 0.14); scryfall='Each opponent loses X life. You gain life equal to the life lost this way.'
- oracle_text advisory -- Diabolic Tutor: oracle_text diverges (similarity 0.25); scryfall='Search your library for a card, put that card into your hand, then shuffle.'
- oracle_text advisory -- Increasing Ambition: oracle_text diverges (similarity 0.31); scryfall='Search your library for a card and put that card into your hand. If this spell was cast from a graveyard, inst
- oracle_text advisory -- Wayfarer's Bauble: oracle_text diverges (similarity 0.17); scryfall='{2}, {T}, Sacrifice this artifact: Search your library for a basic land card, put that card onto the battlefie
- oracle_text advisory -- In Garruk's Wake: oracle_text diverges (similarity 0.16); scryfall="Destroy all creatures you don't control and all planeswalkers you don't control."
- oracle_text advisory -- Platinum Emperion: oracle_text diverges (similarity 0.44); scryfall="Your life total can't change. (You can't gain or lose life. You can't pay any amount of life except 0.)"
- oracle_text advisory -- Silvos, Rogue Elemental: oracle_text diverges (similarity 0.05); scryfall='Trample\n{G}: Regenerate Silvos.'
- oracle_text advisory -- Thrun, the Last Troll: oracle_text diverges (similarity 0.16); scryfall="This spell can't be countered.\nHexproof (This creature can't be the target of spells or abilities your oppone
- oracle_text advisory -- Primalcrux: oracle_text diverges (similarity 0.21); scryfall="Trample\nChroma — This creature's power and toughness are each equal to the number of green mana symbols in th
- oracle_text advisory -- Overwhelming Stampede: oracle_text diverges (similarity 0.15); scryfall='Until end of turn, creatures you control gain trample and get +X/+X, where X is the greatest power among creat
- oracle_text advisory -- Indrik Stomphowler: oracle_text diverges (similarity 0.06); scryfall='When this creature enters, destroy target artifact or enchantment.'
- oracle_text advisory -- Forgotten Ancient: oracle_text diverges (similarity 0.14); scryfall='Whenever a player casts a spell, you may put a +1/+1 counter on this creature.\nAt the beginning of your upkee
- oracle_text advisory -- Mosswort Bridge: oracle_text diverges (similarity 0.15); scryfall='Hideaway 4 (When this land enters, look at the top four cards of your library, exile one face down, then put t
- oracle_text advisory -- Akroma, Angel of Fury: oracle_text diverges (similarity 0.55); scryfall="This spell can't be countered.\nFlying, trample, protection from white and from blue\n{R}: Akroma gets +1/+0 u
- oracle_text advisory -- Skyship Stalker: oracle_text diverges (similarity 0.50); scryfall='Flying\n{R}: This creature gets +1/+0 until end of turn.\n{R}: This creature gains first strike until end of t
- oracle_text advisory -- Moltensteel Dragon: oracle_text diverges (similarity 0.29); scryfall='({R/P} can be paid with either {R} or 2 life.)\nFlying\n{R/P}: This creature gets +1/+0 until end of turn.'
- oracle_text advisory -- Comet Storm: oracle_text diverges (similarity 0.55); scryfall='Multikicker {1} (You may pay an additional {1} any number of times as you cast this spell.)\nChoose any target
- oracle_text advisory -- Braid of Fire: oracle_text diverges (similarity 0.42); scryfall='Cumulative upkeep—Add {R}. (At the beginning of your upkeep, put an age counter on this permanent, then sacrif
- oracle_text advisory -- Prismatic Omen: oracle_text diverges (similarity 0.12); scryfall='Lands you control are every basic land type in addition to their other types.'
- oracle_text advisory -- Dryad of the Ilysian Grove: oracle_text diverges (similarity 0.37); scryfall='You may play an additional land on each of your turns.\nLands you control are every basic land type in additio
- oracle_text advisory -- Urborg, Tomb of Yawgmoth: oracle_text diverges (similarity 0.15); scryfall='Each land is a Swamp in addition to its other land types.'
- oracle_text advisory -- Yavimaya, Cradle of Growth: oracle_text diverges (similarity 0.24); scryfall='Each land is a Forest in addition to its other land types.'
- oracle_text advisory -- Leyline of the Guildpact: oracle_text diverges (similarity 0.22); scryfall='If this card is in your opening hand, you may begin the game with it on the battlefield.\nEach nonland permane
- oracle_text advisory -- Indatha Triome: oracle_text diverges (similarity 0.38); scryfall='({T}: Add {W}, {B}, or {G}.)\nThis land enters tapped.\nCycling {3} ({3}, Discard this card: Draw a card.)'
- oracle_text advisory -- Ketria Triome: oracle_text diverges (similarity 0.39); scryfall='({T}: Add {G}, {U}, or {R}.)\nThis land enters tapped.\nCycling {3} ({3}, Discard this card: Draw a card.)'
- oracle_text advisory -- Farseek: oracle_text diverges (similarity 0.22); scryfall='Search your library for a Plains, Island, Swamp, or Mountain card, put it onto the battlefield tapped, then sh
- oracle_text advisory -- Ignis Scientia: oracle_text diverges (similarity 0.40); scryfall="When Ignis Scientia enters, look at the top six cards of your library. You may put a land card from among them
- oracle_text advisory -- Last Stand: oracle_text diverges (similarity 0.38); scryfall='Target opponent loses 2 life for each Swamp you control. Last Stand deals damage to target creature equal to t
- oracle_text advisory -- Treasured Find: oracle_text diverges (similarity 0.07); scryfall='Return target card from your graveyard to your hand. Exile Treasured Find.'
- oracle_text advisory -- Qasali Pridemage: oracle_text diverges (similarity 0.12); scryfall='Exalted (Whenever a creature you control attacks alone, that creature gets +1/+1 until end of turn.)\n{1}, Sac
- oracle_text advisory -- Abrupt Decay: oracle_text diverges (similarity 0.09); scryfall="This spell can't be countered.\nDestroy target nonland permanent with mana value 3 or less."
- oracle_text advisory -- Maelstrom Pulse: oracle_text diverges (similarity 0.12); scryfall='Destroy target nonland permanent and all other permanents with the same name as that permanent.'
- oracle_text advisory -- Decimate: oracle_text diverges (similarity 0.16); scryfall="Destroy target artifact, target creature, target enchantment, and target land. (You can't cast this spell unle
- oracle_text advisory -- Merciless Eviction: oracle_text diverges (similarity 0.14); scryfall='Choose one —\n• Exile all artifacts.\n• Exile all creatures.\n• Exile all enchantments.\n• Exile all planeswal
- oracle_text advisory -- Mind Sludge: oracle_text diverges (similarity 0.09); scryfall='Target player discards a card for each Swamp you control.'
- oracle_text advisory -- Global Ruin: oracle_text diverges (similarity 0.13); scryfall='Each player chooses from the lands they control a land of each basic land type, then sacrifices the rest.'
- oracle_text advisory -- Bring to Light: oracle_text diverges (similarity 0.18); scryfall='Converge — Search your library for a creature, instant, or sorcery card with mana value less than or equal to
- oracle_text advisory -- Squee, Goblin Nabob: oracle_text diverges (similarity 0.19); scryfall='At the beginning of your upkeep, you may return this card from your graveyard to your hand.'
- oracle_text advisory -- Krovikan Horror: oracle_text diverges (similarity 0.30); scryfall='At the beginning of the end step, if this card is in your graveyard with a creature card directly above it, yo
- oracle_text advisory -- Master of Death: oracle_text diverges (similarity 0.60); scryfall='When this creature enters, surveil 2. (Look at the top two cards of your library, then put any number of them
- oracle_text advisory -- Ivory Tower: oracle_text diverges (similarity 0.31); scryfall='At the beginning of your upkeep, you gain X life, where X is the number of cards in your hand minus 4.'
- oracle_text advisory -- Cathartic Reunion: oracle_text diverges (similarity 0.18); scryfall='As an additional cost to cast this spell, discard two cards.\nDraw three cards.'
- oracle_text advisory -- Firestorm: oracle_text diverges (similarity 0.15); scryfall='As an additional cost to cast this spell, discard X cards.\nFirestorm deals X damage to each of X targets.'
- oracle_text advisory -- Conflagrate: oracle_text diverges (similarity 0.37); scryfall='Conflagrate deals X damage divided as you choose among any number of targets.\nFlashback—{R}{R}, Discard X car
- oracle_text advisory -- Fateful Showdown: oracle_text diverges (similarity 0.35); scryfall='Fateful Showdown deals damage to any target equal to the number of cards in your hand. Discard all the cards i
- oracle_text advisory -- Buried Alive: oracle_text diverges (similarity 0.27); scryfall='Search your library for up to three creature cards, put them into your graveyard, then shuffle.'
- oracle_text advisory -- Collective Defiance: oracle_text diverges (similarity 0.47); scryfall='Escalate {1} (Pay this cost for each mode chosen beyond the first.)\nChoose one or more —\n• Target player dis
- oracle_text advisory -- Cavalier of Flame: oracle_text diverges (similarity 0.52); scryfall='{1}{R}: Creatures you control get +1/+0 and gain haste until end of turn.\nWhen this creature enters, discard
- clause_ledger: no dedicated per-clause artifact. Its function -- every oracle clause modeled/inert/deferred -- is covered by coverage(partial hard-stop) + bracket-note deferrals + viewer oracle cross-check + audit_card_fields oracle-diff. A dedicated ledger is deferred (high per-card cost, marginal added rigor).
- claude_sweep recorded at commit f24541919 (HEAD 45a802ad132b); re-run if play changed since (play_invariants + smoke digests track play live).

<!-- verify_deck:end -->
