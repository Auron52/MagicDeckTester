# Analysis ledger — Clerics

Deck: `decks/Clerics/Clerics.cod` (60, mono-white Cleric lifegain; no sideboard).
Started 2026-12-01 on branch `phase-1-2-deck-analyzer` (base d4045acb1). Box: 12-thread / ~10 GB
(the slow box: one heavy build/batch at a time under `flock build/.heavy.lock`).

Status: **Stage 2 (implementation) complete** -- every card implemented (below); Stage 3 next.

## Stage 1 — coverage (2026-12-01)

Already implemented (shared with CritterLifegain / Lifegain decks): Mother of Runes, Soul Warden,
Plains, Orzhov Basilica, Soul's Attendant, Voice of the Blessed, Speaker of the Heavens, Auriok
Champion, Heliod Sun-Crowned, Cavern of Souls.

Missing (9): Fiend Hunter, Master Apothecary, Battletide Alchemist, Leonin Relic-Warder, Soltari
Visionary, Glowrider, Well of Lost Dreams, Ancestor's Prophet, Westvale Abbey (// Ormendahl, Profane
Prince).

Deck-specific gaps in ALREADY-implemented cards (their notes were written for other lists):
- **Cavern of Souls** — modelled as "any creature" for its type choice ("exact for a tribal list whose
  creatures share the named type"). NOT exact here: Heliod, Sun-Crowned is a God (not a Cleric), so
  Cavern-named-Cleric coloured mana cannot pay Heliod's {W}. Every other creature in the list (and
  Westvale's token) is a Cleric. Gap: model the chosen creature type.
- **Speaker of the Heavens** — the `tap_token_min_life_above_start` gate "is read on the state the plan
  starts from ... inert here: the list has no main-phase lifegain". Clerics HAS main-phase lifegain:
  Ancestor's Prophet's activation (+10), Soul Warden/Attendant/Champion triggers on every creature
  cast, Westvale's token. Gap: Speaker must be able to activate after a same-main lifegain.
- Speaker's restricted post-combat main is opened by `ColossusHammerProvider`; Clerics needs its own
  provider that carries it (Stage 4a).

## Mechanism groups (research fan-out)

| group | cards | notes |
|---|---|---|
| A | Master Apothecary, Battletide Alchemist, Soltari Visionary, Glowrider | prevention (inert?), shadow + damage trigger, Thalia-style tax (hits our own Well) |
| B | Fiend Hunter, Leonin Relic-Warder | ETB "may exile target" until LTB (Brutal Cathar precedent) |
| C | Ancestor's Prophet + Speaker same-main gate | tap-five-untapped-<type> cost (Captivating Vampire precedent) |
| D | Well of Lost Dreams | whenever you gain life, may pay X <= gained, draw X |
| E | Westvale Abbey // Ormendahl | token land ability + sac-five transform, untap |
| F | Cavern of Souls | chosen creature type |

## Cards done + tier

Integrator #1 (2026-12-02):

| card / gap | tier | what the engine does now |
|---|---|---|
| Master Apothecary | 1 (+ deferral) | 2/2 Human Cleric body. Activated prevention not modelled (PROVISIONAL, below). |
| Battletide Alchemist | 1 (+ deferral) | 3/4 Kithkin Cleric body. Prevention replacement not modelled (PROVISIONAL, below). |
| Soltari Visionary | 2 (+ deferral) | 2/2 Soltari Cleric; `Keyword::Shadow` added as an INERT evasion tag (nothing blocks). Enchantment-destroy damage trigger not modelled (PROVISIONAL, below). |
| Glowrider | 1 | `noncreature_spell_tax 1` (Thalia's symmetric tax): Well of Lost Dreams costs {5} per Glowrider. NOTE for Stage 4a: this param alone routes a deck to the `soldiers` provider flag -- the Clerics provider must route above it. |
| Cavern of Souls (gap) | 2 | `colored_creature_chosen_type`: the type is chosen at every entry route (provider pick; generic = dominant subtype = **Cleric**), stored on the permanent unless every creature card carries it (identity fold -> mono-tribal decks unchanged). Coloured mana then pays only creature spells of that type in every payer (greedy, backtracker, flow oracle, payment oracle, exact order walk, mana cache key); the batch prepay declines a batch holding an off-type creature. **Heliod can no longer be paid with Cavern colour.** Human play: `creature_type` menu when the choice is live; old references replay with `--legacy-cavern-type`. |
| Fiend Hunter | 2/3 | O-Ring linked-exile machinery + `etb_exile_until_leaves_types ["Creature"]` + `etb_exile_until_leaves_optional`. Search: base = decline, one pinned variant per identity class of legal target (both sides), per matching hand card, per devotion-gated God not yet a creature. Human: dig "(may exile until leaves)". |
| Leonin Relic-Warder | 2/3 | Same, filter Artifact/Enchantment (legal here: Well, Heliod). No target pruned; exiling the Well is weakly dominated in Clerics -- a candidate Clerics-provider restriction (USER-owned prune), not taken. |
| Ancestor's Prophet | 3 | `PermAbilityMode::TapSubtypeLifegain` on the Captivating Vampire tap-five machinery: searched five-body axis (count vectors over identity classes), sick bodies and itself pay, ONE GainLife(10) event; Prophet-only classification files a below-gate Speaker as live-{T}; second activation via site 9 (`kActTapSubtypeLive`); viewer `tapgain=` + five `target` prompts. test_ancestors_prophet 13/13; Vampires/Speaker/Martyr/Colossus unit suites + 62 scenarios green. |
| Speaker of the Heavens (gap) | 2 | Gate already re-read mid-main via site 9 (MTG_BP_SPEAKER_GATE); Prophet's activation now counts as a gain (`PlanActionMayGainLife`); stale card note rewritten. Scenarios `clerics_prophet_then_speaker_same_main` T6, `clerics_warden_casts_cross_speaker_gate` T6. |
| ClericsProvider (Stage 4a) | -- | Own provider (DeckProvider base, not Soldiers), routed FIRST (above soldiers/critter; Glowrider's tax alone would route to soldiers). Restricted M2 = Speaker clause (MTG_SPEAKER_M2) OR live Prophet (`MTG_CLERICS_PROPHET_M2`, default ON, PROVISIONAL -- USER's call). `clerics_m2_prophet_speaker` T6 vs `_off` control T7. Only decks/Clerics + the fixture deck carry the signature cards. |

| Westvale Abbey // Ormendahl | 3 | Token on the tap_token family (+ `tap_token_life_cost`; life is a cost, legal at life >= 1) with the source's own-mana debit (correctness fix for every tap-token source: the Abbey's own {C} no longer counts toward its own {5}). Transform = `PermAbilityMode::TapSacTransform`: {T} before {5}; the five bodies SEARCHED (count vectors over full-identity readiness classes, sound readiness-dominance fold, no width cap; engine only ORDERS variants); simultaneous sacrifice (`SacrificeTogether`); same-object face swap, untap, haste, legend rule (+ legend-keep fan); site 9 key `kActTapSacTransform`; viewer `transform=` + five `sacrifice` prompts. test_westvale_abbey 14/14; full mtg-test 4466/4466. Not built: opponent-end-step window; same-plan arrivals reach the transform through a site-9 re-plan rather than as hypothetical bodies. |
| ClericsProvider M2 (Westvale) | -- | `MTG_CLERICS_WESTVALE_M2` DEFAULT ON, PROVISIONAL (USER's call): the restricted post-combat main opens for a payable Abbey and admits its token tap + transform variants; main 1 keeps both. `clerics_westvale_attack_then_transform` T5 vs `_off` T6. |

| Well of Lost Dreams | 3 | `lifegain_may_pay_draw`: one trigger per life-gain event, settled after the FireLifegainWatchers walk; X generic via TapForCostDirect(for_creature=false) (Cavern pays only {C}; Glowrider taxes the cast, not the trigger). X SEARCHED: main-phase pin (Visionary/Mihail `mihail_pay_choice` slot) as X budgets at OBSERVED group starts (a recording apply, `g_well_probe`, reads the real trigger ordinals -- the first draft's predicted ordinals left reachable payments unexpressible, fixed before landing), count fold + first-paid-group fold via the site-10 breakpoint, no width cap; combat total pin `Plan::well_combat_pay`; cards drawn in combat open the ClericsProvider main 2 (`MTG_CLERICS_WELL_M2`, default ON, PROVISIONAL). Playout beyond the horizon pays the spare X; upkeep declines. Viewer `x_value` kind `lifegain_draw`. test_clerics_well 12/12; mtg-test 4477/4477; scenarios 687/687 (`clerics_well_prophet_draw_cast_same_main` T6, `clerics_well_combat_draw_opens_main2`). Full deck d5/20 ms: 8 games avg 6.0, 12 more avg 5.08. Viewer audit PASS. |

Engine fixes riding Group B (correctness, all decks): an opponent spawn exiled by the O-Ring resolver is a TOKEN and
ceases to exist (it used to be parked and returned); the resolver now runs the leave refreshes (devotion, type statics,
reconfigure, orphaned Auras, Athreos, permanent-left flag).

### Stage-2 verification of groups A, B, F (integrator #1b, 2026-12-02)

Tree: `f27953bba` (A) + `207bda680` (F + B, one commit; not split -- the two share hunks in SpellEffects.h,
TurnSolver.cpp, cards.json, main.cpp) + `010ede57f` (test fix) + `75ee41079` (Scryfall snapshot). Unpushed.

- **Build**: full Release build green (mtg, mtg-analyze, mtg-test), no compile errors.
- **Unit**: the two new files 18/18 (526 assertions); the Cavern / Fiend Hunter / Relic-Warder / O-Ring /
  Enchanted Evening / Merfolk / Giada filter 72/72 after the fix below; whole `mtg-test` **4439/4439**.
  Fix: three Enchanted Evening cases (`lock1` Opalescence SBA death, `lock35` Calming Verse sweep-self and Force of
  Vigor) used an opponent SPAWN as the O-Ring target to test the linked RETURN. A spawn is a token, so under the
  spawn-token fix it ceases to exist; the cases now exile a nontoken opponent creature (number below
  `kFirstOppSpawnNumber`) and keep every return assertion (`010ede57f`).
- **Card audits**: `audit_card_costs.py` rc 0 (761/761 compared, all match). `audit_card_fields.py --update` added the
  six new cards to `scryfall_reference.json` (HTTP 429 on 245 unrelated cards, entries kept); the offline audit rc 0
  (968 cards, hard fields match; oracle_text divergences advisory as usual).
- **Smoke** (Release, `MTG_PGO=0`, 12 threads, makespan 79.6 min): **261/263 byte-identical**, including every other
  Cavern deck (Beasts, Elves, Goblins, Minotaur, Slivers, Soldiers: identity fold) and Knights (Oblivion Ring). The
  two movers are both Merfolk Turns, the expected rules fix:
  - `merfolkturns_smoke_d0_s1001` 5.9040 -> 5.9140: 9 games, 6 slower (gi290 T8 -> loss, gi474 6->8, gi816 5->6,
    gi852 5->8, gi878 6->8, gi986 6->7) and 3 play-changed at the same turn (gi55, gi330, gi542).
  - `merfolkturns_smoke_d5_s1001` 5.5300 unchanged, gi55 play-changed (T6 both).
  - Attribution, every game: the new binary run with `--legacy-cavern-type` reproduces the smoke-baseline snapshot's
    per-turn line EXACTLY in all 10 games, and the first divergence is always a **Seahunter** cast ({2}{U}{U}, a Human
    Mercenary) that the old "any creature" Cavern paid with its {U} and Cavern naming Merfolk now cannot (e.g. gi542:
    Cavern + Sol Ring + Island on T2). Seahunter is cast a turn later; d0's greedy line loses tempo (the slowdowns).
    A rules-correct change, nothing to fix. GT NOT accepted (the orchestrator's call).
- **Reference replay** (`viewer_protocol_check.py --strict`, the 143 references of every Cavern / O-Ring deck:
  Merfolk Turns, Knights, Slivers, Goblins, Elves, Beasts, Minotaur, Soldiers; Enchanted Evening has none): 50 ok,
  93 repaired (informational), **0 play-drift, 0 board-diverged, 0 enum-gap, 0 shuffle-dead, 0 contract-fail**; 0
  stateless fallbacks in 2238 steps. Every existing reference predates the `cavern_type` stamp and so replays under
  `--legacy-cavern-type` (the model it was played with).

## Stage 5 (2026-12-02)

### Claude-play sweep (16 Opus agents, seeds 50001-50016, `logs/clerics/sweep/`)
Frozen binary `build/scratch/clerics-sweep/mtg` (src at 11:04 UTC), `--reveal 6`, search benchmark d5 b200.
Search avg **5.625**, Claude avg **5.625**: 14 ties, 50015 search faster (T6 vs T7, the agent's bottom), 50014 Claude
faster (T5 vs T6). Flags:
- **50014 (Claude T5, search T6 at d5 b200, d5 b0 AND d8 b0) -- REAL, FIXED.** Not clairvoyance (the search knows the
  draws too). The T5 line needs Auriok Champion cast BEFORE Speaker of the Heavens on T3 so Champion gains on Speaker's
  entry. `GenericProvider::CastOrderRank` gives every creature tier 10, `CastOrderLessRanked` (ManaPayment.cpp) keeps
  plan order on a tie and the search does not permute casts, so Champion-before-Speaker was unfindable at any
  budget. Fix `a68c6f021`: `ClericsProvider::CastOrderRank` puts the enter-lifegain watchers (Soul Warden, Soul's
  Attendant, Auriok Champion) at 9, ahead of other creatures (10). Lever `MTG_CLERICS_WATCHER_ORDER`, default ON,
  **PROVISIONAL -- the USER owns the cast order** (same shape as the CritterLifegain / Creature Giving / LHC rulings).
  Seed 50014: ON T5 at d5 b200 / d5 b0 / d8 b0, OFF T6. Unit `test_clerics_cast_order`.
- 50007 (low): `--validate-line 'act=Heliod, Sun-Crowned'` answers `accept` while its `search_lines` entry says
  `payable:false` (only one untapped Plains for the {1}{W} grant). Validator reporting only: the executed plan list
  does not pay it. Information, no play impact.
- 50010 / 50012 (cosmetic): Cavern of Souls shown both on the battlefield and in hand in its `creature_type` frame;
  sacrificed Angel tokens listed in the graveyard (the engine's existing token convention).

### Canon audit site 10 -- ROOT-CAUSED, fix DEFERRED (not a Clerics outcome change)
Root cause: **Orzhov Basilica** (Karoo). Its ETB bounce returns a land to hand, which arms the site-10 hand-entry
breakpoint, but `PlanOpensBreakpoint` had no clause for it, so the continuation was the canon front at any budget (it
casts old hand cards the plan declined; "play the Karoo and hold" unfindable). A variant-fan fix (`4ef022b22`, branch
`wip/karoo-site10-variants`) takes Clerics to 0 UNCHALLENGEABLE, and the Karoo fix alone moves **no** Clerics game
(600 held-out games identical). It is net +1 on four other Karoo decks (all slower games recover at d8 b0), so it
FAILS the per-deck bar and was taken out of this landing. Full write-up, A/B table and the proposed exact fold:
`docs/design/karoo-site10-canon.md` (USER question: fold design). Disclosed in 6a: 51 UNCHALLENGEABLE site-10 canon
defaults remain on the shipped Clerics engine (measured outcome-neutral on 600 games).

### Clerics cast order -- held-out A/B
Seed 7400001, 600 games, play depth: watcher order ON 5.3400 vs OFF 5.3667 -- 17 games faster, 1 slower (gi150 T5->T6,
recovers to T5 at d8 b0), net **-16 turns**. ON is the shipped default (PROVISIONAL until the USER rules).

### Speaker of the Heavens cards.json note
The "breakpoint never arms here" / event-count remarks were written for the Colossus Hammer list; scoped to it
(`27b9a1bea`, text only).

## Provisional deferrals (awaiting USER sign-off)

- **Master Apothecary** -- "Tap an untapped Cleric you control: prevent the next 2 damage ..." not modelled: the only
  damage in this engine is OUR combat damage to the passive opponent; preventing it is never better, and the tap cost
  only removes an attacker / a tap-cost Cleric. "Never activate" loses nothing.
- **Battletide Alchemist** -- "you may prevent X of that damage" not modelled: the only damage to a player is ours to
  the opponent; declining is exact play.
- **Soltari Visionary** -- "Whenever this deals damage to a player, destroy target enchantment that player controls"
  not modelled: the opponent never controls an enchantment here, so the trigger never has a target (CR 603.3d).
- **Fiend Hunter / Leonin Relic-Warder (PARTIAL)** -- the ETB/LTB stack race (the source leaving before its ETB
  resolves makes the exile permanent) is not modelled; Relic-Warder never targets itself (not an artifact/enchantment).

- **Ancestor's Prophet (PARTIAL)** -- no in-combat activation window (tapping vigilant attackers after declaration,
  before damage; Bloodline Keeper combat-window precedent). Prophet sets `deck_has_tap_steal`, which also disables the
  audit-only goal fold for Clerics (perf only).

- **Westvale Abbey (PARTIAL)** -- no opponent-end-step activation window (weakly better than main 2 for the transform:
  surviving Wardens gain from the opponent's spawns). No lossy "weakest five" body prune (not built).

- **Well of Lost Dreams (PARTIAL)** -- no upkeep payment (lifegain from opponent spawns at our upkeep declines); shares
  the Visionary/Mihail pin slot and stands down beside either (no deck runs both); a second combat gets no pin; with
  the site-10 breakpoint OFF later-group payments in one plan are not offered; several Wells on one trigger share one
  human prompt; playout does not cap X at 7 - hand size.
- **Canon audit, site 10** -- root-caused (Karoo bounce); fix deferred to `docs/design/karoo-site10-canon.md`; see Stage 5.

## Approved deferrals

(none yet)
